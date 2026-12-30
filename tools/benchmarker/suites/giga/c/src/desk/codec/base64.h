#pragma once
#include <stdbool.h>
#include <stddef.h>

bool base64url_encode(const unsigned char* data, size_t length, char* out, size_t capacity);
bool base64url_decode(const char* raw, size_t length, char dest[257]);
