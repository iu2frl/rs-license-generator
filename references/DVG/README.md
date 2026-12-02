# DVG option codes (DV-HDTV, DV-TCM)

Option codes for the R&S DVG MPEG2 generator, reverse engineered from the
control program `DVG.EXE` V3.30 (DOS, runs on the generator's built-in PC).
The options DV-HDTV and DV-TCM unlock the encrypted test streams (`.GTS` files
with `OPTION: DV-HDTV` / `OPTION: DV-TCM` in their header). Each code is tied to
the serial number stored in the unit.

## Serial number

Use the serial number stored in the unit, not only the one on the sticker:
press LEFT and RIGHT on the front panel at the same time. A hidden info page
opens (version, date). Press ENTER several times: after BIOS/memory and hard
disk it shows "Serial Number" with 9 digits (e.g. `123456/789`).

If it shows `000000000` (NVRAM record lost), write the serial as 4 bytes, little
endian, to `C:\DVG\EXE\X.BIN` (`dvg_optcode` does this) and start `DVG.EXE` once.
It reads the file, stores the serial, clears the stored option codes and deletes
`X.BIN`. `DVG.EXE` only reads `X.BIN` while the stored serial is `000000000`.

## Entering a code

- **Remote command (RS-232):** `SET:OPTION_KEY <13 digits>`. It checks the code
  for both options and stores it in the NVRAM; the startup check then enables the
  option on every start. Works with the original `DVG.EXE`.
- **Front panel / DOS menu (ENABLE OPTION):** V3.30 has a bug here. The menu
  edits the code as 6 + 7 decimal digits but checks it after formatting with
  `"%08x%07d"` (hex) instead of `"%06d%07d"`, so it answers WRONG CODE for valid
  codes. Changing 2 bytes at file offset `52D8Ah` of `DVG.EXE` (`"%08x"` →
  `"%06d"`) fixes the menu.

Restart and check that the options show ENABLED.

## Algorithm

`option_decode` at `000143e0` in `DVG.EXE`. A code has 13 decimal digits. For
an option with rotation n (DV-HDTV 2, DV-TCM 6) the program

1. rotates the 13 characters right by n,
2. decodes each character: `d[i] = (c - KEY[i] % 10 - 0x26) % 10`, with
   `KEY` = letter indices of `"VIDEORECORDER"` (`option_key_init` at `00014260`),
3. uses `d[0]` as a row of the field table at `0x507c8`; `d[1..12]` fill the
   fields in that row's order: 9 digits = serial number, 2 digits = unused,
   1 digit = flag,
4. accepts the option if number == serial number and flag == 1.

The generator builds the digits for row `serial % 10` with the unused digits
`00`, encodes them and rotates them back. Each serial and option has 1000 valid
codes (10 rows × 100 values of the unused digits).

## Files

- `dvg_optcode.c` – generator and checker: `dvg_optcode SERIAL` prints the
  codes and writes `X.BIN`, `dvg_optcode SERIAL CODE` checks a code,
  `dvg_optcode -h` gives instructions.
- `verify_optcode.py` – runs `option_decode` from the original `DVG.EXE` in
  Ghidra's emulator (via pyghidra) to check codes independently of the C code.
  `DVG.EXE` itself is not included.

```sh
cc -O2 -Wall -o dvg_optcode dvg_optcode.c
./dvg_optcode 123456/789
```

## Validation

Generated codes were checked with the original `DVG.EXE` code in the emulator
(`verify_optcode.py`) and enabled both options on a real unit.
`assets/instrument-dvg.js` gives the same codes as `dvg_optcode.c` (compared for
1,500 serials, both options); every code passes the checker in `dvg_optcode.c`.
