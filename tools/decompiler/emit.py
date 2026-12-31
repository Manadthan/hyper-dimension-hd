"""Écrit en C les instructions produites par lift.py, avec les noms d'adresses de decomp/memory/game.h."""
from __future__ import annotations

import re
from pathlib import Path

from .lift import Node, Stmt, const, high, invert, low, pair, same, split

FIELD_NAMES = {0x44: "time", 0x46: "phase", 0x4A: "step", 0x20: "x", 0x23: "y", 0x12: "facing", 0x60: "ki", 0x40: "state", 0xEC: "held", 0x7C: "speed_x", 0x7E: "speed_y", 0x00: "character"}
BEAM_NAMES = {2: "left", 4: "top", 6: "right", 8: "top2", 0x0A: "size"}
GLOBAL_NAMES = {0x0552: "flight", 0x74: "frame", 0x37: "fight_step", 0x0571: "camera_x", 0x0574: "camera_y"}
SIGNED_FIELDS = {0x7C, 0x7D, 0x7E, 0x7F, 0x88, 0x8A}
BEAM_FIELDS = {2: "BM_X", 4: "BM_Y", 6: "BM_X2", 8: "BM_Y2", 0x0A: "BM_SIZE"}
WORDS = {0x02, 0x06, 0x0A, 0x0C, 0x0E, 0x10, 0x17, 0x20, 0x23, 0x33, 0x44, 0x46, 0x4A, 0x60, 0x62, 0x64, 0x68, 0x7C, 0x7E, 0x88, 0x8A, 0xE8, 0xEA, 0xEC, 0xEE}
CALL_NAMES = {"object_owner": "owner", "object_target": "target"}      # fonctions de la seule adresse de l'objet
SPEED_OBJECT = {0x0C, 0x0D, 0x0E, 0x0F}


def names(game_h: Path) -> dict[str, dict[int, str]]:
    out: dict = {"FT_": {}, "OB_": {}, "G_": {}, "I_": {}}
    for name, value in re.findall(r"\b((?:FT|OB|G|I)_\w+) = (0x[0-9A-Fa-f]+)", game_h.read_text()):
        for prefix, table in out.items():
            if name.startswith(prefix):
                table.setdefault(int(value, 16), name)
    return out


class Emitter:
    def __init__(self, tables: dict[str, dict[int, str]], callees: dict):
        self.tables, self.callees = tables, callees

    # -- Simplifications

    def simplify(self, body: list[Stmt]) -> list[Stmt]:
        out: list[Stmt] = []
        for s in body:
            if s.op == "if":
                yes, no = self.simplify(s.body[0]), self.simplify(s.body[1])
                tail: list[Stmt] = []
                while True:                        # fin commune aux deux branches
                    a, b = last_real(yes), last_real(no)
                    if a is None or b is None or not equal(yes[a], no[b]) or uses_local(yes[a], yes[:a]) or uses_local(no[b], no[:b]):
                        break
                    tail.insert(0, yes[a])
                    yes, no = yes[:a], no[:b]
                condition = s.args[0]
                a, b = [[x for x in arm if x.op not in ("decl", "declare")] for arm in (yes, no)]
                if len(a) == len(b) == 1 and a[0].op == b[0].op == "store" and a[0].args[2] == b[0].args[2] and same_address(a[0].args[0], b[0].args[0]):
                    joined = self.forward(a[0].args[0], Node("select", (condition, a[0].args[1], b[0].args[1]), 16), a[0].args[2])
                    if joined:
                        out += decls(yes) + decls(no) + [joined] + tail
                        continue
                if last_real(yes) is None and last_real(no) is None:
                    out += tail
                    continue
                either = self.same_for_both(condition, yes, no)
                if either is not None:
                    out += either + tail
                    continue
                if last_real(yes) is None or condition.op == "ne" and last_real(no) is not None:
                    condition, yes, no = invert(condition), no, yes
                # Une condition calculée par un appel passe devant le `if` : elle y sera écrite, après la première.
                for arm in (yes, no):
                    if only_if(arm) is not None:
                        hoisted = [x for x in arm if x.op == "call"]
                        inner = only_if(arm)
                        other = no if arm is yes else yes
                        if hoisted and (equal_bodies(inner.body[0], other) or equal_bodies(inner.body[1], other)):
                            out += hoisted
                            arm[:] = [x for x in arm if x.op != "call"]
                # if (a) { if (b) X else Y } else Y
                inner = only_if(yes)
                if inner is not None and equal_bodies(inner.body[1], no):
                    condition, yes = Node("both", (condition, inner.args[0]), 1), decls(yes) + inner.body[0]
                elif inner is not None and equal_bodies(inner.body[0], no) and last_real(no) is not None:
                    condition, yes = Node("both", (condition, invert(inner.args[0])), 1), decls(yes) + inner.body[1]
                inner = only_if(no)
                if inner is not None and equal_bodies(inner.body[0], yes):
                    condition, no = Node("either", (condition, inner.args[0]), 1), decls(no) + inner.body[1]
                elif inner is not None and equal_bodies(inner.body[1], yes):
                    condition, no = Node("either", (condition, invert(inner.args[0])), 1), decls(no) + inner.body[0]
                out.append(Stmt("if", (condition,), [yes, no]))
                out += tail
            elif s.op == "switch":
                cases = [(v, self.simplify(b)) for v, b in s.body]
                out.append(Stmt("switch", s.args, [(v, b) for v, b in cases if last_real(b) is not None]))
            else:
                out.append(self.idiom(s))
        return self.fragments(self.push_stores(out))

    def push_stores(self, body: list[Stmt]) -> list[Stmt]:
        """Une valeur choisie par des branches puis employée une fois est employée dans chaque branche."""
        out = list(body)
        for i in range(len(out) - 1, 0, -1):
            s = out[i]
            if s.op == "store" and s.args[1].op == "phi" or s.op == "assign" and isinstance(s.args[1], Node) and s.args[1].op == "phi":
                q = s.args[1]
            else:
                continue
            j = next((k for k in range(i - 1, -1, -1) if out[k].op not in ("decl", "declare")), None)
            if j is None or out[j].op not in ("if", "switch") or not any(x.op == "declare" and x.args[0] is q for x in out[:j]):
                continue
            if s.op == "store" and (contains(s.args[0], q) or any(mentions(x, q) for x in out[i + 1:])):
                continue

            def replace(stmts):
                result = []
                for x in stmts:
                    if x.op == "assign" and x.args[0] is q:
                        x = self.idiom(Stmt("store", (s.args[0], x.args[1], s.args[2]))) if s.op == "store" else Stmt("assign", (s.args[0], x.args[1]))
                    elif x.op == "if":
                        x = Stmt("if", x.args, [replace(b) for b in x.body])
                    elif x.op == "switch":
                        x = Stmt("switch", x.args, [(v, replace(b)) for v, b in x.body])
                    result.append(x)
                return result
            out[j] = replace([out[j]])[0]
            out = [x for x in out if x is not s and not (x.op == "declare" and x.args[0] is q)]
            return self.push_stores(out)
        return out

    def idiom(self, s: Stmt) -> Stmt:
        if s.op == "store":
            address, value, w = s.args
            forward = self.forward(address, value, w)
            if forward:
                return forward
            base, offset = split(address)
            if value.op in ("xor", "or", "and", "add", "sub") and value.args[1].op == "const" and is_load(value.args[0], address, w):
                v = value.args[1].value
                pointer = base is not None and (base.kind == "fighter" or base.op == "opponent")
                if self.shared.get(id(value), 0) > 1 and value.op != "xor":
                    return s
                if value.op == "xor" and v == 0x40 and offset == 0x12 and w == 8 and pointer:
                    return Stmt("do", ("fighter_turn_around", base))
                if value.op == "or" and v <= 0xFF:
                    return Stmt("set", (address, v))
                if value.op == "and" and (~v & (1 << w) - 1) <= 0xFF:
                    return Stmt("clear", (address, ~v & 0xFF))
                if value.op in ("add", "sub"):
                    return Stmt("delta", (address, v if value.op == "add" else -v, w))
            if (value.op == "add" and value.args[1].op == "const" and value.args[1].value == 1 and w == 8 and value.args[0].op == "load" and
                    offset == 0x4B and split(value.args[0].args[0])[1] == 0x4A and same_base(value.args[0].args[0], address)):
                return Stmt("do", ("fighter_advance", base))
        if s.op == "call" and s.args[0].name == "fighter_palette_load":
            pointer, number = s.args[0].args
            if number.op == "load" and split(number.args[0])[1] == 0x17 and same_base(number.args[0], Node("add", (pointer, const(0x17)))):
                return Stmt("do", ("fighter_palette_restore", pointer))
        return s

    def spawns(self, body: list[Stmt]) -> list[Stmt]:
        """Remplissage d'une place d'objet : object_spawn, puis ce qui s'en écarte."""
        for s in body:
            if s.op == "if":
                s.body = [self.spawns(b) for b in s.body]
            elif s.op == "switch":
                s.body = [(v, self.spawns(b)) for v, b in s.body]
        out, i = [], 0
        while i < len(body):
            j, fields, between, base = i, {}, [], None
            while j < len(body):
                s = body[j]
                if s.op in ("decl", "declare") and not (s.op == "decl" and s.args[0].forced):
                    between.append(s)
                elif s.op == "call" and s.args[0].name.startswith("blow_"):
                    between.append(s)
                elif s.op == "store" and split(s.args[0])[0] is not None and split(s.args[0])[0].kind == "object" and (
                        base is None or split(s.args[0])[0] is base):
                    base, offset = split(s.args[0])
                    value, w = s.args[1], s.args[2]
                    parts = [value] if w == 8 else [low(value), high(value)]
                    if w == 16 and offset in (6, 9):
                        fields[offset], fields[offset + 1] = value, "suite"
                    else:
                        fields.update({offset + k: v for k, v in enumerate(parts)})
                else:
                    break
                j += 1
            zero = lambda k: isinstance(fields.get(k), Node) and fields[k].op == "const" and fields[k].value == 0
            number_ = lambda k: isinstance(fields.get(k), Node) and fields[k].op == "const"
            if base is not None and number_(0) and number_(1) and 6 in fields and 9 in fields and fields.get(7) == "suite" and fields.get(10) == "suite" and zero(2) and zero(0x0B) and {3, 4, 0x0C} <= fields.keys():
                light = 5 not in fields
                x, y = fields.pop(6), fields.pop(9)
                kind = fields.pop(0).value | fields.pop(1).value << 8
                out += between
                out.append(Stmt("spawn", (base, const(kind), x, y, light)))
                known = {2: 0, 3: 0, 4: 4, 5: 0, 0x0B: 0, 0x0C: 0}
                rest = {k: v for k, v in fields.items() if v != "suite" and not (isinstance(v, Node) and v.op == "const" and known.get(k) == v.value)}
                for k in sorted(rest):
                    if k not in rest:
                        continue
                    if k in (0x0C, 0x0E) and k + 1 in rest:
                        out.append(Stmt("store", (Node("add", (base, const(k))), pair(rest.pop(k + 1), rest[k]), 16)))
                    else:
                        out.append(Stmt("store", (Node("add", (base, const(k))), rest[k], 8)))
                i = j
            else:
                out.append(body[i])
                i += 1
        return out

    def same_for_both(self, condition: Node, yes, no):
        """Branches identiques au rayon près : celui du joueur 1 dans l'une, celui du joueur 2 dans l'autre."""
        if condition.op not in ("eq", "ne") or condition.args[0].kind != "fighter" or condition.args[1].value != 0x3100:
            return None
        beam = Node("beam", (condition.args[0],), 16)

        def rewrite(body, start):
            memo: dict = {}
            changed = False

            def node(n):
                nonlocal changed
                if not isinstance(n, Node):
                    return n
                if id(n) in memo:
                    return memo[id(n)]
                new = n
                if n.op == "const" and start <= n.value < start + 0x10 and n.w >= 16:
                    changed = True
                    new = Node("add", (beam, const(n.value - start))) if n.value != start else beam
                elif n.args and n.op != "const":
                    args = tuple(node(a) for a in n.args)
                    if any(a is not b for a, b in zip(args, n.args)):
                        new = Node(n.op, args, n.w, n.name, n.kind)
                        new.forced = n.forced
                memo[id(n)] = new
                return new

            def walk(stmts):
                return [Stmt(x.op, tuple(node(a) for a in x.args), [(b[0], walk(b[1])) if isinstance(b, tuple) else walk(b) for b in x.body])
                        for x in stmts]
            return walk(body), changed
        first, second = (0x30BA, 0x30CA) if condition.op == "eq" else (0x30CA, 0x30BA)
        (a, ca), (b, cb) = rewrite(yes, first), rewrite(no, second)
        return a if ca and cb and equal_bodies(a, b) else None

    def forward(self, address, value, w):
        """Vitesse horizontale constante, dans le sens regardé ou à reculons."""
        base, offset = split(address)
        if offset == 0x7C and w == 16 and base is not None and value.op == "select" and all(a.op == "const" for a in value.args[1:]):
            c, a, b = upright(value)
            while c.op == "ne":
                c = c.args[0]
            if c.op == "test":
                c = c.args[0]
            if c.op == "and" and c.args[1].op == "const" and c.args[1].value == 0x40 and is_facing(c.args[0], base) and a.value and a.value == -b.value & 0xFFFF:
                return Stmt("do", ("fighter_forward", base, b))
        return None

    def fragments(self, body: list[Stmt]) -> list[Stmt]:
        out: list[Stmt] = []
        for s in body:
            if s.op == "if" and s.args[0].op == "call" and s.args[0].name == "fighter_turn_check" and last_real(s.body[1]) is None:
                first = [x for x in s.body[0] if x.op != "decl"]
                if len(first) == 1 and first[0].op == "do" and first[0].args[0] == "fighter_turn_around" and s.args[0].args[1].op == "const" and s.args[0].args[1].value:
                    while out and out[-1].op == "decl":
                        out.pop()
                    if out and out[-1].op == "call" and out[-1].args[0] is s.args[0]:
                        out.pop()
                    out.append(Stmt("do", ("fighter_turn_if_behind", first[0].args[1])))
                    continue
            out.append(s)
        return out

    # -- Écriture

    def function(self, name: str, body: list[Stmt], pointer: str, result: str = "", extra: str = "", static: bool = False) -> str:
        self.shared = {}
        self.keep = body
        self.count_values(body)
        body = self.spawns(trim(absorb(self.simplify(body) + ([] if result else [Stmt("leave", ())]))))
        self.taken: dict[str, int] = {}
        self.pointer = pointer
        self.local: dict[int, str] = {}
        self.count: dict[int, int] = {}
        self.opponents: set = set()
        self.phis: set = set()
        self.count_uses(body)
        lines = self.block(body, 1, top=True)
        head = []
        text = "\n".join(lines)
        if len(re.findall(r"fighter_opponent\(fighter\)", text)) > 1:
            text = text.replace("fighter_opponent(fighter)", "other")
            head.append("    uint16_t other = fighter_opponent(fighter);")
        if len(re.findall(r"beam_of\(fighter\)", text)) > 1:
            text = text.replace("beam_of(fighter)", "beam")
            head.append("    uint32_t beam = beam_of(fighter);")
        kind = {"": "void", "c": "bool"}.get(result, "uint16_t")
        inside = "\n".join(head + [text]) if text or head else ""
        if not re.search(rf"\b{pointer}\b", inside):
            inside = f"    (void){pointer};\n" + inside
        for slot in re.findall(r"(\w+) = object_free_slot\(", inside):
            if not re.search(rf"if \(!?{slot}\)", inside):
                inside = inside.replace(f"{slot} = object_free_slot(", f"{slot} = object_free_slot_or_end(")
        inside = tidy(inside)
        return f"{'static ' if static else ''}{kind} {name}(hd_machine *m, uint16_t {pointer}{extra})\n{{\n{inside}\n}}"

    def count_uses(self, body):
        def expression(n, seen):
            if not isinstance(n, Node):
                return
            self.count[id(n)] = self.count.get(id(n), 0) + 1
            if self.count[id(n)] > 1 and n.op in ("load", "call", "phi"):
                return
            for a in n.args:
                expression(a, seen)

        def walk(stmts):
            for s in reversed(stmts):
                if s.op == "if":
                    cases, rest = self.chain(s, count=False)
                    if len(cases) >= 3:
                        for _, b, _ in cases:
                            walk(b)
                        walk(rest), expression(cases[0][2], ())
                    else:
                        walk(s.body[0]), walk(s.body[1]), expression(s.args[0], ())
                elif s.op == "switch":
                    [walk(b) for _, b in s.body]
                    expression(s.args[0], ())
                elif s.op == "call":
                    for a in s.args[0].args:
                        expression(a, ())
                elif s.op == "assign":
                    self.pending = s
                    expression(s.args[1], ())
                elif s.op not in ("decl", "declare"):
                    for a in s.args:
                        expression(a, ())
        walk(body)

    def count_values(self, body):
        """Combien de fois chaque calcul sert de valeur, hors des adresses."""
        def expression(n):
            if isinstance(n, Node) and n.op not in ("load", "const", "var", "phi", "call", "opponent", "beam"):
                self.shared[id(n)] = self.shared.get(id(n), 0) + 1
                if self.shared[id(n)] == 1:
                    for a in n.args:
                        expression(a)
        for s in body:
            for a in s.args[1:] if s.op == "store" else () if s.op in ("decl", "declare") else s.args[0].args if s.op == "call" else s.args:
                expression(a)
            for b in s.body:
                self.count_values(b[1] if isinstance(b, tuple) else b)

    def announce(self, s: Stmt, pad: str, scope: list) -> list[str]:
        """Déclare avant `s` les calculs qui serviront encore."""
        out = []

        def expression(n):
            if not isinstance(n, Node) or id(n) in self.local or n.op in ("load", "call", "const"):
                return
            gap = n.op == "select" and distance(n)
            for a in gap or n.args:
                expression(a)
            if n.op in ("add", "sub", "and", "or", "select", "shr") and n.w in (8, 16) and self.shared.get(id(n), 0) > 1 and n.kind != "fighter":
                text = self.wrap(n)
                source = next(loads_of(n), None)
                self.local[id(n)] = name = self.fresh(self.load_name(source) if source else "value")
                scope.append(id(n))
                out.append(f"{pad}{'uint8_t' if n.w == 8 else 'uint16_t'} {name} = {'(uint8_t)(' + text + ')' if n.w == 8 else '(uint16_t)(' + text + ')'};")
        if s.op == "store":
            expression(s.args[1])
        elif s.op in ("if", "switch", "assign", "return", "spawn"):
            for a in s.args:
                expression(a)
        return out

    def fresh(self, base: str) -> str:
        self.taken[base] = self.taken.get(base, 0) + 1
        return base if self.taken[base] == 1 else f"{base}{self.taken[base]}"

    def block(self, body: list[Stmt], depth: int, top: bool = False) -> list[str]:
        pad, out, scope = "    " * depth, [], []
        for i, s in enumerate(body):
            if s.op == "if" and last_real(s.body[0]) is None and last_real(s.body[1]) is not None:
                s = Stmt("if", (invert(s.args[0]),), [s.body[1], []])
            out += self.announce(s, pad, scope)
            if s.op == "decl":
                n = s.args[0]
                if self.count.get(id(n), 0) and (n.forced or self.count[id(n)] > 1):
                    self.local[id(n)] = name = self.fresh(self.load_name(n))
                    out.append(f"{pad}{'uint8_t' if n.w == 8 else 'uint16_t'} {name} = {self.load(n)};")
            elif s.op == "declare":
                n = s.args[0]
                if self.count.get(id(n), 0):
                    self.local[id(n)] = self.fresh("value")
                    out.append(f"{pad}{ {1: 'bool', 8: 'uint8_t'}.get(n.w, 'uint16_t')} {self.local[id(n)]};")
            elif s.op == "assign":
                if id(s.args[0]) in self.local:
                    text = self.exact(s.args[1])
                    if s.args[0].w == 8 and isinstance(s.args[1], Node) and s.args[1].op == "shr":
                        text = f"(uint8_t)({text})"
                    out.append(f"{pad}{self.local[id(s.args[0])]} = {text};")
            elif s.op == "store":
                out.append(f"{pad}{self.store(*s.args)}")
            elif s.op in ("set", "clear"):
                out.append(f"{pad}hd_{s.op}8(m, {self.address(s.args[0])}, {number(s.args[1])});")
            elif s.op == "delta":
                out.append(f"{pad}hd_add{s.args[2]}(m, {self.address(s.args[0])}, {signed(s.args[1])});")
            elif s.op == "spawn":
                o, kind, x, y, light = s.args
                out.append(f"{pad}object_spawn{'_over' if light else ''}(m, {self.exact(o)}, 0x{kind.value:04X}, {self.wrap(x)}, {self.wrap(y)});")
            elif s.op == "do":
                machine = "m, "
                more = "".join(", " + self.wrap(a, True) for a in s.args[2:])
                out.append(f"{pad}{s.args[0]}({machine}{self.exact(s.args[1])}{more});")
            elif s.op == "call":
                n = s.args[0]
                used = self.count.get(id(n), 0)
                following = next((x for x in body[i + 1:] if x.op not in ("decl", "declare", "call")), None)
                for x in body[i + 1:]:
                    if x is following:
                        break
                    if x.op == "call" and following is not None and not (following.args and isinstance(following.args[0], Node) and contains(following.args[0], x.args[0])):
                        following = None
                        break
                if used == 1 and not n.forced and following is not None and following.op in ("if", "return", "switch") and contains(following.args[0], n):
                    continue
                if used:
                    self.local[id(n)] = name = self.fresh(CALL_NAMES.get(n.name) or {1: "done", 8: "value"}.get(n.w, "value" if n.kind != "object" else "slot" if self.pointer == "object" else "object"))
                    out.append(f"{pad}{ {1: 'bool', 8: 'uint8_t'}.get(n.w, 'uint16_t')} {name} = {self.call(n)};")
                else:
                    out.append(f"{pad}{self.call(n)};")
            elif s.op == "return":
                out.append(f"{pad}return {self.condition(s.args[0]) if s.args[0].w == 1 else self.exact(s.args[0])};")
            elif s.op == "leave":
                out.append(f"{pad}return;")
            elif s.op == "if" and leaves(s.body[0]) and last_real(s.body[1]) is not None and len(self.chain(s)[0]) < 3:
                out += self.branch(Stmt("if", s.args, [s.body[0], []]), depth) + self.block(s.body[1], depth)
            elif s.op == "if" and leaves(s.body[1]) and last_real(s.body[0]) is not None and len(self.chain(s)[0]) < 3:
                out += self.branch(Stmt("if", (invert(s.args[0]),), [s.body[1], []]), depth) + self.block(s.body[0], depth)
            elif s.op == "if":
                out += self.branch(s, depth)
            elif s.op == "switch":
                out += self.switch(self.exact(s.args[0]), s.body, None, depth)
        for key in scope:
            del self.local[key]
        return out

    def branch(self, s: Stmt, depth: int) -> list[str]:
        pad = "    " * depth
        cases, rest = self.chain(s)
        if len(cases) >= 3:
            return self.switch(self.exact(cases[0][2]), [(v, b) for v, b, _ in cases], rest, depth)
        out, word = [], "if"
        while True:
            condition = self.condition(s.args[0])
            out.append(f"{pad}{'} ' if word != 'if' else ''}{word} ({condition}) {{")
            out += self.block(s.body[0], depth + 1)
            inner = only_if(s.body[1])
            silent = inner is not None and not any(self.block_preview(x) for x in s.body[1] if x.op == "decl")
            if silent and len(self.chain(inner)[0]) < 3:
                s, word = inner, "else if"
                continue
            if last_real(s.body[1]) is not None:
                out.append(f"{pad}}} else {{")
                out += self.block(s.body[1], depth + 1)
            out.append(f"{pad}}}")
            break
        if sum(1 for x in out if x.startswith(pad) and not x.startswith(pad + " ")) == len(out) // 2 + 1 or True:
            out = unbrace(out, pad)
        return out

    def block_preview(self, s: Stmt) -> bool:
        n = s.args[0]
        return bool(self.count.get(id(n), 0) and (n.forced or self.count[id(n)] > 1))

    def chain(self, s: Stmt, count: bool = True):
        """Suite de comparaisons d'une même valeur à des constantes."""
        cases, subject = [], None
        while True:
            c = s.args[0]
            parts = [c]
            while parts[0].op == "either":
                parts = [*parts[0].args, *parts[1:]]
            values = []
            for part in parts:
                n, v = (part.args if part.op == "eq" and part.args[1].op == "const" else (None, None))
                if n is None or subject is not None and not same(n, subject):
                    return cases, [s]
                subject = n
                values.append(v.value)
            cases.append((values, s.body[0], subject))
            inner = only_if(s.body[1])
            if inner is None or count and any(self.block_preview(x) for x in s.body[1] if x.op == "decl") or any(x.op == "call" for x in s.body[1]):
                return cases, s.body[1]
            s = inner

    def switch(self, subject: str, cases, rest, depth: int) -> list[str]:
        pad = "    " * depth
        merged: list = []
        for values, body in cases:
            twin = next((k for k, (_, b) in enumerate(merged) if equal_bodies(b, body)), None)
            if twin is not None and not any(x.op == "assign" for x in body):
                merged[twin] = (merged[twin][0] + list(values), merged[twin][1])
            else:
                merged.append((list(values), body))
        cases = merged
        out = [f"{pad}switch ({subject}) {{"]
        for values, body in cases:
            inner = self.block(body, depth + 1)
            opens = any(re.match(r"\s+(bool|uint\d+_t) \w+( =|;)", x) and len(x) - len(x.lstrip()) == 4 * depth + 4 for x in inner)
            for i, v in enumerate(values):
                out.append(f"{pad}case {number(v)}:{' {' if opens and i == len(values) - 1 else ''}")
            out += inner + ([] if leaves(body) else [f"{pad}    break;"]) + ([f"{pad}}}"] if opens else [])
        if rest and last_real(rest) is not None:
            out += [f"{pad}default:", *self.block(rest, depth + 1), f"{pad}    break;"]
        return out + [f"{pad}}}"]

    # -- Expressions

    def load_name(self, n: Node) -> str:
        base, offset = split(n.args[0])
        if base is None:
            return GLOBAL_NAMES.get(offset, "value")
        if base.op == "beam":
            return BEAM_NAMES.get(offset, "kind")
        if base.kind == "object":
            return {0x02: "image", 0x06: "object_x", 0x09: "object_y", 0x0B: "time"}.get(offset, "value")
        name = FIELD_NAMES.get(offset, "work" if offset >= 0xF0 else "value")
        return name if base.op != "opponent" else "other_" + name if name != "value" else name

    def address(self, n: Node) -> str:
        base, offset = split(n)
        if base is None:
            for start, name in ((0x3100, "PLAYER_1"), (0x3200, "PLAYER_2")):
                if start <= offset < start + 0x100:
                    return f"{name} + {self.field(offset - start)}"
            if 0x3300 <= offset < 0x33A0:
                return "OBJECTS" if offset == 0x3300 else f"OBJECTS + {number(offset - 0x3300)}"
            for start, name in ((0x30BA, "I_BEAM_1"), (0x30CA, "I_BEAM_2")):
                if offset - start in BEAM_FIELDS or offset - start == 0x0C:
                    return f"{name} + {BEAM_FIELDS.get(offset - start, '0x0C')}"
            return self.tables["G_"].get(offset) or self.tables["I_"].get(offset) or f"0x{offset:0{6 if offset > 0xFFFF else 4 if offset > 0xFF else 2}X}"
        text = self.exact(base, 3)
        if base.kind == "fighter" or base.op == "opponent":
            return f"{text} + {self.field(offset)}" if offset else text
        if base.op == "beam" and offset in BEAM_FIELDS:
            return f"{text} + {BEAM_FIELDS[offset]}"
        if base.kind == "object":
            return f"{text} + {self.tables['OB_'].get(offset, number(offset))}" if offset else text
        if n.w == 24 or offset > 0xFFFF:
            return f"0x{offset:0{6 if offset > 0xFFFF else 4}X}u + {self.exact(base, 1)}"
        return f"{text} + {number(offset)}u" if offset else text

    def field(self, offset: int) -> str:
        table = self.tables["FT_"]
        return table.get(offset) or (f"{table[offset - 1]} + 1u" if offset - 1 in WORDS else f"0x{offset:02X}u")

    def load(self, n: Node) -> str:
        return f"hd_r{n.w}(m, {self.address(n.args[0])})"

    def store(self, address: Node, value: Node, w: int) -> str:
        base, offset = split(address)
        pointer = base is not None and (base.kind in ("fighter", "object") or base.op == "opponent") or base is None and 0x3100 <= offset < 0x3300
        fields = SPEED_OBJECT if base is not None and base.kind == "object" else SIGNED_FIELDS
        text = self.wrap(value, pointer and offset & 0xFF in fields)
        return f"hd_w{w}(m, {self.address(address)}, {text});"

    def wrap(self, n: Node, sign: bool = False) -> str:
        """Seuls les bits bas comptent : pas de conversion."""
        if n.op == "const":
            return signed(n.value - (1 << n.w)) if sign and n.value >> n.w - 1 else number(n.value)
        if n.op == "select" and id(n) not in self.local and not distance(n):
            c, a, b = upright(n)
            return f"{self.condition(c, 2)} ? {self.wrap(a, sign)} : {self.wrap(b, sign)}"
        if n.op in ("add", "sub") and id(n) not in self.local:
            a, b = n.args
            if a.op == "const" and a.value == 0 and n.op == "sub":
                return f"-{self.exact(b, 3)}"
            return f"{self.wrap(a) if a.op in ('add', 'sub') else self.exact(a, 1)} {'+' if n.op == 'add' else '-'} {self.exact(b, 1)}"
        return self.exact(n)

    def exact(self, n: Node, tight: int = 0) -> str:
        """`tight` : 0 seul, 1 opérande d'une somme, 2 opérande d'un « & », 3 opérande de tout."""
        def group(text, level):
            return f"({text})" if tight > level else text
        if id(n) in self.local:
            return self.local[id(n)]
        op = n.op
        if op == "const":
            return {0x3100: "PLAYER_1", 0x3200: "PLAYER_2"}.get(n.value, number(n.value))
        if op == "load":
            return self.load(n)
        if op == "call":
            return self.call(n)
        if op == "opponent":
            return f"fighter_opponent({self.exact(n.args[0])})"
        if op == "beam":
            return f"beam_of({self.exact(n.args[0])})"
        if op == "var" or op == "phi":
            return n.name
        if op == "zext":
            return self.exact(n.args[0], tight)
        if op == "low":
            return f"(uint8_t){self.exact(n.args[0], 3)}" if n.args[0].op in ("load", "var", "phi") else f"(uint8_t)({self.wrap(n.args[0])})"
        if op == "high":
            return group(f"{self.exact(n.args[0], 1)} >> 8", 0)
        if op == "pair" and all(a.op == "load" and a.w == 8 and id(a) not in self.local for a in n.args):
            (high, above), (low, at) = (split(a.args[0]) for a in n.args)
            if above == at + 1 and (high is low or high is not None and low is not None and self.exact(high) == self.exact(low)):
                return self.load(Node("load", n.args[1].args, 16))
        if op == "pair":
            return group(f"{self.exact(n.args[0], 1)} << 8 | {self.exact(n.args[1], 1)}", 0)
        if op in ("add", "sub"):
            return f"(uint{n.w}_t)({self.wrap(n)})"
        if op == "shl":
            text = f"{self.exact(n.args[0], 3)} * {1 << n.args[1].value}u"
            return f"(uint16_t)({text})" if largest(n) > 0xFFFF else group(text, 1)
        if op == "shr":
            return group(f"{self.exact(n.args[0], 1)} >> {n.args[1].value}", 0)
        if op == "or" and all(a.op == "load" and a.w == 8 and id(a) not in self.local for a in n.args) and split(n.args[1].args[0])[1] == split(
                n.args[0].args[0])[1] + 1 and same_base(n.args[0].args[0], n.args[1].args[0]):
            return self.load(Node("load", n.args[0].args, 16))
        if op == "and" and n.args[1].op == "const" and n.args[1].value <= 0xFF and n.args[0].op == "load" and n.args[0].w == 16 and id(n.args[0]) not in self.local:
            byte = Node("load", n.args[0].args, 8)
            return self.exact(byte if n.args[1].value == 0xFF else Node("and", (byte, n.args[1]), n.w), tight)
        if op in ("and", "or", "xor"):
            sign = {"and": "&", "or": "|", "xor": "^"}[op]
            return group(f"{self.exact(n.args[0], 2 if n.args[0].op != op else 0)} {sign} {self.exact(n.args[1], 2)}", 0)
        if op == "select" and (gap := distance(n)):
            return f"hd_distance({self.exact(gap[0])}, {self.exact(gap[1])})"
        if op == "select":
            c, a, b = upright(n)
            return group(f"{self.condition(c, 2)} ? {self.exact(a)} : {self.exact(b)}", 0)
        if op == "addc":
            return f"(uint{n.w}_t)({self.wrap(n.args[0])} + {self.condition(n.args[1], 3)})"
        if op == "subc":
            return f"(uint{n.w}_t)({self.wrap(n.args[0])} - !{self.condition(n.args[1], 3)})"
        return self.condition(n, 3)

    def condition(self, c: Node, tight: int = 0) -> str:
        """`tight` : 1 opérande d'un « && », 2 devant un « ? », 3 opérande de tout."""
        def group(text, level):
            return f"({text})" if tight > level else text
        if id(c) in self.local:
            return self.local[id(c)]
        op = c.op
        if op == "const":
            return "true" if c.value else "false"
        if op == "call":
            return self.call(c)
        if op in ("both", "either"):
            joined = f" {'&&' if op == 'both' else '||'} ".join(self.condition(a, 1 if a.op != op else 0) for a in c.args)
            return group(joined, 0)
        if op == "eq" and c.args[1].op == "const" and c.args[1].value == 0:
            return "!" + self.exact(c.args[0], 3)
        if op == "ne" and c.args[1].op == "const" and c.args[1].value == 0:
            return self.exact(c.args[0], tight)
        if op in ("eq", "ne", "geu", "ltu"):
            sign = {"eq": "==", "ne": "!=", "geu": ">=", "ltu": "<"}[op]
            return group(f"{self.exact(c.args[0], 1)} {sign} {self.exact(c.args[1], 1)}", 2)
        if op == "neg":
            n = c.args[0]
            if n.w == 8:
                return group(f"{self.exact(n, 2)} & 0x80", 1 if tight == 2 else 0) if tight else f"{self.exact(n, 2)} & 0x80"
            return group(f"(int16_t){self.exact(n, 3) if n.op not in ('add', 'sub') else f'({self.wrap(n)})'} < 0", 2)
        if op == "test":
            text = self.exact(c.args[0])
            return text if atomic(text) else group(text, 0)
        if op == "over":
            a, b, carry = c.args
            limit = "0xFFFF" if a.w == 16 else "0xFF"
            extra = "" if carry.op == "const" and not carry.value else f" + {self.condition(carry, 3)}"
            return group(f"{self.exact(a, 1)} + {self.exact(b, 1)}{extra} > {limit}", 2)
        if op == "not":
            inner = c.args[0]
            if inner.op == "neg" and inner.args[0].w == 16:
                return group(self.condition(inner).replace(" < 0", " >= 0"), 2)
            return "!" + self.condition(inner, 3)
        if op == "select":
            return group(f"{self.condition(c.args[0], 2)} ? {self.condition(c.args[1], 2)} : {self.condition(c.args[2], 2)}", 0)
        return self.exact(c, tight)

    def call(self, n: Node) -> str:
        if n.name == "fighter_scripted_damage":
            fields = ("damage", "state", "facing", "speed_x", "speed_y", "stun")
            values = [self.wrap(a, f.startswith("speed")) if a.op == "const" else self.exact(a) for f, a in zip(fields, n.args[1:])]
            return f"fighter_scripted_damage(m, {self.exact(n.args[0])}, &(hd_scripted_hit){{ " + ", ".join(f".{f} = {v}" for f, v in zip(fields, values)) + " })"
        if n.name in CALL_NAMES:
            return f"{n.name}({self.exact(n.args[0])})"
        parts = ["m"] + [("true" if a.value else "false") if a.op == "const" and a.w == 1 else self.condition(a) if a.w == 1 else self.exact(a) for a in n.args]
        parts = [f"0x{a.value:06X}" if isinstance(a, Node) and a.op == "const" and a.w == 24 else text for a, text in zip([None, *n.args], parts)]
        return f"{n.name}({', '.join(parts)})"


def distance(n: Node):
    """|a − b| sur 16 bits signés."""
    c, a, b = n.args
    if c.op == "not":
        c, a, b = c.args[0], b, a
    if c.op == "neg" and c.args[0].op == "sub" and b.op == "sub" and same(c.args[0], b) and a.op == "sub" and same(a.args[0], b.args[1]) and same(a.args[1], b.args[0]):
        return b.args
    return None


def upright(n: Node):
    """Choix écrit sans condition négative."""
    c, a, b = n.args
    if c.op == "not" and not (c.args[0].op == "neg" and c.args[0].args[0].w == 16) or c.op == "eq" and c.args[1].op == "const" and not c.args[1].value:
        return invert(c), b, a
    return c, a, b


def largest(n: Node) -> int:
    """Majorant d'un calcul : au-delà de 16 bits, l'original perd les bits hauts et le C doit le faire aussi."""
    if n.op == "const":
        return n.value
    if n.op == "low" or n.w == 8:
        return 0xFF
    if n.op == "zext":
        return largest(n.args[0])
    if n.op == "and":
        return min(largest(a) for a in n.args)
    if n.op == "shl":
        return largest(n.args[0]) << n.args[1].value
    if n.op == "add" and sum(map(largest, n.args)) <= 0xFFFF:
        return sum(map(largest, n.args))
    return 0xFFFF


def loads_of(n: Node):
    if n.op == "load":
        yield n
    else:
        for a in n.args:
            if isinstance(a, Node):
                yield from loads_of(a)


def tidy(text: str) -> str:
    """Fond une lecture dans le seul calcul qui l'emploie, puis renumérote les valeurs."""
    text = re.sub(r"^( *)if \((.*)\) \{\n\1\} else \{$", lambda f: f"{f[1]}if ({opposite(f[2])}) {{", text, flags=re.M)
    pattern = re.compile(r"^( +)uint(?:8|16)_t (\w+) = (.*);\n\1(uint(?:8|16)_t \w+ = )(.*\b\2\b.*);$", re.M)
    at = 0
    while found := pattern.search(text, at):
        name = found[2]
        if len(re.findall(rf"\b{name}\b", text)) == 2 and atomic(found[3]):
            text = text[:found.start()] + found[1] + found[4] + re.sub(rf"\b{name}\b", lambda _: found[3], found[5]) + ";" + text[found.end():]
        else:
            at = found.start() + 1
    for name in re.findall(r"uint16_t (\w+);", text):
        uses = re.findall(rf"(\(uint8_t\))?\b{name}\b( = )?", text)
        if all(cast or assigned for cast, assigned in uses[1:]) and len(uses) > 1:
            text = text.replace(f"uint16_t {name};", f"uint8_t {name};").replace(f"(uint8_t){name}", name)
            text = re.sub(rf"\b{name} = .* << 8 \| (.*);", rf"{name} = \1;", text)
    for line, name, value in re.findall(r"^( +uint\d+_t (\w+) = (.*);\n)", text, re.M):
        if len(re.findall(rf"\b{name}\b", text)) == 1 and not re.search(r"\b(?!hd_r8|hd_r16|uint8_t|uint16_t|int16_t|fighter_opponent)\w+\(", value):
            text = text.replace(line, "")
    order: dict = {}
    for base, digits in re.findall(r"\b([a-z_]+?)(\d*) = ", "".join(re.findall(r"(?:uint\d+_t|bool) (\w+(?: =|;))", text)).replace(";", " = ").replace(" =", " = ")):
        order.setdefault(base, []).append(base + digits)
    change = {old: base if i == 0 else f"{base}{i + 1}" for base, olds in order.items() for i, old in enumerate(dict.fromkeys(olds))}
    return re.sub(r"\b[a-z_]+\d*\b", lambda f: change.get(f[0], f[0]), text)


def opposite(text: str) -> str:
    """Condition contraire, en texte."""
    for a, b in ((" < ", " >= "), (" >= ", " < "), (" == ", " != "), (" != ", " == ")):
        if a in text and not re.search(r"&&|\|\||\?", text) and text.count(a) == 1:
            return text.replace(a, b)
    return text[1:] if re.fullmatch(r"!\w+\([^()]*\)", text) else f"!({text})"


def atomic(text: str) -> bool:
    depth = 0
    for c in text:
        depth += (c == "(") - (c == ")")
        if not depth and c == " ":
            return False
    return True


def number(v: int) -> str:
    return str(v) if v < 10 else f"0x{v:02X}"


def signed(v: int) -> str:
    return ("-" if v < 0 else "") + number(abs(v))


def is_facing(n: Node, base: Node) -> bool:
    return n.op == "load" and split(n.args[0])[1] == 0x12 and split(n.args[0])[0] is not None and same(split(n.args[0])[0], base)


def is_load(n: Node, address: Node, w: int) -> bool:
    return n.op == "load" and n.w == w and same_address(n.args[0], address)


def same_address(a: Node, b: Node) -> bool:
    (x, i), (y, j) = split(a), split(b)
    return i == j and (x is y or x is not None and y is not None and same(x, y))


def same_base(a: Node, b: Node) -> bool:
    x, y = split(a)[0], split(b)[0]
    return x is y or x is not None and y is not None and same(x, y)


def contains(n, target) -> bool:
    return n is target or isinstance(n, Node) and any(contains(a, target) for a in n.args)


def last_real(body: list[Stmt]):
    for i in range(len(body) - 1, -1, -1):
        if body[i].op not in ("decl", "declare"):
            return i
    return None


def only_if(body: list[Stmt]):
    found = [s for s in body if s.op not in ("decl", "declare")]
    if len(found) == 1 and found[0].op == "if":
        return found[0]
    if len(found) == 2 and found[0].op == "call" and found[1].op == "if" and not found[0].args[0].forced:
        call, inner = found[0].args[0], found[1]
        if times(inner.args[0], call) == 1 and first_read(inner.args[0]) is call and not any(mentions(x, call) for b in inner.body for x in b):
            return inner
    return None


def times(n, target) -> int:
    return 1 if n is target else sum(times(a, target) for a in n.args) if isinstance(n, Node) else 0


def first_read(n: Node):
    """Première lecture ou premier appel évalué par la condition."""
    if n.op in ("load", "call"):
        return n
    for a in n.args:
        if isinstance(a, Node) and (found := first_read(a)) is not None:
            return found
    return None


def mentions(s: Stmt, target: Node) -> bool:
    return any(isinstance(a, Node) and contains(a, target) for a in s.args) or any(
        mentions(x, target) for b in s.body for x in (b[1] if isinstance(b, tuple) else b))


def decls(body: list[Stmt]) -> list[Stmt]:
    inner = only_if(body)
    return [s for s in body if s.op in ("decl", "declare") or s.op == "call" and inner is not None]


def uses_local(s: Stmt, before: list[Stmt]) -> bool:
    """Vrai si l'instruction emploie une valeur calculée plus haut dans la branche : elle ne peut pas en sortir."""
    mine = {id(x.args[0]) for x in before if x.op in ("decl", "declare", "call")}
    found = False

    def expression(n):
        nonlocal found
        if isinstance(n, Node):
            if id(n) in mine and (n.op != "load" or n.forced):
                found = True
            for a in n.args:
                expression(a)

    def walk(x: Stmt):
        for a in x.args:
            expression(a)
        for b in x.body:
            for y in b[1] if isinstance(b, tuple) else b:
                walk(y)
    walk(s)
    return found


def equal_values(a, b) -> bool:
    if a is b:
        return True
    if not isinstance(a, Node) or not isinstance(b, Node):
        return a == b
    if a.op != b.op or a.w != b.w or a.name != b.name or a.forced or b.forced or len(a.args) != len(b.args) or a.op in ("phi",):
        return False
    return all(equal_values(x, y) for x, y in zip(a.args, b.args))


def equal(a: Stmt, b: Stmt) -> bool:
    if a.op != b.op or len(a.args) != len(b.args) or len(a.body) != len(b.body) or a.op == "assign":
        return False
    if not all(equal_values(x, y) for x, y in zip(a.args, b.args)):
        return False
    for x, y in zip(a.body, b.body):
        if isinstance(x, tuple):
            if x[0] != y[0]:
                return False
            x, y = x[1], y[1]
        if not equal_bodies(x, y):
            return False
    return True


def equal_bodies(a: list[Stmt], b: list[Stmt]) -> bool:
    a, b = [s for s in a if s.op not in ("decl", "declare")], [s for s in b if s.op not in ("decl", "declare")]
    return len(a) == len(b) and all(equal(x, y) for x, y in zip(a, b))


def leaves(body: list[Stmt]) -> bool:
    i = last_real(body)
    return i is not None and body[i].op in ("leave", "return")


def absorb(body: list[Stmt]) -> list[Stmt]:
    """`if (a) { p; fin; return; } fin; return;` devient `if (a) p; fin; return;`."""
    out = list(body)
    for i, s in enumerate(out):
        rest = out[i + 1:]
        real_rest = [x for x in rest if x.op not in ("decl", "declare")]
        if s.op == "if":
            arms = [absorb(b) for b in s.body]
            for k in (0, 1):
                arm = arms[k]
                if not leaves(arm) or not real_rest or real_rest[-1].op not in ("leave", "return"):
                    continue
                n, at = 0, len(arm)
                while at and n < len(real_rest):        # l'instruction de tête commune
                    at -= 1
                    n += arm[at].op not in ("decl", "declare")
                if n == len(real_rest) and equal_bodies(arm[at:], real_rest) and not any(uses_local(x, arm[:at]) for x in arm[at:]) and not any(
                        x.op == "assign" for x in arm[at:]):
                    arms[k] = arm[:at]
            out[i] = Stmt("if", s.args, arms)
            for k in (0, 1):                            # `if (a) return; b;` devient `if (!a) b;`
                only = [x.op for x in arms[k] if x.op not in ("decl", "declare")]
                if only == ["leave"] and last_real(arms[1 - k]) is None and 1 < len(real_rest) <= 4 and real_rest[-1].op == "leave" and real_rest[0].op != "switch":
                    condition = invert(s.args[0]) if k == 0 else s.args[0]
                    return out[:i] + [Stmt("if", (condition,), [decls(arms[1 - k]) + absorb(rest), []]), Stmt("leave", ())]
        elif s.op == "switch":
            out[i] = Stmt("switch", s.args, [(v, absorb(b)) for v, b in s.body])
    return [s for s in out if not (s.op == "if" and last_real(s.body[0]) is None and last_real(s.body[1]) is None)]


def trim(body: list[Stmt]) -> list[Stmt]:
    """Retire les `return` qui terminent la routine."""
    i = last_real(body)
    if i is not None and body[i].op == "leave":
        return trim(body[:i] + body[i + 1:])
    if i is not None and body[i].op == "if":
        body[i].body = [trim(b) for b in body[i].body]
        if last_real(body[i].body[0]) is None and last_real(body[i].body[1]) is None:
            return trim(body[:i] + body[i + 1:])
        if last_real(body[i].body[0]) is None:
            body[i] = Stmt("if", (invert(body[i].args[0]),), [body[i].body[1], []])
    if i is not None and body[i].op == "switch":
        body[i].body = [(v, trim(b)) for v, b in body[i].body]
    return body


def unbrace(lines: list[str], pad: str) -> list[str]:
    """Retire les accolades si chaque branche tient en une instruction."""
    heads = [i for i, x in enumerate(lines) if x.startswith(pad) and not x.startswith(pad + " ")]
    if any(b - a != 2 for a, b in zip(heads, heads[1:])):
        return lines
    if any(re.match(r"\s+(bool|uint\d+_t) ", lines[i + 1]) for i in heads[:-1]):
        return lines
    out = []
    for i in heads[:-1]:
        out.append(pad + lines[i][len(pad):].removeprefix("} ").removesuffix(" {"))
        out.append(lines[i + 1])
    return out
