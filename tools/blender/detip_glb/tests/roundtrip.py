"""Headless round trip test of the DeTiP model glb add-on.

    blender --background --factory-startup --python tools/blender/detip_glb/tests/roundtrip.py -- --content <install>/content --out <folder>

Options after "--": --count N (files, default 240, half models and half accessories), --seed S, --only-edits.

1. Round trip: imports and exports, with no edits, a sample spread evenly over the size order of the models and of the
   accessories (smallest and largest included) plus files picked for blend shapes, several LODs, shared vertex buffers,
   fur, strips and models without meshes. Each export is compared with the original: identical bytes, otherwise every
   json difference and every accessor whose buffer contents differ is reported.
2. Edit tests: moves vertices in edit mode (with and without shape keys) and checks that only the moved positions and
   their bounds changed; deletes faces and vertices and adds a vertex and a face, then checks the counts and buffers
   stay consistent and nothing else changed. Each edited export is imported again and exported again, which must give
   the same bytes.

Writes report.txt and report.json to the --out folder, and the exported files that are not identical under
--out/differs. Exits with status 1 when anything failed.
"""

import argparse
import json
import os
import random
import sys
import time
import traceback

import bmesh
import bpy
import numpy as np

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))

from detip_glb import exporter, glb, importer, scenegraph  # noqa: E402

POOL_SCANNED = 3000  # files looked at for the features below; some (strips) may not exist at all
FEATURE_QUOTA = {"blend shapes": 8, "several LODs": 8, "shared vertex buffer": 8, "fur": 6, "strip": 4, "no meshes": 4}


def parse_args():
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    parser = argparse.ArgumentParser(prog="roundtrip.py")
    parser.add_argument("--content", required=True, help="an install's content folder (holds model/ and accessorymodel/)")
    parser.add_argument("--out", required=True, help="where the report and differing exports go")
    parser.add_argument("--count", type=int, default=240)
    parser.add_argument("--seed", type=int, default=1)
    parser.add_argument("--only-edits", action="store_true")
    return parser.parse_args(argv)


def read(path):
    with open(path, "rb") as f:
        return f.read()


# Choosing the sample.

def list_files(content):
    files = {}
    for kind in ("model", "accessorymodel"):
        with os.scandir(os.path.join(content, kind)) as entries:
            files[kind] = sorted((e.stat().st_size, e.path) for e in entries if e.name.endswith(".glb"))
    return files


def read_json(path):
    """Only the json chunk of a glb, without reading its binary chunk."""
    with open(path, "rb") as f:
        header = f.read(20)
        return json.loads(f.read(int.from_bytes(header[12:16], "little")))


def features(path):
    gltf = read_json(path)
    extension = gltf["extensions"][glb.EXTENSION]
    found = set()
    if "meshes" not in gltf:
        found.add("no meshes")
    users = {}
    for node in extension["nodes"]:
        if node["type"] in ("geometry", "fur_geometry"):
            if node["type"] == "fur_geometry":
                found.add("fur")
            if len(node.get("lods", [])) > 1:
                found.add("several LODs")
            if node.get("primitive") == "strip" and "indices" in node:
                found.add("strip")
            if "vertex_buffer" in node:
                users[node["vertex_buffer"]] = users.get(node["vertex_buffer"], 0) + 1
        if node["type"] == "vertex_buffer" and node.get("targets"):
            found.add("blend shapes")
    if any(count > 1 for count in users.values()):
        found.add("shared vertex buffer")
    return found


def pick_sample(files, count, seed):
    rng = random.Random(seed)
    per_kind = max(2, (count - sum(FEATURE_QUOTA.values())) // 2)
    chosen = {}
    for kind, entries in files.items():
        for i in range(per_kind):
            size, path = entries[round(i * (len(entries) - 1) / (per_kind - 1))]
            chosen[path] = (kind, size, "size")
    pool = [(kind, size, path) for kind, entries in files.items() for size, path in entries if path not in chosen]
    rng.shuffle(pool)
    quota = dict(FEATURE_QUOTA)
    for kind, size, path in pool[:POOL_SCANNED]:
        if not any(quota.values()):
            break
        wanted = [f for f in sorted(features(path)) if quota.get(f)]
        if wanted:
            quota[wanted[0]] -= 1
            chosen[path] = (kind, size, wanted[0])
    if any(quota.values()):
        print("no file found for: %s" % ", ".join(f for f, left in quota.items() if left))
    return [(path,) + info for path, info in sorted(chosen.items(), key=lambda item: item[1][1])]


# Comparing two glbs.

def json_differences(a, b, path, out):
    if type(a) is not type(b) and not (isinstance(a, (int, float)) and isinstance(b, (int, float))):
        out.append("%s: %r became %r" % (path or "/", a, b))
    elif isinstance(a, dict):
        for key in sorted(set(a) | set(b)):
            if key not in a or key not in b:
                out.append("%s/%s: %s" % (path, key, "added" if key not in a else "removed"))
            else:
                json_differences(a[key], b[key], "%s/%s" % (path, key), out)
    elif isinstance(a, list):
        if len(a) != len(b):
            out.append("%s: %d items became %d" % (path, len(a), len(b)))
        for i, (x, y) in enumerate(zip(a, b)):
            json_differences(x, y, "%s/%d" % (path, i), out)
    elif a != b and not (a != a and b != b):
        out.append("%s: %r became %r" % (path, a, b))


def accessor_names(gltf_json):
    names = {}
    extension = gltf_json["extensions"][glb.EXTENSION]
    for index, node in enumerate(extension["nodes"]):
        for e in node.get("elements", []):
            names[e["accessor"]] = "vertex buffer %d %s" % (index, e["attribute"])
        for t in node.get("targets", []):
            names[t["accessor"]] = "vertex buffer %d target %s" % (index, t["name"])
        if "indices" in node:
            names[node["indices"]] = "geometry %d indices" % index
        for lod in node.get("lods", []):
            names[lod["accessor"]] = "geometry %d lod%d" % (index, lod["level"])
    return names


def accessor_bytes(gltf, index):
    return gltf.accessor_array(index).tobytes()


def compare(original, exported):
    """Every difference between two glbs: json paths whose values differ, accessors whose contents differ."""
    if original == exported:
        return [], []
    text_a, bin_a = glb.read_glb(original)
    text_b, bin_b = glb.read_glb(exported)
    json_a, json_b = json.loads(text_a), json.loads(text_b)
    json_diffs = []
    json_differences(json_a, json_b, "", json_diffs)
    if not json_diffs and text_a != text_b:
        json_diffs.append("json text differs with equal values")
    gltf_a, gltf_b = glb.Gltf(text_a, bin_a), glb.Gltf(text_b, bin_b)
    names = accessor_names(json_a)
    accessor_diffs = []
    for index in range(min(len(json_a.get("accessors", [])), len(json_b.get("accessors", [])))):
        a, b = accessor_bytes(gltf_a, index), accessor_bytes(gltf_b, index)
        if a != b:
            accessor_diffs.append((index, names.get(index, "accessor %d" % index), len(a), len(b)))
    if not json_diffs and not accessor_diffs:
        json_diffs.append("layout or padding differs with equal json and buffers")
    return json_diffs, accessor_diffs


# Blender helpers.

def remove_collection(collection):
    objects = list(collection.all_objects)
    meshes = [o.data for o in objects if o.type == "MESH"]
    bpy.data.batch_remove(objects)
    bpy.data.batch_remove(meshes)
    bpy.data.collections.remove(collection)


def mesh_objects(collection):
    """The imported objects in index list order (node, then list)."""
    found = [o for o in collection.all_objects if o.type == "MESH" and "detip_geometry" in o]
    return sorted(found, key=lambda o: (o["detip_geometry"], o["detip_list"]))


def edit_mesh(obj, change):
    """Runs change(bm) on the object's mesh in edit mode, the way a user's edit reaches the mesh."""
    obj.hide_set(False)
    bpy.context.view_layer.objects.active = obj
    for other in bpy.context.selected_objects:
        other.select_set(False)
    obj.select_set(True)
    bpy.ops.object.mode_set(mode="EDIT")
    bm = bmesh.from_edit_mesh(obj.data)
    bm.verts.ensure_lookup_table()
    bm.faces.ensure_lookup_table()
    result = change(bm)
    bmesh.update_edit_mesh(obj.data)
    bpy.ops.object.mode_set(mode="OBJECT")
    return result


def faces_match_lists(objects, path):
    """How many objects' faces plus kept aside triangles are not exactly the triangles their index list draws (as a
    multiset of ordered triples, degenerate ones left out)."""
    gltf = glb.Gltf(*glb.read_glb(read(path)))
    mismatches = 0
    for obj in objects:
        indices = gltf.accessor_array(obj["detip_index_accessor"])
        tris = scenegraph.triangles(indices, bool(obj["detip_strip"]))
        tris = tris[(tris[:, 0] != tris[:, 1]) & (tris[:, 1] != tris[:, 2]) & (tris[:, 0] != tris[:, 2])]
        loops = np.empty(len(obj.data.loops), np.int32)
        obj.data.loops.foreach_get("vertex_index", loops)
        aside = importer.aside_triangles(obj)
        held = np.concatenate([loops.reshape(-1, 3), aside]).astype(np.int64)
        if len(held) != len(tris) or not np.array_equal(np.unique(held, axis=0, return_counts=True)[1], np.unique(tris, axis=0, return_counts=True)[1]) or not np.array_equal(np.unique(held, axis=0), np.unique(tris, axis=0)):
            mismatches += 1
    return mismatches


def positions_of(obj):
    return exporter.read_vector(obj.data.vertices, "co", len(obj.data.vertices), 3)


# The round trip over the sample.

def round_trip(sample, out_dir, log):
    results = []
    differs_dir = os.path.join(out_dir, "differs")
    for number, (path, kind, size, reason) in enumerate(sample, 1):
        name = os.path.basename(path)
        entry = {"file": name, "kind": kind, "size": size, "picked_for": reason}
        started = time.perf_counter()
        original = read(path)
        try:
            collection = importer.import_glb(path)
            objects = mesh_objects(collection)
            entry["objects"] = len(objects)
            entry["faces"] = sum(len(o.data.polygons) for o in objects)
            entry["kept_aside"] = sum(len(importer.aside_triangles(o)) for o in objects)
            entry["degenerate"] = sum(o["detip_degenerate_triangles"] for o in objects)
            entry["face_mismatches"] = faces_match_lists(objects, path)
            exported, warnings = exporter.export_collection(collection)
            entry["warnings"] = warnings
            remove_collection(collection)
        except Exception:
            entry["error"] = traceback.format_exc()
            results.append(entry)
            log("%3d/%d ERROR %s\n%s" % (number, len(sample), name, entry["error"]))
            continue
        entry["seconds"] = round(time.perf_counter() - started, 3)
        entry["identical"] = exported == original and entry["face_mismatches"] == 0
        if not entry["identical"]:
            json_diffs, accessor_diffs = compare(original, exported)
            entry["json_differences"] = json_diffs
            entry["accessor_differences"] = accessor_diffs
            os.makedirs(differs_dir, exist_ok=True)
            with open(os.path.join(differs_dir, name), "wb") as f:
                f.write(exported)
        results.append(entry)
        log("%3d/%d %s %8d bytes %3d objects %s" % (number, len(sample), "same " if entry["identical"] else "DIFF ", size, entry["objects"], name))
        if number % 25 == 0:
            bpy.data.orphans_purge(do_recursive=True)
    return results


# Edit tests.

def check_only(original, exported, allowed_json, allowed_accessors, problems):
    """Every json and accessor difference must be one of the allowed ones."""
    json_diffs, accessor_diffs = compare(original, exported)
    for diff in json_diffs:
        if not any(diff.startswith(prefix) for prefix in allowed_json):
            problems.append("unexpected json difference: " + diff)
    for index, label, _, _ in accessor_diffs:
        if index not in allowed_accessors:
            problems.append("unexpected accessor difference: %d %s" % (index, label))
    return json_diffs, accessor_diffs


def reimport_and_reexport(exported, out_dir, name, problems):
    path = os.path.join(out_dir, name)
    with open(path, "wb") as f:
        f.write(exported)
    collection = importer.import_glb(path)
    again, _ = exporter.export_collection(collection)
    if again != exported:
        problems.append("the edited export imported and exported again is not identical")
    return collection


EDIT_MIN_FACES = 8  # an object the edit tests change needs at least this many faces and vertices


def editable(collection, with_shape_keys):
    """The first object an edit test can change meaningfully (enough faces, shape keys as asked), or None."""
    for obj in mesh_objects(collection):
        if len(obj.data.polygons) >= EDIT_MIN_FACES and len(obj.data.vertices) >= EDIT_MIN_FACES and (obj.data.shape_keys is not None) == with_shape_keys:
            return obj
    return None


def move_test(path, out_dir, with_shape_keys):
    """Moves every 7th vertex of the first editable object by +0.25 in x in edit mode. None when the file has no
    editable object."""
    problems = []
    original = read(path)
    collection = importer.import_glb(path)
    obj = editable(collection, with_shape_keys)
    if obj is None:
        remove_collection(collection)
        return None
    name = obj.name
    gltf = glb.Gltf(*glb.read_glb(original))
    buffer = scenegraph.vertex_buffers(gltf.extension)[obj["detip_vertex_buffer"]]
    before = positions_of(obj)
    moved = np.arange(0, len(before), 7)

    def change(bm):
        for i in moved:
            bm.verts[int(i)].co.x += 0.25
    edit_mesh(obj, change)
    after = positions_of(obj)
    expected = before.copy()
    expected[moved] = after[moved]
    if not (after[moved, 0] != before[moved, 0]).all() or not np.array_equal(np.delete(after, moved, 0), np.delete(before, moved, 0)):
        problems.append("the edit did not move exactly the chosen vertices")
    exported, warnings = exporter.export_collection(collection)
    remove_collection(collection)

    position = buffer.position.accessor
    # Shape keys follow a basis edit in Blender; their deltas must come out unchanged.
    json_diffs, accessor_diffs = check_only(original, exported, ["/accessors/%d/min" % position, "/accessors/%d/max" % position], {position}, problems)
    result = glb.Gltf(*glb.read_glb(exported))
    written = result.accessor_array(position)
    changed_rows = np.nonzero((written.view(np.uint32) != gltf.accessor_array(position).view(np.uint32)).any(axis=1))[0]
    if not np.array_equal(changed_rows, moved):
        problems.append("the rows that changed in POSITION are not the moved vertices")
    if written.view(np.uint32).tobytes() != expected.view(np.uint32).tobytes():
        problems.append("the written positions are not the edited ones")
    target_changes = 0
    for _, accessor in buffer.targets:
        target_changes += int((result.accessor_array(accessor) != gltf.accessor_array(accessor)).sum())
    if target_changes:
        problems.append("%d shape key delta values changed" % target_changes)

    collection = reimport_and_reexport(exported, out_dir, "edit_move%s.glb" % ("_shape_keys" if with_shape_keys else ""), problems)
    again = next(o for o in mesh_objects(collection) if o.name.startswith(name))
    if positions_of(again).tobytes() != expected.tobytes():
        problems.append("the reimported positions are not the edited ones")
    remove_collection(collection)
    return {"test": "move vertices" + (" with shape keys" if with_shape_keys else ""), "file": os.path.basename(path), "object": name, "moved": len(moved),
            "json_differences": json_diffs, "accessor_differences": accessor_diffs, "target_values_changed": target_changes, "warnings": warnings, "problems": problems}


def validate_structure(exported, problems):
    """Counts and buffers agree: every element and target of a vertex buffer has its vertex count, every index list
    stays inside its buffer and matches the counts the nodes give."""
    gltf = glb.Gltf(*glb.read_glb(exported))
    nodes = gltf.extension["nodes"]
    for node_index, buffer in scenegraph.vertex_buffers(gltf.extension).items():
        for accessor in [buffer.position.accessor] + [e.accessor for e in buffer.elements] + [a for _, a in buffer.targets]:
            if gltf.accessor(accessor)["count"] != buffer.vertex_count or len(gltf.accessor_array(accessor)) != buffer.vertex_count:
                problems.append("vertex buffer %d: accessor %d does not hold %d vertices" % (node_index, accessor, buffer.vertex_count))
    for index_list in scenegraph.index_lists(gltf.extension, gltf.json):
        indices = gltf.accessor_array(index_list.accessor).ravel()
        node = nodes[index_list.geometry]
        count = node["index_count"] if index_list.slot == scenegraph.SINGLE_LIST else node["lods"][index_list.slot]["count"]
        if count != len(indices) or gltf.accessor(index_list.accessor)["count"] != len(indices):
            problems.append("geometry %d: its index count does not match its list" % index_list.geometry)
        if len(indices) and indices.max() >= nodes[index_list.vertex_buffer]["vertex_count"]:
            problems.append("geometry %d: an index reaches past its vertex buffer" % index_list.geometry)
        if not index_list.strip and len(indices) % 3:
            problems.append("geometry %d: a triangle list of %d indices" % (index_list.geometry, len(indices)))
    return gltf


def topology_test(path, out_dir):
    """Deletes two faces and two vertices of the first editable object, adds a vertex and a face on it. None when the
    file has no editable object."""
    problems = []
    original = read(path)
    source = glb.Gltf(*glb.read_glb(original))
    collection = importer.import_glb(path)
    obj = editable(collection, False)
    if obj is None:
        remove_collection(collection)
        return None
    name = obj.name
    node = obj["detip_vertex_buffer"]
    buffer = scenegraph.vertex_buffers(source.extension)[node]
    n = buffer.vertex_count
    siblings = [o for o in mesh_objects(collection) if o != obj and o["detip_vertex_buffer"] == node]

    def change(bm):
        faces = [bm.faces[i] for i in range(3)]
        keep = faces[-1]
        doomed = [v for v in bm.verts if v not in faces[0].verts and v not in keep.verts and v.link_faces][:2]
        bmesh.ops.delete(bm, geom=faces[:2], context="FACES_ONLY")
        doomed_ids = [v.index for v in doomed]
        bmesh.ops.delete(bm, geom=doomed, context="VERTS")
        a, b = keep.verts[0], keep.verts[1]
        fresh = bm.verts.new((a.co + b.co) * 0.5 + (keep.normal * 0.1))
        bm.faces.new((a, b, fresh))
        return doomed_ids
    doomed = edit_mesh(obj, change)
    faces_after = len(obj.data.polygons)
    # A deleted vertex leaves the buffer only when no other object of the buffer holds it.
    removed = [i for i in doomed if not siblings]
    exported, warnings = exporter.export_collection(collection)
    remove_collection(collection)

    result = validate_structure(exported, problems)
    expected_count = n - len(removed) + 1
    if result.extension["nodes"][node]["vertex_count"] != expected_count:
        problems.append("vertex buffer %d has %d vertices, expected %d" % (node, result.extension["nodes"][node]["vertex_count"], expected_count))
    own = {buffer.position.accessor} | {e.accessor for e in buffer.elements} | {a for _, a in buffer.targets}
    own |= {l.accessor for l in scenegraph.index_lists(source.extension, source.json) if l.vertex_buffer == node}
    json_diffs, accessor_diffs = compare(original, exported)
    for index, label, _, _ in accessor_diffs:
        if index not in own:
            problems.append("an accessor of another vertex buffer changed: %d %s" % (index, label))
    # Every vertex that stayed keeps every value, in its original order, ahead of the new vertex.
    survivors = [i for i in range(n) if i not in removed]
    result_buffer = scenegraph.vertex_buffers(result.extension)[node]
    for before, after in zip([buffer.position] + buffer.elements, [result_buffer.position] + result_buffer.elements):
        if result.accessor_array(after.accessor)[:len(survivors)].tobytes() != source.accessor_array(before.accessor)[survivors].tobytes():
            problems.append("the vertices that stayed lost values of %s" % before.name)

    collection = reimport_and_reexport(exported, out_dir, "edit_topology.glb", problems)
    again = next(o for o in mesh_objects(collection) if o.name.startswith(name))
    aside = len(importer.aside_triangles(again))
    if len(again.data.polygons) + aside < faces_after:
        problems.append("the reimported object has %d faces (and %d kept aside), the edited one had %d" % (len(again.data.polygons), aside, faces_after))
    remove_collection(collection)
    return {"test": "delete faces and vertices, add a vertex and a face", "file": os.path.basename(path), "object": name, "shared_buffer": bool(siblings),
            "vertex_count": [n, expected_count], "json_differences": json_diffs, "accessor_differences": accessor_diffs, "warnings": warnings, "problems": problems}


EDIT_CANDIDATES = 25  # files an edit test tries before giving up on finding an editable object


def edit_tests(files, out_dir, log):
    """Runs each edit test on the first small file with the features it needs and an object it can edit."""
    def candidates(want, avoid, limit):
        for kind in ("model", "accessorymodel"):
            for size, path in files[kind]:
                if 20_000 <= size <= limit:
                    found = features(path)
                    if want <= found and not (set(avoid) & found):
                        yield path

    plans = [
        ("move vertices", lambda path: move_test(path, out_dir, False), set(), ["blend shapes", "no meshes"], 400_000),
        ("move vertices with shape keys", lambda path: move_test(path, out_dir, True), {"blend shapes"}, ["no meshes"], 2_000_000),
        ("delete and add, unshared buffer", lambda path: topology_test(path, out_dir), set(), ["blend shapes", "no meshes", "shared vertex buffer"], 400_000),
        ("delete and add, shared buffer", lambda path: topology_test(path, out_dir), {"shared vertex buffer"}, ["blend shapes", "no meshes"], 400_000),
    ]
    results = []
    for title, test, want, avoid, limit in plans:
        result, skipped = None, 0
        try:
            for path in candidates(want, avoid, limit):
                result = test(path)
                if result is not None:
                    break
                skipped += 1
                if skipped >= EDIT_CANDIDATES:
                    break
            if result is None:
                result = {"test": title, "problems": ["no file of the install has an object this test can edit"]}
        except Exception:
            result = {"test": title, "problems": [traceback.format_exc()]}
        result["files_skipped"] = skipped
        results.append(result)
        log("%s: %s %s" % (result["test"], result.get("file", ""), "passed" if not result["problems"] else "FAILED " + "; ".join(result["problems"])))
    return results


# The report.

def summarise(results, edits):
    lines = ["Blender %s, Python %s" % (bpy.app.version_string, sys.version.split()[0])]
    if results:
        identical = sum(1 for r in results if r.get("identical"))
        errors = [r for r in results if "error" in r]
        lines.append("Round trip: %d files (%d models, %d accessories), %d identical bytes, %d different, %d errors" % (
            len(results), sum(r["kind"] == "model" for r in results), sum(r["kind"] == "accessorymodel" for r in results), identical, len(results) - identical - len(errors), len(errors)))
        done = [r for r in results if "error" not in r]
        lines.append("Sizes %d to %d bytes; %d objects, %d faces, %d triangles kept aside (double sided pairs), %d degenerate triangles dropped" % (
            min(r["size"] for r in results), max(r["size"] for r in results), sum(r["objects"] for r in done), sum(r["faces"] for r in done), sum(r["kept_aside"] for r in done), sum(r["degenerate"] for r in done)))
        lines.append("Objects whose faces and kept aside triangles are not their index list's triangles: %d" % sum(r["face_mismatches"] for r in done))
        picked = {}
        for r in results:
            picked[r["picked_for"]] = picked.get(r["picked_for"], 0) + 1
        lines.append("Picked for: " + ", ".join("%s %d" % item for item in sorted(picked.items())))
        lines.append("Time: %.1f s import and export" % sum(r.get("seconds", 0) for r in results))
        for r in results:
            if "error" in r:
                lines.append("ERROR %s\n%s" % (r["file"], r["error"]))
            elif not r["identical"]:
                lines.append("DIFFERENT %s" % r["file"])
                if r["face_mismatches"]:
                    lines.append("  %d objects' faces are not their index list's triangles" % r["face_mismatches"])
                lines += ["  json " + d for d in r["json_differences"]]
                lines += ["  accessor %d (%s): %d bytes, now %d" % d for d in r["accessor_differences"]]
            if r.get("warnings"):
                lines += ["  warning %s: %s" % (r["file"], w) for w in r["warnings"]]
    for e in edits:
        lines.append("Edit test, %s: %s on %s, %s" % (e["test"], e.get("file", "?"), e.get("object", "?"), "passed" if not e["problems"] else "FAILED"))
        for key in ("moved", "vertex_count", "shared_buffer", "target_values_changed", "files_skipped"):
            if key in e:
                lines.append("  %s: %s" % (key, e[key]))
        lines += ["  json " + d for d in e.get("json_differences", [])]
        lines += ["  accessor %d (%s): %d bytes, now %d" % tuple(d) for d in e.get("accessor_differences", [])]
        lines += ["  warning " + w for w in e.get("warnings", [])]
        lines += ["  PROBLEM " + p for p in e["problems"]]
    return "\n".join(lines)


def main():
    args = parse_args()
    os.makedirs(args.out, exist_ok=True)
    log_file = open(os.path.join(args.out, "log.txt"), "w", encoding="utf-8")

    def log(text):
        print(text)
        log_file.write(text + "\n")
        log_file.flush()

    bpy.ops.wm.read_factory_settings(use_empty=True)
    files = list_files(args.content)
    results = []
    if not args.only_edits:
        sample = pick_sample(files, args.count, args.seed)
        log("sample: %d files" % len(sample))
        results = round_trip(sample, args.out, log)
    edits = edit_tests(files, args.out, log)
    report = summarise(results, edits)
    with open(os.path.join(args.out, "report.txt"), "w", encoding="utf-8") as f:
        f.write(report + "\n")
    with open(os.path.join(args.out, "report.json"), "w", encoding="utf-8") as f:
        json.dump({"round_trip": results, "edits": edits}, f, indent=1, default=str)
    log(report)
    failed = any("error" in r or not r.get("identical") for r in results) or any(e["problems"] for e in edits)
    log_file.close()
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
