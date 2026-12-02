// DVG MPEG2 generator option codes (DV-HDTV, DV-TCM), DVG.EXE V3.30.
// Inverse of the check in DVG.EXE (option_decode @ 000143e0).
// See references/DVG for the C tool this was ported from and how to enter the codes.
//
// A code has 13 decimal digits. For an option with rotation n the program
//   1. rotates the 13 characters right by n,
//   2. decodes each character: d[i] = (c - KEY[i] % 10 - 0x26) % 10,
//      KEY = letter indices of "VIDEORECORDER",
//   3. uses d[0] as a row of DVG_FIELD_TABLE; d[1..12] fill the fields in that
//      row's order: 9 digits = serial number, 2 digits = unused, 1 digit = flag,
//   4. accepts the option if number == serial number and flag == 1.
// The generator builds the decoded digits for one row and encodes them back.

const DVG_CODE_LEN = 13;

// Letter indices of "VIDEORECORDER", modulo 10.
const DVG_KEY_MOD10 = Array.from("VIDEORECORDER", c => (c.charCodeAt(0) - 65) % 10);

// DVG.EXE 0x507c8: field order per row; 1 = 9-digit number, 2 = 2 unused digits,
// 3 = 1-digit flag, 0 and 4 = no field.
const DVG_FIELD_TABLE = [
    [2, 1, 4, 3, 0], [1, 3, 2, 4, 0], [0, 3, 4, 1, 2], [3, 4, 0, 2, 1],
    [1, 4, 2, 0, 3], [1, 2, 3, 0, 4], [3, 1, 0, 2, 4], [2, 0, 3, 1, 4],
    [3, 0, 4, 2, 1], [4, 3, 1, 0, 2],
];

const DVG_OPTIONS = [
    { name: "DV-HDTV", rotation: 2, desc: "HDTV test streams (.GTS files marked OPTION: DV-HDTV). Enter via RS-232 with SET:OPTION_KEY followed by the code" },
    { name: "DV-TCM", rotation: 6, desc: "TCM test streams (.GTS files marked OPTION: DV-TCM). Enter via RS-232 with SET:OPTION_KEY followed by the code" },
];

class DvgGenerator extends InstrumentGenerator {
    constructor() {
        super('dvg', 'DVG');
    }

    getOptions() {
        return DVG_OPTIONS;
    }

    // Serial from the unit's hidden info page, e.g. 123456/789; separators are ignored.
    serialDigits(serial) {
        return serial.replace(/[./kK\-\s]/g, '');
    }

    validateSerial(serial) {
        if (!/^\d{9}$/.test(this.serialDigits(serial))) {
            return { valid: false, message: 'Invalid serial format. Use NNNNNN/NNN (9 digits, e.g. 123456/789)' };
        }
        return { valid: true };
    }

    // A code for one row of the field table; unused = value of the 2 free digits.
    makeCode(serialDigits, rotation, row, unused) {
        const d = [row];
        for (const type of DVG_FIELD_TABLE[row]) {
            if (type === 1) d.push(...Array.from(serialDigits, Number));
            else if (type === 2) d.push(Math.floor(unused / 10), unused % 10);
            else if (type === 3) d.push(1);
        }
        const r = d.map((digit, i) => (digit + DVG_KEY_MOD10[i]) % 10);
        const code = new Array(DVG_CODE_LEN);
        for (let i = 0; i < DVG_CODE_LEN; i++) {
            code[(i - rotation + DVG_CODE_LEN) % DVG_CODE_LEN] = r[i];
        }
        return code.join('');
    }

    // Codes are entered by remote command (RS-232) SET:OPTION_KEY <13 digits>.
    // The front panel / DOS menu of DVG.EXE V3.30 formats entries with "%08x%07d"
    // instead of "%06d%07d" before checking them and so rejects valid codes;
    // see references/DVG for the 2-byte fix.
    generateKey(serial, option) {
        const digits = this.serialDigits(serial);
        return this.makeCode(digits, option.rotation, Number(digits) % 10, 0);
    }
}
