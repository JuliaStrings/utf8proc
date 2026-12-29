#include "tests.h"

/* check one line in the format of GraphemeBreakTest.txt */
void checkline(const char *_buf, bool verbose) {
    size_t bi = 0, si = 0;
    utf8proc_uint8_t src[1024]; /* more than long enough for all of our tests */
    const unsigned char *buf = (const unsigned char *) _buf;

    while (buf[bi]) {
        bi = skipspaces(buf, bi);
        if (buf[bi] == 0xc3 && buf[bi+1] == 0xb7) { /* U+00f7 = grapheme break */
            src[si++] = '/';
            bi += 2;
        }
        else if (buf[bi] == 0xc3 && buf[bi+1] == 0x97) { /* U+00d7 = no break */
            bi += 2;
        }
        else if (buf[bi] == '#') { /* start of comments */
            break;
        }
        else if (buf[bi] == '/') { /* for convenience, also accept / as grapheme break */
            src[si++] = '/';
            bi += 1;
        }
        else { /* hex-encoded codepoint */
            size_t dest_len;
            size_t len = encode((unsigned char*) (src + si), &dest_len, buf + bi) - 1;
            si += dest_len; /* advance to NUL termination */
            bi += len;
        }
    }
    if (si && src[si-1] == '/')
        --si; /* no break after final grapheme */
    src[si] = 0; /* NUL-terminate */

    if (si) { /* test utf8proc_map */
        utf8proc_uint8_t utf8[1024]; /* copy src without 0xff grapheme separators */
        size_t i = 0, j = 0;
        utf8proc_ssize_t glen, k;
        utf8proc_uint8_t *g; /* utf8proc_map grapheme results */
        while (i < si) {
            if (src[i] != '/')
                utf8[j++] = src[i++];
            else
                i++;
        }
        glen = utf8proc_map(utf8, (utf8proc_ssize_t)j, &g, UTF8PROC_CHARBOUND);
        if (glen == UTF8PROC_ERROR_INVALIDUTF8) {
            /* the test file contains surrogate codepoints, which are only for UTF-16 */
            printf("line %zd: ignoring invalid UTF-8 codepoints\n", lineno);
        }
        else {
            check(glen >= 0, "utf8proc_map error = %s",
                utf8proc_errmsg(glen));
            for (k = 0; k <= glen; ++k)
                if (g[k] == 0xff)
                    g[k] = '/'; /* easier-to-read output (/ is not in test strings) */
            check(!strcmp((char*)g, (char*)src),
                "grapheme mismatch: \"%s\" instead of \"%s\"", (char*)g, (char*)src);
        }
        utf8proc_free(g);
    }

    if (si) { /* test manual calls to utf8proc_grapheme_break_stateful */
        utf8proc_int32_t state = 0, prev_codepoint = 0;
        size_t i = 0;
        utf8proc_bool expectbreak = false;
        do {
            utf8proc_int32_t codepoint;
            i += (size_t)utf8proc_iterate(src + i, (utf8proc_ssize_t)(si - i), &codepoint);
            check(codepoint >= 0, "invalid UTF-8 data");
            if (codepoint == 0x002F)
                expectbreak = true;
            else {
                if (prev_codepoint != 0) {
                    check(expectbreak == utf8proc_grapheme_break_stateful(prev_codepoint, codepoint, &state),
                          "grapheme mismatch: between 0x%04x and 0x%04x in \"%s\"", prev_codepoint, codepoint, (char*) src);
                }
                expectbreak = false;
                prev_codepoint = codepoint;
            }
        } while (i < si);
    }

    if (verbose)
        printf("passed grapheme test: \"%s\"\n", (char*) src);
}

int main(int argc, char **argv)
{
    unsigned char buf[8192];
    FILE *f = argc > 1 ? fopen(argv[1], "r") : NULL;

    check(f != NULL, "error opening GraphemeBreakTest.txt");
    while (simple_getline(buf, f) > 0) {
        if ((++lineno) % 100 == 0)
            printf("checking line %zd...\n", lineno);
        if (buf[0] == '#') continue;
        checkline((char *) buf, false);
    }
    fclose(f);
    printf("Passed tests after %zd lines!\n", lineno);
    lineno = 0; /* no line numbers for subsequent tests */

    printf("Performing regression tests...\n");

    /* issue 144 */
    {
        utf8proc_uint8_t input[] = {0xef,0xbf,0xbf,0xef,0xbf,0xbe,0x00}; /* "\uffff\ufffe" */
        utf8proc_uint8_t output[] = {0xff,0xef,0xbf,0xbf,0xff,0xef,0xbf,0xbe,0x00}; /* with 0xff grapheme markers */
        utf8proc_ssize_t glen;
        utf8proc_uint8_t *g;
        glen = utf8proc_map(input, 6, &g, UTF8PROC_CHARBOUND);
        check(!strcmp((char*)g, (char*)output), "mishandled u+ffff and u+fffe grapheme breaks");
        check(glen != 6, "mishandled u+ffff and u+fffe grapheme breaks");
        utf8proc_free(g);
    };

    /* issue 356: UTF8PROC_CHARBOUND must still insert 0xff markers when
       combined with UTF8PROC_COMPOSE or UTF8PROC_DECOMPOSE */
    {
        /* "e\u0301xy" -> NFC "\u00e9xy" with a marker before each grapheme */
        utf8proc_uint8_t input[] = {0x65,0xcc,0x81,0x78,0x79,0x00};
        utf8proc_uint8_t output[] = {0xff,0xc3,0xa9,0xff,0x78,0xff,0x79,0x00};
        utf8proc_ssize_t glen;
        utf8proc_uint8_t *g;
        glen = utf8proc_map(input, 0, &g, UTF8PROC_NULLTERM | UTF8PROC_CHARBOUND | UTF8PROC_COMPOSE);
        check(glen == 7, "CHARBOUND|COMPOSE returned length %zd, expected 7", glen);
        check(!strcmp((char*)g, (char*)output), "CHARBOUND|COMPOSE dropped grapheme markers");
        utf8proc_free(g);

        /* same input, decomposed: "e\u0301xy" is unchanged by NFD */
        {
            utf8proc_uint8_t nfd[] = {0xff,0x65,0xcc,0x81,0xff,0x78,0xff,0x79,0x00};
            glen = utf8proc_map(input, 0, &g, UTF8PROC_NULLTERM | UTF8PROC_CHARBOUND | UTF8PROC_DECOMPOSE);
            check(glen == 8, "CHARBOUND|DECOMPOSE returned length %zd, expected 8", glen);
            check(!strcmp((char*)g, (char*)nfd), "CHARBOUND|DECOMPOSE dropped grapheme markers");
            utf8proc_free(g);
        }
    };

    /* Hangul normalization without CHARBOUND must preserve the usual UTF-8 output. */
    {
        /* LV and LVT syllables, alone and followed by U+0301. */
        utf8proc_uint8_t input[][6] = {
            {0xea,0xb0,0x80,0x00},
            {0xea,0xb0,0x81,0x00},
            {0xea,0xb0,0x80,0xcc,0x81,0x00},
            {0xea,0xb0,0x81,0xcc,0x81,0x00}
        };
        utf8proc_uint8_t nfd[][12] = {
            {0xe1,0x84,0x80,0xe1,0x85,0xa1,0x00},
            {0xe1,0x84,0x80,0xe1,0x85,0xa1,0xe1,0x86,0xa8,0x00},
            {0xe1,0x84,0x80,0xe1,0x85,0xa1,0xcc,0x81,0x00},
            {0xe1,0x84,0x80,0xe1,0x85,0xa1,0xe1,0x86,0xa8,0xcc,0x81,0x00}
        };
        unsigned int norm[] = {UTF8PROC_COMPOSE, UTF8PROC_DECOMPOSE};
        size_t i, j;
        for (i = 0; i < sizeof(input) / sizeof(input[0]); i++) {
            for (j = 0; j < sizeof(norm) / sizeof(norm[0]); j++) {
                utf8proc_uint8_t *g, *expected = j ? nfd[i] : input[i];
                utf8proc_ssize_t glen = utf8proc_map(input[i], 0, &g, UTF8PROC_NULLTERM | UTF8PROC_STABLE | norm[j]);
                check(glen == (utf8proc_ssize_t)strlen((char*)expected), "Hangul normalization returned wrong length in case %zu/%zu", i, j);
                check(!memcmp(g, expected, (size_t)glen + 1), "Hangul normalization changed output in case %zu/%zu", i, j);
                utf8proc_free(g);
            }
        }
    };

    /* issue 373: same for Hangul syllables, which take a separate decomposition path */
    {
        /* U+AC00 (LV), U+AC01 (LVT), two syllables, a syllable followed by a T or V
           Jamo, syllables between Latin letters or before combining marks,
           and mixed Hangul/Jamo/ASCII */
        utf8proc_uint8_t input[][13] = {
            {0xea,0xb0,0x80,0x00},
            {0xea,0xb0,0x81,0x00},
            {0xea,0xb0,0x80,0xea,0xb0,0x80,0x00},
            {0xea,0xb0,0x80,0xe1,0x86,0xa8,0x00},
            {0xea,0xb0,0x80,0xe1,0x85,0xa1,0x00},
            {0x61,0xea,0xb0,0x80,0x62,0x00},
            {0xea,0xb0,0x80,0xcc,0x81,0x00},
            {0xea,0xb0,0x81,0xcc,0x81,0x00},
            {0x61,0xe1,0x84,0x80,0xea,0xb0,0x80,0xe1,0x86,0xa8,0x62,0x00}
        };
        utf8proc_uint8_t nfc[] = {0xff,0xea,0xb0,0x80,0x00};
        utf8proc_uint8_t nfd[] = {0xff,0xe1,0x84,0x80,0xe1,0x85,0xa1,0x00};
        unsigned int norm[] = {UTF8PROC_COMPOSE, UTF8PROC_DECOMPOSE};
        utf8proc_ssize_t glen;
        utf8proc_uint8_t *g;
        size_t i, j;
        glen = utf8proc_map(input[0], 0, &g, UTF8PROC_NULLTERM | UTF8PROC_CHARBOUND | UTF8PROC_COMPOSE);
        check(glen == 4 && !strcmp((char*)g, (char*)nfc), "CHARBOUND|COMPOSE dropped Hangul grapheme marker");
        utf8proc_free(g);
        glen = utf8proc_map(input[0], 0, &g, UTF8PROC_NULLTERM | UTF8PROC_CHARBOUND | UTF8PROC_DECOMPOSE);
        check(glen == 7 && !strcmp((char*)g, (char*)nfd), "CHARBOUND|DECOMPOSE dropped Hangul grapheme marker");
        utf8proc_free(g);
        for (i = 0; i < sizeof(input) / sizeof(input[0]); i++) {
            for (j = 0; j < sizeof(norm) / sizeof(norm[0]); j++) {
                utf8proc_uint8_t *separate, *combined;
                utf8proc_ssize_t separate_len, combined_len;
                glen = utf8proc_map(input[i], 0, &g, UTF8PROC_NULLTERM | norm[j]);
                separate_len = utf8proc_map(g, 0, &separate, UTF8PROC_NULLTERM | UTF8PROC_CHARBOUND);
                combined_len = utf8proc_map(input[i], 0, &combined, UTF8PROC_NULLTERM | UTF8PROC_CHARBOUND | norm[j]);
                check(glen >= 0 && separate_len >= 0 && combined_len >= 0, "Hangul two-step mapping failed in case %zu/%zu", i, j);
                check(separate_len == combined_len, "Hangul two-step mapping returned different length in case %zu/%zu", i, j);
                check(!memcmp(separate, combined, (size_t)combined_len + 1), "Hangul two-step mapping differs from combined flags in case %zu/%zu", i, j);
                utf8proc_free(separate);
                utf8proc_free(combined);
                utf8proc_free(g);
            }
        }
    };

    /* UTF8PROC_STRIPCC must not strip the 0xff markers of UTF8PROC_CHARBOUND */
    {
        /* Cover tabs, C1 controls, a control before the first printable character,
           and a control before a combining mark. */
        utf8proc_uint8_t input[][8] = {
            {0x61,0x0a,0x62,0x01,0x63,0x00},
            {0x61,0x09,0x62,0x00},
            {0x61,0xc2,0x90,0x62,0x00},
            {0x01,0x61,0x00},
            {0x61,0x01,0xcc,0x81,0x00}
        };
        utf8proc_uint8_t output[][9] = {
            {0xff,0x61,0xff,0x20,0xff,0x62,0xff,0x63,0x00},
            {0xff,0x61,0xff,0x20,0xff,0x62,0x00},
            {0xff,0x61,0xff,0x62,0x00},
            {0xff,0x61,0x00},
            {0xff,0x61,0xcc,0x81,0x00}
        };
        const char *plain[] = {"a bc", "a b", "ab", "a", "a\xcc\x81"};
        size_t i;
        for (i = 0; i < sizeof(input) / sizeof(input[0]); i++) {
            utf8proc_ssize_t glen;
            utf8proc_uint8_t *g;
            glen = utf8proc_map(input[i], 0, &g, UTF8PROC_NULLTERM | UTF8PROC_CHARBOUND | UTF8PROC_STRIPCC);
            check(glen == (utf8proc_ssize_t)strlen((char*)output[i]), "CHARBOUND|STRIPCC returned wrong length in case %zu", i);
            check(!strcmp((char*)g, (char*)output[i]), "CHARBOUND|STRIPCC dropped grapheme markers in case %zu", i);
            utf8proc_free(g);
            glen = utf8proc_map(input[i], 0, &g, UTF8PROC_NULLTERM | UTF8PROC_STRIPCC);
            check(glen == (utf8proc_ssize_t)strlen(plain[i]), "STRIPCC returned wrong length in case %zu", i);
            check(!strcmp((char*)g, plain[i]), "STRIPCC changed output in case %zu", i);
            {
                utf8proc_uint8_t *separate, *combined;
                utf8proc_ssize_t separate_len, combined_len;
                separate_len = utf8proc_map(g, 0, &separate, UTF8PROC_NULLTERM | UTF8PROC_CHARBOUND);
                combined_len = utf8proc_map(input[i], 0, &combined, UTF8PROC_NULLTERM | UTF8PROC_CHARBOUND | UTF8PROC_STRIPCC);
                check(separate_len >= 0 && combined_len >= 0, "two-step mapping failed in case %zu", i);
                check(separate_len == combined_len, "two-step mapping returned different length in case %zu", i);
                check(!memcmp(separate, combined, (size_t)combined_len + 1), "two-step mapping differs from combined flags in case %zu", i);
                utf8proc_free(separate);
                utf8proc_free(combined);
            }
            utf8proc_free(g);
        }
    };

    /* https://github.com/JuliaLang/julia/issues/37680 */
    checkline("/ 1f1f8 1f1ea / 1f1f8 1f1ea /", true); /* Two swedish flags after each other */
    checkline("/ 1f926 1f3fc 200d 2642 fe0f /", true); /* facepalm + pale skin + zwj + male sign + FE0F */
    checkline("/ 1f468 1f3fb 200d 1f91d 200d 1f468 1f3fd /", true); /* man face + pale skin + zwj + hand holding + zwj + man face + dark skin */

    /* more GB9c tests */
    checkline("/ 0915 0300 094d 0300 0924 / 0915 /", true);
    checkline("/ 0915 0300 094d 0300 094d 0924 / 0915 /", true);
    checkline("/ 0915 0300 0300 / 0924 / 0915 /", true);
    checkline("/ 0915 0300 094d 0300 / 0078 /", true);
    checkline("/ 0300 094d 0300 0924 / 0915 /", true); /* GB9c does not require a leading consonant */

    check(utf8proc_grapheme_break(0x03b1, 0x03b2), "failed 03b1 / 03b2 test");
    check(!utf8proc_grapheme_break(0x03b1, 0x0302), "failed 03b1 0302 test");

    printf("Passed regression tests!\n");

    return 0;
}
