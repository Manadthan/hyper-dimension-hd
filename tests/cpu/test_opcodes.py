"""La table d'opcodes est contrôlée par deux assembleurs indépendants : asar et ca65."""
import re
import shutil
import subprocess

import pytest

from disassembler.opcodes import OPCODES, format_instruction, length
from verification.roundtrip import assemble, find_asar

CASES = [(op, m, x) for op in range(256) for m in (0, 1) for x in (0, 1)]


def encoded(op: int, m: int, x: int) -> bytes:
    if OPCODES[op].mode in ("rel8", "rel16"):  # branchement sur soi-même
        size = length(op, m, x)
        return bytes([op]) + (-size).to_bytes(size - 1, "little", signed=True)
    return bytes([op]) + bytes((0x12, 0x34, 0x56)[:length(op, m, x) - 1])


def test_lengths_depend_on_flags_only_for_immediates():
    assert length(0xA9, 1, 0) == 2 and length(0xA9, 0, 1) == 3
    assert length(0xA2, 0, 1) == 2 and length(0xA2, 1, 0) == 3
    assert length(0xA9, None, 0) is None and length(0xA2, 0, None) is None
    assert length(0xAD, None, None) == 3 and length(0x22, None, None) == 4
    assert length(0x00, None, None) == 2  # BRK est suivi d'un octet de signature


@pytest.mark.skipif(find_asar() is None, reason="asar absent (scripts/bootstrap_tools.sh)")
def test_every_opcode_reassembles_with_asar():
    lines, expected, pc = ["norom", "org $0", "base $008000"], b"", 0x8000
    for op, m, x in CASES:
        raw = encoded(op, m, x)
        lines += [f"at_{pc:04X}:", "  " + format_instruction(raw, pc, lambda t: f"at_{t & 0xFFFF:04X}" if t == pc else f"${t:06X}")]
        expected += raw
        pc += len(raw)
    assert assemble("\n".join(lines) + "\n", len(expected)) == expected


def _ca65(text: str) -> str:
    """Convertit la syntaxe asar : suffixes de taille -> préfixes d'adressage ; MVN source, destination."""
    if block := re.fullmatch(r"(mvn|mvp) (\$\w+),(\$\w+)", text):
        return f"{block[1]} #{block[3]},#{block[2]}"
    if text.split()[0] in ("brk", "cop", "wdm"):  # octet de signature, sans « # » pour ca65
        return text.replace("#", "")
    text = re.sub(r"\.[bwl] #", " #", text)
    if text.startswith("pea"):
        return text.replace(".w", "")
    text = re.sub(r"\.b (?=\$)", " z:", text)
    text = re.sub(r"\.w (?=\$)", " a:", text)
    text = re.sub(r"\.l (?=\$)", " f:", text)
    return text.replace("jsl f:", "jsl ").replace("jml f:", "jml ")


@pytest.mark.skipif(not (shutil.which("ca65") and shutil.which("ld65")), reason="ca65 absent (paquet cc65)")
def test_every_opcode_reassembles_with_ca65(tmp_path):
    lines, expected, pc = ['.p816', '.segment "CODE"'], b"", 0x8000
    for op, m, x in CASES:
        raw = encoded(op, m, x)
        text = format_instruction(raw, pc, lambda t: "*") if "rel" in OPCODES[op].mode else _ca65(format_instruction(raw, pc))
        lines += [".a8" if m else ".a16", ".i8" if x else ".i16", text]
        expected += raw
        pc += len(raw)
    source, config = tmp_path / "t.s", tmp_path / "t.cfg"
    source.write_text("\n".join(lines) + "\n")
    config.write_text("MEMORY { M: start=$8000, size=$8000, file=%O; } SEGMENTS { CODE: load=M, type=ro; }")
    for cmd in (["ca65", "-o", "t.o", "t.s"], ["ld65", "-C", "t.cfg", "-o", "t.bin", "t.o"]):
        done = subprocess.run(cmd, cwd=tmp_path, capture_output=True, text=True, timeout=30)
        assert done.returncode == 0, done.stderr[:2000]
    assert (tmp_path / "t.bin").read_bytes() == expected
