/* Miscellaneous tests, e.g. regression tests */

#include "tests.h"

static void issue3(void) /* #3 */
{
    /* U+0345 has combining class 240 but case-folds to U+03B9, a starter, so it
       must only be folded once the marks next to it are in canonical order;
       these four strings are canonically equivalent */
    utf8proc_uint8_t input[][8] = {
        {0xcf, 0x89, 0xcd, 0x85, 0xcd, 0x82, 0x00}, /* "\u03c9\u0345\u0342" */
        {0xcf, 0x89, 0xcd, 0x82, 0xcd, 0x85, 0x00}, /* "\u03c9\u0342\u0345" */
        {0xe1, 0xbf, 0xb7, 0x00},                   /* "\u1ff7" */
        {0xe1, 0xbf, 0xb3, 0xcd, 0x82, 0x00}        /* "\u1ff3\u0342" */
    };
    utf8proc_uint8_t nfkc_casefold[] = {0xe1, 0xbf, 0xb6, 0xce, 0xb9, 0x00}; /* "\u1ff6\u03b9" */
    utf8proc_uint8_t nfd_casefold[] = {0xcf, 0x89, 0xcd, 0x82, 0xce, 0xb9, 0x00}; /* "\u03c9\u0342\u03b9" */
    /* NFKC_Casefold drops a default ignorable only after the canonical
       decomposition, so it still keeps the U+0345 from moving past the U+0301 */
    utf8proc_uint8_t ignorable[] = {0xe1, 0xbe, 0xb3, 0xef, 0xb8, 0x8f, 0xcc, 0x81, 0x00}; /* "\u1fb3\ufe0f\u0301" */
    utf8proc_uint8_t ignorable_casefold[] = {0xce, 0xb1, 0xce, 0xaf, 0x00}; /* "\u03b1\u03af" */
    utf8proc_uint8_t *output;
    utf8proc_int32_t c;
    size_t i;

    for (i = 0; i < sizeof(input) / sizeof(input[0]); i++) {
        check_compare("NFKC_Casefold", input[i], nfkc_casefold, utf8proc_NFKC_Casefold(input[i]), 1);
        utf8proc_map(input[i], 0, &output, UTF8PROC_NULLTERM | UTF8PROC_STABLE | UTF8PROC_DECOMPOSE | UTF8PROC_CASEFOLD);
        check_compare("NFD+casefold", input[i], nfd_casefold, output, 1);
    }
    check_compare("NFKC_Casefold", ignorable, ignorable_casefold, utf8proc_NFKC_Casefold(ignorable), 1);

    /* utf8proc_decompose_custom only looks for an U+0345 to unfold in U+0345
       itself and in U+1F80..U+1FFC, so nothing outside those may decompose
       to one */
    for (c = 0; c < 0x110000; c++) {
        utf8proc_int32_t decomposed[8], boundclass = UTF8PROC_BOUNDCLASS_START;
        utf8proc_ssize_t n = utf8proc_decompose_char(
            c, decomposed, (utf8proc_ssize_t)(sizeof(decomposed) / sizeof(decomposed[0])),
            UTF8PROC_STABLE | UTF8PROC_DECOMPOSE, &boundclass);
        if (n > 1 && decomposed[n-1] == 0x0345)
            check(c >= 0x1F80 && c <= 0x1FFC,
                  "U+%04X decomposes to U+0345 outside U+1F80..U+1FFC", c);
    }
}

static void issue128(void) /* #128 */
{
    utf8proc_uint8_t input[] = {0x72, 0xcc, 0x87, 0xcc, 0xa3, 0x00}; /* "r\u0307\u0323" */
    utf8proc_uint8_t nfc[] = {0xe1, 0xb9, 0x9b, 0xcc, 0x87, 0x00}; /* "\u1E5B\u0307" */
    utf8proc_uint8_t nfd[] = {0x72, 0xcc, 0xa3, 0xcc, 0x87, 0x00}; /* "r\u0323\u0307" */

    check_compare("NFC", input, nfc, utf8proc_NFC(input), 1);
    check_compare("NFD", input, nfd, utf8proc_NFD(input), 1);
}

static void issue102(void) /* #102 */
{
    utf8proc_uint8_t input[] = {0x58, 0xe2, 0x81, 0xa5, 0x45, 0xcc, 0x80, 0xc2, 0xad, 0xe1, 0xb4, 0xac, 0x00}; /* "X\u2065E\u0300\u00ad\u1d2c" */
    utf8proc_uint8_t stripna[] = {0x78, 0xc3, 0xa8, 0x61, 0x00}; /* "x\u00e8a" */
    utf8proc_uint8_t correct[] = {0x78, 0xe2, 0x81, 0xa5, 0xc3, 0xa8, 0x61, 0x00}; /* "x\u2065\u00e8a" */
    utf8proc_uint8_t *output;

    utf8proc_map(input, 0, &output, UTF8PROC_NULLTERM | UTF8PROC_STABLE |
        UTF8PROC_COMPOSE | UTF8PROC_COMPAT | UTF8PROC_CASEFOLD | UTF8PROC_IGNORE | UTF8PROC_STRIPNA);
    check_compare("NFKC_Casefold+stripna", input, stripna, output, 1);
    check_compare("NFKC_Casefold", input, correct, utf8proc_NFKC_Casefold(input), 1);
}

static void issue317(void) /* #317 */
{
    utf8proc_uint8_t input[] = {0xec, 0xa3, 0xa0, 0xe1, 0x86, 0xa7, 0x00}; /* "\uc8e0\u11a7" */
    utf8proc_uint8_t combined[] = {0xec, 0xa3, 0xa, 0x00}; /* "\uc8e1" */
    utf8proc_int32_t codepoint;

    /* inputs that should *not* be combined* */
    check_compare("NFC", input, input, utf8proc_NFC(input), 1);
    utf8proc_encode_char(0x11c3, input+3);
    check_compare("NFC", input, input, utf8proc_NFC(input), 1);

    /* inputs that *should* be combined (TCOUNT-1 chars starting at TBASE+1) */
    for (codepoint = 0x11a8; codepoint < 0x11c3; ++codepoint) {
        utf8proc_encode_char(codepoint, input+3);
        utf8proc_encode_char(0xc8e0 + (codepoint - 0x11a7), combined);
        check_compare("NFC", input, combined, utf8proc_NFC(input), 1);
    }
}

/* check that utf8proc_normalize_utf32 passes uninterpretable codepoints through
   rather than deleting them, and never composes across one */
static void check_normalize_utf32(const char *name,
                                  const utf8proc_int32_t *input, utf8proc_ssize_t len,
                                  const utf8proc_int32_t *expected, utf8proc_ssize_t expected_len)
{
    utf8proc_int32_t buffer[8];
    utf8proc_ssize_t i, result;

    check(len <= (utf8proc_ssize_t) (sizeof(buffer)/sizeof(*buffer)), "%s: test buffer too small", name);
    for (i = 0; i < len; ++i) buffer[i] = input[i];
    result = utf8proc_normalize_utf32(buffer, len, UTF8PROC_COMPOSE);
    check(result == expected_len, "%s: returned length %zd, expected %zd", name, result, expected_len);
    for (i = 0; i < expected_len; ++i)
        check(buffer[i] == expected[i], "%s: buffer[%zd] = 0x%x, expected 0x%x",
              name, i, buffer[i], expected[i]);
}

static void issue288(void) /* #288 */
{
    /* baseline: composition still happens */
    {
        utf8proc_int32_t input[] = {0x0041, 0x0301};        /* "A" + combining acute */
        utf8proc_int32_t expected[] = {0x00c1};             /* "\u00c1" */
        check_normalize_utf32("compose", input, 2, expected, 1);
    }

    /* an out-of-range codepoint is preserved, and blocks composition across it
       (unsafe_get_property would read past utf8proc_stage1table) */
    {
        utf8proc_int32_t input[] = {0x0041, 0x110000, 0x0301};
        check_normalize_utf32("out-of-range codepoint", input, 3, input, 3);
    }

    /* likewise the grapheme-break sentinel written by utf8proc_decompose_char */
    {
        utf8proc_int32_t input[] = {0x0041, -1, 0x0301};
        check_normalize_utf32("grapheme-break sentinel", input, 3, input, 3);
    }

    printf("PASSED: utf8proc_normalize_utf32 preserves uninterpretable codepoints\n");
}

int main(void)
{
    issue3();
    issue128();
    issue102();
    issue317();
    issue288();
#ifdef UNICODE_VERSION
    printf("Unicode version: Makefile has %s, has API %s\n", UNICODE_VERSION, utf8proc_unicode_version());
    check(!strcmp(UNICODE_VERSION, utf8proc_unicode_version()), "utf8proc_unicode_version mismatch");
#endif
    printf("Misc tests SUCCEEDED.\n");
    return 0;
}
