// Audited system-TLS HTTP client (libcurl.so.4), non-blocking pthread worker
// with eventfd wakeup, and safe detached xdg-open launcher for Omashop.
// Never uses Blood's unaudited pkg/tls.

#define _GNU_SOURCE
#include <curl/curl.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#ifndef __APPLE__
#include <fontconfig/fontconfig.h>
#include <stdio.h>
#include <sys/eventfd.h>
#include <sys/inotify.h>
#include <sys/mman.h>
#endif
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static pthread_once_t g_curl_once = PTHREAD_ONCE_INIT;
static void init_curl_global(void) {
    curl_global_init(CURL_GLOBAL_DEFAULT);
}

typedef struct {
    uint8_t *data;
    size_t len;
    size_t cap;
    size_t max_cap;
    int overflow;
} MemBuf;

static int url_is_safe(const uint8_t *ptr, size_t len) {
    if (!ptr || len < 8 || len > 8192) return 0;
    for (size_t i = 0; i < len; i++) {
        if (ptr[i] < 0x20 || ptr[i] == 0x7f) return 0;
    }
    return memcmp(ptr, "https://", 8) == 0 || memcmp(ptr, "http://", 7) == 0;
}

static size_t curl_write_cb(void *ptr, size_t size, size_t nmemb, void *userdata) {
    MemBuf *b = (MemBuf *)userdata;
    if (size != 0 && nmemb > SIZE_MAX / size) {
        b->overflow = 1;
        return 0;
    }
    size_t n = size * nmemb;
    if (n == 0) return 0;
    if (n > b->max_cap || b->len > b->max_cap - n) {
        b->overflow = 1;
        return 0;
    }
    if (b->len + n > b->cap) {
        size_t ncap = b->cap > 0 ? b->cap : 16384;
        while (ncap < b->len + n) {
            if (ncap > b->max_cap / 2) {
                ncap = b->max_cap;
                break;
            }
            ncap *= 2;
        }
        if (ncap > b->max_cap) ncap = b->max_cap;
        uint8_t *nb = (uint8_t *)realloc(b->data, ncap);
        if (!nb) {
            b->overflow = 1;
            return 0;
        }
        b->data = nb;
        b->cap = ncap;
    }
    memcpy(b->data + b->len, ptr, n);
    b->len += n;
    return n;
}

// Set when the app quits. Jobs marked droppable, which only read, then stop at once.
static atomic_int g_bg_stop = 0;

static int curl_stop_cb(void *droppable, curl_off_t a, curl_off_t b, curl_off_t c, curl_off_t d) {
    (void)a; (void)b; (void)c; (void)d;
    return droppable && g_bg_stop;
}

static int do_curl_request(
    int32_t method, // 0 = GET, 1 = POST JSON
    const uint8_t *url_ptr, size_t url_len,
    const uint8_t *body_ptr, size_t body_len,
    uint64_t timeout_ms,
    uint8_t **out_data, size_t *out_len,
    size_t max_bytes,
    int droppable,
    int64_t *out_status
) {
    pthread_once(&g_curl_once, init_curl_global);
    *out_data = NULL;
    *out_len = 0;
    *out_status = 0;

    if (!url_is_safe(url_ptr, url_len)) return -3;
    char *url = (char *)malloc(url_len + 1);
    if (!url) return -2;
    memcpy(url, url_ptr, url_len);
    url[url_len] = '\0';

    CURL *curl = curl_easy_init();
    if (!curl) {
        free(url);
        return -4;
    }

    size_t init_cap = max_bytes < 16384 ? max_bytes : 16384;
    uint8_t *buf = (uint8_t *)malloc(init_cap > 0 ? init_cap : 1);
    if (!buf) {
        curl_easy_cleanup(curl);
        free(url);
        return -5;
    }

    MemBuf mb = { .data = buf, .len = 0, .cap = init_cap, .max_cap = max_bytes, .overflow = 0 };
    struct curl_slist *hdrs = NULL;
    hdrs = curl_slist_append(hdrs, "Accept: application/json, image/*, */*;q=0.8");
    if (method == 1) {
        hdrs = curl_slist_append(hdrs, "Content-Type: application/json");
    }

    curl_easy_setopt(curl, CURLOPT_URL, url);
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, hdrs);
    curl_easy_setopt(curl, CURLOPT_USERAGENT, "omashop/0.1 (Omarchy; Blood)");
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_MAXREDIRS, 5L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 1L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 2L);
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(curl, CURLOPT_ACCEPT_ENCODING, "");
#ifdef CURLOPT_HAPPY_EYEBALLS_TIMEOUT_MS
    curl_easy_setopt(curl, CURLOPT_HAPPY_EYEBALLS_TIMEOUT_MS, 150L);
#endif
#ifdef CURLOPT_PROTOCOLS_STR
    curl_easy_setopt(curl, CURLOPT_PROTOCOLS_STR, "https,http");
#endif
#ifdef CURLOPT_REDIR_PROTOCOLS_STR
    curl_easy_setopt(curl, CURLOPT_REDIR_PROTOCOLS_STR, "https,http");
#endif
    long tms = (timeout_ms > 0 && timeout_ms < 120000) ? (long)timeout_ms : 12000L;
    curl_easy_setopt(curl, CURLOPT_TIMEOUT_MS, tms);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT_MS, tms < 5000L ? tms : 5000L);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, curl_write_cb);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &mb);

    curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
    curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, curl_stop_cb);
    curl_easy_setopt(curl, CURLOPT_XFERINFODATA, droppable ? curl : NULL);

    if (method == 1) {
        curl_easy_setopt(curl, CURLOPT_POST, 1L);
        curl_easy_setopt(curl, CURLOPT_POSTFIELDS, body_ptr ? (const char *)body_ptr : "");
        curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE_LARGE, (curl_off_t)body_len);
    }

    CURLcode rc = curl_easy_perform(curl);
    long status = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);

    curl_slist_free_all(hdrs);
    curl_easy_cleanup(curl);
    free(url);

    if (rc != CURLE_OK) {
        free(mb.data);
        return (int)(-(100 + (int)rc));
    }

    *out_status = (int64_t)status;
    *out_data = mb.data;
    *out_len = mb.len;
    return 0;
}

// Synchronous audited HTTP request for CLI mode and tests.
int32_t omashop_http_request(
    int32_t method,
    const uint8_t *url_ptr, size_t url_len,
    const uint8_t *body_ptr, size_t body_len,
    uint64_t timeout_ms,
    uint8_t *out_buf, size_t out_cap,
    uint64_t *out_len,
    int64_t *out_status
) {
    uint8_t *tmp = NULL;
    size_t len = 0;
    int64_t status = 0;
    int rc = do_curl_request(method, url_ptr, url_len, body_ptr, body_len, timeout_ms, &tmp, &len, out_cap, 0, &status);
    if (out_status) *out_status = status;
    if (out_len) *out_len = (uint64_t)len;
    if (rc != 0) return rc;
    if (tmp && len > 0 && out_buf) {
        memcpy(out_buf, tmp, len);
    }
    free(tmp);
    return 0;
}

// Run argv (NUL-separated buffer) with timeout, capturing stdout (and stderr on non-zero exit).
static int do_exec_argv(
    const uint8_t *argv_nul, size_t argv_len,
    uint64_t timeout_ms,
    uint8_t **out_data, size_t *out_len,
    size_t max_bytes,
    int droppable,
    int64_t *out_status
) {
    *out_data = NULL;
    *out_len = 0;
    *out_status = -1;
    if (!argv_nul || argv_len == 0) return -1;

    char *copy = (char *)malloc(argv_len + 1);
    if (!copy) return -2;
    memcpy(copy, argv_nul, argv_len);
    copy[argv_len] = '\0';

    char *argv[64];
    int argc = 0;
    size_t i = 0;
    while (i < argv_len && argc < 63) {
        argv[argc++] = copy + i;
        while (i < argv_len && copy[i] != '\0') i++;
        i++;
    }
    if (i < argv_len) {
        free(copy);
        return -7;
    }
    argv[argc] = NULL;
    if (argc == 0 || argv[0][0] == '\0') {
        free(copy);
        return -3;
    }

    int pfd[2];
    if (pipe(pfd) != 0) {
        free(copy);
        return -4;
    }
    fcntl(pfd[0], F_SETFD, FD_CLOEXEC);
    fcntl(pfd[1], F_SETFD, FD_CLOEXEC);

    pid_t pid = fork();
    if (pid < 0) {
        close(pfd[0]);
        close(pfd[1]);
        free(copy);
        return -5;
    }
    if (pid == 0) {
        setpgid(0, 0);
        int devnull = open("/dev/null", O_RDONLY);
        if (devnull >= 0) {
            if (devnull != STDIN_FILENO) {
                dup2(devnull, STDIN_FILENO);
                close(devnull);
            }
        }
        if (pfd[1] != STDOUT_FILENO) dup2(pfd[1], STDOUT_FILENO);
        int errnull = open("/dev/null", O_WRONLY);
        if (errnull >= 0) {
            if (errnull != STDERR_FILENO) {
                dup2(errnull, STDERR_FILENO);
                close(errnull);
            }
        }
        if (pfd[0] != STDOUT_FILENO) close(pfd[0]);
        if (pfd[1] != STDOUT_FILENO) close(pfd[1]);
        execvp(argv[0], argv);
        _exit(127);
    }
    setpgid(pid, pid);

    close(pfd[1]);
    free(copy);

    int flags = fcntl(pfd[0], F_GETFL, 0);
    if (flags >= 0) fcntl(pfd[0], F_SETFL, flags | O_NONBLOCK);

    size_t cap = 16384;
    if (cap > max_bytes) cap = max_bytes;
    uint8_t *buf = (uint8_t *)malloc(cap > 0 ? cap : 1);
    size_t len = 0;
    if (!buf) {
        close(pfd[0]);
        kill(-pid, SIGKILL);
        kill(pid, SIGKILL);
        while (waitpid(pid, NULL, 0) < 0 && errno == EINTR) {}
        return -6;
    }

    struct timespec start_ts;
    clock_gettime(CLOCK_MONOTONIC, &start_ts);
    uint64_t deadline_ms = (timeout_ms > 0) ? timeout_ms : 20000ULL;
    int timed_out = 0;

    for (;;) {
        struct timespec now_ts;
        clock_gettime(CLOCK_MONOTONIC, &now_ts);
        int64_t elapsed_i = (int64_t)(now_ts.tv_sec - start_ts.tv_sec) * 1000LL +
                            (int64_t)(now_ts.tv_nsec - start_ts.tv_nsec) / 1000000LL;
        uint64_t elapsed = elapsed_i > 0 ? (uint64_t)elapsed_i : 0ULL;
        if (elapsed >= deadline_ms || (droppable && g_bg_stop)) {
            timed_out = 1;
            break;
        }
        int wait_ms = (int)(deadline_ms - elapsed);
        if (wait_ms > 200) wait_ms = 200;
        struct pollfd p = { .fd = pfd[0], .events = POLLIN };
        int pr = poll(&p, 1, wait_ms);
        if (pr > 0) {
            for (;;) {
                if (len + 4096 > cap && cap < max_bytes) {
                    size_t ncap = cap * 2;
                    if (ncap > max_bytes) ncap = max_bytes;
                    uint8_t *nb = (uint8_t *)realloc(buf, ncap);
                    if (!nb) break;
                    buf = nb;
                    cap = ncap;
                }
                size_t room = cap - len;
                if (room == 0) {
                    uint8_t sink[1024];
                    ssize_t r = read(pfd[0], sink, sizeof(sink));
                    if (r <= 0) break;
                    continue;
                }
                ssize_t r = read(pfd[0], buf + len, room);
                if (r > 0) {
                    len += (size_t)r;
                } else if (r == 0) {
                    goto read_done;
                } else {
                    if (errno == EAGAIN || errno == EWOULDBLOCK) break;
                    goto read_done;
                }
            }
            if (p.revents & POLLHUP) break;
        }
    }

read_done:
    close(pfd[0]);
    if (timed_out) {
        kill(-pid, SIGKILL);
        kill(pid, SIGKILL);
    }
    int wstatus = 0;
    while (waitpid(pid, &wstatus, 0) < 0 && errno == EINTR) {}
    if (timed_out) {
        free(buf);
        *out_status = -2;
        return -10;
    }
    if (WIFEXITED(wstatus)) {
        *out_status = (int64_t)WEXITSTATUS(wstatus);
    } else {
        *out_status = -1;
    }
    *out_data = buf;
    *out_len = len;
    return 0;
}

// Non-blocking background worker pool (6 threads for fast gallery thumbnails) with wakeup fd.
#define BG_WORKERS 6

typedef struct BgJob {
    uint64_t job_id;
    uint32_t kind;
    int32_t mode; // 0 = HTTP GET, 1 = HTTP POST, 2 = EXEC ARGV
    uint8_t *arg1;
    size_t arg1_len;
    uint8_t *arg2;
    size_t arg2_len;
    uint64_t timeout_ms;
    struct BgJob *next;
} BgJob;

typedef struct BgDone {
    uint64_t job_id;
    uint32_t kind;
    int64_t status;
    uint8_t *data;
    size_t len;
    struct BgDone *next;
} BgDone;

static pthread_mutex_t g_bg_mu = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t g_bg_cv = PTHREAD_COND_INITIALIZER;
static int g_bg_inited = 0;
static int g_bg_started = 0;
#ifdef __APPLE__
static int g_bg_pipe[2] = { -1, -1 };
#else
static int g_bg_efd = -1;
#endif
static pthread_t g_bg_threads[BG_WORKERS];
static BgJob *g_q_head = NULL;
static BgJob *g_q_tail = NULL;
static BgDone *g_d_head = NULL;
static BgDone *g_d_tail = NULL;

static void bg_signal_fd(void) {
#ifdef __APPLE__
    if (g_bg_pipe[1] >= 0) {
        uint8_t one = 1;
        ssize_t ignored = write(g_bg_pipe[1], &one, sizeof(one));
        (void)ignored;
    }
#else
    if (g_bg_efd >= 0) {
        uint64_t one = 1;
        ssize_t ignored = write(g_bg_efd, &one, sizeof(one));
        (void)ignored;
    }
#endif
}

// Kinds that change something outside the app, or put a picker on screen; numbered in src/net.blood.
static int is_droppable(uint32_t kind) {
    switch (kind) {
    case 12: // checkout create
    case 14: // checkout complete
    case 15: // click beacon
    case 17: // logout
    case 19: // screen snip
    case 21: // notification
        return 0;
    default:
        return 1;
    }
}

static void *bg_worker_loop(void *arg) {
    (void)arg;
    for (;;) {
        pthread_mutex_lock(&g_bg_mu);
        while (!g_bg_stop && !g_q_head) {
            pthread_cond_wait(&g_bg_cv, &g_bg_mu);
        }
        if (g_bg_stop && !g_q_head) {
            pthread_mutex_unlock(&g_bg_mu);
            break;
        }
        BgJob *job = g_q_head;
        g_q_head = job->next;
        if (!g_q_head) g_q_tail = NULL;
        pthread_mutex_unlock(&g_bg_mu);

        uint8_t *res = NULL;
        size_t res_len = 0;
        int64_t status = -1;
        int rc = -1;
        int droppable = is_droppable(job->kind);
        if (droppable && g_bg_stop) {
            // Quitting: nobody will see the answer.
        } else if (job->mode == 0 || job->mode == 1) {
            size_t max_b = (job->kind == 4u) ? (6u * 1024u * 1024u) : (4u * 1024u * 1024u);
            rc = do_curl_request(
                job->mode, job->arg1, job->arg1_len, job->arg2, job->arg2_len,
                job->timeout_ms, &res, &res_len, max_b, droppable, &status
            );
            if (rc != 0) status = (int64_t)rc;
        } else if (job->mode == 2) {
            rc = do_exec_argv(
                job->arg1, job->arg1_len, job->timeout_ms,
                &res, &res_len, 4u * 1024u * 1024u, droppable, &status
            );
            if (rc != 0) status = (int64_t)rc;
        }

        BgDone *done = (BgDone *)calloc(1, sizeof(BgDone));
        if (done) {
            done->job_id = job->job_id;
            done->kind = job->kind;
            done->status = status;
            done->data = res;
            done->len = res_len;
            pthread_mutex_lock(&g_bg_mu);
            if (g_d_tail) {
                g_d_tail->next = done;
                g_d_tail = done;
            } else {
                g_d_head = g_d_tail = done;
            }
            pthread_mutex_unlock(&g_bg_mu);
            bg_signal_fd();
        } else {
            free(res);
        }

        free(job->arg1);
        free(job->arg2);
        free(job);
    }
    return NULL;
}

int32_t omashop_bg_init(void) {
    pthread_mutex_lock(&g_bg_mu);
    if (g_bg_inited) {
#ifdef __APPLE__
        int fd = g_bg_pipe[0];
#else
        int fd = g_bg_efd;
#endif
        pthread_mutex_unlock(&g_bg_mu);
        return fd;
    }
#ifdef __APPLE__
    if (pipe(g_bg_pipe) != 0) {
        pthread_mutex_unlock(&g_bg_mu);
        return -1;
    }
    for (int i = 0; i < 2; i++) {
        fcntl(g_bg_pipe[i], F_SETFD, FD_CLOEXEC);
        int fl = fcntl(g_bg_pipe[i], F_GETFL, 0);
        if (fl >= 0) fcntl(g_bg_pipe[i], F_SETFL, fl | O_NONBLOCK);
    }
    int fd = g_bg_pipe[0];
#else
    g_bg_efd = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
    if (g_bg_efd < 0) {
        pthread_mutex_unlock(&g_bg_mu);
        return -1;
    }
    int fd = g_bg_efd;
#endif
    g_bg_stop = 0;
    g_bg_started = 0;
    for (int i = 0; i < BG_WORKERS; i++) {
        if (pthread_create(&g_bg_threads[i], NULL, bg_worker_loop, NULL) == 0) {
            g_bg_started++;
        }
    }
    g_bg_inited = 1;
    pthread_mutex_unlock(&g_bg_mu);
    return fd;
}

static int32_t submit_job(
    uint64_t job_id, uint32_t kind, int32_t mode,
    const uint8_t *a1, size_t a1_len,
    const uint8_t *a2, size_t a2_len,
    uint64_t timeout_ms
) {
    BgJob *j = (BgJob *)calloc(1, sizeof(BgJob));
    if (!j) return -1;
    j->job_id = job_id;
    j->kind = kind;
    j->mode = mode;
    j->timeout_ms = timeout_ms;
    if (a1 && a1_len > 0) {
        j->arg1 = (uint8_t *)malloc(a1_len);
        if (!j->arg1) { free(j); return -2; }
        memcpy(j->arg1, a1, a1_len);
        j->arg1_len = a1_len;
    }
    if (a2 && a2_len > 0) {
        j->arg2 = (uint8_t *)malloc(a2_len);
        if (!j->arg2) { free(j->arg1); free(j); return -3; }
        memcpy(j->arg2, a2, a2_len);
        j->arg2_len = a2_len;
    }

    pthread_mutex_lock(&g_bg_mu);
    if (!g_bg_inited || g_bg_stop) {
        pthread_mutex_unlock(&g_bg_mu);
        free(j->arg1);
        free(j->arg2);
        free(j);
        return -4;
    }
    if (g_q_tail) {
        g_q_tail->next = j;
        g_q_tail = j;
    } else {
        g_q_head = g_q_tail = j;
    }
    pthread_cond_signal(&g_bg_cv);
    pthread_mutex_unlock(&g_bg_mu);
    return 0;
}

int32_t omashop_bg_submit_http(
    uint64_t job_id, uint32_t kind, int32_t method,
    const uint8_t *url_ptr, size_t url_len,
    const uint8_t *body_ptr, size_t body_len,
    uint64_t timeout_ms
) {
    return submit_job(job_id, kind, method == 1 ? 1 : 0, url_ptr, url_len, body_ptr, body_len, timeout_ms);
}

int32_t omashop_bg_submit_cmd(
    uint64_t job_id, uint32_t kind,
    const uint8_t *argv_ptr, size_t argv_len,
    uint64_t timeout_ms
) {
    return submit_job(job_id, kind, 2, argv_ptr, argv_len, NULL, 0, timeout_ms);
}

int32_t omashop_bg_poll_meta(
    uint64_t *out_job_id, uint32_t *out_kind, int64_t *out_status, uint64_t *out_len
) {
    pthread_mutex_lock(&g_bg_mu);
#ifdef __APPLE__
    if (g_bg_pipe[0] >= 0) {
        uint8_t drain[64];
        while (read(g_bg_pipe[0], drain, sizeof(drain)) > 0) {}
    }
#else
    if (g_bg_efd >= 0) {
        uint64_t drain = 0;
        ssize_t ignored = read(g_bg_efd, &drain, sizeof(drain));
        (void)ignored;
    }
#endif
    BgDone *d = g_d_head;
    if (!d) {
        pthread_mutex_unlock(&g_bg_mu);
        return 0;
    }
    if (out_job_id) *out_job_id = d->job_id;
    if (out_kind) *out_kind = d->kind;
    if (out_status) *out_status = d->status;
    if (out_len) *out_len = (uint64_t)d->len;
    pthread_mutex_unlock(&g_bg_mu);
    return 1;
}

int64_t omashop_bg_take_body(uint8_t *out_buf, size_t out_cap) {
    pthread_mutex_lock(&g_bg_mu);
    BgDone *d = g_d_head;
    if (!d) {
        pthread_mutex_unlock(&g_bg_mu);
        return 0;
    }
    g_d_head = d->next;
    if (!g_d_head) g_d_tail = NULL;
    pthread_mutex_unlock(&g_bg_mu);

    size_t copy_n = d->len < out_cap ? d->len : out_cap;
    if (copy_n > 0 && out_buf && d->data) {
        memcpy(out_buf, d->data, copy_n);
    }
    free(d->data);
    free(d);
    return (int64_t)copy_n;
}

int32_t omashop_bg_shutdown(void) {
    pthread_mutex_lock(&g_bg_mu);
    if (!g_bg_inited) {
        pthread_mutex_unlock(&g_bg_mu);
        return 0;
    }
    int n_threads = g_bg_started;
    g_bg_stop = 1;
    pthread_cond_broadcast(&g_bg_cv);
    pthread_mutex_unlock(&g_bg_mu);

    for (int i = 0; i < n_threads; i++) {
        pthread_join(g_bg_threads[i], NULL);
    }

    pthread_mutex_lock(&g_bg_mu);
    g_bg_started = 0;
    while (g_q_head) {
        BgJob *j = g_q_head;
        g_q_head = j->next;
        free(j->arg1);
        free(j->arg2);
        free(j);
    }
    g_q_tail = NULL;
    while (g_d_head) {
        BgDone *d = g_d_head;
        g_d_head = d->next;
        free(d->data);
        free(d);
    }
    g_d_tail = NULL;
#ifdef __APPLE__
    if (g_bg_pipe[0] >= 0) { close(g_bg_pipe[0]); g_bg_pipe[0] = -1; }
    if (g_bg_pipe[1] >= 0) { close(g_bg_pipe[1]); g_bg_pipe[1] = -1; }
#else
    if (g_bg_efd >= 0) {
        close(g_bg_efd);
        g_bg_efd = -1;
    }
#endif
    g_bg_inited = 0;
    pthread_mutex_unlock(&g_bg_mu);
    return 0;
}

// Makes the bundled title font (Instrument Serif, SIL OFL 1.1, share/fonts/OFL.txt) known to this
// process. Fontconfig reads it by path, so it is given one that lives as long as the process.
int32_t omashop_add_display_font(void) {
#ifdef __APPLE__
    return -1;
#else
    static const uint8_t font[] = {
#embed "../share/fonts/instrument-serif-400.woff2"
    };
    int fd = memfd_create("instrument-serif", MFD_CLOEXEC);
    if (fd < 0) return -1;
    char path[64];
    snprintf(path, sizeof path, "/proc/self/fd/%d", fd);
    if (write(fd, font, sizeof font) != (ssize_t)sizeof font ||
        !FcConfigAppFontAddFile(FcConfigGetCurrent(), (const FcChar8 *)path)) {
        close(fd);
        return -1;
    }
    return 0;
#endif
}

// Watches the directory `path` for files, folders or links made in or moved into it. Returns a
// non-blocking fd, or -1 where the OS has no inotify.
int32_t omashop_watch_dir(const uint8_t *path_ptr, size_t path_len) {
#ifdef __APPLE__
    (void)path_ptr; (void)path_len;
    return -1;
#else
    char path[4096];
    if (!path_ptr || path_len == 0 || path_len >= sizeof path || memchr(path_ptr, '\0', path_len) != NULL) return -1;
    memcpy(path, path_ptr, path_len);
    path[path_len] = '\0';
    int fd = inotify_init1(IN_NONBLOCK | IN_CLOEXEC);
    if (fd < 0) return -1;
    if (inotify_add_watch(fd, path, IN_CREATE | IN_CLOSE_WRITE | IN_MOVED_TO | IN_ONLYDIR) < 0) {
        close(fd);
        return -1;
    }
    return fd;
#endif
}

// Discards what the watch has reported, so its fd stops being readable.
void omashop_watch_drain(int32_t fd) {
    if (fd < 0) return;
    char buf[4096];
    while (read(fd, buf, sizeof buf) > 0) {}
}

// Safely opens an http/https URL in the desktop browser via double-forked xdg-open.
int32_t omashop_open_url(const uint8_t *url_ptr, size_t url_len) {
    if (!url_is_safe(url_ptr, url_len)) return -3;
    char *url = (char *)malloc(url_len + 1);
    if (!url) return -2;
    memcpy(url, url_ptr, url_len);
    url[url_len] = '\0';
    pid_t p1 = fork();
    if (p1 < 0) {
        free(url);
        return -4;
    }
    if (p1 == 0) {
        setsid();
        pid_t p2 = fork();
        if (p2 == 0) {
            int dn = open("/dev/null", O_RDWR);
            if (dn >= 0) {
                dup2(dn, STDIN_FILENO);
                dup2(dn, STDOUT_FILENO);
                dup2(dn, STDERR_FILENO);
                if (dn > STDERR_FILENO) close(dn);
            }
#ifdef __APPLE__
            char *argv[] = { "open", url, NULL };
            execvp("open", argv);
#else
            char *argv[] = { "xdg-open", url, NULL };
            execvp("xdg-open", argv);
#endif
            _exit(127);
        }
        _exit(0);
    }
    while (waitpid(p1, NULL, 0) < 0 && errno == EINTR) {}
    free(url);
    return 0;
}

uint64_t omashop_unix_secs(void) {
    time_t t = time(NULL);
    return t > 0 ? (uint64_t)t : 0ULL;
}
