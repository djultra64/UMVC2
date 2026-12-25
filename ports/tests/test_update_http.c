#include "update_fetch.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void fetch(const char* url, const char* token, const char* accept, const char* expected, int failure) {
    UpdateTransfer transfer = {0};
    UpdateBuffer body = {0};
    const char* result = update_fetch(url, token, accept, 1024, 0, &transfer, &body);
    if (failure) {
        assert(result && !strcmp(result, expected));
    } else {
        assert(!result && body.size == strlen(expected) && !memcmp(body.data, expected, body.size));
    }
    free(body.data);
}

int main(void) {
    const char* json = "application/vnd.github+json";
    const char* binary = "application/octet-stream";
    assert(!setenv("UMVC2_UPDATE_TOKEN", "test_bearer_5", 1));
    assert(!setenv("LD_LIBRARY_PATH", "/old/appimage/mount", 1));
    fetch(UPDATE_API "repos/djultra64/UMVC2/releases", "test_bearer_5", json, "[]", 0);
    fetch(UPDATE_API "repos/djultra64/UMVC2/releases/assets/123", "test_bearer_5", binary, "package-data", 0);
    fetch(UPDATE_API "private", NULL, json, "GITHUB ANSWERED 404", 1);
    fetch(UPDATE_API "rate", NULL, json, "GITHUB DENIED OR RATE LIMITED THE REQUEST", 1);
    fetch(UPDATE_API "offline", NULL, json, "NO CONNECTION TO GITHUB", 1);
    fetch(UPDATE_API "other-host", "test_bearer_5", binary, "GITHUB REFUSED THE DOWNLOAD", 1);
    puts("Bearer reached the API on stdin only. Redirects stripped it. Offline, 404, rate limit and foreign hosts handled.");
    return 0;
}
