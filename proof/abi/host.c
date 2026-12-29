// Single-threaded host. Blood borrows bytes and returns a token, never a native pointer.
#include "abi.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <dirent.h>
#include <unistd.h>
#include <fcntl.h>
#endif

#define CHECK(test) do { if (!(test)) { fprintf(stderr,"failed at %d: %s\n",__LINE__,#test); exit(1); } } while (0)

static unsigned handle_count(void) {
#ifdef _WIN32
    DWORD n;
    CHECK(GetProcessHandleCount(GetCurrentProcess(), &n));
    return n;
#else
    DIR *d = opendir("/proc/self/fd");
    CHECK(d);
    unsigned n = 0;
    while (readdir(d)) ++n;
    CHECK(closedir(d) == 0);
    return n;
#endif
}

typedef struct {
    uint64_t token;
#ifdef _WIN32
    HANDLE resource;
#else
    int resource;
#endif
} Slot;

static void acquire(Slot *s, uint64_t serial) {
    CHECK(!s->token);
#ifdef _WIN32
    s->resource = CreateEventW(NULL, FALSE, FALSE, NULL);
    CHECK(s->resource != NULL);
#else
    s->resource = open("/dev/null", O_RDONLY);
    CHECK(s->resource >= 0);
#endif
    s->token = UINT64_C(0xfedcba9800000000) | serial;
}

static int release(Slot *s, uint64_t token) {
    if (!token || token != s->token) return 0;
    s->token = 0;
#ifdef _WIN32
    CHECK(CloseHandle(s->resource));
#else
    CHECK(close(s->resource) == 0);
#endif
    return 1;
}

int main(void) {
    // UTF-8 B, embedded NUL, flower. No terminator in this view.
    const uint8_t in[] = {0x42,0,0xf0,0x9f,0x8c,0xb8};
    const size_t n = sizeof in;
    uint8_t out[sizeof in + 1];
    Slot slot = {0};
    uint64_t old = 0;
    CHECK(bloom_echo(0, in, n, n, out, n) == 0);
    CHECK(blood_last_trap_code() == 0);
    const unsigned before = handle_count();
    for (unsigned i = 1; i <= 100; ++i) {
        acquire(&slot, i);
        CHECK(!release(&slot, old));
        memset(out, 0xa5, sizeof out);
        const uint64_t invalid[] = {n-1, n+1, UINT64_MAX};
        for (unsigned j = 0; j < 3; ++j) {
            CHECK(!bloom_echo(slot.token, in, n, invalid[j], out, n));
            CHECK(blood_last_trap_code() == 0);
        }
        CHECK(!bloom_echo(slot.token, in, n, n, out, n-1));
        CHECK(blood_last_trap_code() == 0);
        for (size_t j = 0; j < sizeof out; ++j) CHECK(out[j] == 0xa5);
        old = bloom_echo(slot.token, in, n, n, out, n);
        CHECK(blood_last_trap_code() == 0);
        CHECK(old == slot.token && !memcmp(in, out, n) && out[n] == 0xa5);
        CHECK(release(&slot, old));
        CHECK(!release(&slot, old));
    }
    const unsigned after = handle_count();
    CHECK(before == after);
    printf("PASS cycles=100 handles=%u->%u utf8=4200f09f8cb8 rejects=400\n", before, after);
    return 0;
}
