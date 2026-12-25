#ifndef AUTH_H
#define AUTH_H

#include <stdbool.h>
#include <stddef.h>

#define AUTH_SALT_HEX_LEN   33   /* 16 bytes -> 32 hex chars + NUL */
#define AUTH_HASH_HEX_LEN   65   /* 32 bytes -> 64 hex chars + NUL */
#define AUTH_TOKEN_HEX_LEN  65   /* 32 bytes -> 64 hex chars + NUL */

bool auth_random_hex(char *out_hex, size_t num_bytes);
bool auth_hash_password(const char *password, const char *salt_hex, char out_hash_hex[AUTH_HASH_HEX_LEN]);
bool auth_verify_password(const char *password, const char *salt_hex, const char *expected_hash_hex);
bool auth_generate_token(char out_token[AUTH_TOKEN_HEX_LEN]);

#endif
