#!/usr/bin/env python3
"""Derive a machine readable material description for every model shader of the game.

Why: the native renderer draws models with hand written HLSL. To feed it, every compiled model
shader has to be described by what it does, not by its registers: what each vertex input is, what
each interpolator carries, what each texture slot is used for and which material switches it
needs. None of this is stored in the game data (the shaders carry no constant table and no
names), so it is read from the shaders themselves. See docs/re/material_table.md for the output
format and the findings, docs/re/shaders.md for the material system.

Inputs
  * shader_dump/manifest.csv and the containers it lists (tools/dump_shaders.py). The containers
    give the vertex fetch instructions (format, signedness, swizzle, stride) and the hash.
  * the HLSL decompiled from those containers by tools/xenos_to_hlsl.py, same relative paths with
    .hlsl. The HLSL is evaluated symbolically (see Evaluator) to follow every value from the
    vertex inputs or interpolators to the outputs and texture fetches.
  * materials.json from tools/truenative/re/scan_materials.py: which models and techniques use
    each shader and the names of the constants each model binds. It names the registers and
    pairs every pixel shader with the vertex shaders of the same technique, so texture
    coordinates can be traced back to UV sets.

How
  1. Every shader's HLSL is parsed and run symbolically (Evaluator): each register component
     becomes a node of an expression graph (Dag) whose leaves are vertex inputs, interpolators,
     constants and texture fetches; branches become select nodes.
  2. Vertex shaders (VertexAnalysis): input roles from the semantic plus the data flow (what
     feeds a0 is a bone index, what multiplies a relative constant read is a bone weight, two
     components travelling into one interpolator are a UV set); each output component is named
     by its inputs and the matrix rows it goes through.
  3. Pixel shaders (PixelAnalysis): the colour output is expanded into a sum of products and
     each product labelled (diffuse, ambient, specular, ramp, ...). A texture's role follows from
     how it is addressed (cube, N.V lookup, x*2-1 normal map) and from the products it
     appears in. Texture coordinates are traced to UV sets through the paired vertex shaders.

Output
  One JSON file: {"format", "description", "summary", "outside_uber", "vertex_shaders":
  {hash: ...}, "pixel_shaders": {hash: ...}}, one line per shader. Hashes are the 64 bit keys
  src/gpu/guest_shaders.cpp computes at run time (scan_materials.runtime_hash), 16 uppercase hex digits. The format
  is described in docs/re/material_table.md.

Usage
  python tools/truenative/re/material_table.py --hlsl <dir from xenos_to_hlsl.py>
         --materials <materials.json> [--dump shader_dump]
         [--out data/materials/model_shaders.json] [--explain HASH ...]
  --explain prints the texture roles and the labelled colour products of the named pixel
  shaders, for checking a result against the HLSL by hand. The output does not depend on the
  Python hash seed. Needs the xxhash package (pip install xxhash), through
  scan_materials.runtime_hash.
"""
import argparse
import collections
import csv
import json
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", "..", ".."))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(ROOT, "tools"))
sys.dont_write_bytecode = True  # importing the sibling tools should not leave __pycache__ folders
from scan_materials import runtime_hash  # noqa: E402
import xenos_to_hlsl as xenos  # noqa: E402

FORMAT_VERSION = 1

XENOS_FORMATS = {6: "8_8_8_8", 7: "2_10_10_10", 25: "16_16", 26: "16_16_16_16", 31: "16_16_FLOAT", 32: "16_16_16_16_FLOAT", 33: "32", 34: "32_32", 35: "32_32_32_32", 36: "32_FLOAT", 37: "32_32_FLOAT", 38: "32_32_32_32_FLOAT", 57: "32_32_32_FLOAT"}
STREAM0_FETCH_CONST = 95  # the declaration's stream 0; stream k uses fetch constant 95 - k

# Registers the engine writes outside the per model constant tables (docs/re/models.md 4.1, 4.2).
VS_FIXED = {0: "worldviewprojection[0]", 1: "worldviewprojection[1]", 2: "worldviewprojection[2]", 3: "worldviewprojection[3]", 4: "skinparams", 5: "furshellparams", 6: "blendshapeweights[0]", 7: "blendshapeweights[1]", 253: "furprepassparams"}
PS_FIXED = {255: "furshellblend"}
PS_BOOLS = {128: "b0_grayscale", 129: "b1_envcube", 130: "b2_secondpointlight", 131: "b3_fadeshadowborder", 132: "b4_tonecurve"}
VS_BOOLS = {0: "b0_furtipsvalid"}
GLOBAL_SAMPLERS = {10: "light_texture", 11: "cube_shadow", 12: "scene_depth", 13: "scene_colour", 14: "shadow", 15: "shadow", 20: "spot_projector", 21: "spot_projector"}
LIGHT_DIRECTION_NAMES = ("unitgloballightdirectionws", "unitgloballightdirection", "extradirectional", "directionallightdir")


# ---------------------------------------------------------------- inputs

def load_shaders(dump_dir, hlsl_dir):
    """Every unique asset shader container: {hash: (relative path, blob, hlsl text)}."""
    with open(os.path.join(dump_dir, "manifest.csv")) as f:
        rows = list(csv.reader(f))[1:]
    seen_files = set()
    shaders = {}
    for row in rows:
        rel = row[5]
        if not rel or rel == "UNRESOLVED" or not rel.startswith("assets") or rel in seen_files:
            continue
        seen_files.add(rel)
        with open(os.path.join(dump_dir, rel), "rb") as f:
            blob = f.read()
        h = runtime_hash(blob)
        hlsl = os.path.join(hlsl_dir, os.path.splitext(rel)[0] + ".hlsl")
        if h in shaders or not os.path.exists(hlsl):
            continue
        with open(hlsl) as f:
            shaders[h] = (rel.replace("\\", "/"), blob, f.read())
    return shaders


def load_materials(path):
    """Per shader: register names (by register, a Counter of names), technique counts, model
    references, and the vertex shaders each pixel shader is drawn with (same model, same
    technique)."""
    names = collections.defaultdict(lambda: collections.defaultdict(collections.Counter))
    techniques = collections.defaultdict(collections.Counter)
    refs = collections.Counter()
    partners = collections.defaultdict(collections.Counter)
    with open(path) as f:
        records = json.load(f)
    done = set()
    for rec in records:
        if rec["tag"] in done:
            continue
        done.add(rec["tag"])
        tables = {"vs": rec["vs_constants"], "ps": rec["ps_constants"]}
        by_tech = collections.defaultdict(lambda: {"vs": set(), "ps": set()})
        for kind, _, tech, h in rec["shaders"]:
            refs[h] += 1
            tname = rec["techniques"][tech] if tech is not None and tech < len(rec["techniques"]) else "?"
            techniques[h][tname] += 1
            by_tech[tech][kind].add(h)
            for name, count, reg in tables[kind]:
                for i in range(count):
                    names[h][reg + i][name if count == 1 else "%s[%d]" % (name, i)] += 1
        for group in by_tech.values():
            for ps in sorted(group["ps"]):
                for vs in sorted(group["vs"]):
                    partners[ps][vs] += 1
    return names, techniques, refs, partners


# ---------------------------------------------------------------- vertex fetch instructions

def vertex_fetches(blob):
    """Decode every vfetch of a vertex shader container straight from the microcode:
    {(fetch const, offset dwords): {...}}, in fetch order. The decompiled HLSL drops the
    signedness, normalisation and stride, which the native vertex layout needs."""
    c = xenos.Container(blob)
    out = {}
    last_const, last_stride = None, None
    for cf in xenos.decode_cf(c.ucode):
        if cf.op not in xenos.EXEC_OPS:
            continue
        for i in range(cf.count):
            addr = cf.address + i
            if not (cf.sequence >> (2 * i)) & 1 or addr * 3 + 2 >= len(c.ucode):
                continue
            w0, w1, w2 = c.ucode[addr * 3:addr * 3 + 3]
            if w0 & 0x1F != 0:
                continue
            const = ((w0 >> 20) & 0x1F) * 3 + ((w0 >> 25) & 3)
            mini = (w1 >> 30) & 1
            if mini and last_const is not None:
                const, stride = last_const, last_stride
            else:
                stride = w2 & 0xFF
                last_const, last_stride = const, stride
            key = (const, (w2 >> 8) & 0x7FFFFF)
            fmt = (w1 >> 16) & 0x3F
            entry = out.setdefault(key, {
                "fetch_const": const, "offset_dwords": key[1], "stride_dwords": stride, "format": fmt,
                "format_name": XENOS_FORMATS.get(fmt, "fmt%d" % fmt), "signed": bool((w1 >> 12) & 1),
                "integer": bool((w1 >> 13) & 1), "exp_adjust": xenos.sext((w1 >> 24) & 0x3F, 6), "swizzles": []})
            swz = "%04o" % (w1 & 0xFFF)
            if swz not in entry["swizzles"]:
                entry["swizzles"].append(swz)
            entry.setdefault("_addresses", []).append(addr)
    return out


def vertex_semantics(blob, fetches):
    """Usage and usage index of every fetched element: {(fetch const, offset): (usage, index)},
    plus how the pairing was made.

    The container lists the shader's input semantics with an instruction address each, and
    tools/xenos_to_hlsl.py pairs them by that address. In about a fifth of the game's vertex
    shaders that pairing contradicts the fetch instructions themselves (a COLOR fetched as
    16_16_FLOAT at the offset of the first UV set, while the 8_8_8_8 fetch sits where the
    declaration puts COLOR0), and the data flow shows the fetch instructions are right: the
    16_16_FLOAT element goes to the UV interpolator. So the pairing is rebuilt from the
    declaration order of ndVertexShader_Init (docs/re/models.md 6.2): on stream 0, POSITION0,
    NORMAL0, BINORMAL0, TANGENT0 first, then the COLOR elements on the 8_8_8_8 normalised
    fetches and the TEXCOORD elements on the rest, each in offset order; POSITIONn on the
    further streams in stream order. When the counts do not fit, the container's pairing is
    kept."""
    c = xenos.Container(blob)
    elements = []
    for _, u, i in c.vertex_elements:  # a tessellated shader lists every element once per corner
        e = (xenos.USAGES[u] if u < len(xenos.USAGES) else "ATTR%d" % u, i)
        if e not in elements:
            elements.append(e)
    by_address = {}
    for key, f in fetches.items():
        for a in f["_addresses"]:
            by_address[a] = key
    table = {}
    for a, u, i in c.vertex_elements:
        if a in by_address:
            table[by_address[a]] = (xenos.USAGES[u] if u < len(xenos.USAGES) else "ATTR%d" % u, i)
    if len(elements) != len(fetches):
        return table, "container"
    stream0 = sorted((k for k in fetches if k[0] == STREAM0_FETCH_CONST), key=lambda k: k[1])
    others = sorted((k for k in fetches if k[0] != STREAM0_FETCH_CONST), key=lambda k: -k[0])
    fixed = [e for e in (("POSITION", 0), ("NORMAL", 0), ("BINORMAL", 0), ("TANGENT", 0)) if e in elements]
    colors = sorted(e for e in elements if e[0] == "COLOR")
    texcoords = sorted(e for e in elements if e[0] == "TEXCOORD")
    extra_positions = sorted(e for e in elements if e[0] == "POSITION" and e[1] > 0)
    if len(fixed) + len(colors) + len(texcoords) + len(extra_positions) != len(elements):
        return table, "container"
    if len(extra_positions) != len(others) or len(stream0) != len(fixed) + len(colors) + len(texcoords):
        return table, "container"
    out = dict(zip(stream0, fixed))
    rest = stream0[len(fixed):]
    color_slots = [k for k in rest if fetches[k]["format"] == 6 and not fetches[k]["integer"]]
    if len(color_slots) != len(colors):
        return table, "container"
    out.update(zip(color_slots, colors))
    out.update(zip([k for k in rest if k not in color_slots], texcoords))
    out.update(zip(others, extra_positions))
    return out, ("declaration_order" if out != table else "container")


# ---------------------------------------------------------------- symbolic DAG

class Dag:
    """Hash consed expression nodes. Every value of the shader is a node id; a register is four
    of them. Node tuples:
      ('lit', value)                      literal
      ('in', name, comp)                  vertex input vN / interpolator iN, raw component
      ('c', reg, comp)                    float constant
      ('crel', base, comp, a0)            c[base + a0], a0 a node id (bone palette)
      ('bool', n)                         bool constant (Xenos numbering, PS 128..)
      ('tex', slot, dim, coords, comp)    texture fetch result, coords a tuple of node ids
      ('op', name, args)                  any other operation
      ('phi', cond, a, b)                 a when cond else b (branches, predicates)"""

    def __init__(self):
        self.nodes = []
        self.ids = {}
        self._leaves = {}

    def add(self, node):
        i = self.ids.get(node)
        if i is None:
            i = self.ids[node] = len(self.nodes)
            self.nodes.append(node)
        return i

    def lit(self, v):
        return self.add(("lit", float(v)))

    def is_lit(self, i, value=None):
        n = self.nodes[i]
        return n[0] == "lit" and (value is None or n[1] == value)

    def op(self, name, *args):
        lits = [self.nodes[a][1] for a in args if self.nodes[a][0] == "lit"]
        if name == "neg" and len(lits) == 1:
            return self.lit(-lits[0])
        if name == "mul":
            if any(self.is_lit(a, 0.0) for a in args):
                return self.lit(0.0)
            rest = [a for a in args if not self.is_lit(a, 1.0)]
            if len(rest) == 1:
                return rest[0]
        if name == "add":
            rest = [a for a in args if not self.is_lit(a, 0.0)]
            if len(rest) == 1:
                return rest[0]
        if name in ("abs", "saturate", "sat") and len(args) == 1 and lits:
            return self.lit(abs(lits[0]) if name == "abs" else min(max(lits[0], 0.0), 1.0))
        return self.add(("op", name, tuple(args)))

    def phi(self, cond, a, b):
        if a == b:
            return a
        if self.nodes[cond][0] == "lit":
            return a if self.nodes[cond][1] else b
        return self.add(("phi", cond, a, b))

    def leaves(self, i):
        """All leaves a node depends on (not through texture coordinates or a0)."""
        out = self._leaves.get(i)
        if out is not None:
            return out
        stack, order = [i], []
        while stack:
            j = stack.pop()
            if j in self._leaves:
                continue
            order.append(j)
            for k in self.children(j, through_coords=False):
                if k not in self._leaves:
                    stack.append(k)
        for j in reversed(order):
            if j in self._leaves:
                continue
            n = self.nodes[j]
            kids = self.children(j, through_coords=False)
            if not kids:
                acc = frozenset() if n[0] == "lit" else frozenset([j])
            else:
                acc = frozenset([j]) if n[0] in ("tex", "crel") else frozenset()
                for k in kids:
                    acc = acc | self._leaves.get(k, frozenset())
            self._leaves[j] = acc
        return self._leaves[i]

    def children(self, i, through_coords=True):
        n = self.nodes[i]
        if n[0] == "op":
            return n[2]
        if n[0] == "phi":
            return (n[1], n[2], n[3])
        if n[0] == "tex":
            return n[3] if through_coords else ()
        if n[0] == "crel":
            return (n[3],) if through_coords else ()
        return ()

    def walk(self, roots, through_coords=True):
        """Every node reachable from roots."""
        seen, stack = set(), list(roots)
        while stack:
            j = stack.pop()
            if j in seen:
                continue
            seen.add(j)
            stack.extend(self.children(j, through_coords))
        return seen

    def text(self, i, depth=6):
        """A readable rendering of a node, for --explain and descriptions."""
        n = self.nodes[i]
        if n[0] == "lit":
            return "%g" % n[1]
        if n[0] == "in":
            return "%s.%s" % (n[1], "xyzw"[n[2]])
        if n[0] == "c":
            return "c%d.%s" % (n[1], "xyzw"[n[2]])
        if n[0] == "crel":
            return "c[%d+a0].%s" % (n[1], "xyzw"[n[2]])
        if n[0] == "bool":
            return "b%d" % n[1]
        if depth <= 0:
            return "..."
        if n[0] == "tex":
            return "t%d(%s).%s" % (n[1], ",".join(self.text(k, depth - 1) for k in n[3]), "xyzw"[n[4]])
        if n[0] == "phi":
            return "(%s ? %s : %s)" % (self.text(n[1], depth - 1), self.text(n[2], depth - 1), self.text(n[3], depth - 1))
        args = [self.text(k, depth - 1) for k in n[2]]
        sym = {"add": " + ", "mul": " * ", "sub": " - ", "div": " / "}.get(n[1])
        if sym:
            return "(" + sym.join(args) + ")"
        if n[1] == "neg":
            return "-" + args[0]
        return "%s(%s)" % (n[1], ", ".join(args))


# ---------------------------------------------------------------- HLSL expression parser

TOKEN_RE = re.compile(r"\s*(0x[0-9A-Fa-f]+|\d+\.\d*(?:[eE][-+]?\d+)?|\d+(?:[eE][-+]?\d+)?|[A-Za-z_]\w*|==|!=|<=|>=|&&|\|\||[-+*/?:<>!()\[\],.])")
SWIZZLE = {"x": 0, "y": 1, "z": 2, "w": 3, "r": 0, "g": 1, "b": 2, "a": 3}
CAST_TYPES = {"int", "uint", "float", "bool"}
COMPONENTWISE_FUNCS = {"saturate", "abs", "sqrt", "rsqrt", "log2", "exp2", "floor", "frac", "round", "trunc", "ceil", "sin", "cos", "max", "min", "clamp", "isinf", "xe_clamp_inf", "xe_clamp_neg_inf", "xe_flush_inf", "select", "any", "asfloat", "step", "lerp"}


def tokenize(s):
    out, pos = [], 0
    s = s.strip()
    while pos < len(s):
        m = TOKEN_RE.match(s, pos)
        if not m:
            raise ValueError("cannot tokenize %r at %d" % (s, pos))
        out.append(m.group(1))
        pos = m.end()
    return out


class Value:
    """A parsed sub expression: a vector of node ids, or a texture object."""

    def __init__(self, comps=None, texture=None):
        self.comps = comps
        self.texture = texture


class Evaluator:
    """Runs one decompiled shader symbolically. State maps a variable name (r0, xe_v, xe_ps,
    o3 for xe_o[3], oC0 for xe_oC[0], position, xe_p0, xe_a0, ...) to four node ids."""

    def __init__(self, dag, texture_dims):
        self.dag = dag
        self.texture_dims = texture_dims  # {"t3": (3, dim)}
        self.state = {}
        self.cond_stack = []
        self.fetches = []  # (tex node of comp 0, slot, dim, coords, path conditions)
        self.kills = []
        self.zero = dag.lit(0.0)

    # --- expressions -----------------------------------------------------------------------

    def parse(self, text):
        self.toks = tokenize(text)
        self.pos = 0
        v = self.ternary()
        if self.pos != len(self.toks):
            raise ValueError("trailing tokens in %r" % text)
        return v

    def peek(self, k=0):
        return self.toks[self.pos + k] if self.pos + k < len(self.toks) else None

    def take(self, expect=None):
        t = self.toks[self.pos]
        if expect is not None and t != expect:
            raise ValueError("expected %r got %r" % (expect, t))
        self.pos += 1
        return t

    def zip(self, name, *vals):
        n = max(len(v.comps) for v in vals)
        if any(len(v.comps) not in (1, n) for v in vals):
            n = min(len(v.comps) for v in vals if len(v.comps) > 1)
        cols = []
        for i in range(n):
            cols.append(self.dag.op(name, *[v.comps[0] if len(v.comps) == 1 else v.comps[i] for v in vals]))
        return Value(cols)

    def ternary(self):
        c = self.logic_or()
        if self.peek() == "?":
            self.take()
            a = self.ternary()
            self.take(":")
            b = self.ternary()
            n = max(len(c.comps), len(a.comps), len(b.comps))
            pick = lambda v, i: v.comps[0] if len(v.comps) == 1 else v.comps[min(i, len(v.comps) - 1)]
            return Value([self.dag.phi(pick(c, i), pick(a, i), pick(b, i)) for i in range(n)])
        return c

    def logic_or(self):
        v = self.logic_and()
        while self.peek() == "||":
            self.take()
            v = self.zip("or", v, self.logic_and())
        return v

    def logic_and(self):
        v = self.compare()
        while self.peek() == "&&":
            self.take()
            v = self.zip("and", v, self.compare())
        return v

    def compare(self):
        v = self.additive()
        ops = {"<": "lt", ">": "gt", "<=": "le", ">=": "ge", "==": "eq", "!=": "ne"}
        while self.peek() in ops:
            v = self.zip(ops[self.take()], v, self.additive())
        return v

    def additive(self):
        v = self.multiplicative()
        while self.peek() in ("+", "-"):
            op = self.take()
            rhs = self.multiplicative()
            if op == "-":
                rhs = Value([self.dag.op("neg", c) for c in rhs.comps])
            v = self.zip("add", v, rhs)
        return v

    def multiplicative(self):
        v = self.unary()
        while self.peek() in ("*", "/"):
            op = self.take()
            v = self.zip("mul" if op == "*" else "div", v, self.unary())
        return v

    def unary(self):
        t = self.peek()
        if t == "-":
            self.take()
            v = self.unary()
            return Value([self.dag.op("neg", c) for c in v.comps])
        if t == "!":
            self.take()
            v = self.unary()
            return Value([self.dag.op("not", c) for c in v.comps])
        if t == "(" and self.peek(1) in CAST_TYPES and self.peek(2) == ")":
            self.pos += 3
            return self.unary()
        return self.postfix(self.primary())

    def args(self):
        self.take("(")
        out = []
        if self.peek() != ")":
            out.append(self.ternary())
            while self.peek() == ",":
                self.take()
                out.append(self.ternary())
        self.take(")")
        return out

    def primary(self):
        t = self.take()
        if t == "(":
            v = self.ternary()
            self.take(")")
            return v
        if re.match(r"0x|\d", t):
            return Value([self.dag.lit(int(t, 16) if t.startswith("0x") else float(t))])
        if t in ("true", "false"):
            return Value([self.dag.lit(1.0 if t == "true" else 0.0)])
        if t == "c" and self.peek() == "[":
            return self.constant()
        if t in ("xe_o", "xe_oC") and self.peek() == "[":
            self.take("[")
            idx = self.take()
            self.take("]")
            return self.var(("o" if t == "xe_o" else "oC") + idx)
        if t == "xe_in":
            self.take(".")
            name = self.take()
            return Value([self.dag.add(("in", name, k)) for k in range(4)])
        if t in self.texture_dims:
            return Value(texture=t)
        if t == "xe_bool_const":
            n = int(self.dag.nodes[self.args()[0].comps[0]][1])
            return Value([self.dag.add(("bool", n))])
        if self.peek() == "(":
            return self.call(t, self.args())
        return self.var(t)

    def constant(self):
        self.take("[")
        base = int(self.take())
        rel = None
        if self.peek() == "+":
            self.take()
            rel = self.take()
        self.take("]")
        if rel is None:
            return Value([self.dag.add(("c", base, k)) for k in range(4)])
        a0 = self.var(rel).comps[0]
        return Value([self.dag.add(("crel", base, k, a0)) for k in range(4)])

    def var(self, name):
        if name not in self.state:
            self.state[name] = [self.zero] * 4
        return Value(list(self.state[name]))

    def call(self, name, args):
        if name in ("float4", "float3", "float2", "float"):
            comps = []
            for a in args:
                comps.extend(a.comps)
            return Value(comps)
        if name == "dot":
            a, b = args
            n = min(len(a.comps), len(b.comps))
            terms = [self.dag.op("mul", a.comps[i], b.comps[i]) for i in range(n)]
            return Value([self.dag.op("add", *terms) if len(terms) > 1 else terms[0]])
        if name == "xe_tex_size":
            return Value([self.dag.add(("op", "texsize", ())) for _ in range(3)])
        if name in ("xe_cube", "xe_cube_dir"):
            a = args[0]
            node = self.dag.op(name, *a.comps)
            return Value([self.dag.op("%s_%d" % (name, k), node) for k in range(4 if name == "xe_cube" else 3)])
        if name in COMPONENTWISE_FUNCS:
            return self.zip(name, *args)
        raise ValueError("unknown function %s" % name)

    def postfix(self, v):
        while self.peek() == ".":
            self.take()
            member = self.take()
            if v.texture is not None:
                args = self.args()
                slot, dim = self.texture_dims[v.texture]
                if member == "CalculateLevelOfDetail":
                    v = Value([self.dag.op("lod", *args[1].comps)])
                    continue
                coords = tuple(args[1].comps)
                comps = [self.dag.add(("tex", slot, dim, coords, k)) for k in range(4)]
                self.fetches.append((comps[0], slot, dim, coords, tuple(self.cond_stack)))
                v = Value(comps)
                continue
            if self.peek() == "(":
                raise ValueError("unknown method %s" % member)
            v = Value([v.comps[SWIZZLE[ch]] if len(v.comps) > 1 else v.comps[0] for ch in member])
        return v

    # --- statements ------------------------------------------------------------------------

    LHS_RE = re.compile(r"^(?:(?:float\d?|int|uint|bool)\s+)?(xe_out\.position|xe_o\[\d+\]|xe_oC\[\d+\]|r\[\d+\]|[A-Za-z_]\w*)(?:\.([xyzw]+))?$")

    def assign(self, lhs, rhs):
        m = self.LHS_RE.match(lhs.strip())
        if not m:
            raise ValueError("unsupported assignment target %r" % lhs)
        name, mask = m.group(1), m.group(2)
        if name.startswith("xe_out."):
            name = "position"
        elif name.startswith("xe_oC["):
            name = "oC" + name[6:-1]
        elif name.startswith("xe_o["):
            name = "o" + name[5:-1]
        elif name.startswith("r["):
            name = "r" + name[2:-1]
        value = self.parse(rhs).comps
        cur = list(self.state.get(name, [self.zero] * 4))
        targets = [SWIZZLE[ch] for ch in mask] if mask else list(range(4))
        for i, t in enumerate(targets):
            cur[t] = value[0] if len(value) == 1 else value[min(i, len(value) - 1)]
        self.state[name] = cur

    def run(self, items):
        for item in items:
            kind = item[0]
            if kind == "stmt":
                self.statement(item[1])
            elif kind == "if":
                self.branch(item[1], item[2], item[3])
            elif kind == "block":
                self.run(item[1])
            elif kind == "pc":
                self.run_pc(item[1], item[2])

    def statement(self, s):
        s = s.rstrip(";").strip()
        if s in ("discard", "break", "return xe_out") or s.startswith("return"):
            if s == "discard":
                self.kills.append(tuple(self.cond_stack))
            return
        lhs, rhs = s.split("=", 1)
        if lhs.strip().startswith("xe_out.o"):
            return  # final copies xe_out.oN = xe_o[N]; the struct gives the semantics
        self.assign(lhs, rhs)

    def merge(self, cond, a, b):
        out = {}
        for k in set(a) | set(b):
            va, vb = a.get(k, [self.zero] * 4), b.get(k, [self.zero] * 4)
            out[k] = [self.dag.phi(cond, x, y) for x, y in zip(va, vb)]
        return out

    def branch(self, cond_text, then_items, else_items):
        cond = self.parse(cond_text).comps[0]
        before = dict(self.state)
        self.cond_stack.append(cond)
        self.run(then_items)
        self.cond_stack.pop()
        after_then = self.state
        self.state = dict(before)
        if else_items:
            self.cond_stack.append(self.dag.op("not", cond))
            self.run(else_items)
            self.cond_stack.pop()
        self.state = self.merge(cond, after_then, self.state)

    def run_pc(self, cases, exit_pc):
        """The general control flow form: a switch over cf indices. All jumps in the game's
        shaders go forward, so the cases are run once in order, each starting from the merge of
        the states that jump to it."""
        incoming = collections.defaultdict(list)  # pc -> [(edge condition or None, state)]
        incoming[0].append((None, dict(self.state)))
        order = sorted(cases)
        for pc in order + [exit_pc]:
            if not incoming[pc]:
                continue
            preds = incoming.pop(pc)
            state = preds[-1][1]
            for cond, other in reversed(preds[:-1]):
                state = self.merge(cond if cond is not None else self.dag.add(("op", "pcjoin", (pc,))), other, state)
            self.state = state
            if pc == exit_pc:
                return
            items, jump = cases[pc]
            self.run(items)
            m = re.match(r"xe_pc = \((.+)\) \? (\d+) : (\d+);", jump) if jump else None
            if m:
                cond = self.parse(m.group(1)).comps[0]
                incoming[int(m.group(2))].append((cond, dict(self.state)))
                incoming[int(m.group(3))].append((self.dag.op("not", cond), dict(self.state)))
            else:
                target = int(re.match(r"xe_pc = (\d+);", jump).group(1)) if jump else exit_pc
                if target <= pc:
                    raise ValueError("backward jump in pc form")
                incoming[min(target, exit_pc)].append((None, dict(self.state)))
        self.state = {}


# ---------------------------------------------------------------- HLSL structure

# declarations with their zero initialisers (registers start at zero; the evaluator does too)
DECL_SKIP_RE = re.compile(r"^(float4 r\d+ = 0\.0|float4 xe_v = |float xe_s = |XeVertexOutput xe_out|XePixelOutput xe_out|float4 xe_o\[|float4 xe_oC\[|bool xe_kill_vertex = false|uint xe_pc = 0|\[forcecase\]|default:)")


def parse_body(lines):
    """Turn the lines of main() into nested items: ('stmt', text), ('if', cond, then, else),
    ('block', items), ('pc', {pc: (items, jump)}, exit pc)."""
    pos = 0

    def block():
        nonlocal pos
        items = []
        while pos < len(lines):
            line = lines[pos].strip()
            pos += 1
            if not line or line.startswith("//"):
                continue
            if line.startswith("} else"):
                pos -= 1  # the caller reads the else branch
                return items
            if line == "}":
                return items
            m = re.match(r"^if \((.*)\) \{ (.*) \}$", line)
            if m:
                items.append(("if", m.group(1), [("stmt", m.group(2))], []))
                continue
            m = re.match(r"^if \((.*)\) \{$", line)
            if m:
                then = block()
                other = []
                if pos < len(lines) and lines[pos].strip().startswith("} else"):
                    pos += 1
                    other = block()
                items.append(("if", m.group(1), then, other))
                continue
            if line == "{":
                items.append(("block", block()))
                continue
            m = re.match(r"^\[loop\] for \(.*xe_pc < (\d+);.*\{$", line)
            if m:
                items.append(("pc", pc_cases(), int(m.group(1))))
                continue
            if DECL_SKIP_RE.match(line):
                continue
            items.append(("stmt", line))
        return items

    def pc_cases():
        nonlocal pos
        cases = {}
        while pos < len(lines):
            line = lines[pos].strip()
            pos += 1
            m = re.match(r"^case (\d+): \{", line)
            if m:
                body = block()
                jump = None
                stmts = []
                for it in body:
                    if it[0] == "stmt" and it[1].startswith("xe_pc ="):
                        jump = it[1]
                    elif not (it[0] == "stmt" and it[1] == "break;"):
                        stmts.append(it)
                cases[int(m.group(1))] = (stmts, jump)
                continue
            if line.startswith("default:"):
                continue
            if line == "}":
                # end of switch, then end of for
                if pos < len(lines) and lines[pos].strip() == "}":
                    pos += 1
                return cases
        return cases

    return block()


class Shader:
    """One decompiled shader, parsed and run."""

    def __init__(self, text):
        self.text = text
        self.is_vs = "vertex shader" in text.split("\n", 1)[0]
        self.textures = {}
        for kind, name, slot in re.findall(r"^Texture(\w+)<float4> (t\w+) : register\(t(\d+)\)", text, re.M):
            self.textures[name] = (int(slot), {"1D": 0, "2D": 1, "3D": 2, "Cube": 3}[kind])
        self.inputs = {}  # vN -> (semantic, fetch const, offset, format) / iN -> semantic
        for name, sem, fc, off, fmt in re.findall(r"float4 (v\d+) : (\w+);\s*// fetch const (\d+), offset (\d+) dwords, format (\d+)", text):
            self.inputs[name] = (sem, int(fc), int(off), int(fmt))
        for name, sem in re.findall(r"float4 (i\d+) : (\w+);", text):
            self.inputs[name] = sem
        self.outputs = dict(re.findall(r"float4 (o\d+) : (\w+);", text))
        body = text[text.index("main("):]
        body = body[body.index("{") + 1:body.rindex("}")]
        self.items = parse_body(body.split("\n"))
        self.dag = Dag()
        self.ev = Evaluator(self.dag, self.textures)
        if self.is_vs:
            # a vertex shader starts with r0 = the vertex index, or the barycentric
            # coordinates of the generated vertex in a tessellated draw
            self.ev.state["r0"] = [self.dag.add(("in", "r0", k)) for k in range(4)]
        self.ev.run(self.items)
        self.state = self.ev.state

    def reg(self, name):
        return self.state.get(name, [self.ev.zero] * 4)

    def input_leaves(self, node):
        return {self.dag.nodes[l][1] for l in self.dag.leaves(node) if self.dag.nodes[l][0] == "in"}

    def const_leaves(self, node):
        return {self.dag.nodes[l][1] for l in self.dag.leaves(node) if self.dag.nodes[l][0] == "c"}

    def bool_leaves(self, nodes):
        return {self.dag.nodes[l][1] for n in nodes for l in self.dag.leaves(n) if self.dag.nodes[l][0] == "bool"}


# ---------------------------------------------------------------- constant names

class ConstantNames:
    """Names of the float constant registers one shader reads: the per model constant tables
    (by register, the most common name across the models that use the shader), then the
    registers the engine writes itself."""

    def __init__(self, table_names, fixed):
        self.table = table_names or {}
        self.fixed = fixed
        self.conflicts = {}

    def name(self, reg):
        counter = self.table.get(reg)
        if counter:
            if len(counter) > 1:
                self.conflicts[reg] = dict(counter)
            # texturescrollN is unknown to the engine (written as solidcolour, docs/re/shaders.md
            # 3.5) and only ever overlaps registers other names hold, so a real name wins
            known = {n: c for n, c in counter.items() if not n.startswith("texturescroll")} or counter
            return min(known.items(), key=lambda kv: (-kv[1], kv[0]))[0]
        return self.fixed.get(reg)

    def base(self, reg):
        """'modelbasismatrix[2]' -> ('modelbasismatrix', 2); None when unnamed."""
        n = self.name(reg)
        if n is None:
            return None, None
        m = re.match(r"(\w+)\[(\d+)\]$", n)
        return (m.group(1), int(m.group(2))) if m else (n, 0)

    def listing(self, regs, inferred=None):
        """[{register, name, row, source}] for the registers read. source: "table" (the model's
        constant table names it; the register differs between models, bind by name), "fixed"
        (the engine always writes this register), "inferred" (unnamed, meaning read from how
        the shader uses it) or "unnamed"."""
        out = []
        for r in sorted(regs):
            if r in self.table:
                name, source = self.name(r), "table"
            elif r in self.fixed:
                name, source = self.fixed[r], "fixed"
            elif inferred and r in inferred:
                name, source = inferred[r], "inferred"
            else:
                name, source = None, "unnamed"
            entry = {"register": r, "name": None, "row": 0, "source": source}
            if name:
                m = re.match(r"(\w+)\[(\d+)\]$", name)
                entry["name"], entry["row"] = (m.group(1), int(m.group(2))) if m else (name, 0)
            if r in self.conflicts:
                entry["conflicting_names"] = self.conflicts[r]
            out.append(entry)
        return out


# ---------------------------------------------------------------- vertex shaders

def split_semantic(sem):
    m = re.match(r"([A-Z]+?)(\d+)$", sem)
    return m.group(1), int(m.group(2))


def register_component(swizzles, raw):
    """The register component a raw fetched component lands in, by the first fetch's swizzle
    (octal digits w z y x)."""
    if swizzles:
        for i, ch in enumerate(swizzles[0][::-1]):
            if int(ch) == raw:
                return i
    return raw


def used_components(swizzles):
    """Raw components the fetches keep (swizzle digits 0..3)."""
    used = set()
    for s in swizzles:
        used.update(int(ch) for ch in s if int(ch) < 4)
    return used


GEOMETRY_MATRICES = (("modelbasismatrix", "world_position"), ("textureprojectionmtx", "shadow_coord"), ("outerfrustumprojmtx", "shadow_outer_coord"), ("innerfrustumprojmtx", "shadow_inner_coord"), ("viewmtx", "view_position"), ("projmtx", "projected_position"), ("worldviewprojection", "clip_position"))


class VertexAnalysis:
    """Roles of the inputs, meaning of the outputs, skinning and constants of one vertex shader."""

    def __init__(self, sh, fetch_info, semantics, names):
        self.sh, self.dag, self.names = sh, sh.dag, names
        self.semantics, self.semantic_source = semantics
        self.out_regs = sorted((k for k in sh.state if re.match(r"o\d+$", k)), key=lambda k: int(k[1:]))
        self.roots = [n for k in self.out_regs + ["position"] for n in sh.reg(k)]
        self.reachable = self.dag.walk(self.roots)
        self.tessellated = any("r0" in sh.input_leaves(n) for n in self.roots)
        self.uv_animation = set()  # unnamed registers that transform a UV set
        self.read_inputs(fetch_info)
        self.find_skinning()
        self.assign_roles()

    def read_inputs(self, fetch_info):
        self.inputs, self.by_name, self.swizzles = [], {}, {}
        for vname in sorted(self.sh.inputs, key=lambda v: int(v[1:])):
            sem, fc, off, fmt = self.sh.inputs[vname]
            usage, index = self.semantics.get((fc, off)) or split_semantic(sem)
            info = fetch_info.get((fc, off), {"fetch_const": fc, "offset_dwords": off, "format": fmt, "format_name": XENOS_FORMATS.get(fmt, "fmt%d" % fmt), "swizzles": []})
            e = {"usage": usage, "usage_index": index, "role": None, "stream": STREAM0_FETCH_CONST - fc}
            for k in ("fetch_const", "offset_dwords", "stride_dwords", "format", "format_name", "signed", "integer", "exp_adjust"):
                if k in info:
                    e[k] = info[k]
            e["swizzle"] = info["swizzles"][0] if info["swizzles"] else None
            if len(info["swizzles"]) > 1:
                e["other_swizzles"] = info["swizzles"][1:]
            self.swizzles[vname] = info["swizzles"]
            self.inputs.append(e)
            self.by_name[vname] = e

    def find_skinning(self):
        """a0 (from the bone index) addresses the palette with c[base + a0]; the weights are
        what multiplies those reads."""
        dag = self.dag
        a0_nodes, self.rel_bases, self.weight_inputs = set(), set(), set()
        for n in self.reachable:
            node = dag.nodes[n]
            if node[0] == "crel":
                a0_nodes.add(node[3])
                self.rel_bases.add(node[1])
            elif node[0] == "op" and node[1] == "mul" and any(dag.nodes[k][0] == "crel" for k in node[2]):
                for k in node[2]:
                    if dag.nodes[k][0] != "crel":
                        self.weight_inputs |= self.sh.input_leaves(k)
        self.index_inputs, a0_consts = set(), set()
        for a in a0_nodes:
            self.index_inputs |= self.sh.input_leaves(a)
            a0_consts |= {(dag.nodes[l][1], dag.nodes[l][2]) for l in dag.leaves(a) if dag.nodes[l][0] == "c"}
        self.skinning = None
        if a0_nodes:
            addressing = "c4" if {(4, 2), (4, 3)} <= a0_consts else ("direct" if not a0_consts else "other")
            self.skinning = {"addressing": addressing, "palette_base": "c4.w" if (4, 3) in a0_consts else None, "palette_stride": "c4.z" if (4, 2) in a0_consts else None, "row_offsets": sorted(self.rel_bases), "a0_constants": ["c%d.%s" % (r, "xyzw"[k]) for r, k in sorted(a0_consts)], "influences": 0}

    def reaching_components(self, vname):
        """{raw component: set of output registers it reaches}."""
        out = collections.defaultdict(set)
        for k in self.out_regs:
            for n in self.sh.reg(k):
                for l in self.dag.leaves(n):
                    node = self.dag.nodes[l]
                    if node[0] == "in" and node[1] == vname:
                        out[node[2]].add(k)
        return out

    def is_uv(self, vname):
        """A UV set: two components that travel together into one interpolator."""
        reach = self.reaching_components(vname)
        if len(reach) != 2:
            return False
        a, b = reach.values()
        return bool(a & b)

    def reaches_output(self, vname):
        return any(vname in self.sh.input_leaves(n) for n in self.roots)

    def node_inputs(self, node):
        return self.sh.input_leaves(node) - {"r0"}

    def co_constants(self, vname):
        regs = set()
        for n in self.roots:
            if vname in self.sh.input_leaves(n):
                regs |= self.sh.const_leaves(n)
        return regs

    def assign_roles(self):
        self.bools = self.sh.bool_leaves(self.roots)
        for vname, e in self.by_name.items():
            usage, idx = e["usage"], e["usage_index"]
            reaches = self.reaches_output(vname)
            used = used_components(self.swizzles[vname])
            if usage == "POSITION" and idx == 0 and e["stream"] == 0:
                e["role"] = "position"
            elif usage == "POSITION":
                if e["format"] == 38:
                    e["role"] = "fur_position"  # FLOAT4 simulated fur tips, the last stream
                elif self.co_constants(vname) & {6, 7}:
                    e["role"] = "blendshape_position"
                else:
                    e["role"], e["note"] = "unknown", "extra position stream without blend shape weights"
            elif usage in ("NORMAL", "BINORMAL", "TANGENT") and idx == 0:
                e["role"] = usage.lower()
            elif vname in self.index_inputs:
                e["role"] = "bone_indices"
            elif vname in self.weight_inputs:
                e["role"] = "bone_weights"
            elif usage == "COLOR":
                e["role"], e["color_index"] = "color", idx
            elif usage == "TEXCOORD" and reaches and self.is_uv(vname):
                e["role"], e["uv_set"] = "uv", idx
            elif usage == "TEXCOORD" and reaches and len(used) <= 2:
                # one float, or FLOAT16_2 whose halves go to the .w of different interpolators:
                # register x is the exponent, register y a specular scale
                e["role"] = "specular_exponent"
                if len(self.reaching_components(vname)) == 2:
                    e["components"] = {"x": "specular_exponent", "y": "specular_scale"}
            else:
                e["role"] = "unknown"
                e["note"] = "fetched but reaches no output" if not reaches else "%d component %s" % (len(used), usage)
            if not reaches and e["role"] not in ("bone_indices", "bone_weights", "unknown"):
                e["note"] = "fetched but reaches no output"
        if self.skinning:
            self.skinning["influences"] = sum(len(used_components(self.swizzles[v])) for v, e in self.by_name.items() if e["role"] == "bone_indices")

    def describe(self, node):
        """What one output component carries."""
        sh, dag, names = self.sh, self.dag, self.names
        node_ins = self.node_inputs(node)
        consts = sh.const_leaves(node)
        if not node_ins:
            if not consts:
                return "zero" if dag.is_lit(node, 0.0) else ("one" if dag.is_lit(node, 1.0) else "literal")
            return "constant(%s)" % ",".join(names.name(r) or "c%d" % r for r in sorted(consts))
        roles = {self.by_name[v]["role"] for v in node_ins}
        rows = collections.defaultdict(set)
        for r in consts:
            b, row = names.base(r)
            if b:
                rows[b].add(row)
        if roles & {"position", "blendshape_position", "fur_position"}:
            for mname, label in GEOMETRY_MATRICES:
                if mname in rows:
                    main_rows = sorted(r for r in rows[mname] if r != 3) or sorted(rows[mname])
                    return "%s.%s" % (label, "".join("xyzw"[r] for r in main_rows))
            return "unknown(position through %s)" % ",".join(sorted(rows) or ["no named matrix"])
        frame = roles & {"normal", "tangent", "binormal"}
        if frame and roles <= {"normal", "tangent", "binormal", "bone_weights", "bone_indices"}:
            label = "_".join(sorted(frame))
            if "modelbasismatrix" not in rows:
                return "object_" + label
            return "world_%s.%s" % (label, "".join("xyzw"[r] for r in sorted(rows["modelbasismatrix"])))
        if len(node_ins) == 1:
            vname = next(iter(node_ins))
            e = self.by_name[vname]
            raw = {dag.nodes[l][2] for l in dag.leaves(node) if dag.nodes[l][0] == "in"}
            comp = "".join(sorted({"xyzw"[register_component(self.swizzles[vname], r)] for r in raw}, key="xyzw".index))
            if e["role"] == "uv":
                comp = "".join(ch for ch in comp if ch in "xy") or comp
                unnamed = {r for r in consts if names.name(r) is None}
                self.uv_animation |= unnamed
                if unnamed:
                    # The UV animation rows this component goes through (ndShaderParams flag 2: u through c[r], v
                    # through c[r + 1]); the native renderer applies the same rows.
                    return "uv%d.%s animated(%s)" % (e["uv_set"], comp, ",".join("c%d" % r for r in sorted(unnamed)))
                return "uv%d.%s%s" % (e["uv_set"], comp, " transformed" if consts else "")
            if e["role"] == "color":
                return "color%d.%s" % (e["usage_index"], comp)
            if e["role"] == "specular_exponent":
                return "specular_scale" if comp == "y" and "components" in e else "specular_exponent"
        return "unknown(%s)" % ",".join(sorted("%s%d:%s" % (self.by_name[v]["usage"], self.by_name[v]["usage_index"], self.by_name[v]["role"]) for v in node_ins))

    def result(self):
        outputs = []
        for k in self.out_regs:
            comps = {"xyzw"[i]: self.describe(n) for i, n in enumerate(self.sh.reg(k))}
            outputs.append({"register": int(k[1:]), "semantic": self.sh.outputs.get(k, "TEXCOORD%d" % (16 + int(k[1:]))), "components": comps})
        consts = {self.dag.nodes[n][1] for n in self.reachable if self.dag.nodes[n][0] == "c"}
        inferred = {r: "uvanimation" for r in self.uv_animation}
        roles = {e["role"] for e in self.inputs}
        features = {
            "skinned": self.skinning is not None,
            "tangent_frame": bool(roles & {"tangent", "binormal"}),
            "blendshapes": "blendshape_position" in roles,
            "fur_shell": 5 in consts and self.names.name(5) == VS_FIXED[5],
            "fur_tips": "fur_position" in roles,
            "uv_animation": bool(self.uv_animation),
            "vertex_texture": bool(self.sh.ev.fetches),
            "tessellated": self.tessellated,
        }
        return {
            "inputs": self.inputs,
            "semantic_source": self.semantic_source,
            "features": features,
            "skinning": self.skinning,
            "outputs": outputs,
            "constants": self.names.listing(consts, inferred),
            "bools": {"b%d" % b: VS_BOOLS.get(b, "unknown") for b in sorted(self.bools)},
            "textures": sorted({f[1] for f in self.sh.ev.fetches}),
            "texture_coordinates": self.texture_coordinates(),
        }

    def texture_coordinates(self):
        """Per vertex texture fetch: its slot, the vertex inputs (by dword offset) its first two coordinates come from,
        and the UV animation rows they go through (the tessellated surfaces' displacement, docs/re/tessellated_models.md)."""
        out = []
        for _, slot, dim, coords, conds in self.sh.ev.fetches:
            offsets, rows = set(), set()
            for coord in coords[:2]:
                for vname in self.node_inputs(coord):
                    if vname in self.by_name:
                        offsets.add(self.by_name[vname]["offset_dwords"])
                rows |= {r for r in self.sh.const_leaves(coord) if self.names.name(r) is None}
            entry = {"slot": slot, "offsets_dwords": sorted(offsets), "rows": sorted(rows)}
            if entry not in out:
                out.append(entry)
        return out


# ---------------------------------------------------------------- pixel shaders

class Products:
    """Expands a node into a sum of products of atoms, so a texture's role can be read from
    what it is multiplied with. Additions, subtractions, negations and multiplications are
    expanded; both sides of a branch are kept (as if added), since a role is what a texture
    does on any path. Anything else (saturate, exp2, a texture fetch, a constant) is an atom.
    Literal factors are dropped. Expansion stops at a size limit, the node then stays an atom."""

    LIMIT = 4096

    def __init__(self, dag, atomic=None):
        self.dag = dag
        self.memo = {}
        self.atomic = atomic or (lambda i: False)

    def terms(self, i):
        if i in self.memo:
            return self.memo[i]
        n = self.dag.nodes[i]
        out = None
        if self.atomic(i):
            pass
        elif n[0] == "lit":
            out = [frozenset()] if n[1] != 0.0 else []
        elif n[0] == "phi":
            out = self.terms(n[2]) + self.terms(n[3])
        elif n[0] == "op" and n[1] == "add":
            out = []
            for k in n[2]:
                out = out + self.terms(k)
        elif n[0] == "op" and n[1] == "neg":
            out = self.terms(n[2][0])
        elif n[0] == "op" and n[1] == "mul":
            out = [frozenset()]
            for k in n[2]:
                rhs = self.terms(k)
                if len(out) * len(rhs) > self.LIMIT:
                    out = None
                    break
                out = [a | b for a in out for b in rhs]
        if out is None or len(out) > self.LIMIT:
            out = [frozenset([i])]
        out = list(dict.fromkeys(out))
        self.memo[i] = out
        return out



LIGHT_KINDS = {"diffuse", "ambient", "pointlight"}
SHADOW_SLOTS = {10, 11, 14, 15, 20, 21}
LIGHT_COLOUR_NAMES = {"modeldiffusecolour", "unitlightdiffuse", "extradirectional", "unitgloballightdirectionws", "unitgloballightdirection"}


class PixelAnalysis:
    """Texture roles, feature switches, shadow mode and alpha of one pixel shader.

    The colour output (oC0, red channel; both sides of the tone curve branch alike) is expanded
    into a sum of products (Products). Each product is labelled by the lighting factors in it:
    diffuse (a non pow function of a light direction constant, the saturated N.L), ambient
    (modeldiffusecolour), specular (an exp2, the pow of R.V), ramp (the N.V ramp texture or
    coldispvelvetgain), env (the cube), pointlight (spot technique lights). A texture's role
    follows from the labels of the products it appears in: the albedo multiplies the diffuse
    and ambient products, a second UV multiply appears in every product, a specular mask only
    in the specular one, and so on."""

    def __init__(self, sh, names, interp_meaning):
        self.sh, self.dag, self.names = sh, sh.dag, names
        self.interp_meaning = interp_meaning  # (semantic, comp letter) -> (meaning or None, all partners agree)
        self.products = Products(self.dag, self.is_shadow_factor)
        self.colour = self.sh.reg("oC0")
        roots = [n for k in self.sh.state if re.match(r"oC\d$", k) for n in self.sh.reg(k)]
        roots += [c for kill in self.sh.ev.kills for c in kill]
        self.reachable = self.dag.walk(roots)
        self.parents = collections.defaultdict(set)
        for n in self.reachable:
            for k in self.dag.children(n):
                self.parents[k].add(n)
        self.read_fetches()
        self.analyse()

    # --- helpers -----------------------------------------------------------------------------

    def const_base(self, reg):
        b, _ = self.names.base(reg)
        return b or "c%d" % reg

    def interp_sem(self, iname):
        return self.sh.inputs.get(iname, iname)

    def tex_slots(self, node):
        return {self.dag.nodes[l][1] for l in self.dag.leaves(node) if self.dag.nodes[l][0] == "tex"}

    def is_shadow_factor(self, node):
        """A value computed from the shadow maps alone (the lit fraction and its branches) is
        kept whole; expanding the five tap comparisons would only multiply the products."""
        n = self.dag.nodes[node]
        if n[0] not in ("op", "phi"):
            return False
        slots = self.tex_slots(node)
        if not slots or not slots <= SHADOW_SLOTS:
            return False
        names = {self.const_base(self.dag.nodes[l][1]) for l in self.dag.leaves(node) if self.dag.nodes[l][0] == "c"}
        return not any(x in LIGHT_COLOUR_NAMES or x.startswith("pointlight") for x in names)

    def term_slots(self, term):
        return {self.dag.nodes[a][1] for a in term if self.dag.nodes[a][0] == "tex"}

    def term_consts(self, term):
        return {self.const_base(self.dag.nodes[a][1]) for a in term if self.dag.nodes[a][0] == "c"}

    # --- fetches and coordinates --------------------------------------------------------------

    def read_fetches(self):
        """Per texture slot: dimension, coordinates of each fetch, result nodes and the bools
        that guard the fetches."""
        dag = self.dag
        self.slots = {}
        for _, slot, dim, coords, conds in self.sh.ev.fetches:
            s = self.slots.setdefault(slot, {"dim": dim, "fetches": [], "nodes": set(), "bools": set()})
            s["fetches"].append(coords)
            for c in conds:
                s["bools"] |= {dag.nodes[l][1] for l in dag.leaves(c) | {c} if dag.nodes[l][0] == "bool"}
        for i, n in enumerate(dag.nodes):
            if n[0] == "tex" and n[1] in self.slots:
                self.slots[n[1]]["nodes"].add(i)

    def coordinate(self, coords):
        """('uv', [(semantic, comp)], transformed) for an interpolator read (possibly scaled by
        constants), ('perturbed', [(semantic, comp)], [slots]) when another texture offsets it,
        ('computed', None, None) otherwise."""
        dag = self.dag
        comps, transformed, perturbed = [], False, set()
        for c in coords[:2]:
            leaves = dag.leaves(c)
            ins = [dag.nodes[l] for l in leaves if dag.nodes[l][0] == "in"]
            texs = {dag.nodes[l][1] for l in leaves if dag.nodes[l][0] == "tex"}
            if len(ins) != 1:
                # parallax: interpolator + offset(height texture, view vector)
                root = dag.nodes[c]
                direct = [dag.nodes[k] for k in root[2] if dag.nodes[k][0] == "in"] if root[0] == "op" and root[1] == "add" else []
                if len(direct) != 1 or not texs:
                    return ("computed", None, None)
                ins = direct
            comps.append((self.interp_sem(ins[0][1]), ins[0][2]))
            transformed = transformed or dag.nodes[c][0] != "in"
            perturbed |= texs
        if perturbed:
            return ("perturbed", comps, sorted(perturbed))
        return ("uv", comps, transformed)

    def is_ramp(self, coords):
        """A lookup by a saturated function of two or more interpolators (N.V)."""
        n = self.dag.nodes[coords[0]]
        ins = {self.dag.nodes[l][1] for l in self.dag.leaves(coords[0]) if self.dag.nodes[l][0] == "in"}
        return n[0] == "op" and n[1] in ("saturate", "abs", "max", "clamp") and len(ins) >= 2

    def users(self, node):
        """Nodes that use a value, looking through branch merges."""
        out, stack, seen = set(), [node], set()
        while stack:
            n = stack.pop()
            for p in self.parents.get(n, ()):
                if p in seen:
                    continue
                seen.add(p)
                if self.dag.nodes[p][0] == "phi" and self.dag.nodes[p][1] != n:
                    stack.append(p)
                else:
                    out.add(p)
        return out

    def is_expanded_normal(self, slot):
        """A normal map: its result goes through x*2-1."""
        dag = self.dag
        for t in self.slots[slot]["nodes"]:
            for p in self.users(t):
                pn = dag.nodes[p]
                if pn[0] == "op" and pn[1] == "mul" and any(dag.is_lit(k, 2.0) for k in pn[2]):
                    for g in self.users(p):
                        gn = dag.nodes[g]
                        if gn[0] == "op" and gn[1] == "add" and any(dag.is_lit(k, -1.0) for k in gn[2]):
                            return True
        return False

    def uv_set_of(self, comps):
        """(UV set or None, meanings of the coordinate components, partners agree) through the
        vertex shaders this pixel shader is drawn with."""
        meanings, every = [], set()
        for sem, comp in comps:
            m, alternatives = self.interp_meaning(sem, "xyzw"[comp])
            meanings.append(m)
            every |= alternatives
        uv = re.compile(r"uv(\d+)\.")
        sets = {uv.match(m).group(1) for m in meanings if m and uv.match(m)}
        all_sets = {uv.match(m).group(1) for m in every if uv.match(m)}
        animated = any("animated" in m for m in every)
        if len(sets) == 1 and all(m and uv.match(m) for m in meanings):
            ambiguous = len(all_sets) > 1 or any(not uv.match(m) for m in every)
            return int(sets.pop()), meanings, ambiguous, animated
        return None, meanings, bool(every), animated

    # --- products -----------------------------------------------------------------------------

    def atom_kind(self, a):
        dag = self.dag
        n = dag.nodes[a]
        if n[0] == "tex":
            return {"ramp": "ramp", "envcube": "env"}.get(self.base_roles.get(n[1]))
        if n[0] == "c":
            return {"modeldiffusecolour": "ambient", "coldispvelvetgain": "ramp"}.get(self.const_base(n[1]))
        if n[0] == "op":
            if n[1] == "exp2":
                return "specular"
            names = {self.const_base(dag.nodes[l][1]) for l in dag.leaves(a) if dag.nodes[l][0] == "c"}
            if "solidcolour" in names:
                return None  # the tone curve's 1 / (s * x + 1)
            if names & set(LIGHT_DIRECTION_NAMES):
                return "diffuse"
            if any(x.startswith("pointlight") for x in names):
                return "pointlight"
        return None

    def term_kinds(self, term):
        return {k for k in map(self.atom_kind, term) if k}

    @staticmethod
    def category(kinds):
        """One label per product: specular, ramp, lit (sun, ambient or point light diffuse) or
        unlit."""
        if "specular" in kinds:
            return "specular"
        if "ramp" in kinds:
            return "ramp"
        if kinds & LIGHT_KINDS:
            return "lit"
        return "unlit"

    # --- roles --------------------------------------------------------------------------------

    def analyse(self):
        # 1. roles that follow from how a slot is addressed
        self.base_roles, self.coords = {}, {}
        for slot, s in sorted(self.slots.items()):
            if slot in GLOBAL_SAMPLERS:
                self.base_roles[slot] = GLOBAL_SAMPLERS[slot]
                continue
            coords = s["fetches"][0]
            self.coords[slot] = self.coordinate(coords) if s["dim"] != 3 else ("computed", None, None)
            if s["dim"] == 3:
                self.base_roles[slot] = "envcube"
            elif self.is_ramp(coords):
                self.base_roles[slot] = "ramp"
            elif self.is_expanded_normal(slot):
                self.base_roles[slot] = "normal"

        # 2. the colour and alpha as labelled products
        self.terms = [(t, self.term_kinds(t), self.term_slots(t), self.term_consts(t)) for t in self.products.terms(self.colour[0])]
        self.alpha_terms = self.products.terms(self.colour[3])
        self.kill_slots = set()
        for kill in self.sh.ev.kills:
            for c in kill:
                self.kill_slots |= self.tex_slots(c)
        self.fur_blend = any("furshellblend" in tc for _, _, _, tc in self.terms) or any(self.dag.nodes[a][0] == "op" and 255 in self.sh.const_leaves(a) for t in self.alpha_terms for a in t)

        # 3. material textures by the products they appear in
        roles = dict(self.base_roles)
        self.uv_sets = {}
        for s in self.slots:
            c = self.coords.get(s)
            self.uv_sets[s] = self.uv_set_of(c[1])[0] if c and c[0] in ("uv", "perturbed") else None
        candidates = [s for s in sorted(self.slots) if s not in roles]
        with_s = {s: [(k, tc) for _, k, ts, tc in self.terms if s in ts] for s in candidates}
        kinds = {s: {self.category(k) for k, _ in with_s[s]} for s in candidates}
        # in every product except the ramp ones: a multiply over the whole lit colour
        main_terms = [ts for _, k, ts, _ in self.terms if self.category(k) != "ramp"]
        in_all = {s: bool(main_terms) and all(s in ts for ts in main_terms) for s in candidates}
        lit = [s for s in candidates if "lit" in kinds[s]]
        order = lambda s: (self.uv_sets[s] if self.uv_sets[s] is not None else 99, s)

        if self.fur_blend:
            # fur shell: the colour textures (one, or a root and a tip mixed by c255.w)
            for s in lit:
                roles[s] = "fur_colour"
        # a texture found only in the environment cube's products masks the reflection (the journal's cover: t0 + cube * t1)
        for s in candidates:
            if s not in roles and with_s[s] and all("env" in k for k, _ in with_s[s]):
                roles[s] = "env_mask"
        # a texture read through one channel other than red in the red products is a scalar
        # blend mask (splatting), not a colour
        channel = {s: {self.dag.nodes[a][4] for t, _, _, _ in self.terms for a in t if self.dag.nodes[a][0] == "tex" and self.dag.nodes[a][1] == s} for s in candidates}
        for s in lit:
            if s not in roles and channel[s] and 0 not in channel[s] and not in_all[s]:
                roles[s] = "blend_mask"
        rest = [s for s in lit if s not in roles]
        main = sorted((s for s in rest if not in_all[s]), key=order) or sorted(rest, key=order)
        if main:
            albedo = main[0]
            roles[albedo] = "albedo"
            for s in rest:
                if s == albedo:
                    continue
                if in_all[s]:
                    roles[s] = "uv1_multiply" if self.uv_sets[s] == 1 else "colour_multiply"
                elif all(s in ts for _, _, ts, _ in self.terms if albedo in ts):
                    roles[s] = "albedo_multiply"
                else:
                    roles[s] = "albedo_layer"
        alpha_slots = {s for t in self.alpha_terms for s in self.term_slots(t)} | {self.dag.nodes[l][1] for t in self.alpha_terms for a in t for l in self.dag.leaves(a) if self.dag.nodes[l][0] == "tex"}
        perturbing = {p for s in self.coords for p in (self.coords[s][2] if self.coords[s][0] == "perturbed" else [])}
        lighting_inputs = {x for t, _, _, _ in self.terms for a in t if self.atom_kind(a) in ("diffuse", "specular", "pointlight") for x in self.tex_slots(a)}
        self.parallax = any(self.const_base(self.dag.nodes[l][1]) == "parallaxscalebias" for s in self.coords if self.coords[s][0] == "perturbed" for c in self.slots[s]["fetches"][0] for l in self.dag.leaves(c) if self.dag.nodes[l][0] == "c")
        for s in candidates:
            if s in roles:
                continue
            if not self.slots[s]["nodes"] & self.reachable:
                roles[s] = "unused"  # fetched, but the result never reaches an output
            elif not with_s[s] and s in lighting_inputs and s not in alpha_slots:
                roles[s] = "normal"  # a normal map blended with others before the *2-1
            elif s in perturbing:
                roles[s] = "parallax_height" if self.parallax else "perturbation"
            elif kinds[s] == {"specular"}:
                roles[s] = "specular_mask"
            elif kinds[s] == {"ramp"}:
                roles[s] = "ramp_mask"
            elif kinds[s] == {"unlit"}:
                roles[s] = "emissive"
            elif not with_s[s] and s in alpha_slots:
                roles[s] = "fur_mask" if self.fur_blend else "alpha_mask"
            elif not with_s[s] and s in self.kill_slots:
                roles[s] = "alpha_test"
            else:
                roles[s] = "other"
        self.roles = roles

    # --- output -------------------------------------------------------------------------------

    def label(self, a):
        """Readable name of a product factor."""
        dag = self.dag
        n = dag.nodes[a]
        if n[0] == "tex":
            return "t%d.%s" % (n[1], "xyzw"[n[4]])
        if n[0] == "c":
            return "%s.%s" % (self.names.name(n[1]) or "c%d" % n[1], "xyzw"[n[2]])
        if n[0] == "in":
            return "%s.%s" % (self.interp_sem(n[1]), "xyzw"[n[2]])
        kind = self.atom_kind(a)
        leaves = sorted({self.short(l) for l in dag.leaves(a)})
        return "%s(%s)" % (kind or n[1] if n[0] == "op" else n[0], ",".join(leaves))

    def short(self, l):
        n = self.dag.nodes[l]
        if n[0] == "tex":
            return "t%d" % n[1]
        if n[0] == "c":
            return self.const_base(n[1])
        if n[0] == "in":
            return self.interp_sem(n[1])
        if n[0] == "bool":
            return "b%d" % n[1]
        return n[0]

    def alpha(self):
        """Where oC0.w comes from."""
        dag = self.dag
        sources = set()
        for t in self.alpha_terms:
            for a in t:
                n = dag.nodes[a]
                if n[0] == "tex":
                    sources.add("%s.%s" % (self.roles.get(n[1], "t%d" % n[1]), "xyzw"[n[4]]))
                elif n[0] == "in":
                    m, _ = self.interp_meaning(self.interp_sem(n[1]), "xyzw"[n[2]])  # majority meaning
                    sources.add(m or "%s.%s" % (self.interp_sem(n[1]), "xyzw"[n[2]]))
                elif n[0] == "c":
                    sources.add("%s.%s" % (self.names.name(n[1]) or "c%d" % n[1], "xyzw"[n[2]]))
                else:
                    slots = self.tex_slots(a)
                    if 255 in self.sh.const_leaves(a) and slots:
                        sources.add("fur_mask(%s)" % ",".join(self.roles.get(s, "t%d" % s) for s in sorted(slots)))
                    else:
                        sources.add(self.label(a))
        if not self.alpha_terms:
            return {"terms": [], "summary": "zero"}
        terms = [sorted(self.label(a) for a in t) or ["1"] for t in self.alpha_terms]
        rest = sorted(sources - {"solidcolour.w"})
        summary = (" * ".join(rest) or "constant") if len(self.alpha_terms) == 1 else "computed"
        return {"terms": terms[:8], "summary": summary, "times_solidcolour": "solidcolour.w" in sources}

    def constant_listing(self, consts):
        """Registers read, plus the bases of relative reads (c[n + a0], the cube shadow depth rows
        picked by face), marked "relative"."""
        dag = self.dag
        relative = {dag.nodes[n][1] for n in self.reachable if dag.nodes[n][0] == "crel"}
        out = self.names.listing(consts | relative)
        for e in out:
            if e["register"] in relative and e["register"] not in consts:
                e["relative"] = True
        return out

    def shadow_mode(self):
        g = set(self.slots)
        if {20, 21} & g:
            return "spot2"
        if 11 in g or 10 in g:
            return "spot"
        if {14, 15} <= g:
            return "dual"
        if 15 in g or 14 in g:
            return "single"
        return "none"

    def result(self):
        dag = self.dag
        consts = {dag.nodes[n][1] for n in self.reachable if dag.nodes[n][0] == "c"}
        bools = sorted({n[1] for n in dag.nodes if n[0] == "bool"})
        const_names = {self.const_base(r) for r in consts}
        textures = []
        for slot in sorted(self.slots):
            s = self.slots[slot]
            entry = {"slot": slot, "role": self.roles[slot], "dimension": ["1D", "2D", "3D", "cube"][s["dim"]], "fetches": len(s["fetches"])}
            c = self.coords.get(slot)
            if c and c[0] in ("uv", "perturbed"):
                uv_set, meanings, ambiguous, animated = self.uv_set_of(c[1])
                entry["uv_set"] = uv_set
                entry["interpolator"] = "%s.%s" % (c[1][0][0], "".join("xyzw"[k] for _, k in c[1])) if len({x for x, _ in c[1]}) == 1 else ",".join("%s.%s" % (x, "xyzw"[k]) for x, k in c[1])
                entry["coordinate"] = meanings
                if ambiguous:
                    entry["uv_set_ambiguous"] = True
                if animated:
                    entry["uv_animated"] = True
                if c[0] == "perturbed":
                    entry["perturbed_by"] = c[2]
                elif c[2]:
                    entry["transformed"] = True
            elif slot not in GLOBAL_SAMPLERS:
                entry["coordinate"] = "computed"
            applies = sorted({self.category(k) for _, k, ts, _ in self.terms if slot in ts})
            if applies:
                entry["multiplies"] = applies
            if self.roles[slot] == "albedo_layer":
                # what the layer is blended in by: scalar texture channels next to its colour
                blend = set()
                for t, _, ts, _ in self.terms:
                    if any(dag.nodes[a][0] == "tex" and dag.nodes[a][1] == slot and dag.nodes[a][4] == 0 for a in t):
                        blend |= {"t%d.%s" % (dag.nodes[a][1], "xyzw"[dag.nodes[a][4]]) for a in t if dag.nodes[a][0] == "tex" and dag.nodes[a][4] != 0 and dag.nodes[a][1] not in GLOBAL_SAMPLERS}
                        blend |= {self.label(a) for a in t if dag.nodes[a][0] == "in"}
                entry["blended_by"] = sorted(blend)
            if s["bools"]:
                entry["bools"] = ["b%d" % (b - 128) for b in sorted(s["bools"])]
            textures.append(entry)
        roles = set(self.roles.values())
        features = {
            "ALBEDO": "albedo" in roles,
            "NORMALMAP": "normal" in roles,
            "RAMP": "ramp" in roles,
            "ENVCUBE": "envcube" in roles,
            "UV1MUL": "uv1_multiply" in roles,
            "COLDISP": bool(const_names & {"coldispoffset", "coldispgain", "coldispvelvetgain"}),
            "FURSHELL": 255 in consts,
            "GRAYSCALE": 128 in bools or "grayscaleremappingparams" in const_names,
        }
        kinds = set().union(*[k for _, k, _, _ in self.terms]) if self.terms else set()
        lighting = sorted(kinds)
        # interpolators that scale the colour directly (vertex colours, a per vertex intensity)
        factors = collections.defaultdict(set)
        for t, k, _, _ in self.terms:
            for a in t:
                n = dag.nodes[a]
                if n[0] == "in":
                    m, _ = self.interp_meaning(self.interp_sem(n[1]), "xyzw"[n[2]])
                    factors[m or "%s.%s" % (self.interp_sem(n[1]), "xyzw"[n[2]])].add(self.category(k))
        return {
            "textures": textures,
            "features": features,
            "shadow_mode": self.shadow_mode(),
            "lighting": lighting,
            "interpolator_factors": {m: sorted(c) for m, c in sorted(factors.items())},
            "bools": {"b%d" % (b - 128): PS_BOOLS.get(b, "unknown") for b in bools},
            "alpha": self.alpha(),
            "alpha_test": sorted("t%d" % s for s in self.kill_slots) if self.sh.ev.kills else None,
            "constants": self.constant_listing(consts),
        }


# ---------------------------------------------------------------- uber shader fit

UBER_PS_ROLES = {"albedo", "normal", "ramp", "envcube", "uv1_multiply", "fur_colour", "fur_mask", "shadow", "spot_projector", "light_texture", "cube_shadow"}
PASS_BY_TECHNIQUE = {"shadowmappingdepthpass": "depth", "furphysicsprepass": "fur_physics_prepass"}


def pass_of(techniques):
    """The pass a shader serves, from the technique that uses it most."""
    if not techniques:
        return "unknown"
    top = max(techniques.items(), key=lambda kv: kv[1])[0]
    return PASS_BY_TECHNIQUE.get(top, "lit")


def ps_deviations(r):
    """Why a pixel shader does not fit the uber shader of docs/re/shaders.md section 6."""
    out = []
    if r["pass"] == "depth":
        extra = [t for t in r["textures"] if t["role"] != "alpha_test"]
        if extra:
            out.append("depth pass with textures: " + ", ".join("t%d %s" % (t["slot"], t["role"]) for t in extra))
        return out
    if r["pass"] == "fur_physics_prepass":
        return out
    for t in r["textures"]:
        if t["role"] not in UBER_PS_ROLES:
            out.append("t%d %s" % (t["slot"], t["role"]))
        elif t.get("uv_set") is None and t["role"] in ("albedo", "normal", "uv1_multiply", "fur_colour", "fur_mask") and t.get("coordinate") != "computed":
            out.append("t%d %s on an unresolved UV" % (t["slot"], t["role"]))
        elif t["role"] == "albedo" and t.get("uv_set") not in (0, None):
            out.append("t%d albedo on uv%d" % (t["slot"], t["uv_set"]))
        elif t.get("perturbed_by"):
            out.append("t%d %s coordinates offset by t%s (parallax or perturbation)" % (t["slot"], t["role"], ",".join(map(str, t["perturbed_by"]))))
    if "diffuse" not in r["lighting"] and "pointlight" not in r["lighting"]:
        out.append("no lighting")
    if r["alpha_test"]:
        out.append("alpha test in the lit pass")
    roles = [t["role"] for t in r["textures"]]
    for role in ("albedo", "normal", "ramp", "envcube", "uv1_multiply"):
        if roles.count(role) > 1:
            out.append("%d %s textures" % (roles.count(role), role))
    return out


def vs_deviations(r):
    out = []
    for e in r["inputs"]:
        if e["role"] == "unknown" and r["pass"] != "fur_physics_prepass":
            out.append("input %s%d: %s" % (e["usage"], e["usage_index"], e.get("note", "unknown")))
    for o in r["outputs"]:
        for comp, m in o["components"].items():
            if m.startswith("unknown"):
                out.append("output %s.%s %s" % (o["semantic"], comp, m))
    f = r["features"]
    if f["tessellated"]:
        out.append("tessellated patch (corners fetched three times, barycentrics in r0)")
    if f["vertex_texture"]:
        out.append("samples a texture in the vertex shader (t%s)" % ",".join(map(str, r["textures"])))
    if r["pass"] == "fur_physics_prepass":
        out.append("fur physics prepass: writes the simulated tips with memexport, which the decompiled HLSL drops")
    return sorted(set(out))


# ---------------------------------------------------------------- driver

def write_json(f, doc):
    """Standard JSON laid out for reading and diffing: the small sections indented, then one
    line per shader."""
    f.write("{\n")
    keys = list(doc)
    for i, key in enumerate(keys):
        end = ",\n" if i + 1 < len(keys) else "\n"
        if key in ("vertex_shaders", "pixel_shaders"):
            f.write(' "%s": {\n' % key)
            items = list(doc[key].items())
            for j, (h, r) in enumerate(items):
                f.write('  "%s": %s%s\n' % (h, json.dumps(r, separators=(",", ":")), "," if j + 1 < len(items) else ""))
            f.write(" }" + end)
        else:
            f.write(' "%s": %s%s' % (key, json.dumps(doc[key], indent=1).replace("\n", "\n "), end))
    f.write("}\n")


def interpolator_table(vs_results):
    """{vs hash: {(semantic, comp letter): meaning}}."""
    out = {}
    for h, r in vs_results.items():
        out[h] = {(o["semantic"], comp): m for o in r["outputs"] for comp, m in o["components"].items()}
    return out


def compatible_partners(ps_semantics, partners, table):
    """The vertex shaders a pixel shader can really be drawn with. scan_materials pairs every
    vertex and pixel shader of the same model and technique, which over-matches models with
    several materials. D3D links the stages by semantic, so keep the vertex shaders whose
    outputs are exactly the pixel shader's inputs, else those that cover them, else all."""
    outs = {vs: {sem for sem, _ in table.get(vs, {})} for vs in partners}
    for test in (lambda o: o == ps_semantics, lambda o: o >= ps_semantics):
        keep = {vs: n for vs, n in partners.items() if vs in table and test(outs[vs])}
        if keep:
            return keep
    return dict(partners)


def make_interp_meaning(partners, table):
    """meaning(semantic, comp) -> (what the paired vertex shaders write there, whether they all
    agree). A component written as zero by some partners loses to a real meaning."""
    def meaning(sem, comp):
        votes = collections.Counter()
        for vs, n in partners.items():
            m = table.get(vs, {}).get((sem, comp))
            if m is not None:
                votes[m] += n
        if len(votes) > 1:
            votes.pop("zero", None)
        if not votes:
            return None, set()
        best = min(votes.items(), key=lambda kv: (-kv[1], kv[0]))[0]  # ties broken by name, for a stable output
        return best, set(votes)
    return meaning


def explain(h, sh, pa):
    """Print what the analysis saw in one pixel shader (for spot checks)."""
    print("== %s" % h)
    for slot, s in sorted(pa.slots.items()):
        print("  t%-2d %-14s %s coords %s" % (slot, pa.roles[slot], ["1D", "2D", "3D", "cube"][s["dim"]], [sh.dag.text(c, 3)[:60] for c in s["fetches"][0]]))
    print("  colour products, grouped by lighting labels and material textures (count, example):")
    groups = collections.OrderedDict()
    for t, kinds, slots, consts in pa.terms:
        key = (tuple(sorted(kinds)), tuple(sorted(s for s in slots if s not in GLOBAL_SAMPLERS)))
        groups.setdefault(key, []).append(t)
    for (kinds, slots), ts in groups.items():
        example = " * ".join(sorted(pa.label(a)[:70] for a in ts[0]))
        print("    [%s] t%s x%d: %s" % (",".join(kinds), ",t".join(map(str, slots)) or "-", len(ts), example))
    print("  alpha products:")
    for t in pa.alpha_terms[:8]:
        print("    " + " * ".join(sorted(pa.label(a) for a in t)))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--dump", default=os.path.join(ROOT, "shader_dump"))
    ap.add_argument("--hlsl", required=True)
    ap.add_argument("--materials", required=True)
    ap.add_argument("--out", default=os.path.join(ROOT, "data", "materials", "model_shaders.json"))
    ap.add_argument("--explain", nargs="*", default=[], help="print the analysis of these pixel shader hashes")
    args = ap.parse_args()

    shaders = load_shaders(args.dump, args.hlsl)
    names, techniques, refs, partners = load_materials(args.materials)
    print("%d asset shaders" % len(shaders))

    parsed, vs_results, ps_results, failures = {}, {}, {}, {}
    for h, (rel, blob, text) in sorted(shaders.items()):
        try:
            parsed[h] = Shader(text)
        except ValueError as e:
            failures[h] = str(e)
    for h, sh in parsed.items():
        if not sh.is_vs:
            continue
        rel, blob, _ = shaders[h]
        fetches = vertex_fetches(blob)
        r = VertexAnalysis(sh, fetches, vertex_semantics(blob, fetches), ConstantNames(names.get(h), VS_FIXED)).result()
        r["pass"] = pass_of(techniques.get(h))
        r["techniques"] = dict(techniques.get(h, {}))
        r["references"] = refs.get(h, 0)
        r["file"] = rel
        r["deviations"] = vs_deviations(r)
        r["fits_uber"] = not r["deviations"]
        vs_results[h] = r
    table = interpolator_table(vs_results)
    for h, sh in parsed.items():
        if sh.is_vs:
            continue
        paired = compatible_partners(set(v for k, v in sh.inputs.items()), partners.get(h, {}), table)
        pa = PixelAnalysis(sh, ConstantNames(names.get(h), PS_FIXED), make_interp_meaning(paired, table))
        r = pa.result()
        r["pass"] = pass_of(techniques.get(h))
        r["techniques"] = dict(techniques.get(h, {}))
        r["references"] = refs.get(h, 0)
        r["paired_vertex_shaders"] = sorted(paired)
        r["file"] = shaders[h][0]
        r["deviations"] = ps_deviations(r)
        r["fits_uber"] = not r["deviations"]
        r["fits_uber_extended"] = fits_with(r, set(EXTRA_PS_ROLES))
        ps_results[h] = r
        if h in args.explain:
            explain(h, sh, pa)

    summary = summarise(vs_results, ps_results, failures)
    doc = {
        "format": FORMAT_VERSION,
        "description": "Material description of every model shader, keyed by the runtime shader hash (src/gpu/guest_shaders.cpp). Written by tools/truenative/re/material_table.py; format in docs/re/material_table.md.",
        "summary": summary,
        "outside_uber": {
            "vertex_shaders": {h: "; ".join(r["deviations"]) for h, r in sorted(vs_results.items()) if r["deviations"]},
            "pixel_shaders": {h: "; ".join(r["deviations"]) for h, r in sorted(ps_results.items()) if not r["fits_uber_extended"]},
        },
        "vertex_shaders": dict(sorted(vs_results.items())),
        "pixel_shaders": dict(sorted(ps_results.items())),
    }
    os.makedirs(os.path.dirname(os.path.abspath(args.out)), exist_ok=True)
    with open(args.out, "w", newline="\n") as f:
        write_json(f, doc)
    print(json.dumps(summary, indent=1))
    print("-> %s" % args.out)


EXTRA_PS_ROLES = ("specular_mask", "emissive", "colour_multiply", "alpha_mask", "albedo_multiply", "albedo_layer", "blend_mask", "parallax_height", "env_mask")


def fits_with(r, allowed):
    """True when every deviation of a pixel shader is one of the allowed extra roles."""
    for d in r["deviations"]:
        role = re.sub(r"^t\d+ ", "", d)
        if re.match(r"^t\d+ \w+ coordinates offset", d):
            role = "parallax_height"
        if role not in allowed:
            return False
    return True


def extra_role_fit(ps_results):
    """How many pixel shaders (and node references) would fit if the uber shader also had a
    switch for each extra role, added one by one in this order."""
    out = []
    for k in range(len(EXTRA_PS_ROLES) + 1):
        allowed = set(EXTRA_PS_ROLES[:k])
        fit = [r for r in ps_results.values() if fits_with(r, allowed)]
        out.append({"extra_roles": list(EXTRA_PS_ROLES[:k]), "shaders": len(fit), "references": sum(r["references"] for r in fit)})
    return out


def summarise(vs_results, ps_results, failures):
    def count(results, key):
        return dict(collections.Counter(key(r) for r in results.values()).most_common())

    vs_roles = collections.Counter(e["role"] for r in vs_results.values() for e in r["inputs"])
    ps_roles = collections.Counter(t["role"] for r in ps_results.values() for t in r["textures"])
    vs_full = sum(1 for r in vs_results.values() if not r["deviations"])
    ps_full = sum(1 for r in ps_results.values() if not r["deviations"])
    vs_unknown = sum(1 for r in vs_results.values() if any(e["role"] == "unknown" for e in r["inputs"]) or any(m.startswith("unknown") for o in r["outputs"] for m in o["components"].values()))
    ps_unknown = sum(1 for r in ps_results.values() if any(t["role"] == "other" for t in r["textures"]))
    ps_unresolved_uv = sum(1 for r in ps_results.values() if any("uv_set" in t and t["uv_set"] is None for t in r["textures"]))
    ps_ambiguous_uv = sum(1 for r in ps_results.values() if any(t.get("uv_set_ambiguous") for t in r["textures"]))
    refs_fit = lambda results: (sum(r["references"] for r in results.values() if not r["deviations"]), sum(r["references"] for r in results.values()))
    return {
        "vertex_shaders": len(vs_results),
        "pixel_shaders": len(ps_results),
        "parse_failures": failures,
        "vertex_fit_uber": vs_full,
        "vertex_with_unknown_role": vs_unknown,
        "vertex_references_fit_uber": refs_fit(vs_results),
        "vertex_semantic_source": count(vs_results, lambda r: r["semantic_source"]),
        "vertex_pass": count(vs_results, lambda r: r["pass"]),
        "vertex_input_roles": dict(vs_roles.most_common()),
        "pixel_fit_uber": ps_full,
        "pixel_with_other_role": ps_unknown,
        "pixel_with_unresolved_uv": ps_unresolved_uv,
        "pixel_with_ambiguous_uv": ps_ambiguous_uv,
        "pixel_references_fit_uber": refs_fit(ps_results),
        "pixel_pass": count(ps_results, lambda r: r["pass"]),
        "pixel_shadow_mode": count(ps_results, lambda r: r["shadow_mode"]),
        "pixel_texture_roles": dict(ps_roles.most_common()),
        "pixel_features": {k: sum(1 for r in ps_results.values() if r["features"][k]) for k in ("ALBEDO", "NORMALMAP", "RAMP", "ENVCUBE", "UV1MUL", "COLDISP", "FURSHELL", "GRAYSCALE")},
        "pixel_fit_with_extra_roles": extra_role_fit(ps_results),
        "pixel_deviation_kinds": dict(collections.Counter(re.sub(r"t\d+ ", "", d) for r in ps_results.values() for d in r["deviations"]).most_common()),
        "vertex_deviation_kinds": dict(collections.Counter(re.sub(r"\d+", "N", d) for r in vs_results.values() for d in r["deviations"]).most_common()),
    }


if __name__ == "__main__":
    main()
