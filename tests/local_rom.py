"""ROM fournie localement, pour les tests qui en ont besoin. REASON explique pourquoi ils sont ignorés, ou vaut None."""
from rom_analyzer.identify import identify
from rom_analyzer.locate import find_rom
from snes.rom import RomError, load_rom
from tracing.__main__ import HD_TRACE

PATH = ROM = INFO = REASON = None
try:
    PATH = find_rom()
    ROM = load_rom(PATH)
    INFO = identify(ROM)
    if not (INFO["known_dump"] or {}).get("reference"):
        REASON = "la ROM locale n'est pas la version de référence"
except RomError as error:
    REASON = str(error).splitlines()[0]
TRACE_REASON = REASON or (None if HD_TRACE.exists() else "hd_trace absent (scripts/bootstrap_tracer.sh)")
