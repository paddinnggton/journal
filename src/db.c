#include "db.h"
#include "auth.h"

#include <ctype.h>
#include <sqlite3.h>
#include <stdio.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
static CRITICAL_SECTION g_db_lock;
#define DB_LOCK()   EnterCriticalSection(&g_db_lock)
#define DB_UNLOCK() LeaveCriticalSection(&g_db_lock)
#else
#include <pthread.h>
static pthread_mutex_t g_db_lock = PTHREAD_MUTEX_INITIALIZER;
#define DB_LOCK()   pthread_mutex_lock(&g_db_lock)
#define DB_UNLOCK() pthread_mutex_unlock(&g_db_lock)
#endif

static sqlite3 *g_db = NULL;

static const char *col_str(sqlite3_stmt *stmt, int idx, const char *fallback) {
    const unsigned char *txt = sqlite3_column_text(stmt, idx);
    return txt ? (const char *)txt : fallback;
}

static bool generate_recovery_key(char out_key[DB_RECOVERY_KEY_LEN]) {
    char hex[16];
    if (!auth_random_hex(hex, 6)) {
        return false;
    }
    for (int i = 0; i < 12; i++) {
        hex[i] = (char)toupper((unsigned char)hex[i]);
    }
    snprintf(out_key, DB_RECOVERY_KEY_LEN, "DBK-%.4s-%.4s-%.4s", hex, hex + 4, hex + 8);
    return true;
}

static void normalize_recovery_key(const char *raw, char out[DB_RECOVERY_KEY_LEN]) {
    size_t w = 0;
    if (raw) {
        for (const char *p = raw; *p && w + 1 < DB_RECOVERY_KEY_LEN; p++) {
            if (!isspace((unsigned char)*p)) {
                out[w++] = (char)toupper((unsigned char)*p);
            }
        }
    }
    out[w] = '\0';
}

static bool username_matches_csv(const char *csv, const char *username) {
    if (!csv || !*csv) return true;
    if (!username || !*username) return false;

    size_t ulen = strlen(username);
    const char *p = csv;
    while (*p) {
        while (*p && (*p == ',' || isspace((unsigned char)*p) || *p == '@')) p++;
        if (!*p) break;
        const char *start = p;
        while (*p && *p != ',') p++;
        const char *end = p;
        while (end > start && isspace((unsigned char)end[-1])) end--;

        if ((size_t)(end - start) == ulen) {
            bool eq = true;
            for (size_t i = 0; i < ulen; i++) {
                if (tolower((unsigned char)start[i]) != tolower((unsigned char)username[i])) {
                    eq = false;
                    break;
                }
            }
            if (eq) return true;
        }
        if (*p == ',') p++;
    }
    return false;
}

static void append_journal_row(StrBuf *sb, sqlite3_stmt *stmt) {
    int id                   = sqlite3_column_int(stmt, 0);
    const char *title        = col_str(stmt, 1, "");
    const char *body         = col_str(stmt, 2, "");
    const char *mood         = col_str(stmt, 3, "Calm");
    int energy               = sqlite3_column_int(stmt, 4);
    const char *entry_date   = col_str(stmt, 5, "");
    const char *weather      = col_str(stmt, 6, "");
    const char *location     = col_str(stmt, 7, "");
    const char *tags         = col_str(stmt, 8, "");
    const char *gratitude    = col_str(stmt, 9, "");
    const char *status       = col_str(stmt, 10, "published");
    int pinned               = sqlite3_column_int(stmt, 11);
    int is_shared            = sqlite3_column_int(stmt, 12);
    const char *shared_with  = col_str(stmt, 13, "");
    const char *created_at   = col_str(stmt, 14, "");
    const char *updated_at   = col_str(stmt, 15, "");
    const char *author_user  = col_str(stmt, 16, "");
    const char *author_name  = col_str(stmt, 17, "");
    const char *deleted_at   = col_str(stmt, 18, "");

    if (energy < 1 || energy > 5) energy = 3;

    sb_append_fmt(sb, "{\"id\":%d,\"title\":", id);
    sb_append_json_string(sb, title);
    sb_append(sb, ",\"body\":");
    sb_append_json_string(sb, body);
    sb_append(sb, ",\"mood\":");
    sb_append_json_string(sb, mood);
    sb_append_fmt(sb, ",\"energy\":%d,\"entry_date\":", energy);
    sb_append_json_string(sb, entry_date);
    sb_append(sb, ",\"weather\":");
    sb_append_json_string(sb, weather);
    sb_append(sb, ",\"location\":");
    sb_append_json_string(sb, location);
    sb_append(sb, ",\"tags\":");
    sb_append_json_string(sb, tags);
    sb_append(sb, ",\"gratitude\":");
    sb_append_json_string(sb, gratitude);
    sb_append(sb, ",\"status\":");
    sb_append_json_string(sb, status);
    sb_append_fmt(sb, ",\"pinned\":%s,\"is_shared\":%s,\"shared_with\":",
                  pinned ? "true" : "false", is_shared ? "true" : "false");
    sb_append_json_string(sb, shared_with);
    sb_append(sb, ",\"created_at\":");
    sb_append_json_string(sb, created_at);
    sb_append(sb, ",\"updated_at\":");
    sb_append_json_string(sb, updated_at);
    sb_append(sb, ",\"author_username\":");
    sb_append_json_string(sb, author_user);
    sb_append(sb, ",\"author_name\":");
    sb_append_json_string(sb, author_name);
    sb_append(sb, ",\"deleted_at\":");
    sb_append_json_string(sb, deleted_at);
    sb_append_char(sb, '}');
}

static void append_todo_row(StrBuf *sb, sqlite3_stmt *stmt) {
    int id                   = sqlite3_column_int(stmt, 0);
    const char *title        = col_str(stmt, 1, "");
    const char *notes        = col_str(stmt, 2, "");
    const char *priority     = col_str(stmt, 3, "normal");
    const char *category     = col_str(stmt, 4, "General");
    const char *due_date     = col_str(stmt, 5, "");
    int completed            = sqlite3_column_int(stmt, 6);
    const char *completed_at = col_str(stmt, 7, "");
    const char *created_at   = col_str(stmt, 8, "");
    const char *deleted_at   = col_str(stmt, 9, "");

    sb_append_fmt(sb, "{\"id\":%d,\"title\":", id);
    sb_append_json_string(sb, title);
    sb_append(sb, ",\"notes\":");
    sb_append_json_string(sb, notes);
    sb_append(sb, ",\"priority\":");
    sb_append_json_string(sb, priority);
    sb_append(sb, ",\"category\":");
    sb_append_json_string(sb, category);
    sb_append(sb, ",\"due_date\":");
    sb_append_json_string(sb, due_date);
    sb_append_fmt(sb, ",\"completed\":%s,\"completed_at\":", completed ? "true" : "false");
    sb_append_json_string(sb, completed_at);
    sb_append(sb, ",\"created_at\":");
    sb_append_json_string(sb, created_at);
    sb_append(sb, ",\"deleted_at\":");
    sb_append_json_string(sb, deleted_at);
    sb_append_char(sb, '}');
}

static bool has_column(sqlite3 *db, const char *table, const char *col_name) {
    char sql[128];
    snprintf(sql, sizeof(sql), "PRAGMA table_info(%s);", table);
    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        return false;
    }
    bool exists = false;
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        const char *name = (const char *)sqlite3_column_text(stmt, 1);
        if (name && strcmp(name, col_name) == 0) {
            exists = true;
            break;
        }
    }
    sqlite3_finalize(stmt);
    return exists;
}

static bool ensure_column(sqlite3 *db, const char *table, const char *col_name, const char *col_def) {
    if (has_column(db, table, col_name)) {
        return true;
    }
    char sql[256];
    snprintf(sql, sizeof(sql), "ALTER TABLE %s ADD COLUMN %s %s;", table, col_name, col_def);
    char *err = NULL;
    if (sqlite3_exec(db, sql, NULL, NULL, &err) != SQLITE_OK) {
        fprintf(stderr, "SQLite migration failed (%s.%s): %s\n", table, col_name, err ? err : "unknown");
        sqlite3_free(err);
        return false;
    }
    return true;
}

bool db_init(const char *db_path) {
#ifdef _WIN32
    InitializeCriticalSection(&g_db_lock);
#endif
    if (sqlite3_open(db_path, &g_db) != SQLITE_OK) {
        fprintf(stderr, "SQLite open failed: %s\n", g_db ? sqlite3_errmsg(g_db) : "unknown");
        return false;
    }

    sqlite3_busy_timeout(g_db, 3000);

    const char *schema_sql =
        "PRAGMA journal_mode=WAL;"
        "PRAGMA foreign_keys=ON;"
        "CREATE TABLE IF NOT EXISTS users ("
        "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "  username TEXT NOT NULL UNIQUE COLLATE NOCASE,"
        "  display_name TEXT NOT NULL,"
        "  password_salt TEXT NOT NULL,"
        "  password_hash TEXT NOT NULL,"
        "  recovery_salt TEXT NOT NULL DEFAULT '',"
        "  recovery_hash TEXT NOT NULL DEFAULT '',"
        "  legacy_enabled INTEGER NOT NULL DEFAULT 0,"
        "  legacy_contact_username TEXT NOT NULL DEFAULT '',"
        "  legacy_note TEXT NOT NULL DEFAULT '',"
        "  created_at TEXT NOT NULL DEFAULT (strftime('%Y-%m-%dT%H:%M:%SZ', 'now'))"
        ");"
        "CREATE TABLE IF NOT EXISTS sessions ("
        "  token TEXT PRIMARY KEY,"
        "  user_id INTEGER NOT NULL,"
        "  created_at TEXT NOT NULL DEFAULT (strftime('%Y-%m-%dT%H:%M:%SZ', 'now')),"
        "  FOREIGN KEY (user_id) REFERENCES users(id) ON DELETE CASCADE"
        ");"
        "CREATE TABLE IF NOT EXISTS journal_entries ("
        "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "  user_id INTEGER NOT NULL DEFAULT 0,"
        "  title TEXT NOT NULL,"
        "  body TEXT NOT NULL,"
        "  mood TEXT NOT NULL DEFAULT 'Calm',"
        "  energy INTEGER NOT NULL DEFAULT 3,"
        "  entry_date TEXT NOT NULL DEFAULT (strftime('%Y-%m-%d', 'now', 'localtime')),"
        "  weather TEXT NOT NULL DEFAULT '',"
        "  location TEXT NOT NULL DEFAULT '',"
        "  tags TEXT NOT NULL DEFAULT '',"
        "  gratitude TEXT NOT NULL DEFAULT '',"
        "  status TEXT NOT NULL DEFAULT 'published',"
        "  pinned INTEGER NOT NULL DEFAULT 0,"
        "  is_shared INTEGER NOT NULL DEFAULT 0,"
        "  shared_with TEXT NOT NULL DEFAULT '',"
        "  deleted_at TEXT NOT NULL DEFAULT '',"
        "  created_at TEXT NOT NULL DEFAULT (strftime('%Y-%m-%dT%H:%M:%SZ', 'now')),"
        "  updated_at TEXT NOT NULL DEFAULT (strftime('%Y-%m-%dT%H:%M:%SZ', 'now'))"
        ");"
        "CREATE TABLE IF NOT EXISTS todos ("
        "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "  user_id INTEGER NOT NULL DEFAULT 0,"
        "  title TEXT NOT NULL,"
        "  notes TEXT NOT NULL DEFAULT '',"
        "  priority TEXT NOT NULL DEFAULT 'normal',"
        "  category TEXT NOT NULL DEFAULT 'General',"
        "  due_date TEXT NOT NULL DEFAULT '',"
        "  completed INTEGER NOT NULL DEFAULT 0,"
        "  completed_at TEXT NOT NULL DEFAULT '',"
        "  deleted_at TEXT NOT NULL DEFAULT '',"
        "  created_at TEXT NOT NULL DEFAULT (strftime('%Y-%m-%dT%H:%M:%SZ', 'now'))"
        ");";

    char *err = NULL;
    if (sqlite3_exec(g_db, schema_sql, NULL, NULL, &err) != SQLITE_OK) {
        fprintf(stderr, "SQLite schema init failed: %s\n", err ? err : "unknown");
        sqlite3_free(err);
        return false;
    }

    if (!ensure_column(g_db, "users",           "recovery_salt",           "TEXT NOT NULL DEFAULT ''") ||
        !ensure_column(g_db, "users",           "recovery_hash",           "TEXT NOT NULL DEFAULT ''") ||
        !ensure_column(g_db, "users",           "legacy_enabled",          "INTEGER NOT NULL DEFAULT 0") ||
        !ensure_column(g_db, "users",           "legacy_contact_username", "TEXT NOT NULL DEFAULT ''") ||
        !ensure_column(g_db, "users",           "legacy_note",             "TEXT NOT NULL DEFAULT ''") ||
        !ensure_column(g_db, "journal_entries", "user_id",       "INTEGER NOT NULL DEFAULT 0") ||
        !ensure_column(g_db, "journal_entries", "energy",        "INTEGER NOT NULL DEFAULT 3") ||
        !ensure_column(g_db, "journal_entries", "entry_date",    "TEXT NOT NULL DEFAULT ''") ||
        !ensure_column(g_db, "journal_entries", "weather",       "TEXT NOT NULL DEFAULT ''") ||
        !ensure_column(g_db, "journal_entries", "location",      "TEXT NOT NULL DEFAULT ''") ||
        !ensure_column(g_db, "journal_entries", "tags",          "TEXT NOT NULL DEFAULT ''") ||
        !ensure_column(g_db, "journal_entries", "gratitude",     "TEXT NOT NULL DEFAULT ''") ||
        !ensure_column(g_db, "journal_entries", "status",        "TEXT NOT NULL DEFAULT 'published'") ||
        !ensure_column(g_db, "journal_entries", "pinned",        "INTEGER NOT NULL DEFAULT 0") ||
        !ensure_column(g_db, "journal_entries", "is_shared",     "INTEGER NOT NULL DEFAULT 0") ||
        !ensure_column(g_db, "journal_entries", "shared_with",   "TEXT NOT NULL DEFAULT ''") ||
        !ensure_column(g_db, "journal_entries", "deleted_at",    "TEXT NOT NULL DEFAULT ''") ||
        !ensure_column(g_db, "todos",           "user_id",       "INTEGER NOT NULL DEFAULT 0") ||
        !ensure_column(g_db, "todos",           "notes",         "TEXT NOT NULL DEFAULT ''") ||
        !ensure_column(g_db, "todos",           "category",      "TEXT NOT NULL DEFAULT 'General'") ||
        !ensure_column(g_db, "todos",           "due_date",      "TEXT NOT NULL DEFAULT ''") ||
        !ensure_column(g_db, "todos",           "completed_at",  "TEXT NOT NULL DEFAULT ''") ||
        !ensure_column(g_db, "todos",           "deleted_at",    "TEXT NOT NULL DEFAULT ''")) {
        return false;
    }

    sqlite3_exec(g_db,
        "UPDATE journal_entries SET entry_date = substr(created_at, 1, 10) WHERE entry_date = '';",
        NULL, NULL, NULL);

    return true;
}

void db_close(void) {
    if (g_db) {
        sqlite3_close(g_db);
        g_db = NULL;
    }
#ifdef _WIN32
    DeleteCriticalSection(&g_db_lock);
#endif
}

/* ==========================================================================
   Users, Sessions & Password Recovery
   ========================================================================== */

bool db_user_register(const char *username, const char *display_name, const char *password,
                      AuthUser *out_user, char out_recovery_key[DB_RECOVERY_KEY_LEN],
                      bool *username_taken) {
    *username_taken = false;

    char salt[AUTH_SALT_HEX_LEN];
    char hash[AUTH_HASH_HEX_LEN];
    char rec_key[DB_RECOVERY_KEY_LEN];
    char rec_salt[AUTH_SALT_HEX_LEN];
    char rec_hash[AUTH_HASH_HEX_LEN];

    if (!auth_random_hex(salt, 16) ||
        !auth_hash_password(password, salt, hash) ||
        !generate_recovery_key(rec_key) ||
        !auth_random_hex(rec_salt, 16) ||
        !auth_hash_password(rec_key, rec_salt, rec_hash)) {
        return false;
    }

    DB_LOCK();
    int user_count = 0;
    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(g_db, "SELECT COUNT(*) FROM users;", -1, &stmt, NULL) == SQLITE_OK) {
        if (sqlite3_step(stmt) == SQLITE_ROW) {
            user_count = sqlite3_column_int(stmt, 0);
        }
        sqlite3_finalize(stmt);
    }

    const char *ins =
        "INSERT INTO users (username, display_name, password_salt, password_hash, recovery_salt, recovery_hash) "
        "VALUES (?, ?, ?, ?, ?, ?);";
    if (sqlite3_prepare_v2(g_db, ins, -1, &stmt, NULL) != SQLITE_OK) {
        DB_UNLOCK();
        return false;
    }

    const char *dname = (display_name && *display_name) ? display_name : username;
    sqlite3_bind_text(stmt, 1, username, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, dname, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 3, salt, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 4, hash, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 5, rec_salt, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 6, rec_hash, -1, SQLITE_TRANSIENT);

    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);

    if (rc == SQLITE_CONSTRAINT || rc == SQLITE_CONSTRAINT_UNIQUE) {
        *username_taken = true;
        DB_UNLOCK();
        return true;
    }
    if (rc != SQLITE_DONE) {
        DB_UNLOCK();
        return false;
    }

    int new_id = (int)sqlite3_last_insert_rowid(g_db);

    if (user_count == 0) {
        if (sqlite3_prepare_v2(g_db, "UPDATE journal_entries SET user_id = ? WHERE user_id = 0;", -1, &stmt, NULL) == SQLITE_OK) {
            sqlite3_bind_int(stmt, 1, new_id);
            sqlite3_step(stmt);
            sqlite3_finalize(stmt);
        }
        if (sqlite3_prepare_v2(g_db, "UPDATE todos SET user_id = ? WHERE user_id = 0;", -1, &stmt, NULL) == SQLITE_OK) {
            sqlite3_bind_int(stmt, 1, new_id);
            sqlite3_step(stmt);
            sqlite3_finalize(stmt);
        }
    }

    out_user->id = new_id;
    snprintf(out_user->username, sizeof(out_user->username), "%.*s",
             (int)(sizeof(out_user->username) - 1), username);
    snprintf(out_user->display_name, sizeof(out_user->display_name), "%.*s",
             (int)(sizeof(out_user->display_name) - 1), dname);
    snprintf(out_recovery_key, DB_RECOVERY_KEY_LEN, "%s", rec_key);

    DB_UNLOCK();
    return true;
}

bool db_user_authenticate(const char *username, const char *password, AuthUser *out_user, bool *valid) {
    *valid = false;
    DB_LOCK();

    const char *sql =
        "SELECT id, username, display_name, password_salt, password_hash "
        "FROM users WHERE username = ?;";
    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        DB_UNLOCK();
        return false;
    }
    sqlite3_bind_text(stmt, 1, username, -1, SQLITE_TRANSIENT);

    if (sqlite3_step(stmt) != SQLITE_ROW) {
        sqlite3_finalize(stmt);
        DB_UNLOCK();
        return true;
    }

    int id = sqlite3_column_int(stmt, 0);
    char uname[64];
    char dname[96];
    char salt[AUTH_SALT_HEX_LEN];
    char hash[AUTH_HASH_HEX_LEN];
    snprintf(uname, sizeof(uname), "%s", col_str(stmt, 1, ""));
    snprintf(dname, sizeof(dname), "%s", col_str(stmt, 2, ""));
    snprintf(salt,  sizeof(salt),  "%s", col_str(stmt, 3, ""));
    snprintf(hash,  sizeof(hash),  "%s", col_str(stmt, 4, ""));
    sqlite3_finalize(stmt);
    DB_UNLOCK();

    if (auth_verify_password(password, salt, hash)) {
        *valid = true;
        out_user->id = id;
        snprintf(out_user->username, sizeof(out_user->username), "%s", uname);
        snprintf(out_user->display_name, sizeof(out_user->display_name), "%s", dname);
    }
    return true;
}

static bool update_user_credentials_locked(int user_id, const char *new_password,
                                           char out_new_recovery_key[DB_RECOVERY_KEY_LEN]) {
    char salt[AUTH_SALT_HEX_LEN];
    char hash[AUTH_HASH_HEX_LEN];
    char rec_key[DB_RECOVERY_KEY_LEN];
    char rec_salt[AUTH_SALT_HEX_LEN];
    char rec_hash[AUTH_HASH_HEX_LEN];

    if (!auth_random_hex(salt, 16) ||
        !auth_hash_password(new_password, salt, hash) ||
        !generate_recovery_key(rec_key) ||
        !auth_random_hex(rec_salt, 16) ||
        !auth_hash_password(rec_key, rec_salt, rec_hash)) {
        return false;
    }

    const char *upd =
        "UPDATE users SET password_salt = ?, password_hash = ?, "
        "recovery_salt = ?, recovery_hash = ? WHERE id = ?;";
    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(g_db, upd, -1, &stmt, NULL) != SQLITE_OK) {
        return false;
    }
    sqlite3_bind_text(stmt, 1, salt, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, hash, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 3, rec_salt, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 4, rec_hash, -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt,  5, user_id);

    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    if (rc != SQLITE_DONE) {
        return false;
    }

    /* Revoke existing sessions so user signs in fresh with new password */
    if (sqlite3_prepare_v2(g_db, "DELETE FROM sessions WHERE user_id = ?;", -1, &stmt, NULL) == SQLITE_OK) {
        sqlite3_bind_int(stmt, 1, user_id);
        sqlite3_step(stmt);
        sqlite3_finalize(stmt);
    }

    snprintf(out_new_recovery_key, DB_RECOVERY_KEY_LEN, "%s", rec_key);
    return true;
}

bool db_user_reset_with_recovery(const char *username, const char *recovery_key, const char *new_password,
                                 char out_new_recovery_key[DB_RECOVERY_KEY_LEN], bool *valid) {
    *valid = false;
    char norm_key[DB_RECOVERY_KEY_LEN];
    normalize_recovery_key(recovery_key, norm_key);

    DB_LOCK();
    const char *sql =
        "SELECT id, recovery_salt, recovery_hash FROM users WHERE username = ?;";
    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        DB_UNLOCK();
        return false;
    }
    sqlite3_bind_text(stmt, 1, username, -1, SQLITE_TRANSIENT);

    if (sqlite3_step(stmt) != SQLITE_ROW) {
        sqlite3_finalize(stmt);
        DB_UNLOCK();
        return true;
    }

    int user_id = sqlite3_column_int(stmt, 0);
    char rec_salt[AUTH_SALT_HEX_LEN];
    char rec_hash[AUTH_HASH_HEX_LEN];
    snprintf(rec_salt, sizeof(rec_salt), "%s", col_str(stmt, 1, ""));
    snprintf(rec_hash, sizeof(rec_hash), "%s", col_str(stmt, 2, ""));
    sqlite3_finalize(stmt);

    if (rec_salt[0] == '\0' || !auth_verify_password(norm_key, rec_salt, rec_hash)) {
        DB_UNLOCK();
        return true;
    }

    bool ok = update_user_credentials_locked(user_id, new_password, out_new_recovery_key);
    DB_UNLOCK();
    if (!ok) return false;
    *valid = true;
    return true;
}

bool db_user_admin_reset_password(const char *username, const char *new_password,
                                  char out_new_recovery_key[DB_RECOVERY_KEY_LEN], bool *found) {
    *found = false;
    DB_LOCK();
    const char *sql = "SELECT id FROM users WHERE username = ?;";
    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        DB_UNLOCK();
        return false;
    }
    sqlite3_bind_text(stmt, 1, username, -1, SQLITE_TRANSIENT);
    if (sqlite3_step(stmt) != SQLITE_ROW) {
        sqlite3_finalize(stmt);
        DB_UNLOCK();
        return true;
    }
    int user_id = sqlite3_column_int(stmt, 0);
    sqlite3_finalize(stmt);

    bool ok = update_user_credentials_locked(user_id, new_password, out_new_recovery_key);
    DB_UNLOCK();
    if (!ok) return false;
    *found = true;
    return true;
}

bool db_session_create(int user_id, char *out_token, size_t out_token_size) {
    if (!out_token || out_token_size < AUTH_TOKEN_HEX_LEN) {
        return false;
    }
    char token[AUTH_TOKEN_HEX_LEN];
    if (!auth_generate_token(token)) {
        return false;
    }

    DB_LOCK();
    const char *ins = "INSERT INTO sessions (token, user_id) VALUES (?, ?);";
    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(g_db, ins, -1, &stmt, NULL) != SQLITE_OK) {
        DB_UNLOCK();
        return false;
    }
    sqlite3_bind_text(stmt, 1, token, -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt,  2, user_id);
    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    DB_UNLOCK();

    if (rc != SQLITE_DONE) {
        return false;
    }
    snprintf(out_token, out_token_size, "%s", token);
    return true;
}

bool db_session_lookup(const char *token, AuthUser *out_user) {
    if (!token || !*token) {
        return false;
    }
    DB_LOCK();
    const char *sql =
        "SELECT u.id, u.username, u.display_name "
        "FROM sessions s JOIN users u ON u.id = s.user_id "
        "WHERE s.token = ?;";
    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        DB_UNLOCK();
        return false;
    }
    sqlite3_bind_text(stmt, 1, token, -1, SQLITE_TRANSIENT);
    bool found = false;
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        found = true;
        out_user->id = sqlite3_column_int(stmt, 0);
        snprintf(out_user->username, sizeof(out_user->username), "%s", col_str(stmt, 1, ""));
        snprintf(out_user->display_name, sizeof(out_user->display_name), "%s", col_str(stmt, 2, ""));
    }
    sqlite3_finalize(stmt);
    DB_UNLOCK();
    return found;
}

bool db_session_delete(const char *token) {
    if (!token || !*token) return true;
    DB_LOCK();
    const char *del = "DELETE FROM sessions WHERE token = ?;";
    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(g_db, del, -1, &stmt, NULL) != SQLITE_OK) {
        DB_UNLOCK();
        return false;
    }
    sqlite3_bind_text(stmt, 1, token, -1, SQLITE_TRANSIENT);
    sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    DB_UNLOCK();
    return true;
}

bool db_users_list_others(int current_user_id, StrBuf *out_json) {
    DB_LOCK();
    const char *sql =
        "SELECT username, display_name FROM users WHERE id != ? ORDER BY display_name ASC;";
    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        DB_UNLOCK();
        return false;
    }
    sqlite3_bind_int(stmt, 1, current_user_id);

    sb_append(out_json, "{\"users\":[");
    bool first = true;
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        if (!first) sb_append_char(out_json, ',');
        first = false;
        sb_append(out_json, "{\"username\":");
        sb_append_json_string(out_json, col_str(stmt, 0, ""));
        sb_append(out_json, ",\"display_name\":");
        sb_append_json_string(out_json, col_str(stmt, 1, ""));
        sb_append_char(out_json, '}');
    }
    sb_append(out_json, "]}");

    sqlite3_finalize(stmt);
    DB_UNLOCK();
    return true;
}

/* ==========================================================================
   Journal Operations (Private by Default + Opt-In Sharing + Soft Delete)
   ========================================================================== */

static const char *JOURNAL_SELECT_JOIN =
    "SELECT j.id, j.title, j.body, j.mood, j.energy, j.entry_date, j.weather, "
    "j.location, j.tags, j.gratitude, j.status, j.pinned, j.is_shared, j.shared_with, "
    "j.created_at, j.updated_at, COALESCE(u.username, ''), COALESCE(u.display_name, ''), j.deleted_at "
    "FROM journal_entries j LEFT JOIN users u ON u.id = j.user_id";

bool db_journal_list_own(int user_id, StrBuf *out_json) {
    DB_LOCK();
    char sql[640];
    snprintf(sql, sizeof(sql),
             "%s WHERE j.user_id = ? AND j.deleted_at = '' "
             "ORDER BY j.pinned DESC, j.entry_date DESC, j.created_at DESC, j.id DESC;",
             JOURNAL_SELECT_JOIN);

    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        DB_UNLOCK();
        return false;
    }
    sqlite3_bind_int(stmt, 1, user_id);

    sb_append(out_json, "{\"entries\":[");
    bool first = true;
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        if (!first) sb_append_char(out_json, ',');
        first = false;
        append_journal_row(out_json, stmt);
    }
    sb_append(out_json, "]}");

    sqlite3_finalize(stmt);
    DB_UNLOCK();
    return true;
}

bool db_journal_list_shared_with(int current_user_id, const char *current_username, StrBuf *out_json) {
    DB_LOCK();
    char sql[640];
    snprintf(sql, sizeof(sql),
             "%s WHERE j.user_id != ? AND j.deleted_at = '' AND j.status = 'published' AND j.is_shared = 1 "
             "ORDER BY j.entry_date DESC, j.created_at DESC, j.id DESC;",
             JOURNAL_SELECT_JOIN);

    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        DB_UNLOCK();
        return false;
    }
    sqlite3_bind_int(stmt, 1, current_user_id);

    sb_append(out_json, "{\"entries\":[");
    bool first = true;
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        const char *shared_with = col_str(stmt, 13, "");
        if (!username_matches_csv(shared_with, current_username)) {
            continue;
        }
        if (!first) sb_append_char(out_json, ',');
        first = false;
        append_journal_row(out_json, stmt);
    }
    sb_append(out_json, "]}");

    sqlite3_finalize(stmt);
    DB_UNLOCK();
    return true;
}

bool db_journal_create(int user_id, const JournalInput *in, StrBuf *out_json) {
    DB_LOCK();
    const char *ins =
        "INSERT INTO journal_entries "
        "(user_id, title, body, mood, energy, entry_date, weather, location, tags, gratitude, status, pinned, is_shared, shared_with) "
        "VALUES (?, ?, ?, ?, ?, CASE WHEN ? = '' THEN strftime('%Y-%m-%d', 'now', 'localtime') ELSE ? END, ?, ?, ?, ?, ?, ?, ?, ?);";

    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(g_db, ins, -1, &stmt, NULL) != SQLITE_OK) {
        DB_UNLOCK();
        return false;
    }

    int energy = in->energy;
    if (energy < 1 || energy > 5) energy = 3;
    const char *date_val = in->entry_date ? in->entry_date : "";

    sqlite3_bind_int(stmt,  1, user_id);
    sqlite3_bind_text(stmt, 2, in->title ? in->title : "", -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 3, in->body ? in->body : "", -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 4, (in->mood && *in->mood) ? in->mood : "Calm", -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt,  5, energy);
    sqlite3_bind_text(stmt, 6, date_val, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 7, date_val, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 8, in->weather ? in->weather : "", -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 9, in->location ? in->location : "", -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 10, in->tags ? in->tags : "", -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 11, in->gratitude ? in->gratitude : "", -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 12, (in->status && *in->status) ? in->status : "published", -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt,  13, in->pinned ? 1 : 0);
    sqlite3_bind_int(stmt,  14, in->is_shared ? 1 : 0);
    sqlite3_bind_text(stmt, 15, in->shared_with ? in->shared_with : "", -1, SQLITE_TRANSIENT);

    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    if (rc != SQLITE_DONE) {
        DB_UNLOCK();
        return false;
    }

    sqlite3_int64 new_id = sqlite3_last_insert_rowid(g_db);
    char sel[640];
    snprintf(sel, sizeof(sel), "%s WHERE j.id = ? AND j.user_id = ?;", JOURNAL_SELECT_JOIN);
    if (sqlite3_prepare_v2(g_db, sel, -1, &stmt, NULL) != SQLITE_OK) {
        DB_UNLOCK();
        return false;
    }
    sqlite3_bind_int64(stmt, 1, new_id);
    sqlite3_bind_int(stmt,   2, user_id);
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        append_journal_row(out_json, stmt);
    }
    sqlite3_finalize(stmt);
    DB_UNLOCK();
    return true;
}

bool db_journal_update(int user_id, int id, const JournalInput *in, StrBuf *out_json, bool *found) {
    DB_LOCK();
    *found = false;

    const char *upd =
        "UPDATE journal_entries SET "
        "title = ?, body = ?, mood = ?, energy = ?, "
        "entry_date = CASE WHEN ? = '' THEN entry_date ELSE ? END, "
        "weather = ?, location = ?, tags = ?, gratitude = ?, status = ?, pinned = ?, "
        "is_shared = ?, shared_with = ?, "
        "updated_at = strftime('%Y-%m-%dT%H:%M:%SZ', 'now') "
        "WHERE id = ? AND user_id = ? AND deleted_at = '';";

    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(g_db, upd, -1, &stmt, NULL) != SQLITE_OK) {
        DB_UNLOCK();
        return false;
    }

    int energy = in->energy;
    if (energy < 1 || energy > 5) energy = 3;
    const char *date_val = in->entry_date ? in->entry_date : "";

    sqlite3_bind_text(stmt, 1, in->title ? in->title : "", -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, in->body ? in->body : "", -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 3, (in->mood && *in->mood) ? in->mood : "Calm", -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt,  4, energy);
    sqlite3_bind_text(stmt, 5, date_val, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 6, date_val, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 7, in->weather ? in->weather : "", -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 8, in->location ? in->location : "", -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 9, in->tags ? in->tags : "", -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 10, in->gratitude ? in->gratitude : "", -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 11, (in->status && *in->status) ? in->status : "published", -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt,  12, in->pinned ? 1 : 0);
    sqlite3_bind_int(stmt,  13, in->is_shared ? 1 : 0);
    sqlite3_bind_text(stmt, 14, in->shared_with ? in->shared_with : "", -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt,  15, id);
    sqlite3_bind_int(stmt,  16, user_id);

    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    if (rc != SQLITE_DONE) {
        DB_UNLOCK();
        return false;
    }

    if (sqlite3_changes(g_db) == 0) {
        DB_UNLOCK();
        return true;
    }
    *found = true;

    char sel[640];
    snprintf(sel, sizeof(sel), "%s WHERE j.id = ? AND j.user_id = ?;", JOURNAL_SELECT_JOIN);
    if (sqlite3_prepare_v2(g_db, sel, -1, &stmt, NULL) != SQLITE_OK) {
        DB_UNLOCK();
        return false;
    }
    sqlite3_bind_int(stmt, 1, id);
    sqlite3_bind_int(stmt, 2, user_id);
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        append_journal_row(out_json, stmt);
    }
    sqlite3_finalize(stmt);
    DB_UNLOCK();
    return true;
}

bool db_journal_patch(int user_id, int id, const JournalPatch *patch, StrBuf *out_json, bool *found) {
    DB_LOCK();
    *found = false;

    const char *check =
        "SELECT status, pinned, is_shared, shared_with "
        "FROM journal_entries WHERE id = ? AND user_id = ? AND deleted_at = '';";
    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(g_db, check, -1, &stmt, NULL) != SQLITE_OK) {
        DB_UNLOCK();
        return false;
    }
    sqlite3_bind_int(stmt, 1, id);
    sqlite3_bind_int(stmt, 2, user_id);
    if (sqlite3_step(stmt) != SQLITE_ROW) {
        sqlite3_finalize(stmt);
        DB_UNLOCK();
        return true;
    }

    char cur_status[32];
    char cur_shared_with[256];
    snprintf(cur_status, sizeof(cur_status), "%s", col_str(stmt, 0, "published"));
    int cur_pinned    = sqlite3_column_int(stmt, 1);
    int cur_is_shared = sqlite3_column_int(stmt, 2);
    snprintf(cur_shared_with, sizeof(cur_shared_with), "%s", col_str(stmt, 3, ""));
    sqlite3_finalize(stmt);

    const char *next_status      = patch->has_status      ? patch->status      : cur_status;
    int next_pinned              = patch->has_pinned      ? (patch->pinned ? 1 : 0)    : cur_pinned;
    int next_is_shared           = patch->has_is_shared   ? (patch->is_shared ? 1 : 0) : cur_is_shared;
    const char *next_shared_with = patch->has_shared_with ? patch->shared_with : cur_shared_with;

    const char *upd =
        "UPDATE journal_entries SET status = ?, pinned = ?, is_shared = ?, shared_with = ?, "
        "updated_at = strftime('%Y-%m-%dT%H:%M:%SZ', 'now') "
        "WHERE id = ? AND user_id = ? AND deleted_at = '';";
    if (sqlite3_prepare_v2(g_db, upd, -1, &stmt, NULL) != SQLITE_OK) {
        DB_UNLOCK();
        return false;
    }
    sqlite3_bind_text(stmt, 1, next_status, -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt,  2, next_pinned);
    sqlite3_bind_int(stmt,  3, next_is_shared);
    sqlite3_bind_text(stmt, 4, next_shared_with, -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt,  5, id);
    sqlite3_bind_int(stmt,  6, user_id);

    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    if (rc != SQLITE_DONE) {
        DB_UNLOCK();
        return false;
    }

    *found = true;
    char sel[640];
    snprintf(sel, sizeof(sel), "%s WHERE j.id = ? AND j.user_id = ?;", JOURNAL_SELECT_JOIN);
    if (sqlite3_prepare_v2(g_db, sel, -1, &stmt, NULL) != SQLITE_OK) {
        DB_UNLOCK();
        return false;
    }
    sqlite3_bind_int(stmt, 1, id);
    sqlite3_bind_int(stmt, 2, user_id);
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        append_journal_row(out_json, stmt);
    }
    sqlite3_finalize(stmt);
    DB_UNLOCK();
    return true;
}

/* Soft-delete journal entry to user's Trash */
bool db_journal_delete(int user_id, int id, bool *found) {
    DB_LOCK();
    *found = false;
    const char *del =
        "UPDATE journal_entries "
        "SET deleted_at = strftime('%Y-%m-%dT%H:%M:%SZ', 'now'), is_shared = 0 "
        "WHERE id = ? AND user_id = ? AND deleted_at = '';";
    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(g_db, del, -1, &stmt, NULL) != SQLITE_OK) {
        DB_UNLOCK();
        return false;
    }
    sqlite3_bind_int(stmt, 1, id);
    sqlite3_bind_int(stmt, 2, user_id);
    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    if (rc != SQLITE_DONE) {
        DB_UNLOCK();
        return false;
    }
    *found = (sqlite3_changes(g_db) > 0);
    DB_UNLOCK();
    return true;
}

/* ==========================================================================
   Todo Operations (Private Per User + Soft Delete)
   ========================================================================== */

static const char *TODO_SELECT_COLS =
    "id, title, notes, priority, category, due_date, completed, completed_at, created_at, deleted_at";

bool db_todo_list(int user_id, StrBuf *out_json) {
    DB_LOCK();
    char sql[384];
    snprintf(sql, sizeof(sql),
             "SELECT %s FROM todos WHERE user_id = ? AND deleted_at = '' "
             "ORDER BY completed ASC, "
             "CASE priority WHEN 'high' THEN 0 WHEN 'normal' THEN 1 ELSE 2 END ASC, "
             "CASE WHEN due_date = '' THEN 1 ELSE 0 END ASC, due_date ASC, id DESC;",
             TODO_SELECT_COLS);

    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        DB_UNLOCK();
        return false;
    }
    sqlite3_bind_int(stmt, 1, user_id);

    sb_append(out_json, "{\"todos\":[");
    bool first = true;
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        if (!first) sb_append_char(out_json, ',');
        first = false;
        append_todo_row(out_json, stmt);
    }
    sb_append(out_json, "]}");

    sqlite3_finalize(stmt);
    DB_UNLOCK();
    return true;
}

bool db_todo_create(int user_id, const TodoInput *in, StrBuf *out_json) {
    DB_LOCK();
    const char *prio = (in->priority && *in->priority) ? in->priority : "normal";
    const char *cat  = (in->category && *in->category) ? in->category : "General";
    const char *ins =
        "INSERT INTO todos (user_id, title, notes, priority, category, due_date) "
        "VALUES (?, ?, ?, ?, ?, ?);";

    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(g_db, ins, -1, &stmt, NULL) != SQLITE_OK) {
        DB_UNLOCK();
        return false;
    }
    sqlite3_bind_int(stmt,  1, user_id);
    sqlite3_bind_text(stmt, 2, in->title ? in->title : "", -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 3, in->notes ? in->notes : "", -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 4, prio, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 5, cat, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 6, in->due_date ? in->due_date : "", -1, SQLITE_TRANSIENT);

    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    if (rc != SQLITE_DONE) {
        DB_UNLOCK();
        return false;
    }

    sqlite3_int64 new_id = sqlite3_last_insert_rowid(g_db);
    char sel[256];
    snprintf(sel, sizeof(sel), "SELECT %s FROM todos WHERE id = ? AND user_id = ?;", TODO_SELECT_COLS);
    if (sqlite3_prepare_v2(g_db, sel, -1, &stmt, NULL) != SQLITE_OK) {
        DB_UNLOCK();
        return false;
    }
    sqlite3_bind_int64(stmt, 1, new_id);
    sqlite3_bind_int(stmt,   2, user_id);
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        append_todo_row(out_json, stmt);
    }
    sqlite3_finalize(stmt);
    DB_UNLOCK();
    return true;
}

bool db_todo_update(int user_id, int id, const TodoPatch *patch, StrBuf *out_json, bool *found) {
    DB_LOCK();
    *found = false;

    char sel[256];
    snprintf(sel, sizeof(sel), "SELECT %s FROM todos WHERE id = ? AND user_id = ? AND deleted_at = '';", TODO_SELECT_COLS);
    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(g_db, sel, -1, &stmt, NULL) != SQLITE_OK) {
        DB_UNLOCK();
        return false;
    }
    sqlite3_bind_int(stmt, 1, id);
    sqlite3_bind_int(stmt, 2, user_id);
    if (sqlite3_step(stmt) != SQLITE_ROW) {
        sqlite3_finalize(stmt);
        DB_UNLOCK();
        return true;
    }

    char cur_title[512];
    char cur_notes[1024];
    char cur_priority[32];
    char cur_category[64];
    char cur_due_date[32];
    char cur_completed_at[64];

    snprintf(cur_title, sizeof(cur_title), "%s", col_str(stmt, 1, ""));
    snprintf(cur_notes, sizeof(cur_notes), "%s", col_str(stmt, 2, ""));
    snprintf(cur_priority, sizeof(cur_priority), "%s", col_str(stmt, 3, "normal"));
    snprintf(cur_category, sizeof(cur_category), "%s", col_str(stmt, 4, "General"));
    snprintf(cur_due_date, sizeof(cur_due_date), "%s", col_str(stmt, 5, ""));
    int cur_completed = sqlite3_column_int(stmt, 6);
    snprintf(cur_completed_at, sizeof(cur_completed_at), "%s", col_str(stmt, 7, ""));
    sqlite3_finalize(stmt);

    const char *new_title    = patch->has_title    ? patch->title    : cur_title;
    const char *new_notes    = patch->has_notes    ? patch->notes    : cur_notes;
    const char *new_priority = patch->has_priority ? patch->priority : cur_priority;
    const char *new_category = patch->has_category ? patch->category : cur_category;
    const char *new_due_date = patch->has_due_date ? patch->due_date : cur_due_date;
    int new_completed        = patch->has_completed ? (patch->completed ? 1 : 0) : cur_completed;

    int completed_mode = 0;
    if (patch->has_completed) {
        if (new_completed && !cur_completed) {
            completed_mode = 1;
        } else if (!new_completed) {
            completed_mode = 2;
        }
    }

    const char *upd =
        "UPDATE todos SET title = ?, notes = ?, priority = ?, category = ?, due_date = ?, completed = ?, "
        "completed_at = CASE WHEN ? = 1 THEN strftime('%Y-%m-%dT%H:%M:%SZ', 'now') "
        "                    WHEN ? = 2 THEN '' ELSE ? END "
        "WHERE id = ? AND user_id = ? AND deleted_at = '';";

    if (sqlite3_prepare_v2(g_db, upd, -1, &stmt, NULL) != SQLITE_OK) {
        DB_UNLOCK();
        return false;
    }
    sqlite3_bind_text(stmt, 1, new_title, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, new_notes, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 3, new_priority, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 4, new_category, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 5, new_due_date, -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt,  6, new_completed);
    sqlite3_bind_int(stmt,  7, completed_mode);
    sqlite3_bind_int(stmt,  8, completed_mode);
    sqlite3_bind_text(stmt, 9, cur_completed_at, -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt,  10, id);
    sqlite3_bind_int(stmt,  11, user_id);

    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    if (rc != SQLITE_DONE) {
        DB_UNLOCK();
        return false;
    }

    *found = true;
    if (sqlite3_prepare_v2(g_db, sel, -1, &stmt, NULL) != SQLITE_OK) {
        DB_UNLOCK();
        return false;
    }
    sqlite3_bind_int(stmt, 1, id);
    sqlite3_bind_int(stmt, 2, user_id);
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        append_todo_row(out_json, stmt);
    }
    sqlite3_finalize(stmt);
    DB_UNLOCK();
    return true;
}

/* Soft-delete task to user's Trash */
bool db_todo_delete(int user_id, int id, bool *found) {
    DB_LOCK();
    *found = false;
    const char *del =
        "UPDATE todos SET deleted_at = strftime('%Y-%m-%dT%H:%M:%SZ', 'now') "
        "WHERE id = ? AND user_id = ? AND deleted_at = '';";
    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(g_db, del, -1, &stmt, NULL) != SQLITE_OK) {
        DB_UNLOCK();
        return false;
    }
    sqlite3_bind_int(stmt, 1, id);
    sqlite3_bind_int(stmt, 2, user_id);
    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    if (rc != SQLITE_DONE) {
        DB_UNLOCK();
        return false;
    }
    *found = (sqlite3_changes(g_db) > 0);
    DB_UNLOCK();
    return true;
}

bool db_todo_clear_completed(int user_id, int *deleted_count) {
    DB_LOCK();
    const char *del =
        "UPDATE todos SET deleted_at = strftime('%Y-%m-%dT%H:%M:%SZ', 'now') "
        "WHERE completed = 1 AND user_id = ? AND deleted_at = '';";
    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(g_db, del, -1, &stmt, NULL) != SQLITE_OK) {
        DB_UNLOCK();
        return false;
    }
    sqlite3_bind_int(stmt, 1, user_id);
    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    if (rc != SQLITE_DONE) {
        DB_UNLOCK();
        return false;
    }
    if (deleted_count) {
        *deleted_count = sqlite3_changes(g_db);
    }
    DB_UNLOCK();
    return true;
}

/* ==========================================================================
   Trash / Restore Operations (Strictly Per User)
   ========================================================================== */

bool db_trash_list(int user_id, StrBuf *out_json) {
    DB_LOCK();
    char jsql[640];
    snprintf(jsql, sizeof(jsql),
             "%s WHERE j.user_id = ? AND j.deleted_at != '' ORDER BY j.deleted_at DESC, j.id DESC;",
             JOURNAL_SELECT_JOIN);

    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(g_db, jsql, -1, &stmt, NULL) != SQLITE_OK) {
        DB_UNLOCK();
        return false;
    }
    sqlite3_bind_int(stmt, 1, user_id);

    sb_append(out_json, "{\"entries\":[");
    bool first = true;
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        if (!first) sb_append_char(out_json, ',');
        first = false;
        append_journal_row(out_json, stmt);
    }
    sqlite3_finalize(stmt);
    sb_append(out_json, "],\"todos\":[");

    char tsql[384];
    snprintf(tsql, sizeof(tsql),
             "SELECT %s FROM todos WHERE user_id = ? AND deleted_at != '' ORDER BY deleted_at DESC, id DESC;",
             TODO_SELECT_COLS);
    if (sqlite3_prepare_v2(g_db, tsql, -1, &stmt, NULL) != SQLITE_OK) {
        DB_UNLOCK();
        return false;
    }
    sqlite3_bind_int(stmt, 1, user_id);

    first = true;
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        if (!first) sb_append_char(out_json, ',');
        first = false;
        append_todo_row(out_json, stmt);
    }
    sqlite3_finalize(stmt);
    sb_append(out_json, "]}");

    DB_UNLOCK();
    return true;
}

bool db_trash_restore_journal(int user_id, int id, bool *found) {
    DB_LOCK();
    *found = false;
    const char *sql =
        "UPDATE journal_entries SET deleted_at = '' WHERE id = ? AND user_id = ? AND deleted_at != '';";
    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        DB_UNLOCK();
        return false;
    }
    sqlite3_bind_int(stmt, 1, id);
    sqlite3_bind_int(stmt, 2, user_id);
    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    if (rc != SQLITE_DONE) {
        DB_UNLOCK();
        return false;
    }
    *found = (sqlite3_changes(g_db) > 0);
    DB_UNLOCK();
    return true;
}

bool db_trash_purge_journal(int user_id, int id, bool *found) {
    DB_LOCK();
    *found = false;
    const char *sql =
        "DELETE FROM journal_entries WHERE id = ? AND user_id = ? AND deleted_at != '';";
    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        DB_UNLOCK();
        return false;
    }
    sqlite3_bind_int(stmt, 1, id);
    sqlite3_bind_int(stmt, 2, user_id);
    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    if (rc != SQLITE_DONE) {
        DB_UNLOCK();
        return false;
    }
    *found = (sqlite3_changes(g_db) > 0);
    DB_UNLOCK();
    return true;
}

bool db_trash_restore_todo(int user_id, int id, bool *found) {
    DB_LOCK();
    *found = false;
    const char *sql =
        "UPDATE todos SET deleted_at = '' WHERE id = ? AND user_id = ? AND deleted_at != '';";
    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        DB_UNLOCK();
        return false;
    }
    sqlite3_bind_int(stmt, 1, id);
    sqlite3_bind_int(stmt, 2, user_id);
    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    if (rc != SQLITE_DONE) {
        DB_UNLOCK();
        return false;
    }
    *found = (sqlite3_changes(g_db) > 0);
    DB_UNLOCK();
    return true;
}

bool db_trash_purge_todo(int user_id, int id, bool *found) {
    DB_LOCK();
    *found = false;
    const char *sql =
        "DELETE FROM todos WHERE id = ? AND user_id = ? AND deleted_at != '';";
    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        DB_UNLOCK();
        return false;
    }
    sqlite3_bind_int(stmt, 1, id);
    sqlite3_bind_int(stmt, 2, user_id);
    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    if (rc != SQLITE_DONE) {
        DB_UNLOCK();
        return false;
    }
    *found = (sqlite3_changes(g_db) > 0);
    DB_UNLOCK();
    return true;
}

bool db_trash_empty(int user_id) {
    DB_LOCK();
    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(g_db, "DELETE FROM journal_entries WHERE user_id = ? AND deleted_at != '';", -1, &stmt, NULL) == SQLITE_OK) {
        sqlite3_bind_int(stmt, 1, user_id);
        sqlite3_step(stmt);
        sqlite3_finalize(stmt);
    }
    if (sqlite3_prepare_v2(g_db, "DELETE FROM todos WHERE user_id = ? AND deleted_at != '';", -1, &stmt, NULL) == SQLITE_OK) {
        sqlite3_bind_int(stmt, 1, user_id);
        sqlite3_step(stmt);
        sqlite3_finalize(stmt);
    }
    DB_UNLOCK();
    return true;
}

/* ==========================================================================
   Opt-In Legacy Contact Operations
   ========================================================================== */

bool db_legacy_get_settings(int user_id, const char *username, StrBuf *out_json) {
    DB_LOCK();
    const char *self_sql =
        "SELECT legacy_enabled, legacy_contact_username, legacy_note "
        "FROM users WHERE id = ?;";
    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(g_db, self_sql, -1, &stmt, NULL) != SQLITE_OK) {
        DB_UNLOCK();
        return false;
    }
    sqlite3_bind_int(stmt, 1, user_id);

    int enabled = 0;
    char contact[64] = {0};
    char note[512]   = {0};
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        enabled = sqlite3_column_int(stmt, 0);
        snprintf(contact, sizeof(contact), "%s", col_str(stmt, 1, ""));
        snprintf(note,    sizeof(note),    "%s", col_str(stmt, 2, ""));
    }
    sqlite3_finalize(stmt);

    sb_append_fmt(out_json, "{\"legacy_enabled\":%s,\"legacy_contact_username\":",
                  enabled ? "true" : "false");
    sb_append_json_string(out_json, contact);
    sb_append(out_json, ",\"legacy_note\":");
    sb_append_json_string(out_json, note);
    sb_append(out_json, ",\"granted_to_me\":[");

    const char *grants_sql =
        "SELECT id, username, display_name, legacy_note "
        "FROM users WHERE legacy_enabled = 1 AND id != ? "
        "AND LOWER(legacy_contact_username) = LOWER(?) "
        "ORDER BY display_name ASC;";
    if (sqlite3_prepare_v2(g_db, grants_sql, -1, &stmt, NULL) != SQLITE_OK) {
        DB_UNLOCK();
        return false;
    }
    sqlite3_bind_int(stmt,  1, user_id);
    sqlite3_bind_text(stmt, 2, username ? username : "", -1, SQLITE_TRANSIENT);

    bool first = true;
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        if (!first) sb_append_char(out_json, ',');
        first = false;
        sb_append_fmt(out_json, "{\"id\":%d,\"username\":", sqlite3_column_int(stmt, 0));
        sb_append_json_string(out_json, col_str(stmt, 1, ""));
        sb_append(out_json, ",\"display_name\":");
        sb_append_json_string(out_json, col_str(stmt, 2, ""));
        sb_append(out_json, ",\"legacy_note\":");
        sb_append_json_string(out_json, col_str(stmt, 3, ""));
        sb_append_char(out_json, '}');
    }
    sqlite3_finalize(stmt);
    sb_append(out_json, "]}");

    DB_UNLOCK();
    return true;
}

bool db_legacy_update_settings(int user_id, const char *self_username,
                               bool enabled, const char *contact_username,
                               const char *legacy_note, char *err_buf, size_t err_size) {
    if (err_buf && err_size > 0) err_buf[0] = '\0';

    const char *contact = contact_username ? contact_username : "";
    while (*contact == '@' || isspace((unsigned char)*contact)) contact++;

    DB_LOCK();
    char canonical_contact[64] = {0};

    if (enabled) {
        if (contact[0] == '\0') {
            DB_UNLOCK();
            snprintf(err_buf, err_size, "Choose a trusted contact username to enable Legacy Access");
            return false;
        }
        /* Reject self as legacy contact */
        if (self_username && strlen(self_username) == strlen(contact)) {
            bool same = true;
            for (size_t i = 0; contact[i]; i++) {
                if (tolower((unsigned char)contact[i]) != tolower((unsigned char)self_username[i])) {
                    same = false;
                    break;
                }
            }
            if (same) {
                DB_UNLOCK();
                snprintf(err_buf, err_size, "You cannot set yourself as your own Legacy Contact");
                return false;
            }
        }

        const char *find_sql = "SELECT username FROM users WHERE LOWER(username) = LOWER(?);";
        sqlite3_stmt *stmt = NULL;
        if (sqlite3_prepare_v2(g_db, find_sql, -1, &stmt, NULL) != SQLITE_OK) {
            DB_UNLOCK();
            snprintf(err_buf, err_size, "Database error");
            return false;
        }
        sqlite3_bind_text(stmt, 1, contact, -1, SQLITE_TRANSIENT);
        bool exists = false;
        if (sqlite3_step(stmt) == SQLITE_ROW) {
            exists = true;
            snprintf(canonical_contact, sizeof(canonical_contact), "%s", col_str(stmt, 0, ""));
        }
        sqlite3_finalize(stmt);

        if (!exists) {
            DB_UNLOCK();
            snprintf(err_buf, err_size, "No user found with that username");
            return false;
        }
    }

    const char *upd =
        "UPDATE users SET legacy_enabled = ?, legacy_contact_username = ?, legacy_note = ? "
        "WHERE id = ?;";
    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(g_db, upd, -1, &stmt, NULL) != SQLITE_OK) {
        DB_UNLOCK();
        snprintf(err_buf, err_size, "Database error");
        return false;
    }
    sqlite3_bind_int(stmt,  1, enabled ? 1 : 0);
    sqlite3_bind_text(stmt, 2, enabled ? canonical_contact : "", -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 3, (enabled && legacy_note) ? legacy_note : "", -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt,  4, user_id);

    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    DB_UNLOCK();

    if (rc != SQLITE_DONE) {
        snprintf(err_buf, err_size, "Failed to save legacy settings");
        return false;
    }
    return true;
}

bool db_legacy_list_entries(const char *viewer_username, const char *owner_username,
                            StrBuf *out_json, bool *authorized) {
    *authorized = false;
    DB_LOCK();

    const char *check_sql =
        "SELECT id, username, display_name, legacy_note "
        "FROM users WHERE LOWER(username) = LOWER(?) AND legacy_enabled = 1 "
        "AND LOWER(legacy_contact_username) = LOWER(?);";
    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(g_db, check_sql, -1, &stmt, NULL) != SQLITE_OK) {
        DB_UNLOCK();
        return false;
    }
    sqlite3_bind_text(stmt, 1, owner_username ? owner_username : "", -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, viewer_username ? viewer_username : "", -1, SQLITE_TRANSIENT);

    if (sqlite3_step(stmt) != SQLITE_ROW) {
        sqlite3_finalize(stmt);
        DB_UNLOCK();
        return true;
    }

    int owner_id = sqlite3_column_int(stmt, 0);
    char owner_uname[64];
    char owner_dname[96];
    char owner_note[512];
    snprintf(owner_uname, sizeof(owner_uname), "%s", col_str(stmt, 1, ""));
    snprintf(owner_dname, sizeof(owner_dname), "%s", col_str(stmt, 2, ""));
    snprintf(owner_note,  sizeof(owner_note),  "%s", col_str(stmt, 3, ""));
    sqlite3_finalize(stmt);

    *authorized = true;

    sb_append(out_json, "{\"owner\":{\"username\":");
    sb_append_json_string(out_json, owner_uname);
    sb_append(out_json, ",\"display_name\":");
    sb_append_json_string(out_json, owner_dname);
    sb_append(out_json, ",\"legacy_note\":");
    sb_append_json_string(out_json, owner_note);
    sb_append(out_json, "},\"entries\":[");

    char sql[640];
    snprintf(sql, sizeof(sql),
             "%s WHERE j.user_id = ? AND j.deleted_at = '' "
             "ORDER BY j.entry_date DESC, j.created_at DESC, j.id DESC;",
             JOURNAL_SELECT_JOIN);
    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        DB_UNLOCK();
        return false;
    }
    sqlite3_bind_int(stmt, 1, owner_id);

    bool first = true;
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        if (!first) sb_append_char(out_json, ',');
        first = false;
        append_journal_row(out_json, stmt);
    }
    sqlite3_finalize(stmt);
    sb_append(out_json, "]}");

    DB_UNLOCK();
    return true;
}
