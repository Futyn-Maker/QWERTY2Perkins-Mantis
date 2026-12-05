#include <stdio.h>
#include <string.h>

#include "sha256.h"

static int failures;

static void check(const char *name, const void *data, size_t size, size_t chunk, const char *expected)
{
    struct sha256 hash;
    unsigned char digest[32];
    char hex[65];
    const unsigned char *bytes = data;

    sha256_init(&hash);
    for (size_t done = 0; done < size; done += chunk)
        sha256_update(&hash, bytes + done, size - done < chunk ? size - done : chunk);
    sha256_final(&hash, digest);
    sha256_hex(digest, hex);
    if (strcmp(hex, expected) != 0) {
        fprintf(stderr, "%s (chunks of %zu): %s, expected %s\n", name, chunk, hex, expected);
        failures++;
    }
}

int main(void)
{
    static char million[1000000];
    static const char two_blocks[] = "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq";
    static const size_t chunks[] = {1, 3, 55, 56, 63, 64, 65, 4096};

    memset(million, 'a', sizeof million);
    for (size_t i = 0; i < sizeof chunks / sizeof chunks[0]; i++) {
        check("empty", "", 0, chunks[i], "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
        check("abc", "abc", 3, chunks[i], "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
        check("448 bits", two_blocks, strlen(two_blocks), chunks[i],
              "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
        check("a million a", million, sizeof million, chunks[i],
              "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
    }
    if (failures) {
        fprintf(stderr, "test-sha256: %d failed\n", failures);
        return 1;
    }
    puts("test-sha256: ok");
    return 0;
}
