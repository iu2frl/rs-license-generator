"""Check option codes with the original DVG.EXE code, run in Ghidra's emulator.

Runs option_decode (000143e0) from /dos/DVG.EXE for each code with the
rotations of DV-HDTV (2) and DV-TCM (6) and compares the decoded number
and flag the way the program does. Independent check for tools/dvg_optcode.
Needs a Ghidra project with DVG.EXE V3.30 imported as /dos/DVG.EXE (not included);
the Ghidra GUI must be closed.
    GHIDRA_INSTALL_DIR=/opt/ghidra DVG_PROJECT_DIR=... DVG_PROJECT_NAME=... \
        python verify_optcode.py SERIAL CODE...
"""
import os
import sys

import pyghidra

GHIDRA_DIR = os.environ.get("GHIDRA_INSTALL_DIR", "/opt/ghidra")
PROJECT_DIR = os.environ["DVG_PROJECT_DIR"]
PROJECT_NAME = os.environ.get("DVG_PROJECT_NAME", "DVG")
OPTIONS = (("DV-HDTV", 2), ("DV-TCM", 6))
OPTION_DECODE = 0x143E0
OPTION_NUMBER = 0x64DD0   # dword, compared with the device number
OPTION_FLAG = 0x64DD5     # byte, must be 1
SCRATCH = 0x70000         # code text, in the DATA object's BSS
STACK = 0x7F000
RETURN = 0x10000          # sentinel return address

pyghidra.start(install_dir=GHIDRA_DIR)

from ghidra.app.emulator import EmulatorHelper  # noqa: E402
from ghidra.base.project import GhidraProject  # noqa: E402
from ghidra.util.task import ConsoleTaskMonitor  # noqa: E402


def decode(program, code, rotation):
    """(number, flag) as computed by DVG.EXE's option_decode."""
    space = program.getAddressFactory().getDefaultAddressSpace()
    emu = EmulatorHelper(program)
    try:
        emu.writeMemory(space.getAddress(SCRATCH), code.encode() + b"\0")
        emu.writeMemory(space.getAddress(STACK), RETURN.to_bytes(4, "little"))
        emu.writeRegister("ESP", STACK)
        emu.writeRegister("EAX", SCRATCH)
        emu.writeRegister("EDX", rotation)
        emu.writeRegister("EIP", OPTION_DECODE)
        emu.setBreakpoint(space.getAddress(RETURN))
        emu.run(ConsoleTaskMonitor())
        if emu.getExecutionAddress().getOffset() != RETURN:
            raise RuntimeError("emulation stopped at %s" % emu.getExecutionAddress())
        number = int.from_bytes(bytes(b & 0xFF for b in emu.readMemory(space.getAddress(OPTION_NUMBER), 4)),
                                "little")
        flag = emu.readMemory(space.getAddress(OPTION_FLAG), 1)[0] & 0xFF
        return number, flag
    finally:
        emu.dispose()


def main():
    if len(sys.argv) < 3:
        raise SystemExit(__doc__)
    serial = int(sys.argv[1].replace("/", "").replace(".", ""))
    project = GhidraProject.openProject(PROJECT_DIR, PROJECT_NAME, True)
    program = project.openProgram("/dos", "DVG.EXE", True)
    try:
        for code in sys.argv[2:]:
            for name, rotation in OPTIONS:
                number, flag = decode(program, code, rotation)
                valid = number == serial and flag == 1
                print("%s %-8s number=%09d flag=%d -> %s" % (code, name, number, flag,
                                                             "VALID" if valid else "not valid"))
    finally:
        project.close(program)
        project.close()


if __name__ == "__main__":
    main()
