#!/usr/bin/env python3
"""Extracts the look of the game's own UI for the editors' ImGui theme (docs/re/ui_style.md).

Commands (all write under out/tmp/tip_ui unless --out is given):
  dump       every .xur of every XUI package as JSON (xui/<file>.json)
  palette    every colour the scenes and the skin use, with where (palette.json, palette.csv)
  textures   every texture the scenes and the skin name as PNG (textures/all/) and the curated set (textures/)
  font       the game font as an atlas and metrics (font/, tip_font.py)
  gallery    skin visuals drawn in their normal and focused states (renders/, xui_render.py)
  all        everything above

Run with python -I. The game data is found through retip.toml like tools/fx/fx_assets.py.
"""
import argparse
import collections
import csv
import json
import os
import re
import shutil
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, "..", "fx"))
import fx_assets  # noqa: E402
import tip_font  # noqa: E402
import tip_textures  # noqa: E402
import xui  # noqa: E402

DEFAULT_OUT = os.path.normpath(os.path.join(HERE, "..", "..", "out", "tmp", "tip_ui"))

# The textures that carry the UI's look, copied to textures/ (docs/re/ui_style.md 4 says what each is).
CURATED = [
    "vp2_pip_computerback", "vp2_starmenu_pipback", "vp2_info_computerbackleft", "vp2_info_computerbackright", "vp2_tageditor_computerbacksquare", "vp2_tageditor_computerbacklong", "vp2_shop_shoppcb",
    "vp2_challenge_monitorframe", "vp2_competition_comppurple", "vp2_competition_compgreen", "vp2_competition_compbrown",
    "vp2_pip_paper1", "vp2_pip_papersmall", "vp2_pip_paperslotorange", "vp2_pip_paperslotpurple", "vp2_pip_paperslotblue", "vp2_pip_paperslotgreen", "vp2_pip_headslide", "vp2_info_headslide", "vp2_challenge_textslide", "vp2_shop_shoptab",
    "pipborderbubble", "alertheaderbox",
    "vp2_challenge_lcdgreen", "vp2_challenge_lcdpaleblue", "vp2_challenge_lcdyellow", "vp2_challenge_lcddarkred", "vp2_challenge_lcdpurple", "vp2_challenge_lcddarkgreen", "vp2_challenge_lcdblank", "vp2_challenge_lcdglowblue",
    "menu_leafgreen", "menu_leafblue", "menu_leafyellow", "menu_leafred", "menu_leafpink", "menu_leafpurple", "menu_leaforange", "menu_leaflime", "menu_leafbrown", "menu_leafshadow2", "vp2_starmenu_pointer",
    "vp2_clock_greenpcb", "vp2_clock_redpcb", "vp2_clock_bluepcb", "vp2_clock_yellowpcb", "vp2_clock_whitepcb", "button_a", "button_b", "button_x", "button_y", "button_back", "button_start", "icon_leftstick",
    "icon_cursor", "alerts_cursor", "playerprompt", "greenflash", "vp2_alert_papernote", "vp2_alert_papernoteblue",
    "vp2_generaltrans_border1yellow", "vp2_generaltrans_border2blue", "vp2_generaltrans_border3", "vp2_generaltrans_pcb2", "vp2_generaltrans_pcb4", "vp2_generaltrans_pcb8",
    "journal_background", "backgroundleafpattern", "backgroundcircelpattern", "challange_greenslash1", "vp2_pip_circleblue", "vp2_pip_trianglepurple",
    "vp2_clock_face", "vp2_candiositymeter_backcolour", "watermeter_base", "logo",
]

# Visuals shown by `gallery`: list entries, buttons, panels.
GALLERY = [
    "NEW_journal_entry", "frontend_options_list_header", "frontend_options_list_entry", "frontend_search_list_entry", "journal_list_item_green", "journal_list_item_blue",
    "comp_list_item_yellow", "comp_list_item_green", "comp_list_item_red", "comp_list_item_pblue", "computer_list_item", "button_centred", "checkbox", "flowerbutton_a", "alert_subject", "messagebox",
]


def walk(obj):
    yield obj
    for child in obj.get("children", []):
        yield from walk(child)


def iter_xurs(index):
    """(package, file name, Xur) for every .xur of every XUI package."""
    classes = xui.ClassTable()
    with open(index.pack_path, "rb") as f:
        for package in index.names_of_type("xuipackage"):
            aid = index.aid(package)
            if aid not in index.offsets:
                continue
            caff = fx_assets.Caff(f, index.offsets[aid])
            for file_name, blob in xui.read_xuiz(caff.asset_data(0)):
                yield package, file_name, xui.Xur(blob, classes)


def cmd_dump(index, out):
    folder = os.path.join(out, "xui")
    os.makedirs(folder, exist_ok=True)
    n = 0
    for package, file_name, xur in iter_xurs(index):
        # common_shared carries a second, smaller skin under the game skin's file name
        suffix = "_common" if package == "aid_xuipackage_common_shared" and "xuiskin" in file_name else ""
        target = os.path.join(folder, file_name.replace(".xur", "") + suffix + ".json")
        with open(target, "w") as f:
            json.dump({"package": package, "file": file_name, "root": xur.root}, f, indent=1)
        n += 1
    print(f"{n} xur files -> {folder}")


def _colours(props, prefix=""):
    for key, value in props.items():
        if isinstance(value, dict):
            yield from _colours(value, prefix + key + ".")
        elif isinstance(value, str) and re.fullmatch(r"#[0-9A-F]{8}", value):
            yield prefix + key, value
        elif isinstance(value, list):
            for item in value:
                if isinstance(item, str) and re.fullmatch(r"#[0-9A-F]{8}", item):
                    yield prefix + key, item


def _drawn(obj, key):
    """Whether a colour property is one the element draws: strokes need a width, a fill colour needs a solid fill,
    gradient stops a gradient fill."""
    p = obj.get("props", {})
    if p.get("Show") is False or p.get("Opacity", 1.0) == 0.0:
        return False
    if key == "Stroke.StrokeColor":
        return p.get("Stroke", {}).get("StrokeWidth", 0.0) >= 1
    fill_type = p.get("Fill", {}).get("FillType", 1)
    if key == "Fill.FillColor":
        return fill_type == 1
    if key.startswith("Fill.Gradient"):
        return fill_type in (2, 3)
    return True


def cmd_palette(index, out):
    """Colour usage over the game's scenes and skin, the project menu (developer) scenes and visuals left out."""
    uses = collections.defaultdict(list)
    for package, file_name, xur in iter_xurs(index):
        if "projectmenu" in file_name:
            continue
        stem = file_name.replace(".xur", "").replace("aid_xuiscene_pinata_", "").replace("aid_xuiskin_pinata_", "skin:")
        top = xur.root.get("children", [])
        for branch in top:
            branch_id = branch.get("props", {}).get("Id", "")
            if branch_id.startswith("_pm") or "trans" in branch_id.lower():
                continue
            for obj in walk(branch):
                for key, colour in _colours(obj.get("props", {})):
                    uses[colour].append({"file": stem, "branch": branch_id, "id": obj.get("props", {}).get("Id", ""), "class": obj["class"], "property": key, "drawn": _drawn(obj, key)})
    rows = []
    for colour, items in uses.items():
        drawn = [u for u in items if u["drawn"]]
        rows.append({"colour": colour, "uses": len(items), "drawn": len(drawn), "properties": dict(collections.Counter(u["property"] for u in drawn or items)), "where": sorted({f"{u['file']}/{u['branch']}" for u in drawn or items})[:12]})
    rows.sort(key=lambda r: (-r["drawn"], -r["uses"]))
    os.makedirs(out, exist_ok=True)
    with open(os.path.join(out, "palette.json"), "w") as f:
        json.dump(rows, f, indent=1)
    with open(os.path.join(out, "palette.csv"), "w", newline="") as f:
        w = csv.writer(f)
        w.writerow(["colour_argb", "drawn_uses", "all_uses", "properties", "where"])
        for r in rows:
            w.writerow([r["colour"], r["drawn"], r["uses"], " ".join(f"{k}:{v}" for k, v in r["properties"].items()), " ".join(r["where"])])
    print(f"{len(rows)} colours -> {out}/palette.json, palette.csv")


def cmd_textures(index, out):
    referenced = collections.Counter()
    for _, _, xur in iter_xurs(index):
        # properties and keyframe values alike (some images are swapped by a timeline)
        for name in re.findall(r"file://(aid_texture_[a-z0-9_]+)", json.dumps(xur.root)):
            referenced[name] += 1
    reader = tip_textures.TextureReader(index)
    folder = os.path.join(out, "textures", "all")
    os.makedirs(folder, exist_ok=True)
    done, failed = 0, []
    for name in sorted(referenced):
        if name not in index.names:
            failed.append((name, "not in the pack"))
            continue
        try:
            img, _ = reader.image(name)
        except ValueError as e:
            failed.append((name, str(e)))
            continue
        img.save(os.path.join(folder, name.replace("aid_texture_pinata_", "") + ".png"))
        done += 1
    for short in CURATED:
        source = os.path.join(folder, f"ui_{short}.png")
        if not os.path.exists(source):
            name = f"aid_texture_pinata_ui_{short}"
            if name in index.names:
                reader.image(name)[0].save(source)
        if os.path.exists(source):
            shutil.copyfile(source, os.path.join(out, "textures", f"{short}.png"))
    print(f"{done} textures -> {folder}, {len(CURATED)} curated -> {os.path.join(out, 'textures')}; not decoded: {failed}")


def cmd_font(index, out):
    tip_font.main(["--out", os.path.join(out, "font")])


def cmd_gallery(index, out):
    import xui_render
    from PIL import Image, ImageDraw
    skin = xui_render.load_xur(index, "aid_xuiskin_pinata_generated", "aid_xuipackage_pinata_skins")
    renderer = xui_render.Renderer(index, skin)
    rows = []
    for name in GALLERY:
        visual = renderer.visuals[name]
        w, h = visual["props"]["Width"], visual["props"]["Height"]
        if name == "frontend_options_list_entry":
            w, h = 300, 64
        cells = []
        for state in ("EndNormal", "EndFocus"):
            if state != "EndNormal" and xui_render.named_frame(visual, state) is None:
                continue
            holder = {"class": "XuiGroup", "children": [{"class": "XuiControl", "props": {"Position": [30, 30, 0], "Width": w, "Height": h, "Visual": name, "Text": "Garden"}}]}
            img = renderer.render(holder, (int(w) + 60, int(h) + 60), state=state, text="Garden", background=(64, 64, 72, 255))
            ImageDraw.Draw(img).text((2, 2), f"{name} {state}", fill=(255, 255, 180))
            cells.append(img)
        rows.append(cells)
    width = max(sum(c.width for c in row) for row in rows)
    height = sum(max(c.height for c in row) for row in rows)
    sheet = Image.new("RGBA", (width, height), (20, 20, 20, 255))
    y = 0
    for row in rows:
        x = 0
        for cell in row:
            sheet.paste(cell, (x, y))
            x += cell.width
        y += max(c.height for c in row)
    os.makedirs(os.path.join(out, "renders"), exist_ok=True)
    sheet.save(os.path.join(out, "renders", "gallery.png"))
    print(f"gallery -> {os.path.join(out, 'renders', 'gallery.png')}")


COMMANDS = {"dump": cmd_dump, "palette": cmd_palette, "textures": cmd_textures, "font": cmd_font, "gallery": cmd_gallery}


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("command", choices=list(COMMANDS) + ["all"])
    parser.add_argument("--out", default=DEFAULT_OUT)
    parser.add_argument("--game-root")
    args = parser.parse_args(argv)
    index = fx_assets.AssetIndex(fx_assets.find_data_dir(args.game_root))
    for name in COMMANDS if args.command == "all" else [args.command]:
        COMMANDS[name](index, args.out)


if __name__ == "__main__":
    main()
