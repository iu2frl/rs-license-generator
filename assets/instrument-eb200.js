// EB200 miniport receiver option keys.
// Inverse of the native option check in the EB200 firmware (EB200P1P.elf,
// routines f8110d64 serial selection, f8110d18 permutation, f8110e58 check).
// See references/EB200 for the C validator and generator this was ported from.

const EB200_PERMUTATION = [
    [16, 6, 4, 8, 13, 18, 1, 3, 9, 2, 10, 11, 19, 5, 21, 14, 7, 20, 17, 23, 12, 15, 0, 22],
    [11, 16, 0, 10, 20, 14, 4, 13, 7, 12, 17, 5, 9, 22, 1, 21, 19, 2, 23, 18, 15, 3, 8, 6],
    [18, 22, 12, 7, 5, 20, 8, 13, 16, 23, 21, 14, 9, 19, 6, 3, 17, 15, 1, 2, 11, 4, 0, 10],
    [4, 17, 8, 15, 3, 12, 19, 21, 13, 11, 6, 16, 22, 9, 10, 7, 0, 5, 18, 23, 1, 2, 20, 14],
    [20, 8, 15, 0, 10, 17, 3, 19, 7, 1, 16, 2, 9, 11, 23, 14, 4, 13, 5, 18, 6, 12, 21, 22],
    [15, 23, 10, 17, 13, 14, 5, 11, 2, 21, 4, 7, 16, 18, 6, 12, 0, 19, 1, 22, 3, 8, 20, 9],
    [0, 12, 6, 5, 7, 2, 14, 4, 15, 8, 13, 16, 9, 23, 10, 22, 1, 21, 17, 20, 18, 19, 11, 3],
    [20, 0, 2, 8, 11, 4, 21, 12, 6, 15, 7, 5, 3, 23, 9, 1, 17, 10, 13, 19, 18, 22, 14, 16],
    [1, 10, 5, 4, 3, 14, 11, 6, 19, 7, 17, 9, 0, 15, 2, 22, 16, 12, 23, 21, 13, 18, 8, 20],
    [18, 13, 2, 0, 22, 8, 10, 23, 15, 7, 16, 3, 12, 11, 4, 5, 9, 19, 20, 21, 1, 6, 14, 17],
    [4, 2, 15, 22, 13, 9, 19, 23, 18, 8, 3, 1, 5, 16, 14, 20, 17, 11, 0, 7, 6, 12, 21, 10],
    [16, 11, 17, 15, 8, 3, 0, 7, 21, 20, 19, 12, 4, 10, 22, 5, 1, 23, 18, 14, 6, 13, 9, 2],
    [17, 8, 10, 15, 6, 0, 23, 20, 12, 5, 22, 7, 1, 16, 13, 14, 9, 2, 11, 19, 21, 4, 3, 18],
    [13, 9, 6, 17, 2, 11, 21, 7, 12, 0, 20, 22, 14, 8, 15, 3, 10, 16, 19, 5, 4, 23, 18, 1],
    [0, 13, 15, 12, 4, 7, 23, 8, 20, 14, 18, 19, 2, 3, 1, 10, 11, 16, 22, 21, 17, 5, 9, 6],
    [7, 11, 22, 17, 19, 16, 15, 2, 20, 5, 13, 14, 23, 12, 21, 8, 4, 18, 10, 1, 6, 3, 0, 9],
];

const EB200_ROUND_XOR = [
    0xdb597f, 0x3f0033, 0x89e53f, 0x3bc6eb, 0xc1a1d9, 0x0b86e5, 0x556bef, 0x355459,
    0x0530f7, 0x9b17b1, 0xc701c9, 0xc5e525, 0x3dd0ed, 0xd1b7a7, 0x1b9cb3, 0x19800f,
];

// Value the firmware compares against after six rounds, one per option ID.
const EB200_OPTION_REFERENCE = [
    0x09579f, 0xbb394b, 0x9d21b5, 0xc90bcd, 0xc7ef29, 0x2fcf25, 0xa5baed, 0xef9ff9,
    0xed8355, 0x196d6d, 0x455785, 0x5346ad, 0x352f17, 0x15177f, 0x410199, 0xb7ed61,
];

const EB200_OPTIONS = [
    { id: 0, name: "Digi Scan", desc: "Firmware option ID 0" },
    { id: 1, name: "Coverage Measurement", desc: "Firmware option ID 1" },
    { id: 2, name: "Field Strength", desc: "Firmware option ID 2" },
];

class Eb200Generator extends InstrumentGenerator {
    constructor() {
        super('eb200', 'EB200');
    }

    getOptions() {
        return EB200_OPTIONS;
    }

    // Serial as shown by the receiver, e.g. 100.258/003; separators are ignored.
    serialDigits(serial) {
        return serial.replace(/[./\s]/g, '');
    }

    validateSerial(serial) {
        const digits = this.serialDigits(serial);
        if (!/^\d{1,10}$/.test(digits) || Number(digits) > 0xFFFFFFFF) {
            return { valid: false, message: 'Invalid serial format. Use NNN.NNN/NNN (e.g. 100.258/003)' };
        }
        return { valid: true };
    }

    // The firmware pads the decimal serial to nine digits, takes characters
    // 1..5 and appends everything from character 7 on.
    serialSeed(serial) {
        const text = String(Number(this.serialDigits(serial))).padStart(9, '0');
        return Number(text.slice(1, 6) + text.slice(7));
    }

    inversePermute24(input, row) {
        let output = 0;
        for (let bit = 0; bit < 24; bit++) {
            if (input & (1 << EB200_PERMUTATION[row][bit])) output |= 1 << bit;
        }
        return output;
    }

    // Runs the firmware's six XOR/permutation rounds backwards from the
    // option's reference value. The low six hex digits of the seed pick the rows.
    generateKey(serial, option) {
        let seed = this.serialSeed(serial);
        const rows = [];
        for (let round = 0; round < 6; round++) {
            rows.push(seed % 16);
            seed = Math.floor(seed / 16);
        }
        let key = EB200_OPTION_REFERENCE[option.id];
        for (let round = 5; round >= 0; round--) {
            key = (this.inversePermute24(key, rows[round]) ^ EB200_ROUND_XOR[rows[round]]) >>> 0;
        }
        return key;
    }

    formatKey(rawKey) {
        return String(rawKey).padStart(8, '0');
    }
}
