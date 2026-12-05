// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef TG3000_SHA1_H
#define TG3000_SHA1_H

#include <stddef.h>
#include <stdint.h>

void sha1(const uint8_t* data, size_t len, uint8_t out[20]);

/* The same, in pieces (the save state files: the program file, a state's memory). */
typedef struct {
    uint32_t state[5];
    uint64_t len;
    uint8_t buf[64];
    size_t n;
} sha1_ctx;

void sha1_init(sha1_ctx* c);
void sha1_update(sha1_ctx* c, const void* data, size_t len);
void sha1_final(sha1_ctx* c, uint8_t out[20]);

/* HMAC-SHA-1 (RFC 2104) of the pieces given to sha1_update after hmac_sha1_init; the key
   at most 64 bytes. */
void hmac_sha1_init(sha1_ctx* c, const uint8_t* key, size_t key_len);
void hmac_sha1_final(sha1_ctx* c, const uint8_t* key, size_t key_len, uint8_t out[20]);

#endif
