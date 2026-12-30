#pragma once
#include "../domain/failure.h"
#include <stddef.h>
#include <stdbool.h>

typedef struct {
    const char *signing, *login;
} Keys;

bool hmac_sha256(const char* key, const char* input, size_t length, unsigned char tag[32]);
bool fixed_equal(const volatile char* a, const volatile char* b, size_t n);
DeskError check_key(const char* secret, const char* key, const char stored[65]);
