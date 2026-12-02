# EB200 option keys

Option keys for the R&S EB200 miniport receiver, reverse engineered from the
receiver firmware `EB200P1P.elf` (PowerPC, SHA-256
`78477598c9c0b1e856b6d4a435235cbe4253826504a51e1af570dd28c3e27726`).

| ID | Option |
|---|---|
| 0 | Digi Scan |
| 1 | Coverage Measurement |
| 2 | Field Strength |

The firmware knows option IDs 0–15; only IDs 0–2 have known names.

## Serial number

The serial as shown by the receiver, e.g. `100.258/003`. The algorithm uses the
whole number without punctuation (`100258003`).

## Algorithm

Taken from the native option check in the firmware:

- Serial selection, routine `0xf8110d64`: the decimal serial is padded to at
  least nine digits; characters 1–5 and the substring from character 7 on
  (zero-based) are concatenated and read as a decimal number, the seed.
- The low six hexadecimal digits of the seed select one row each of a
  16 × 24 permutation table and a 16-entry XOR table.
- Check, routine `0xf8110e58`: six rounds of `key = permute24(key ^ xor[row], row)`
  (forward permutation `0xf8110d18`). The option ID is the index of the result in a
  16-entry reference table. Only the low 24 key bits take part.
- Tables: initial RAM addresses `0x103a4`, `0x10524`, `0x10564`.

The generator runs the rounds backwards from the option's reference value. The
key is shown as eight decimal digits.

## Files

- `eb200_verify.c` – C11 port of the firmware check: `eb200_verify SERIAL KEY`
  reports the option ID or "no match".
- `eb200_options.c` – the inverse: `eb200_options SERIAL [OPTION_ID]` prints
  the keys.

```sh
gcc -std=c11 -O2 -Wall -Wextra -o eb200_verify eb200_verify.c
gcc -std=c11 -O2 -Wall -Wextra -o eb200_options eb200_options.c
./eb200_options 100258003
```

## Validation

Keys from the generator were entered on a real EB200 and enabled the
options. `assets/instrument-eb200.js` gives the same keys as `eb200_options.c`
(compared for 3,000+ serials, all three options); every key passes
`eb200_verify.c`.
