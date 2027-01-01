#!/usr/bin/env python3
"""A small offline renderer for XUI trees (xui.py), to look at the game's skin visuals and scenes as pictures.

It draws what docs/re/ui.md 6 and 7 describe, approximately: figures (their CUST bezier paths, solid, linear and radial
gradient fills, strokes), images and nine grids (textures through tip_textures.py), text in the game's own font
(tip_font.py) with its one pixel drop shadow, opacity, the additive blend mode, and element transforms (position,
pivot, scale, rotation about z). Controls draw their skin visual, its children laid out by their Anchor bits. A named
frame of a timeline applies the keyframed values at that frame (linear between keys). Lists, HTML text, effects and
video are not drawn. It is a preview tool, not the game's renderer.

  python -I xui_render.py visual NAME [--state EndFocus] [--text "Label"] [--out FILE]
  python -I xui_render.py scene PACKAGE_FILE_STEM [--state NAME] [--out FILE]
"""
import argparse
import math
import os
import struct
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, "..", "fx"))
import fx_assets  # noqa: E402
import tip_font  # noqa: E402
import tip_textures  # noqa: E402
import xui  # noqa: E402

SS = 2  # supersampling


def _rgba(colour):
    v = int(colour[1:], 16)
    return ((v >> 16) & 255, (v >> 8) & 255, v & 255, (v >> 24) & 255)


def _mat(a=1.0, b=0.0, c=0.0, d=1.0, e=0.0, f=0.0):
    """Affine matrix [[a, c, e], [b, d, f]] mapping (x, y) to (a x + c y + e, b x + d y + f)."""
    return np.array([[a, c, e], [b, d, f], [0, 0, 1]], dtype=np.float64)


def local_matrix(props):
    px, py = props.get("Position", [0, 0, 0])[:2]
    sx, sy = props.get("Scale", [1, 1, 1])[:2]
    qx, qy, qz, qw = props.get("Rotation", [0, 0, 0, 1])
    angle = 2 * math.atan2(qz, qw) if (qz or qw) else 0.0
    vx, vy = props.get("Pivot", [0, 0, 0])[:2]
    cos, sin = math.cos(angle), math.sin(angle)
    return _mat(e=px, f=py) @ _mat(e=vx, f=vy) @ _mat(cos, sin, -sin, cos) @ _mat(sx, 0, 0, sy) @ _mat(e=-vx, f=-vy)


def value_at(keys, name, frame):
    """A keyframed value at `frame`: the last key at or before it, linear towards the next for numbers."""
    before = [k for k in keys if k["frame"] <= frame and name in k["values"]]
    after = [k for k in keys if k["frame"] > frame and name in k["values"]]
    if not before:
        return None
    a = before[-1]
    va = a["values"][name]
    if not after or a["interp"] != 0:
        return va
    b = after[0]
    vb = b["values"][name]
    t = (frame - a["frame"]) / (b["frame"] - a["frame"])
    if isinstance(va, float):
        return va + (vb - va) * t
    if isinstance(va, list) and all(isinstance(x, (int, float)) for x in va):
        return [x + (y - x) * t for x, y in zip(va, vb)]
    return va


def apply_timeline(obj, frame):
    """A copy of obj's children with the keyframed values of obj's timeline at `frame` written into their props."""
    tl = obj.get("timeline")
    children = [dict(c, props=dict(c.get("props", {}))) for c in obj.get("children", [])]
    if not tl or frame is None:
        return children
    by_id = {}
    for c in children:
        by_id.setdefault(c["props"].get("Id"), c)
    for sub in tl.get("sub_timelines", []):
        child = by_id.get(sub["target"])
        if child is None:
            continue
        for name in sub["props"]:
            v = value_at(sub["keys"], name, frame)
            if v is None:
                continue
            parts = name.split(".")
            target = child["props"]
            for p in parts[:-1]:
                target[p] = dict(target.get(p, {}))
                target = target[p]
            last, _, index = parts[-1].partition("[")
            if index:
                # one element of an indexed property, "StopColor[1]"
                items = list(target.get(last, []))
                i = int(index.rstrip("]"))
                items.extend([v] * (i + 1 - len(items)))
                items[i] = v
                target[last] = items
            else:
                target[last] = v
    return children


def named_frame(obj, name):
    for f in obj.get("timeline", {}).get("named_frames", []):
        if f["name"] == name:
            return f["frame"]
    return None


class Renderer:
    def __init__(self, index, skin_xur):
        self.textures = tip_textures.TextureReader(index)
        self.skin = skin_xur
        self.visuals = {v["props"]["Id"]: v for v in skin_xur.root["children"]}
        abc, sbm = tip_font.metafont_paths(index.data_dir, "english")
        self.font = tip_font.StrikeFont(abc, sbm)
        self._tex_cache = {}
        self.cust = skin_xur.cust
        self.state = None
        self.text = None

    # -- resources ---------------------------------------------------------------------------------------------------

    def texture(self, path):
        name = path.replace("file://", "")
        if name not in self._tex_cache:
            try:
                self._tex_cache[name] = self.textures.image(name)[0]
            except Exception:
                self._tex_cache[name] = None
        return self._tex_cache[name]

    def figure_path(self, cust, offset):
        size, w, h, n = struct.unpack_from(">IffI", cust, offset)
        pts = [struct.unpack_from(">6f", cust, offset + 16 + 24 * i) for i in range(n)]
        out = []
        for i, (x, y, c1x, c1y, c2x, c2y) in enumerate(pts):
            nx, ny = pts[(i + 1) % n][:2]
            for s in range(12):
                t = s / 12
                u = 1 - t
                out.append((u ** 3 * x + 3 * u * u * t * c1x + 3 * u * t * t * c2x + t ** 3 * nx, u ** 3 * y + 3 * u * u * t * c1y + 3 * u * t * t * c2y + t ** 3 * ny))
        return w, h, out

    # -- drawing -----------------------------------------------------------------------------------------------------

    def render(self, root, size, state=None, text=None, background=(0, 0, 0, 0)):
        """Draws `root`'s children on a size[0] x size[1] canvas, timelines at the named frame `state`."""
        self.canvas = Image.new("RGBA", (size[0] * SS, size[1] * SS), background)
        self.text = text
        self.state = state
        self._children(root, _mat(SS, 0, 0, SS), 1.0, root.get("_cust"))
        return self.canvas.resize(size, Image.LANCZOS)

    def _children(self, obj, matrix, opacity, cust):
        frame = named_frame(obj, self.state) if self.state else None
        for child in apply_timeline(obj, frame):
            self._element(child, matrix, opacity, cust)

    def _element(self, obj, parent, opacity, cust):
        p = obj.get("props", {})
        if p.get("Show") is False:
            return
        alpha = opacity * p.get("Opacity", 1.0)
        if alpha <= 0.003:
            return
        m = parent @ local_matrix(p)
        w, h = p.get("Width", 60.0), p.get("Height", 30.0)
        cls = obj["class"]
        additive = p.get("BlendMode") == 5
        if cls == "XuiFigure":
            self._figure(p, m, w, h, alpha, cust if cust is not None else self.cust, additive)
        elif cls in ("XuiImage",) and p.get("ImagePath"):
            self._image(self.texture(p["ImagePath"]), m, w, h, alpha, additive)
        elif cls == "XuiNineGrid" and p.get("TextureFileName"):
            self._nine_grid(p, m, w, h, alpha, additive)
        elif cls in ("XuiText", "XuiTextPresenter", "XuiLabel"):
            label = p.get("Text") or (self.text if cls == "XuiTextPresenter" else None)
            if label:
                self._text(label, p, m, w, h, alpha)
        visual = p.get("Visual")
        if visual and visual != "scene_blank" and visual in self.visuals:
            self._visual(self.visuals[visual], m, w, h, alpha, p.get("Text"))
        self._children(obj, m, alpha, cust)

    def _visual(self, visual, m, w, h, alpha, text):
        vp = visual["props"]
        vw, vh = vp.get("Width", w), vp.get("Height", h)
        saved = self.text
        if text:
            self.text = text
        frame = named_frame(visual, self.state) if self.state else None
        if frame is None:
            frame = named_frame(visual, "EndNormal") or named_frame(visual, "Normal")
        for child in apply_timeline(visual, frame):
            cp = child["props"]
            anchor = int(cp.get("Anchor", 0))
            x, y = cp.get("Position", [0, 0, 0])[:2]
            cw, ch = cp.get("Width", 60.0), cp.get("Height", 30.0)
            dw, dh = w - vw, h - vh
            if anchor & 1 and anchor & 4:
                cw += dw
            elif anchor & 4:
                x += dw
            elif anchor & 16:
                x += dw / 2
            if anchor & 2 and anchor & 8:
                ch += dh
            elif anchor & 8:
                y += dh
            elif anchor & 32:
                y += dh / 2
            cp.update({"Position": [x, y, 0], "Width": cw, "Height": ch})
            self._element(child, m, alpha, self.cust)
        self.text = saved

    def _layer(self, img, m, alpha, additive):
        inv = np.linalg.inv(m)
        coeffs = (inv[0, 0], inv[0, 1], inv[0, 2], inv[1, 0], inv[1, 1], inv[1, 2])
        layer = img.transform(self.canvas.size, Image.AFFINE, coeffs, resample=Image.BILINEAR)
        if alpha < 1:
            a = np.asarray(layer).astype(np.float32)
            a[..., 3] *= alpha
            layer = Image.fromarray(a.astype(np.uint8))
        if additive:
            base = np.asarray(self.canvas).astype(np.float32)
            add = np.asarray(layer).astype(np.float32)
            base[..., :3] = np.minimum(base[..., :3] + add[..., :3] * add[..., 3:4] / 255, 255)
            self.canvas = Image.fromarray(base.astype(np.uint8))
        else:
            self.canvas.alpha_composite(layer)

    def _image(self, tex, m, w, h, alpha, additive):
        if tex is None or w <= 0 or h <= 0:
            return
        scaled = tex.resize((max(1, int(round(w * SS))), max(1, int(round(h * SS)))), Image.BILINEAR)
        self._layer(scaled, m @ _mat(1 / SS, 0, 0, 1 / SS), alpha, additive)

    def _nine_grid(self, p, m, w, h, alpha, additive):
        tex = self.texture(p["TextureFileName"])
        if tex is None:
            return
        l, t, r, b = (p.get(k, 0) for k in ("LeftOffset", "TopOffset", "RightOffset", "BottomOffset"))
        tw, th = tex.size
        W, H = max(1, int(round(w))), max(1, int(round(h)))
        out = Image.new("RGBA", (W, H))
        xs_src, ys_src = [0, l, tw - r, tw], [0, t, th - b, th]
        xs_dst, ys_dst = [0, l, W - r, W], [0, t, H - b, H]
        for i in range(3):
            for j in range(3):
                if p.get("NoCenter") and i == 1 and j == 1:
                    continue
                src = (xs_src[i], ys_src[j], xs_src[i + 1], ys_src[j + 1])
                dst = (xs_dst[i], ys_dst[j], xs_dst[i + 1], ys_dst[j + 1])
                if src[2] <= src[0] or src[3] <= src[1] or dst[2] <= dst[0] or dst[3] <= dst[1]:
                    continue
                out.paste(tex.crop(src).resize((dst[2] - dst[0], dst[3] - dst[1]), Image.BILINEAR), dst[:2])
        self._image(out, m, w, h, alpha, additive)

    def _figure(self, p, m, w, h, alpha, cust, additive):
        if "Points" in p and cust:
            pw, ph, pts = self.figure_path(cust, p["Points"]["cust_offset"])
            sx, sy = (w / pw if pw else 1), (h / ph if ph else 1)
            local = [(x * sx, y * sy) for x, y in pts]
        else:
            local = [(0, 0), (w, 0), (w, h), (0, h)]
        world = [tuple((m @ np.array([x, y, 1.0]))[:2]) for x, y in local]
        fill = p.get("Fill", {})
        kind = fill.get("FillType", 1)
        mask = Image.new("L", self.canvas.size, 0)
        ImageDraw.Draw(mask).polygon(world, fill=255)
        if kind == 1 and "FillColor" in fill or (kind == 1 and not fill):
            colour = _rgba(fill.get("FillColor", "#FF0F0F80"))
            layer = Image.new("RGBA", self.canvas.size, colour)
            self._masked(layer, mask, alpha, additive)
        elif kind in (2, 3) and "Gradient" in fill:
            self._masked(self._gradient(fill, m, w, h, kind == 3), mask, alpha, additive)
        stroke = p.get("Stroke", {})
        width = stroke.get("StrokeWidth", 0.0)
        if width >= 1 and len(world) > 1:
            smask = Image.new("L", self.canvas.size, 0)
            pts = world + ([world[0]] if p.get("Closed", True) else [])
            ImageDraw.Draw(smask).line(pts, fill=255, width=max(1, int(round(width * SS))), joint="curve")
            layer = Image.new("RGBA", self.canvas.size, _rgba(stroke.get("StrokeColor", "#FF0F0FEB")))
            self._masked(layer, smask, alpha, additive)

    def _gradient(self, fill, m, w, h, radial):
        g = fill["Gradient"]
        stops = sorted(zip(g.get("StopPos", []), g.get("StopColor", [])))
        if not stops:
            stops = [(0.0, "#00000000")]
        ramp = np.zeros((128, 4), np.float32)
        pos = np.array([s[0] for s in stops])
        cols = np.array([_rgba(s[1]) for s in stops], np.float32)
        t = np.linspace(0, 1, 128)
        for c in range(4):
            ramp[:, c] = np.interp(t, pos, cols[:, c])
        W, H = max(1, int(w)), max(1, int(h))
        ys, xs = np.mgrid[0:H, 0:W]
        u, v = xs / max(W - 1, 1), ys / max(H - 1, 1)
        angle = math.radians(fill.get("Rotation", 0.0))
        if radial:
            tt = np.clip(2 * np.hypot(u - 0.5, v - 0.5), 0, 1)
        else:
            tt = np.clip((u - 0.5) * math.cos(angle) - (v - 0.5) * math.sin(angle) + 0.5, 0, 1)
        img = ramp[(tt * 127).astype(int)]
        tex = Image.fromarray(img.astype(np.uint8), "RGBA").resize((max(1, int(w * SS)), max(1, int(h * SS))))
        layer = Image.new("RGBA", self.canvas.size)
        inv = np.linalg.inv(m @ _mat(1 / SS, 0, 0, 1 / SS))
        return tex.transform(self.canvas.size, Image.AFFINE, (inv[0, 0], inv[0, 1], inv[0, 2], inv[1, 0], inv[1, 1], inv[1, 2]), resample=Image.BILINEAR) if tex else layer

    def _masked(self, layer, mask, alpha, additive):
        a = np.asarray(layer).astype(np.float32)
        a[..., 3] *= np.asarray(mask).astype(np.float32) / 255 * alpha
        self._layer_direct(Image.fromarray(a.astype(np.uint8)), additive)

    def _layer_direct(self, layer, additive):
        if additive:
            base = np.asarray(self.canvas).astype(np.float32)
            add = np.asarray(layer).astype(np.float32)
            base[..., :3] = np.minimum(base[..., :3] + add[..., :3] * add[..., 3:4] / 255, 255)
            self.canvas = Image.fromarray(base.astype(np.uint8))
        else:
            self.canvas.alpha_composite(layer)

    def _text(self, label, p, m, w, h, alpha):
        font = self.font
        size = p.get("PointSize", 14.0) * 4 / 3
        scale = size / font.em
        style = p.get("TextStyle", 0)
        colour = _rgba(p.get("TextColor", "#FFEBEBEB"))
        # the font renderer ignores DropShadowColor: its table (0x82BF20CC keys, 0x82BF20DC shadows) gives black text a
        # 6 % alpha shadow and every other colour opaque black (docs/re/ui_style.md 2.4)
        shadow_on = bool(style & 1) and p.get("TextColor") not in ("#FF000000", "#FF0F0F0F")
        # coverage of the run at strike size
        cps = [ord(c) for c in label if ord(c) in font.glyphs]
        advance = sum(sum(font.glyphs[cp][1:]) for cp in cps)
        run = np.zeros((font.line_height + 2, max(advance + 4, 1)), np.float32)
        pen = 1
        for cp in cps:
            _, a, b, c = font.glyphs[cp]
            cov = font.cell(cp)[:font.line_height, :max(b, 0)].astype(np.float32) / 15
            x = pen + a
            if x >= 0:
                region = run[1:1 + cov.shape[0], x:x + cov.shape[1]]
                np.maximum(region, cov[:region.shape[0], :region.shape[1]], out=region)
            pen += a + b + c
        padded = np.pad(run, 1)
        neigh = np.max([padded[1 + dy:padded.shape[0] - 1 + dy, 1 + dx:padded.shape[1] - 1 + dx] for dy in (-1, 0, 1) for dx in (-1, 0, 1) if dx or dy], axis=0)
        shadow = np.where((neigh > run) & shadow_on, neigh, 0)
        a_out = np.clip(run + shadow, 0, 1)
        rgb = np.zeros(run.shape + (3,), np.float32)
        rgb[:] = np.array(colour[:3]) * run[..., None] + np.array((15, 15, 15)) * (1 - run[..., None])
        img = np.dstack([rgb, a_out * 255 * colour[3] / 255]).astype(np.uint8)
        text_img = Image.fromarray(img, "RGBA")
        tw, th = text_img.width * scale, text_img.height * scale
        x = 0.0
        if style & 0x400:
            x = (w - tw) / 2
        elif style & 0x200:
            x = w - tw
        y = (h - th) / 2 if style & 0x1000 or style & 0x10 else 0.0
        out = text_img.resize((max(1, int(tw * SS)), max(1, int(th * SS))), Image.LANCZOS)
        self._layer(out, m @ _mat(e=x, f=y) @ _mat(1 / SS, 0, 0, 1 / SS), alpha, False)


def load_xur(index, stem, package=None):
    """The parsed .xur named `stem` (e.g. aid_xuiscene_pinata_ingame_starmenu), from `package` or the first XUI package
    that holds one. The game's skin is aid_xuiskin_pinata_generated of aid_xuipackage_pinata_skins; common_shared holds
    a smaller skin of the same name for the shared scenes."""
    classes = xui.ClassTable()
    with open(index.pack_path, "rb") as f:
        for name in [package] if package else index.names_of_type("xuipackage"):
            caff = fx_assets.Caff(f, index.offsets[index.aid(name)])
            for file_name, blob in xui.read_xuiz(caff.asset_data(0)):
                if file_name.replace(".xur", "") == stem:
                    return xui.Xur(blob, classes)
    raise SystemExit(f"no {stem}.xur in the XUI packages")


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("kind", choices=["visual", "scene"])
    parser.add_argument("name")
    parser.add_argument("--state", default=None, help="named frame to show (visual: EndNormal, EndFocus, ...)")
    parser.add_argument("--text", default="Text")
    parser.add_argument("--size", default=None, help="WxH for a visual (default its design size)")
    parser.add_argument("--background", default="404048")
    parser.add_argument("--out")
    args = parser.parse_args(argv)
    index = fx_assets.AssetIndex(fx_assets.find_data_dir(None))
    skin = load_xur(index, "aid_xuiskin_pinata_generated", "aid_xuipackage_pinata_skins")
    r = Renderer(index, skin)
    bg = tuple(int(args.background[i:i + 2], 16) for i in (0, 2, 4)) + (255,)
    if args.kind == "visual":
        v = r.visuals[args.name]
        w, h = (float(x) for x in args.size.split("x")) if args.size else (v["props"]["Width"], v["props"]["Height"])
        margin = 40
        holder = {"class": "XuiGroup", "children": [{"class": "XuiControl", "props": {"Position": [margin, margin, 0], "Width": w, "Height": h, "Visual": args.name, "Text": args.text}}]}
        img = r.render(holder, (int(w) + 2 * margin, int(h) + 2 * margin), state=args.state, text=args.text, background=bg)
    else:
        xur = load_xur(index, args.name)
        root = dict(xur.root, _cust=xur.cust)
        img = r.render(root, (1280, 720), state=args.state, text=args.text, background=bg)
    out = args.out or os.path.join(HERE, "..", "..", "out", "tmp", "tip_ui", "renders", f"{args.name}{'_' + args.state if args.state else ''}.png")
    os.makedirs(os.path.dirname(out), exist_ok=True)
    img.save(out)
    print(out)


if __name__ == "__main__":
    main()
