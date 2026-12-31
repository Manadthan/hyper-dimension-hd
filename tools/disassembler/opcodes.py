"""Table des 256 opcodes du 65C816 (S-CPU et SA-1 ont le même jeu d'instructions).

Validée par réassemblage avec asar et ca65 : tests/cpu/test_opcodes.py.
"""
from __future__ import annotations

from typing import NamedTuple, Optional

_TABLE = """
brk.imm8 ora.idpx cop.imm8  ora.sr   tsb.dp  ora.dp  asl.dp  ora.ildp  php ora.immM asl.acc phd tsb.abs  ora.abs  asl.abs  ora.long
bpl.rel8 ora.idpy ora.idp   ora.isry trb.dp  ora.dpx asl.dpx ora.ildpy clc ora.absy inc.acc tcs trb.abs  ora.absx asl.absx ora.longx
jsr.abs  and.idpx jsl.long  and.sr   bit.dp  and.dp  rol.dp  and.ildp  plp and.immM rol.acc pld bit.abs  and.abs  rol.abs  and.long
bmi.rel8 and.idpy and.idp   and.isry bit.dpx and.dpx rol.dpx and.ildpy sec and.absy dec.acc tsc bit.absx and.absx rol.absx and.longx
rti      eor.idpx wdm.imm8  eor.sr   mvp.blk eor.dp  lsr.dp  eor.ildp  pha eor.immM lsr.acc phk jmp.abs  eor.abs  lsr.abs  eor.long
bvc.rel8 eor.idpy eor.idp   eor.isry mvn.blk eor.dpx lsr.dpx eor.ildpy cli eor.absy phy     tcd jml.long eor.absx lsr.absx eor.longx
rts      adc.idpx per.rel16 adc.sr   stz.dp  adc.dp  ror.dp  adc.ildp  pla adc.immM ror.acc rtl jmp.iabs adc.abs  ror.abs  adc.long
bvs.rel8 adc.idpy adc.idp   adc.isry stz.dpx adc.dpx ror.dpx adc.ildpy sei adc.absy ply     tdc jmp.iabsx adc.absx ror.absx adc.longx
bra.rel8 sta.idpx brl.rel16 sta.sr   sty.dp  sta.dp  stx.dp  sta.ildp  dey bit.immM txa     phb sty.abs  sta.abs  stx.abs  sta.long
bcc.rel8 sta.idpy sta.idp   sta.isry sty.dpx sta.dpx stx.dpy sta.ildpy tya sta.absy txs     txy stz.abs  sta.absx stz.absx sta.longx
ldy.immX lda.idpx ldx.immX  lda.sr   ldy.dp  lda.dp  ldx.dp  lda.ildp  tay lda.immM tax     plb ldy.abs  lda.abs  ldx.abs  lda.long
bcs.rel8 lda.idpy lda.idp   lda.isry ldy.dpx lda.dpx ldx.dpy lda.ildpy clv lda.absy tsx     tyx ldy.absx lda.absx ldx.absy lda.longx
cpy.immX cmp.idpx rep.imm8  cmp.sr   cpy.dp  cmp.dp  dec.dp  cmp.ildp  iny cmp.immM dex     wai cpy.abs  cmp.abs  dec.abs  cmp.long
bne.rel8 cmp.idpy cmp.idp   cmp.isry pei.idp cmp.dpx dec.dpx cmp.ildpy cld cmp.absy phx     stp jml.ilabs cmp.absx dec.absx cmp.longx
cpx.immX sbc.idpx sep.imm8  sbc.sr   cpx.dp  sbc.dp  inc.dp  sbc.ildp  inx sbc.immM nop     xba cpx.abs  sbc.abs  inc.abs  sbc.long
beq.rel8 sbc.idpy sbc.idp   sbc.isry pea.imm16 sbc.dpx inc.dpx sbc.ildpy sed sbc.absy plx   xce jsr.iabsx sbc.absx inc.absx sbc.longx
"""

_OPERAND_SIZE = {"imp": 0, "acc": 0, "imm8": 1, "imm16": 2, "dp": 1, "dpx": 1, "dpy": 1, "idp": 1, "idpx": 1, "idpy": 1,
                 "ildp": 1, "ildpy": 1, "sr": 1, "isry": 1, "abs": 2, "absx": 2, "absy": 2, "long": 3, "longx": 3,
                 "rel8": 1, "rel16": 2, "iabs": 2, "iabsx": 2, "ilabs": 2, "blk": 2}


class Opcode(NamedTuple):
    mnemonic: str
    mode: str


OPCODES: tuple[Opcode, ...] = tuple(Opcode(*(t.split(".") + ["imp"])[:2]) for t in _TABLE.split())
assert len(OPCODES) == 256

BRANCHES = frozenset("bpl bmi bvc bvs bcc bcs bne beq".split())
STORES = frozenset("sta stx sty stz".split())
READ_MODIFY_WRITE = frozenset("asl lsr rol ror inc dec tsb trb".split())


def length(opcode: int, m: Optional[int], x: Optional[int]) -> Optional[int]:
    """Taille de l'instruction ; None si elle dépend d'un drapeau M/X inconnu."""
    mode = OPCODES[opcode].mode
    if mode in ("immM", "immX"):
        flag = m if mode == "immM" else x
        return None if flag is None else 3 - flag
    return 1 + _OPERAND_SIZE[mode]


_FORMATS = {
    "dp": ".b ${0:02X}", "dpx": ".b ${0:02X},x", "dpy": ".b ${0:02X},y", "idp": " (${0:02X})", "idpx": " (${0:02X},x)",
    "idpy": " (${0:02X}),y", "ildp": " [${0:02X}]", "ildpy": " [${0:02X}],y", "sr": " ${0:02X},s",
    "isry": " (${0:02X},s),y", "abs": ".w ${0:04X}", "absx": ".w ${0:04X},x", "absy": ".w ${0:04X},y",
    "long": ".l ${0:06X}", "longx": ".l ${0:06X},x", "iabs": " (${0:04X})", "iabsx": " (${0:04X},x)",
    "ilabs": " [${0:04X}]", "imm8": " #${0:02X}", "imm16": ".w ${0:04X}",
}


def format_instruction(raw: bytes, pc: int, label=None) -> str:
    """Texte asar d'une instruction. `label(adresse)` peut fournir un nom de cible."""
    mnemonic, mode = OPCODES[raw[0]]
    value = int.from_bytes(raw[1:], "little")
    if mode == "imp":
        return mnemonic
    if mode == "acc":
        return f"{mnemonic} a"
    if mode in ("immM", "immX"):
        return f"{mnemonic}.b #${value:02X}" if len(raw) == 2 else f"{mnemonic}.w #${value:04X}"
    if mode == "blk":  # asar suit l'ordre du code machine : banque de destination, puis source
        return f"{mnemonic} ${raw[1]:02X},${raw[2]:02X}"
    if mode in ("rel8", "rel16"):
        target = branch_target(raw, pc)
        return f"{mnemonic} {label(target) if label else f'${target & 0xFFFF:04X}'}"
    if label and mnemonic in ("jsr", "jmp", "jsl", "jml") and mode in ("abs", "long"):
        target = value if mode == "long" else pc & 0xFF0000 | value
        return f"{mnemonic}{'.l' if mode == 'long' else '.w'} {label(target)}"
    return mnemonic + _FORMATS[mode].format(value)


def branch_target(raw: bytes, pc: int) -> int:
    disp = int.from_bytes(raw[1:], "little", signed=True)
    return pc & 0xFF0000 | (pc + len(raw) + disp) & 0xFFFF
