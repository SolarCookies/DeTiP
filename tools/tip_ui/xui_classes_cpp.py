#!/usr/bin/env python3
"""Writes install/xui/xui_classes.cpp from xui_classes.json: the property tables of every XUI class the game
registers, which the installer's XUIB reader (install/xui/xui_reader.cpp) needs to decode a .xur's properties.

xui_classes.json was exported from the IDB (docs/re/ui_style.md 3.4); the XEX builds these tables at run time, so the
installer carries them as data. The three nested property tables (type 9 objects) are named after the property that
holds them: Fill, Gradient and Stroke.

Run with python -I from anywhere:
  python -I tools/tip_ui/xui_classes_cpp.py
"""
import json
import os

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", ".."))
SOURCE = os.path.join(HERE, "xui_classes.json")
TARGET = os.path.join(ROOT, "install", "xui", "xui_classes.cpp")


def sub_names(raw):
    """Each nested table's name: the name of the property that holds it."""
    names = {}
    for table in list(raw["classes"].values()) + [{"props": props} for props in raw["subs"].values()]:
        for prop in table["props"]:
            if prop["sub"]:
                names[prop["sub"]] = prop["name"]
    return names


def prop_line(prop, subs):
    sub = f"&kTable{subs[prop['sub']]}" if prop["sub"] else "nullptr"
    return f'    {{"{prop["name"]}", {prop["type"]}, 0x{prop["flags"]:X}, {sub}}},'


def main():
    with open(SOURCE) as f:
        raw = json.load(f)
    subs = sub_names(raw)
    out = [
        "// The property tables of every XUI class the game registers, and of the three nested property objects (Fill,",
        "// Gradient, Stroke), which the XUIB reader (xui_reader.cpp) decodes a .xur's properties with. Written by",
        "// tools/tip_ui/xui_classes_cpp.py from tools/tip_ui/xui_classes.json (exported from the IDB, docs/re/ui_style.md",
        "// 3.4); do not edit by hand.",
        "",
        '#include "install/xui/xui_reader.h"',
        "",
        "namespace detip::install::xui {",
        "",
        "namespace {",
        "",
    ]
    # Nested tables first, in dependency order (Gradient is held by Fill).
    order = sorted(raw["subs"], key=lambda key: 0 if subs[key] == "Gradient" else 1)
    for key in order:
        name = subs[key]
        out.append(f"constexpr PropDef kProps{name}[] = {{")
        out += [prop_line(prop, subs) for prop in raw["subs"][key]]
        out.append("};")
        out.append(f"constexpr PropTable kTable{name}{{\"{name}\", kProps{name}}};")
        out.append("")
    for name in sorted(raw["classes"]):
        props = raw["classes"][name]["props"]
        if props:
            out.append(f"constexpr PropDef kClass{name}[] = {{")
            out += [prop_line(prop, subs) for prop in props]
            out.append("};")
    out += ["", "constexpr ClassDef kClasses[] = {"]
    for name in sorted(raw["classes"]):
        cls = raw["classes"][name]
        base = f'"{cls["base"]}"' if cls["base"] else "nullptr"
        props = f"kClass{name}" if cls["props"] else "std::span<const PropDef>()"
        out.append(f'    {{"{name}", {base}, {props}}},')
    out += [
        "};",
        "",
        "}  // namespace",
        "",
        "std::span<const ClassDef> Classes() { return kClasses; }",
        "",
        "}  // namespace detip::install::xui",
        "",
    ]
    with open(TARGET, "w", newline="\n") as f:
        f.write("\n".join(out))
    print(f"{TARGET}: {len(raw['classes'])} classes, {len(raw['subs'])} nested tables")


if __name__ == "__main__":
    main()
