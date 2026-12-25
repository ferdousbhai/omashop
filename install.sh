#!/usr/bin/env bash
# Install Omashop (Linux / Omarchy x86_64 & aarch64, macOS 15+ Apple Silicon)
# from its latest GitHub release:
#
#   Linux: curl -fsSL https://ferdousbhai.com/omashop/install.sh | sudo bash
#   macOS: curl -fsSL https://ferdousbhai.com/omashop/install.sh | bash
#
# Idempotent: safe to re-run to update to the latest release. Pass --with-skill
# to also register the coding-agent skill (~/.agents/skills/omashop), or --user
# to install under ~/.local (and ~/Applications on macOS) without sudo.
set -euo pipefail

REPO="ferdousbhai/omashop"
RELEASE_TAG="${OMASHOP_RELEASE_TAG:-v0.2.1}"
BASE_URL="${OMASHOP_RELEASES:-https://github.com/$REPO/releases/download/$RELEASE_TAG}"
WITH_SKILL=0
USER_INSTALL=0

for arg in "$@"; do
  case "$arg" in
    --with-skill) WITH_SKILL=1 ;;
    --user) USER_INSTALL=1 ;;
    -h|--help)
      echo "Usage: bash install.sh [--with-skill] [--user]"
      exit 0
      ;;
    *)
      echo "omashop install: unknown option: $arg" >&2
      exit 2
      ;;
  esac
done

die() {
  printf 'omashop install: %s\n' "$*" >&2
  exit 1
}

for tool in curl tar install; do
  command -v "$tool" >/dev/null || die "$tool is required."
done

OS="$(uname -s)"
ARCH="$(uname -m)"
TARGET=""
case "$OS:$ARCH" in
  Linux:x86_64)  TARGET="x86_64" ;;
  Linux:aarch64) TARGET="aarch64" ;;
  Darwin:arm64)  TARGET="macos-arm64" ;;
  *) die "unsupported platform: $OS/$ARCH (expected Linux x86_64/aarch64 or macOS arm64)." ;;
esac

SUDO=""
if [[ $OS == Darwin ]]; then
  if (( USER_INSTALL )) || [[ ! -w /Applications ]]; then
    USER_INSTALL=1
    PREFIX="${OMASHOP_PREFIX:-$HOME/.local}"
    APP_DIR="$HOME/Applications"
  else
    PREFIX="${OMASHOP_PREFIX:-/usr/local}"
    APP_DIR="/Applications"
    if [[ ! -w "$PREFIX/bin" ]] 2>/dev/null; then
      PREFIX="$HOME/.local"
    fi
  fi
else
  if (( USER_INSTALL )); then
    PREFIX="${OMASHOP_PREFIX:-$HOME/.local}"
  else
    PREFIX="/usr"
    if (( EUID != 0 )); then
      command -v sudo >/dev/null || die "run with sudo (or pass --user to install into ~/.local)."
      SUDO="sudo"
    fi
  fi
fi

if [[ $OS == Linux ]] && (( ! USER_INSTALL )) && command -v pacman >/dev/null; then
  missing_pkgs=()
  while IFS= read -r pkg; do
    [[ -n $pkg ]] && missing_pkgs+=("$pkg")
  done < <(pacman -T curl wayland libxkbcommon libxcb freetype2 harfbuzz fontconfig xdg-utils 2>/dev/null || true)
  if (( ${#missing_pkgs[@]} > 0 )); then
    $SUDO pacman -S --needed --noconfirm "${missing_pkgs[@]}"
  fi
fi

WORK="$(mktemp -d)"
trap 'rm -rf -- "$WORK"' EXIT

VERSION="${RELEASE_TAG#v}"
curl -fsSL -o "$WORK/SHA256SUMS" "$BASE_URL/SHA256SUMS"

verify_asset() {
  local name="$1"
  local line
  line="$(awk -v target="$name" '$2 == target || $2 == "*" target { print $1 "  " target; exit }' "$WORK/SHA256SUMS")"
  [[ -n $line ]] || die "SHA256SUMS has no entry for $name."
  if command -v sha256sum >/dev/null 2>&1; then
    (cd -- "$WORK" && printf '%s\n' "$line" | sha256sum -c --status -) \
      || die "SHA-256 verification failed for $name."
  elif command -v shasum >/dev/null 2>&1; then
    (cd -- "$WORK" && printf '%s\n' "$line" | shasum -a 256 -c --status -) \
      || die "SHA-256 verification failed for $name."
  else
    die "sha256sum or shasum is required for SHA-256 verification."
  fi
}

BIN_ASSET="omashop-${VERSION}-${TARGET}.tar.gz"
echo "Downloading Omashop ${VERSION} (${TARGET})..."
curl -fsSL -o "$WORK/$BIN_ASSET" "$BASE_URL/$BIN_ASSET"
verify_asset "$BIN_ASSET"
tar -xzf "$WORK/$BIN_ASSET" -C "$WORK"
STAGE="$WORK/omashop-${VERSION}-${TARGET}"

if [[ $OS == Darwin ]]; then
  mkdir -p "$PREFIX/bin" "$APP_DIR"
  rm -rf "$APP_DIR/Omashop.app"
  cp -R "$STAGE/Omashop.app" "$APP_DIR/Omashop.app"
  cat > "$WORK/omashop-wrapper" <<EOF
#!/usr/bin/env bash
for dir in "\$HOME/.local/share/mise/shims" "\$HOME/.local/bin" "/opt/homebrew/bin" "/usr/local/bin"; do
  if [[ -d "\$dir" && ":\$PATH:" != *":\$dir:"* ]]; then
    export PATH="\$dir:\$PATH"
  fi
done
exec "$APP_DIR/Omashop.app/Contents/MacOS/omashop" "\$@"
EOF
  install -m755 "$WORK/omashop-wrapper" "$PREFIX/bin/omashop"
else
  $SUDO install -d "$PREFIX/lib/omashop" "$PREFIX/bin" \
    "$PREFIX/share/applications" "$PREFIX/share/icons/hicolor/scalable/apps" \
    "$PREFIX/share/licenses/omashop"

  $SUDO install -m755 "$STAGE/omashop" "$PREFIX/lib/omashop/omashop"
  $SUDO install -m755 "$STAGE/libwgpu_native.so" "$PREFIX/lib/omashop/libwgpu_native.so"

  cat > "$WORK/omashop-wrapper" <<EOF
#!/usr/bin/env bash
export LD_LIBRARY_PATH="$PREFIX/lib/omashop\${LD_LIBRARY_PATH:+:\$LD_LIBRARY_PATH}"
for dir in "\$HOME/.local/share/mise/shims" "\$HOME/.local/bin" "\$HOME/.npm-global/bin"; do
  if [[ -d "\$dir" && ":\$PATH:" != *":\$dir:"* ]]; then
    export PATH="\$dir:\$PATH"
  fi
done
exec "$PREFIX/lib/omashop/omashop" "\$@"
EOF
  $SUDO install -m755 "$WORK/omashop-wrapper" "$PREFIX/bin/omashop"

  $SUDO install -m644 "$STAGE/omashop.desktop" "$PREFIX/share/applications/omashop.desktop"
  $SUDO install -m644 "$STAGE/omashop.svg" "$PREFIX/share/icons/hicolor/scalable/apps/omashop.svg"
  $SUDO install -m644 "$STAGE/LICENSE" "$PREFIX/share/licenses/omashop/LICENSE"

  command -v update-desktop-database >/dev/null && $SUDO update-desktop-database "$PREFIX/share/applications" 2>/dev/null || true
  command -v gtk-update-icon-cache >/dev/null && $SUDO gtk-update-icon-cache -q -t -f "$PREFIX/share/icons/hicolor" 2>/dev/null || true
fi

# Ensure Shopify's official `shop` CLI is installed for native Shop account, orders, and checkout.
TARGET_HOME="$HOME"
if [[ $OS == Linux ]] && (( ! USER_INSTALL )) && [[ -n ${SUDO_USER:-} && $SUDO_USER != root ]]; then
  SUDO_HOME="$(getent passwd "$SUDO_USER" | cut -d: -f6 || true)"
  [[ -n $SUDO_HOME ]] && TARGET_HOME="$SUDO_HOME"
fi

has_shop() {
  command -v shop >/dev/null 2>&1 \
    || [[ -x "$TARGET_HOME/.local/share/mise/shims/shop" ]] \
    || [[ -x "$TARGET_HOME/.local/bin/shop" ]] \
    || [[ -x "$TARGET_HOME/.npm-global/bin/shop" ]] \
    || [[ -x "/opt/homebrew/bin/shop" ]]
}

if ! has_shop; then
  if [[ $OS == Linux ]] && ! command -v npm >/dev/null 2>&1 && (( ! USER_INSTALL )) && command -v pacman >/dev/null; then
    # Install npm only (never force non-LTS nodejs, which conflicts with nodejs-lts-*)
    $SUDO pacman -S --needed --noconfirm npm || true
  fi
  if command -v npm >/dev/null 2>&1; then
    echo "Installing Shopify CLI (@shopify/shop)..."
    if (( USER_INSTALL )) || [[ $OS == Darwin ]]; then
      npm install -g @shopify/shop || true
    else
      $SUDO npm install -g @shopify/shop || true
    fi
  else
    echo "Note: install Node + 'npm i -g @shopify/shop' to unlock native Shop account, orders, and checkout." >&2
  fi
fi

if (( WITH_SKILL )); then
  if [[ $OS == Linux ]] && (( ! USER_INSTALL )) && [[ -n ${SUDO_USER:-} && $SUDO_USER != root ]]; then
    sudo -u "$SUDO_USER" "$PREFIX/bin/omashop" skill install >/dev/null || true
  else
    "$PREFIX/bin/omashop" skill install >/dev/null || true
  fi
fi

if [[ $OS == Darwin ]]; then
  echo "Installed Omashop ${VERSION} to $APP_DIR/Omashop.app and $PREFIX/bin/omashop."
else
  echo "Installed Omashop ${VERSION} to $PREFIX/bin/omashop (launch via 'omashop' or Omarchy launcher)."
fi
