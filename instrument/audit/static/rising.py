import argparse
import re
import sys
from collections import defaultdict
from pathlib import Path

sys.setrecursionlimit(100000)
REG = re.compile(r"(?<![\w.])r(\d+)(?:\.\w+)?\b")
NOTE = re.compile(r"\s*<[^<>]* : [0-9a-fA-F]+ >")
TARGET = re.compile(r"goto -?\d+ <[^<>]* : ([0-9a-fA-F]+) >")
LINE = re.compile(r"^\s*([0-9a-f]+):\s+((?:[0-9a-f]{2} )+)\s*\t(.*)$")
NUMBER = r"-?(?:0x[0-9A-Fa-f]+|\d+)"
CLEAN = (frozenset(), None, None)


class Node:
    __slots__ = ("at", "text", "raw", "next", "paired", "size", "kind", "counter")

    def __init__(self, at, text, raw, paired, size):
        self.at, self.text, self.raw, self.paired, self.size = at, text, raw, paired, size
        self.next, self.kind, self.counter = [], "", None


def number(text):
    return int(text, 0)


def functions(dis):
    found, name = {}, None
    for line in dis.splitlines():
        head = re.match(r"^([A-Za-z_][\w.]*):$", line)
        if head:
            name = head[1]
            found[name] = []
        elif name:
            found[name].append(line)
    return found


def graph(name, lines):
    nodes, table, after, waiting, blocks, inside = [], None, {}, [], [], False
    skips = []
    for line in lines:
        label = re.match(r"^\.GJTI([LSE])\S*:$", line)
        if label:
            inside = label[1] != "E"
            continue
        inside = inside and not LINE.match(line)
        if inside:
            m = re.match(r"^\s*([0-9a-f]+):\s+((?:[0-9a-f]{2} )+)", line)
            if m:
                table.setdefault("from", int(m[1], 16))
                table["bytes"] += bytes(int(b, 16) for b in m[2].split())
            continue
        shut = re.match(r"^\s*\}( else \{)?(?:\s*<[^<>]*>)?\s*$", line)
        if shut:
            opened = blocks.pop()
            if shut[1]:
                blocks.append(("else", len(nodes) - 1))
                skips.append((opened[1], len(nodes)))
            elif opened[0] == "if":
                skips.append((opened[1], len(nodes)))
            elif opened[0] == "rep":
                skips.append((opened[1], len(nodes)))
                skips.append((len(nodes) - 1, opened[1] + 1))
                nodes[len(nodes) - 1].counter = opened[1]
            else:
                after[opened[1]] = len(nodes)
            continue
        m = LINE.match(line)
        if not m:
            continue
        raw = m[3].strip()
        text = NOTE.sub("", raw)
        paired = "#" in text
        text = text.replace("#", "").strip()
        node = Node(int(m[1], 16), text, raw, paired, len(m[2].split()))
        nodes.append(node)
        if re.match(r"rep\b", text) and not text.endswith("{"):
            raise SystemExit(f"{name}: a hardware loop without a block: {raw}")
        if text.endswith("{"):
            blocks.append(("rep" if re.match(r"rep", text) else "if", len(nodes) - 1))
        if re.match(r"tb[bh]\b", text):
            table = {"wide": 2 if text.startswith("tbh") else 1, "bytes": b"", "node": len(nodes) - 1}
            waiting.append(table)
    if blocks:
        raise SystemExit(f"{name}: a block in braces does not end")
    place = {n.at: i for i, n in enumerate(nodes)}
    for i, n in enumerate(nodes):
        n.next = []
        target = TARGET.search(n.raw)
        if re.search(r"\bgoto\b", n.text):
            if not target:
                raise SystemExit(f"{name} {n.at:x}: a jump without a target: {n.raw}")
            to = place.get(int(target[1], 16))
            if to is None:
                if int(target[1], 16) not in place:
                    n.kind = "leaves"
            else:
                n.next.append((to, True))
            if n.text.startswith("if") and i + 1 < len(nodes):
                n.next.append((i + 1, False))
        elif re.match(r"rts\b|\{pc|pc = |reti|rte", n.text):
            n.kind = "returns"
        elif re.match(r"tb[bh]\b", n.text):
            continue
        elif i in after:
            n.next.append((after[i], None))
        elif i + 1 < len(nodes):
            n.next.append((i + 1, True if n.text.endswith("{") else None))
    for one, to in skips:
        if nodes[one].text.endswith("{") and to > one and to < len(nodes):
            nodes[one].next.append((to, False))
        elif to <= one:
            nodes[one].next.append((to, True))
    for t in waiting:
        count = len(t["bytes"]) // t["wide"]
        values = [int.from_bytes(t["bytes"][k * t["wide"]:(k + 1) * t["wide"]], "little") for k in range(count)]
        good = sorted({place[t["from"] + 2 * v] for v in values if t["from"] + 2 * v in place})
        if len([v for v in values if t["from"] + 2 * v not in place]) > (t["wide"] == 1):
            raise SystemExit(f"{name}: a table of jumps at {t['from']:x} is not understood: {[hex(t['from'] + 2 * v) for v in values if t['from'] + 2 * v not in place]}")
        if not good:
            raise SystemExit(f"{name}: a table of jumps is empty")
        nodes[t["node"]].next = [(g, None) for g in good]
    return nodes


def regs(text):
    found = []
    for a, b in re.findall(r"(?<![\w.])r(\d+)-r(\d+)", text):
        found += range(min(int(a), int(b)), max(int(a), int(b)) + 1)
    for a, b in re.findall(r"(?<![\w])r(\d+)_r(\d+)", text):
        found += [int(a), int(b)]
    return found + [int(r) for r in REG.findall(re.sub(r"r\d+_r\d+", " ", text))]


class Step:
    def __init__(self, node, first):
        self.defs, self.store, self.load, self.call, self.test = [], None, None, None, None
        self.moves = []
        text = node.text
        if re.match(r"(if|iff|ifs)\b", text):
            m = re.match(r"(iff|ifs|if) \((.*)\) (?:goto|\{)", text)
            self.test = (m[1], m[2])
            down = re.match(r"--r(\d+) (!=|>) 0$", m[2])
            if down:
                self.moves.append((int(down[1]), -1))
                self.defs.append((int(down[1]), "move"))
            return
        if text.startswith("rep"):
            self.test = ("rep", text)
            return
        if text.startswith("call"):
            m = re.search(r"call -?\d+ <([\w.]+)", node.raw)
            self.call = m[1] if m else "?"
            self.defs = [(r, "call") for r in range(4)]
            return
        if text.startswith("[--sp]") or re.match(r"\{pc", text):
            return
        m = re.match(r"(.*?) (=|<=|[-+*&|^]=|<<=|>>=|>>>=) (.*)$", re.sub(r"\[(\+\+)?r(\d+)(\+\+)?=([^\]]+)\]", r"[\1r\2\3~\4]", text))
        if not m:
            return
        left, op, right = m[1], m[2], m[3]
        for side in (left, right):
            for pre, base, post, by in re.findall(r"\[(\+\+)?r(\d+)(\+\+)?~([^\]]+)\]", side):
                if pre or post:
                    self.moves.append((int(base), by))
                    self.defs.append((int(base), "move"))
        if re.match(r"\{.*\} = \[r\d+\+\]", text) or re.match(r"\[r\d+\+\] = \{", text):
            base = int(re.search(r"\[r(\d+)\+\]", text)[1])
            self.moves.append((base, 8))
            self.defs.append((base, "move"))
        memory = re.search(r"([bhd]?)\[([^\]]*)\]", left)
        if memory:
            self.store = memory[2]
            return
        memory = re.search(r"([bhd]?)\[([^\]]*)\]", right)
        if memory:
            self.load = (memory[1], memory[2])
            self.defs += [(r, "load") for r in regs(left)]
            return
        self.op, self.right = op, right
        self.defs += [(r, "set") for r in regs(left)]


def joined(a, b, where):
    if a == b:
        return a
    return (a[0] | b[0], a[1] if a[1] == b[1] else None, a[2] if a[2] == b[2] else ("phi",) + where)


def constant(text, state):
    text = text.strip()
    if re.fullmatch(NUMBER, text):
        return number(text)
    m = re.fullmatch(r"r(\d+)", text)
    return state[int(m[1])][1] if m else None


def further(value, by, here):
    if by is None:
        return here
    if value and value[0] == "+":
        return ("+", value[1], value[2] + by) if value[2] + by else value[1]
    return ("+", value, by) if by and value is not None else value or here


def away(value):
    return (value[1], value[2]) if value and value[0] == "+" else (value, 0)


def value_of(step, node, state, old):
    right, op = step.right.strip(), step.op
    right = re.sub(r" \((?:u|s|f|trunc)\)$", "", right).strip()
    own = [r for r, how in step.defs if how == "set"]
    used = regs(right) + (own if op != "=" else [])
    marks = frozenset().union(*(old[r][0] for r in used)) if used else frozenset()
    if op == "=" and re.fullmatch(r"r\d+", right):
        return old[int(right[1:])]
    here = (node.at,)
    if op == "=" and re.fullmatch(NUMBER, right):
        return (frozenset(), number(right), here)
    m = re.fullmatch(r"([us]|f)min\((.*), (.*)\)", right)
    if m and op == "=":
        if any(constant(side, old) is not None or not old[int(side.strip()[1:])][0] for side in (m[2], m[3])):
            return (frozenset(), None, here)
        return (marks, None, here)
    if op == "=":
        m = re.fullmatch(r"(r\d+) & (" + NUMBER + r")", right)
        if m and 0 <= number(m[2]) <= 0xFFFF:
            return (frozenset(), None, here)
        m = re.fullmatch(r"uextra\((r\d+), p:\d+, l:(\d+)\)", right)
        if m and int(m[2]) <= 16:
            return (frozenset(), None, here)
        if re.match(r"clz", right):
            return (frozenset(), None, here)
        m = re.fullmatch(r"(r\d+)\.b\d", right)
        if m:
            return (frozenset((a, "b", t) for a, _, t in marks), None, here)
        m = re.fullmatch(r"(r\d+) >> (\d+)", right)
        if m and int(m[2]) >= 16:
            return (frozenset(), None, here)
        m = re.fullmatch(r"(r\d+) ([-+]|<<) (" + NUMBER + r"|r\d+)", right)
        if m:
            a, b = constant(m[1], old), constant(m[3], old)
            if m[2] != "<<" and b is not None and a is None:
                return (marks, None, further(old[int(m[1][1:])][2], b if m[2] == "+" else -b, here))
            if a is not None and b is not None and abs(b) < 1 << 40:
                fixed = a + b if m[2] == "+" else a - b if m[2] == "-" else a << (b & 31)
                return (marks, fixed & 0xFFFFFFFF if fixed >= 0 else fixed, here)
    if op == "+=" and len(own) == 1:
        a, b = old[own[0]][1], constant(right, old)
        if a is not None and b is not None:
            return (marks, a + b, here)
        if b is not None:
            return (marks, None, further(old[own[0]][2], b, here))
    if op == "&=" and re.fullmatch(NUMBER, right) and 0 <= number(right) <= 0xFFFF:
        return (frozenset(), None, here)
    return (marks, None, here)


OPPOSITE = {"<": ">=", ">=": "<", ">": "<=", "<=": ">", "==": "!=", "!=": "=="}
MIRROR = {"<": ">", ">": "<", "<=": ">=", ">=": "<=", "==": "==", "!=": "!="}


def compared(test):
    m = re.fullmatch(r"(-?-?[\w.]+) u?(<=|>=|==|!=|<|>) (-?[\w.]+)", test)
    return (m[1], m[2], m[3]) if m else None


def refined(state, step, way):
    if way is None or not step.test or step.test[0] == "rep":
        return state
    c = compared(step.test[1])
    if not c or c[0].startswith("--"):
        return state
    left, op, right = c
    if way is False:
        op = OPPOSITE[op]
    for a, how, b in ((left, op, right), (right, MIRROR[op], left)):
        if not re.fullmatch(r"r\d+", a) or how not in ("<", "<=", "=="):
            continue
        most = constant(b, state)
        if most is None or most > 0xFFFF:
            continue
        same = state[int(a[1:])][2]
        state = tuple((frozenset(), v[1], v[2]) if v[2] == same and same is not None or i == int(a[1:]) else v for i, v in enumerate(state))
    return state


class Function:
    def __init__(self, name, lines):
        self.name, self.nodes = name, graph(name, lines)
        self.steps = [Step(n, i) for i, n in enumerate(self.nodes)]
        self.before = {}
        self.leaves = CLEAN
        if self.nodes:
            self.flow()

    def flow(self):
        entry = tuple((frozenset({(r, "arg", "")}), None, ("arg", r)) if r < 4 else CLEAN for r in range(16))
        self.before = {0: entry}
        self.pre, self.out = {}, {}
        todo = [0]
        while todo:
            i = todo.pop()
            state = self.before[i]
            node, step = self.nodes[i], self.steps[i]
            pair = i and self.nodes[i - 1].paired and self.nodes[i - 1].at + self.nodes[i - 1].size == node.at
            old = self.pre.get(i, state) if pair else state
            new = list(state)
            for base, by in step.moves:
                extra = frozenset() if isinstance(by, int) or re.fullmatch(NUMBER, by) else old[int(by.strip()[1:])][0]
                fixed = old[base][1] + by if isinstance(by, int) and old[base][1] is not None else None
                step_by = by if isinstance(by, int) else number(by) if re.fullmatch(NUMBER, by) else None
                new[base] = (old[base][0] | extra, fixed, further(old[base][2], step_by, (node.at,)))
            for r, how in step.defs:
                if how == "load":
                    new[r] = (frozenset({(node.at, step.load[0] or "w", node.text)}), None, (node.at,))
                elif how == "set":
                    new[r] = value_of(step, node, new, old)
                elif how == "call":
                    new[r] = (frozenset({(step.call, "ret", "")}) if r == 0 else frozenset(), None, (node.at, r))
            new = tuple(new)
            if node.kind == "returns" or node.kind == "leaves":
                self.leaves = joined(self.leaves, new[0], ("end",))
            for to, way in node.next:
                go = refined(new, step, way)
                self.out[(i, to)] = go
                have = self.before.get(to)
                come = go if have is None else tuple(joined(a, b, (to, r)) for r, (a, b) in enumerate(zip(have, go)))
                changed = come != have
                if node.paired and to == i + 1:
                    was = self.pre.get(to)
                    now = old if was is None else tuple(joined(a, b, (to, r)) for r, (a, b) in enumerate(zip(was, old)))
                    changed |= now != was
                    self.pre[to] = now
                if changed:
                    self.before[to] = come
                    todo.append(to)

    def seen(self, i):
        pair = i and self.nodes[i - 1].paired
        return self.pre.get(i, self.before.get(i)) if pair else self.before.get(i)

    def loops(self):
        found = []

        def split(inside, cut):
            for part in components(inside, lambda n: [t for t, _ in self.nodes[n].next if t in inside and (n, t) not in cut]):
                heads = {t for n in self.before for t, _ in self.nodes[n].next if t in part and n not in part} | ({0} & part)
                heads = heads or {min(part)}
                back = {(n, t) for n in part for t, _ in self.nodes[n].next if t in heads}
                found.append((part, heads, back, len(found)))
                split(part, cut | back)
        split(set(self.before), frozenset())
        return found


def components(inside, follow):
    index, low, stack, on, out, count = {}, {}, [], set(), [], 0
    for root in sorted(inside):
        if root in index:
            continue
        work = [(root, iter(follow(root)))]
        index[root] = low[root] = count
        count += 1
        stack.append(root)
        on.add(root)
        while work:
            n, rest = work[-1]
            for t in rest:
                if t not in index:
                    index[t] = low[t] = count
                    count += 1
                    stack.append(t)
                    on.add(t)
                    work.append((t, iter(follow(t))))
                    break
                if t in on:
                    low[n] = min(low[n], index[t])
            else:
                work.pop()
                if work:
                    low[work[-1][0]] = min(low[work[-1][0]], low[n])
                if low[n] == index[n]:
                    part = set()
                    while True:
                        t = stack.pop()
                        on.discard(t)
                        part.add(t)
                        if t == n:
                            break
                    if len(part) > 1 or n in follow(n):
                        out.append(part)
    return out


def slot(text):
    m = re.fullmatch(r"sp(?:\+(\d+))?", text or "")
    return ("slot", int(m[1] or 0)) if m else None


def uses(step, node):
    text = node.text
    if step.call:
        return []
    if step.test:
        return regs(text.split("goto")[0])
    if step.store is not None:
        return regs(text)
    if step.load:
        return regs(step.load[1])
    return regs(step.right) + ([r for r, how in step.defs if how == "set"] if step.op != "=" else []) if hasattr(step, "right") else []


class Loop:
    def __init__(self, f, part, back, inner):
        self.f, self.part = f, part
        cut = self.cut = inner - back
        self.reach = self.reaching(cut)
        self.link()

    def reaching(self, cut):
        f, part = self.f, self.part
        came = {n: defaultdict(set) for n in part}
        todo = list(part)
        while todo:
            n = todo.pop()
            made = {r: {(n, r)} for r, _ in f.steps[n].defs}
            s = f.steps[n]
            if s.store is not None and slot(s.store):
                made[slot(s.store)] = {(n, "slot")}
            for t, _ in f.nodes[n].next:
                if t not in part or (n, t) in cut:
                    continue
                grown = False
                for r in set(came[n]) | set(made):
                    new = made.get(r, came[n].get(r, set()))
                    if not new <= came[t][r]:
                        came[t][r] |= new
                        grown = True
                if grown:
                    todo.append(t)
        return came

    def sources(self, n):
        f = self.f
        i = n - 1 if n and f.nodes[n - 1].paired and n - 1 in self.part else n
        return self.reach[i]

    def link(self):
        f = self.f
        self.on = {}
        for n in self.part:
            s = f.steps[n]
            came = self.sources(n)
            moved = {b for b, _ in s.moves}
            for r, how in s.defs:
                if how == "call":
                    self.on[(n, r)] = set()
                elif how == "move":
                    self.on[(n, r)] = set(came.get(r, ())) | {d for b, by in s.moves if b == r and not isinstance(by, int) for q in regs(by) for d in came.get(q, ())}
                elif how == "load":
                    place = slot(s.load[1])
                    self.on[(n, r)] = set(came.get(place, ())) if place else set()
                else:
                    self.on[(n, r)] = {d for q in uses(s, f.nodes[n]) for d in came.get(q, ())}
            if s.store is not None and slot(s.store):
                self.on[(n, "slot")] = {d for q in regs(f.nodes[n].text.split("=")[-1]) for d in came.get(q, ())}
        whole = set(self.on)
        self.steps = set()
        for part in components(whole, lambda d: [t for t in self.on[d] if t in whole]):
            if any(self.arithmetic(d) for d in part):
                self.steps |= part
        self.varying = set(self.steps)
        grown = True
        while grown:
            grown = False
            for d, on in self.on.items():
                if d not in self.varying and on & self.varying:
                    self.varying.add(d)
                    grown = True

    def arithmetic(self, d):
        n, r = d
        s = self.f.steps[n]
        if any(b == r for b, _ in s.moves):
            return True
        return r != "slot" and hasattr(s, "right") and (s.op != "=" or not re.fullmatch(r"r\d+", s.right.strip()))

    def moving(self, n, r):
        return bool(set(self.sources(n).get(r, ())) & self.varying) or any(b == r for b, _ in self.f.steps[n].moves)

    def chain(self, n, r):
        todo, seen = list(self.sources(n).get(r, ())) + ([(n, r)] if any(b == r for b, _ in self.f.steps[n].moves) else []), set()
        while todo:
            d = todo.pop()
            if d not in seen and d in self.varying:
                seen.add(d)
                todo += self.on.get(d, ())
        return seen & self.steps

    def goes_round(self, without):
        rest = self.part - without
        return bool(components(rest, lambda k: [t for t, _ in self.f.nodes[k].next if t in rest and (k, t) not in self.cut]))

    def moves_when_it_stores(self, n, r, stores):
        rest = self.part - {d[0] for d in self.chain(n, r) if self.arithmetic(d)}
        return not any(part & set(stores) for part in map(set, components(rest, lambda k: [t for t, _ in self.f.nodes[k].next if t in rest and (k, t) not in self.cut])))

    def from_its_start(self, n, r, end):
        root = away(end)[0]
        if root is None:
            return False
        comes = [self.f.out[e] for e in self.f.out if e[1] in self.part and e[0] not in self.part]
        return any(comes and all(away(state[q][2])[0] == root for state in comes) for q in {d[1] for d in self.chain(n, r)} if q != "slot")

    def falling(self, n, r):
        todo, seen, down, up = list(self.sources(n).get(r, ())) + ([(n, r)] if any(b == r for b, _ in self.f.steps[n].moves) else []), set(), False, False
        while todo:
            d = todo.pop()
            if d in seen or d not in self.varying:
                continue
            seen.add(d)
            todo += self.on.get(d, ())
            s, text = self.f.steps[d[0]], self.f.nodes[d[0]].text
            if d not in self.steps:
                continue
            for b, by in s.moves:
                if b == d[1]:
                    down |= isinstance(by, int) and by < 0 or not isinstance(by, int) and by.startswith("-")
                    up |= isinstance(by, int) and by > 0 or not isinstance(by, int) and not by.startswith("-")
            if hasattr(s, "right") and self.arithmetic(d):
                minus = bool(re.search(r"\+= -|\+ -\d|-= | - ", text))
                down |= minus
                up |= not minus
        return down, up


def look(functions_of):
    rows, quiet = [], []
    for name, f in functions_of.items():
        found = f.loops()
        for part, heads, back, _ in found:
            inner = {e for p, _, b, _ in found if p < part for e in b}
            loop = Loop(f, part, back, inner)
            stores = []
            for n in sorted(part):
                s = f.steps[n]
                if s.store is not None and any(loop.moving(n, r) for r in regs(s.store.split("~")[0])) | any(b == r for b, _ in s.moves for r in regs(s.store)):
                    stores.append(n)
                elif s.call and any(set(loop.sources(n).get(r, ())) & loop.varying for r in range(4)):
                    stores.append(n)
            if not stores:
                continue
            counts = []
            for n in sorted(part):
                s, node = f.steps[n], f.nodes[n]
                if node.counter is not None and node.counter not in part and node.counter + 1 == min(part):
                    marks = frozenset().union(*(f.seen(node.counter)[r][0] for r in regs(f.nodes[node.counter].text)[-1:]), frozenset())
                    counts.append((node.counter, marks, frozenset(), frozenset(), True, n))
                    continue
                if not s.test or s.test[0] == "rep":
                    continue
                if all(t in part for t, _ in node.next):
                    continue
                c = compared(s.test[1])
                if not c:
                    continue
                state = f.seen(n)
                sides = []
                for side in (c[0], c[2]):
                    m = re.fullmatch(r"(?:--)?r(\d+)", side)
                    sides.append((int(m[1]), loop.moving(n, int(m[1])), state[int(m[1])][0]) if m else (None, False, frozenset()))
                (a, va, ma), (b, vb, mb) = sides
                if not va and not vb:
                    continue
                stays = {way for t, way in node.next if t in part}
                op = c[1] if stays == {True} else OPPOSITE[c[1]]
                here = {f.nodes[k].at for k in part}
                same, held = ma & mb, frozenset()
                still = False
                if va and vb:
                    marks = (ma | mb) - same
                else:
                    r, mine, other, op = (a, ma, mb, op) if va else (b, mb, ma, MIRROR[op])
                    if op in ("<", "<="):
                        marks = other - mine
                    elif op in (">", ">="):
                        marks = mine - other
                    elif loop.falling(n, r)[1]:
                        held = frozenset(m for m in mine - other if m[0] in here)
                        marks = (other - mine) | (mine - other - held)
                    else:
                        marks = mine - other
                    still = not loop.moves_when_it_stores(n, r, stores)
                    if loop.from_its_start(n, r, state[b if va else a][2] if (b if va else a) is not None else None):
                        marks = same = held = frozenset()
                counts.append((n, marks, held, same if not marks and not held else frozenset(), not still, n))
            (rows if counts else quiet).append((name, f, min(part), loop, stores, counts))
    return rows, quiet


def resolved(marks, name, fs, calls, seen=frozenset()):
    out = set()
    for a, kind, text in marks:
        if kind == "arg":
            if (name, a) in seen:
                continue
            if name not in calls:
                out.add((0, "w", f"argument {a}, no caller is known", name))
            for caller, n in calls.get(name, ()):
                state = fs[caller].seen(n)
                if state:
                    out |= {(x, k, t, w) for x, k, t, w in resolved(state[a][0], caller, fs, calls, seen | {(name, a)})}
        elif kind == "ret":
            if a in fs and ("ret", a) not in seen:
                out |= resolved(fs[a].leaves[0], a, fs, calls, seen | {("ret", a)})
            elif a not in fs:
                out.add((0, "w", f"the answer of {a}", name))
        else:
            out.add((a, kind, text, name))
    return out


def reads(dis, reach, indirect, strange=None):
    bodies, fs = functions(dis), {}
    for n in sorted(reach):
        if bodies.get(n):
            try:
                fs[n] = Function(n, bodies[n])
            except SystemExit as why:
                if strange is None:
                    raise
                strange.append(str(why))
    calls = defaultdict(list)
    for name, f in fs.items():
        for i, s in enumerate(f.steps):
            if s.call and i in f.before:
                for to in [s.call] if s.call != "?" else indirect.get(name, []):
                    calls[to].append((name, i))
    rows, quiet = look(fs)
    wide, narrow, places, alike = [], [], [], []
    for name, f, low, loop, stores, counts in rows:
        judged_ends = [(n, *(resolved(m, name, fs, calls) for m in marks), moves, cuts) for n, *marks, moves, cuts in counts]
        if not loop.goes_round({c[5] for c in judged_ends if c[4] and not any(c[1:4])}):
            continue
        alone = [c for c in judged_ends if not loop.goes_round({c[5]})]
        if not alone or not any(any(c[1:4]) for c in alone):
            quiet.append((name, f, low, loop, stores, None))
            continue
        n, ends, held, same, *_ = min((c for c in alone if any(c[1:4])), key=lambda c: (len(c[1]), len(c[2])))
        big = {e for e in ends if e[1] != "b"}
        if big:
            wide.append((name, f, low, n, stores, big))
        elif ends:
            narrow.append((name, f, low, n, stores, ends))
        elif held:
            places.append((name, f, low, n, stores, held))
        elif same:
            alike.append((name, f, low, n, stores, same))
    return fs, wide, narrow, places, alike, quiet


def told(fs, rows):
    lines = []
    for name, f, low, n, stores, ends in sorted(rows, key=lambda r: (r[0], r[2])):
        start = f.nodes[0].at
        lines.append(f"{name}+{f.nodes[low].at - start:#x} at {f.nodes[low].at:x}: ends by '{f.nodes[n].text}' at {f.nodes[n].at:x}; writes " + ", ".join(f"{f.nodes[s].at:x} '{f.steps[s].call and 'call ' + f.steps[s].call or f.nodes[s].text}'" for s in stores[:4]) + (f" and {len(stores) - 4} more" if len(stores) > 4 else ""))
        for at, kind, text, where in sorted(ends, key=lambda e: (e[3], e[0])):
            g = fs.get(where)
            lines.append(f"    the end comes from {where}+{at - g.nodes[0].at:#x} at {at:x}: {text} ({'own stack' if '[sp' in text else 'memory'})" if at else f"    the end comes from {text} in {where}")
    return lines


SAMPLES = {
    "a count read from memory": (True, ["r3 = [r0+8]", "HEAD[r1++=4] = r2", "if (--r3 != 0) goto HEAD"]),
    "a count read back from the stack": (True, ["[sp+4] = r2", "r3 = 0", "HEADr2 = [sp+4]", "[r1++=4] = r0", "r3 += 1", "if (r3 < r2) goto HEAD"]),
    "a count bounded before it is put on the stack": (True, ["r2 = [r0+8]", "r3 = 32", "r2 = umin(r2, r3)", "[sp+4] = r2", "r3 = [sp+4]", "HEAD[r1++=4] = r0", "if (--r3 != 0) goto HEAD"]),
    "an end behind a pointer": (True, ["r3 = [r0+8]", "r3 = r3 << 2", "r3 += r1", "HEAD[r1++=4] = r2", "if (r1 != r3) goto HEAD"]),
    "a hardware loop with a count from memory": (True, ["r3 = [r0+8]", "rep 4 r3 {", "[r1++=4] = r2", "r2 += 1", "}"]),
    "a mask which bounds nothing": (True, ["r3 = [r0+8]", "r3 = r3 & 0xFFFFFFFC", "HEAD[r1++=4] = r2", "r3 += -4", "if (r3 != 0) goto HEAD"]),
    "a count in the program": (False, ["r3 = 32", "HEAD[r1++=4] = r2", "if (--r3 != 0) goto HEAD"]),
    "a smaller of two after the load": (False, ["r3 = [r0+8]", "r5 = 32", "r3 = umin(r3, r5)", "HEAD[r1++=4] = r2", "if (--r3 != 0) goto HEAD"]),
    "a comparison after the load": (False, ["r3 = [r0+8]", "if (r3 > 32) {", "r3 = 32", "}", "HEAD[r1++=4] = r2", "if (--r3 != 0) goto HEAD"]),
    "a mask after the load": (False, ["r3 = [r0+8]", "r3 = r3 & 63", "HEAD[r1++=4] = r2", "if (--r3 != 0) goto HEAD"]),
    "a hardware loop with a bounded count": (False, ["r3 = [r0+8]", "r3 = r3 & 63", "rep 4 r3 {", "[r1++=4] = r2", "r2 += 1", "}"]),
    "a second end in the program": (False, ["r3 = [r0+8]", "r4 = 0", "HEADif (r4 >= 32) goto OUT", "[r1++=4] = r2", "r4 += 1", "if (r4 < r3) goto HEAD"]),
    "a second end read from memory": (True, ["r3 = [r0+8]", "r4 = 0", "HEADr5 = [sp+8]", "if (r4 >= r5) goto OUT", "[r1++=4] = r2", "r4 += 1", "if (r4 < r3) goto HEAD"]),
    "a second end a constant behind the start": (False, ["r1 = [r0+4]", "r3 = [r0+8]", "r4 = r1 + 128", "HEADif (r1 == r4) goto OUT", "[r1++=4] = r2", "if (--r3 != 0) goto HEAD"]),
    "a second end behind the start, read again inside": (True, ["r1 = [r0+4]", "r3 = [r0+8]", "r4 = r1 + 128", "[sp+4] = r4", "HEADr4 = [sp+4]", "if (r1 == r4) goto OUT", "[r1++=4] = r2", "if (--r3 != 0) goto HEAD"]),
    "a second end which one way round leaves out": (True, ["r3 = [r0+8]", "r4 = 0", "HEAD[r1++=4] = r2", "r4 += 1", "if (r2 == 0) {", "if (r4 >= 32) goto OUT", "}", "if (--r3 != 0) goto HEAD"]),
    "a loop which only reads": (False, ["r3 = [r0+8]", "HEADr2 = [r1++=4]", "if (--r3 != 0) goto HEAD"]),
}


def judged():
    bad = []
    for name, (red, program) in SAMPLES.items():
        lines, at, head = ["sample:"], 0x1000, 0
        for text in program + ["rts"]:
            if text == "}":
                lines.append("\t}")
                continue
            if text.startswith("HEAD"):
                head, text = at, text[4:]
            lines.append(f" {at:x}:    00 00 00 00 \t" + text.replace("goto HEAD", f"goto -4 <sample+0x0 : {head:x} >").replace("goto OUT", f"goto 4 <sample+0x0 : {0x1000 + 4 * sum(t != '}' for t in program):x} >"))
            at += 4
        _, wide, *rest = reads("\n".join(lines), {"sample"}, {})
        if (len(wide) == 1) != red or any(rest):
            bad.append(name)
    print(f"== {len(SAMPLES)} samples of this check, {sum(red for red, _ in SAMPLES.values())} of them red: " + ("NOT AS THEY SHOULD BE: " + ", ".join(bad) if bad else "all as they should be"))
    return not bad


HELP = """IMAGE is one of two things:
  a file: any listing of code with its symbols, as the chip's own objdump -d writes it, for example bench.dis;
          without --from every function in it is looked at; calls through a register are not followed there,
          so name the functions they reach with --from as well
  a folder: the build folder of a package, with melodee.dis and melodee_audio.ll; all the second core can reach is looked at

A loop counts as bounded when every way round it passes a comparison which leaves it, of a count that moves in each round which stores, with
  a constant, or a value bounded in a register after it was read from memory, or
  the start of that count plus a constant, both in registers and not read again inside the loop.

It ends with 0 for an empty first list, 1 for loops found or a function asked for with --from and not understood, 2 for something asked for and not found, 3 if its own samples come out wrong."""


def called(dis, roots):
    bodies = functions(dis)
    code = {name for name, lines in bodies.items() if any(LINE.match(line) for line in lines)}
    if not roots:
        return code
    todo, came = list(roots), set()
    while todo:
        name = todo.pop()
        if name in came:
            continue
        if name not in code:
            raise SystemExit(f"no function {name} in this listing")
        came.add(name)
        todo += [to for line in bodies[name] for to in re.findall(r"\b(?:call|goto) -?\d+ <([\w.]+)", line) if to in code]
    return came


def main():
    parser = argparse.ArgumentParser(formatter_class=argparse.RawDescriptionHelpFormatter, description="Lists loops which store through a rising pointer and whose end was read from memory and not bounded in a register afterwards.", epilog=HELP)
    parser.add_argument("image", type=Path, help="any listing with symbols, or the build folder of a package")
    parser.add_argument("--from", dest="roots", action="append", default=[], metavar="FUNCTION", help="with a listing: look only at this function and all it calls; may be given more than once")
    parser.add_argument("--must", action="append", default=[], metavar="FUNCTION+0xOFFSET", help="end with 2 if this load is not found as the end of a loop")
    a = parser.parse_args()
    if not judged():
        return 3
    if a.image.is_dir():
        strange = None
        import image
        dis, ir = (a.image / "melodee.dis").read_text(), (a.image / "melodee_audio.ll").read_text()
        report = image.stack_budget.analyze(ir, dis, image.TOOLS.parent / "firmware/src")
        reach, indirect = image.Image(dis, ir, report).reach["far"], report["indirect"]
    else:
        dis, indirect, strange = a.image.read_text(errors="replace"), {}, []
        reach = called(dis, a.roots)
    fs, wide, narrow, places, alike, quiet = reads(dis, reach, indirect, strange)
    if not fs:
        raise SystemExit("no function with code in this listing")
    print(f"== loops which store through a rising pointer and end at a value read from memory: {len(wide)} in {len(fs)} functions")
    print("\n".join(told(fs, wide)))
    print(f"== the same with an end read as one byte, 255 pieces at most: {len(narrow)}")
    print("\n".join(told(fs, narrow)))
    print(f"== the end stands in the program, but the place itself is read back from memory and compared by !=: {len(places)}")
    print("\n".join(told(fs, places)))
    print(f"== place and end come from the same word, to be read by hand: {len(alike)}")
    print("\n".join(told(fs, alike)))
    print(f"== loops with such a store in which no count is found: {len(quiet)}")
    for name, f, low, head, stores, _ in quiet:
        print(f"{name}+{f.nodes[low].at - f.nodes[0].at:#x} at {f.nodes[low].at:x}: writes {f.nodes[stores[0]].at:x} '{f.nodes[stores[0]].text}'")
    if strange is not None:
        print(f"== functions not understood and so not looked at: {len(strange)}")
        print("\n".join(strange))
    ends = {f"{where}+{at - fs[where].nodes[0].at:#x}" for row in wide for at, _, _, where in row[5] if at}
    for one in a.must:
        if one not in ends:
            print("NOT FOUND", one)
            return 2
    return bool(wide or a.roots and strange)


if __name__ == "__main__":
    sys.exit(main())
