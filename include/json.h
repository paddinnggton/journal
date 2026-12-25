#ifndef JSON_H
#define JSON_H

#include <stddef.h>
#include <stdbool.h>

typedef struct {
    char  *data;
    size_t len;
    size_t cap;
} StrBuf;

void sb_init(StrBuf *sb);
void sb_free(StrBuf *sb);
bool sb_append(StrBuf *sb, const char *str);
bool sb_append_n(StrBuf *sb, const char *str, size_t n);
bool sb_append_char(StrBuf *sb, char c);
bool sb_append_fmt(StrBuf *sb, const char *fmt, ...);
bool sb_append_json_string(StrBuf *sb, const char *str);

/* Simple flat JSON object field extractors */
bool json_get_string(const char *json, const char *key, char *out, size_t out_size);
bool json_get_bool(const char *json, const char *key, bool *out);
bool json_get_int(const char *json, const char *key, int *out);

#endif
