#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <wincrypt.h>
#include <string.h>
#include "base64.h"

bool base64url_encode(const unsigned char* data, size_t length, char* out, size_t capacity) {
    DWORD n = (DWORD)capacity;
    if (!CryptBinaryToStringA(data, (DWORD)length, CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF, out, &n))
        return false;
    while (n && out[n - 1] == '=')
        --n;
    out[n] = '\0';
    for (DWORD i = 0; i < n; ++i) {
        if (out[i] == '+')
            out[i] = '-';
        else if (out[i] == '/')
            out[i] = '_';
    }
    return true;
}

bool base64url_decode(const char* raw, size_t length, char dest[257]) {
    if (!length || length > 256)
        return false;
    char padded[261], canonical[350];
    size_t n = length;
    for (size_t i = 0; i < length; ++i)
        padded[i] = raw[i] == '-' ? '+' : raw[i] == '_' ? '/' : raw[i];
    while (n % 4)
        padded[n++] = '=';
    padded[n] = '\0';
    DWORD size = 256;
    if (!CryptStringToBinaryA(padded, (DWORD)n, CRYPT_STRING_BASE64, (BYTE*)dest, &size, NULL, NULL))
        return false;
    dest[size] = '\0';
    return size == strlen(dest) && base64url_encode((const BYTE*)dest, size, canonical, sizeof canonical) &&
           strlen(canonical) == length && memcmp(raw, canonical, length) == 0;
}
