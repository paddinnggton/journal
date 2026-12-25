#ifndef HTTP_H
#define HTTP_H

#include <stddef.h>

#ifdef _WIN32
#include <winsock2.h>
typedef SOCKET socket_t;
#else
typedef int socket_t;
#endif

#define HTTP_MAX_METHOD  16
#define HTTP_MAX_PATH    512
#define HTTP_MAX_QUERY   512
#define HTTP_MAX_HEADER  8192
#define HTTP_MAX_BODY    (256 * 1024)
#define HTTP_MAX_TOKEN   128

typedef struct {
    char   method[HTTP_MAX_METHOD];
    char   path[HTTP_MAX_PATH];
    char   query[HTTP_MAX_QUERY];
    char   session_token[HTTP_MAX_TOKEN];
    char  *body;
    size_t body_len;
} HttpRequest;

int  http_read_request(socket_t client, HttpRequest *req);
void http_free_request(HttpRequest *req);

void http_send_response(socket_t client, int status_code, const char *status_text,
                        const char *content_type, const char *body, size_t body_len);
void http_send_json(socket_t client, int status_code, const char *json_body);
void http_send_json_cookie(socket_t client, int status_code, const char *json_body,
                           const char *set_cookie_header);
void http_send_error(socket_t client, int status_code, const char *message);
void http_serve_static(socket_t client, const char *public_dir, const char *rel_path);

#endif
