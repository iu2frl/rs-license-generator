/* EB200P1P option-key validator, reconstructed from PowerPC machine code.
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

/* Only input bits 0..23 participate. In particular, the firmware discards
 * the high eight bits of the candidate key in the first round.
 */
static uint32_t permute24(uint32_t input, unsigned row)
{
    uint32_t output = 0;
    for (unsigned bit = 0; bit < 24; ++bit)
        if (input & (UINT32_C(1) << bit))
            output |= UINT32_C(1) << permutation[row][bit];
    return output;
}

/* Returns the firmware's option ID (0..15), or -1 if there is no match.
 * Inputs are numeric values, independent of host byte order.
 */
int eb200_option_validate(uint32_t serial, uint32_t key)
{
    uint32_t seed = serial_seed(serial);
    for (unsigned round = 0; round < 6; ++round) {
        unsigned row = seed & UINT32_C(15);
        seed >>= 4;
        key = permute24(key ^ round_xor[row], row);
    }
    for (unsigned option = 0; option < 16; ++option)
        if (key == option_reference[option])
            return (int)option;
    return -1;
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

int main(int argc, char **argv)
{
    uint32_t serial, key;
    if (argc != 3 || !parse_decimal(argv[1], &serial) ||
        !parse_decimal(argv[2], &key)) {
        fprintf(stderr, "Usage: %s SERIAL OPTION_CODE\n"
                "Both arguments must be unsigned 32-bit decimal integers.\n"
                "Enter the serial without dots or slashes.\n", argv[0]);
        return 2;
    }
    int option = eb200_option_validate(serial, key);
    if (option < 0) {
        puts("Invalid option code for this serial number.");
        return 1;
    }
    printf("Valid: option ID %d (0x%X)\n", option, (unsigned)option);
    return 0;
}
#endif
