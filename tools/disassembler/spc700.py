"""Désassemblage du programme du processeur sonore (SPC700), en syntaxe asar.

Même principe que pour les 65C816 : seul ce qui est atteint depuis les points d'entrée est du code, le reste est
gardé en octets, et le texte réassemblé doit redonner les mêmes octets (tests/graphics).
"""
from __future__ import annotations

from collections.abc import Iterable
from typing import NamedTuple

# Un opcode par case, dans l'ordre 00-FF. Arguments : d = page directe, a = adresse absolue, i = octet immédiat,
# r = saut relatif, b = adresse.bit sur 13 + 3 bits, u = page FF. Les octets suivent l'ordre inverse pour « d,i » et « d,d ».
_ROWS = """
nop|tcall 0|set0 {d}|bbs0 {d},{r}|or a,{d}|or a,{a}|or a,(x)|or a,({d}+x)|or a,#{i}|or {D},{S}|or1 c,{b}|asl {d}|asl {a}|push p|tset {a},a|brk
bpl {r}|tcall 1|clr0 {d}|bbc0 {d},{r}|or a,{d}+x|or a,{a}+x|or a,{a}+y|or a,({d})+y|or {D},#{I}|or (x),(y)|decw {d}|asl {d}+x|asl a|dec x|cmp x,{a}|jmp ({a}+x)
clrp|tcall 2|set1 {d}|bbs1 {d},{r}|and a,{d}|and a,{a}|and a,(x)|and a,({d}+x)|and a,#{i}|and {D},{S}|or1 c,/{b}|rol {d}|rol {a}|push a|cbne {d},{r}|bra {r}
bmi {r}|tcall 3|clr1 {d}|bbc1 {d},{r}|and a,{d}+x|and a,{a}+x|and a,{a}+y|and a,({d})+y|and {D},#{I}|and (x),(y)|incw {d}|rol {d}+x|rol a|inc x|cmp x,{d}|call {a}
setp|tcall 4|set2 {d}|bbs2 {d},{r}|eor a,{d}|eor a,{a}|eor a,(x)|eor a,({d}+x)|eor a,#{i}|eor {D},{S}|and1 c,{b}|lsr {d}|lsr {a}|push x|tclr {a},a|pcall {u}
bvc {r}|tcall 5|clr2 {d}|bbc2 {d},{r}|eor a,{d}+x|eor a,{a}+x|eor a,{a}+y|eor a,({d})+y|eor {D},#{I}|eor (x),(y)|cmpw ya,{d}|lsr {d}+x|lsr a|mov x,a|cmp y,{a}|jmp {a}
clrc|tcall 6|set3 {d}|bbs3 {d},{r}|cmp a,{d}|cmp a,{a}|cmp a,(x)|cmp a,({d}+x)|cmp a,#{i}|cmp {D},{S}|and1 c,/{b}|ror {d}|ror {a}|push y|dbnz {d},{r}|ret
bvs {r}|tcall 7|clr3 {d}|bbc3 {d},{r}|cmp a,{d}+x|cmp a,{a}+x|cmp a,{a}+y|cmp a,({d})+y|cmp {D},#{I}|cmp (x),(y)|addw ya,{d}|ror {d}+x|ror a|mov a,x|cmp y,{d}|reti
setc|tcall 8|set4 {d}|bbs4 {d},{r}|adc a,{d}|adc a,{a}|adc a,(x)|adc a,({d}+x)|adc a,#{i}|adc {D},{S}|eor1 c,{b}|dec {d}|dec {a}|mov y,#{i}|pop p|mov {D},#{I}
bcc {r}|tcall 9|clr4 {d}|bbc4 {d},{r}|adc a,{d}+x|adc a,{a}+x|adc a,{a}+y|adc a,({d})+y|adc {D},#{I}|adc (x),(y)|subw ya,{d}|dec {d}+x|dec a|mov x,sp|div ya,x|xcn a
ei|tcall 10|set5 {d}|bbs5 {d},{r}|sbc a,{d}|sbc a,{a}|sbc a,(x)|sbc a,({d}+x)|sbc a,#{i}|sbc {D},{S}|mov1 c,{b}|inc {d}|inc {a}|cmp y,#{i}|pop a|mov (x+),a
bcs {r}|tcall 11|clr5 {d}|bbc5 {d},{r}|sbc a,{d}+x|sbc a,{a}+x|sbc a,{a}+y|sbc a,({d})+y|sbc {D},#{I}|sbc (x),(y)|movw ya,{d}|inc {d}+x|inc a|mov sp,x|das a|mov a,(x+)
di|tcall 12|set6 {d}|bbs6 {d},{r}|mov {d},a|mov {a},a|mov (x),a|mov ({d}+x),a|cmp x,#{i}|mov {a},x|mov1 {b},c|mov {d},y|mov {a},y|mov x,#{i}|pop x|mul ya
bne {r}|tcall 13|clr6 {d}|bbc6 {d},{r}|mov {d}+x,a|mov {a}+x,a|mov {a}+y,a|mov ({d})+y,a|mov {d},x|mov {d}+y,x|movw {d},ya|mov {d}+x,y|dec y|mov a,y|cbne {d}+x,{r}|daa a
clrv|tcall 14|set7 {d}|bbs7 {d},{r}|mov a,{d}|mov a,{a}|mov a,(x)|mov a,({d}+x)|mov a,#{i}|mov x,{a}|not1 {b}|mov y,{d}|mov y,{a}|notc|pop y|sleep
beq {r}|tcall 15|clr7 {d}|bbc7 {d},{r}|mov a,{d}+x|mov a,{a}+x|mov a,{a}+y|mov a,({d})+y|mov x,{d}|mov x,{d}+y|mov {D},{S}|mov y,{d}+x|inc y|mov y,a|dbnz y,{r}|stop
"""
OPCODES = [cell for row in _ROWS.strip().split("\n") for cell in row.split("|")]
_SIZES = {"d": 1, "D": 1, "S": 1, "i": 1, "I": 1, "u": 1, "r": 1, "a": 2, "b": 2}
_STOPS = {0x2F, 0x5F, 0x1F, 0x6F, 0x7F, 0x0F, 0xEF, 0xFF}


class Instruction(NamedTuple):
    address: int
    raw: bytes
    text: str
    target: int | None      # saut ou appel
    stops: bool             # l'exécution ne continue pas à la suite


def size(opcode: int) -> int:
    text = OPCODES[opcode]
    return 1 + sum(n * text.count("{" + k + "}") for k, n in _SIZES.items())


def decode(memory: bytes, address: int, names: dict[int, str] | None = None) -> Instruction:
    """`memory` : les 64 Kio du processeur sonore."""
    opcode = memory[address]
    n, text, target = size(opcode), OPCODES[opcode], None
    raw = bytes(memory[address:address + n])
    values: dict[str, str] = {}
    args = raw[1:]
    if "{D}" in text:                              # source d'abord, destination ensuite
        values = {"D": f"${args[1]:02X}", "S": f"${args[0]:02X}", "I": f"${args[0]:02X}"}
    else:
        i = 0
        for key in (k for k in ("d", "i", "u", "a", "b", "r") if "{" + k + "}" in text):
            if key == "a":
                word = args[i] | args[i + 1] << 8
                values["a"] = f"${word:04X}"
                if opcode in (0x3F, 0x5F):
                    target = word
                    values["a"] = (names or {}).get(word, values["a"])
                i += 2
            elif key == "b":
                word = args[i] | args[i + 1] << 8
                values["b"] = f"${word & 0x1FFF:04X}.{word >> 13}"
                i += 2
            elif key == "r":
                target = address + n + args[i] - (args[i] >> 7 << 8) & 0xFFFF
                values["r"] = (names or {}).get(target, f"${target:04X}")
                i += 1
            else:
                values[key] = f"${args[i]:02X}"
                i += 1
    for key, value in values.items():
        text = text.replace("{" + key + "}", value)
    return Instruction(address, raw, text, target, opcode in _STOPS)


def trace(memory: bytes, entries: Iterable[int], start: int, end: int) -> dict[int, Instruction]:
    """Instructions atteintes depuis `entries`, dans [start, end[."""
    found: dict[int, Instruction] = {}
    pending = list(entries)
    while pending:
        address = pending.pop()
        while start <= address < end and address not in found:
            found[address] = step = decode(memory, address)
            if step.target is not None:
                pending.append(step.target)
            if step.stops:
                break
            address += len(step.raw)
    return found


def listing(memory: bytes, code: dict[int, Instruction], start: int, end: int, names: dict[int, str]) -> str:
    """Source asar : étiquettes, instructions, puis données en octets."""
    names = dict(names)
    for step in code.values():
        if step.target is not None and step.target in code:
            names.setdefault(step.target, f"spc_{step.target:04X}")
    names = {a: n for a, n in names.items() if start <= a < end}
    lines, address = ["arch spc700", f"org $000000", f"base ${start:04X}"], start
    while address < end:
        if address in names:
            lines.append(f"{names[address]}:")
        if address in code:
            step = decode(memory, address, {a: n for a, n in names.items() if a in code})
            lines.append(f"    {step.text:<28}; ${address:04X}")
            address += len(step.raw)
        else:
            stop = address + 1
            while stop < end and stop - address < 16 and stop not in code and stop not in names:
                stop += 1
            lines.append("    db " + ",".join(f"${b:02X}" for b in memory[address:stop]) + f" ; ${address:04X}")
            address = stop
    return "\n".join(lines) + "\n"
