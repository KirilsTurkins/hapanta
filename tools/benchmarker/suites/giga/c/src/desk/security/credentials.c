#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <bcrypt.h>
#include <stdio.h>
#include <string.h>
#include "credentials.h"

bool hmac_sha256(const char* key, const char* input, size_t length, unsigned char tag[32]) {
    return BCryptHash(BCRYPT_HMAC_SHA256_ALG_HANDLE, (PUCHAR)key, (ULONG)strlen(key), (PUCHAR)input,
                      (ULONG)length, tag, 32) >= 0;
}

bool fixed_equal(const volatile char* a, const volatile char* b, size_t n) {
    unsigned diff = 0;
    for (size_t i = 0; i < n; ++i)
        diff |= (unsigned char)(a[i] ^ b[i]);
    return diff == 0;
}

DeskError check_key(const char* secret, const char* key, const char stored[65]) {
    unsigned char digest[32];
    char proof[65];
    if (!hmac_sha256(secret, key, strlen(key), digest))
        return D_STORAGE;
    for (int i = 0; i < 32; ++i)
        snprintf(proof + 2 * i, 3, "%02x", (unsigned)digest[i]);
    return fixed_equal(proof, stored, 64) ? D_OK : D_DENIED;
}
