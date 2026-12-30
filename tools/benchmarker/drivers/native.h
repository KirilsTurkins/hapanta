// Single translation unit for each of the C and C++ runners.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
#ifdef __cplusplus
#include <algorithm>
#include <array>
#include <numeric>
#include <span>
#include <string>
#include <string_view>
#include <charconv>
#include <vector>
#endif

typedef struct Data {
    int n, na, nb, nc;
    int32_t *a, *b, *c;
    double *x, *y;
    uint8_t* raw;
#ifdef __cplusplus
    std::span<const int32_t> A() const {
        return {a, static_cast<size_t>(na)};
    }
    std::span<const int32_t> B() const {
        return {b, static_cast<size_t>(nb)};
    }
    std::span<const int32_t> C() const {
        return {c, static_cast<size_t>(nc)};
    }
#endif
} Data;

static void* allocate(size_t count, size_t size) {
    void* ptr = calloc(count ? count : 1, size);
    if (!ptr) {
        fputs("out of memory\n", stderr);
        exit(2);
    }
    return ptr;
}

#ifndef __cplusplus
// Shared by the two C workloads that use insertion boundaries.
static int first_at_least(const int32_t* a, int n, int32_t key) {
    int lo = 0, hi = n;
    while (lo < hi) {
        int mid = lo + (hi - lo) / 2;
        if (a[mid] < key)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo;
}
#endif

// Services return the entire binary response. The C and C++ drivers own it
// until after the clock stops and compare it with the first checked result.
#ifdef __cplusplus
using Output = std::string;
static int length(const Output* out) {
    return (int)out->size();
}
static const uint8_t* body(const Output* out) {
    return (const uint8_t*)out->data();
}
static void dispose(Output*) {}
static void append_bytes(Output* out, const void* bytes, int n) {
    out->append((const char*)bytes, n);
}
#else
typedef struct {
    uint8_t* bytes;
    int size, capacity;
} Output;
static int length(const Output* out) {
    return out->size;
}
static const uint8_t* body(const Output* out) {
    return out->bytes;
}
static void dispose(Output* out) {
    free(out->bytes);
}
static void append_bytes(Output* out, const void* bytes, int n) {
    if (out->size + n > out->capacity) {
        int capacity = (out->size + n) * 2 + 64;
        uint8_t* p = realloc(out->bytes, capacity);
        if (!p)
            exit(4);
        out->bytes = p;
        out->capacity = capacity;
    }
    memcpy(out->bytes + out->size, bytes, n);
    out->size += n;
}
static void push(Output* out, uint8_t v) {
    if (out->size < out->capacity)
        out->bytes[out->size++] = v;
    else
        append_bytes(out, &v, 1);
}
#endif

// Report rows and PGM headers have a fixed number of bounded numeric fields.
static void rowf(Output* out, const char* format, ...) {
    char temp[128];
    va_list args;
    va_start(args, format);
    int n = vsnprintf(temp, sizeof(temp), format, args);
    va_end(args);
    if (n < 0 || n >= (int)sizeof(temp))
        exit(4);
    append_bytes(out, temp, n);
}

// SUITE_SOURCES

typedef int64_t (*Work)(const Data*);
static Work choose(const char* name) {
    // SUITE_CASES
    return NULL;
}

typedef Output (*Service)(const Data*);
static Service choose_service(const char* name) {
    // SYSTEM_CASES
    return NULL;
}
static int read_int(void) {
    int c;
    do {
        c = _getchar_nolock();
        if (c == EOF)
            exit(3);
    } while (c <= ' ');
    int sign = 1;
    if (c == '-') {
        sign = -1;
        c = _getchar_nolock();
    }
    if (c < '0' || c > '9')
        exit(3);
    int x = 0;
    do {
        x = x * 10 + c - '0';
        c = _getchar_nolock();
    } while (c >= '0' && c <= '9');
    return x * sign;
}

static int32_t* read_vector(int n) {
    int32_t* v = (int32_t*)allocate(n, sizeof(*v));
    for (int i = 0; i < n; i++)
        v[i] = read_int();
    return v;
}

static double* doubles(const int32_t* src, int n) {
    double* out = (double*)allocate(n, sizeof(*out));
    for (int i = 0; i < n; i++)
        out[i] = src[i];
    return out;
}

int main(int argc, char** argv) {
    if (argc != 3)
        return 2;
    // Reload the target on every invocation, so identical inputs cannot
    // cause an optimizer to substitute the previous answer.
    Work volatile run = choose(argv[1]);
    Service volatile service = choose_service(argv[1]);
    if (!run && !service)
        return 2;
    Data d = {0};
    d.n = read_int();
    d.na = read_int();
    d.nb = read_int();
    d.nc = read_int();
    d.a = read_vector(d.na);
    d.b = read_vector(d.nb);
    d.c = read_vector(d.nc);
    if (service || !strcmp(argv[2], "bytes")) {
        d.raw = (uint8_t*)allocate(d.na, sizeof(*d.raw));
        for (int i = 0; i < d.na; i++)
            d.raw[i] = (uint8_t)d.a[i];
        free(d.a);
        d.a = NULL;
    }
    if (!strcmp(argv[2], "double") || !strcmp(argv[2], "matrix") || !strcmp(argv[2], "rows")) {
        d.x = doubles(d.a, d.na);
        d.y = doubles(d.b, d.nb);
        free(d.a);
        free(d.b);
        d.a = d.b = NULL;
    }
#ifdef __cplusplus
    Output original;
#else
    Output original = {0};
#endif
    if (service) {
        original = service(&d);
        putchar('[');
        for (int i = 0; i < length(&original); i++) {
            if (i)
                putchar(' ');
            printf("%u", (unsigned)body(&original)[i]);
        }
        puts("]");
    }
    LARGE_INTEGER hz, begin, end;
    if (!QueryPerformanceFrequency(&hz))
        return 4;
    printf("%lld\n", (long long)hz.QuadPart);
    fflush(stdout);
    for (;;) {
        int count = read_int();
        if (count == 0)
            break;
        int64_t ticks = 0, answer = 0;
        for (int i = 0; i < count; i++) {
            int64_t value;
            if (service) {
                QueryPerformanceCounter(&begin);
                Output response = service(&d);
                QueryPerformanceCounter(&end);
                value = length(&response);
                if (value != length(&original) ||
                    (value && memcmp(body(&response), body(&original), value))) {
                    fputs("system output changed\n", stderr);
                    return 5;
                }
                dispose(&response);
            } else {
                QueryPerformanceCounter(&begin);
                value = run(&d);
                QueryPerformanceCounter(&end);
            }
            if (i && answer != value) {
                fputs("unstable result\n", stderr);
                return 5;
            }
            answer = value;
            ticks += end.QuadPart - begin.QuadPart;
        }
        printf("%lld %lld\n", (long long)ticks, (long long)answer);
        fflush(stdout);
    }
    dispose(&original);
    free(d.a);
    free(d.b);
    free(d.c);
    free(d.x);
    free(d.y);
    free(d.raw);
    return 0;
}
