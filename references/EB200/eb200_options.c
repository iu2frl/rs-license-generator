/* EB200P1P reverse option-key tool, derived from the reconstructed validator.
 * Build: gcc -std=c11 -O2 -Wall -Wextra eb200_options.c -o eb200_options
 * Usage: ./eb200_options SERIAL [OPTION_ID]
 * Outputs all three named options, or one key when OPTION_ID is supplied.
 * Native routines: f8110d64 (serial selection), f8110d18 (permutation),
 * f8110e58 (validation). Does not implement the parameter bytecode VM.
 * Tables are copied from the initial RAM image of EB200P1P.elf.
 * ELF SHA-256: 78477598c9c0b1e856b6d4a435235cbe4253826504a51e1af570dd28c3e27726
 */
#include <errno.h>
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const uint8_t permutation[16][24] = {
    {16, 6, 4, 8, 13, 18, 1, 3, 9, 2, 10, 11, 19, 5, 21, 14, 7, 20, 17, 23, 12, 15, 0, 22},
    {11, 16, 0, 10, 20, 14, 4, 13, 7, 12, 17, 5, 9, 22, 1, 21, 19, 2, 23, 18, 15, 3, 8, 6},
    {18, 22, 12, 7, 5, 20, 8, 13, 16, 23, 21, 14, 9, 19, 6, 3, 17, 15, 1, 2, 11, 4, 0, 10},
    {4, 17, 8, 15, 3, 12, 19, 21, 13, 11, 6, 16, 22, 9, 10, 7, 0, 5, 18, 23, 1, 2, 20, 14},
    {20, 8, 15, 0, 10, 17, 3, 19, 7, 1, 16, 2, 9, 11, 23, 14, 4, 13, 5, 18, 6, 12, 21, 22},
    {15, 23, 10, 17, 13, 14, 5, 11, 2, 21, 4, 7, 16, 18, 6, 12, 0, 19, 1, 22, 3, 8, 20, 9},
    {0, 12, 6, 5, 7, 2, 14, 4, 15, 8, 13, 16, 9, 23, 10, 22, 1, 21, 17, 20, 18, 19, 11, 3},
    {20, 0, 2, 8, 11, 4, 21, 12, 6, 15, 7, 5, 3, 23, 9, 1, 17, 10, 13, 19, 18, 22, 14, 16},
    {1, 10, 5, 4, 3, 14, 11, 6, 19, 7, 17, 9, 0, 15, 2, 22, 16, 12, 23, 21, 13, 18, 8, 20},
    {18, 13, 2, 0, 22, 8, 10, 23, 15, 7, 16, 3, 12, 11, 4, 5, 9, 19, 20, 21, 1, 6, 14, 17},
    {4, 2, 15, 22, 13, 9, 19, 23, 18, 8, 3, 1, 5, 16, 14, 20, 17, 11, 0, 7, 6, 12, 21, 10},
    {16, 11, 17, 15, 8, 3, 0, 7, 21, 20, 19, 12, 4, 10, 22, 5, 1, 23, 18, 14, 6, 13, 9, 2},
    {17, 8, 10, 15, 6, 0, 23, 20, 12, 5, 22, 7, 1, 16, 13, 14, 9, 2, 11, 19, 21, 4, 3, 18},
    {13, 9, 6, 17, 2, 11, 21, 7, 12, 0, 20, 22, 14, 8, 15, 3, 10, 16, 19, 5, 4, 23, 18, 1},
    {0, 13, 15, 12, 4, 7, 23, 8, 20, 14, 18, 19, 2, 3, 1, 10, 11, 16, 22, 21, 17, 5, 9, 6},
    {7, 11, 22, 17, 19, 16, 15, 2, 20, 5, 13, 14, 23, 12, 21, 8, 4, 18, 10, 1, 6, 3, 0, 9},
};

static const uint32_t round_xor[16] = {
    UINT32_C(0x00db597f), UINT32_C(0x003f0033), UINT32_C(0x0089e53f), UINT32_C(0x003bc6eb),
    UINT32_C(0x00c1a1d9), UINT32_C(0x000b86e5), UINT32_C(0x00556bef), UINT32_C(0x00355459),
    UINT32_C(0x000530f7), UINT32_C(0x009b17b1), UINT32_C(0x00c701c9), UINT32_C(0x00c5e525),
    UINT32_C(0x003dd0ed), UINT32_C(0x00d1b7a7), UINT32_C(0x001b9cb3), UINT32_C(0x0019800f),
};

static const uint32_t option_reference[16] = {
    UINT32_C(0x0009579f), UINT32_C(0x00bb394b), UINT32_C(0x009d21b5), UINT32_C(0x00c90bcd),
    UINT32_C(0x00c7ef29), UINT32_C(0x002fcf25), UINT32_C(0x00a5baed), UINT32_C(0x00ef9ff9),
    UINT32_C(0x00ed8355), UINT32_C(0x00196d6d), UINT32_C(0x00455785), UINT32_C(0x005346ad),
    UINT32_C(0x00352f17), UINT32_C(0x0015177f), UINT32_C(0x00410199), UINT32_C(0x00b7ed61),
};

/* Firmware pads the decimal serial to at least nine digits, takes
 * characters [1..5], and appends the substring beginning at character 7.
 * Preserve its behavior for ten-digit uint32_t inputs as well.
 */
static uint32_t serial_seed(uint32_t serial)
{
    char text[11];
    char selected[9];
    uint32_t result = 0;
    (void)snprintf(text, sizeof text, "%09" PRIu32, serial);
    memcpy(selected, text + 1, 5);
    strcpy(selected + 5, text + 7);
    for (const char *p = selected; *p; ++p)
        result = result * UINT32_C(10) + (uint32_t)(*p - '0');
    return result;
}

/* Undo the forward permutation: destination bits return to source bits. */
static uint32_t inverse_permute24(uint32_t input, unsigned row)
{
    uint32_t output = 0;
    for (unsigned bit = 0; bit < 24; ++bit)
        if (input & (UINT32_C(1) << permutation[row][bit]))
            output |= UINT32_C(1) << bit;
    return output;
}

/* Return a matching 24-bit key, with its upper eight bits zero.
 * This is not necessarily the original entered key: validation loses those
 * upper bits. Returns 0 on success and -1 for invalid arguments.
 */
int eb200_option_reverse(uint32_t serial, unsigned option, uint32_t *key_out)
{
    if (option >= 16 || key_out == NULL)
        return -1;
    uint32_t seed = serial_seed(serial);
    unsigned rows[6];
    for (unsigned round = 0; round < 6; ++round) {
        rows[round] = seed & UINT32_C(15);
        seed >>= 4;
    }
    uint32_t key = option_reference[option];
    for (unsigned round = 6; round > 0; --round) {
        unsigned row = rows[round - 1];
        key = inverse_permute24(key, row) ^ round_xor[row];
    }
    *key_out = key;
    return 0;
}

#ifndef EB200_NO_MAIN
static int parse_decimal(const char *text, uint32_t *value)
{
    if (!*text)
        return 0;
    for (const char *p = text; *p; ++p)
        if (*p < '0' || *p > '9')
            return 0;
    errno = 0;
    char *end;
    uintmax_t n = strtoumax(text, &end, 10);
    if (errno || *end || n > UINT32_MAX)
        return 0;
    *value = (uint32_t)n;
    return 1;
}

static void print_help(const char *program)
{
    printf("Usage: %s SERIAL [OPTION_ID]\n"
           "       %s --help\n\n"
           "Parameters:\n"
           "  SERIAL     Decimal number 0..4294967295, without punctuation.\n"
           "             Example: 100.258/003 becomes 100258003.\n"
           "  OPTION_ID  Optional decimal ID 0..15. Known options:\n"
           "             0 = Digi Scan, 1 = Coverage Measurement,\n"
           "             2 = Field Strength. IDs 3..15 have no assigned names here.\n"
           "  -h, --help Show this help and exit.\n\n"
           "Output:\n"
           "  Without OPTION_ID: three labeled lines, one for each known option.\n"
           "  With OPTION_ID: only its code, suitable for shell substitution.\n"
           "  Codes use eight decimal digits, padded with leading zeros.\n"
           "  Prints codes only; does not communicate with the receiver.\n\n"
           "Examples:\n"
           "  %s 100258003\n"
           "  %s 100258003 1\n\n"
           "Exit status: 0 = success/help, 2 = invalid arguments.\n",
           program, program, program, program);
}

/* Names for IDs 0..2 supplied by the user. Other firmware IDs remain
 * available for individual checks, without assuming commercial names.
 */
int main(int argc, char **argv)
{
    static const char *const names[] = {
        "Digi Scan", "Coverage Measurement", "Field Strength"
    };
    if (argc == 2 && (strcmp(argv[1], "--help") == 0 ||
                      strcmp(argv[1], "-h") == 0)) {
        print_help(argv[0]);
        return 0;
    }
    uint32_t serial, option = 0, key;
    if ((argc != 2 && argc != 3) || !parse_decimal(argv[1], &serial) ||
        (argc == 3 && (!parse_decimal(argv[2], &option) || option >= 16))) {
        fprintf(stderr, "Usage: %s SERIAL [OPTION_ID]\n"
                "SERIAL: unsigned 32-bit decimal integer, no punctuation.\n"
                "Without OPTION_ID, print codes for all three named options.\n"
                "OPTION_ID: decimal integer from 0 through 15; print one code.\n", argv[0]);
        return 2;
    }
    if (argc == 2) {
        for (unsigned id = 0; id < 3; ++id) {
            if (eb200_option_reverse(serial, id, &key) != 0)
                return 2;
            printf("%u = %-20s : %08" PRIu32 "\n", id, names[id], key);
        }
        return 0;
    }
    if (eb200_option_reverse(serial, (unsigned)option, &key) != 0)
        return 2;
    printf("%08" PRIu32 "\n", key);
    return 0;
}
#endif
