#!/usr/bin/env python3
"""Pack the model shader material table for the native renderer.

Input:  data/materials/model_shaders.json (tools/truenative/re/material_table.py; docs/re/material_table.md).
Output: data/materials/model_materials.bin, read at start up by src/native/scene/material_table.cpp. The build copies
        it next to the executable (native/model_materials.bin).

The binary keeps what the native renderer needs per shader, keyed by the 64 bit shader hash src/gpu/guest_shaders.cpp computes. Little endian:

  header   'TNMT', u32 version, u32 vertex shader count, u32 pixel shader count
  vertex   u64 hash, u8 input count, u8 flags (1: the specular exponent carries a specular scale; 2: skinned, bone
           palette at c4.w + index * c4.z; 4: skinned, the index is the register itself; 8: camera facing, the clip
           position from viewmtx and projmtx instead of c0 to c3; 16: tessellated, drawn as patches and displaced along
           the normal by a vertex texture), u16 0,
           then per input 16 bytes: u8 usage, u8 usage index, u8 role, u8 set (UV set or colour index, 255 none),
           u8 Xenos format, u8 flags (1 signed, 2 integer), u8 fetch constant, i8 exponent adjust,
           u16 offset in dwords, u16 stride in dwords, u16 swizzle (3 bits per component, x lowest), u8 components, u8 0,
           then per UV set 0 to 3 two u8: the constant registers of its UV animation rows for u and for v (0: none),
           then the displacement (tessellated shaders): u8 texture slot (255 none), u8 UV set, u8 u row, u8 v row,
           then f32 the fur stiffness K of a fur physics prepass shader (docs/re/fur.md 6.3; 0 for every other shader)
  pixel    u64 hash, u32 feature bits (FEATURES in order, then 256: adds the sun's specular), u8 shadow mode, u8 alpha source, u8 bools used (bit n: bn), u8 texture count,
           u8 specular factor, u8 flags (1: fits the uber shader; bits 1 and 2: the channel of the alpha test texture
           a depth pass shader kills by, x to w), u16 factors (bit source * 4 + product: sources
           color0, color1, specular_scale; products lit, specular, ramp, unlit),
           then per texture 8 bytes: u8 slot, u8 role, u8 UV set (255 none), u8 dimension (0 2D, 1 cube, 2 3D),
           u16 layer blend (albedo layers: how the layer is blended over the colour below, see layer_blend), u8 the
           slot of the other texture it is blended by (255 none), u8 the products the texture multiplies (bit n:
           FACTOR_PRODUCTS[n])

The enums below are mirrored in src/native/scene/material_table.h; keep them in step.

The alpha test channel is read from the decompiled shader (--hlsl, the folder tools/xenos_to_hlsl.py wrote), as the
table does not record it; without the folder it is w. So is a fur physics prepass shader's stiffness K, the .w of the
literal its time blend reads (`float4(...).wwww * c[12].zzzz + c[12].wwww`); those need the folder.

Usage: python tools/truenative/material_pack.py [--json data/materials/model_shaders.json] [--out data/materials/model_materials.bin]
       [--hlsl <decompiled shader folder>]
"""
import argparse
import json
import os
import re
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", ".."))

VERSION = 6

USAGES = ["POSITION", "BLENDWEIGHT", "BLENDINDICES", "NORMAL", "PSIZE", "TEXCOORD", "TANGENT", "BINORMAL",
          "TESSFACTOR", "POSITIONT", "COLOR", "FOG", "DEPTH", "SAMPLE"]
VERTEX_ROLES = ["unknown", "position", "normal", "binormal", "tangent", "uv", "bone_indices", "bone_weights",
                "specular_exponent", "color", "blendshape_position", "fur_position"]
FEATURES = ["ALBEDO", "NORMALMAP", "RAMP", "ENVCUBE", "UV1MUL", "COLDISP", "FURSHELL", "GRAYSCALE"]
SHADOW_MODES = ["none", "single", "dual", "spot", "spot2"]
ALPHA_SOURCES = ["albedo.w", "color0.w", "alpha_mask.z", "constant", "other", "albedo.w * color0.w", "alpha_mask.z * color0.w",
                 "alpha_mask.x", "emissive.w"]
# Summaries the decompiler spells differently for one of the sources above.
ALPHA_ALIASES = {
    "color0.xyzw": "color0.w",
    # The fade the instance's inverse basis carries in [3].w is 1 for every model drawn natively.
    "albedo.w * invmodelbasismatrix[3].w": "albedo.w",
}
TEXTURE_ROLES = ["unused", "albedo", "normal", "ramp", "envcube", "uv1_multiply", "colour_multiply", "specular_mask",
                 "emissive", "alpha_mask", "albedo_multiply", "albedo_layer", "blend_mask", "parallax_height",
                 "ramp_mask", "fur_colour", "fur_mask", "alpha_test", "shadow", "spot_projector", "light_texture",
                 "cube_shadow", "scene_depth", "scene_colour", "env_mask"]
SPECULAR_FACTORS = ["none", "color0", "specular_scale"]
FACTOR_SOURCES = ["color0", "color1", "specular_scale"]
FACTOR_PRODUCTS = ["lit", "specular", "ramp", "unlit"]
DIMENSIONS = {"2D": 0, "cube": 1, "3D": 2}
NONE = 255


def index_of(table, value, what):
    if value not in table:
        sys.exit("unknown %s %r: add it here and in material_table.h" % (what, value))
    return table.index(value)


def fur_stiffness(hash_text, entry, hlsl_folder):
    """A fur physics prepass shader's K, the share of last frame's tip its target keeps while the game runs (0 for any
    other shader), from the literal its time blend multiplies normalisedtime.z by."""
    if entry.get("pass") != "fur_physics_prepass":
        return 0.0
    if not hlsl_folder:
        sys.exit("vertex shader %s is a fur physics prepass: its stiffness needs --hlsl" % hash_text)
    path = os.path.join(hlsl_folder, entry["file"][:-4] + ".hlsl")
    with open(path, encoding="utf-8") as f:
        text = f.read()
    blend = re.search(r"float4\(([^)]*)\)\.wwww \* c\[12\]\.zzzz \+ c\[12\]\.wwww", text)
    if not blend:
        sys.exit("vertex shader %s (%s): no fur physics time blend found" % (hash_text, path))
    return float(blend.group(1).split(",")[3])


def pack_vertex(hash_text, entry, hlsl_folder):
    inputs = entry["inputs"]
    flags = 0
    if any(i["role"] == "specular_exponent" and (i.get("components") or {}).get("y") == "specular_scale" for i in inputs):
        flags |= 1
    skinning = entry.get("skinning")
    if skinning:
        flags |= 4 if skinning.get("addressing") == "direct" else 2
    if any(c["name"] == "viewmtx" for c in entry.get("constants", [])):
        flags |= 8
    if entry["features"].get("tessellated"):
        flags |= 16
    inputs, displacement = displacement_input(entry)
    out = struct.pack("<QBBH", int(hash_text, 16), len(inputs), flags, 0)
    for i in inputs:
        role = index_of(VERTEX_ROLES, i["role"], "vertex input role")
        if i["role"] == "uv":
            set_index = i.get("uv_set", NONE)
        elif i["role"] == "color":
            set_index = i.get("color_index", NONE)
        else:
            set_index = NONE
        swizzle = 0
        for component, digit in enumerate(reversed(i["swizzle"])):  # printed w z y x
            swizzle |= int(digit) << (component * 3)
        flags = (1 if i["signed"] else 0) | (2 if i["integer"] else 0)
        out += struct.pack("<BBBBBBBbHHHBB", index_of(USAGES, i["usage"], "usage"), i["usage_index"], role,
                           NONE if set_index is None else set_index, i["format"], flags, i["fetch_const"],
                           i.get("exp_adjust", 0), i["offset_dwords"], i["stride_dwords"], swizzle,
                           len(i.get("components") or {}), 0)
    for rows in uv_animation_rows(entry):
        out += struct.pack("<BB", *rows)
    out += struct.pack("<BBBB", *displacement)
    out += struct.pack("<f", fur_stiffness(hash_text, entry, hlsl_folder))
    return out


def displacement_input(entry):
    """A tessellated shader's displacement texture: (inputs, (slot, UV set, u row, v row)), slot 255 when there is none.

    The fetch's coordinate is one vertex input (docs/re/tessellated_models.md 4.2). When that input feeds nothing but the
    fetch (the depth shaders), the analysis calls it unknown; it becomes a UV input in the first free set here, so the
    mesh conversion keeps it.
    """
    coordinates = entry.get("texture_coordinates") or []
    if not entry["features"].get("tessellated") or len(coordinates) != 1 or len(coordinates[0]["offsets_dwords"]) != 1:
        return entry["inputs"], (NONE, 0, 0, 0)
    fetch = coordinates[0]
    inputs = [dict(i) for i in entry["inputs"]]
    source = next((i for i in inputs if i["offset_dwords"] == fetch["offsets_dwords"][0] and i["fetch_const"] == 95), None)
    if source is None:
        return entry["inputs"], (NONE, 0, 0, 0)
    if source["role"] != "uv":
        used = {i.get("uv_set") for i in inputs if i["role"] == "uv"}
        source["role"] = "uv"
        source["uv_set"] = next(s for s in range(4) if s not in used)
    rows = sorted(fetch["rows"])
    u_row, v_row = (rows[0], rows[1]) if len(rows) >= 2 else (rows[0], 0) if rows else (0, 0)
    return inputs, (fetch["slot"], source["uv_set"], u_row, v_row)


def uv_animation_rows(entry):
    """Per UV set 0 to 3, the registers of the UV animation rows its outputs go through, (u row, v row), 0 for none.

    ndShaderParams flag 2 writes u's row to c[r] and v's to c[r + 1] (docs/re/models.md 5.4); the outputs name the rows
    they read, "uv0.xy animated(c41)". Two rows: the lower is u's. One row: it is u's, v stays as fetched.
    """
    rows = [set() for _ in range(4)]
    for output in entry.get("outputs", []):
        for value in output["components"].values():
            match = re.match(r"uv(\d)\.\w+ animated\(([c\d,]+)\)", str(value))
            if match and int(match.group(1)) < 4:
                rows[int(match.group(1))].update(int(r[1:]) for r in match.group(2).split(","))
    result = []
    for found in rows:
        ordered = sorted(found)
        result.append((ordered[0], ordered[1]) if len(ordered) >= 2 else (ordered[0], 0) if ordered else (0, 0))
    return result


def specular_factor(entry):
    factors = entry.get("interpolator_factors") or {}
    if any(key.startswith("specular_scale") and "specular" in uses for key, uses in factors.items()):
        return SPECULAR_FACTORS.index("specular_scale")
    if any(key.startswith("color0") and "specular" in uses for key, uses in factors.items()):
        return SPECULAR_FACTORS.index("color0")
    return SPECULAR_FACTORS.index("none")


def factor_mask(entry):
    mask = 0
    for key, uses in (entry.get("interpolator_factors") or {}).items():
        source = key.split(".")[0].lower()
        if source not in FACTOR_SOURCES:
            continue
        for use in uses:
            if use in FACTOR_PRODUCTS:
                mask |= 1 << (FACTOR_SOURCES.index(source) * 4 + FACTOR_PRODUCTS.index(use))
    return mask


# Layer blend bits (src/native/scene/material_table.h LayerBlend): the layer is lerped over the colour below by the
# product of its factors: its own channel, a channel of another texture (a blend mask or another layer), a vertex colour
# channel. A layer without factors is not a layer the native shader draws (the grayscale lookup behind PS b0).
LAYER_ACTIVE = 1
LAYER_OWN = 2           # bits 2 and 3: the channel
LAYER_OTHER = 16        # bits 5 and 6: the channel
LAYER_COLOUR0_X = 128
LAYER_COLOUR0_W = 256


def layer_blend(texture):
    """(blend bits, other slot) of an albedo layer from its blended_by factors."""
    if texture["role"] != "albedo_layer" or not texture.get("blended_by"):
        return 0, NONE
    bits, other = LAYER_ACTIVE, NONE
    for factor in texture["blended_by"]:
        if factor == "COLOR0.x":
            bits |= LAYER_COLOUR0_X
        elif factor == "COLOR0.w":
            bits |= LAYER_COLOUR0_W
        elif re.fullmatch(r"t\d+\.[xyzw]", factor):
            slot, channel = int(factor[1:factor.index(".")]), "xyzw".index(factor[-1])
            if slot == texture["slot"]:
                bits |= LAYER_OWN | channel << 2
            elif other == NONE:
                bits |= LAYER_OTHER | channel << 5
                other = slot
            else:
                sys.exit("albedo layer in slot %d has two other blend textures" % texture["slot"])
        else:
            sys.exit("unknown albedo layer blend factor %r" % factor)
    return bits, other


def alpha_test_channel(entry, hlsl_folder):
    """The component of t0 a depth pass shader's kill reads (x 0 to w 3), from its decompiled HLSL."""
    if not hlsl_folder or not any(t["role"] == "alpha_test" for t in entry["textures"]):
        return 3
    path = os.path.join(hlsl_folder, entry["file"][:-4] + ".hlsl")
    if not os.path.exists(path):
        return 3
    with open(path, encoding="utf-8") as f:
        text = f.read()
    # xe_f = t0.Sample(...); rN.c = xe_f.<channel>; then kill_gt reads rN.c.
    fetch = re.search(r"xe_f = t0\.Sample\(s0, [^)]*\);\s*r\d+\.\w = xe_f\.([xyzw])", text)
    return "xyzw".index(fetch.group(1)) if fetch else 3


def pack_pixel(hash_text, entry, hlsl_folder):
    features = 0
    for bit, name in enumerate(FEATURES):
        if entry["features"].get(name):
            features |= 1 << bit
    # Bit 8: the shader adds the sun's specular (its lighting lists "specular"); the others have none.
    if "specular" in entry.get("lighting", []):
        features |= 1 << len(FEATURES)
    alpha = (entry.get("alpha") or {}).get("summary", "other")
    alpha = ALPHA_ALIASES.get(alpha, alpha)
    alpha_source = ALPHA_SOURCES.index(alpha) if alpha in ALPHA_SOURCES else ALPHA_SOURCES.index("other")
    bools = 0
    for key in (entry.get("bools") or {}):
        bools |= 1 << int(key[1:])
    textures = entry["textures"]
    flags = (1 if entry.get("fits_uber_extended") else 0) | alpha_test_channel(entry, hlsl_folder) << 1
    out = struct.pack("<QIBBBBBBH", int(hash_text, 16), features, index_of(SHADOW_MODES, entry["shadow_mode"], "shadow mode"),
                      alpha_source, bools, len(textures), specular_factor(entry), flags, factor_mask(entry))
    for t in textures:
        uv_set = t.get("uv_set")
        blend, other = layer_blend(t)
        products = sum(1 << FACTOR_PRODUCTS.index(product) for product in t.get("multiplies") or [])
        out += struct.pack("<BBBBHBB", t["slot"], index_of(TEXTURE_ROLES, t["role"], "texture role"),
                           NONE if uv_set is None else uv_set, DIMENSIONS.get(t.get("dimension", "2D"), 0), blend, other, products)
    return out


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("--json", default=os.path.join(ROOT, "data", "materials", "model_shaders.json"))
    parser.add_argument("--out", default=os.path.join(ROOT, "data", "materials", "model_materials.bin"))
    parser.add_argument("--hlsl", default=None, help="decompiled shaders (tools/xenos_to_hlsl.py output)")
    args = parser.parse_args()
    with open(args.json, encoding="utf-8") as f:
        table = json.load(f)
    vertex = table["vertex_shaders"]
    pixel = table["pixel_shaders"]
    blob = b"TNMT" + struct.pack("<III", VERSION, len(vertex), len(pixel))
    for hash_text in sorted(vertex):
        blob += pack_vertex(hash_text, vertex[hash_text], args.hlsl)
    for hash_text in sorted(pixel):
        blob += pack_pixel(hash_text, pixel[hash_text], args.hlsl)
    with open(args.out, "wb") as f:
        f.write(blob)
    print("%s: %d vertex and %d pixel shaders, %d bytes" % (args.out, len(vertex), len(pixel), len(blob)))


if __name__ == "__main__":
    main()
