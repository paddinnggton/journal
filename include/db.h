#ifndef DB_H
#define DB_H

#include <stdbool.h>
#include <stddef.h>
#include "json.h"

#define DB_RECOVERY_KEY_LEN 24 /* e.g. DBK-A1B2-C3D4-E5F6 + NUL */

typedef struct {
    int  id;
    char username[64];
    char display_name[96];
} AuthUser;

typedef struct {
    const char *title;
    const char *body;
    const char *mood;
    int         energy;
    const char *entry_date;
    const char *weather;
    const char *location;
    const char *tags;
    const char *gratitude;
    const char *status;
    bool        pinned;
    bool        is_shared;
    const char *shared_with;
} JournalInput;

typedef struct {
    bool        has_status;
    const char *status;
    bool        has_pinned;
    bool        pinned;
    bool        has_is_shared;
    bool        is_shared;
    bool        has_shared_with;
    const char *shared_with;
} JournalPatch;

typedef struct {
    const char *title;
    const char *notes;
    const char *priority;
    const char *category;
    const char *due_date;
} TodoInput;

typedef struct {
    bool        has_title;
    const char *title;
    bool        has_notes;
    const char *notes;
    bool        has_priority;
    const char *priority;
    bool        has_category;
    const char *category;
    bool        has_due_date;
    const char *due_date;
    bool        has_completed;
    bool        completed;
} TodoPatch;

bool db_init(const char *db_path);
void db_close(void);

/* User, Session & Recovery operations */
bool db_user_register(const char *username, const char *display_name, const char *password,
                      AuthUser *out_user, char out_recovery_key[DB_RECOVERY_KEY_LEN],
                      bool *username_taken);
bool db_user_authenticate(const char *username, const char *password, AuthUser *out_user, bool *valid);
bool db_user_reset_with_recovery(const char *username, const char *recovery_key, const char *new_password,
                                 char out_new_recovery_key[DB_RECOVERY_KEY_LEN], bool *valid);
bool db_user_admin_reset_password(const char *username, const char *new_password,
                                  char out_new_recovery_key[DB_RECOVERY_KEY_LEN], bool *found);
bool db_session_create(int user_id, char *out_token, size_t out_token_size);
bool db_session_lookup(const char *token, AuthUser *out_user);
bool db_session_delete(const char *token);
bool db_users_list_others(int current_user_id, StrBuf *out_json);

/* Journal operations (strictly user-scoped + explicit opt-in sharing + soft-delete) */
bool db_journal_list_own(int user_id, StrBuf *out_json);
bool db_journal_list_shared_with(int current_user_id, const char *current_username, StrBuf *out_json);
bool db_journal_create(int user_id, const JournalInput *in, StrBuf *out_json);
bool db_journal_update(int user_id, int id, const JournalInput *in, StrBuf *out_json, bool *found);
bool db_journal_patch(int user_id, int id, const JournalPatch *patch, StrBuf *out_json, bool *found);
bool db_journal_delete(int user_id, int id, bool *found);

/* Todo operations (strictly private per user + soft-delete) */
bool db_todo_list(int user_id, StrBuf *out_json);
bool db_todo_create(int user_id, const TodoInput *in, StrBuf *out_json);
bool db_todo_update(int user_id, int id, const TodoPatch *patch, StrBuf *out_json, bool *found);
bool db_todo_delete(int user_id, int id, bool *found);
bool db_todo_clear_completed(int user_id, int *deleted_count);

/* Trash / Recovery operations (strictly per user) */
bool db_trash_list(int user_id, StrBuf *out_json);
bool db_trash_restore_journal(int user_id, int id, bool *found);
bool db_trash_purge_journal(int user_id, int id, bool *found);
bool db_trash_restore_todo(int user_id, int id, bool *found);
bool db_trash_purge_todo(int user_id, int id, bool *found);
bool db_trash_empty(int user_id);

/* Opt-in Legacy Contact & Personal Export operations */
bool db_legacy_get_settings(int user_id, const char *username, StrBuf *out_json);
bool db_legacy_update_settings(int user_id, const char *self_username,
                               bool enabled, const char *contact_username,
                               const char *legacy_note, char *err_buf, size_t err_size);
bool db_legacy_list_entries(const char *viewer_username, const char *owner_username,
                            StrBuf *out_json, bool *authorized);

#endif
