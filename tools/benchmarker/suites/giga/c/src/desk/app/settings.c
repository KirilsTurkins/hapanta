#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "settings.h"
#include "../domain/watches/watch.h"
#include <string.h>

// An RCDATA resource is a bounded byte sequence with no terminator.
int watch_limit(void) {
    HRSRC info = FindResource(NULL, TEXT("APPLICATION"), RT_RCDATA);
    HGLOBAL data = info ? LoadResource(NULL, info) : NULL;
    const char* text = data ? LockResource(data) : NULL;
    if (!text)
        return 0;
    size_t n = SizeofResource(NULL, info);
    if (n && text[n - 1] == '\n') {
        --n;
        if (n && text[n - 1] == '\r')
            --n;
    }
    static const char key[] = "watches.limit=";
    const size_t start = sizeof key - 1;
    if (n <= start || n > start + 2 || memcmp(text, key, start) || text[start] == '0')
        return 0;
    int limit = 0;
    for (size_t i = start; i < n; ++i) {
        if (text[i] < '0' || text[i] > '9')
            return 0;
        limit = 10 * limit + (text[i] - '0');
    }
    return limit <= WATCH_CAPACITY ? limit : 0;
}
