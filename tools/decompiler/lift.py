"""Première version en C d'une routine du jeu, à relire et à nommer.

La routine est exécutée symboliquement, bloc par bloc : les registres disparaissent, les accès mémoire et les appels restent dans
l'ordre d'origine. Le résultat n'est jamais tenu pour bon : comme tout code de decomp/, il est comparé à l'original par
hd_check. Boucles, piles déséquilibrées et opérations rares sont refusées (`Unsupported`) et s'écrivent à la main.
"""
from __future__ import annotations

from dataclasses import dataclass, field
from typing import Optional

from disassembler.opcodes import OPCODES, length


class Unsupported(Exception):
    pass


# --- Valeurs symboliques

COMMUTATIVE = {"add", "and", "or", "xor"}


class Node:
    """Expression sur `w` bits. `op` : const, load, var, phi, call, zext, low, high, pair, add, sub, and, or, xor, shl, shr,
    select, et les conditions eq, ne, geu, ltu, neg, not, test."""
    __slots__ = ("op", "args", "w", "name", "forced", "uses", "kind")

    def __init__(self, op: str, args: tuple = (), w: int = 16, name: str = "", kind: str = ""):
        self.op, self.args, self.w, self.name, self.kind = op, args, w, name, kind
        self.forced = False
        self.uses = 0

    @property
    def value(self):
        return self.args[0] if self.op == "const" else None

    def __repr__(self):
        return f"<{self.op}{self.w} {self.name or self.args}>"


def const(v: int, w: int = 16) -> Node:
    return Node("const", (v & (1 << w) - 1,), w)


def same(a: Node, b: Node) -> bool:
    if a is b:
        return True
    if a is None or b is None or a.op != b.op or a.w != b.w or a.op in ("load", "phi", "call", "var") or len(a.args) != len(b.args):
        return False
    return all(same(x, y) if isinstance(x, Node) else x == y for x, y in zip(a.args, b.args))


def low(n: Node) -> Node:
    if n.w == 8:
        return n
    if n.op == "const":
        return const(n.value, 8)
    if n.op == "zext":
        return n.args[0]
    if n.op == "pair":
        return n.args[1]
    if n.op == "select":
        return Node("select", (n.args[0], low(n.args[1]), low(n.args[2])), 8)
    return Node("low", (n,), 8)


def high(n: Node) -> Node:
    if n.op == "const":
        return const(n.value >> 8, 8)
    if n.op == "zext":
        return const(0, 8)
    if n.op == "pair":
        return n.args[0]
    return Node("high", (n,), 8)


def pair(h: Node, l: Node) -> Node:
    if h.op == "const" and l.op == "const":
        return const(h.value << 8 | l.value)
    if h.op == "const" and h.value == 0:
        return Node("zext", (l,), 16)
    if h.op == "high" and l.op == "low" and h.args[0] is l.args[0]:
        return h.args[0]
    return Node("pair", (h, l), 16)


def binary(op: str, a: Node, b: Node) -> Node:
    w = a.w
    if op in COMMUTATIVE and a.op == "const" and b.op != "const":
        a, b = b, a
    if a.op == "const" and b.op == "const":
        x, y = a.value, b.value
        return const({"add": x + y, "sub": x - y, "and": x & y, "or": x | y, "xor": x ^ y, "shl": x << y, "shr": x >> y}[op], w)
    if b.op == "const":
        v, full = b.value, (1 << w) - 1
        if op in ("add", "sub", "or", "xor", "shl", "shr") and v == 0:
            return a
        if op == "and":
            if v == full:
                return a
            if v == 0:
                return const(0, w)
            if a.op == "pair" and v <= 0xFF:
                return binary("and", Node("zext", (a.args[1],), 16), b) if v != 0xFF else Node("zext", (a.args[1],), 16)
            if a.op == "zext" and v == 0xFF:
                return a
            if a.op == "and" and a.args[1].op == "const":
                return binary("and", a.args[0], const(a.args[1].value & v, w))
            if a.op == "shr" and a.args[0].op == "and" and a.args[0].args[1].op == "const" and not a.args[0].args[1].value >> a.args[1].value & v:
                return const(0, w)
        if op == "or" and v == full:
            return b
        if op in ("shl", "shr") and a.op == op:
            return binary(op, a.args[0], const(a.args[1].value + v, w))
        if op in ("add", "sub") and a.op in ("add", "sub") and a.args[1].op == "const":
            total = (a.args[1].value if a.op == "add" else -a.args[1].value) + (v if op == "add" else -v)
            total &= full
            return binary("add", a.args[0], const(total, w)) if total <= full >> 1 else binary("sub", a.args[0], const(-total, w))
        if op == "add" and v == 1 and a.op == "xor" and a.args[1].op == "const" and a.args[1].value == full:
            return negate(a.args[0])
        if op == "add" and v > full >> 1:
            return Node("sub", (a, const(-v, w)), w)
    if op == "sub" and same(a, b):
        return const(0, w)
    return Node(op, (a, b), w)


def negate(n: Node) -> Node:
    if n.op == "select":
        return Node("select", (n.args[0], negate(n.args[1]), negate(n.args[2])), n.w)
    if n.op == "sub":
        return binary("sub", n.args[1], n.args[0])
    return binary("sub", const(0, n.w), n)


def invert(c: Node) -> Node:
    swap = {"eq": "ne", "ne": "eq", "geu": "ltu", "ltu": "geu"}
    if c.op == "const":
        return const(not c.value, 1)
    if c.op in swap:
        return Node(swap[c.op], c.args, 1)
    if c.op == "not":
        return c.args[0]
    if c.op in ("both", "either"):
        return Node("either" if c.op == "both" else "both", tuple(invert(a) for a in c.args), 1)
    return Node("not", (c,), 1)


def is_zero(n: Node) -> Node:
    """Condition n == 0, réécrite sur la valeur utile."""
    if n.op == "const":
        return const(n.value == 0, 1)
    if n.op == "zext":
        return is_zero(n.args[0])
    if n.op == "sub":
        return compare("eq", n.args[0], n.args[1])
    if n.op == "xor" and n.args[1].op == "const":
        return compare("eq", n.args[0], n.args[1])
    if n.op == "select" and n.args[1].op == "const" and n.args[2].op == "const":
        a, b = n.args[1].value == 0, n.args[2].value == 0
        return const(a, 1) if a == b else n.args[0] if a else invert(n.args[0])
    if n.op == "and" and n.args[1].op == "const" or n.op in ("and", "or"):
        return Node("not", (Node("test", (n,), 1),), 1)
    return Node("eq", (n, const(0, n.w)), 1)


def compare(op: str, a: Node, b: Node) -> Node:
    if a.op == "const" and b.op == "const":
        return const({"eq": a.value == b.value, "ne": a.value != b.value, "geu": a.value >= b.value, "ltu": a.value < b.value}[op], 1)
    if a.op == "zext" and b.op == "const" and b.value <= 0xFF:
        return compare(op, a.args[0], const(b.value, 8))
    if op == "eq" and b.op == "const" and b.value == 0:
        return is_zero(a) if a.op not in ("sub",) else Node("eq", (a, b), 1)
    if op == "geu" and b.op == "const" and b.value == 0:
        return const(1, 1)
    if op == "eq" and a.op == "select" and b.op == "const" and a.args[1].op == a.args[2].op == "const":
        x, y = a.args[1].value == b.value, a.args[2].value == b.value
        return const(x, 1) if x == y else a.args[0] if x else invert(a.args[0])
    return Node(op, (a, b), 1)


def is_negative(n: Node) -> Node:
    if n.op == "const":
        return const(n.value >> n.w - 1, 1)
    if n.op == "zext":
        return const(0, 1)
    return Node("neg", (n,), 1)


# --- Instructions du C

@dataclass
class Stmt:
    op: str                         # decl, store, set, clear, call, if, switch, return, assign, tail
    args: tuple = ()
    body: list = field(default_factory=list)      # if : [alors, sinon] ; switch : [(valeurs, corps)]


@dataclass
class Callee:
    """Convention d'une routine déjà connue. `args` : x, y, a8, a16, c, dp:NN, owner, n:NN, k:NNNN et t:NNNNNN (constantes) ; `result` : c, y, a8, a16, z, slot, opponent."""
    name: str
    args: tuple = ("x",)
    result: str = ""
    y_lost: bool = False
    pure: bool = False
    dp_out: tuple = ()
    m8: bool = False                # rend A sur 8 bits, quelle que soit sa largeur à l'entrée
    y_owner: bool = False           # rend dans Y le combattant à qui appartient l'objet X
    lane: bool = False              # laisse dans A 0 pour le joueur 1 et $10 pour le joueur 2
    scratch: bool = True            # détruit les temporaires $00 à $1B


@dataclass
class Routine:
    address: int
    pointer: str = "fighter"        # nom de X à l'entrée
    result: str = ""                # c, y, a16 : rendu par la routine
    y_name: str = "left_in_y"
    a_name: str = ""
    m8: Optional[bool] = True       # largeur de A à l'entrée


SCRATCH = range(0x00, 0x1C)
EXIT = (-1, 0)


class Env:
    def __init__(self):
        self.a = Node("var", w=16, name="a_in")
        self.x = self.y = None
        self.c: Optional[Node] = None
        self.zero: Optional[Node] = None       # condition Z
        self.negative: Optional[Node] = None   # condition N
        self.stack: list = []
        self.dp: dict = {}
        self.killed: set = set()
        self.known: list = []                  # lectures encore valables : relire donne la même valeur

    def copy(self) -> "Env":
        e = Env.__new__(Env)
        e.a, e.x, e.y, e.c, e.zero, e.negative = self.a, self.x, self.y, self.c, self.zero, self.negative
        e.stack, e.dp, e.killed = list(self.stack), dict(self.dp), set(self.killed)
        e.known = list(self.known)
        return e


class Lifter:
    def __init__(self, rom: bytes, callees: dict, tables: dict | None = None, ends: tuple = (), tails: tuple = ()):
        """`tables` : fin des tables de sauts que la règle générale ne trouve pas ; `ends` : adresses où sauter revient à l'appelant ;
        `tails` : fins communes à plusieurs routines, écrites comme un appel."""
        self.rom, self.callees, self.tables, self.ends, self.tails = rom, callees, tables or {}, ends, tails
        self.unknown: set = set()

    def byte(self, address: int) -> int:
        return self.rom[(address >> 16 & 0x3F) * 0x8000 + (address & 0x7FFF)]

    def number(self, address: int, size: int) -> int:
        return sum(self.byte(address + i) << 8 * i for i in range(size))

    # -- Graphe

    def decode(self, at: int, m: int):
        opcode = self.byte(at)
        size = length(opcode, m, 0)
        mnemonic, mode = OPCODES[opcode]
        operand = self.number(at + 1, size - 1)
        return mnemonic, mode, operand, size

    def jump_table(self, at: int) -> tuple[int, list[int]]:
        """Table lue juste avant `jmp ($0064)` : `lda.l table,x`. Elle s'arrête à la première de ses cibles."""
        for back in range(at - 1, at - 24, -1):
            if self.byte(back) == 0xBF and self.byte(back + 4) in (0xFA, 0x85):
                table = self.number(back + 1, 3)
                if table >> 16 != at >> 16:
                    continue
                bank, targets, limit = at & 0xFF0000, [], self.tables.get(table, 1 << 24)
                while table + 2 * len(targets) < limit:
                    target = bank | self.number(table + 2 * len(targets), 2)
                    if not target & 0x8000:
                        break
                    targets.append(target)
                    if target > table:
                        limit = min(limit, target)
                return table, targets
        raise Unsupported(f"saut indirect en {at:06X}")

    def successors(self, node):
        return [EXIT if n[0] in self.ends else n for n in self.next_nodes(node)]

    def is_tail(self, node) -> bool:
        return node[0] in self.tails and node[0] != self.entry

    def next_nodes(self, node):
        at, m = node
        if self.is_tail(node):
            return [EXIT]
        mnemonic, mode, operand, size = self.decode(at, m)
        after = (at + size, m)
        if mnemonic in ("rtl", "rts"):
            return [EXIT]
        if mnemonic == "rep":
            return [(at + size, 0 if operand & 0x20 else m)]
        if mnemonic == "sep":
            return [(at + size, 1 if operand & 0x20 else m)]
        if mnemonic == "plp":
            level = self.saved_m.get(at)
            return [(at + size, m if level is None else level)]
        if mode in ("rel8", "rel16"):
            offset = operand - (1 << 8 * (size - 1)) if operand >> 8 * (size - 1) - 1 else operand
            target = (at + size + offset, m)
            return [target] if mnemonic in ("bra", "brl") else [target, after]
        if mnemonic in ("jmp", "jml"):
            if mode == "iabs":
                return [(t, m) for t in self.jump_table(at)[1]]
            target = operand if mode == "long" else at & 0xFF0000 | operand
            if target in self.callees and target != self.entry:
                return [EXIT]
            return [(target, m)]
        if mnemonic in ("jsl", "jsr") and mode != "iabsx":
            callee = self.callees.get(operand if mode == "long" else at & 0xFF0000 | operand)
            if callee is not None and callee.m8:
                return [(at + size, 1)]
        return [after]

    def graph(self, start):
        """Graphe, post-dominateurs immédiats, refus des boucles."""
        nodes, order, state = {}, [], {}
        stack = [(start, iter(()))]
        nodes[start] = self.successors(start)
        state[start] = 1
        stack = [(start, iter(nodes[start]))]
        while stack:
            node, it = stack[-1]
            for nxt in it:
                if nxt == EXIT:
                    continue
                if state.get(nxt) == 1:
                    raise Unsupported(f"boucle vers {nxt[0]:06X}")
                if nxt not in state:
                    if len(nodes) > 3000:
                        raise Unsupported("trop grand")
                    nodes[nxt] = self.successors(nxt)
                    state[nxt] = 1
                    stack.append((nxt, iter(nodes[nxt])))
                    break
            else:
                state[node] = 2
                order.append(node)
                stack.pop()
        depth, parent = {EXIT: 0}, {EXIT: EXIT}

        def meet(a, b):
            while a != b:
                if depth[a] < depth[b]:
                    a, b = b, a
                a = parent[a]
            return a
        for node in order:                          # ordre postfixe : successeurs déjà faits
            join = None
            for nxt in nodes[node]:
                join = nxt if join is None else meet(join, nxt)
            parent[node] = join
            depth[node] = depth[join] + 1
        self.nodes, self.parent, self.rank = nodes, parent, {n: i for i, n in enumerate(order)}
        self.reached: dict = {}
        self.tail: set = {EXIT}                     # fins banales : remise en état des registres, puis retour
        for node in order:
            if not self.is_tail(node) and len(nodes[node]) == 1 and nodes[node][0] in self.tail and self.decode(*node)[0] in (
                    "rtl", "rts", "plp", "sep", "rep", "bra", "brl", "plx", "ply"):
                self.tail.add(node)
            self.reached[node] = {node}.union(*(self.reached.get(n, set()) for n in nodes[node]))
        live = {EXIT: set({"c": "c", "y": "y", "a16": "ab"}.get(self.routine.result, ""))}
        for node in order:
            after = set().union(*(live[n] for n in nodes[node]))
            uses, defs = self.register_use(node)
            live[node] = after - defs | uses
        self.live = live

    def register_use(self, node) -> tuple[set, set]:
        """Registres lus puis écrits : a et b (octets bas et haut de A), x, y, c (retenue), f (drapeaux Z et N)."""
        at, m = node
        if self.is_tail(node):
            return {"x"}, set()
        mnemonic, mode, operand, size = self.decode(at, m)
        a = set("a") if m else set("ab")
        index = {"x": {"x"}, "y": {"y"}}.get(mode[-1], set()) if mode not in ("immX",) else set()
        table = {
            "lda": (set(), a | {"f"}), "ldx": (set(), {"x", "f"}), "ldy": (set(), {"y", "f"}), "sta": (a, set()), "stx": ({"x"}, set()),
            "sty": ({"y"}, set()), "and": (a, {"f"}), "ora": (a, {"f"}), "eor": (a, {"f"}), "adc": (a | {"c"}, {"c", "f"}),
            "sbc": (a | {"c"}, {"c", "f"}), "cmp": (a, {"c", "f"}), "cpx": ({"x"}, {"c", "f"}), "cpy": ({"y"}, {"c", "f"}),
            "bit": (a | ({"f"} if mode == "immM" else set()), {"f"}), "clc": (set(), {"c"}), "sec": (set(), {"c"}), "tsb": (a, {"f"}), "trb": (a, {"f"}),
            "tax": ({"a", "b"}, {"x", "f"}), "tay": ({"a", "b"}, {"y", "f"}), "txa": ({"x"}, a | {"f"}), "tya": ({"y"}, a | {"f"}),
            "txy": ({"x"}, {"y", "f"}), "tyx": ({"y"}, {"x", "f"}), "tdc": (set(), {"a", "b", "f"}), "xba": ({"a", "b"}, {"a", "b", "f"}),
            "inx": ({"x"}, {"f"}), "dex": ({"x"}, {"f"}), "iny": ({"y"}, {"f"}), "dey": ({"y"}, {"f"}), "phx": ({"x"}, set()), "phy": ({"y"}, set()),
            "pha": (a, set()), "plx": (set(), {"x", "f"}), "ply": (set(), {"y", "f"}), "pla": (set(), a | {"f"}), "stz": (set(), set()),
            "bcc": ({"c"}, set()), "bcs": ({"c"}, set()), "php": ({"c", "f"}, set()), "plp": (set(), {"c", "f"}),
        }
        if mnemonic in ("inc", "dec", "asl", "lsr"):
            accumulator = a if mode in ("acc", "imp") else set()
            uses, defs = accumulator, {"f"} | ({"c"} if mnemonic in ("asl", "lsr") else set())
        elif mnemonic in ("beq", "bne", "bmi", "bpl"):
            uses, defs = {"f"}, set()
        elif mnemonic in ("jsl", "jsr", "jml", "jmp"):
            target = operand if mode == "long" else at & 0xFF0000 | operand
            callee = self.callees.get(target)
            if mode == "iabs" or mnemonic in ("jml", "jmp") and (callee is None or target == self.entry):
                uses, defs = set(), set()
            elif callee is None:
                uses, defs = {"x"}, {"y", "f", "c"}
            else:
                known = {"x": {"x"}, "y": {"y"}, "a8": {"a"}, "a16": {"a", "b"}, "c": {"c"}}
                uses = set().union(*(known.get(p, set()) for p in callee.args)) if callee.args else set()
                if callee.result in ("opponent", "beam"):
                    uses = {"x"}
                defs = {"f", "c"} | {"c": {"c"}, "y": {"y"}, "slot": {"y", "c"}, "found": {"y", "c"}, "opponent": {"y"}, "beam": {"y"}, "to_opponent": {"y"}, "to_beam": {"y"}, "owner": {"y"},
                                     "a8": {"a"}, "a16": {"a", "b"}}.get(callee.result, set())
                if callee.y_lost or callee.y_owner:
                    defs = defs | {"y"}
        else:
            uses, defs = table.get(mnemonic, (set(), set()))
        return uses | index, defs

    # -- Exécution symbolique

    def lift(self, routine: Routine) -> list[Stmt]:
        self.entry, self.routine = routine.address, routine
        self.saved_m = {}
        self.temporaries = 0
        self.executed: list = []
        env = Env()
        env.x = Node("var", w=16, name=routine.pointer, kind=routine.pointer)
        env.y = Node("var", w=16, name=routine.y_name)
        if routine.a_name:
            env.a = Node("var", w=16, name=routine.a_name)
        self.y_entry, self.reads_y = env.y, False
        start = (routine.address, 1 if routine.m8 else 0)
        self.find_saved_widths(start)
        self.graph(start)
        out: list[Stmt] = []
        self.run(start, env, out, None)
        return out

    def find_saved_widths(self, start):
        """Largeur de A rétablie par chaque PLP de la routine : celle du PHP de même niveau."""
        seen, todo = set(), [(start, ())]
        while todo:
            node, saved = todo.pop()
            if node == EXIT or (node, saved) in seen:
                continue
            seen.add((node, saved))
            if len(seen) > 6000:
                raise Unsupported("trop grand")
            mnemonic = self.decode(*node)[0]
            if mnemonic == "php":
                saved = saved + (node[1],)
            elif mnemonic == "plp" and saved:
                self.saved_m[node[0]] = saved[-1]
                saved = saved[:-1]
            todo += [(n, saved) for n in self.successors(node)]

    def without(self, starts, removed) -> set:
        seen, todo = set(), [n for n in starts if n != removed]
        while todo:
            node = todo.pop()
            if node in seen or node == EXIT:
                continue
            seen.add(node)
            todo += [n for n in self.nodes[node] if n != removed]
        return seen

    def meeting(self, node, stop):
        """Point où les branches se rejoignent. Une branche peut aussi quitter la routine avant : `return`."""
        if self.parent[node] not in self.tail:
            return self.parent[node]
        arms = [n for n in self.nodes[node] if n != EXIT]
        seen: dict = {}
        for arm in set(arms):
            for n in self.reached[arm] - self.tail:
                seen[n] = seen.get(n, 0) + 1
        common = {n for n, count in seen.items() if count > 1}
        # Tout choix est juste : une branche qui évite ce point va jusqu'à la sortie. Le meilleur répète le moins de code.
        best, cost = stop, len(common)
        for n in sorted(common, key=lambda n: -self.rank[n]):
            avoiding = self.without(arms, n)
            repeated = len(avoiding & common) + (len(self.reached[stop]) if stop not in (n, EXIT) and stop in avoiding else 0)
            if repeated < cost:
                best, cost = n, repeated
        return best

    def run(self, node, env: Env, out: list, stop) -> bool:
        """Exécute jusqu'à `stop`. Rend vrai si la routine se termine avant."""
        while node != stop:
            if node == EXIT:
                return True
            self.executed.append(node[0])
            nexts = self.nodes[node]
            if len(nexts) == 1 and self.decode(*node)[1] != "iabs":
                self.step(node, env, out)
                node = nexts[0]
                continue
            join = self.meeting(node, stop)
            branches = []
            if self.decode(*node)[1] == "iabs":
                table, targets = self.jump_table(node[0])
                selector = self.selector(env, table)
                groups: dict = {}
                for i, t in enumerate(targets):
                    groups.setdefault((t, node[1]), []).append(i)
                for target, values in groups.items():
                    e, body = env.copy(), []
                    ended = self.run(target, e, body, join)
                    branches.append((e, body, ended))
                out.append(Stmt("switch", (self.use(env, selector),), [(v, b[1]) for v, b in zip(groups.values(), branches)]))
            else:
                condition = self.condition(node, env)
                if condition.op == "const":
                    node = nexts[0] if condition.value else nexts[1]
                    continue
                condition = self.use(env, condition)
                for target in nexts:
                    e, body = env.copy(), []
                    ended = self.run(target, e, body, join)
                    branches.append((e, body, ended))
                out.append(Stmt("if", (condition,), [branches[0][1], branches[1][1]]))
            if join == EXIT:
                return True
            alive = [b for b in branches if not b[2]]
            if not alive:
                return True
            for _, body, ended in branches:
                if ended and not self.routine.result:
                    body.append(Stmt("leave", ()))
            self.merge(env, alive, out, self.live[join])
            node = join
        return False

    def merge(self, env: Env, branches, out: list, live: set):
        envs = [b[0] for b in branches]
        statement = out[-1]
        simple = statement.op == "if" and len(branches) == 2 and not any(real(b[1]) for b in branches)
        killed = set().union(*(e.killed for e in envs))

        def join(values):
            first = values[0]
            if any(v is None for v in values):
                return None
            if all(same(first, v) for v in values):
                return first
            w = max(v.w for v in values)
            if simple:
                return beam_choice(statement.args[0], values) or Node("select", (statement.args[0], values[0], values[1]), w)
            self.temporaries += 1
            phi = Node("phi", (), w, name=f"v{self.temporaries}")
            out.insert(len(out) - 1, Stmt("declare", (phi,)))
            for e, v, body in zip(envs, values, [b[1] for b in branches]):
                body.append(Stmt("assign", (phi, self.use(e, v))))
            return phi
        if any(e.a is None for e in envs) or not live & {"a", "b"}:
            env.a = None if any(e.a is None for e in envs) else Node("var", w=16, name="a_lost")
        elif live >= {"a", "b"}:
            env.a = join([e.a for e in envs])
        elif "a" in live:
            env.a = pair(Node("var", w=8, name="a_lost"), join([low(e.a) for e in envs]))
        else:
            env.a = pair(join([high(e.a) for e in envs]), Node("var", w=8, name="a_lost"))
        env.x = join([e.x for e in envs]) if "x" in live or all(same(envs[0].x, e.x) for e in envs) else None
        env.y = join([e.y for e in envs]) if "y" in live or all(e.y is envs[0].y for e in envs) else None
        if "c" not in live:
            for e in envs:
                e.c = None
        if "f" not in live:
            for e in envs:
                e.zero = e.negative = None
        env.c, env.zero, env.negative = (None if any(x is None for x in v) else v[0] if all(same(v[0], x) for x in v) else
                                         Node("select", (statement.args[0], *v), 1) if simple else None
                                         for v in ([e.c for e in envs], [e.zero for e in envs], [e.negative for e in envs]))
        if env.c is None and not any(e.c is None for e in envs):
            env.c = join([e.c for e in envs])
        if len({len(e.stack) for e in envs}) != 1:
            raise Unsupported("pile différente selon la branche")
        env.stack = [join(list(v)) if not isinstance(v[0], tuple) else v[0] for v in zip(*(e.stack for e in envs))]
        env.dp = {k: join([e.dp[k] for e in envs]) for k in envs[0].dp if all(k in e.dp for e in envs)}
        env.killed = killed
        env.known = [n for n in env.known if id(n) not in killed]

    def selector(self, env: Env, table: int) -> Node:
        target = env.dp.get(0x64)
        if target is None or target.op != "load":
            raise Unsupported("table de sauts non reconnue")
        index = target.args[0]
        if index.op == "add":
            index = index.args[0]
        if index.op == "shl" and index.args[1].value == 1:
            return index.args[0].args[0] if index.args[0].op == "zext" else index.args[0]
        raise Unsupported("indice de table de sauts")

    # -- Mémoire

    def use(self, env: Env, n: Node) -> Node:
        """À appeler quand une valeur entre dans une instruction : fixe les lectures devenues périmées."""
        seen = set()

        def walk(x):
            if not isinstance(x, Node) or id(x) in seen:
                return
            seen.add(id(x))
            if x.op in ("load", "call") and id(x) in env.killed:
                x.forced = True
            for a in x.args:
                walk(a)
        walk(n)
        return n

    def kill(self, env: Env, address: Optional[Node] = None, size: int = 2):
        for n in self.loads:
            if id(n) in env.killed:
                continue
            if address is not None and n.op == "load" and not may_alias(n.args[0], n.w // 8, address, size):
                continue
            if n.op == "load" and is_rom(n.args[0]):
                continue
            env.killed.add(id(n))

    loads: list = []

    def load(self, env: Env, address: Node, w: int, out: list) -> Node:
        if address.op == "const" and address.value in SCRATCH or address.op == "const" and address.value in (0x64, 0x65):
            known = env.dp.get(address.value)
            if known is not None:
                if known.w == w:
                    return known
                if known.w == 16 and w == 8:
                    return low(known)
            if known is None and address.value - 1 in env.dp and env.dp[address.value - 1].w == 16 and w == 8:
                return high(env.dp[address.value - 1])
            if known is not None and known.w == 8 and w == 16 and address.value + 1 in env.dp:
                return pair(env.dp[address.value + 1], known)
        for old in env.known:
            if old.w == w and id(old) not in env.killed and same_place(old.args[0], address):
                return old
        n = Node("load", (self.use(env, address),), w)
        env.known.append(n)
        self.loads.append(n)
        out.append(Stmt("decl", (n,)))
        return n

    def store(self, env: Env, address: Node, value: Node, out: list):
        if address.op == "const" and (address.value in SCRATCH or address.value in (0x64, 0x65)):
            env.dp.pop(address.value - 1, None) if address.value - 1 in env.dp and env.dp[address.value - 1].w == 16 else None
            if value.w == 16:
                env.dp.pop(address.value + 1, None)
            env.dp[address.value] = value
            return
        out.append(Stmt("store", (self.use(env, address), self.use(env, value), value.w)))
        self.kill(env, address, value.w // 8)

    def effective(self, env: Env, mode: str, operand: int) -> Node:
        if mode == "dp":
            return const(operand, 24)
        if (env.x if mode in ("dpx", "absx", "longx") else env.y if mode in ("dpy", "absy") else 0) is None:
            raise Unsupported(f"index inconnu en {self.at:06X}")
        if mode == "dpx":
            return binary("add", env.x, const(operand))
        if mode == "dpy":
            return binary("add", env.y, const(operand))
        if mode in ("abs", "long"):
            return const(operand, 24)
        if mode in ("absx", "absy", "longx"):
            index = env.y if mode == "absy" else env.x
            if index is None:
                raise Unsupported(f"index inconnu en {self.at:06X}")
            if index.op == "const":
                return const(operand + index.value, 24)
            return binary("add", index, const(operand)) if operand < 0x100 and mode != "longx" else Node("add", (index, const(operand, 24)), 24)
        raise Unsupported(f"adressage {mode}")

    def accumulator(self, env: Env, m: int) -> Node:
        if env.a is None:
            raise Unsupported("A inconnu")
        return low(env.a) if m else env.a

    def set_accumulator(self, env: Env, m: int, value: Node):
        if m:
            top = high(env.a) if env.a is not None else Node("var", w=8, name="a_high")
            env.a = pair(top, value)
        else:
            env.a = value

    def set_zn(self, env: Env, value: Node):
        env.zero, env.negative = is_zero(value), is_negative(value)

    def step(self, node, env: Env, out: list):
        at, m = node
        if self.is_tail(node):
            self.call(env, at, m, out, at)
            return
        mnemonic, mode, operand, size = self.decode(at, m)
        w = 8 if m else 16
        self.at = at

        def data(width=w):
            if mode in ("immM", "immX"):
                return const(operand, 8 * (size - 1))
            if mode in ("idp", "idpy", "idpx", "ildp", "ildpy", "sr", "isry"):
                raise Unsupported(f"adressage {mode} en {at:06X}")
            return self.load(env, self.effective(env, mode, operand), width, out)
        if mnemonic in ("rep", "sep"):
            if operand & 1:
                env.c = const(mnemonic == "sep", 1)
        elif mnemonic in ("nop", "bra", "brl"):
            pass
        elif mnemonic == "clc":
            env.c = const(0, 1)
        elif mnemonic == "sec":
            env.c = const(1, 1)
        elif mnemonic == "lda":
            value = data()
            self.set_accumulator(env, m, value)
            self.set_zn(env, value)
        elif mnemonic in ("ldx", "ldy"):
            value = data(16)
            setattr(env, mnemonic[2], value)
            self.set_zn(env, value)
        elif mnemonic == "sta":
            self.store(env, self.effective(env, mode, operand), self.accumulator(env, m), out)
        elif mnemonic in ("stx", "sty"):
            value = env.x if mnemonic == "stx" else env.y
            self.store(env, self.effective(env, mode, operand), value, out)
        elif mnemonic == "stz":
            self.store(env, self.effective(env, mode, operand), const(0, w), out)
        elif mnemonic in ("and", "ora", "eor"):
            value = binary({"and": "and", "ora": "or", "eor": "xor"}[mnemonic], self.accumulator(env, m), data())
            self.set_accumulator(env, m, value)
            self.set_zn(env, value)
        elif mnemonic in ("adc", "sbc"):
            a, b = self.accumulator(env, m), data()
            if env.c is None:
                raise Unsupported(f"retenue inconnue en {at:06X}")
            if mnemonic == "adc":
                value = binary("add", a, b)
                if env.c.op != "const":
                    value = Node("addc", (value, env.c), w)
                elif env.c.value:
                    value = binary("add", value, const(1, w))
                env.c = Node("over", (a, b, env.c), 1)
            else:
                value = binary("sub", a, b)
                if env.c.op != "const":
                    value = Node("subc", (value, env.c), w)
                    env.c = None
                elif not env.c.value:
                    value = binary("sub", value, const(1, w))
                    env.c = None
                else:
                    env.c = compare("geu", a, b)
            self.set_accumulator(env, m, value)
            env.zero, env.negative = Node("eq", (value, const(0, w)), 1) if value.op != "const" else const(value.value == 0, 1), is_negative(value)
        elif mnemonic in ("cmp", "cpx", "cpy"):
            a = self.accumulator(env, m) if mnemonic == "cmp" else env.x if mnemonic == "cpx" else env.y
            b = data(a.w)
            env.zero, env.c = compare("eq", a, b), compare("geu", a, b)
            env.negative = Node("neg", (Node("sub", (a, b), a.w),), 1)
        elif mnemonic == "bit":
            a, b = self.accumulator(env, m), data()
            env.zero = is_zero(binary("and", a, b)) if a.op != "const" else is_zero(binary("and", b, a))
            if mode != "immM":
                env.negative = is_negative(b)
        elif mnemonic in ("inc", "dec", "asl", "lsr") and mode in ("acc", "imp"):
            a = self.accumulator(env, m)
            value = self.modify(env, mnemonic, a)
            self.set_accumulator(env, m, value)
            self.set_zn_exact(env, value)
        elif mnemonic in ("inc", "dec", "asl", "lsr"):
            address = self.effective(env, mode, operand)
            value = self.modify(env, mnemonic, self.load(env, address, w, out))
            self.store(env, address, value, out)
            again = self.load(env, address, w, out)
            self.set_zn_exact(env, again)
        elif mnemonic in ("tsb", "trb"):
            address = self.effective(env, mode, operand)
            old, a = self.load(env, address, w, out), self.accumulator(env, m)
            env.zero = is_zero(binary("and", old, a))
            if mnemonic == "tsb":
                self.store(env, address, binary("or", old, a), out)
            else:
                mask = const(~a.value, w) if a.op == "const" else Node("xor", (a, const(-1, w)), w)
                self.store(env, address, binary("and", old, mask), out)
        elif mnemonic in ("inx", "iny", "dex", "dey"):
            r = mnemonic[2]
            value = binary("add" if mnemonic[0] == "i" else "sub", getattr(env, r), const(1))
            setattr(env, r, value)
            self.set_zn_exact(env, value)
        elif mnemonic in ("tax", "tay"):
            setattr(env, mnemonic[2], env.a)
            self.set_zn(env, env.a) if env.a is not None else None
        elif mnemonic in ("txa", "tya"):
            source = env.x if mnemonic == "txa" else env.y
            self.set_accumulator(env, m, low(source) if m else source)
            self.set_zn(env, low(source) if m else source)
        elif mnemonic == "txy":
            env.y = env.x
        elif mnemonic == "tyx":
            env.x = env.y
        elif mnemonic == "tdc":
            env.a = const(0)
            env.zero, env.negative = const(1, 1), const(0, 1)
        elif mnemonic == "xba":
            env.a = pair(low(env.a), high(env.a))
            self.set_zn(env, low(env.a))
        elif mnemonic == "php":
            env.stack.append(("p", m, env.c, env.zero, env.negative))
        elif mnemonic == "plp":
            if env.stack:
                saved = env.stack.pop()
                if not isinstance(saved, tuple) or saved[0] != "p":
                    raise Unsupported(f"PLP sans PHP en {at:06X}")
                _, _, env.c, env.zero, env.negative = saved
        elif mnemonic in ("phx", "phy", "pha"):
            value = env.x if mnemonic == "phx" else env.y if mnemonic == "phy" else self.accumulator(env, m)
            env.stack.append(value)
        elif mnemonic in ("plx", "ply", "pla"):
            if not env.stack or isinstance(env.stack[-1], tuple):
                raise Unsupported(f"pile en {at:06X}")
            value = env.stack.pop()
            if mnemonic == "pla":
                if value.w != w:
                    raise Unsupported(f"largeur de PLA en {at:06X}")
                self.set_accumulator(env, m, value)
            else:
                setattr(env, mnemonic[2], value)
            self.set_zn(env, value)
        elif mnemonic in ("jsl", "jsr"):
            self.call(env, operand if mode == "long" else at & 0xFF0000 | operand, m, out, at)
        elif mnemonic in ("jmp", "jml"):
            target = operand if mode == "long" else at & 0xFF0000 | operand
            if target in self.callees and target != self.entry:
                self.call(env, target, m, out, at)
        elif mnemonic in ("rtl", "rts"):
            self.finish(env, out)
        else:
            raise Unsupported(f"{mnemonic} en {at:06X}")

    def set_zn_exact(self, env, value):
        env.zero = is_zero(value) if value.op in ("load", "const") else Node("eq", (value, const(0, value.w)), 1)
        env.negative = is_negative(value)

    def modify(self, env, mnemonic, a):
        one = const(1, a.w)
        if mnemonic == "inc":
            return binary("add", a, one)
        if mnemonic == "dec":
            return binary("sub", a, one)
        if mnemonic == "asl":
            env.c = is_negative(a)
            return binary("shl", a, one)
        lost = binary("and", a, one)
        env.c = const(lost.value, 1) if lost.op == "const" else Node("test", (lost,), 1)
        return binary("shr", a, one)

    def finish(self, env: Env, out: list):
        if env.stack:
            raise Unsupported("pile non vide à la sortie")
        if env.y is not self.y_entry:
            self.y_lost = True
        result = self.routine.result
        if result == "c":
            out.append(Stmt("return", (self.use(env, env.c),)))
        elif result == "y":
            out.append(Stmt("return", (self.use(env, env.y),)))
        elif result == "a16":
            out.append(Stmt("return", (self.use(env, env.a),)))

    y_lost = False

    def call(self, env: Env, target: int, m: int, out: list, at: int):
        callee = self.callees.get(target)
        if callee is None:
            self.unknown.add(target)
            callee = Callee(f"sub_{target:06X}", y_lost=True)
        if callee.result == "opponent":
            env.y = opponent(env.x)
            return
        if callee.result == "beam":
            env.y = Node("beam", (env.x,), 16)
            return
        args = []
        for a in callee.args:
            if a == "x":
                args.append(env.x)
            elif a == "y":
                args.append(env.y)
            elif a in ("a8", "a16"):
                if env.a is None:
                    raise Unsupported(f"A inconnu en {at:06X}")
                args.append(low(env.a) if a == "a8" else env.a)
            elif a == "c":
                if env.c is None:
                    raise Unsupported(f"retenue inconnue en {at:06X}")
                args.append(env.c)
            elif a == "dp24":
                low16, bank = env.dp.get(0), env.dp.get(2)
                if low16 is None or bank is None or bank.op != "const":
                    raise Unsupported(f"adresse longue inconnue en {at:06X}")
                args.append(long_address(low16, bank.value & 0xFF, at))
            elif a == "owner":
                args.append(Node("call", (env.x,), 16, name="object_owner", kind="fighter"))
            elif a.startswith("n:"):
                args.append(const(int(a[2:], 16), 8))
            elif a.startswith("t:"):
                args.append(const(int(a[2:], 16), 24))
            elif a.startswith("k:"):
                args.append(const(int(a[2:], 16)))
            elif a.startswith("dp:"):
                k = int(a[3:], 16)
                if k not in env.dp:
                    raise Unsupported(f"argument ${k:02X} inconnu en {at:06X}")
                args.append(env.dp[k])
        if any(a is None for a in args):
            raise Unsupported(f"X ou Y inconnu en {at:06X}")
        args = tuple(self.use(env, a) for a in args)
        n = Node("call", args, {"c": 1, "z": 1, "a8": 8}.get(callee.result, 16), name=callee.name)
        if callee.name.startswith(("object", "shot")):
            n.kind = "object"
        if not callee.pure:
            self.kill(env)
        self.loads.append(n)
        if not callee.dp_out:
            out.append(Stmt("call", (n,)))
        env.zero = env.negative = None
        if callee.result == "c":
            env.c = n
        elif callee.result == "z":
            env.zero = n
        elif callee.result == "y":
            env.y = n
        elif callee.result == "slot":
            env.y, env.c = n, Node("not", (n,), 1)
        elif callee.result == "found":
            env.y, env.c = n, Node("ne", (n, const(0)), 1)
        elif callee.result == "to_opponent":
            env.y = opponent(env.x)
        elif callee.result == "owner":
            n.kind, env.y = "fighter", n
        elif callee.result == "to_beam":
            env.y = Node("beam", (env.x,), 16)
        elif callee.result in ("a8", "a16"):
            env.a = Node("zext", (n,), 16) if callee.result == "a8" else n
        if callee.y_owner:
            env.y = Node("call", (env.x,), 16, name="object_owner", kind="fighter")
            self.loads.append(env.y)
        if callee.y_lost and callee.result not in ("y", "slot", "found"):
            env.y = None
        if callee.lane:
            env.a = Node("select", (Node("eq", (env.x, const(0x3100)), 1), const(0), const(0x10)), 16)
        if callee.scratch:
            for k in [k for k in env.dp if k in SCRATCH]:
                del env.dp[k]
        for k, name in callee.dp_out:
            env.dp[k] = Node("call", args, 16, name=name)
            self.loads.append(env.dp[k])
            out.append(Stmt("call", (env.dp[k],)))

    def condition(self, node, env: Env) -> Node:
        at, m = node
        mnemonic = self.decode(at, m)[0]
        flag = {"beq": env.zero, "bne": env.zero, "bcs": env.c, "bcc": env.c, "bmi": env.negative, "bpl": env.negative}.get(mnemonic)
        if flag is None:
            raise Unsupported(f"drapeau inconnu pour {mnemonic} en {at:06X}")
        return flag if mnemonic in ("beq", "bcs", "bmi") else invert(flag)


def opponent(x: Node) -> Node:
    return x.args[0] if x.op == "opponent" else Node("opponent", (x,), 16)


def split(address: Node):
    if address.op == "const":
        return None, address.value
    if address.op == "add" and address.args[1].op == "const":
        return address.args[0], address.args[1].value
    return address, 0


def long_address(low16: Node, bank: int, at: int) -> Node:
    if low16.op == "const":
        return const(low16.value | bank << 16, 24)
    if low16.op == "select":
        return Node("select", (low16.args[0], *(long_address(a, bank, at) for a in low16.args[1:])), 24)
    raise Unsupported(f"adresse longue inconnue en {at:06X}")


def beam_choice(condition: Node, values) -> Optional[Node]:
    """`fighter == PLAYER_1 ? $30BA : $30CA`, et son contraire."""
    if condition.op in ("eq", "ne") and condition.args[0].kind == "fighter" and condition.args[1].value == 0x3100:
        first, second = values if condition.op == "eq" else values[::-1]
        if first.value == 0x30BA and second.value == 0x30CA:
            return Node("beam", (condition.args[0],), 16)
    return None


def same_place(a: Node, b: Node) -> bool:
    (base_a, off_a), (base_b, off_b) = split(a), split(b)
    return off_a == off_b and (base_a is base_b or base_a is not None and base_b is not None and same(base_a, base_b))


def is_rom(address: Node) -> bool:
    return split(address)[1] >= 0x8000


FIGHTER_BASES = {"fighter", "other"}


def may_alias(a: Node, size_a: int, b: Node, size_b: int) -> bool:
    (base_a, off_a), (base_b, off_b) = split(a), split(b)
    if base_a is not None and base_b is not None and same(base_a, base_b) or base_a is None and base_b is None:
        return off_a < off_b + size_b and off_b < off_a + size_a
    # combattant et adversaire sont deux structures distinctes ; une adresse fixe hors de $3100-$32FF aussi
    kinds = {k(base_a), k(base_b)}
    if kinds == {"fighter", "opponent"}:
        return False
    for base, off in ((base_a, off_a), (base_b, off_b)):
        if base is None and not 0x3100 <= off < 0x33A0 and kinds <= {"fighter", "opponent", "object", "beam", "none"}:
            return False
    if "beam" in kinds and kinds & {"fighter", "opponent", "object"}:
        return False
    return True


def k(base: Optional[Node]) -> str:
    if base is None:
        return "none"
    if base.op == "opponent":
        return "opponent"
    if base.op == "beam":
        return "beam"
    return base.kind or "?"


def real(body: list) -> bool:
    return any(s.op not in ("decl", "declare") for s in body)
