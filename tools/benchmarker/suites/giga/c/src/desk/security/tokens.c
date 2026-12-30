#include "tokens.h"
#include "../codec/base64.h"
#include "../codec/json.h"
#include <stdint.h>
#include <stdio.h>

#define HEADER "eyJhbGciOiJIUzI1NiIsInR5cCI6IkpXVCJ9."
static const uint64_t now = 1700000000;

DeskError issue(Keys keys, User user, char token[512]) {
    unsigned char digest[32];
    char claims[192], payload[260], signature[45];
    int n = snprintf(
        claims, sizeof claims,
        "{\"aud\":\"giga\",\"exp\":%llu,\"iat\":%llu,\"iss\":\"desk\",\"role\":\"%s\",\"sub\":\"%d\",\"tenant\":%d}",
        now + 3600, now, user.role == AGENT ? "agent" : "member", user.id, user.tenant);
    if (n <= 0 || (size_t)n >= sizeof claims ||
        !base64url_encode((const unsigned char*)claims, (size_t)n, payload, sizeof payload))
        return D_STORAGE;
    n = snprintf(token, 512, HEADER "%s", payload);
    if (n <= 0 || n + 45 > 512 || !hmac_sha256(keys.signing, token, (size_t)n, digest) ||
        !base64url_encode(digest, 32, signature, sizeof signature))
        return D_STORAGE;
    token[n] = '.';
    memcpy(token + n + 1, signature, 44);
    return D_OK;
}

static bool timestamp(const char** cursor, uint64_t* value) {
    if (strspn(*cursor, "0123456789") != 10 || **cursor == '0')
        return false;
    *value = strtoull(*cursor, NULL, 10);
    *cursor += 10;
    return true;
}

DeskError verify(Keys keys, const char* header, User* user) {
    if (!consume(&header, "Bearer "))
        return D_DENIED;
    const char* input = header;
    if (!consume(&header, HEADER))
        return D_DENIED;
    const char* dot = strchr(header, '.');
    if (!dot || strlen(dot + 1) != 43)
        return D_DENIED;
    unsigned char digest[32];
    char signature[45], payload[257];
    if (!hmac_sha256(keys.signing, input, (size_t)(dot - input), digest) ||
        !base64url_encode(digest, 32, signature, sizeof signature))
        return D_STORAGE;
    if (!fixed_equal(signature, dot + 1, 43) || !base64url_decode(header, (size_t)(dot - header), payload))
        return D_DENIED;

    const char* p = payload;
    uint64_t exp, iat;
    if (!consume(&p, "{\"aud\":\"giga\",\"exp\":") || !timestamp(&p, &exp) || !consume(&p, ",\"iat\":") ||
        !timestamp(&p, &iat) || iat > now || now >= exp || exp != iat + 3600 ||
        !consume(&p, ",\"iss\":\"desk\",\"role\":\""))
        return D_DENIED;
    if (consume(&p, "agent"))
        user->role = AGENT;
    else if (consume(&p, "member"))
        user->role = MEMBER;
    else
        return D_DENIED;
    if (!consume(&p, "\",\"sub\":\"") || !identifier(&p, &user->id) || !consume(&p, "\",\"tenant\":") ||
        !identifier(&p, &user->tenant) || strcmp(p, "}"))
        return D_DENIED;
    return D_OK;
}
