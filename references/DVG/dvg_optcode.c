/*
 * dvg_optcode - option codes DV-HDTV / DV-TCM for the R&S DVG (DVG.EXE V3.30)
 *
 * Reimplements the check in DVG.EXE (option_decode @ 000143e0) and its
 * inverse. See README.md for the analysis.
 *
 * A code has 13 decimal digits. For an option with rotation n (DV-HDTV 2,
 * DV-TCM 6) the program
 *   1. rotates the 13 characters right by n,
 *   2. decodes each character: d[i] = (c - KEY[i] % 10 - 0x26) % 10,
 *      KEY = letter indices of "VIDEORECORDER",
 *   3. uses d[0] as a row of FIELD_TABLE; d[1..12] fill the fields in that
 *      row's order: 9 digits = number, 2 digits = unused, 1 digit = flag,
 *   4. accepts the option if number == serial number and flag == 1.
 *
 * The serial number is the 9-digit number on the front panel screen
 * "Serial Number" (e.g. 123456/789 -> 123456789).
 *
 * Entering a code: use the remote command (RS-232)
 *     SET:OPTION_KEY <13 digits>
 * It checks the code for both options and stores it in the device NVRAM;
 * the startup check then enables the option on every start.
 * The DOS / front panel menu edits the code as 6 + 7 decimal digits but
 * checks it after formatting with "%08x%07d" (hex!) instead of "%06d%07d"
 * (a bug in DVG.EXE V3.30), so it rejects ordinary codes. A code marked
 * "also menu" passes both formats and can be entered there as well.
 * A patched DVG.EXE fixes the menu (2 bytes at file offset 52D8Ah,
 * "%08x" -> "%06d"); with it every code works in the menu (tested on a
 * real unit).
 *
 * The serial number must be the one stored in the device: front panel
 * LEFT + RIGHT together opens a hidden info page, ENTER steps through it
 * to "Serial Number". If it is 000000000 (NVRAM record lost), the X.BIN
 * written with the codes (the serial as 4 bytes, little endian) goes to
 * C:\DVG\EXE\X.BIN; DVG.EXE reads it once, stores the serial and deletes it.
 *
 * Build: cc -O2 -Wall -o dvg_optcode dvg_optcode.c
 * Usage: dvg_optcode [-o FILE] SERIAL   print the codes, write X.BIN (or FILE)
 *        dvg_optcode SERIAL CODE        check a 13-digit code
 *        dvg_optcode -h                 instructions
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LEN 13

static const char KEY_TEXT[] = "VIDEORECORDER";

/* DVG.EXE 0x507c8: field order per row; 1 = 9-digit number, 2 = 2 digits,
 * 3 = 1-digit flag, 0 and 4 = no field */
static const unsigned char FIELD_TABLE[10][5] = {
    {2, 1, 4, 3, 0}, {1, 3, 2, 4, 0}, {0, 3, 4, 1, 2}, {3, 4, 0, 2, 1},
    {1, 4, 2, 0, 3}, {1, 2, 3, 0, 4}, {3, 1, 0, 2, 4}, {2, 0, 3, 1, 4},
    {3, 0, 4, 2, 1}, {4, 3, 1, 0, 2},
};

static const struct { const char *name; int rotation; } OPTIONS[] = {
    {"DV-HDTV", 2},
    {"DV-TCM", 6},
};

static int key_mod10[LEN];

/* option_key_init @ 00014260 */
static void key_init(void)
{
    for (int i = 0; i < LEN; i++) {
        char c = KEY_TEXT[i];
        int v = 0;
        if (c >= 'A' && c <= 'Z')
            v = c - 'A';
        else if (c >= 'a' && c <= 'z')
            v = c - 'a';
        else if (c >= '0' && c <= '9')
            v = c - '0';
        key_mod10[i] = v % 10;
    }
}

static int decode_char(unsigned char c, int i)
{
    return ((int)c - key_mod10[i] - 0x26) % 10;
}

/* Inverse of decode_char for a decimal digit character. */
static char encode_digit(int d, int i)
{
    return (char)('0' + (d + key_mod10[i]) % 10);
}

static int field_len(int type)
{
    return type == 1 ? 9 : type == 2 ? 2 : type == 3 ? 1 : 0;
}

/* option_decode @ 000143e0: 1 if text (first 13 chars) enables the option
 * with this rotation for serial. */
static int check(const char *text, int rotation, unsigned long serial)
{
    unsigned char r[LEN + 1];
    char number[10] = "000000000", unused[3] = "00", flag[2] = "0";

    for (int i = 0; i < rotation; i++)
        r[i] = (unsigned char)text[i + LEN - rotation];
    for (int i = rotation; i < LEN; i++)
        r[i] = (unsigned char)text[i - rotation];
    r[LEN] = 0;

    int row = decode_char(r[0], 0) & 0xFF;
    if (row > 9)
        return 0;
    int pos = 1;
    for (int f = 0; f < 5; f++) {
        int type = FIELD_TABLE[row][f];
        char *dst = type == 1 ? number : type == 2 ? unused : flag;
        for (int k = 0; k < field_len(type) && r[pos] != 0; k++, pos++)
            dst[k] = (char)('0' + decode_char(r[pos], pos));
    }
    return strtoul(number, NULL, 10) == serial && strtoul(flag, NULL, 10) == 1;
}

/* The two texts DVG.EXE builds from a stored code. */
static void formats(const char *code, char *startup, char *menu)
{
    char hi[7];
    memcpy(hi, code, 6);
    hi[6] = 0;
    long h = atol(hi), l = atol(code + 6);
    sprintf(startup, "%06ld%07ld", h, l);
    sprintf(menu, "%08lx%07ld", h, l);
}

/* A plain code: the decoded digits for row, then the fields, encoded and
 * rotated back. unused = the 2 free digits. */
static void make_code(char *code, unsigned long serial, int rotation, int row, int unused)
{
    int d[LEN];
    char num[10];
    sprintf(num, "%09lu", serial);
    d[0] = row;
    int pos = 1;
    for (int f = 0; f < 5; f++) {
        switch (FIELD_TABLE[row][f]) {
        case 1:
            for (int k = 0; k < 9; k++)
                d[pos++] = num[k] - '0';
            break;
        case 2:
            d[pos++] = unused / 10;
            d[pos++] = unused % 10;
            break;
        case 3:
            d[pos++] = 1;
            break;
        }
    }
    char r[LEN];
    for (int i = 0; i < LEN; i++)
        r[i] = encode_digit(d[i], i);
    for (int i = 0; i < rotation; i++)
        code[i + LEN - rotation] = r[i];
    for (int i = rotation; i < LEN; i++)
        code[i - rotation] = r[i];
    code[LEN] = 0;
}

/* Search a code that also passes the DOS / front panel menu check ("%08x%07d").
 * Per serial and option there are exactly 1000 valid codes (10 rows x 100
 * values of the unused digits), so all of them are tried. Returns 1 if found. */
static int find_front_panel_code(char *code, unsigned long serial, int rotation)
{
    char startup[32], menu[32];
    for (int row = 0; row < 10; row++) {
        for (int unused = 0; unused < 100; unused++) {
            make_code(code, serial, rotation, row, unused);
            formats(code, startup, menu);
            if (check(menu, rotation, serial))
                return 1;
        }
    }
    return 0;
}

static int parse_serial(const char *s, unsigned long *serial)
{
    char digits[16];
    int n = 0;
    for (; *s; s++) {
        if (*s >= '0' && *s <= '9') {
            if (n >= 9)
                return 0;
            digits[n++] = *s;
        } else if (*s != '/' && *s != '.' && *s != 'K' && *s != 'k' && *s != '-') {
            return 0;
        }
    }
    if (n != 9)
        return 0;
    digits[n] = 0;
    *serial = strtoul(digits, NULL, 10);
    return 1;
}

static void usage(FILE *f, const char *prog)
{
    fprintf(f, "usage: %s [-o FILE] SERIAL   print the option codes, write X.BIN (or FILE)\n"
               "       %s SERIAL CODE        check a 13-digit option code\n"
               "       %s -h                 instructions\n"
               "  SERIAL: 9 digits, e.g. 123456789, 123456/789, 123456.789 or 123456K789\n",
            prog, prog, prog);
}

static void help(const char *prog)
{
    usage(stdout, prog);
    printf(
        "\n"
        "Option codes for the R&S DVG MPEG2 generator (DVG.EXE V3.30):\n"
        "  DV-HDTV and DV-TCM unlock the encrypted test streams (.GTS files with\n"
        "  \"OPTION: DV-HDTV\" / \"OPTION: DV-TCM\" in their header). Each code is\n"
        "  tied to the serial number stored in the unit.\n"
        "\n"
        "1. Read the serial number stored in the unit\n"
        "   Press LEFT and RIGHT on the front panel at the same time. A hidden\n"
        "   info page opens (version, date). Press ENTER several times: after\n"
        "   BIOS/memory and hard disk it shows \"Serial Number\" with 9 digits.\n"
        "   The codes must be made for this number, not only for the sticker.\n"
        "\n"
        "2. If it shows 000000000 (serial lost, e.g. NVRAM record reset)\n"
        "   Copy the X.BIN written by this program (4 bytes, binary) to\n"
        "       C:\\DVG\\EXE\\X.BIN\n"
        "   and start DVG.EXE once. It reads the file, stores the serial,\n"
        "   clears the stored option codes and deletes X.BIN. Check with LEFT +\n"
        "   RIGHT that the right serial is shown now. DVG.EXE uses X.BIN only\n"
        "   while the stored serial is 000000000 (or unreadable); otherwise the\n"
        "   file stays there and is ignored - then delete it.\n"
        "\n"
        "3. Enter the codes\n"
        "   - Front panel / DOS menu (ENABLE OPTION): works with the patched\n"
        "     DVG.EXE (2 bytes changed at file offset 52D8Ah, \"%%08x\" -> \"%%06d\").\n"
        "     The original V3.30 checks menu entries wrongly and answers\n"
        "     WRONG CODE unless the code is marked \"also menu\".\n"
        "   - Remote command, works with the original DVG.EXE as well:\n"
        "         SET:OPTION_KEY <13 digits>\n"
        "   The code is stored in the unit and checked again on every start.\n"
        "   Restart and check that the options show ENABLED.\n");
}

/* X.BIN as read by DVG.EXE (startup_init): 4 bytes, little endian. */
static int write_xbin(const char *path, unsigned long serial)
{
    unsigned char b[4] = {
        (unsigned char)(serial & 0xFF), (unsigned char)(serial >> 8 & 0xFF),
        (unsigned char)(serial >> 16 & 0xFF), (unsigned char)(serial >> 24 & 0xFF),
    };
    FILE *f = fopen(path, "wb");
    if (f == NULL || fwrite(b, 1, sizeof b, f) != sizeof b) {
        perror(path);
        if (f != NULL)
            fclose(f);
        return 0;
    }
    if (fclose(f) != 0) {
        perror(path);
        return 0;
    }
    printf("%s written (%02X %02X %02X %02X), copy it to C:\\DVG\\EXE\\X.BIN if needed\n",
           path, b[0], b[1], b[2], b[3]);
    return 1;
}

int main(int argc, char **argv)
{
    unsigned long serial;
    const char *xbin = "X.BIN";
    int arg = 1;

    if (argc == 2 && (strcmp(argv[1], "-h") == 0 || strcmp(argv[1], "--help") == 0)) {
        help(argv[0]);
        return 0;
    }
    if (argc > 2 && strcmp(argv[1], "-o") == 0) {
        xbin = argv[2];
        arg = 3;
    }
    if (argc - arg < 1 || argc - arg > 2 || (arg == 3 && argc - arg != 1)
        || !parse_serial(argv[arg], &serial)) {
        usage(stderr, argv[0]);
        return 2;
    }
    key_init();
    printf("serial number %09lu\n", serial);

    if (argc - arg == 2) {
        const char *code = argv[arg + 1];
        if (strlen(code) != LEN || strspn(code, "0123456789") != LEN) {
            fprintf(stderr, "CODE must have 13 digits\n");
            return 2;
        }
        char startup[32], menu[32];
        formats(code, startup, menu);
        int any = 0;
        for (size_t o = 0; o < sizeof OPTIONS / sizeof *OPTIONS; o++) {
            int ok = check(startup, OPTIONS[o].rotation, serial);
            int fp = check(menu, OPTIONS[o].rotation, serial);
            printf("%-8s %s%s\n", OPTIONS[o].name, ok ? "valid" : "not valid",
                   ok ? (fp ? " (also menu)" : " (menu: patched DVG.EXE only; remote command)") : "");
            any |= ok;
        }
        return any ? 0 : 1;
    }

    for (size_t o = 0; o < sizeof OPTIONS / sizeof *OPTIONS; o++) {
        char code[LEN + 1], startup[32], menu[32];
        int rot = OPTIONS[o].rotation;
        make_code(code, serial, rot, (int)(serial % 10), 0);
        formats(code, startup, menu);
        if (!check(startup, rot, serial)) {
            fprintf(stderr, "internal error: generated code fails the check\n");
            return 1;
        }
        printf("%-8s %s", OPTIONS[o].name, code);
        if (check(menu, rot, serial)) {
            printf("  (also menu)\n");
        } else if (find_front_panel_code(code, serial, rot)) {
            printf("\n%-8s %s  (also menu)\n", "", code);
        } else {
            printf("\n");
        }
    }
    printf("\nEnter in the menu with the patched DVG.EXE, or by remote command:\n"
           "    SET:OPTION_KEY <code>\n"
           "(the original V3.30 menu only accepts codes marked \"also menu\"; see -h)\n\n");
    return write_xbin(xbin, serial) ? 0 : 1;
}
