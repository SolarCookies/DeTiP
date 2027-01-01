#!/usr/bin/env python3
"""Group the game's compiled shaders into structural families.

Inputs
  * shader_dump/ and its manifest.csv, written by tools/dump_shaders.py (every compiled shader
    container in default.xex and the game packages).
  * HLSL decompiled from those containers by tools/xenos_to_hlsl.py (same relative paths, .hlsl).
  * optionally materials.json from scan_materials.py (which models and techniques use a shader,
    and the names of the constants they bind), and retip_pipelines.bin (the VS/PS pairs the PC port
    met at run time).

Every shader is described by features read from its HLSL: textures (slot and type), bool constants
it branches on, float constants it reads, relative constant addressing (skinning palettes),
vertex inputs, interpolators and render targets. On top of the exact hash, three coarser keys are
counted:
  * literal free: the HLSL with every literal number replaced, so shaders that differ only in
    baked in constants (colours, scales) fall together;
  * op sequence: the list of ALU, fetch and control flow operations without registers;
  * feature class: textures + bools + relative addressing + inputs/outputs.

Output: a JSON summary (families with members, weights and example files) and a short text
report on stdout.

Usage:
  python tools/truenative/re/shader_families.py --hlsl <dir from xenos_to_hlsl.py>
         [--dump shader_dump] [--materials materials.json] [--pipelines retip_pipelines.bin]
         [--out families.json]
Needs the xxhash package (pip install xxhash).
"""
import argparse
import collections
import csv
import json
import os
import re
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", "..", ".."))
sys.path.insert(0, HERE)
from scan_materials import runtime_hash  # noqa: E402

TEXTURE_RE = re.compile(r"^(Texture\w+)<float4> t(\d+) : register", re.M)
BOOL_RE = re.compile(r"xe_bool_const\((\d+)\)")
CONST_RE = re.compile(r"\bc\[(\d+)\]")
REL_RE = re.compile(r"\bc\[(\d+) \+ xe_a0\]")
VS_IN_RE = re.compile(r"float4 v\d+ : (\w+);\s*// fetch const (\d+), offset (\d+) dwords, format (\d+)")
INTERP_RE = re.compile(r"float4 [io]\d+ : (\w+);")
TARGET_RE = re.compile(r"oC(\d) : SV_Target")
OP_RE = re.compile(r"^\s*// (?:\d{3}  (.*)|cf \d+: (.*))$", re.M)
LITERAL_RE = re.compile(r"-?\d+\.\d+(?:[eE][-+]?\d+)?")
SAMPLE_RE = re.compile(r"xe_f = t(\d+)\.Sample\(s\d+, (.*)\);")
NDOTV_RE = re.compile(r"(r\d+)\.\w+ = saturate\(dot\(")
GLOBAL_SAMPLERS = {10: "pointshadow", 11: "global11", 12: "screen12", 13: "screen13", 14: "shadow_inner", 15: "shadow_outer", 20: "spotprojector0", 21: "spotprojector1"}


def is_normal_fetch(lines, i):
    """A normal map fetch writes two channels to a register that is then expanded with *2-1."""
    m = re.match(r"\s*(r\d+)\.xy = xe_f\.xy;", lines[i + 1]) if i + 1 < len(lines) else None
    if not m:
        return False
    reg = m.group(1)
    return any(l.strip().startswith(f"{reg}.xy = ({reg} * float4(2.0, -1.0") for l in lines[i + 2:i + 12])


def texture_roles(body):
    """Guess what each material texture is for from how it is sampled:
    env (cube map lookup), ramp (indexed by a saturated dot product, the N.V rim ramp),
    normal (two channels expanded with *2-1 and z rebuilt), uv0/uv1 (plain texture coordinate,
    .xy or the second set packed in .wz), or the fixed global samplers (shadow maps and so on)."""
    lines = body.split("\n")
    saturated = set()
    roles = {}
    for i, line in enumerate(lines):
        m = NDOTV_RE.search(line)
        if m:
            saturated.add(m.group(1))
        m = SAMPLE_RE.search(line)
        if not m:
            continue
        slot, coord = int(m.group(1)), m.group(2)
        if slot in GLOBAL_SAMPLERS:
            role = GLOBAL_SAMPLERS[slot]
        elif "xe_cube_dir" in coord:
            role = "env"
        elif coord.split(".")[0] in saturated:
            role = "ramp"
        elif is_normal_fetch(lines, i):
            role = "normal"
        else:
            role = "uv1" if coord.endswith(".wz") or coord.endswith(".zw") else "uv0"
        roles.setdefault(slot, role)
    return roles


def features(text):
    stage = "vs" if "vertex shader" in text.split("\n", 1)[0] else "ps"
    body = text[text.find("main("):]
    ops = []
    for alu, cf in OP_RE.findall(body):
        line = alu or ("cf " + cf)
        ops.append(re.sub(r"\s+", " ", line.strip()))
    return {
        "stage": stage,
        "textures": sorted((int(slot), kind.replace("Texture", "")) for kind, slot in TEXTURE_RE.findall(text)),
        "bools": sorted({int(b) for b in BOOL_RE.findall(body)}),
        "consts": sorted({int(c) for c in CONST_RE.findall(body)}),
        "relative": sorted({int(c) for c in REL_RE.findall(body)}),
        "vs_inputs": [(sem, int(fc), int(off), int(fmt)) for sem, fc, off, fmt in VS_IN_RE.findall(text)],
        "interp": INTERP_RE.findall(text) if stage == "ps" else [s for s in INTERP_RE.findall(text)],
        "targets": sorted({int(t) for t in TARGET_RE.findall(text)}),
        "alu": sum(1 for op in ops if not op.startswith(("cf", "tfetch", "vfetch"))),
        "ops": ops,
        "literal_free": LITERAL_RE.sub("#", re.sub(r"//[^\n]*", "", body)),
        "kill": "discard" in body or "clip(" in body,
        "texture_roles": texture_roles(body) if stage == "ps" else {},
    }


def feature_class(f):
    tex = ",".join(f"t{s}{k}" for s, k in f["textures"])
    bools = ",".join(map(str, f["bools"]))
    if f["stage"] == "vs":
        inputs = ",".join(sorted({sem for sem, *_ in f["vs_inputs"]}))
        return f"vs | in {inputs} | out {len(f['interp'])} | tex {tex} | b {bools} | rel {bool(f['relative'])}"
    return f"ps | in {len(f['interp'])} | tex {tex} | b {bools} | mrt {len(f['targets'])} | kill {f['kill']}"


SHADOW_NAME = re.compile(r"shadow|ztrans|cubez|spotcube|focuspt|extradirectional|frustum|textureprojection")
OPTIONAL_NAMES = ("coldisp", "grayscale", "parallax", "perturbation", "texturescroll", "viewposition", "tessellation", "grassparams", "normalisedtime", "viewmtx")


def pass_class(technique):
    """Depth only and fur physics passes are their own shaders; every other technique is the lit pass."""
    return {"shadowmappingdepthpass": "depth", "furphysicsprepass": "furprepass"}.get(technique, "lit")


def material_key(f, reg_names, technique):
    """The hand written shader a draw would need, independent of the shadow technique:
    material textures by role, the material bools (128 grayscale, 129 env map), the optional
    named parameters it reads, and for vertex shaders the vertex layout and deformers."""
    read = set()
    for reg in f["consts"]:
        n = reg_names.get(reg)
        read.add(sorted(n)[0].split("[")[0] if n else f"c{reg}")
    optional = sorted({o for o in OPTIONAL_NAMES for n in read if n == o or (n.startswith(o) and o != "viewposition")})
    kind = pass_class(technique)
    if f["stage"] == "ps":
        roles = sorted(r for s, r in f["texture_roles"].items() if s < 10)
        extra = ["fur_shell(c255)"] if "c255" in read else []
        if kind == "lit" and not any(n.startswith(("unitlight", "pointlight", "extradirectional")) for n in read):
            extra.append("unlit")
        return f"ps {kind} | " + " ".join(roles or ["untextured"]) + " | b " + ",".join(str(b) for b in f["bools"] if b in (128, 129)) + " | " + " ".join(optional + extra)
    inputs = sorted({sem for sem, *_ in f["vs_inputs"]})
    tangent = "tangent" if "TANGENT0" in inputs else ""
    skinned = "skinned" if f["relative"] else "rigid"
    # VS c5 is the fur shell offset, b0 says simulated fur tips (POSITION1) are valid this frame,
    # c6/c7 are blend shape weights, c40+ (unnamed) the wind sway rotations.
    fur = "fur_physics" if 0 in f["bools"] else ("fur_shell" if "c5" in read else "")
    blend = "blendshape" if "c6" in read else ""
    wind = "wind" if any(re.fullmatch(r"c4\d", n) for n in read) else ""
    vtf = "vertex_texture" if f["textures"] else ""
    return f"vs {kind} | " + " ".join(x for x in (skinned, tangent, fur, blend, wind, vtf) if x) + " | " + " ".join(optional)


def load_pipelines(path):
    pairs = []
    if not path or not os.path.exists(path):
        return pairs
    data = open(path, "rb").read()
    o = 16
    while o + 24 <= len(data):
        magic, _, _, _, _, size = struct.unpack_from("<6I", data, o)
        if magic != 0x4C505452 or size == 0:
            break
        vs, ps = struct.unpack_from("<2Q", data, o + 24)
        pairs.append(("%016X" % vs, "%016X" % ps))
        o += size
    return pairs


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--dump", default=os.path.join(ROOT, "shader_dump"))
    ap.add_argument("--hlsl", required=True)
    ap.add_argument("--materials")
    ap.add_argument("--pipelines", default=os.path.join(ROOT, "out", "build", "win-amd64-relwithdebinfo", "retip_pipelines.bin"))
    ap.add_argument("--out", default="families.json")
    args = ap.parse_args()

    # 1. every unique shader: runtime hash, source, features
    shaders = {}
    with open(os.path.join(args.dump, "manifest.csv")) as f:
        rows = list(csv.reader(f))[1:]
    occurrences = collections.Counter(r[5] for r in rows if r[5] and r[5] != "UNRESOLVED")
    for rel, n in occurrences.items():
        blob = open(os.path.join(args.dump, rel), "rb").read()
        h = runtime_hash(blob)
        hlsl = os.path.join(args.hlsl, os.path.splitext(rel)[0] + ".hlsl")
        if h in shaders or not os.path.exists(hlsl):
            continue
        feat = features(open(hlsl).read())
        feat.update(hash=h, file=rel.replace("\\", "/"), source="xex" if rel.startswith("xex") else "assets", occurrences=n)
        shaders[h] = feat
    for name in os.listdir(os.path.join(args.hlsl, "runtime")) if os.path.isdir(os.path.join(args.hlsl, "runtime")) else []:
        h = os.path.splitext(name)[0]
        if h not in shaders:
            feat = features(open(os.path.join(args.hlsl, "runtime", name)).read())
            feat.update(hash=h, file="runtime/" + name, source="runtime", occurrences=0)
            shaders[h] = feat

    # 2. weights: models and techniques using each shader, pipelines seen at run time
    models = collections.defaultdict(set)
    refs = collections.Counter()  # node references, counting each model asset once
    techniques = collections.defaultdict(collections.Counter)
    names = collections.defaultdict(dict)
    if args.materials:
        done = set()
        for rec in json.load(open(args.materials)):
            if rec["tag"] in done:
                continue
            done.add(rec["tag"])
            table = {"vs": rec["vs_constants"], "ps": rec["ps_constants"]}
            for kind, _, tech, h in rec["shaders"]:
                models[h].add(rec["tag"])
                refs[h] += 1
                techniques[h][rec["techniques"][tech] if tech is not None and tech < len(rec["techniques"]) else "?"] += 1
                for name, count, reg in table[kind]:
                    for i in range(count):
                        names[h].setdefault(reg + i, set()).add(name if count == 1 else f"{name}[{i}]")
    pipelines = load_pipelines(args.pipelines)
    seen = collections.Counter()
    for vs, ps in pipelines:
        seen[vs] += 1
        seen[ps] += 1

    # 3. families at three levels
    def group(keyfn):
        out = collections.defaultdict(list)
        for h, f in shaders.items():
            out[(f["stage"], keyfn(f))].append(h)
        return out

    levels = {
        "literal_free": group(lambda f: f["literal_free"]),
        "op_sequence": group(lambda f: "\n".join(f["ops"])),
        "feature_class": group(feature_class),
    }
    summary = {"shaders": len(shaders), "by_stage": collections.Counter(f["stage"] for f in shaders.values()), "by_source": collections.Counter(f["source"] for f in shaders.values()), "pipelines": len(pipelines), "levels": {}}
    for level, groups in levels.items():
        per_stage = collections.Counter(stage for stage, _ in groups)
        summary["levels"][level] = per_stage
        print(f"{level}: {dict(per_stage)}")

    families = []
    for (stage, key), members in levels["feature_class"].items():
        model_set = set().union(*(models[h] for h in members))
        tech = collections.Counter()
        for h in members:
            tech.update(techniques[h])
        regs = collections.defaultdict(collections.Counter)
        for h in members:
            for reg, ns in names[h].items():
                if reg in shaders[h]["consts"] or any(reg >= r for r in shaders[h]["relative"]):
                    regs[reg].update(ns)
        families.append({
            "stage": stage, "key": key, "shaders": len(members), "models": len(model_set),
            "runtime_seen": sum(1 for h in members if seen[h]),
            "techniques": tech.most_common(),
            "literal_free_variants": len({shaders[h]["literal_free"] for h in members}),
            "alu_range": [min(shaders[h]["alu"] for h in members), max(shaders[h]["alu"] for h in members)],
            "consts_union": sorted(set().union(*(shaders[h]["consts"] for h in members))),
            "const_names": {str(r): c.most_common(3) for r, c in sorted(regs.items())},
            "examples": [shaders[h]["file"] for h in sorted(members, key=lambda h: -len(models[h]))[:5]],
            "example_hashes": sorted(members, key=lambda h: -len(models[h]))[:5],
        })
    families.sort(key=lambda f: (-f["models"], -f["shaders"]))

    # 4. material families: one hand written shader each, shadow technique treated as a switch
    def dominant(h):
        return techniques[h].most_common(1)[0][0] if techniques[h] else shaders[h]["source"]

    material = collections.defaultdict(list)
    for h, f in shaders.items():
        if f["source"] == "assets":
            material[material_key(f, names[h], dominant(h))].append(h)
    material_families = []
    for key, members in material.items():
        tech = collections.Counter()
        for h in members:
            tech[dominant(h)] += refs[h]
        material_families.append({"key": key, "refs": sum(refs[h] for h in members), "models": len(set().union(*(models[h] for h in members))), "shaders": len(members), "runtime_seen": sum(1 for h in members if seen[h]), "techniques": tech.most_common(), "examples": [(h, shaders[h]["file"]) for h in sorted(members, key=lambda h: -refs[h])[:4]]})
    material_families.sort(key=lambda m: -m["refs"])
    for stage in ("vs", "ps"):
        fams = [m for m in material_families if m["key"].startswith(stage)]
        total = sum(m["refs"] for m in fams)
        cover = {n: round(100.0 * sum(m["refs"] for m in fams[:n]) / total, 1) for n in (1, 3, 5, 10, 15, 20, 30, 50)}
        summary[f"material_families_{stage}"] = {"count": len(fams), "coverage_percent_by_top_n": cover}
        print(f"material families {stage}: {len(fams)}, coverage by top N: {cover}")
        for m in fams[:25]:
            print(f"  {m['refs']:6d} refs {m['models']:5d} models {m['shaders']:4d} shaders seen {m['runtime_seen']:3d}  {m['key']}")

    per_shader = {h: {"stage": f["stage"], "file": f["file"], "source": f["source"], "class": feature_class(f), "material": material_key(f, names[h], dominant(h)) if f["source"] == "assets" else "", "texture_roles": f["texture_roles"], "models": len(models[h]), "refs": refs[h], "techniques": dict(techniques[h]), "seen": seen[h], "alu": f["alu"]} for h, f in shaders.items()}
    with open(args.out, "w") as f:
        json.dump({"summary": summary, "material_families": material_families, "feature_classes": families, "shaders": per_shader}, f, indent=1, default=list)
    print(f"{len(families)} feature classes, {len(material_families)} material families -> {args.out}")


if __name__ == "__main__":
    main()
