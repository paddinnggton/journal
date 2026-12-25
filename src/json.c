#include "json.h"

#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void sb_init(StrBuf *sb) {
    sb->data = NULL;
    sb->len  = 0;
    sb->cap  = 0;
}

void sb_free(StrBuf *sb) {
    free(sb->data);
    sb->data = NULL;
    sb->len  = 0;
    sb->cap  = 0;
}

static bool sb_reserve(StrBuf *sb, size_t extra) {
    size_t needed = sb->len + extra + 1;
    if (needed <= sb->cap) {
        return true;
    }
    size_t new_cap = sb->cap ? sb->cap * 2 : 256;
    while (new_cap < needed) {
        new_cap *= 2;
    }
    char *next = (char *)realloc(sb->data, new_cap);
    if (!next) {
        return false;
    }
    sb->data = next;
    sb->cap  = new_cap;
    return true;
}

bool sb_append_n(StrBuf *sb, const char *str, size_t n) {
    if (!sb_reserve(sb, n)) {
        return false;
    }
    if (n > 0) {
        memcpy(sb->data + sb->len, str, n);
        sb->len += n;
    }
    sb->data[sb->len] = '\0';
    return true;
}

bool sb_append(StrBuf *sb, const char *str) {
    return sb_append_n(sb, str, strlen(str));
}

bool sb_append_char(StrBuf *sb, char c) {
    return sb_append_n(sb, &c, 1);
}

bool sb_append_fmt(StrBuf *sb, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int needed = vsnprintf(NULL, 0, fmt, ap);
    va_end(ap);
    if (needed < 0) {
        return false;
    }
    if (!sb_reserve(sb, (size_t)needed)) {
        return false;
    }
    va_start(ap, fmt);
    vsnprintf(sb->data + sb->len, (size_t)needed + 1, fmt, ap);
    va_end(ap);
    sb->len += (size_t)needed;
    return true;
}

bool sb_append_json_string(StrBuf *sb, const char *str) {
    if (!str) {
        str = "";
    }
    if (!sb_append_char(sb, '"')) {
        return false;
    }
    for (const unsigned char *p = (const unsigned char *)str; *p; p++) {
        switch (*p) {
            case '"':  if (!sb_append(sb, "\\\"")) return false; break;
            case '\\': if (!sb_append(sb, "\\\\")) return false; break;
            case '\b': if (!sb_append(sb, "\\b"))  return false; break;
            case '\f': if (!sb_append(sb, "\\f"))  return false; break;
            case '\n': if (!sb_append(sb, "\\n"))  return false; break;
            case '\r': if (!sb_append(sb, "\\r"))  return false; break;
            case '\t': if (!sb_append(sb, "\\t"))  return false; break;
            default:
                if (*p < 0x20) {
                    if (!sb_append_fmt(sb, "\\u%04x", *p)) return false;
                } else {
                    if (!sb_append_char(sb, (char)*p)) return false;
                }
                break;
        }
    }
    return sb_append_char(sb, '"');
}

static const char *skip_ws(const char *p) {
    while (*p && isspace((unsigned char)*p)) {
        p++;
    }
    return p;
}

static const char *skip_json_string(const char *p) {
    if (*p != '"') {
        return p;
    }
    p++;
    while (*p) {
        if (*p == '\\' && p[1]) {
            p += 2;
            continue;
        }
        if (*p == '"') {
            return p + 1;
        }
        p++;
    }
    return p;
}

static const char *skip_json_value(const char *p) {
    p = skip_ws(p);
    if (*p == '"') {
        return skip_json_string(p);
    }
    if (*p == '{' || *p == '[') {
        char open  = *p;
        char close = (open == '{') ? '}' : ']';
        int  depth = 1;
        p++;
        while (*p && depth > 0) {
            if (*p == '"') {
                p = skip_json_string(p);
            } else if (*p == open) {
                depth++;
                p++;
            } else if (*p == close) {
                depth--;
                p++;
            } else {
                p++;
            }
        }
        return p;
    }
    while (*p && *p != ',' && *p != '}' && *p != ']' && !isspace((unsigned char)*p)) {
        p++;
    }
    return p;
}

static const char *find_json_field(const char *json, const char *key) {
    if (!json || !key) {
        return NULL;
    }
    size_t key_len = strlen(key);
    const char *p = skip_ws(json);
    if (*p != '{') {
        return NULL;
    }
    p++;

    while (*p) {
        p = skip_ws(p);
        if (*p == '}' || *p == '\0') {
            return NULL;
        }
        if (*p == ',') {
            p++;
            continue;
        }
        if (*p != '"') {
            return NULL;
        }
        const char *kstart = p + 1;
        const char *kend   = skip_json_string(p);
        if (kend <= kstart) {
            return NULL;
        }
        size_t klen = (size_t)((kend - 1) - kstart);
        p = skip_ws(kend);
        if (*p != ':') {
            return NULL;
        }
        p = skip_ws(p + 1);

        if (klen == key_len && strncmp(kstart, key, key_len) == 0) {
            return p;
        }
        p = skip_json_value(p);
    }
    return NULL;
}

bool json_get_string(const char *json, const char *key, char *out, size_t out_size) {
    if (!out || out_size == 0) {
        return false;
    }
    const char *p = find_json_field(json, key);
    if (!p || *p != '"') {
        return false;
    }
    p++;
    size_t w = 0;
    while (*p && *p != '"') {
        char c = *p++;
        if (c == '\\' && *p) {
            char esc = *p++;
            switch (esc) {
                case '"':  c = '"';  break;
                case '\\': c = '\\'; break;
                case '/':  c = '/';  break;
                case 'b':  c = '\b'; break;
                case 'f':  c = '\f'; break;
                case 'n':  c = '\n'; break;
                case 'r':  c = '\r'; break;
                case 't':  c = '\t'; break;
                default:   c = esc;  break;
            }
        }
        if (w + 1 < out_size) {
            out[w++] = c;
        }
    }
    out[w] = '\0';
    return *p == '"';
}

bool json_get_bool(const char *json, const char *key, bool *out) {
    if (!out) {
        return false;
    }
    const char *p = find_json_field(json, key);
    if (!p) {
        return false;
    }
    if (strncmp(p, "true", 4) == 0) {
        *out = true;
        return true;
    }
    if (strncmp(p, "false", 5) == 0) {
        *out = false;
        return true;
    }
    return false;
}

bool json_get_int(const char *json, const char *key, int *out) {
    if (!out) {
        return false;
    }
    const char *p = find_json_field(json, key);
    if (!p) {
        return false;
    }
    char *end = NULL;
    long val = strtol(p, &end, 10);
    if (end == p) {
        return false;
    }
    *out = (int)val;
    return true;
}
