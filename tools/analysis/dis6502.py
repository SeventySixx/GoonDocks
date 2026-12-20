#!/usr/bin/env python3
"""Linear 6502 disassembler for the UNROM cartridge. Output derives from the ROM: keep it in local/.

  dis6502.py ROM --bank 7 --start 0xC26A --end 0xC300
  dis6502.py ROM --refs 0xC200          # every JSR/JMP to an address, in all banks

Banks 0-6 are mapped at $8000-$BFFF, bank 7 is fixed at $C000-$FFFF.
"""
import argparse
from pathlib import Path

BANK = 0x4000
HEADER = 16

# Official opcodes only: "mnemonic:hexopcode-mode" groups. Anything else is shown as data.
_TABLE = """
ADC 69i 65z 75x 6Da 7DX 79Y 61n 71m|AND 29i 25z 35x 2Da 3DX 39Y 21n 31m|ASL 0AA 06z 16x 0Ea 1EX
BCC 90r|BCS B0r|BEQ F0r|BIT 24z 2Ca|BMI 30r|BNE D0r|BPL 10r|BRK 00_|BVC 50r|BVS 70r|CLC 18_|CLD D8_
CLI 58_|CLV B8_|CMP C9i C5z D5x CDa DDX D9Y C1n D1m|CPX E0i E4z ECa|CPY C0i C4z CCa
DEC C6z D6x CEa DEX|DEX CA_|DEY 88_|EOR 49i 45z 55x 4Da 5DX 59Y 41n 51m|INC E6z F6x EEa FEX
INX E8_|INY C8_|JMP 4Ca 6CI|JSR 20a|LDA A9i A5z B5x ADa BDX B9Y A1n B1m|LDX A2i A6z B6y AEa BEY
LDY A0i A4z B4x ACa BCX|LSR 4AA 46z 56x 4Ea 5EX|NOP EA_|ORA 09i 05z 15x 0Da 1DX 19Y 01n 11m|PHA 48_
PHP 08_|PLA 68_|PLP 28_|ROL 2AA 26z 36x 2Ea 3EX|ROR 6AA 66z 76x 6Ea 7EX|RTI 40_|RTS 60_
SBC E9i E5z F5x EDa FDX F9Y E1n F1m|SEC 38_|SED F8_|SEI 78_|STA 85z 95x 8Da 9DX 99Y 81n 91m
STX 86z 96y 8Ea|STY 84z 94x 8Ca|TAX AA_|TAY A8_|TSX BA_|TXA 8A_|TXS 9A_|TYA 98_
"""
OPCODES = {}
for _group in _TABLE.replace("\n", "|").split("|"):
    if _group:
        _name, *_entries = _group.split()
        for _entry in _entries:
            OPCODES[int(_entry[:2], 16)] = (_name, _entry[2])

# mode: (operand bytes, format)
MODES = {
    "_": (0, ""), "A": (0, "A"), "i": (1, "#${:02X}"), "z": (1, "${:02X}"), "x": (1, "${:02X},X"),
    "y": (1, "${:02X},Y"), "n": (1, "(${:02X},X)"), "m": (1, "(${:02X}),Y"), "r": (1, "${:04X}"),
    "a": (2, "${:04X}"), "X": (2, "${:04X},X"), "Y": (2, "${:04X},Y"), "I": (2, "(${:04X})"),
}


def load_prg(path):
    data = Path(path).read_bytes()
    return data[HEADER:HEADER + data[4] * BANK]


def prg_offset(bank, address):
    return bank * BANK + (address & (BANK - 1))


def disassemble(prg, bank, start, end):
    address = start
    while address < end:
        offset = prg_offset(bank, address)
        name, mode = OPCODES.get(prg[offset], (".byte", "i"))
        size, form = MODES[mode]
        if name == ".byte":
            size, text = 0, ".byte ${:02X}".format(prg[offset])
        else:
            operand = int.from_bytes(prg[offset + 1:offset + 1 + size], "little")
            if mode == "r":
                operand = address + 2 + (operand ^ 0x80) - 0x80
            text = (name + " " + form.format(operand)).strip()
        raw = prg[offset:offset + 1 + size].hex(" ")
        yield "{:02X}:{:04X}  {:<9} {}".format(bank, address, raw, text)
        address += 1 + size


def references(prg, target):
    low, high = target & 0xFF, target >> 8
    for offset in range(len(prg) - 2):
        if prg[offset] in (0x20, 0x4C) and prg[offset + 1] == low and prg[offset + 2] == high:
            bank = offset // BANK
            base = 0xC000 if bank == len(prg) // BANK - 1 else 0x8000
            kind = "JSR" if prg[offset] == 0x20 else "JMP"
            yield "{:02X}:{:04X}  {} ${:04X}".format(bank, base + offset % BANK, kind, target)


def main():
    number = lambda text: int(text, 0)
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawTextHelpFormatter)
    parser.add_argument("rom")
    parser.add_argument("--bank", type=number, default=7)
    parser.add_argument("--start", type=number)
    parser.add_argument("--end", type=number)
    parser.add_argument("--refs", type=number)
    args = parser.parse_args()
    prg = load_prg(args.rom)
    if args.refs is not None:
        lines = references(prg, args.refs)
    else:
        lines = disassemble(prg, args.bank, args.start, args.end or args.start + 0x80)
    print("\n".join(lines))


if __name__ == "__main__":
    main()
