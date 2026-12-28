#!/usr/bin/env bash
# Install Omashop (Linux / Omarchy x86_64 & aarch64, macOS 15+ Apple Silicon)
# from its latest GitHub release:
#
#   Linux: curl -fsSL https://ferdousbhai.com/omashop/install.sh | sudo bash
#   macOS: curl -fsSL https://ferdousbhai.com/omashop/install.sh | bash
#
# On Omarchy / Arch Linux it adds Omashop's signed package repository, so
# `omarchy update` brings later versions. Elsewhere, re-run it to update. Pass
# --with-skill to also register the coding-agent skill (~/.agents/skills/omashop),
# or --user to install under ~/.local (and ~/Applications on macOS) without sudo.
set -euo pipefail

REPO="ferdousbhai/omashop"
RELEASE_TAG="${OMASHOP_RELEASE_TAG:-v0.3.2}"
BASE_URL="${OMASHOP_RELEASES:-https://github.com/$REPO/releases/download/$RELEASE_TAG}"
UPDATES_URL="https://github.com/$REPO/releases/latest/download"
SIGNING_KEY_FINGERPRINT=52130299581DAD685226900CA89CA1A6A1E74251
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

TMPFILES=()
WORK=""
cleanup() {
  local f
  for f in ${TMPFILES[@]+"${TMPFILES[@]}"}; do
    [[ ! -e $f ]] || $SUDO rm -f -- "$f"
  done
  [[ -z $WORK ]] || rm -rf -- "$WORK"
}
trap cleanup EXIT

# --- add_signed_repo (shared) ---
# Trust a project's package-signing key (checked against the pinned
# fingerprint), add its signed pacman repository, and keep the repository
# across `omarchy refresh pacman`, which rewrites /etc/pacman.conf from
# Omarchy's defaults and then runs the user's pre-refresh-pacman hooks.
# Works as root (`sudo bash`) or as a desktop user (sudo inside). Other
# installers carry copies, each pinned by its repository's test; a copy
# is only as safe as its last port, so carry a change to every one.
write_signed_repo_conf() {
  local name="$1" release="$2"
  local conf="/etc/pacman.d/$name.conf" sudo='' conf_tmp
  (( EUID == 0 )) || sudo=sudo
  conf_tmp="$($sudo mktemp "$conf.XXXXXX")"
  TMPFILES+=("$conf_tmp")
  printf '[%s]\nSigLevel = Required DatabaseRequired\nServer = %s\n' "$name" "$release" | $sudo tee "$conf_tmp" >/dev/null
  $sudo chmod 644 "$conf_tmp"
  $sudo mv -f "$conf_tmp" "$conf"
}

add_signed_repo() {
  local name="$1" release="$2" fingerprint="$3"
  local include="Include = /etc/pacman.d/$name.conf"
  local sudo='' key user home uid='' hook_dir
  local -a as_user=()
  (( EUID == 0 )) || sudo=sudo
  key="$(mktemp)"
  TMPFILES+=("$key")
  if ! curl -fsSL "$release/$name-signing-key.asc" -o "$key"; then
    rm -f "$key"
    echo "Could not download the package-signing key from $release." >&2
    return 1
  fi
  # Exactly one primary key, and it is the pinned one: a subkey with the
  # pinned fingerprint, or a second primary bundled alongside, is refused.
  if ! gpg --batch --with-colons --show-keys "$key" 2>/dev/null | awk -F: -v pin="$fingerprint" '
    $1 == "fpr" && after_pub { primary = $10 }
    { after_pub = 0 }
    $1 == "pub" { pubs++; after_pub = 1 }
    END { exit !(pubs == 1 && primary == pin) }
  '; then
    rm -f "$key"
    echo "The downloaded key does not match the pinned fingerprint $fingerprint; nothing was changed." >&2
    return 1
  fi
  $sudo pacman-key --add "$key"
  $sudo pacman-key --lsign-key "$fingerprint"
  rm -f "$key"
  write_signed_repo_conf "$name" "$release"
  # ARM updates replace [omarchy] and everything below its header up to
  # the next section. Keep our Include before repository sections so it
  # cannot be mistaken for part of [omarchy], even on an existing install.
  # Runs in a subshell so its EXIT trap is self-contained when serialized into
  # the hook and never replaces the installer's own trap.
  restore_repo_include() (
    local repo_include=$1 temporary='' new='' run_sudo=''
    (( EUID == 0 )) || run_sudo=sudo
    trap '[[ -z $temporary ]] || rm -f "$temporary" 2>/dev/null || true; [[ -z $new || ( ! -e $new && ! -L $new ) ]] || $run_sudo rm -f "$new" 2>/dev/null || true' EXIT
    trap 'exit 130' INT
    trap 'exit 143' TERM
    temporary=$(mktemp)
    awk -v repo_include="$repo_include" '
      $0 == repo_include { next }
      !added && /^[[:space:]]*\[/ && !/^[[:space:]]*\[options\]/ {
        print repo_include
        added = 1
      }
      { print }
      END { if (!added) print repo_include }
    ' /etc/pacman.conf > "$temporary"
    if ! cmp -s "$temporary" /etc/pacman.conf; then
      # Whole or not at all: a new file beside it, preserving ownership and
      # permissions, renamed over it. A symlink (a managed dotfile) or a
      # bind-mounted pacman.conf is written in place instead.
      if [[ ! -L /etc/pacman.conf ]] && new="$($run_sudo mktemp /etc/pacman.conf.XXXXXX 2>/dev/null)"; then
        if $run_sudo tee "$new" < "$temporary" >/dev/null 2>&1 \
          && $run_sudo chown --reference=/etc/pacman.conf "$new" 2>/dev/null \
          && $run_sudo chmod --reference=/etc/pacman.conf "$new" 2>/dev/null \
          && $run_sudo mv -f "$new" /etc/pacman.conf 2>/dev/null; then
          exit 0
        fi
        $run_sudo rm -f "$new" 2>/dev/null || true
      fi
      $run_sudo tee /etc/pacman.conf < "$temporary" >/dev/null
    fi
  )
  restore_repo_include "$include"
  user="${SUDO_USER:-${USER:-$(id -un)}}"
  home="$(getent passwd -- "$user" | cut -d: -f6)" || home=''   # no such account: no hook
  if [[ -n $home && -d $home/.config/omarchy ]]; then
    # The home is the user's: write there as them, so a symlink in it cannot
    # turn root's write onto a system file.
    if (( EUID == 0 )); then
      uid="$(id -u -- "$user" 2>/dev/null)" || uid=''
      [[ -z $uid || $uid == 0 ]] || as_user=(runuser -u "$user" --)
    fi
    if (( EUID != 0 )) || [[ -n $uid ]]; then
      hook_dir="$home/.config/omarchy/hooks/pre-refresh-pacman.d"
      "${as_user[@]}" mkdir -p "$hook_dir"
      # The user's shell reads the pipe it inherits (root's pipe cannot be
      # reopened by path once runuser drops privileges), and mv replaces the
      # hook file, never writing through a link there.
      {
        printf '%s\n' '#!/bin/bash' 'set -euo pipefail' \
          "# Restore the [$name] repository before Omarchy's ARM source rewrite."
        declare -f restore_repo_include
        printf 'restore_repo_include %q\n' "$include"
      } | "${as_user[@]}" bash -c 'set -euo pipefail; umask 022; t=$(mktemp "$1.XXXXXX"); trap '\''rm -f "$t"'\'' EXIT; cat >"$t" && chmod 755 "$t" && mv -fT "$t" "$1"' _ "$hook_dir/$name"
    fi
  fi
  $sudo pacman -Sy
}
# --- end add_signed_repo ---

# Omarchy / Arch Linux: the signed package. Copies an earlier installer put in
# /usr belong to no package; pacman takes them over in the same transaction.
install_package() {
  local repo=omashop
  [[ $ARCH == x86_64 ]] || repo=omashop-aarch64
  # stdin is this script when it is piped into bash: nothing here may read it.
  add_signed_repo "$repo" "$BASE_URL" "$SIGNING_KEY_FINGERPRINT" </dev/null
  local install=(-Syu)
  # Omarchy keeps full upgrades to `omarchy update`; elsewhere a partial one is unsafe.
  ! command -v omarchy-pkg-add >/dev/null || install=(-S)
  $SUDO pacman "${install[@]}" --needed --noconfirm \
    --overwrite '/usr/bin/omashop,/usr/lib/omashop/*,/usr/share/applications/omashop.desktop,/usr/share/icons/hicolor/scalable/apps/omashop.svg' \
    "$repo/omashop-bin" </dev/null
  $SUDO rm -rf /usr/share/licenses/omashop
  # This release came from its own address; later ones come from the latest.
  [[ -n ${OMASHOP_RELEASES:-} ]] || write_signed_repo_conf "$repo" "$UPDATES_URL"
  VERSION="$(pacman -Q omashop-bin | cut -d' ' -f2)"
}

install_tarball() {
  WORK="$(mktemp -d)"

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
}

PACKAGED=0
if [[ $OS == Linux ]] && (( ! USER_INSTALL )) && command -v pacman >/dev/null; then
  PACKAGED=1
  install_package
else
  install_tarball
fi

# Ensure Shopify's official `shop` CLI is installed for native Shop account, orders, and checkout.
TARGET_HOME="$HOME"
if [[ $OS == Linux ]] && (( ! USER_INSTALL )) && [[ -n ${SUDO_USER:-} && $SUDO_USER != root ]]; then
  SUDO_HOME="$(getent passwd "$SUDO_USER" | cut -d: -f6 || true)"
  [[ -n $SUDO_HOME ]] && TARGET_HOME="$SUDO_HOME"
fi
if (( PACKAGED )) && [[ -e $TARGET_HOME/.local/bin/omashop ]]; then
  echo "Note: $TARGET_HOME/.local/bin/omashop is an earlier copy that hides this one. Remove it to use the package." >&2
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
elif (( PACKAGED )); then
  echo "Installed Omashop ${VERSION}. Updates arrive with the rest of the system: omarchy update (or pacman -Syu elsewhere)."
else
  echo "Installed Omashop ${VERSION} to $PREFIX/bin/omashop (launch via 'omashop' or Omarchy launcher)."
fi
