#!/usr/bin/env python3
"""Decompile Xbox 360 (Xenos) shader containers into HLSL.

Input is the contiguous containers written by dump_shaders.py (0x102A11xx header, virtual
data, then the physical blob holding literal constants and the microcode).

The output is plain Shader Model 5 style HLSL that mirrors the hardware state the microcode
runs against, so a host renderer can feed it the same register values the game writes:

  cbuffer XeFloatConstants  (b0)  float4 c[256]      this stage's float constants
  cbuffer XeControlConstants(b1)  uint4 xe_bool[2]   256 bool constants, one bit each
                                  uint4 xe_loop[8]   32 loop constants, packed count/start/step
  t#/s#                                              texture fetch constant #

Vertex fetches become vertex inputs using the container's vertex declaration, and
interpolators use the container's usage/usage-index pairs, so a VS and PS built from the
same D3D effect link by semantic.

Usage:
  python tools/xenos_to_hlsl.py [inputs...] [--out shader_hlsl] [--jobs N] [--check]
  (inputs default to shader_dump/; directories are walked for *.bin)
"""
import argparse
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile

# ---------------------------------------------------------------- container

USAGES = ["POSITION", "BLENDWEIGHT", "BLENDINDICES", "NORMAL", "PSIZE", "TEXCOORD", "TANGENT",
          "BINORMAL", "TESSFACTOR", "POSITIONT", "COLOR", "FOG", "DEPTH", "SAMPLE"]


def u32(b, o):
    return struct.unpack_from(">I", b, o)[0]


class Container:
    def __init__(self, blob):
        self.blob = blob
        (self.flags, self.vsize, self.psize, _, self.ctab, self.dtab, self.soff,
         _, _) = struct.unpack_from(">9I", blob)
        if self.flags & 0xFFFFFF00 != 0x102A1100:
            raise ValueError("not a shader container")
        self.is_vs = bool(self.flags & 1)
        self.phys_off, self.ucode_size = struct.unpack_from(">II", blob, self.soff)
        start = self.vsize + self.phys_off
        if start + self.ucode_size > len(blob):
            raise ValueError("microcode runs past the end of the file")
        self.ucode = struct.unpack_from(">%dI" % (self.ucode_size // 4), blob, start)
        self.constants = self._constant_table()
        self.literals = self._definitions()
        self.vertex_elements, self.interpolators = self._io()

    def _constant_table(self):
        """D3DXSHADER_CONSTANTTABLE, when the build kept it: [(name, regset, index, count)]."""
        out = []
        if not self.ctab:
            return out
        t = self.ctab + 4
        try:
            _, _, _, n, info = struct.unpack_from(">5I", self.blob, t)
            for i in range(n):
                name, regset, index, count, _, _, _ = struct.unpack_from(">IHHHHII", self.blob, t + info + i * 20)
                s = self.blob[t + name:self.blob.index(b"\0", t + name)].decode("latin-1")
                out.append((s, regset, index, count))
        except (struct.error, ValueError):
            return []
        return out

    def _definitions(self):
        """Literal float4 constants from the definition table: {register: (x, y, z, w)}."""
        lits = {}
        if not self.dtab:
            return lits
        o = self.dtab + 0x14
        end = self.soff if self.soff > self.dtab else self.vsize
        while o + 8 <= end:
            w = u32(self.blob, o)
            if w == 0:
                break
            reg, count = w >> 16, w & 0xFFFF
            phys = u32(self.blob, o + 4)
            base = reg - 256 if not self.is_vs else reg
            for k in range(count // 4):
                p = self.vsize + phys + k * 16
                if p + 16 <= len(self.blob) and 0 <= base + k < 256:
                    lits[base + k] = struct.unpack_from(">4f", self.blob, p)
            o += 8
        return lits

    def _io(self):
        s = self.soff
        if self.is_vs:
            prefix, n_elem, n_tail = struct.unpack_from(">3I", self.blob, s + 0x18)
            entries = (self.vsize - (s + 0x24)) // 4
            if prefix + n_elem > entries:
                return [], []
            first = s + 0x24 + 4 * prefix
            elems = [u32(self.blob, first + 4 * i) for i in range(n_elem)]
            n_interp = max(0, entries - prefix - n_elem - n_tail)
            interps = [u32(self.blob, first + 4 * (n_elem + i)) for i in range(n_interp)]
            vertex_elements = [(e & 0xFFF, (e >> 12) & 0xF, (e >> 16) & 0xF) for e in elems]
        else:
            vertex_elements = []
            n_interp = max(0, (self.vsize - (s + 0x20)) // 4)
            interps = [u32(self.blob, s + 0x20 + 4 * i) for i in range(n_interp)]
        interpolators = []
        for v in interps:
            usage, index, reg, mask = (v >> 4) & 0xF, v & 0xF, (v >> 8) & 0xF, (v >> 12) & 0xF
            if usage < len(USAGES):
                interpolators.append((reg, USAGES[usage], index, mask))
        return vertex_elements, interpolators

    def name_for(self, regset, index):
        for name, rs, idx, cnt in self.constants:
            if rs == regset and idx <= index < idx + max(cnt, 1):
                return name if cnt <= 1 else "%s[%d]" % (name, index - idx)
        return None


# ---------------------------------------------------------------- microcode decoding

CF_NAMES = ["nop", "exec", "exec_end", "cond_exec", "cond_exec_end", "cond_exec_pred",
            "cond_exec_pred_end", "loop_start", "loop_end", "cond_call", "return", "cond_jmp",
            "alloc", "cond_exec_pred_clean", "cond_exec_pred_clean_end", "mark_vs_fetch_done"]
EXEC_OPS = {1, 2, 3, 4, 5, 6, 13, 14}
END_OPS = {2, 4, 6, 14}


class CF:
    def __init__(self, index, bits):
        self.index = index
        self.op = (bits >> 44) & 0xF
        self.name = CF_NAMES[self.op]
        self.bits = bits
        if self.op in EXEC_OPS:
            self.address = bits & 0xFFF
            self.count = (bits >> 12) & 7
            self.sequence = (bits >> 16) & 0xFFF
            self.bool_address = (bits >> 34) & 0xFF
            self.condition = (bits >> 42) & 1
        elif self.op in (7, 8, 9, 11):
            self.address = bits & 0x1FFF
            self.loop_id = (bits >> 16) & 0x1F
            self.is_unconditional = (bits >> 13) & 1
            self.is_predicated = (bits >> 14) & 1
            self.predicated_break = (bits >> 21) & 1
            self.bool_address = (bits >> 34) & 0xFF
            self.condition = (bits >> 42) & 1


def decode_cf(ucode):
    """Decode control flow up to the first instruction slot any exec points at."""
    cfs = []
    first_instr = len(ucode) // 3
    slot = 0
    while slot < first_instr and slot * 3 + 2 < len(ucode):
        d0, d1, d2 = ucode[slot * 3:slot * 3 + 3]
        for bits in (d0 | ((d1 & 0xFFFF) << 32), (d1 >> 16) | (d2 << 16)):
            cf = CF(len(cfs), bits)
            cfs.append(cf)
            if cf.op in EXEC_OPS and cf.count:
                first_instr = min(first_instr, cf.address)
        slot += 1
    # trim trailing nops after the last end
    last = max((c.index for c in cfs if c.op in END_OPS), default=len(cfs) - 1)
    return cfs[:last + 1]


def swz_vec(s):
    return "".join("xyzw"[((s >> (2 * i)) + i) & 3] for i in range(4))


VEC_OPS = ["add", "mul", "max", "min", "seq", "sgt", "sge", "sne", "frc", "trunc", "floor", "mad",
           "cndeq", "cndge", "cndgt", "dp4", "dp3", "dp2add", "cube", "max4", "setp_eq_push",
           "setp_ne_push", "setp_gt_push", "setp_ge_push", "kill_eq", "kill_gt", "kill_ge",
           "kill_ne", "dst", "maxa"]
VEC_ARGS = {"add": 2, "mul": 2, "max": 2, "min": 2, "seq": 2, "sgt": 2, "sge": 2, "sne": 2,
            "frc": 1, "trunc": 1, "floor": 1, "mad": 3, "cndeq": 3, "cndge": 3, "cndgt": 3,
            "dp4": 2, "dp3": 2, "dp2add": 3, "cube": 2, "max4": 1, "setp_eq_push": 2,
            "setp_ne_push": 2, "setp_gt_push": 2, "setp_ge_push": 2, "kill_eq": 2,
            "kill_gt": 2, "kill_ge": 2, "kill_ne": 2, "dst": 2, "maxa": 2}
SCL_OPS = ["adds", "adds_prev", "muls", "muls_prev", "muls_prev2", "maxs", "mins", "seqs", "sgts",
           "sges", "snes", "frcs", "truncs", "floors", "exp", "logc", "log", "rcpc", "rcpf", "rcp",
           "rsqc", "rsqf", "rsq", "maxas", "maxasf", "subs", "subs_prev", "setp_eq", "setp_ne",
           "setp_gt", "setp_ge", "setp_inv", "setp_pop", "setp_clr", "setp_rstr", "kills_eq",
           "kills_gt", "kills_ge", "kills_ne", "kills_one", "sqrt", "op41", "mulsc0", "mulsc1",
           "addsc0", "addsc1", "subsc0", "subsc1", "sin", "cos", "retain_prev"]
SCL_TWO = {"adds", "muls", "muls_prev2", "maxs", "mins", "maxas", "maxasf", "subs"}
SCL_NONE = {"setp_clr", "retain_prev"}
SCL_CONST = {"mulsc0", "mulsc1", "addsc0", "addsc1", "subsc0", "subsc1"}

FETCH_NAMES = {0: "vfetch", 1: "tfetch", 16: "getBorderColorFrac", 17: "getCompTexLOD",
               18: "getGradients", 19: "getWeights", 24: "setTexLOD", 25: "setGradientH",
               26: "setGradientV"}
VFETCH_FORMAT_COMPONENTS = {6: 4, 7: 4, 10: 3, 11: 3, 25: 2, 26: 4, 31: 2, 32: 4, 33: 1, 34: 2,
                            35: 4, 36: 1, 37: 2, 38: 4, 57: 3}


def sext(v, bits):
    return v - (1 << bits) if v & (1 << (bits - 1)) else v


# ---------------------------------------------------------------- HLSL generation

def fmt_float(f):
    if f != f:
        return "asfloat(0x7FC00000)"
    if f in (float("inf"), float("-inf")):
        return "asfloat(0x%08X)" % (0x7F800000 if f > 0 else 0xFF800000)
    r = repr(float(f))
    if "e" in r or "E" in r:
        return "%.9g" % f
    return r


class Translator:
    def __init__(self, c, source_name):
        self.c = c
        self.src = source_name
        self.lines = []
        self.indent = 1
        self.temps = set()
        self.temp_relative = False
        self.textures = {}  # fetch const -> dimension
        self.vfetch_inputs = {}  # (fetch const, offset) -> input name
        self.vfetch_full = {}  # last full fetch: const index for mini fetches
        self.exports = set()
        self.uses_a0 = self.uses_aL = self.uses_pred = False
        self.uses_loops = self.uses_calls = False
        self.uses_lod = self.uses_grad = False
        self.uses_cube = False
        self.warnings = []
        self.vertex_element_by_addr = {e[0]: e for e in c.vertex_elements}
        self.vertex_element_order = [e[0] for e in c.vertex_elements]
        self.vfetch_seen = 0

    def emit(self, s):
        self.lines.append("    " * self.indent + s)

    # --- operands ------------------------------------------------------------

    def temp(self, reg, rel):
        if rel:
            self.temp_relative = True
            self.uses_aL = True
            return "r[%d + xe_aL]" % reg if reg else "r[xe_aL]"
        self.temps.add(reg)
        return "r[%d]" % reg

    def const(self, idx, rel_mode):
        if rel_mode == "a0":
            self.uses_a0 = True
            return "c[%d + xe_a0]" % idx
        if rel_mode == "aL":
            self.uses_aL = True
            return "c[%d + xe_aL]" % idx
        if idx in self.c.literals:
            return "float4(%s)" % ", ".join(fmt_float(v) for v in self.c.literals[idx])
        return "c[%d]" % idx

    def alu_source(self, ins, n, const_slot):
        """Full float4 expression for ALU source n (1..3), before swizzle; plus metadata."""
        reg = ins["src%d_reg" % n]
        is_temp = ins["src%d_sel" % n]
        neg = ins["src%d_neg" % n]
        if is_temp:
            expr = self.temp(reg & 0x3F, reg & 0x40)
            absolute = bool(reg & 0x80)
        else:
            rel = ins["const_0_rel"] if const_slot == 0 else ins["const_1_rel"]
            mode = None
            if rel:
                mode = "a0" if ins["address_absolute"] else "aL"
            expr = self.const(reg, mode)
            absolute = bool(ins["abs_constants"])
        return expr, absolute, neg

    @staticmethod
    def wrap(expr, swz, absolute, neg):
        e = expr + ("" if swz == "xyzw" else "." + swz)
        if absolute:
            e = "abs(%s)" % e
        if neg:
            e = "-" + e
        return e

    # --- ALU -----------------------------------------------------------------

    def decode_alu(self, w0, w1, w2):
        return {
            "vector_dest": w0 & 0x3F, "vector_dest_rel": (w0 >> 6) & 1, "abs_constants": (w0 >> 7) & 1,
            "scalar_dest": (w0 >> 8) & 0x3F, "scalar_dest_rel": (w0 >> 14) & 1, "export": (w0 >> 15) & 1,
            "vmask": (w0 >> 16) & 0xF, "smask": (w0 >> 20) & 0xF, "vclamp": (w0 >> 24) & 1,
            "sclamp": (w0 >> 25) & 1, "scalar_opc": (w0 >> 26) & 0x3F,
            "src3_swz": w1 & 0xFF, "src2_swz": (w1 >> 8) & 0xFF, "src1_swz": (w1 >> 16) & 0xFF,
            "src3_neg": (w1 >> 24) & 1, "src2_neg": (w1 >> 25) & 1, "src1_neg": (w1 >> 26) & 1,
            "pred_condition": (w1 >> 27) & 1, "is_predicated": (w1 >> 28) & 1,
            "address_absolute": (w1 >> 29) & 1, "const_1_rel": (w1 >> 30) & 1, "const_0_rel": (w1 >> 31) & 1,
            "src3_reg": w2 & 0xFF, "src2_reg": (w2 >> 8) & 0xFF, "src1_reg": (w2 >> 16) & 0xFF,
            "vector_opc": (w2 >> 24) & 0x1F, "src3_sel": (w2 >> 29) & 1, "src2_sel": (w2 >> 30) & 1,
            "src1_sel": (w2 >> 31) & 1,
        }

    def export_target(self, idx):
        """HLSL lvalue for export register idx, or None if unsupported."""
        if self.c.is_vs:
            if idx == 62:
                self.exports.add("pos")
                return "xe_out.position"
            if idx == 63:
                self.exports.add("psize")
                return "xe_psize"
            if idx < 16:
                self.exports.add(idx)
                return "xe_o[%d]" % idx
        else:
            if idx < 4:
                self.exports.add(idx)
                return "xe_oC[%d]" % idx
            if idx == 61:
                self.exports.add("depth")
                return "xe_depth"
        return None

    def translate_alu(self, w0, w1, w2, addr):
        ins = self.decode_alu(w0, w1, w2)
        vop = VEC_OPS[ins["vector_opc"]] if ins["vector_opc"] < len(VEC_OPS) else "vop%d" % ins["vector_opc"]
        sop = SCL_OPS[ins["scalar_opc"]] if ins["scalar_opc"] < len(SCL_OPS) else "sop%d" % ins["scalar_opc"]
        export = ins["export"]
        vmask, smask = ins["vmask"], ins["smask"]
        if export:
            v_write = vmask & ~smask
            s_write = smask & ~vmask
            one_write = vmask & smask
            zero_write = (~(vmask | smask) & 0xF) if ins["scalar_dest_rel"] else 0
        else:
            v_write, s_write, one_write, zero_write = vmask, smask, 0, 0

        body = []
        side_effect_vec = vop.startswith(("kill", "setp", "maxa"))
        side_effect_scl = sop.startswith(("kills", "setp", "maxas"))
        do_vec = bool(v_write) or side_effect_vec
        # the scalar op always runs: its result becomes the next instruction's ps
        do_scl = True

        # sources: the vector op's constants take slot 0 then 1; the scalar op's constant
        # takes slot 1 if the vector op already used one
        vec_args = VEC_ARGS.get(vop, 2)
        const_slot = 0
        vsrc = []
        for n in range(1, vec_args + 1):
            expr, ab, neg = self.alu_source(ins, n, const_slot)
            if not ins["src%d_sel" % n]:
                const_slot += 1
            vsrc.append((expr, ab, neg, swz_vec(ins["src%d_swz" % n])))
        scl_const_slot = 1 if (not ins["src1_sel"] or not ins["src2_sel"]) else 0

        comment = "// %03d  %s / %s" % (addr, vop, sop)
        body.append(comment)
        pred = None
        if ins["is_predicated"]:
            self.uses_pred = True
            pred = "xe_p0" if ins["pred_condition"] else "!xe_p0"

        # --- vector
        v = [self.wrap(e, s, a, n) for e, a, n, s in vsrc]
        vexpr = None
        self.vbroadcast = False
        if do_vec:
            vexpr = self.vector_expr(vop, v, vsrc, body)
            if ins["vclamp"] and vexpr is not None:
                vexpr = "saturate(%s)" % vexpr
        if not v_write:
            vexpr = None  # evaluated only for its side effect (kill/setp/maxa)

        # --- scalar; retain_prev with nothing to write is a no-op
        sexpr = None
        if not (sop == "retain_prev" and not s_write):
            sexpr = self.scalar_expr(sop, ins, scl_const_slot, body)
            if ins["sclamp"] and sexpr is not None:
                sexpr = "saturate(%s)" % sexpr

        # A lone vector op writes its destination directly; with both ops live the results
        # go through xe_v / xe_ps so neither op sees the other's write.
        direct = vexpr is not None and sexpr is None

        def vec_value(m):
            if not direct:
                return "xe_v.%s" % m
            if self.vbroadcast:
                return vexpr
            if m == "xyzw":
                return vexpr
            if re.fullmatch(r"[A-Za-z_]\w*(\[[^\]]+\])?", vexpr):
                return "%s.%s" % (vexpr, m)
            return "(%s).%s" % (vexpr, m)

        if vexpr is not None and not direct:
            body.append("xe_v = %s;" % ("(%s).xxxx" % vexpr if self.vbroadcast else vexpr))
        if sexpr is not None and sexpr != "xe_ps":
            body.append("xe_ps = %s;" % sexpr)

        # --- writes
        if export:
            target = self.export_target(ins["vector_dest"])
            if target is None:
                body.append("// export to register %d not supported (memexport?)" % ins["vector_dest"])
            elif target == "xe_psize":
                # only .x of oPts is the point size
                if (v_write | s_write | one_write) & 1:
                    src = vec_value("x") if v_write & 1 else ("xe_ps" if s_write & 1 else "1.0")
                    body.append("xe_psize = %s;" % src)
            else:
                if vexpr is not None:
                    m = mask_str(v_write)
                    body.append("%s.%s = %s;" % (target, m, vec_value(m)))
                if s_write:
                    body.append("%s.%s = xe_ps;" % (target, mask_str(s_write)))
                if one_write:
                    body.append("%s.%s = 1.0;" % (target, mask_str(one_write)))
                if zero_write:
                    body.append("%s.%s = 0.0;" % (target, mask_str(zero_write)))
        else:
            if vexpr is not None:
                m = mask_str(v_write)
                body.append("%s.%s = %s;" % (self.temp(ins["vector_dest"], ins["vector_dest_rel"]), m, vec_value(m)))
            if s_write:
                body.append("%s.%s = xe_ps;" % (self.temp(ins["scalar_dest"], ins["scalar_dest_rel"]), mask_str(s_write)))
        body.extend(self.pending_after)
        self.pending_after = []
        self.emit_block(body, pred)

    def emit_block(self, body, pred):
        self.emit(body[0])
        scoped = pred or any(b.split(" ", 1)[0] in ("bool", "int", "float", "float2") for b in body[1:])
        if scoped:
            self.emit("if (%s) {" % pred if pred else "{")
            self.indent += 1
        for b in body[1:]:
            self.emit(b)
        if scoped:
            self.indent -= 1
            self.emit("}")

    def vector_expr(self, op, v, vsrc, body):
        a = v[0] if v else "0"
        b = v[1] if len(v) > 1 else "0"
        cc = v[2] if len(v) > 2 else "0"
        comp = lambda e, i: "(%s).%s" % (e, "xyzw"[i])
        if op == "add":
            return "%s + %s" % (a, b)
        if op == "mul":
            return "%s * %s" % (a, b)
        if op == "max":
            return a if a == b else "max(%s, %s)" % (a, b)
        if op == "min":
            return "min(%s, %s)" % (a, b)
        if op in ("seq", "sgt", "sge", "sne"):
            cmp = {"seq": "==", "sgt": ">", "sge": ">=", "sne": "!="}[op]
            return "float4((%s) %s (%s))" % (a, cmp, b)
        if op == "frc":
            return "frac(%s)" % a
        if op == "trunc":
            return "trunc(%s)" % a
        if op == "floor":
            return "floor(%s)" % a
        if op == "mad":
            return "%s * %s + %s" % (a, b, cc)
        if op in ("cndeq", "cndge", "cndgt"):
            cmp = {"cndeq": "==", "cndge": ">=", "cndgt": ">"}[op]
            return "select((%s) %s 0.0, %s, %s)" % (a, cmp, b, cc)
        if op == "dp4":
            self.vbroadcast = True
            return "dot(%s, %s)" % (a, b)
        if op == "dp3":
            self.vbroadcast = True
            return "dot((%s).xyz, (%s).xyz)" % (a, b)
        if op == "dp2add":
            self.vbroadcast = True
            return "dot((%s).xy, (%s).xy) + (%s).x" % (a, b, cc)
        if op == "cube":
            self.uses_cube = True
            return "xe_cube(float3(%s, %s, %s))" % (comp(a, 2), comp(a, 3), comp(a, 0))
        if op == "max4":
            self.vbroadcast = True
            return "max(max((%s).x, (%s).y), max((%s).z, (%s).w))" % (a, a, a, a)
        if op.startswith("setp_") and op.endswith("_push"):
            self.uses_pred = True
            cmp = {"setp_eq_push": "==", "setp_ne_push": "!=", "setp_gt_push": ">", "setp_ge_push": ">="}[op]
            body.append("bool xe_vp = (%s == 0.0) && (%s %s 0.0);" % (comp(a, 3), comp(b, 3), cmp))
            self.pending_after.append("xe_p0 = xe_vp;")
            self.vbroadcast = True
            return "((%s == 0.0) && (%s %s 0.0)) ? 0.0 : %s + 1.0" % (comp(a, 0), comp(b, 0), cmp, comp(a, 0))
        if op.startswith("kill_"):
            cmp = {"kill_eq": "==", "kill_gt": ">", "kill_ge": ">=", "kill_ne": "!="}[op]
            body.append("bool xe_vk = any((%s) %s (%s));" % (a, cmp, b))
            self.pending_after.append(self.kill_stmt("xe_vk"))
            self.vbroadcast = True
            return "xe_vk ? 1.0 : 0.0"
        if op == "dst":
            return "float4(1.0, %s * %s, %s, %s)" % (comp(a, 1), comp(b, 1), comp(a, 2), comp(b, 3))
        if op == "maxa":
            self.uses_a0 = True
            body.append("int xe_na = (int)clamp(floor(%s + 0.5), -256.0, 255.0);" % comp(a, 3))
            self.pending_after.append("xe_a0 = xe_na;")
            return "max(%s, %s)" % (a, b)
        self.warnings.append("unknown vector op %s" % op)
        return "0.0.xxxx /* unknown vector op %s */" % op

    def kill_stmt(self, cond):
        if self.c.is_vs:
            return "if (%s) { xe_kill_vertex = true; }" % cond
        return "if (%s) { discard; }" % cond

    def scalar_expr(self, op, ins, const_slot, body):
        swz = ins["src3_swz"]
        comp_a = "xyzw"[((swz >> 6) + 3) & 3]
        comp_b = "xyzw"[swz & 3]
        if op in SCL_CONST:
            # constant from src3 (component a), temp register packed into the opcode/swizzle
            reg2 = (ins["scalar_opc"] & 1) | (swz & 0x3C) | (ins["src3_sel"] << 1)
            rel = ins["const_0_rel"] if const_slot == 0 else ins["const_1_rel"]
            mode = ("a0" if ins["address_absolute"] else "aL") if rel else None
            ca = self.wrap(self.const(ins["src3_reg"], mode), comp_a, ins["abs_constants"], ins["src3_neg"])
            rb = self.wrap(self.temp(reg2, False), comp_b, False, ins["src3_neg"])
            o = {"mulsc": "*", "addsc": "+", "subsc": "-"}[op[:5]]
            return "%s %s %s" % (ca, o, rb)
        if op in SCL_NONE:
            if op == "retain_prev":
                return "xe_ps"
            self.uses_pred = True
            self.pending_after.append("xe_p0 = false;")
            return "asfloat(0x7F7FFFFF)"
        expr, absolute, neg = self.alu_source(ins, 3, const_slot)
        a = self.wrap(expr, comp_a, absolute, neg)
        b = self.wrap(expr, comp_b, absolute, neg)
        if op == "adds":
            return "%s + %s" % (a, b)
        if op == "adds_prev":
            return "%s + xe_ps" % a
        if op == "muls":
            return "%s * %s" % (a, b)
        if op == "muls_prev":
            return "%s * xe_ps" % a
        if op == "muls_prev2":
            return ("(xe_ps == -asfloat(0x7F7FFFFF) || !isfinite(xe_ps) || !isfinite(%s) || %s <= 0.0) ? "
                    "-asfloat(0x7F7FFFFF) : %s * xe_ps" % (b, b, a))
        if op == "maxs":
            return a if a == b else "max(%s, %s)" % (a, b)
        if op == "mins":
            return "min(%s, %s)" % (a, b)
        if op in ("seqs", "sgts", "sges", "snes"):
            cmp = {"seqs": "==", "sgts": ">", "sges": ">=", "snes": "!="}[op]
            return "((%s) %s 0.0) ? 1.0 : 0.0" % (a, cmp)
        if op == "frcs":
            return "frac(%s)" % a
        if op == "truncs":
            return "trunc(%s)" % a
        if op == "floors":
            return "floor(%s)" % a
        if op == "exp":
            return "exp2(%s)" % a
        if op == "log":
            return "log2(%s)" % a
        if op == "logc":
            return "xe_clamp_neg_inf(log2(%s))" % a
        if op == "rcp":
            return "1.0 / (%s)" % a
        if op == "rcpc":
            return "xe_clamp_inf(1.0 / (%s))" % a
        if op == "rcpf":
            return "xe_flush_inf(1.0 / (%s))" % a
        if op == "rsq":
            return "rsqrt(%s)" % a
        if op == "rsqc":
            return "xe_clamp_inf(rsqrt(%s))" % a
        if op == "rsqf":
            return "xe_flush_inf(rsqrt(%s))" % a
        if op in ("maxas", "maxasf"):
            self.uses_a0 = True
            rnd = "floor(%s + 0.5)" % a if op == "maxas" else "floor(%s)" % a
            body.append("int xe_nsa = (int)clamp(%s, -256.0, 255.0);" % rnd)
            self.pending_after.append("xe_a0 = xe_nsa;")
            return a if a == b else "max(%s, %s)" % (a, b)
        if op == "subs":
            return "%s - %s" % (a, b)
        if op == "subs_prev":
            return "%s - xe_ps" % a
        if op in ("setp_eq", "setp_ne", "setp_gt", "setp_ge"):
            self.uses_pred = True
            cmp = {"setp_eq": "==", "setp_ne": "!=", "setp_gt": ">", "setp_ge": ">="}[op]
            body.append("bool xe_np = (%s) %s 0.0;" % (a, cmp))
            self.pending_after.append("xe_p0 = xe_np;")
            return "xe_np ? 0.0 : 1.0"
        if op == "setp_inv":
            self.uses_pred = True
            body.append("float xe_sa = %s;" % a)
            self.pending_after.append("xe_p0 = (xe_sa == 1.0);")
            return "(xe_sa == 1.0) ? 0.0 : ((xe_sa == 0.0) ? 1.0 : xe_sa)"
        if op == "setp_pop":
            self.uses_pred = True
            body.append("float xe_sa = (%s) - 1.0;" % a)
            self.pending_after.append("xe_p0 = (xe_sa <= 0.0);")
            return "(xe_sa <= 0.0) ? 0.0 : xe_sa"
        if op == "setp_rstr":
            self.uses_pred = True
            body.append("float xe_sa = %s;" % a)
            self.pending_after.append("xe_p0 = (xe_sa == 0.0);")
            return "xe_sa"
        if op.startswith("kills_"):
            cmp = {"kills_eq": "== 0.0", "kills_gt": "> 0.0", "kills_ge": ">= 0.0",
                   "kills_ne": "!= 0.0", "kills_one": "== 1.0"}[op]
            body.append("bool xe_sk = (%s) %s;" % (a, cmp))
            self.pending_after.append(self.kill_stmt("xe_sk"))
            return "xe_sk ? 1.0 : 0.0"
        if op == "sqrt":
            return "sqrt(%s)" % a
        if op == "sin":
            return "sin(%s)" % a
        if op == "cos":
            return "cos(%s)" % a
        self.warnings.append("unknown scalar op %s" % op)
        return "0.0 /* unknown scalar op %s */" % op

    # --- fetch ---------------------------------------------------------------

    def translate_fetch(self, w0, w1, w2, addr):
        op = w0 & 0x1F
        name = FETCH_NAMES.get(op, "fetch%d" % op)
        is_predicated = (w1 >> 31) & 1
        pred = None
        if is_predicated:
            self.uses_pred = True
            pred = "xe_p0" if (w2 >> 31) & 1 else "!xe_p0"
        body = ["// %03d  %s" % (addr, name)]
        src_reg, src_rel = (w0 >> 5) & 0x3F, (w0 >> 11) & 1
        dst_reg, dst_rel = (w0 >> 12) & 0x3F, (w0 >> 18) & 1
        src = self.temp(src_reg, src_rel)
        dst = self.temp(dst_reg, dst_rel)
        dst_swz = w1 & 0xFFF
        if op == 0:
            value = self.vertex_fetch(w0, w1, w2, addr, body)
            self.write_fetch(body, dst, dst_swz, value)
        elif op == 1:
            value = self.texture_fetch(w0, w1, w2, src, body)
            self.write_fetch(body, dst, dst_swz, value)
        else:
            const = (w0 >> 20) & 0x1F
            swz = (w0 >> 26) & 0x3F
            coord = src + "." + "".join("xyzw"[(swz >> (2 * i)) & 3] for i in range(3))
            dim = (w2 >> 14) & 3
            if op == 24:
                self.uses_lod = True
                body.append("xe_lod = %s.x;" % src)
            elif op in (25, 26):
                self.uses_grad = True
                body.append("xe_grad_%s = %s.xyz;" % ("h" if op == 25 else "v", src))
            elif op == 16:
                self.write_fetch(body, dst, dst_swz, "0.0.xxxx")
            elif op == 17:
                tex = self.texture(const, dim)
                if self.c.is_vs:
                    self.write_fetch(body, dst, dst_swz, "0.0.xxxx")
                else:
                    self.write_fetch(body, dst, dst_swz, "%s.CalculateLevelOfDetail(s%d, %s).xxxx"
                                     % (tex, const, self.coord_expr(coord, dim)))
            elif op == 18:
                if self.c.is_vs:
                    self.write_fetch(body, dst, dst_swz, "0.0.xxxx")
                else:
                    self.write_fetch(body, dst, dst_swz, "float4(ddx(%s.xy), ddy(%s.xy))" % (src, src))
            elif op == 19:
                tex = self.texture(const, dim)
                body.append("float2 xe_ts = xe_tex_size(%s).xy;" % tex)
                self.write_fetch(body, dst, dst_swz, "float4(frac(%s.xy * xe_ts - 0.5), 0.0, 0.0)" % src)
            else:
                body.append("// unsupported fetch opcode %d" % op)
                self.warnings.append("fetch opcode %d" % op)
        self.emit_block(body, pred)

    def write_fetch(self, body, dst, dst_swz, value):
        body.append("xe_f = %s;" % value)
        writes = {}
        for i in range(4):
            sel = (dst_swz >> (3 * i)) & 7
            if sel < 4:
                writes[i] = "xe_f.%s" % "xyzw"[sel]
            elif sel == 4:
                writes[i] = "0.0"
            elif sel == 5:
                writes[i] = "1.0"
        if not writes:
            return
        if all(writes.get(i) == "xe_f.%s" % "xyzw"[i] for i in writes):
            m = "".join("xyzw"[i] for i in sorted(writes))
            body.append("%s.%s = xe_f.%s;" % (dst, m, m))
            return
        for i in sorted(writes):
            body.append("%s.%s = %s;" % (dst, "xyzw"[i], writes[i]))

    def vertex_fetch(self, w0, w1, w2, addr, body):
        const = ((w0 >> 20) & 0x1F) * 3 + ((w0 >> 25) & 3)
        is_mini = (w1 >> 30) & 1
        fmt = (w1 >> 16) & 0x3F
        exp_adjust = sext((w1 >> 24) & 0x3F, 6)
        offset = (w2 >> 8) & 0x7FFFFF
        if is_mini:
            const = self.vfetch_full.get("const", const)
        else:
            self.vfetch_full["const"] = const
        key = (const, offset)
        if key not in self.vfetch_inputs:
            self.vfetch_inputs[key] = ("v%d" % len(self.vfetch_inputs), fmt, addr)
        name = self.vfetch_inputs[key][0]
        body[0] += "  vf%d+%d fmt %d%s" % (const, offset, fmt, " (mini)" if is_mini else "")
        value = "xe_in.%s" % name
        if exp_adjust:
            value = "(%s * %s)" % (value, fmt_float(2.0 ** exp_adjust))
        return value

    def texture(self, const, dim):
        dims = self.textures.setdefault(const, set())
        dims.add(dim)
        return "t%d%s" % (const, "" if len(dims) == 1 and dim == next(iter(dims)) else "_" + "1D 2D 3D Cube".split()[dim])

    def coord_expr(self, coord, dim):
        if dim == 0:
            return coord + ".x"
        if dim == 1:
            return coord + ".xy"
        if dim == 2:
            return coord + ".xyz"
        self.uses_cube = True
        return "xe_cube_dir(%s.xyz)" % coord

    def texture_fetch(self, w0, w1, w2, src, body):
        const = (w0 >> 20) & 0x1F
        denorm = (w0 >> 25) & 1
        swz = (w0 >> 26) & 0x3F
        use_comp_lod = (w1 >> 28) & 1
        use_reg_lod = (w1 >> 29) & 1
        use_reg_grad = w2 & 1
        lod_bias = sext((w2 >> 2) & 0x7F, 7) / 16.0
        dim = (w2 >> 14) & 3
        offs = [sext((w2 >> s) & 0x1F, 5) / 2.0 for s in (16, 21, 26)]
        tex = self.texture(const, dim)
        body[0] += "  tf%d %s" % (const, "1D 2D 3D Cube".split()[dim])
        coord = src + "." + "".join("xyzw"[(swz >> (2 * i)) & 3] for i in range(3))
        ncomp = {0: 1, 1: 2, 2: 3, 3: 3}[dim]
        cexpr = "%s.%s" % (src, "".join("xyzw"[(swz >> (2 * i)) & 3] for i in range(ncomp)))
        if dim != 3 and (denorm or any(offs[:ncomp])):
            size = "xe_tex_size(%s).%s" % (tex, "xyz"[:ncomp])
            if denorm:
                cexpr = "(%s) / %s" % (cexpr, size)
            if any(offs[:ncomp]):
                ov = offs[:ncomp]
                ovec = fmt_float(ov[0]) if ncomp == 1 else "float%d(%s)" % (ncomp, ", ".join(fmt_float(x) for x in ov))
                cexpr = "(%s) + %s / %s" % (cexpr, ovec, size)
        if dim == 3:
            self.uses_cube = True
            cexpr = "xe_cube_dir(%s)" % coord
        sampler = "s%d" % const
        if self.c.is_vs:
            lod = "xe_lod" if use_reg_lod else "0.0"
            if use_reg_lod:
                self.uses_lod = True
            if lod_bias:
                lod = "%s + %s" % (lod, fmt_float(lod_bias))
            return "%s.SampleLevel(%s, %s, %s)" % (tex, sampler, cexpr, lod)
        if use_reg_lod:
            self.uses_lod = True
            lod = "xe_lod" + (" + %s" % fmt_float(lod_bias) if lod_bias else "")
            if use_comp_lod:
                lod = "%s.CalculateLevelOfDetail(%s, %s) + %s" % (tex, sampler, cexpr, lod)
            return "%s.SampleLevel(%s, %s, %s)" % (tex, sampler, cexpr, lod)
        if use_reg_grad:
            self.uses_grad = True
            n = {0: "x", 1: "xy", 2: "xyz", 3: "xyz"}[dim]
            return "%s.SampleGrad(%s, %s, xe_grad_h.%s, xe_grad_v.%s)" % (tex, sampler, cexpr, n, n)
        if lod_bias:
            return "%s.SampleBias(%s, %s, %s)" % (tex, sampler, cexpr, fmt_float(lod_bias))
        return "%s.Sample(%s, %s)" % (tex, sampler, cexpr)

    # --- exec blocks ---------------------------------------------------------

    def exec_block(self, cf):
        for i in range(cf.count):
            addr = cf.address + i
            base = addr * 3
            if base + 2 >= len(self.c.ucode):
                self.emit("// instruction %d past end of microcode" % addr)
                self.warnings.append("instruction past end")
                continue
            w0, w1, w2 = self.c.ucode[base:base + 3]
            if (cf.sequence >> (2 * i)) & 1:
                self.translate_fetch(w0, w1, w2, addr)
            else:
                self.translate_alu(w0, w1, w2, addr)

    def exec_condition(self, cf):
        if cf.op in (3, 4, 13, 14):
            return "%sxe_bool_const(%d)" % ("" if cf.condition else "!", cf.bool_address)
        if cf.op in (5, 6):
            self.uses_pred = True
            return "xe_p0" if cf.condition else "!xe_p0"
        return None

    def translate_structured(self, cfs):
        for cf in cfs:
            if cf.op in EXEC_OPS:
                cond = self.exec_condition(cf)
                self.emit("// cf %d: %s %s" % (cf.index, cf.name, "" if cond is None else "(%s)" % cond))
                if cond:
                    self.emit("if (%s) {" % cond)
                    self.indent += 1
                self.exec_block(cf)
                if cond:
                    self.indent -= 1
                    self.emit("}")
                if cf.op in END_OPS:
                    break

    def translate_pc(self, cfs):
        """General control flow: a program counter over CF indices."""
        self.uses_loops = any(c.op in (7, 8) for c in cfs)
        self.uses_calls = any(c.op in (9, 10) for c in cfs)
        end = len(cfs)
        self.emit("uint xe_pc = 0;")
        if self.uses_loops:
            self.uses_aL = True
            self.emit("int xe_loop_count[4] = { 0, 0, 0, 0 };")
            self.emit("int xe_loop_aL[4] = { 0, 0, 0, 0 };")
            self.emit("int xe_loop_depth = 0;")
        if self.uses_calls:
            self.emit("uint xe_call_stack[4] = { 0, 0, 0, 0 };")
            self.emit("int xe_call_depth = 0;")
        self.emit("[loop] for (uint xe_guard = 0; xe_guard < 65536 && xe_pc < %d; ++xe_guard) {" % end)
        self.indent += 1
        self.emit("[forcecase] switch (xe_pc) {")
        for cf in cfs:
            self.emit("case %d: {  // %s" % (cf.index, cf.name))
            self.indent += 1
            nxt = cf.index + 1
            if cf.op in EXEC_OPS:
                cond = self.exec_condition(cf)
                if cond:
                    self.emit("if (%s) {" % cond)
                    self.indent += 1
                self.exec_block(cf)
                if cond:
                    self.indent -= 1
                    self.emit("}")
                self.emit("xe_pc = %d;" % (end if cf.op in END_OPS else nxt))
            elif cf.op == 7:  # loop_start
                self.emit("uint xe_lc = xe_loop_const(%d);" % cf.loop_id)
                self.emit("xe_loop_count[xe_loop_depth] = xe_loop_count_of(xe_lc);")
                self.emit("xe_loop_aL[xe_loop_depth] = xe_aL;")
                self.emit("xe_aL = xe_loop_start_of(xe_lc);")
                self.emit("++xe_loop_depth;")
                self.emit("xe_pc = xe_loop_count[xe_loop_depth - 1] != 0 ? %d : %d;" % (nxt, cf.address))
                self.emit("if (xe_loop_count[xe_loop_depth - 1] == 0) { --xe_loop_depth; xe_aL = xe_loop_aL[xe_loop_depth]; }")
            elif cf.op == 8:  # loop_end
                brk = ""
                if cf.predicated_break:
                    self.uses_pred = True
                    brk = " && %sxe_p0" % ("!" if cf.condition else "")
                self.emit("uint xe_lc = xe_loop_const(%d);" % cf.loop_id)
                self.emit("xe_aL += xe_loop_step_of(xe_lc);")
                self.emit("--xe_loop_count[xe_loop_depth - 1];")
                self.emit("if (xe_loop_count[xe_loop_depth - 1] > 0%s) { xe_pc = %d; }" % (brk, cf.address))
                self.emit("else { --xe_loop_depth; xe_aL = xe_loop_aL[xe_loop_depth]; xe_pc = %d; }" % nxt)
            elif cf.op in (9, 11):  # cond_call / cond_jmp
                cond = self.branch_condition(cf)
                if cf.op == 9:
                    self.emit("if (%s) { xe_call_stack[xe_call_depth++] = %d; xe_pc = %d; } else { xe_pc = %d; }"
                              % (cond, nxt, cf.address, nxt))
                else:
                    self.emit("xe_pc = (%s) ? %d : %d;" % (cond, cf.address, nxt))
            elif cf.op == 10:  # return
                self.emit("xe_pc = xe_call_depth > 0 ? xe_call_stack[--xe_call_depth] : %d;" % end)
            else:
                self.emit("xe_pc = %d;" % nxt)
            self.emit("break;")
            self.indent -= 1
            self.emit("}")
        self.emit("default: xe_pc = %d; break;" % end)
        self.emit("}")
        self.indent -= 1
        self.emit("}")

    def branch_condition(self, cf):
        if cf.is_unconditional:
            return "true"
        if cf.is_predicated:
            self.uses_pred = True
            return "xe_p0" if cf.condition else "!xe_p0"
        return "%sxe_bool_const(%d)" % ("" if cf.condition else "!", cf.bool_address)

    # --- whole shader --------------------------------------------------------

    def translate(self):
        self.pending_after = []
        cfs = decode_cf(self.c.ucode)
        structured = all(cf.op in EXEC_OPS or cf.op in (0, 12, 15) for cf in cfs)
        if structured:
            self.translate_structured(cfs)
        else:
            self.translate_pc(cfs)
        return self.assemble(cfs, structured)

    def assemble(self, cfs, structured):
        c = self.c
        out = []
        kind = "vertex" if c.is_vs else "pixel"
        out.append("// Decompiled Xenos %s shader: %s" % (kind, self.src))
        out.append("// microcode %d bytes, %d cf instructions%s" % (
            c.ucode_size, len(cfs), "" if structured else ", general control flow"))
        for w in sorted(set(self.warnings)):
            out.append("// WARNING: %s" % w)
        if c.constants:
            out.append("// constant table:")
            for name, rs, idx, cnt in c.constants:
                out.append("//   %-24s %s%d%s" % (name, "bifs"[rs] if rs < 4 else "?", idx,
                                                  "" if cnt <= 1 else "..%d" % (idx + cnt - 1)))
        out.append("")
        out.append("cbuffer XeFloatConstants : register(b0) { float4 c[256]; };")
        out.append("cbuffer XeControlConstants : register(b1) { uint4 xe_bool[2]; uint4 xe_loop[8]; };")
        out.append("")
        for const in sorted(self.textures):
            dims = sorted(self.textures[const])
            for i, dim in enumerate(dims):
                tname = "t%d" % const if len(dims) == 1 else "t%d_%s" % (const, "1D 2D 3D Cube".split()[dim])
                ttype = ["Texture1D", "Texture2D", "Texture3D", "TextureCube"][dim]
                nm = c.name_for(3, const)
                out.append("%s<float4> %s : register(t%d);%s" % (ttype, tname, const, "  // " + nm if nm else ""))
            out.append("SamplerState s%d : register(s%d);" % (const, const))
        if self.textures:
            out.append("")
        out.extend(HELPERS_COMMON)
        if self.uses_cube:
            out.extend(HELPERS_CUBE)
        if self.textures:
            out.extend(HELPERS_TEX)
        out.append("")

        # I/O structs
        fetch_slots = {v[2] for v in self.vfetch_inputs.values()}
        self.addr_mapping_ok = bool(fetch_slots) and fetch_slots <= set(self.vertex_element_by_addr)
        if c.is_vs:
            out.append("struct XeVertexInput {")
            used = set()
            for key, (name, fmt, addr) in sorted(self.vfetch_inputs.items(), key=lambda kv: kv[1][0]):
                sem = self.vertex_semantic(key, addr, used)
                out.append("    float4 %s : %s;  // fetch const %d, offset %d dwords, format %d" % (name, sem, key[0], key[1], fmt))
            if not self.vfetch_inputs:
                out.append("    uint xe_vertex_id : SV_VertexID;")
            out.append("};")
            out.append("struct XeVertexOutput {")
            interp_regs = {}
            for reg, usage, index, mask in c.interpolators:
                interp_regs[reg] = "%s%d" % (usage, index)
            for reg in sorted(set(r for r in self.exports if isinstance(r, int)) | set(interp_regs)):
                sem = interp_regs.get(reg, "TEXCOORD%d" % (reg + 16))
                out.append("    float4 o%d : %s;" % (reg, sem))
            out.append("    float4 position : SV_Position;")
            if "psize" in self.exports:
                out.append("    float psize : PSIZE;")
            out.append("};")
            out.append("")
            out.append("XeVertexOutput main(XeVertexInput xe_in)")
            out.append("{")
            out.append("    XeVertexOutput xe_out = (XeVertexOutput)0;")
            out.append("    float4 xe_o[16] = (float4[16])0;")
            if "psize" in self.exports:
                out.append("    float xe_psize = 0.0;")
            out.append("    bool xe_kill_vertex = false;")
        else:
            out.append("struct XePixelInput {")
            for reg, usage, index, mask in c.interpolators:
                out.append("    float4 i%d : %s%d;" % (reg, usage, index))
            out.append("};")
            out.append("struct XePixelOutput {")
            if not self.exports:
                self.exports.add(0)
                out.append("    // the microcode exports nothing; oC0 keeps the signature valid")
            for reg in sorted(r for r in self.exports if isinstance(r, int)):
                out.append("    float4 oC%d : SV_Target%d;" % (reg, reg))
            if "depth" in self.exports:
                out.append("    float depth : SV_Depth;")
            out.append("};")
            out.append("")
            out.append("XePixelOutput main(XePixelInput xe_in)")
            out.append("{")
            out.append("    XePixelOutput xe_out = (XePixelOutput)0;")
            out.append("    float4 xe_oC[4] = (float4[4])0;")
            if "depth" in self.exports:
                out.append("    float4 xe_depth = 0.0;")

        if not c.is_vs:
            self.temps.update(reg for reg, _, _, _ in c.interpolators)
        if self.temp_relative:
            out.append("    float4 r[64] = (float4[64])0;")
        elif self.temps:
            out.append("    float4 %s;" % ", ".join("r%d = 0.0" % t for t in sorted(self.temps)))
        if not c.is_vs:
            for reg, usage, index, mask in c.interpolators:
                out.append("    r[%d] = xe_in.i%d;" % (reg, reg))
        out.append("    float4 xe_v = 0.0, xe_f = 0.0;")
        out.append("    float xe_s = 0.0, xe_ps = 0.0;")
        if self.uses_pred:
            out.append("    bool xe_p0 = false;")
        if self.uses_a0:
            out.append("    int xe_a0 = 0;")
        if self.uses_aL:
            out.append("    int xe_aL = 0;")
        if self.uses_lod:
            out.append("    float xe_lod = 0.0;")
        if self.uses_grad:
            out.append("    float3 xe_grad_h = 0.0, xe_grad_v = 0.0;")
        out.append("")
        out.extend(self.lines)
        out.append("")
        if c.is_vs:
            for reg in sorted(r for r in self.exports if isinstance(r, int)):
                out.append("    xe_out.o%d = xe_o[%d];" % (reg, reg))
            if "psize" in self.exports:
                out.append("    xe_out.psize = xe_psize;")
            out.append("    if (xe_kill_vertex) { xe_out.position = asfloat(0x7FC00000).xxxx; }")
        else:
            for reg in sorted(r for r in self.exports if isinstance(r, int)):
                out.append("    xe_out.oC%d = xe_oC[%d];" % (reg, reg))
            if "depth" in self.exports:
                out.append("    xe_out.depth = xe_depth.x;")
        out.append("    return xe_out;")
        out.append("}")
        text = "\n".join(out) + "\n"
        if not self.temp_relative:
            text = re.sub(r"\br\[(\d+)\]", r"r\1", text)
        return text

    def vertex_semantic(self, key, addr, used):
        """Semantic for a vertex fetch. Each vertex element names the slot of the vfetch
        D3D patches when it binds a declaration, so match on that; when the slots do not
        line up (an element whose fetch the compiler dropped), fall back to fetch order,
        then to a TEXCOORD above the D3D range."""
        elems = self.c.vertex_elements
        idx = sorted(self.vfetch_inputs, key=lambda k: self.vfetch_inputs[k][0]).index(key)
        elem = self.vertex_element_by_addr.get(addr)
        if elem is None and idx < len(elems) and not self.addr_mapping_ok:
            elem = elems[idx]
        if elem is not None:
            _, usage, uidx = elem
            sem = "%s%d" % (USAGES[usage] if usage < len(USAGES) else "ATTR", uidx)
        else:
            sem = "TEXCOORD%d" % (16 + idx)
        while sem in used:
            sem = "TEXCOORD%d" % (16 + len(used))
        used.add(sem)
        return sem


def mask_str(m):
    return "".join("xyzw"[i] for i in range(4) if m & (1 << i))


HELPERS_COMMON = [
    "bool xe_bool_const(uint i) { return (xe_bool[i >> 7][(i >> 5) & 3] >> (i & 31)) & 1; }",
    "uint xe_loop_const(uint i) { return xe_loop[i >> 2][i & 3]; }",
    "int xe_loop_count_of(uint v) { return (int)(v & 0xFF); }",
    "int xe_loop_start_of(uint v) { return (int)((v >> 8) & 0xFF); }",
    "int xe_loop_step_of(uint v) { return ((int)(v << 8)) >> 24; }",
    "float xe_clamp_inf(float x) { return clamp(x, -asfloat(0x7F7FFFFF), asfloat(0x7F7FFFFF)); }",
    "float xe_clamp_neg_inf(float x) { return max(x, -asfloat(0x7F7FFFFF)); }",
    "float xe_flush_inf(float x) { return isinf(x) ? 0.0 : x; }",
]
HELPERS_CUBE = [
    "// cube: dest = (tc, sc, 2 * major axis, face id), as the Xenos ALU computes it",
    "float4 xe_cube(float3 d)",
    "{",
    "    float3 a = abs(d);",
    "    if (a.z >= a.x && a.z >= a.y) return float4(-d.y, d.z < 0.0 ? -d.x : d.x, 2.0 * d.z, d.z < 0.0 ? 5.0 : 4.0);",
    "    if (a.y >= a.x) return float4(d.y < 0.0 ? -d.z : d.z, d.x, 2.0 * d.y, d.y < 0.0 ? 3.0 : 2.0);",
    "    return float4(-d.y, d.x < 0.0 ? d.z : -d.z, 2.0 * d.x, d.x < 0.0 ? 1.0 : 0.0);",
    "}",
    "// tfetchCube takes (s, t, face) with s and t in [1, 2]; turn it back into a direction",
    "float3 xe_cube_dir(float3 stf)",
    "{",
    "    float sc = (stf.x - 1.5) * 2.0, tc = (stf.y - 1.5) * 2.0;",
    "    uint face = (uint)round(stf.z);",
    "    if (face == 0) return float3(1.0, -tc, -sc);",
    "    if (face == 1) return float3(-1.0, -tc, sc);",
    "    if (face == 2) return float3(sc, 1.0, tc);",
    "    if (face == 3) return float3(sc, -1.0, -tc);",
    "    if (face == 4) return float3(sc, -tc, 1.0);",
    "    return float3(-sc, -tc, -1.0);",
    "}",
]
HELPERS_TEX = [
    "float3 xe_tex_size(Texture1D<float4> t) { uint w, m; t.GetDimensions(0, w, m); return float3(w, 1, 1); }",
    "float3 xe_tex_size(Texture2D<float4> t) { uint w, h, m; t.GetDimensions(0, w, h, m); return float3(w, h, 1); }",
    "float3 xe_tex_size(Texture3D<float4> t) { uint w, h, d, m; t.GetDimensions(0, w, h, d, m); return float3(w, h, d); }",
    "float3 xe_tex_size(TextureCube<float4> t) { uint w, h, m; t.GetDimensions(0, w, h, m); return float3(w, h, 1); }",
]


def decompile(blob, name):
    return Translator(Container(blob), name).translate()


# ---------------------------------------------------------------- driver

def find_compiler():
    # the DXC the build uses first; a PATH fxc may be the Xbox 360 SDK's, which cannot build
    # shader model 5
    here = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    bundled = os.path.join(here, "thirdparty", "dxc", "bin", "x64", "dxc.exe")
    if os.path.isfile(bundled):
        return "dxc", bundled
    for exe in ("dxc", "fxc"):
        p = shutil.which(exe)
        if p:
            return exe, p
    kits = r"C:\Program Files (x86)\Windows Kits\10\bin"
    if os.path.isdir(kits):
        for ver in sorted(os.listdir(kits), reverse=True):
            for exe in ("dxc", "fxc"):
                p = os.path.join(kits, ver, "x64", exe + ".exe")
                if os.path.isfile(p):
                    return exe, p
    return None, None


def check(path, is_vs, compiler):
    kind, exe = compiler
    profile = ("vs" if is_vs else "ps") + ("_6_0" if kind == "dxc" else "_5_0")
    with tempfile.TemporaryDirectory() as tmp:
        outp = os.path.join(tmp, "o.bin")
        cmd = [exe, "-nologo", "-T", profile, "-E", "main", "-Fo", outp, path] if kind == "fxc" else \
              [exe, "-T", profile, "-E", "main", "-Fo", outp, path]
        r = subprocess.run(cmd, capture_output=True, text=True)
        return r.returncode == 0, (r.stderr or r.stdout).strip()


def work(job):
    src, dst, compiler = job
    try:
        blob = open(src, "rb").read()
        c = Container(blob)
        text = Translator(c, os.path.basename(src)).translate()
    except Exception as e:  # noqa: BLE001 - report every failure, keep going
        return src, "decompile", "%s: %s" % (type(e).__name__, e)
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    with open(dst, "w", newline="\n") as f:
        f.write(text)
    if compiler:
        ok, msg = check(dst, c.is_vs, compiler)
        if not ok:
            return src, "compile", msg.splitlines()[0] if msg else "failed"
    return src, "ok", ""


def main():
    here = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("inputs", nargs="*", default=[os.path.join(here, "shader_dump")])
    ap.add_argument("--out", default=os.path.join(here, "shader_hlsl"))
    ap.add_argument("--jobs", type=int, default=os.cpu_count())
    ap.add_argument("--check", action="store_true", help="compile every output with dxc/fxc")
    args = ap.parse_args()

    compiler = None
    if args.check:
        compiler = find_compiler()
        if not compiler[0]:
            sys.exit("--check: no dxc or fxc found (PATH or Windows SDK)")
        print("checking with", compiler[1])

    jobs = []
    for inp in args.inputs:
        if os.path.isfile(inp):
            jobs.append((inp, os.path.join(args.out, os.path.splitext(os.path.basename(inp))[0] + ".hlsl"), compiler))
            continue
        for root, _, files in os.walk(inp):
            for fn in files:
                if fn.endswith(".bin"):
                    src = os.path.join(root, fn)
                    rel = os.path.splitext(os.path.relpath(src, inp))[0] + ".hlsl"
                    jobs.append((src, os.path.join(args.out, rel), compiler))
    if not jobs:
        sys.exit("no .bin shaders found")

    import multiprocessing
    counts = {"ok": 0, "decompile": 0, "compile": 0}
    failures = []
    with multiprocessing.Pool(args.jobs) as pool:
        for n, (src, status, msg) in enumerate(pool.imap_unordered(work, jobs, chunksize=16), 1):
            counts[status] += 1
            if status != "ok":
                failures.append((status, src, msg))
            if n % 500 == 0 or n == len(jobs):
                print("%d/%d  ok %d  decompile errors %d  compile errors %d" % (
                    n, len(jobs), counts["ok"], counts["decompile"], counts["compile"]), flush=True)
    if failures:
        os.makedirs(args.out, exist_ok=True)
        with open(os.path.join(args.out, "failures.txt"), "w") as f:
            for status, src, msg in sorted(failures):
                f.write("%s\t%s\t%s\n" % (status, src, msg))
        print("failures written to", os.path.join(args.out, "failures.txt"))


if __name__ == "__main__":
    main()
