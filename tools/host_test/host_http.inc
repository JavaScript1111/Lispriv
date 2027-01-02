/* host-test http transport: used only by tools/test_cloud_progress.py and
 * tools/test_settings_storage.py, which compile the Android network code on a
 * desktop (CB4_HOST_TEST_HTTP) and talk plain http to a localhost fake
 * Firebase. The shipped game never includes this file. */
void net_set_java_vm(JavaVM *vm) { (void)vm; }

/* host-test firebase http/sse transport (test-only, plain http to a
 * localhost fake Firebase; production Android uses the JNI transport
 * in src/platform/android/network_http.inc). Not shipped in the game. */
typedef int (*DSStreamChunkFn)(void *ctx, const char *data, size_t len);

typedef struct {
    char host[256];
    char path[2048];
    int port;
    int https;
} HostHttpUrl;

static int host_http_url_parse(const char *url, HostHttpUrl *u) {
    const char *p, *host_end, *path_start;
    size_t n;
    if (!url || !u)
        return 0;
    memset(u, 0, sizeof(*u));
    if (strncmp(url, "https://", 8) == 0) {
        u->https = 1;
        u->port = 443;
        p = url + 8;
    } else if (strncmp(url, "http://", 7) == 0) {
        u->port = 80;
        p = url + 7;
    } else
        return 0;
    host_end = p;
    while (*host_end && *host_end != '/' && *host_end != ':' && *host_end != '?')
        host_end++;
    n = (size_t)(host_end - p);
    if (n == 0 || n >= sizeof(u->host))
        return 0;
    memcpy(u->host, p, n);
    u->host[n] = '\0';
    if (*host_end == ':') {
        u->port = atoi(host_end + 1);
        while (*host_end && *host_end != '/')
            host_end++;
    }
    path_start = (*host_end == '/') ? host_end : "/";
    snprintf(u->path, sizeof(u->path), "%s", path_start);
    return u->port > 0 && u->port < 65536;
}


#include <errno.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/types.h>
#include <unistd.h>
#include <strings.h>

static int host_sock_connect(HostHttpUrl *u) {
    struct addrinfo hints, *res = NULL, *it;
    char port[16];
    int fd = -1;
    if (u->https) {
        ds_log_err("http: TLS is not available in the host-test transport (%s)", u->host);
        return -1;
    }
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    snprintf(port, sizeof(port), "%d", u->port);
    if (getaddrinfo(u->host, port, &hints, &res) != 0)
        return -1;
    for (it = res; it; it = it->ai_next) {
        fd = socket(it->ai_family, it->ai_socktype, it->ai_protocol);
        if (fd < 0)
            continue;
        if (connect(fd, it->ai_addr, it->ai_addrlen) == 0)
            break;
        close(fd);
        fd = -1;
    }
    freeaddrinfo(res);
    if (fd >= 0) {
        int one = 1;
        setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof(one));
    }
    return fd;
}

static int host_send_all(int fd, const char *data, size_t len) {
    while (len > 0) {
        ssize_t n = send(fd, data, len, 0);
        if (n <= 0) {
            if (errno == EINTR)
                continue;
            return 0;
        }
        data += (size_t)n;
        len -= (size_t)n;
    }
    return 1;
}

static int host_read_some(int fd, char *buf, size_t cap) {
    for (;;) {
        ssize_t n = recv(fd, buf, cap, 0);
        if (n < 0 && errno == EINTR)
            continue;
        return n > 0 ? (int)n : 0;
    }
}

/* read http status line and response headers; return status code. */
static int host_read_headers(int fd, char *hdrs, size_t cap, long *content_length, int *chunked, char *etag,
                           size_t etag_cap) {
    size_t used = 0;
    int code = 0;
    const char *p;
    hdrs[0] = '\0';
    *content_length = -1;
    *chunked = 0;
    if (etag && etag_cap)
        etag[0] = '\0';
    while (used + 1 < cap) {
        char c;
        if (host_read_some(fd, &c, 1) != 1)
            return 0;
        hdrs[used++] = c;
        hdrs[used] = '\0';
        if (used >= 4 && memcmp(hdrs + used - 4, "\r\n\r\n", 4) == 0)
            break;
    }
    if (strncmp(hdrs, "HTTP/1.", 7) == 0) {
        const char *sp = strchr(hdrs, ' ');
        if (sp)
            code = atoi(sp + 1);
    }
    for (p = strstr(hdrs, "\r\n"); p; p = strstr(p, "\r\n")) {
        p += 2;
        if (!*p)
            break;
        if (strncasecmp(p, "content-length:", 15) == 0)
            *content_length = atol(p + 15);
        else if (strncasecmp(p, "transfer-encoding:", 18) == 0 && strstr(p, "chunked"))
            *chunked = 1;
        else if (etag && etag_cap && strncasecmp(p, "etag:", 5) == 0) {
            const char *v = p + 5, *e;
            while (*v == ' ')
                v++;
            e = strstr(v, "\r\n");
            if (e)
                snprintf(etag, etag_cap, "%.*s", (int)(e - v), v);
        }
    }
    return code;
}

typedef struct {
    char *out;
    size_t cap;
    size_t used;
} HostOutBuf;

static int host_out_sink(void *ctx, const char *data, size_t len) {
    HostOutBuf *b = (HostOutBuf *)ctx;
    if (!b->out || b->cap == 0)
        return 1;
    /* copy prefix up to buffer capacity and discard overflow tail. */
    if (b->used + 1 >= b->cap)
        return 1;
    if (b->used + len > b->cap - 1)
        len = b->cap - 1 - b->used;
    memcpy(b->out + b->used, data, len);
    b->used += len;
    b->out[b->used] = '\0';
    return 1;
}

/* chunked decoder over an open fd. returns 1 when the last chunk is seen. */
static int host_read_chunked(int fd, int (*sink)(void *, const char *, size_t), void *ctx) {
    for (;;) {
        char line[64];
        size_t used = 0;
        long size;
        for (;;) {
            char c;
            if (host_read_some(fd, &c, 1) != 1)
                return 0;
            if (c == '\n')
                break;
            if (c != '\r' && used + 1 < sizeof(line))
                line[used++] = c;
        }
        line[used] = '\0';
        size = strtol(line, NULL, 16);
        if (size <= 0)
            return 1;
        while (size > 0) {
            char buf[4096];
            int want = size < (long)sizeof(buf) ? (int)size : (int)sizeof(buf);
            int got = host_read_some(fd, buf, (size_t)want);
            if (got <= 0)
                return 0;
            if (!sink(ctx, buf, (size_t)got))
                return 0;
            size -= got;
        }
        {
            char crlf[2];
            if (host_read_some(fd, crlf, 2) != 2)
                return 0;
        }
    }
}

static int host_hdr_clean(const char *s) {
    if (!s)
        return 1;
    for (; *s; s++) {
        if (*s == '\r' || *s == '\n')
            return 0;
    }
    return 1;
}

static int host_http_request(const char *method, HostHttpUrl *u, const char *body, char *out, size_t cap, const char *header,
                           const char *value, const char *override_method, char *etag, size_t etag_cap) {
    int fd, code = 0;
    char req[8192];
    char hdrs[4096];
    long content_length = -1;
    int chunked = 0, off, w;
    size_t body_len = body && *body ? strlen(body) : 0;
    HostOutBuf sinkbuf;

    if (out && cap)
        out[0] = '\0';
    if (etag && etag_cap)
        etag[0] = '\0';
    if (!host_hdr_clean(method) || !host_hdr_clean(u->path) || !host_hdr_clean(u->host) ||
        !host_hdr_clean(header) || !host_hdr_clean(value) || !host_hdr_clean(override_method))
        return 0;
    fd = host_sock_connect(u);
    if (fd < 0)
        return 0;
    off = snprintf(req, sizeof(req),
                   "%s %s HTTP/1.1\r\nHost: %s\r\nConnection: close\r\nContent-Type: application/json\r\n", method,
                   u->path, u->host);
    if (off <= 0 || (size_t)off >= sizeof(req)) {
        ds_log_err("http: request too long for %s%s", u->host, u->path);
        goto done;
    }
    if (header && value && *header) {
        w = snprintf(req + off, sizeof(req) - (size_t)off, "%s: %s\r\n", header, value);
        if (w < 0 || (size_t)w >= sizeof(req) - (size_t)off) {
            ds_log_err("http: request header too long for %s%s", u->host, u->path);
            goto done;
        }
        off += w;
    }
    if (override_method) {
        w = snprintf(req + off, sizeof(req) - (size_t)off, "X-HTTP-Method-Override: %s\r\n", override_method);
        if (w < 0 || (size_t)w >= sizeof(req) - (size_t)off) {
            ds_log_err("http: request override too long for %s%s", u->host, u->path);
            goto done;
        }
        off += w;
    }
    w = snprintf(req + off, sizeof(req) - (size_t)off, "Content-Length: %u\r\n\r\n", (unsigned)body_len);
    if (w < 0 || (size_t)w >= sizeof(req) - (size_t)off) {
        ds_log_err("http: request too long for %s%s", u->host, u->path);
        goto done;
    }
    off += w;
    if (!host_send_all(fd, req, (size_t)off)) {
        ds_log_err("http: send failed for %s%s", u->host, u->path);
        goto done;
    }
    if (body_len && !host_send_all(fd, body, body_len)) {
        ds_log_err("http: body send failed for %s%s", u->host, u->path);
        goto done;
    }
    code = host_read_headers(fd, hdrs, sizeof(hdrs), &content_length, &chunked, etag, etag_cap);
    if (code <= 0) {
        ds_log_err("http: no response from %s%s", u->host, u->path);
        goto done;
    }
    memset(&sinkbuf, 0, sizeof(sinkbuf));
    sinkbuf.out = out;
    sinkbuf.cap = cap;
    if (chunked) {
        if (!host_read_chunked(fd, host_out_sink, &sinkbuf))
            ds_log_err("http: broken chunked body from %s%s", u->host, u->path);
    } else if (content_length >= 0) {
        long left = content_length;
        while (left > 0) {
            char buf[4096];
            int want = left < (long)sizeof(buf) ? (int)left : (int)sizeof(buf);
            int got = host_read_some(fd, buf, (size_t)want);
            if (got <= 0)
                break;
            host_out_sink(&sinkbuf, buf, (size_t)got);
            left -= got;
        }
    } else {
        for (;;) {
            char buf[4096];
            int got = host_read_some(fd, buf, sizeof(buf));
            if (got <= 0)
                break;
            host_out_sink(&sinkbuf, buf, (size_t)got);
        }
    }
done:
    close(fd);
    return code;
}

static int host_http_stream(HostHttpUrl *u, const char *accept, DSStreamChunkFn cb, void *ctx) {
    int fd, code = 0, off;
    char req[2048];
    char hdrs[4096];
    long content_length = -1;
    int chunked = 0;
    fd = host_sock_connect(u);
    if (fd < 0)
        return 0;
    off = snprintf(req, sizeof(req),
                   "GET %s HTTP/1.1\r\nHost: %s\r\nConnection: close\r\nAccept: %s\r\n"
                   "Content-Type: application/json\r\n\r\n",
                   u->path, u->host, accept);
    if (off <= 0 || (size_t)off >= sizeof(req) || !host_send_all(fd, req, (size_t)off))
        goto done;
    code = host_read_headers(fd, hdrs, sizeof(hdrs), &content_length, &chunked, NULL, 0);
    if (code <= 0)
        goto done;
    {
        struct timeval rto = {0, 200000};
        setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &rto, sizeof(rto));
    }
    if (!cb(ctx, "", 0))
        goto done;
    if (chunked) {
        (void)host_read_chunked(fd, cb, ctx);
    } else {
        for (;;) {
            char buf[4096];
            ssize_t n = recv(fd, buf, sizeof(buf), 0);
            if (n < 0) {
                if (errno == EINTR)
                    continue;
                if (errno == EAGAIN || errno == EWOULDBLOCK) {
                    if (!cb(ctx, "", 0))
                        break;
                    continue;
                }
                break;
            }
            if (n == 0)
                break;
            if (!cb(ctx, buf, (size_t)n))
                break;
        }
    }
done:
    close(fd);
    return code;
}

/* retry once on a transport error for methods that are safe to repeat. */
static int host_http_retry_safe(const char *method) {
    const char *m = method ? method : "GET";
    return strcmp(m, "GET") == 0 || strcmp(m, "PUT") == 0 || strcmp(m, "PATCH") == 0 || strcmp(m, "DELETE") == 0;
}

static int http_ex(const char *method, const char *url, const char *body, char *out, size_t cap, const char *header,
                   const char *value, char *etag, size_t etag_cap) {
    HostHttpUrl u;
    const char *m = method ? method : "GET";
    const char *override_method = NULL;
    int code;
    if (!host_http_url_parse(url, &u)) {
        ds_log_err("http: bad url '%s'", url ? url : "(null)");
        return 0;
    }
    if (strcmp(m, "PATCH") == 0) {
        m = "POST";
        override_method = "PATCH";
    }
    net_rate_wait();
    code = host_http_request(m, &u, body, out, cap, header, value, override_method, etag, etag_cap);
    if (code == 0 && !net_fast && host_http_retry_safe(method ? method : "GET")) {
        net_rate_wait();
        code = host_http_request(m, &u, body, out, cap, header, value, override_method, etag, etag_cap);
    }
    return code;
}

static int http_stream(const char *url, const char *accept, DSStreamChunkFn cb, void *ctx) {
    HostHttpUrl u;
    if (!host_http_url_parse(url, &u)) {
        ds_log_err("http: bad stream url '%s'", url ? url : "(null)");
        return 0;
    }
    if (!cb)
        return 0;
    net_rate_wait();
    return host_http_stream(&u, accept ? accept : "text/event-stream", cb, ctx);
}
