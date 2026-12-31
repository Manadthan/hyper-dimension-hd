"""Traceur de flot de contrôle 65C816 pour une cartouche SA-1.

Part des vecteurs et suit le code en propageant les constantes (A, X, Y, D, DBR, pile) et
les drapeaux E/M/X, dont dépend la taille des instructions. Rien n'est deviné :

* « tracé »     : atteint depuis un vecteur par des branchements entièrement résolus ;
* « déduit »    : passe par un pointeur en RAM dont toutes les écritures constantes connues ont
  été suivies, par une table dont la fin est exactement délimitée, ou par une annotation
  justifiée (decomp/annotations.json) ;
* « hypothèse » : repose sur une supposition (table à la fin incertaine, retour normal d'une
  routine dont la sortie n'a pas pu être suivie) ;
* tout ce qui n'a pas pu être suivi est listé dans `unresolved`.

Valeurs abstraites. Un octet est un entier, None (inconnu) ou RomByte(a) : « l'octet lu en ROM
à l'adresse a + index inconnu ». Cette provenance permet de reconnaître l'aiguillage
LDA table,X / STA ptr / JMP (ptr). X et Y sont un entier, None ou RomWord(a).

Une routine est identifiée par (adresse, E, M, X, D, DBR) : une même routine appelée dans deux
contextes est analysée deux fois, ce qui évite de mélanger des largeurs de registres différentes.
"""
from __future__ import annotations

from collections import defaultdict
from dataclasses import dataclass, field
from typing import NamedTuple, Optional

from snes.bus import MAIN, SA1, Location, Sa1Bus

from .opcodes import BRANCHES, OPCODES, READ_MODIFY_WRITE, STORES, branch_target, length

TRACED, DEDUCED, HYPOTHESIS = LEVELS = ("tracé", "déduit", "hypothèse")
MAX_CONTEXTS = 24       # au-delà, D et DBR sont considérés inconnus pour cette routine
MAX_TABLE_ENTRIES = 1024


class RomByte(NamedTuple):
    addr: int


class RomWord(NamedTuple):
    addr: int


class SavedFlags(NamedTuple):
    m: Optional[int]
    x: Optional[int]
    c: Optional[int]


def split_word(v) -> tuple:
    """Mot abstrait -> (octet bas, octet haut)."""
    if isinstance(v, int):
        return v & 0xFF, v >> 8
    if isinstance(v, RomWord):
        return RomByte(v.addr), RomByte(v.addr + 1)
    return None, None


def join_word(lo, hi):
    """(octet bas, octet haut) -> mot abstrait, si les deux octets forment bien une paire."""
    if isinstance(lo, int) and isinstance(hi, int):
        return hi << 8 | lo
    if isinstance(lo, RomByte) and isinstance(hi, RomByte) and hi.addr == lo.addr + 1:
        return RomWord(lo.addr)
    return None


class Func(NamedTuple):
    addr: int
    e: Optional[int]
    m: Optional[int]
    x: Optional[int]
    dp: Optional[int]
    db: Optional[int]


class State(NamedTuple):
    e: Optional[int]
    m: Optional[int]
    x: Optional[int]
    c: Optional[int]
    al: Optional[int]
    ah: Optional[int]
    xr: Optional[int]
    yr: Optional[int]
    dp: Optional[int]
    db: Optional[int]
    stack: Optional[tuple]  # octets empilés dans la routine ; None = contenu inconnu
    mem: tuple = ()         # dernières écritures directes en RAM : (((mémoire, offset), octet), ...)


class Access(NamedTuple):
    pc: int
    addr: Optional[int]   # adresse 24 bits de base ; None si non résolue
    raw: int              # opérande tel quel
    size: Optional[int]
    write: bool
    read: bool
    indexed: bool
    db_known: bool
    value: tuple          # octets abstraits écrits (bas, haut) ; (None, None) si inconnus


class TableSource(NamedTuple):
    """Cible lue dans une table en ROM : `width` octets par entrée, plus `adjust` (RTS : +1)."""
    addr: int
    width: int
    adjust: int


class CellSource(NamedTuple):
    """Cible lue dans un pointeur en RAM."""
    kind: str
    offset: int
    width: int


@dataclass
class Dispatch:
    """Saut ou appel à cible multiple."""
    pc: int
    source: object
    is_call: bool
    sites: dict = field(default_factory=dict)    # (func, suite) -> état
    targets: set = field(default_factory=set)


@dataclass
class Function:
    addr: int
    contexts: set = field(default_factory=set)
    callers: set = field(default_factory=set)
    kinds: set = field(default_factory=set)
    confidence: str = HYPOTHESIS


def reset_state() -> State:
    return State(1, 1, 1, None, None, None, None, None, 0, 0, ())


def interrupt_state(emulation: bool) -> State:
    """À l'entrée d'une interruption native, M/X/D/DBR sont ceux du code interrompu : inconnus."""
    if emulation:
        return State(1, 1, 1, None, None, None, None, None, None, None, ())
    return State(0, None, None, None, None, None, None, None, None, None, ())


def _join(a, b):
    return a if a == b else None


def _join_stack(a, b):
    if a == b:
        return a
    if a is None or b is None or len(a) != len(b):
        return None
    return tuple(_join(p, q) for p, q in zip(a, b))


def _join_values(old: tuple, new: tuple) -> tuple:
    mem = old[-1] if old[-1] == new[-1] else tuple(item for item in old[-1] if item in new[-1])
    return tuple(map(_join, old[:-2], new[:-2])) + (_join_stack(old[-2], new[-2]), mem)


class Tracer:
    def __init__(self, rom: bytes, bus: Sa1Bus, cpu: str):
        self.rom, self.bus, self.cpu = rom, bus, cpu
        self.states: dict[tuple, tuple] = {}      # (func, pc, e, m, x) -> (c, al, ah, xr, yr, dp, db, pile, mem)
        self._work: dict[tuple, None] = {}
        self._returns: dict[Func, set] = defaultdict(set)         # sorties connues d'une routine
        self._continuations: dict[Func, dict] = defaultdict(dict)  # sites d'appel en attente
        self._contexts: dict[int, set] = defaultdict(set)
        self.functions: dict[int, Function] = {}
        self.confidence: dict[int, str] = {}      # pc -> confiance
        self.sizes: dict[int, set] = defaultdict(set)  # pc -> tailles décodées
        self.unresolved: dict[tuple, str] = {}
        self.dispatches: dict[tuple, Dispatch] = {}  # (pc, source) -> aiguillage
        self.tables: dict[int, dict] = {}
        self._applied: set = set()
        self.inline_switches: set[int] = set()    # routines « switch » lisant leur table après le JSL
        self.jumps: dict[int, set] = defaultdict(set)
        self.steps = 0
        self.level = TRACED

    # --- points d'entrée -------------------------------------------------------------------
    def add_entry(self, addr: int, state: State, kind: str) -> None:
        self._enter(addr, state, kind, None)
        self.run()

    def _function(self, addr: int) -> Function:
        fn = self.functions.get(addr)
        if fn is None:
            fn = self.functions[addr] = Function(addr, confidence=self.level)
        return fn

    def _enter(self, addr: int, s: State, kind: str, caller: Optional[int]) -> Func:
        func = Func(addr, s.e, s.m, s.x, s.dp, s.db)
        known = self._contexts[addr]
        if func not in known and len(known) >= MAX_CONTEXTS:
            func = func._replace(dp=None, db=None)
            s = s._replace(dp=None, db=None)
        known.add(func)
        fn = self._function(addr)
        fn.contexts.add(func)
        fn.kinds.add(kind)
        if caller is not None:
            fn.callers.add(caller)
        self._push(func, addr, s._replace(stack=(), mem=()))
        return func

    def _push(self, func: Func, pc: int, s: State) -> None:
        key = (func, pc, s.e, s.m, s.x)
        values = tuple(s[3:])
        old = self.states.get(key)
        if old is not None:
            values = _join_values(old, values)
            if values == old:
                return
        self.states[key] = values
        self._work[key] = None

    # --- boucle ----------------------------------------------------------------------------
    def run(self) -> None:
        while self._work:
            key, _ = self._work.popitem()
            self._step(key)

    def _fetch(self, pc: int, count: int) -> Optional[bytes]:
        off = self.bus.rom_offset(pc)
        if off is None:
            return None
        if (pc & 0xFFFF) + count > 0x10000:  # le PC reboucle dans la banque
            return None
        return self.rom[off:off + count] if off + count <= len(self.rom) else None

    def _fail(self, pc: int, reason: str) -> None:
        self.unresolved[(pc, reason)] = self.level

    def _step(self, key: tuple) -> None:
        self.steps += 1
        func, pc, e, m, x = key
        s = State(e, m, x, *self.states[key])
        head = self._fetch(pc, 1)
        if head is None:
            loc = self.bus.resolve(self.cpu, pc)
            self._fail(pc, f"exécution hors ROM ({loc.kind})")
            return
        op = head[0]
        size = length(op, m, x)
        if size is None:
            self._fail(pc, f"largeur de registre inconnue ({'M' if OPCODES[op].mode == 'immM' else 'X'})")
            return
        raw = self._fetch(pc, size)
        if raw is None:
            self._fail(pc, "instruction à cheval sur une fin de banque")
            return
        self.sizes[pc].add(size)
        self.confidence.setdefault(pc, self.level)
        self._execute(func, pc, raw, s)

    # --- flot de contrôle ------------------------------------------------------------------
    def _execute(self, func: Func, pc: int, raw: bytes, s: State) -> None:
        mn, mode = OPCODES[raw[0]]
        value = int.from_bytes(raw[1:], "little")
        bank = pc & 0xFF0000
        nxt = bank | (pc + len(raw)) & 0xFFFF

        if mn in BRANCHES:
            target = branch_target(raw, pc)
            self.jumps[pc].add(target)
            self._push(func, target, s)
            self._push(func, nxt, s)
        elif mn in ("bra", "brl"):
            target = branch_target(raw, pc)
            self.jumps[pc].add(target)
            self._push(func, target, s)
        elif mn in ("jsr", "jsl"):
            if mode == "iabsx":
                self._dispatch(func, pc, TableSource(bank | value, 2, 0), s, nxt)
            else:
                self._call(func, pc, value if mode == "long" else bank | value, s, nxt)
        elif mn in ("jmp", "jml"):
            self._jump(func, pc, mode, value, bank, s)
        elif mn in ("rts", "rtl", "rti"):
            self._return(func, pc, mn, s)
        elif mn in ("brk", "cop"):
            self._fail(pc, f"{mn.upper()} #${value:02X} : interruption logicielle, non suivie")
        elif mn == "stp":
            self._fail(pc, "STP : arrêt du processeur")
        else:
            after = self._transfer(pc, mn, mode, value, raw, s)
            if mn in STORES or mn in READ_MODIFY_WRITE or mn in ("mvn", "mvp"):
                after = after._replace(mem=self._remember(pc, raw, s))
            self._push(func, nxt, after)

    def _remember(self, pc: int, raw: bytes, s: State) -> tuple:
        """Mémoire locale après une écriture ; une écriture d'adresse inconnue efface tout."""
        if OPCODES[raw[0]].mode == "acc":
            return s.mem
        a = self._access(pc, raw, s)
        if a is None or a.addr is None or a.indexed or a.size is None:
            return ()
        loc = self.bus.resolve(self.cpu, a.addr)
        if loc.kind not in ("wram", "iram", "bwram"):
            return s.mem
        written = {(loc.kind, loc.offset + i): a.value[i] for i in range(a.size)}
        kept = [item for item in s.mem if item[0] not in written]
        return tuple(kept + [(k, v) for k, v in written.items() if v is not None])[-8:]

    def _call(self, func: Func, pc: int, target: int, s: State, nxt: int, kind: str = "sous-routine") -> None:
        self.jumps[pc].add(target)
        if self.bus.rom_offset(target) is None:
            self._fail(pc, f"appel vers ${target:06X}, hors ROM ({self.bus.resolve(self.cpu, target).kind})")
            return
        callee = self._enter(target, s, kind, pc)
        if target in self.inline_switches:
            # La routine remplace son adresse de retour par une entrée de la table : c'est un saut.
            self._dispatch(func, pc, TableSource(nxt, 2, 0), s._replace(al=None, ah=None, c=None, yr=None), None)
            return
        site = (func, nxt, pc)
        old = self._continuations[callee].get(site)
        self._continuations[callee][site] = _join_stack(old, s.stack) if old is not None else s.stack
        for ret in list(self._returns[callee]):
            self._resume(func, nxt, s.stack, ret)

    def _resume(self, func: Func, nxt: int, stack, ret: tuple) -> None:
        e, m, x, dp, db = ret
        self._push(func, nxt, State(e, m, x, None, None, None, None, None, dp, db, stack))

    def _return(self, func: Func, pc: int, mn: str, s: State) -> None:
        if mn == "rti":
            return
        if s.stack is None:
            self._fail(pc, f"{mn.upper()} avec une pile de contenu inconnu")
            return
        width = 2 if mn == "rts" else 3
        if s.stack:
            # Adresse empilée à la main puis « retour » : c'est un saut.
            top = s.stack[-width:]
            after = s._replace(stack=s.stack[:-width])
            word = join_word(top[-1], top[-2]) if len(top) == width else None
            bank = pc >> 16 if mn == "rts" else top[0]
            if isinstance(word, int) and isinstance(bank, int):
                target = bank << 16 | word + 1 & 0xFFFF
                self.jumps[pc].add(target)
                self._push(func, target, after)
            elif isinstance(word, RomWord) and mn == "rts":
                self._dispatch(func, pc, TableSource(word.addr, 2, 1), after, None)
            else:
                self._fail(pc, f"{mn.upper()} vers une adresse calculée placée sur la pile")
            return
        ret = (s.e, s.m, s.x, s.dp, s.db)
        if ret not in self._returns[func]:
            self._returns[func].add(ret)
            for (caller, nxt, _), stack in list(self._continuations[func].items()):
                self._resume(caller, nxt, stack, ret)

    def _jump(self, func: Func, pc: int, mode: str, value: int, bank: int, s: State) -> None:
        if mode == "iabsx":
            self._dispatch(func, pc, TableSource(bank | value, 2, 0), s, None)
            return
        if mode in ("iabs", "ilabs"):  # le pointeur est lu en banque 0
            width = 2 if mode == "iabs" else 3
            data = self._fetch(value, width)
            if data is None:
                loc = self.bus.resolve(self.cpu, value)
                mem = dict(s.mem)
                parts = [mem.get((loc.kind, None if loc.offset is None else loc.offset + i)) for i in range(width)]
                word = join_word(parts[0], parts[1])
                local_bank = bank >> 16 if width == 2 else parts[2]
                if isinstance(word, int) and isinstance(local_bank, int):
                    target = local_bank << 16 | word
                    self.jumps[pc].add(target)
                    self._push(func, target, s)
                elif isinstance(word, RomWord) and (width == 2 or local_bank == RomByte(word.addr + 2)):
                    self._dispatch(func, pc, TableSource(word.addr, width, 0), s, None)
                elif loc.offset is None:
                    self._fail(pc, f"saut par pointeur ${value:04X} ({loc.kind})")
                else:
                    self._dispatch(func, pc, CellSource(loc.kind, loc.offset, width), s, None)
                return
            target = int.from_bytes(data, "little") | (bank if mode == "iabs" else 0)
        else:
            target = value if mode == "long" else bank | value
        self.jumps[pc].add(target)
        self._push(func, target, s)

    def _dispatch(self, func: Func, pc: int, source, s: State, nxt: Optional[int]) -> None:
        d = self.dispatches.setdefault((pc, source), Dispatch(pc, source, nxt is not None))
        d.sites[(func, nxt)] = s

    # --- aiguillages, annotations et suppositions ------------------------------------------
    def _once(self, tag) -> bool:
        if tag in self._applied:
            return False
        self._applied.add(tag)
        return True

    def follow(self, d: Dispatch, targets, kind: str) -> bool:
        """Suit les cibles données d'un aiguillage ; vrai si quelque chose de nouveau a été suivi."""
        progress = False
        for (func, nxt), s in list(d.sites.items()):
            for target in targets:
                if target is None:
                    continue
                if self.bus.rom_offset(target) is None:
                    if self._once((d.pc, target)):
                        self._fail(d.pc, f"cible ${target:06X} hors ROM ({self.bus.resolve(self.cpu, target).kind})")
                    continue
                if not self._once((d.pc, func, nxt, target, s)):
                    continue
                progress = True
                d.targets.add(target)
                if d.is_call:
                    self._call(func, d.pc, target, s, nxt, kind)
                else:
                    self.jumps[d.pc].add(target)
                    self._push(func, target, s)
        self.run()
        return progress

    def follow_table(self, d: Dispatch, table: TableSource) -> bool:
        """Suit une table si le niveau courant l'autorise (fin certaine, ou niveau hypothèse)."""
        known = self.tables.get(table.addr)
        if known is None or not known["annotated"]:
            entries, exact = self.read_table(table, d.pc)
            if known is None or exact and not known["exact"]:
                known = {"entries": entries, "exact": exact, "width": table.width, "adjust": table.adjust,
                         "annotated": False, "confidence": None, "sites": set()}
                self.tables[table.addr] = known
        known["sites"].add(d.pc)
        if not known["exact"] and self.level != HYPOTHESIS:
            return False
        known["confidence"] = known["confidence"] or self.level
        return self.follow(d, known["entries"], "table de pointeurs")

    def annotate_table(self, addr: int, width: int, count: int, adjust: int = 0) -> None:
        entries, _ = self.read_table(TableSource(addr, width, adjust), addr, count)
        if len(entries) != count:
            raise ValueError(f"annotation : la table ${addr:06X} ne contient pas {count} pointeurs valides")
        self.tables[addr] = {"entries": entries, "exact": True, "width": width, "adjust": adjust,
                             "annotated": True, "confidence": None, "sites": set()}

    def read_table(self, table: TableSource, pc: int, count: Optional[int] = None) -> tuple[list[int], bool]:
        """Lit des pointeurs jusqu'à la première cible située après la table, du code déjà connu ou
        une valeur impossible. « Exact » : la lecture s'arrête pile sur du code (cible de la table,
        ou code connu ; le code de niveau « hypothèse » ne peut pas servir de preuve).

        Une entrée nulle est rendue par None ; elle n'est admise que si la fin est exacte.
        """
        bank, pos = table.addr & 0xFF0000, table.addr & 0xFFFF
        entries: list[Optional[int]] = []
        limit = None
        while len(entries) < (count or MAX_TABLE_ENTRIES):
            here = bank | pos
            if count is None and entries and (here == limit or self.confidence.get(here, HYPOTHESIS) != HYPOTHESIS):
                return entries, True
            if count is None and limit is not None and pos + table.width > (limit & 0xFFFF):
                break
            data = self._fetch(here, table.width)
            if data is None:
                break
            if not any(data):
                entries.append(None)
                pos += table.width
                continue
            word = int.from_bytes(data[:2], "little") + table.adjust & 0xFFFF
            target = (data[2] << 16 if table.width == 3 else pc & 0xFF0000) | word
            if self.bus.rom_offset(target) is None:
                break
            entries.append(target)
            if target & 0xFF0000 == bank and target > table.addr:
                limit = target if limit is None else min(limit, target)
            pos += table.width
        if count is None and None in entries:
            entries = entries[:entries.index(None)]
        return entries, False

    def assume_returns(self) -> bool:
        """Suppose qu'une routine à la sortie non suivie revient sans changer E/M/X/D/DBR."""
        progress = False
        for callee, sites in list(self._continuations.items()):
            if self._returns[callee]:
                continue
            for (func, nxt, call_pc), stack in list(sites.items()):
                if self._once(("retour", callee, func, nxt)):
                    progress = True
                    self._fail(call_pc, f"retour de ${callee.addr:06X} supposé (sortie non suivie)")
                    self._resume(func, nxt, stack, (callee.e, callee.m, callee.x, callee.dp, callee.db))
        self.run()
        return progress

    # --- effet des instructions sur l'état -------------------------------------------------
    def _push_bytes(self, s: State, *values) -> State:
        if s.stack is None or len(s.stack) > 96:
            return s._replace(stack=None)
        return s._replace(stack=s.stack + values)

    def _pull_bytes(self, s: State, count: int) -> tuple[State, tuple]:
        if s.stack is None or len(s.stack) < count:  # touche à l'adresse de retour
            return s._replace(stack=None), (None,) * count
        vals = tuple(None if isinstance(b, SavedFlags) else b for b in s.stack[-count:])
        return s._replace(stack=s.stack[:-count]), vals

    def _set_widths(self, s: State, e, m, x) -> State:
        if e == 1:
            m = x = 1
        xr, yr = s.xr, s.yr
        if x != s.x:
            if x == 1:
                xr, yr = (v & 0xFF if isinstance(v, int) else None for v in (xr, yr))
            elif x is None:
                xr = yr = None
        return s._replace(e=e, m=m, x=x, xr=xr, yr=yr)

    def _transfer(self, pc: int, mn: str, mode: str, value: int, raw: bytes, s: State) -> State:
        if mn in ("rep", "sep"):
            bit = int(mn == "sep")
            m = bit if value & 0x20 else s.m
            x = bit if value & 0x10 else s.x
            if value & 1:
                s = s._replace(c=bit)
            return self._set_widths(s, s.e, m, x)
        if mn in ("clc", "sec"):
            return s._replace(c=int(mn == "sec"))
        if mn == "xce":
            return self._set_widths(s._replace(c=s.e), s.c, s.m, s.x)._replace(c=s.e)
        if mn == "php":
            return self._push_bytes(s, SavedFlags(s.m, s.x, s.c))
        if mn == "plp":
            if s.stack and isinstance(s.stack[-1], SavedFlags):
                m, x, c = s.stack[-1]
                s = s._replace(stack=s.stack[:-1], c=c)
                return self._set_widths(s, s.e, m, x)
            s, _ = self._pull_bytes(s, 1)
            return self._set_widths(s._replace(c=None), s.e, None, None)

        acc = join_word(s.al, s.ah)
        if mn in ("lda", "ldx", "ldy"):
            return self._load(mn, mode, value, raw, s)
        if mn == "xba":
            return s._replace(al=s.ah, ah=s.al)
        if mn in ("tax", "tay"):
            v = acc if s.x == 0 else s.al if s.x == 1 and isinstance(s.al, int) else None
            return s._replace(**{"xr" if mn == "tax" else "yr": v})
        if mn in ("txa", "tya"):
            return self._set_acc(s, *split_word(s.xr if mn == "txa" else s.yr))
        if mn == "txy":
            return s._replace(yr=s.xr)
        if mn == "tyx":
            return s._replace(xr=s.yr)
        if mn == "tcd":
            return s._replace(dp=acc if isinstance(acc, int) else None)
        if mn == "tdc":
            lo, hi = split_word(s.dp)
            return s._replace(al=lo, ah=hi)
        if mn in ("tcs", "txs"):
            return s._replace(stack=())
        if mn == "tsc":
            return s._replace(al=None, ah=None)
        if mn == "tsx":
            return s._replace(xr=None)

        if mn in ("pha", "phx", "phy"):
            flag = s.m if mn == "pha" else s.x
            lo, hi = (s.al, s.ah) if mn == "pha" else split_word(s.xr if mn == "phx" else s.yr)
            if flag is None:
                return s._replace(stack=None)
            return self._push_bytes(s, lo) if flag else self._push_bytes(s, hi, lo)
        if mn in ("pla", "plx", "ply"):
            flag = s.m if mn == "pla" else s.x
            lo = hi = None
            if flag is None:
                s = s._replace(stack=None)
            else:
                s, vals = self._pull_bytes(s, 2 - flag)
                lo, hi = vals[-1], 0 if flag else vals[0]
            if mn == "pla":
                return self._set_acc(s, lo, hi)
            return s._replace(**{"xr" if mn == "plx" else "yr": join_word(lo, hi)})
        if mn == "phk":
            return self._push_bytes(s, pc >> 16)
        if mn == "phb":
            return self._push_bytes(s, s.db)
        if mn == "plb":
            s, (v,) = self._pull_bytes(s, 1)
            return s._replace(db=v if isinstance(v, int) else None)
        if mn == "phd":
            lo, hi = split_word(s.dp)
            return self._push_bytes(s, hi, lo)
        if mn == "pld":
            s, (hi, lo) = self._pull_bytes(s, 2)
            word = join_word(lo, hi)
            return s._replace(dp=word if isinstance(word, int) else None)
        if mn == "pea":
            return self._push_bytes(s, value >> 8, value & 0xFF)
        if mn == "per":
            t = branch_target(raw, pc) & 0xFFFF
            return self._push_bytes(s, t >> 8, t & 0xFF)
        if mn == "pei":
            return self._push_bytes(s, None, None)

        if mn in ("mvn", "mvp"):  # DBR prend la banque de destination, A finit à $FFFF
            return s._replace(al=0xFF, ah=0xFF, xr=None, yr=None, db=raw[1])
        if mn in ("adc", "sbc"):
            return self._set_acc(s, None, None)._replace(c=None)
        if mn in ("and", "ora", "eor"):
            return self._set_acc(s, None, None)
        if mn in ("cmp", "cpx", "cpy"):
            return s._replace(c=None)
        if mn in READ_MODIFY_WRITE:
            if mode == "acc":
                s = self._set_acc(s, None, None)
            return s._replace(c=None) if mn in ("asl", "lsr", "rol", "ror") else s
        if mn in ("inx", "dex"):
            return s._replace(xr=None)
        if mn in ("iny", "dey"):
            return s._replace(yr=None)
        return s  # sta/stx/sty/stz, bit, nop, wai, cli, sei, cld, sed, clv, wdm

    def _set_acc(self, s: State, lo, hi) -> State:
        """Écrit A selon sa largeur ; en 8 bits, l'octet haut est conservé."""
        if s.m == 1:
            return s._replace(al=lo)
        return s._replace(al=lo, ah=hi) if s.m == 0 else s._replace(al=None, ah=None)

    def _load(self, mn: str, mode: str, value: int, raw: bytes, s: State) -> State:
        flag = s.m if mn == "lda" else s.x
        lo = hi = None
        if mode in ("immM", "immX"):
            lo, hi = value & 0xFF, value >> 8
        elif flag is not None and mode in ("abs", "long", "absx", "absy", "longx"):  # lecture en ROM
            addr = value if mode.startswith("long") else None if s.db is None else s.db << 16 | value
            index = 0 if mode in ("abs", "long") else s.yr if mode == "absy" else s.xr
            if addr is not None and isinstance(index, int):
                data = self._fetch(addr + index & 0xFFFFFF, 2 - flag)
                if data is not None:
                    lo, hi = data[0], 0 if flag else data[1]
            elif addr is not None and self.bus.rom_offset(addr) is not None:
                lo, hi = RomByte(addr), 0 if flag else RomByte(addr + 1)
        if mn == "lda":
            return self._set_acc(s, lo, hi)
        return s._replace(**{"xr" if mn == "ldx" else "yr": join_word(lo, hi)})

    # --- exploitation des états finaux -----------------------------------------------------
    def accesses(self) -> list[Access]:
        """Accès mémoire directs (absolus, longs, page directe) relevés au point fixe."""
        merged: dict[tuple, Access] = {}
        for (func, pc, e, m, x), values in self.states.items():
            if pc not in self.sizes:
                continue
            s = State(e, m, x, *values)
            size = length(self.rom[self.bus.rom_offset(pc)], m, x)
            if size is None:
                continue
            raw = self._fetch(pc, size)
            acc = self._access(pc, raw, s)
            if acc is None:
                continue
            key = (pc, acc.addr)
            old = merged.get(key)
            if old is not None and old != acc:
                acc = acc._replace(value=tuple(map(_join, old.value, acc.value)), size=_join(old.size, acc.size))
            merged[key] = acc
        # Un même PC peut avoir une adresse connue dans un contexte et pas dans l'autre.
        known = {pc for pc, addr in merged if addr is not None}
        return sorted((a for (pc, addr), a in merged.items() if addr is not None or pc not in known),
                      key=lambda a: (a.pc, a.addr or 0))

    def _access(self, pc: int, raw: bytes, s: State) -> Optional[Access]:
        mn, mode = OPCODES[raw[0]]
        if mode not in ("abs", "absx", "absy", "long", "longx", "dp", "dpx", "dpy") or \
                mn in ("jsr", "jsl", "jmp", "jml"):
            return None
        value = int.from_bytes(raw[1:], "little")
        db_known = True
        index = None
        if mode.endswith("x"):
            index = s.xr
        elif mode.endswith("y"):
            index = s.yr
        indexed = mode[-1] in "xy"
        if mode.startswith("long"):
            addr = value
        elif mode.startswith("dp"):
            addr = None if s.dp is None else s.dp + value & 0xFFFF
            db_known = addr is not None
        else:
            db_known = s.db is not None
            addr = s.db << 16 | value if db_known else None
        if indexed and isinstance(index, int) and addr is not None:
            addr = addr + index & 0xFFFFFF
            indexed = False
        flag = s.x if mn in ("ldx", "ldy", "stx", "sty", "cpx", "cpy") else s.m
        written = (None, None)
        if mn == "stz":
            written = (0, 0)
        elif mn == "sta":
            written = (s.al, s.ah)
        elif mn in ("stx", "sty"):
            written = split_word(s.xr if mn == "stx" else s.yr)
        write = mn in STORES or mn in READ_MODIFY_WRITE
        return Access(pc, addr, value, None if flag is None else 2 - flag, write, mn not in STORES,
                      indexed, db_known, written)

    def width_conflicts(self) -> list[int]:
        return sorted(pc for pc, sizes in self.sizes.items() if len(sizes) > 1)

    def overlaps(self) -> list[tuple[int, int]]:
        """Instructions qui commencent au milieu d'une autre : signe probable d'une mauvaise piste."""
        found = []
        for pc, sizes in self.sizes.items():
            for i in range(1, max(sizes)):
                inner = pc & 0xFF0000 | (pc + i) & 0xFFFF
                if inner in self.sizes:
                    found.append((pc, inner))
        return sorted(found)
