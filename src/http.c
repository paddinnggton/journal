#include "http.h"
#include "json.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <winsock2.h>
#else
#include <sys/socket.h>
#include <unistd.h>
#endif

static int send_all(socket_t client, const char *buf, size_t len) {
    size_t sent = 0;
    while (sent < len) {
        int chunk = (int)((len - sent) > 65536 ? 65536 : (len - sent));
        int n = send(client, buf + sent, chunk, 0);
        if (n <= 0) {
            return -1;
        }
        sent += (size_t)n;
    }
    return 0;
}

static const char *find_header_value(const char *headers, const char *name, const char **out_eol) {
    size_t name_len = strlen(name);
    const char *line = headers;
    while (*line) {
        const char *eol = strstr(line, "\r\n");
        if (!eol) {
            break;
        }
        if ((size_t)(eol - line) > name_len && line[name_len] == ':') {
            bool match = true;
            for (size_t i = 0; i < name_len; i++) {
                if (tolower((unsigned char)line[i]) != tolower((unsigned char)name[i])) {
                    match = false;
                    break;
                }
            }
            if (match) {
                const char *val = line + name_len + 1;
                while (val < eol && (*val == ' ' || *val == '\t')) {
                    val++;
                }
                if (out_eol) *out_eol = eol;
                return val;
            }
        }
        line = eol + 2;
    }
    return NULL;
}

static void extract_cookie(const char *cookie_hdr, const char *hdr_end,
                           const char *name, char *out, size_t out_size) {
    if (!cookie_hdr || !hdr_end || !out || out_size == 0) return;
    out[0] = '\0';
    size_t nlen = strlen(name);
    const char *p = cookie_hdr;

    while (p < hdr_end) {
        while (p < hdr_end && (*p == ' ' || *p == ';' || *p == '\t')) p++;
        if (p >= hdr_end) break;

        const char *semi = p;
        while (semi < hdr_end && *semi != ';') semi++;

        if ((size_t)(semi - p) > nlen && p[nlen] == '=' && strncmp(p, name, nlen) == 0) {
            const char *vstart = p + nlen + 1;
            const char *vend   = semi;
            while (vend > vstart && (vend[-1] == ' ' || vend[-1] == '\t')) vend--;
            size_t vlen = (size_t)(vend - vstart);
            if (vlen >= out_size) vlen = out_size - 1;
            memcpy(out, vstart, vlen);
            out[vlen] = '\0';
            return;
        }
        p = semi;
    }
}

int http_read_request(socket_t client, HttpRequest *req) {
    memset(req, 0, sizeof(*req));

    char header_buf[HTTP_MAX_HEADER + 1];
    size_t total = 0;
    char *header_end = NULL;

    while (total < HTTP_MAX_HEADER) {
        int n = recv(client, header_buf + total, (int)(HTTP_MAX_HEADER - total), 0);
        if (n <= 0) {
            return -1;
        }
        total += (size_t)n;
        header_buf[total] = '\0';
        header_end = strstr(header_buf, "\r\n\r\n");
        if (header_end) {
            break;
        }
    }

    if (!header_end) {
        return -1;
    }

    size_t header_len = (size_t)(header_end - header_buf);
    const char *first_eol = strstr(header_buf, "\r\n");
    if (!first_eol) {
        return -1;
    }

    char request_line[1024];
    size_t rlen = (size_t)(first_eol - header_buf);
    if (rlen >= sizeof(request_line)) {
        return -1;
    }
    memcpy(request_line, header_buf, rlen);
    request_line[rlen] = '\0';

    char raw_target[HTTP_MAX_PATH + HTTP_MAX_QUERY];
    char version[32];
    if (sscanf(request_line, "%15s %1023s %31s", req->method, raw_target, version) != 3) {
        return -1;
    }

    char *qmark = strchr(raw_target, '?');
    if (qmark) {
        *qmark = '\0';
        snprintf(req->query, sizeof(req->query), "%.*s", (int)(sizeof(req->query) - 1), qmark + 1);
    }
    snprintf(req->path, sizeof(req->path), "%.*s", (int)(sizeof(req->path) - 1), raw_target);

    const char *cookie_eol = NULL;
    const char *cookie_val = find_header_value(first_eol + 2, "Cookie", &cookie_eol);
    if (cookie_val && cookie_eol) {
        extract_cookie(cookie_val, cookie_eol, "daybook_session",
                       req->session_token, sizeof(req->session_token));
    }

    size_t content_length = 0;
    const char *cl_val = find_header_value(first_eol + 2, "Content-Length", NULL);
    if (cl_val) {
        long parsed = strtol(cl_val, NULL, 10);
        if (parsed < 0 || (size_t)parsed > HTTP_MAX_BODY) {
            return -1;
        }
        content_length = (size_t)parsed;
    }

    if (content_length > 0) {
        req->body = (char *)malloc(content_length + 1);
        if (!req->body) {
            return -1;
        }
        size_t already = total - (header_len + 4);
        if (already > content_length) {
            already = content_length;
        }
        if (already > 0) {
            memcpy(req->body, header_end + 4, already);
        }
        size_t received = already;
        while (received < content_length) {
            int n = recv(client, req->body + received, (int)(content_length - received), 0);
            if (n <= 0) {
                http_free_request(req);
                return -1;
            }
            received += (size_t)n;
        }
        req->body[content_length] = '\0';
        req->body_len = content_length;
    }

    return 0;
}

void http_free_request(HttpRequest *req) {
    free(req->body);
    req->body     = NULL;
    req->body_len = 0;
}

static const char *status_reason(int code) {
    switch (code) {
        case 200: return "OK";
        case 201: return "Created";
        case 204: return "No Content";
        case 400: return "Bad Request";
        case 401: return "Unauthorized";
        case 403: return "Forbidden";
        case 404: return "Not Found";
        case 405: return "Method Not Allowed";
        case 409: return "Conflict";
        case 500: return "Internal Server Error";
        default:  return "OK";
    }
}

void http_send_response(socket_t client, int status_code, const char *status_text,
                        const char *content_type, const char *body, size_t body_len) {
    char header[1024];
    const char *reason = status_text ? status_text : status_reason(status_code);
    int hlen = snprintf(
        header, sizeof(header),
        "HTTP/1.1 %d %s\r\n"
        "Content-Type: %s\r\n"
        "Content-Length: %zu\r\n"
        "Cache-Control: no-cache\r\n"
        "Connection: close\r\n"
        "\r\n",
        status_code, reason, content_type, body_len
    );
    if (hlen > 0) {
        send_all(client, header, (size_t)hlen);
    }
    if (body && body_len > 0) {
        send_all(client, body, body_len);
    }
}

void http_send_json(socket_t client, int status_code, const char *json_body) {
    const char *payload = json_body ? json_body : "{}";
    http_send_response(client, status_code, status_reason(status_code),
                       "application/json; charset=utf-8", payload, strlen(payload));
}

void http_send_json_cookie(socket_t client, int status_code, const char *json_body,
                           const char *set_cookie_header) {
    const char *payload = json_body ? json_body : "{}";
    size_t body_len = strlen(payload);
    char header[1536];
    int hlen;

    if (set_cookie_header && *set_cookie_header) {
        hlen = snprintf(
            header, sizeof(header),
            "HTTP/1.1 %d %s\r\n"
            "Content-Type: application/json; charset=utf-8\r\n"
            "Content-Length: %zu\r\n"
            "Set-Cookie: %s\r\n"
            "Cache-Control: no-store\r\n"
            "Connection: close\r\n"
            "\r\n",
            status_code, status_reason(status_code), body_len, set_cookie_header
        );
    } else {
        hlen = snprintf(
            header, sizeof(header),
            "HTTP/1.1 %d %s\r\n"
            "Content-Type: application/json; charset=utf-8\r\n"
            "Content-Length: %zu\r\n"
            "Cache-Control: no-store\r\n"
            "Connection: close\r\n"
            "\r\n",
            status_code, status_reason(status_code), body_len
        );
    }

    if (hlen > 0) {
        send_all(client, header, (size_t)hlen);
    }
    if (body_len > 0) {
        send_all(client, payload, body_len);
    }
}

void http_send_error(socket_t client, int status_code, const char *message) {
    StrBuf sb;
    sb_init(&sb);
    sb_append(&sb, "{\"error\":");
    sb_append_json_string(&sb, message ? message : "Error");
    sb_append(&sb, "}");
    http_send_json(client, status_code, sb.data ? sb.data : "{\"error\":\"Error\"}");
    sb_free(&sb);
}

static const char *mime_type_for(const char *path) {
    const char *dot = strrchr(path, '.');
    if (!dot) return "application/octet-stream";
    if (strcmp(dot, ".html") == 0) return "text/html; charset=utf-8";
    if (strcmp(dot, ".css")  == 0) return "text/css; charset=utf-8";
    if (strcmp(dot, ".js")   == 0) return "application/javascript; charset=utf-8";
    if (strcmp(dot, ".json") == 0) return "application/json; charset=utf-8";
    if (strcmp(dot, ".svg")  == 0) return "image/svg+xml";
    if (strcmp(dot, ".png")  == 0) return "image/png";
    if (strcmp(dot, ".ico")  == 0) return "image/x-icon";
    return "application/octet-stream";
}

void http_serve_static(socket_t client, const char *public_dir, const char *rel_path) {
    if (!rel_path || strstr(rel_path, "..") != NULL || strchr(rel_path, '\\') != NULL) {
        http_send_error(client, 403, "Forbidden path");
        return;
    }

    const char *clean = rel_path;
    while (*clean == '/') {
        clean++;
    }
    if (*clean == '\0') {
        clean = "index.html";
    }

    char full_path[1024];
    snprintf(full_path, sizeof(full_path), "%s/%s", public_dir, clean);

    FILE *fp = fopen(full_path, "rb");
    if (!fp) {
        /* Fallback to index.html for clean SPA routes like /journal, /todo, /shared */
        if (strchr(clean, '.') == NULL) {
            snprintf(full_path, sizeof(full_path), "%s/index.html", public_dir);
            fp = fopen(full_path, "rb");
        }
    }

    if (!fp) {
        http_send_error(client, 404, "File not found");
        return;
    }

    fseek(fp, 0, SEEK_END);
    long fsize = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    if (fsize < 0) {
        fclose(fp);
        http_send_error(client, 500, "Failed to read file");
        return;
    }

    char *buf = (char *)malloc((size_t)fsize + 1);
    if (!buf) {
        fclose(fp);
        http_send_error(client, 500, "Out of memory");
        return;
    }

    size_t nread = fread(buf, 1, (size_t)fsize, fp);
    fclose(fp);

    http_send_response(client, 200, "OK", mime_type_for(full_path), buf, nread);
    free(buf);
}
