#include "routes.h"
#include "auth.h"
#include "db.h"
#include "json.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool parse_id_suffix(const char *path, const char *prefix, int *out_id) {
    size_t plen = strlen(prefix);
    if (strncmp(path, prefix, plen) != 0) {
        return false;
    }
    const char *num = path + plen;
    if (*num == '\0') {
        return false;
    }
    for (const char *p = num; *p; p++) {
        if (!isdigit((unsigned char)*p)) {
            return false;
        }
    }
    *out_id = atoi(num);
    return *out_id > 0;
}

static void trim_inplace(char *s) {
    if (!s) return;
    char *start = s;
    while (*start && isspace((unsigned char)*start)) start++;
    if (start != s) {
        memmove(s, start, strlen(start) + 1);
    }
    size_t len = strlen(s);
    while (len > 0 && isspace((unsigned char)s[len - 1])) {
        s[--len] = '\0';
    }
}

static bool valid_iso_date(const char *s) {
    return s && strlen(s) == 10 && s[4] == '-' && s[7] == '-' &&
           isdigit((unsigned char)s[0]) && isdigit((unsigned char)s[1]) &&
           isdigit((unsigned char)s[2]) && isdigit((unsigned char)s[3]) &&
           isdigit((unsigned char)s[5]) && isdigit((unsigned char)s[6]) &&
           isdigit((unsigned char)s[8]) && isdigit((unsigned char)s[9]);
}

static bool valid_username(const char *s) {
    if (!s) return false;
    size_t len = strlen(s);
    if (len < 2 || len > 32) return false;
    for (size_t i = 0; i < len; i++) {
        unsigned char c = (unsigned char)s[i];
        if (!isalnum(c) && c != '_' && c != '.' && c != '-') {
            return false;
        }
    }
    return true;
}

static void append_user_json(StrBuf *sb, const AuthUser *u) {
    sb_append_fmt(sb, "{\"id\":%d,\"username\":", u->id);
    sb_append_json_string(sb, u->username);
    sb_append(sb, ",\"display_name\":");
    sb_append_json_string(sb, u->display_name);
    sb_append_char(sb, '}');
}

typedef struct {
    char title[256];
    char body[32768];
    char mood[32];
    int  energy;
    char entry_date[32];
    char weather[32];
    char location[128];
    char tags[256];
    char gratitude[512];
    char status[16];
    bool pinned;
    bool is_shared;
    char shared_with[256];
} JournalPayload;

static void parse_journal_payload(const char *json, JournalPayload *out) {
    memset(out, 0, sizeof(*out));
    snprintf(out->mood, sizeof(out->mood), "Calm");
    snprintf(out->status, sizeof(out->status), "published");
    out->energy    = 3;
    out->pinned    = false;
    out->is_shared = false;

    json_get_string(json, "title", out->title, sizeof(out->title));
    json_get_string(json, "body", out->body, sizeof(out->body));
    json_get_string(json, "mood", out->mood, sizeof(out->mood));
    json_get_int(json, "energy", &out->energy);
    json_get_string(json, "entry_date", out->entry_date, sizeof(out->entry_date));
    json_get_string(json, "weather", out->weather, sizeof(out->weather));
    json_get_string(json, "location", out->location, sizeof(out->location));
    json_get_string(json, "tags", out->tags, sizeof(out->tags));
    json_get_string(json, "gratitude", out->gratitude, sizeof(out->gratitude));
    json_get_string(json, "status", out->status, sizeof(out->status));
    json_get_bool(json, "pinned", &out->pinned);
    json_get_bool(json, "is_shared", &out->is_shared);
    json_get_string(json, "shared_with", out->shared_with, sizeof(out->shared_with));

    trim_inplace(out->title);
    trim_inplace(out->body);
    trim_inplace(out->mood);
    trim_inplace(out->entry_date);
    trim_inplace(out->weather);
    trim_inplace(out->location);
    trim_inplace(out->tags);
    trim_inplace(out->gratitude);
    trim_inplace(out->status);
    trim_inplace(out->shared_with);

    if (out->mood[0] == '\0') {
        snprintf(out->mood, sizeof(out->mood), "Calm");
    }
    if (out->energy < 1) out->energy = 1;
    if (out->energy > 5) out->energy = 5;
    if (strcmp(out->status, "draft") != 0 && strcmp(out->status, "published") != 0) {
        snprintf(out->status, sizeof(out->status), "published");
    }
    if (out->entry_date[0] != '\0' && !valid_iso_date(out->entry_date)) {
        out->entry_date[0] = '\0';
    }
}

static JournalInput to_journal_input(const JournalPayload *p) {
    JournalInput in;
    in.title       = p->title;
    in.body        = p->body;
    in.mood        = p->mood;
    in.energy      = p->energy;
    in.entry_date  = p->entry_date;
    in.weather     = p->weather;
    in.location    = p->location;
    in.tags        = p->tags;
    in.gratitude   = p->gratitude;
    in.status      = p->status;
    in.pinned      = p->pinned;
    in.is_shared   = p->is_shared;
    in.shared_with = p->shared_with;
    return in;
}

static bool require_auth(socket_t client, const HttpRequest *req, AuthUser *out_user) {
    if (!db_session_lookup(req->session_token, out_user)) {
        http_send_error(client, 401, "Sign in required");
        return false;
    }
    return true;
}

void routes_handle(socket_t client, const HttpRequest *req, const char *public_dir) {
    const char *m = req->method;
    const char *p = req->path;

    /* Health endpoint */
    if (strcmp(p, "/api/health") == 0 && strcmp(m, "GET") == 0) {
        http_send_json(client, 200, "{\"status\":\"ok\",\"runtime\":\"C11 + SQLite3\"}");
        return;
    }

    /* ==================== AUTH ENDPOINTS ==================== */

    if (strcmp(p, "/api/auth/me") == 0 && strcmp(m, "GET") == 0) {
        AuthUser user;
        if (db_session_lookup(req->session_token, &user)) {
            StrBuf sb;
            sb_init(&sb);
            sb_append(&sb, "{\"authenticated\":true,\"user\":");
            append_user_json(&sb, &user);
            sb_append_char(&sb, '}');
            http_send_json(client, 200, sb.data);
            sb_free(&sb);
        } else {
            http_send_json(client, 200, "{\"authenticated\":false,\"user\":null}");
        }
        return;
    }

    if (strcmp(p, "/api/auth/register") == 0 && strcmp(m, "POST") == 0) {
        char username[64]     = {0};
        char display_name[96] = {0};
        char password[128]    = {0};

        json_get_string(req->body, "username", username, sizeof(username));
        json_get_string(req->body, "display_name", display_name, sizeof(display_name));
        json_get_string(req->body, "password", password, sizeof(password));
        trim_inplace(username);
        trim_inplace(display_name);

        if (!valid_username(username)) {
            http_send_error(client, 400, "Username must be 2-32 characters (letters, numbers, _, ., -)");
            return;
        }
        if (strlen(password) < 6) {
            http_send_error(client, 400, "Password must be at least 6 characters");
            return;
        }

        AuthUser user;
        char recovery_key[DB_RECOVERY_KEY_LEN] = {0};
        bool taken = false;
        if (!db_user_register(username, display_name, password, &user, recovery_key, &taken)) {
            http_send_error(client, 500, "Failed to create account");
            return;
        }
        if (taken) {
            http_send_error(client, 409, "That username is already taken");
            return;
        }

        char token[AUTH_TOKEN_HEX_LEN];
        if (!db_session_create(user.id, token, sizeof(token))) {
            http_send_error(client, 500, "Failed to create session");
            return;
        }

        char cookie[256];
        snprintf(cookie, sizeof(cookie),
                 "daybook_session=%s; Path=/; HttpOnly; SameSite=Lax; Max-Age=2592000",
                 token);

        StrBuf sb;
        sb_init(&sb);
        sb_append(&sb, "{\"user\":");
        append_user_json(&sb, &user);
        sb_append(&sb, ",\"recovery_key\":");
        sb_append_json_string(&sb, recovery_key);
        sb_append_char(&sb, '}');
        http_send_json_cookie(client, 201, sb.data, cookie);
        sb_free(&sb);
        return;
    }

    if (strcmp(p, "/api/auth/reset-password") == 0 && strcmp(m, "POST") == 0) {
        char username[64]                    = {0};
        char recovery_key[DB_RECOVERY_KEY_LEN] = {0};
        char new_password[128]               = {0};

        json_get_string(req->body, "username", username, sizeof(username));
        json_get_string(req->body, "recovery_key", recovery_key, sizeof(recovery_key));
        json_get_string(req->body, "new_password", new_password, sizeof(new_password));
        trim_inplace(username);
        trim_inplace(recovery_key);

        if (username[0] == '\0' || recovery_key[0] == '\0') {
            http_send_error(client, 400, "Username and recovery key are required");
            return;
        }
        if (strlen(new_password) < 6) {
            http_send_error(client, 400, "New password must be at least 6 characters");
            return;
        }

        char next_key[DB_RECOVERY_KEY_LEN] = {0};
        bool valid = false;
        if (!db_user_reset_with_recovery(username, recovery_key, new_password, next_key, &valid)) {
            http_send_error(client, 500, "Failed to reset password");
            return;
        }
        if (!valid) {
            http_send_error(client, 401, "Invalid username or recovery key");
            return;
        }

        StrBuf sb;
        sb_init(&sb);
        sb_append(&sb, "{\"ok\":true,\"recovery_key\":");
        sb_append_json_string(&sb, next_key);
        sb_append_char(&sb, '}');
        http_send_json(client, 200, sb.data);
        sb_free(&sb);
        return;
    }

    if (strcmp(p, "/api/auth/login") == 0 && strcmp(m, "POST") == 0) {
        char username[64]  = {0};
        char password[128] = {0};

        json_get_string(req->body, "username", username, sizeof(username));
        json_get_string(req->body, "password", password, sizeof(password));
        trim_inplace(username);

        if (username[0] == '\0' || password[0] == '\0') {
            http_send_error(client, 400, "Username and password are required");
            return;
        }

        AuthUser user;
        bool valid = false;
        if (!db_user_authenticate(username, password, &user, &valid)) {
            http_send_error(client, 500, "Authentication error");
            return;
        }
        if (!valid) {
            http_send_error(client, 401, "Invalid username or password");
            return;
        }

        char token[AUTH_TOKEN_HEX_LEN];
        if (!db_session_create(user.id, token, sizeof(token))) {
            http_send_error(client, 500, "Failed to create session");
            return;
        }

        char cookie[256];
        snprintf(cookie, sizeof(cookie),
                 "daybook_session=%s; Path=/; HttpOnly; SameSite=Lax; Max-Age=2592000",
                 token);

        StrBuf sb;
        sb_init(&sb);
        sb_append(&sb, "{\"user\":");
        append_user_json(&sb, &user);
        sb_append_char(&sb, '}');
        http_send_json_cookie(client, 200, sb.data, cookie);
        sb_free(&sb);
        return;
    }

    if (strcmp(p, "/api/auth/logout") == 0 && strcmp(m, "POST") == 0) {
        db_session_delete(req->session_token);
        http_send_json_cookie(client, 200, "{\"ok\":true}",
                              "daybook_session=; Path=/; HttpOnly; SameSite=Lax; Max-Age=0");
        return;
    }

    /* List other registered usernames for opt-in sharing picker */
    if (strcmp(p, "/api/users") == 0 && strcmp(m, "GET") == 0) {
        AuthUser user;
        if (!require_auth(client, req, &user)) return;
        StrBuf out;
        sb_init(&out);
        if (!db_users_list_others(user.id, &out)) {
            sb_free(&out);
            http_send_error(client, 500, "Database error");
            return;
        }
        http_send_json(client, 200, out.data);
        sb_free(&out);
        return;
    }

    /* ==================== SHARED JOURNAL FEED ==================== */

    if (strcmp(p, "/api/journal/shared") == 0 && strcmp(m, "GET") == 0) {
        AuthUser user;
        if (!require_auth(client, req, &user)) return;
        StrBuf out;
        sb_init(&out);
        if (!db_journal_list_shared_with(user.id, user.username, &out)) {
            sb_free(&out);
            http_send_error(client, 500, "Database error");
            return;
        }
        http_send_json(client, 200, out.data);
        sb_free(&out);
        return;
    }

    /* ==================== OWN JOURNAL COLLECTION ==================== */

    if (strcmp(p, "/api/journal") == 0) {
        AuthUser user;
        if (!require_auth(client, req, &user)) return;

        if (strcmp(m, "GET") == 0) {
            StrBuf out;
            sb_init(&out);
            if (!db_journal_list_own(user.id, &out)) {
                sb_free(&out);
                http_send_error(client, 500, "Database error");
                return;
            }
            http_send_json(client, 200, out.data);
            sb_free(&out);
            return;
        }
        if (strcmp(m, "POST") == 0) {
            JournalPayload *jp = (JournalPayload *)malloc(sizeof(JournalPayload));
            if (!jp) {
                http_send_error(client, 500, "Out of memory");
                return;
            }
            parse_journal_payload(req->body, jp);

            bool has_any_content =
                jp->title[0] != '\0' || jp->body[0] != '\0' ||
                jp->gratitude[0] != '\0' || jp->tags[0] != '\0' ||
                strcmp(jp->status, "draft") == 0;

            if (!has_any_content) {
                free(jp);
                http_send_error(client, 400, "Add a title, reflection, gratitude note, or save as a mood draft");
                return;
            }
            if (jp->title[0] == '\0') {
                if (strcmp(jp->status, "draft") == 0) {
                    snprintf(jp->title, sizeof(jp->title), "%s mood draft", jp->mood);
                } else {
                    snprintf(jp->title, sizeof(jp->title), "%s reflection", jp->mood);
                }
            }

            JournalInput in = to_journal_input(jp);
            StrBuf out;
            sb_init(&out);
            bool ok = db_journal_create(user.id, &in, &out);
            free(jp);

            if (!ok) {
                sb_free(&out);
                http_send_error(client, 500, "Failed to save journal entry");
                return;
            }
            http_send_json(client, 201, out.data);
            sb_free(&out);
            return;
        }
        http_send_error(client, 405, "Method not allowed");
        return;
    }

    /* Own journal item: PUT / PATCH / DELETE /api/journal/:id */
    int id = 0;
    if (parse_id_suffix(p, "/api/journal/", &id)) {
        AuthUser user;
        if (!require_auth(client, req, &user)) return;

        if (strcmp(m, "PUT") == 0) {
            JournalPayload *jp = (JournalPayload *)malloc(sizeof(JournalPayload));
            if (!jp) {
                http_send_error(client, 500, "Out of memory");
                return;
            }
            parse_journal_payload(req->body, jp);

            if (jp->title[0] == '\0') {
                if (strcmp(jp->status, "draft") == 0) {
                    snprintf(jp->title, sizeof(jp->title), "%s mood draft", jp->mood);
                } else {
                    snprintf(jp->title, sizeof(jp->title), "%s reflection", jp->mood);
                }
            }

            JournalInput in = to_journal_input(jp);
            StrBuf out;
            sb_init(&out);
            bool found = false;
            bool ok = db_journal_update(user.id, id, &in, &out, &found);
            free(jp);

            if (!ok) {
                sb_free(&out);
                http_send_error(client, 500, "Failed to update journal entry");
                return;
            }
            if (!found) {
                sb_free(&out);
                http_send_error(client, 404, "Journal entry not found");
                return;
            }
            http_send_json(client, 200, out.data);
            sb_free(&out);
            return;
        }
        if (strcmp(m, "PATCH") == 0) {
            char status[16]       = {0};
            char shared_with[256] = {0};
            bool pinned           = false;
            bool is_shared        = false;

            JournalPatch patch;
            memset(&patch, 0, sizeof(patch));
            patch.has_status      = json_get_string(req->body, "status", status, sizeof(status));
            patch.has_pinned      = json_get_bool(req->body, "pinned", &pinned);
            patch.has_is_shared   = json_get_bool(req->body, "is_shared", &is_shared);
            patch.has_shared_with = json_get_string(req->body, "shared_with", shared_with, sizeof(shared_with));

            if (patch.has_status) {
                trim_inplace(status);
                if (strcmp(status, "draft") != 0 && strcmp(status, "published") != 0) {
                    http_send_error(client, 400, "Status must be 'draft' or 'published'");
                    return;
                }
                patch.status = status;
            }
            if (patch.has_shared_with) {
                trim_inplace(shared_with);
                patch.shared_with = shared_with;
            }
            patch.pinned    = pinned;
            patch.is_shared = is_shared;

            StrBuf out;
            sb_init(&out);
            bool found = false;
            if (!db_journal_patch(user.id, id, &patch, &out, &found)) {
                sb_free(&out);
                http_send_error(client, 500, "Failed to update journal entry");
                return;
            }
            if (!found) {
                sb_free(&out);
                http_send_error(client, 404, "Journal entry not found");
                return;
            }
            http_send_json(client, 200, out.data);
            sb_free(&out);
            return;
        }
        if (strcmp(m, "DELETE") == 0) {
            bool found = false;
            if (!db_journal_delete(user.id, id, &found)) {
                http_send_error(client, 500, "Failed to delete journal entry");
                return;
            }
            if (!found) {
                http_send_error(client, 404, "Journal entry not found");
                return;
            }
            http_send_json(client, 200, "{\"deleted\":true}");
            return;
        }
        http_send_error(client, 405, "Method not allowed");
        return;
    }

    /* ==================== PRIVATE TODO ENDPOINTS ==================== */

    if (strcmp(p, "/api/todos") == 0) {
        AuthUser user;
        if (!require_auth(client, req, &user)) return;

        if (strcmp(m, "GET") == 0) {
            StrBuf out;
            sb_init(&out);
            if (!db_todo_list(user.id, &out)) {
                sb_free(&out);
                http_send_error(client, 500, "Database error");
                return;
            }
            http_send_json(client, 200, out.data);
            sb_free(&out);
            return;
        }
        if (strcmp(m, "POST") == 0) {
            char title[512]   = {0};
            char notes[1024]  = {0};
            char priority[32] = "normal";
            char category[64] = "General";
            char due_date[32] = {0};

            json_get_string(req->body, "title", title, sizeof(title));
            json_get_string(req->body, "notes", notes, sizeof(notes));
            json_get_string(req->body, "priority", priority, sizeof(priority));
            json_get_string(req->body, "category", category, sizeof(category));
            json_get_string(req->body, "due_date", due_date, sizeof(due_date));

            trim_inplace(title);
            trim_inplace(notes);
            trim_inplace(priority);
            trim_inplace(category);
            trim_inplace(due_date);

            if (title[0] == '\0') {
                http_send_error(client, 400, "Task title is required");
                return;
            }
            if (strcmp(priority, "low") != 0 && strcmp(priority, "normal") != 0 && strcmp(priority, "high") != 0) {
                snprintf(priority, sizeof(priority), "normal");
            }
            if (category[0] == '\0') {
                snprintf(category, sizeof(category), "General");
            }
            if (due_date[0] != '\0' && !valid_iso_date(due_date)) {
                due_date[0] = '\0';
            }

            TodoInput in;
            in.title    = title;
            in.notes    = notes;
            in.priority = priority;
            in.category = category;
            in.due_date = due_date;

            StrBuf out;
            sb_init(&out);
            if (!db_todo_create(user.id, &in, &out)) {
                sb_free(&out);
                http_send_error(client, 500, "Failed to create task");
                return;
            }
            http_send_json(client, 201, out.data);
            sb_free(&out);
            return;
        }
        http_send_error(client, 405, "Method not allowed");
        return;
    }

    if (strcmp(p, "/api/todos/completed") == 0 && strcmp(m, "DELETE") == 0) {
        AuthUser user;
        if (!require_auth(client, req, &user)) return;
        int deleted = 0;
        if (!db_todo_clear_completed(user.id, &deleted)) {
            http_send_error(client, 500, "Failed to clear completed tasks");
            return;
        }
        char resp[64];
        snprintf(resp, sizeof(resp), "{\"deleted\":%d}", deleted);
        http_send_json(client, 200, resp);
        return;
    }

    if (parse_id_suffix(p, "/api/todos/", &id)) {
        AuthUser user;
        if (!require_auth(client, req, &user)) return;

        if (strcmp(m, "PATCH") == 0 || strcmp(m, "PUT") == 0) {
            char title[512]   = {0};
            char notes[1024]  = {0};
            char priority[32] = {0};
            char category[64] = {0};
            char due_date[32] = {0};
            bool completed    = false;

            TodoPatch patch;
            memset(&patch, 0, sizeof(patch));

            patch.has_title     = json_get_string(req->body, "title", title, sizeof(title));
            patch.has_notes     = json_get_string(req->body, "notes", notes, sizeof(notes));
            patch.has_priority  = json_get_string(req->body, "priority", priority, sizeof(priority));
            patch.has_category  = json_get_string(req->body, "category", category, sizeof(category));
            patch.has_due_date  = json_get_string(req->body, "due_date", due_date, sizeof(due_date));
            patch.has_completed = json_get_bool(req->body, "completed", &completed);

            if (patch.has_title) {
                trim_inplace(title);
                if (title[0] == '\0') {
                    http_send_error(client, 400, "Task title cannot be empty");
                    return;
                }
                patch.title = title;
            }
            if (patch.has_notes) {
                trim_inplace(notes);
                patch.notes = notes;
            }
            if (patch.has_priority) {
                trim_inplace(priority);
                if (strcmp(priority, "low") != 0 && strcmp(priority, "normal") != 0 && strcmp(priority, "high") != 0) {
                    snprintf(priority, sizeof(priority), "normal");
                }
                patch.priority = priority;
            }
            if (patch.has_category) {
                trim_inplace(category);
                if (category[0] == '\0') {
                    snprintf(category, sizeof(category), "General");
                }
                patch.category = category;
            }
            if (patch.has_due_date) {
                trim_inplace(due_date);
                if (due_date[0] != '\0' && !valid_iso_date(due_date)) {
                    due_date[0] = '\0';
                }
                patch.due_date = due_date;
            }
            patch.completed = completed;

            StrBuf out;
            sb_init(&out);
            bool found = false;
            if (!db_todo_update(user.id, id, &patch, &out, &found)) {
                sb_free(&out);
                http_send_error(client, 500, "Failed to update task");
                return;
            }
            if (!found) {
                sb_free(&out);
                http_send_error(client, 404, "Task not found");
                return;
            }
            http_send_json(client, 200, out.data);
            sb_free(&out);
            return;
        }
        if (strcmp(m, "DELETE") == 0) {
            bool found = false;
            if (!db_todo_delete(user.id, id, &found)) {
                http_send_error(client, 500, "Failed to delete task");
                return;
            }
            if (!found) {
                http_send_error(client, 404, "Task not found");
                return;
            }
            http_send_json(client, 200, "{\"deleted\":true}");
            return;
        }
        http_send_error(client, 405, "Method not allowed");
        return;
    }

    /* ==================== TRASH / RECOVERY ENDPOINTS ==================== */

    if (strcmp(p, "/api/trash") == 0) {
        AuthUser user;
        if (!require_auth(client, req, &user)) return;

        if (strcmp(m, "GET") == 0) {
            StrBuf out;
            sb_init(&out);
            if (!db_trash_list(user.id, &out)) {
                sb_free(&out);
                http_send_error(client, 500, "Database error");
                return;
            }
            http_send_json(client, 200, out.data);
            sb_free(&out);
            return;
        }
        if (strcmp(m, "DELETE") == 0) {
            if (!db_trash_empty(user.id)) {
                http_send_error(client, 500, "Failed to empty trash");
                return;
            }
            http_send_json(client, 200, "{\"emptied\":true}");
            return;
        }
        http_send_error(client, 405, "Method not allowed");
        return;
    }

    if (strncmp(p, "/api/trash/journal/", 19) == 0) {
        AuthUser user;
        if (!require_auth(client, req, &user)) return;

        const char *rest = p + 19;
        const char *restore_suffix = strstr(rest, "/restore");
        if (restore_suffix && strcmp(restore_suffix, "/restore") == 0 && strcmp(m, "POST") == 0) {
            char idbuf[32] = {0};
            size_t ilen = (size_t)(restore_suffix - rest);
            if (ilen > 0 && ilen < sizeof(idbuf)) {
                memcpy(idbuf, rest, ilen);
                int tid = atoi(idbuf);
                if (tid > 0) {
                    bool found = false;
                    if (!db_trash_restore_journal(user.id, tid, &found)) {
                        http_send_error(client, 500, "Failed to restore entry");
                        return;
                    }
                    if (!found) {
                        http_send_error(client, 404, "Trashed entry not found");
                        return;
                    }
                    http_send_json(client, 200, "{\"restored\":true}");
                    return;
                }
            }
        } else if (parse_id_suffix(p, "/api/trash/journal/", &id) && strcmp(m, "DELETE") == 0) {
            bool found = false;
            if (!db_trash_purge_journal(user.id, id, &found)) {
                http_send_error(client, 500, "Failed to permanently delete entry");
                return;
            }
            if (!found) {
                http_send_error(client, 404, "Trashed entry not found");
                return;
            }
            http_send_json(client, 200, "{\"purged\":true}");
            return;
        }
        http_send_error(client, 400, "Invalid trash request");
        return;
    }

    if (strncmp(p, "/api/trash/todos/", 17) == 0) {
        AuthUser user;
        if (!require_auth(client, req, &user)) return;

        const char *rest = p + 17;
        const char *restore_suffix = strstr(rest, "/restore");
        if (restore_suffix && strcmp(restore_suffix, "/restore") == 0 && strcmp(m, "POST") == 0) {
            char idbuf[32] = {0};
            size_t ilen = (size_t)(restore_suffix - rest);
            if (ilen > 0 && ilen < sizeof(idbuf)) {
                memcpy(idbuf, rest, ilen);
                int tid = atoi(idbuf);
                if (tid > 0) {
                    bool found = false;
                    if (!db_trash_restore_todo(user.id, tid, &found)) {
                        http_send_error(client, 500, "Failed to restore task");
                        return;
                    }
                    if (!found) {
                        http_send_error(client, 404, "Trashed task not found");
                        return;
                    }
                    http_send_json(client, 200, "{\"restored\":true}");
                    return;
                }
            }
        } else if (parse_id_suffix(p, "/api/trash/todos/", &id) && strcmp(m, "DELETE") == 0) {
            bool found = false;
            if (!db_trash_purge_todo(user.id, id, &found)) {
                http_send_error(client, 500, "Failed to permanently delete task");
                return;
            }
            if (!found) {
                http_send_error(client, 404, "Trashed task not found");
                return;
            }
            http_send_json(client, 200, "{\"purged\":true}");
            return;
        }
        http_send_error(client, 400, "Invalid trash request");
        return;
    }

    /* ==================== LEGACY CONTACT & PERSONAL EXPORT ==================== */

    if (strcmp(p, "/api/account/legacy") == 0) {
        AuthUser user;
        if (!require_auth(client, req, &user)) return;

        if (strcmp(m, "GET") == 0) {
            StrBuf out;
            sb_init(&out);
            if (!db_legacy_get_settings(user.id, user.username, &out)) {
                sb_free(&out);
                http_send_error(client, 500, "Database error");
                return;
            }
            http_send_json(client, 200, out.data);
            sb_free(&out);
            return;
        }
        if (strcmp(m, "PUT") == 0) {
            bool enabled            = false;
            char contact[64]        = {0};
            char legacy_note[512]   = {0};

            json_get_bool(req->body, "legacy_enabled", &enabled);
            json_get_string(req->body, "legacy_contact_username", contact, sizeof(contact));
            json_get_string(req->body, "legacy_note", legacy_note, sizeof(legacy_note));
            trim_inplace(contact);
            trim_inplace(legacy_note);

            char err_msg[256] = {0};
            if (!db_legacy_update_settings(user.id, user.username, enabled, contact, legacy_note,
                                           err_msg, sizeof(err_msg))) {
                http_send_error(client, 400, err_msg[0] ? err_msg : "Failed to update legacy contact");
                return;
            }

            StrBuf out;
            sb_init(&out);
            if (!db_legacy_get_settings(user.id, user.username, &out)) {
                sb_free(&out);
                http_send_error(client, 500, "Database error");
                return;
            }
            http_send_json(client, 200, out.data);
            sb_free(&out);
            return;
        }
        http_send_error(client, 405, "Method not allowed");
        return;
    }

    if (strncmp(p, "/api/legacy/", 12) == 0 && strcmp(m, "GET") == 0) {
        AuthUser user;
        if (!require_auth(client, req, &user)) return;

        const char *rest = p + 12;
        const char *suffix = strstr(rest, "/entries");
        if (suffix && strcmp(suffix, "/entries") == 0) {
            char owner_uname[64] = {0};
            size_t ulen = (size_t)(suffix - rest);
            if (ulen > 0 && ulen < sizeof(owner_uname)) {
                memcpy(owner_uname, rest, ulen);
                StrBuf out;
                sb_init(&out);
                bool authorized = false;
                if (!db_legacy_list_entries(user.username, owner_uname, &out, &authorized)) {
                    sb_free(&out);
                    http_send_error(client, 500, "Database error");
                    return;
                }
                if (!authorized) {
                    sb_free(&out);
                    http_send_error(client, 403, "Legacy access has not been granted by this user");
                    return;
                }
                http_send_json(client, 200, out.data);
                sb_free(&out);
                return;
            }
        }
        http_send_error(client, 400, "Invalid legacy archive request");
        return;
    }

    /* Unknown API route */
    if (strncmp(p, "/api/", 5) == 0) {
        http_send_error(client, 404, "API route not found");
        return;
    }

    /* Static frontend files */
    if (strcmp(m, "GET") == 0) {
        http_serve_static(client, public_dir, p);
        return;
    }

    http_send_error(client, 405, "Method not allowed");
}
