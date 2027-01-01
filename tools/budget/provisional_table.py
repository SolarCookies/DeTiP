"""Writes the garden budget's provisional cost table, data/budget/budget_costs.json (docs/native_budget.md 4.5
and 6.1), from the installed disc's two budget tables, until calibration (stage 7) measures the real costs.

  python tools/budget/provisional_table.py [<installed content folder>]

The provisional figures are the 360's own: a class's instance costs its class table memory (Memory, KiB) and its cost
and memory together (Drawing, KiB), as the 360's memory and class cost levels count them; a tag's instance costs its
per tag cost (Simulation), as the 360's item cost level counts it, with tag 1108 (the spade) the sum of tags 1156, 1139
and 1116 as gardenBudgetConstruct makes it. The capacities are the 360's level pools in those units, times 2 for Large
and 4 for Huge; Unlimited has none. Tags are named by their keys ("tip:" and the tag's name), classes by their names.
"""

import json
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
NAMES = os.path.join(ROOT, "game", "support", "support_pinata", "support_pinata_tag", "support_pinata_tag_names.cpp")
OUT = os.path.join(ROOT, "data", "budget", "budget_costs.json")

# The 360's pools: the memory room natively (512 MB less the fixed 0x5200CC0 and the 64 MB mark) in KiB, the per tag
# table's pool (0x200000 less 115,000) and the class costs' pool (1 / 8.1816566e-8 bytes) in KiB.
ORIGINAL_CAPACITY = {"memory": 374780, "simulation": 1982152, "drawing": 11936}
COUNT_FACTORS = {"original": 1, "large": 2, "huge": 4, "unlimited": 0}
SUM_TAG, SUM_PARTS = 1108, (1156, 1139, 1116)

NEW_GARDEN_DEFAULT = [
    {"type": "huge", "memoryGiB": 32, "cpuThreads": 16, "gpuClass": "high"},
    {"type": "large", "memoryGiB": 12, "cpuThreads": 8, "gpuClass": "mid"},
    {"type": "original"},
]
GPU_CLASSES = [
    {"vendor": "nvidia", "name": "RTX 4090", "class": "high"},
    {"vendor": "nvidia", "name": "RTX 4080", "class": "high"},
    {"vendor": "nvidia", "name": "RTX 3090", "class": "high"},
    {"vendor": "nvidia", "name": "RTX 3080", "class": "high"},
    {"vendor": "nvidia", "name": "RTX 4070", "class": "mid"},
    {"vendor": "nvidia", "name": "RTX 4060", "class": "mid"},
    {"vendor": "nvidia", "name": "RTX 3070", "class": "mid"},
    {"vendor": "nvidia", "name": "RTX 3060", "class": "mid"},
    {"vendor": "nvidia", "name": "RTX 3050", "class": "mid"},
    {"vendor": "nvidia", "name": "RTX 20", "class": "mid"},
    {"vendor": "amd", "name": "RX 7900", "class": "high"},
    {"vendor": "amd", "name": "RX 6900", "class": "high"},
    {"vendor": "amd", "name": "RX 6800", "class": "high"},
    {"vendor": "amd", "name": "RX 7800", "class": "mid"},
    {"vendor": "amd", "name": "RX 7700", "class": "mid"},
    {"vendor": "amd", "name": "RX 7600", "class": "mid"},
    {"vendor": "amd", "name": "RX 6700", "class": "mid"},
    {"vendor": "amd", "name": "RX 6600", "class": "mid"},
]


def fields(path):
    with open(path, encoding="utf-8") as file:
        return json.load(file)["fields"]


def tag_names():
    with open(NAMES, encoding="utf-8") as file:
        text = file.read()
    block = text[text.index("kTagNames[kTagCount - 1] = {"):]
    block = block[:block.index("};")]
    return re.findall(r'"([^"]*)",\s*//\s*(\d+)', block)


def class_names():
    with open(NAMES, encoding="utf-8") as file:
        text = file.read()
    block = text[text.index('"Animal", "Camera"'):]
    block = block[:block.index("};")]
    return re.findall(r'"([^"]*)"', block)


def main():
    content = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, "out", "install", "full", "content")
    costs = fields(os.path.join(content, "misc", "aid_misc_pinata_garden_budgetdata.json"))[0]["value"]
    costs[SUM_TAG] = sum(costs[part] for part in SUM_PARTS)
    classes = {}
    for field in fields(os.path.join(content, "misc", "aid_misc_pinata_garden_tagclassbudgetdata.json")):
        index, key = re.match(r"classes\[(\d+)\]\.(\w+)", field["name"]).groups()
        classes.setdefault(int(index), {})[key] = field["value"]
    names = class_names()
    table = {
        "format": 1,
        "version": 1,
        "rules": 1,
        "calibration": {"build": "provisional", "date": "2026-12-17", "devices": [], "routes": [], "note": "the 360's figures, Large and Huge times 2 and 4 (tools/budget/provisional_table.py)"},
        "lines": [{"id": "memory", "unit": "KiB"}, {"id": "simulation", "unit": "points"}, {"id": "drawing", "unit": "points"}],
        "types": {kind: {"countFactor": factor, "capacity": {line: value * factor for line, value in ORIGINAL_CAPACITY.items()}} for kind, factor in COUNT_FACTORS.items()},
        "newGardenDefault": NEW_GARDEN_DEFAULT,
        "gpuClasses": GPU_CLASSES,
        "comfortable": NEW_GARDEN_DEFAULT,
        "classes": {names[index]: {"instance": {"memory": entry["memory"], "drawing": entry["cost"] + entry["memory"]}} for index, entry in sorted(classes.items()) if index < len(names)},
        "tags": {f"tip:{name}": {"instance": {"simulation": costs[int(tag)]}} for name, tag in tag_names() if costs[int(tag)] != 0},
        "adjust": {},
    }
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    with open(OUT, "w", encoding="utf-8", newline="\n") as file:
        json.dump(table, file, indent=1)
        file.write("\n")
    print(f"wrote {OUT}: {len(table['classes'])} classes, {len(table['tags'])} tags")


if __name__ == "__main__":
    main()
