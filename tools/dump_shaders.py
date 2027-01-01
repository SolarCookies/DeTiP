#!/usr/bin/env python3
"""Dump Xbox 360 compiled shader containers (0x102A11xx) to individual .bin files.

Sources:
  * default.xex  - read from the loaded image in IDA via ida-pro-mcp (the XEX on
                   disk is encrypted/compressed, IDA has the decoded image).
  * assets/      - every CAFF archive in the .pkg files and debug_pack.bin; each shader's
                   header (.data) is joined with its microcode (.gpu) into one contiguous
                   container, the same layout the XEX shaders have.

Output: <out>/xex/<va>.bin, <out>/assets/<asset tag>/<vs|ps>_<offset>.bin, plus manifest.csv.

Usage:
  python tools/dump_shaders.py [--assets assets] [--out shader_dump]
                               [--mcp http://127.0.0.1:13338/mcp] [--no-ida] [--no-assets]
"""
import argparse
import base64
import csv
import hashlib
import json
import mmap
import os
import re
import struct
import sys
import urllib.request
import zlib

MAGIC_RE = re.compile(rb"\x10\x2a\x11[\x00-\xff]", re.DOTALL)
HEADER = struct.Struct(">9I")  # flags, virtualSize, physicalSize, fieldC, constTableOff, defTableOff, shaderOff, field1C, field20


class Dumper:
    def __init__(self, out_dir, dedupe):
        self.out_dir = out_dir
        self.dedupe = dedupe
        self.seen = {}
        self.rows = []

    def emit(self, rel_path, source, location, blob):
        digest = hashlib.sha1(blob).hexdigest()
        dup_of = self.seen.get(digest)
        flags = struct.unpack_from(">I", blob)[0]
        kind = "vertex" if flags & 1 else "pixel"
        if dup_of and self.dedupe:
            self.rows.append((source, location, kind, len(blob), digest, dup_of))
            return
        path = os.path.join(self.out_dir, rel_path)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "wb") as f:
            f.write(blob)
        self.seen.setdefault(digest, os.path.relpath(path, self.out_dir))
        self.rows.append((source, location, kind, len(blob), digest, os.path.relpath(path, self.out_dir)))

    def write_manifest(self):
        os.makedirs(self.out_dir, exist_ok=True)
        with open(os.path.join(self.out_dir, "manifest.csv"), "w", newline="") as f:
            w = csv.writer(f)
            w.writerow(["source", "location", "type", "size", "sha1", "file"])
            w.writerows(self.rows)


# ---------------------------------------------------------------- IDA (MCP)

class McpClient:
    def __init__(self, url):
        self.url = url
        self.session = None
        self.next_id = 1
        self._rpc("initialize", {
            "protocolVersion": "2025-03-26",
            "capabilities": {},
            "clientInfo": {"name": "dump_shaders", "version": "1.0"},
        })
        self._post({"jsonrpc": "2.0", "method": "notifications/initialized"})

    def _post(self, payload):
        req = urllib.request.Request(self.url, data=json.dumps(payload).encode(), method="POST", headers={
            "Content-Type": "application/json",
            "Accept": "application/json, text/event-stream",
            **({"Mcp-Session-Id": self.session} if self.session else {}),
        })
        with urllib.request.urlopen(req, timeout=600) as resp:
            self.session = resp.headers.get("Mcp-Session-Id") or self.session
            body = resp.read().decode("utf-8", "replace")
            ctype = resp.headers.get("Content-Type", "")
        if "id" not in payload or not body.strip():
            return None
        if "text/event-stream" in ctype:
            msgs = [json.loads(line[5:]) for line in body.splitlines() if line.startswith("data:") and line[5:].strip()]
            return next((m for m in msgs if "id" in m), msgs[-1] if msgs else None)
        return json.loads(body)

    def _rpc(self, method, params):
        msg_id = self.next_id
        self.next_id += 1
        resp = self._post({"jsonrpc": "2.0", "id": msg_id, "method": method, "params": params})
        if resp is None or "error" in resp:
            raise RuntimeError(f"MCP {method} failed: {resp and resp.get('error')}")
        return resp["result"]

    def py_eval(self, code):
        result = self._rpc("tools/call", {"name": "py_eval", "arguments": {"code": code}})
        if result.get("isError"):
            raise RuntimeError(f"py_eval error: {result}")
        # structuredContent gets truncated on large output; the text content does not
        text = next((c["text"] for c in result.get("content", []) if c.get("type") == "text"), None)
        data = json.loads(text) if text else result.get("structuredContent", {})
        if data.get("_output_truncated"):
            raise RuntimeError("py_eval output truncated by server; lower the batch size")
        if data.get("stderr"):
            print(data["stderr"], file=sys.stderr)
        return data.get("stdout", "")


IDA_FIND_SCRIPT = r"""
import idautils, ida_segment, ida_bytes, struct, re, json
H = struct.Struct('>9I')
hits = []
for s in idautils.Segments():
    seg = ida_segment.getseg(s)
    buf = ida_bytes.get_bytes(seg.start_ea, seg.end_ea - seg.start_ea) or b''
    for m in re.finditer(rb'\x10\x2a\x11[\x00-\xff]', buf, re.DOTALL):
        i = m.start()
        if i & 3 or i + H.size > len(buf):
            continue
        f, vs, ps, _, ct, dt, so, a, b = H.unpack_from(buf, i)
        n = vs + ps
        if a or b or n < H.size or n > len(buf) - i or ct > vs or so > vs:
            continue
        hits.append([seg.start_ea + i, n, ida_segment.get_segm_name(seg)])
print(json.dumps(hits))
"""

IDA_READ_SCRIPT = r"""
import ida_bytes, base64, json
print(json.dumps([base64.b64encode(ida_bytes.get_bytes(ea, n)).decode() for ea, n in %s]))
"""


def dump_xex(mcp_url, expected_idb, dumper):
    print(f"[xex] connecting to IDA MCP at {mcp_url}")
    client = McpClient(mcp_url)
    # Several IDA instances may be running on different ports; make sure this one has our IDB open.
    idb = client.py_eval("import idc; print(idc.get_idb_path())").strip()
    if os.path.normcase(os.path.abspath(idb)) != os.path.normcase(os.path.abspath(expected_idb)):
        sys.exit(f"[xex] {mcp_url} has '{idb}' open, expected '{expected_idb}'. Wrong --mcp port?")
    print(f"[xex] IDB: {idb}")
    hits = json.loads(client.py_eval(IDA_FIND_SCRIPT).strip() or "[]")
    print(f"[xex] {len(hits)} shader containers found")
    batch_bytes = 0
    batch = []

    def flush():
        blobs = json.loads(client.py_eval(IDA_READ_SCRIPT % json.dumps([[ea, n] for ea, n, _ in batch])).strip())
        for (ea, n, seg), b64 in zip(batch, blobs):
            dumper.emit(os.path.join("xex", f"{ea:08X}.bin"), "default.xex", f"{seg}:{ea:08X}", base64.b64decode(b64))
        batch.clear()

    for hit in hits:
        batch.append(hit)
        batch_bytes += hit[1]
        if batch_bytes >= 32 * 1024:
            flush()
            batch_bytes = 0
    if batch:
        flush()


# ---------------------------------------------------------------- assets
#
# Every .pkg and debug_pack.bin is a run of CAFF archives on a 2048 byte grid (see
# reference/MeExtractModels). A CAFF holds per-asset .data and .gpu sections. Shader headers
# sit in .data right behind the D3D object the game builds at load time (0x28 bytes for a
# pixel shader, 0x368 for a vertex shader); the ndPixelShader/ndVertexShader nodes point at
# that object through a { object, gpu address } pair, and the microcode lives at
# .gpu[address + physicalOffset]. Stored pointers are section-relative offsets, so the pair
# is found by value and confirmed by decoding the control flow at the gpu address.

CAFF_ALIGN = 2048
BLOCK_INFO = 33
SECTION = struct.Struct(">IIIBB")  # asset, start, size, sectionType (1=.data 2=.gpu), alignment
OBJECT_BEFORE_HEADER = {0: 0x28, 1: 0x368}  # keyed by container flags & 1 (1 = vertex)


def cf_valid(buf, off, size):
    """True if buf[off:off+size] is exactly one Xenos program: its control flow decodes, and
    the instructions it executes end one slot before the end of the microcode (the compiler
    always leaves one trailing slot), which also rules out a neighbouring shader's code."""
    if size < 24 or size % 12 or off < 0 or off + size > len(buf):
        return False
    slots = size // 12
    first = slots
    end = 0
    saw_end = False
    pair = 0
    while pair < first:
        d0, d1, d2 = struct.unpack_from(">3I", buf, off + pair * 12)
        for cf in (d0 | ((d1 & 0xFFFF) << 32), (d1 >> 16) | (d2 << 16)):
            op = (cf >> 44) & 0xF
            if op in (1, 2, 3, 4, 5, 6, 13, 14):
                addr, count = cf & 0xFFF, (cf >> 12) & 7
                if count:
                    if addr <= pair or addr + count > slots:
                        return False
                    first = min(first, addr)
                    end = max(end, addr + count)
                saw_end |= op in (2, 4, 6, 14)
            elif op in (7, 8, 9, 11):
                if (cf & 0x1FFF) > slots * 2:
                    return False
        pair += 1
    return saw_end and end + 1 == slots


def load_table(mm, pos, csize, size, compressed):
    raw = mm[pos:pos + csize]
    out = zlib.decompress(raw) if compressed and csize != size else raw
    return out[:size] + b"\0" * max(0, size - len(out))


def read_caff(mm, o):
    """Parse the CAFF at o. Returns (assets, gpu_block) or None, where assets is a list of
    (tag, data section bytes, (gpu start, gpu size)) and gpu_block() inflates .gpu on demand."""
    if mm[o:o + 4] != b"CAFF":
        return None
    hdr_size, _, n_assets, n_sections = struct.unpack_from(">4I", mm, o + 0x14)
    if hdr_size < 0x78 or hdr_size > 0x10000:
        return None
    n_types, compression = mm[o + 0x49], mm[o + 0x4A]
    names_len = struct.unpack_from(">I", mm, o + 0x4C)[0]
    t1_size, _, _, _, t1_csize = struct.unpack_from(">5I", mm, o + 0x50)
    t2_size, _, _, _, t2_csize = struct.unpack_from(">5I", mm, o + 0x64)
    if n_types != 2:
        return None  # no .gpu block, so no microcode
    pos = o + hdr_size
    t1 = load_table(mm, pos, t1_csize, t1_size, compression)
    pos += t1_csize + t2_csize
    blocks = []
    for i in range(n_types):
        size, = struct.unpack_from(">I", t1, i * BLOCK_INFO + 9)
        csize, = struct.unpack_from(">I", t1, i * BLOCK_INFO + 29)
        blocks.append((pos, csize, size))
        pos += csize

    sec_off_at = n_types * BLOCK_INFO + names_len
    tag_pool, = struct.unpack_from(">I", t1, sec_off_at)
    offs = struct.unpack_from(">%dI" % n_assets, t1, sec_off_at + 4)
    tags_at = sec_off_at + 4 + 4 * n_assets
    tags = []
    for i, off in enumerate(offs):
        end = offs[i + 1] if i + 1 < n_assets else tag_pool
        tags.append(t1[tags_at + off:tags_at + end].split(b"\0", 1)[0].decode("latin-1"))
    sections_at = tags_at + tag_pool + 4
    data_sec, gpu_sec = {}, {}
    for s in range(n_sections):
        asset, start, size, stype, _ = SECTION.unpack_from(t1, sections_at + s * SECTION.size)
        (data_sec if stype == 1 else gpu_sec)[asset] = (start, size)

    data_block = load_table(mm, *blocks[0], compression)
    gpu_cache = []

    def gpu_block():
        if not gpu_cache:
            gpu_cache.append(load_table(mm, *blocks[1], compression))
        return gpu_cache[0]

    assets = []
    for asset, (start, size) in data_sec.items():
        if asset in gpu_sec:
            tag = tags[asset - 1] if asset - 1 < len(tags) else str(asset)
            assets.append((tag, data_block[start:start + size], gpu_sec[asset]))
    return assets, gpu_block


def shaders_in_caff(mm, o):
    """Yield (tag, kind, data offset, contiguous container or None when unresolved)."""
    parsed = read_caff(mm, o)
    if not parsed:
        return
    assets, gpu_block = parsed
    for tag, data, (g_start, g_size) in assets:
        for m in MAGIC_RE.finditer(data):
            c = m.start()
            if c & 3 or c + HEADER.size > len(data):
                continue
            flags, vsize, psize, _, ctab, dtab, soff, f1c, f20 = HEADER.unpack_from(data, c)
            if f1c or f20 or soff + 8 > vsize or c + vsize > len(data) or ctab > vsize or dtab > vsize:
                continue
            p_off, p_size = struct.unpack_from(">II", data, c + soff)
            if p_off + p_size > psize:
                continue
            kind = "vs" if flags & 1 else "ps"
            needle = struct.pack(">I", c - OBJECT_BEFORE_HEADER[flags & 1])
            gpu = gpu_block()[g_start:g_start + g_size]
            blob = None
            p = data.find(needle)
            while p != -1 and blob is None:
                if p % 4 == 0 and p + 8 <= len(data):
                    g = struct.unpack_from(">I", data, p + 4)[0]
                    if g + psize <= len(gpu) and cf_valid(gpu, g + p_off, p_size):
                        blob = bytes(data[c:c + vsize]) + bytes(gpu[g:g + psize])
                p = data.find(needle, p + 1)
            yield tag, kind, c, blob


def caff_offsets(mm):
    return [o for o in range(0, len(mm) - 0x78, CAFF_ALIGN) if mm[o:o + 4] == b"CAFF"]


def scan_caffs(job):
    """Worker: job = (path, [caff offsets]). Returns (path, results, bad caff count)."""
    path, offsets = job
    out, errors = [], 0
    with open(path, "rb") as f, mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ) as mm:
        for o in offsets:
            try:
                for tag, kind, c, blob in shaders_in_caff(mm, o):
                    out.append((o, tag, kind, c, blob))
            except (zlib.error, struct.error, IndexError, ValueError):
                errors += 1
    return path, out, errors


def safe_name(s):
    return re.sub(r"[^A-Za-z0-9_.,-]", "_", s)[:120] or "unnamed"


def dump_assets(assets_dir, dumper, jobs):
    import multiprocessing
    work = []
    for root, _, files in os.walk(assets_dir):
        for name in sorted(files):
            path = os.path.join(root, name)
            if os.path.getsize(path) < 0x78:
                continue
            with open(path, "rb") as f, mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ) as mm:
                offs = caff_offsets(mm)
            for i in range(0, len(offs), 256):
                work.append((path, offs[i:i + 256]))
    print(f"[assets] {sum(len(w[1]) for w in work)} CAFFs in {len({w[0] for w in work})} files")

    unresolved = errors = 0
    with multiprocessing.Pool(jobs) as pool:
        for n, (path, results, errs) in enumerate(pool.imap_unordered(scan_caffs, work), 1):
            errors += errs
            rel = os.path.relpath(path, assets_dir).replace("\\", "/")
            for o, tag, kind, c, blob in results:
                location = f"caff@{o:X}:{tag}:{c:X}"
                if blob is None:
                    unresolved += 1
                    dumper.rows.append((rel, location, kind, 0, "", "UNRESOLVED"))
                    continue
                dumper.emit(os.path.join("assets", safe_name(tag), f"{kind}_{c:06X}.bin"), rel, location, blob)
            if n % 50 == 0 or n == len(work):
                print(f"[assets] {n}/{len(work)} batches, {len(dumper.seen)} unique shaders, "
                      f"{unresolved} unresolved, {errors} bad CAFFs", flush=True)


def main():
    here = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--assets", default=os.path.join(here, "game_files"))
    ap.add_argument("--out", default=os.path.join(here, "shader_dump"))
    ap.add_argument("--mcp", default="http://127.0.0.1:13338/mcp")
    ap.add_argument("--idb", default=os.path.join(here, "default.xex.i64"),
                    help="IDB the MCP instance must have open (guards against hitting the wrong IDA)")
    ap.add_argument("--no-ida",action="store_true", help="skip the XEX (IDA) pass")
    ap.add_argument("--no-assets", action="store_true", help="skip the assets pass")
    ap.add_argument("--jobs", type=int, default=os.cpu_count(), help="worker processes for the assets pass")
    ap.add_argument("--keep-dupes", action="store_true", help="write byte-identical shaders more than once")
    args = ap.parse_args()

    dumper = Dumper(args.out, dedupe=not args.keep_dupes)
    if not args.no_ida:
        dump_xex(args.mcp, args.idb, dumper)
    if not args.no_assets:
        dump_assets(args.assets, dumper, args.jobs)
    dumper.write_manifest()
    unique = len({r[4] for r in dumper.rows if r[4]})
    print(f"done: {len(dumper.rows)} shaders found, {unique} unique -> {args.out}")


if __name__ == "__main__":
    main()
