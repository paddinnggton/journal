#include "db.h"
#include "http.h"
#include "routes.h"

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <direct.h>
#include <process.h>
#include <winsock2.h>
#include <ws2tcpip.h>
#define CLOSE_SOCKET(s) closesocket(s)
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <pthread.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <unistd.h>
#define CLOSE_SOCKET(s) close(s)
#define INVALID_SOCKET (-1)
#endif

typedef struct {
    socket_t    client;
    const char *public_dir;
} ClientJob;

static volatile sig_atomic_t g_running = 1;
static socket_t g_server_sock = INVALID_SOCKET;

static void handle_signal(int sig) {
    (void)sig;
    g_running = 0;
    if (g_server_sock != INVALID_SOCKET) {
        CLOSE_SOCKET(g_server_sock);
        g_server_sock = INVALID_SOCKET;
    }
}

static void handle_client(ClientJob *job) {
    socket_t client = job->client;

#ifdef _WIN32
    DWORD timeout_ms = 5000;
    setsockopt(client, SOL_SOCKET, SO_RCVTIMEO, (const char *)&timeout_ms, sizeof(timeout_ms));
    setsockopt(client, SOL_SOCKET, SO_SNDTIMEO, (const char *)&timeout_ms, sizeof(timeout_ms));
#else
    struct timeval tv = {5, 0};
    setsockopt(client, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    setsockopt(client, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
#endif

    HttpRequest req;
    if (http_read_request(client, &req) == 0) {
        printf("[%s] %s\n", req.method, req.path);
        routes_handle(client, &req, job->public_dir);
        http_free_request(&req);
    }

    CLOSE_SOCKET(client);
    free(job);
}

#ifdef _WIN32
static unsigned __stdcall client_thread(void *arg) {
    handle_client((ClientJob *)arg);
    return 0;
}
#else
static void *client_thread(void *arg) {
    handle_client((ClientJob *)arg);
    return NULL;
}
#endif

static void ensure_parent_dir(const char *path) {
    char dir[512];
    snprintf(dir, sizeof(dir), "%s", path);
    char *slash = strrchr(dir, '/');
    char *bslash = strrchr(dir, '\\');
    char *sep = (slash > bslash) ? slash : bslash;
    if (!sep || sep == dir) {
        return;
    }
    *sep = '\0';
#ifdef _WIN32
    _mkdir(dir);
#else
    mkdir(dir, 0755);
#endif
}

int main(int argc, char **argv) {
    setvbuf(stdout, NULL, _IONBF, 0);
    setvbuf(stderr, NULL, _IONBF, 0);

    int port = 8080;
    const char *env_port = getenv("PORT");
    if (env_port && *env_port) {
        int p = atoi(env_port);
        if (p > 0 && p <= 65535) port = p;
    }
    if (argc > 1) {
        int p = atoi(argv[1]);
        if (p > 0 && p <= 65535) port = p;
    }

    const char *host = getenv("HOST");
    if (!host || !*host) {
        host = "127.0.0.1";
    }

    const char *db_path = getenv("DB_PATH");
    if (!db_path || !*db_path) {
        db_path = "data/app.db";
    }

    ensure_parent_dir(db_path);
    if (!db_init(db_path)) {
        fprintf(stderr, "Failed to initialize SQLite database at %s.\n", db_path);
        return 1;
    }

    /* Admin CLI password reset: journal_todo --reset-password <username> <new_password> */
    if (argc >= 2 && strcmp(argv[1], "--reset-password") == 0) {
        if (argc < 4) {
            fprintf(stderr, "Usage: %s --reset-password <username> <new_password>\n", argv[0]);
            db_close();
            return 1;
        }
        const char *target_user = argv[2];
        const char *new_pass    = argv[3];
        if (strlen(new_pass) < 6) {
            fprintf(stderr, "New password must be at least 6 characters.\n");
            db_close();
            return 1;
        }
        char new_rec_key[DB_RECOVERY_KEY_LEN] = {0};
        bool found = false;
        if (!db_user_admin_reset_password(target_user, new_pass, new_rec_key, &found)) {
            fprintf(stderr, "Database error while resetting password.\n");
            db_close();
            return 1;
        }
        if (!found) {
            fprintf(stderr, "User '%s' not found.\n", target_user);
            db_close();
            return 1;
        }
        printf("Password reset for '%s'. Old sessions were signed out.\n", target_user);
        printf("New recovery key (give this to the user): %s\n", new_rec_key);
        db_close();
        return 0;
    }

#ifdef _WIN32
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        fprintf(stderr, "WSAStartup failed.\n");
        db_close();
        return 1;
    }
#else
    signal(SIGPIPE, SIG_IGN);
#endif

    signal(SIGINT, handle_signal);
    signal(SIGTERM, handle_signal);

    g_server_sock = socket(AF_INET, SOCK_STREAM, 0);
    if (g_server_sock == INVALID_SOCKET) {
        fprintf(stderr, "Failed to create socket.\n");
        db_close();
        return 1;
    }

    int opt = 1;
    setsockopt(g_server_sock, SOL_SOCKET, SO_REUSEADDR, (const char *)&opt, sizeof(opt));

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port   = htons((unsigned short)port);
    if (strcmp(host, "0.0.0.0") == 0) {
        addr.sin_addr.s_addr = htonl(INADDR_ANY);
    } else if (inet_pton(AF_INET, host, &addr.sin_addr) != 1) {
        addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        host = "127.0.0.1";
    }

    if (bind(g_server_sock, (struct sockaddr *)&addr, sizeof(addr)) != 0) {
        fprintf(stderr, "Failed to bind %s:%d (port may already be in use).\n", host, port);
        CLOSE_SOCKET(g_server_sock);
        db_close();
        return 1;
    }

    if (listen(g_server_sock, 64) != 0) {
        fprintf(stderr, "Failed to listen on port %d.\n", port);
        CLOSE_SOCKET(g_server_sock);
        db_close();
        return 1;
    }

    printf("Journal & To-Do server (C11 + SQLite3) listening at http://%s:%d (db: %s)\n",
           host, port, db_path);

    while (g_running) {
        struct sockaddr_in caddr;
        socklen_t clen = sizeof(caddr);
        socket_t client = accept(g_server_sock, (struct sockaddr *)&caddr, &clen);
        if (client == INVALID_SOCKET) {
            if (!g_running) break;
            continue;
        }

        ClientJob *job = (ClientJob *)malloc(sizeof(ClientJob));
        if (!job) {
            CLOSE_SOCKET(client);
            continue;
        }
        job->client     = client;
        job->public_dir = "public";

#ifdef _WIN32
        uintptr_t th = _beginthreadex(NULL, 0, client_thread, job, 0, NULL);
        if (th == 0) {
            handle_client(job);
        } else {
            CloseHandle((HANDLE)th);
        }
#else
        pthread_t tid;
        if (pthread_create(&tid, NULL, client_thread, job) == 0) {
            pthread_detach(tid);
        } else {
            handle_client(job);
        }
#endif
    }

    if (g_server_sock != INVALID_SOCKET) {
        CLOSE_SOCKET(g_server_sock);
    }
    db_close();
#ifdef _WIN32
    WSACleanup();
#endif
    printf("Server stopped.\n");
    return 0;
}
