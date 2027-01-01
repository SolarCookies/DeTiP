"""File > Export > DeTiP model glb: writes an imported collection back to a glb.

The export starts from the original glb the collection keeps ("_detip_gltf" and "_detip_bin") and replaces only the
accessors whose values changed in Blender, so an untouched model is written back byte for byte.

Per vertex buffer, every object drawing from it is read. Each Blender vertex carries the buffer index it came from (the
"detip_vertex" attribute, one based so that 0 marks a vertex Blender made), so edits are followed through added,
removed and reordered vertices:

* A vertex whose position, attribute or shape key value differs from the original takes the new value, in the
  accessor's own format (32 bit floats). When two objects of one buffer move the same vertex differently, the first
  object (by index list order) wins and the export reports a conflict.
* A vertex without a valid id, or a second vertex with the same id in one object, is new and is appended to the buffer.
* An original vertex that no object holds any more is removed from the buffer and every index list is renumbered.
* An object whose faces are untouched keeps its index list as it was (strip or list, renumbered when vertices were
  removed). An object whose faces changed gets a triangle list from its faces, plus the triangles Blender could not
  hold that are still valid (see scenegraph.split_triangles).

Counts follow: accessor counts, min and max where the accessor has them, the vertex buffer node's vertex count and
stream sizes, geometry nodes' index count, primitive count and user vertex count, LOD counts, and the glTF primitive's
mode when a strip became a list. Object transforms are not exported; the mesh data is.
"""

import json

import bpy
import numpy as np

from . import glb
from . import importer
from . import scenegraph


class ExportError(Exception):
    pass


def bits(values):
    return np.ascontiguousarray(values, np.float32).view(np.uint32)


def rows_differ(a, b):
    return (bits(a) != bits(b)).reshape(len(a), -1).any(axis=1)


class Channel:
    """One per vertex value of a vertex buffer (positions, an element or a target's deltas): the original values, the
    edits taken from the objects and the values of new vertices."""

    def __init__(self, original):
        self.original = np.ascontiguousarray(original, np.float32).reshape(len(original), -1)
        self.values = self.original.copy()
        self.edited = np.zeros(len(original), bool)
        self.added = []
        self.conflicts = 0

    def take(self, ids, current, changed):
        """Takes `current` (one row per id) where `changed`; the first object to edit a vertex keeps it."""
        rows = np.nonzero(changed)[0]
        if not len(rows):
            return
        target = ids[rows]
        already = self.edited[target]
        self.conflicts += int((already & rows_differ(self.values[target], current[rows])).sum())
        fresh = rows[~already]
        self.values[ids[fresh]] = current[fresh]
        self.edited[ids[fresh]] = True

    def add(self, rows):
        if len(rows):
            self.added.append(np.ascontiguousarray(rows, np.float32).reshape(len(rows), -1))

    def result(self, keep):
        return np.concatenate([self.values[keep]] + self.added) if self.added else self.values[keep]


def read_vector(collection, key, count, width):
    values = np.empty(count * width, np.float32)
    collection.foreach_get(key, values)
    return values.reshape(count, width)


class ObjectState:
    """What the exporter reads from one object: its vertices, the buffer vertex each one is, its faces."""

    def __init__(self, obj, index_list, vertex_count):
        if obj.mode == "EDIT":
            obj.update_from_editmode()
        self.obj = obj
        self.list = index_list
        self.mesh = mesh = obj.data
        self.count = len(mesh.vertices)
        self.positions = read_vector(mesh.vertices, "co", self.count, 3)
        ids = mesh.attributes.get(importer.VERTEX_ID)
        if ids is not None and ids.domain == "POINT" and ids.data_type == "INT":
            self.ids = np.empty(self.count, np.int32)
            ids.data.foreach_get("value", self.ids)
            self.ids -= 1
        else:
            self.ids = np.arange(self.count, dtype=np.int32) if self.count == vertex_count else np.full(self.count, -1, np.int32)
        # The first vertex holding each valid id is that buffer vertex; later copies (an extrude copies the id) are new.
        self.claimed = np.zeros(self.count, bool)
        valid = np.nonzero((self.ids >= 0) & (self.ids < vertex_count))[0]
        if len(valid):
            _, first = np.unique(self.ids[valid], return_index=True)
            self.claimed[valid[first]] = True
        self.claimed_ids = self.ids[self.claimed].astype(np.int64)
        self.new_rows = np.nonzero(~self.claimed)[0]
        self.vertex_count = vertex_count

    def topology_untouched(self):
        if self.count < self.vertex_count or not np.array_equal(self.ids[:self.vertex_count], np.arange(self.vertex_count)):
            return False
        return self.obj.get("detip_faces") == importer.faces_hash(self.mesh)

    def attribute(self, name, components):
        attribute = self.mesh.attributes.get(name)
        data_type = importer.ATTRIBUTE_TYPES[components]
        if attribute is None or attribute.domain != "POINT" or attribute.data_type != data_type:
            return None
        return read_vector(attribute.data, importer.ATTRIBUTE_KEYS[data_type], self.count, components)

    def shape_key(self, position):
        names = json.loads(self.obj.get("detip_shape_keys", "[]"))
        keys = self.mesh.shape_keys
        if keys is None or position >= len(names) or names[position] not in keys.key_blocks:
            return None
        return read_vector(keys.key_blocks[names[position]].data, "co", self.count, 3)

    def triangles(self):
        self.mesh.calc_loop_triangles()
        tris = np.empty(len(self.mesh.loop_triangles) * 3, np.int32)
        self.mesh.loop_triangles.foreach_get("vertices", tris)
        return tris.reshape(-1, 3)


def set_if_changed(container, key, value):
    if container.get(key) != value:
        container[key] = value


class BufferExport:
    """Writes one vertex buffer and the index lists drawing from it."""

    def __init__(self, gltf, buffer, lists, objects, warnings):
        self.gltf = gltf
        self.buffer = buffer
        self.lists = lists              # every index list of this buffer
        self.objects = objects          # IndexList key to Blender object, for the lists that have one
        self.warnings = warnings
        self.count = buffer.vertex_count

    def run(self):
        gltf, buffer, n = self.gltf, self.buffer, self.count
        position = Channel(gltf.accessor_array(buffer.position.accessor))
        elements = [Channel(gltf.accessor_array(e.accessor)) for e in buffer.elements]
        targets = [Channel(gltf.accessor_array(accessor)) for _, accessor in buffer.targets]

        states = []
        present = np.zeros(n, bool)
        added = 0
        for index_list in self.lists:
            obj = self.objects.get((index_list.geometry, index_list.slot))
            if obj is None:
                # A list without an object keeps every vertex it draws.
                used = gltf.accessor_array(index_list.accessor).ravel().astype(np.int64)
                present[used[used < n]] = True
                continue
            state = ObjectState(obj, index_list, n)
            states.append(state)
            present[state.claimed_ids] = True
            ids, claimed, new = state.claimed_ids, state.claimed, state.new_rows

            position.take(ids, state.positions[claimed], rows_differ(state.positions[claimed], position.original[ids]))
            position.add(state.positions[new])
            for element, channel in zip(buffer.elements, elements):
                values = state.attribute(element.name, element.components)
                if values is None:
                    self.warnings.append("%s: attribute %s is missing or changed type; its original values are kept" % (obj.name, element.name))
                    channel.add(np.zeros((len(new), element.components), np.float32))
                    continue
                channel.take(ids, values[claimed], rows_differ(values[claimed], channel.original[ids]))
                channel.add(values[new])
            for k, channel in enumerate(targets):
                moved = state.shape_key(k)
                if moved is None:
                    channel.add(np.zeros((len(new), 3), np.float32))
                    continue
                deltas = moved - state.positions
                channel.take(ids, deltas[claimed], self.delta_changed(state.positions[claimed], moved[claimed], position.original[ids], channel.original[ids]))
                channel.add(deltas[new])
            state.first_new = added
            added += len(new)

        if not states:
            return
        kept = int(present.sum())
        total = kept + added
        old_to_new = np.full(n, -1, np.int64)
        old_to_new[present] = np.arange(kept)
        for channel in [position] + elements + targets:
            if channel.conflicts:
                self.warnings.append("vertex buffer node %d: %d vertices were edited differently in two objects; the first object's values are used" % (buffer.node, channel.conflicts))

        self.write_indices(states, old_to_new, kept, total)
        self.write_accessor(buffer.position.accessor, position.result(present))
        for element, channel in zip(buffer.elements, elements):
            self.write_accessor(element.accessor, channel.result(present))
        for (_, accessor), channel in zip(buffer.targets, targets):
            self.write_accessor(accessor, channel.result(present))
        if total != n:
            self.update_counts(n, total)

    @staticmethod
    def delta_changed(basis, key, original_basis, original_delta):
        """Whether a shape key's delta was edited. It was not when the key is still where the import put it relative to
        the basis: basis + delta, or, after the basis moved in edit mode, the imported key plus the basis offset (how
        Blender carries a basis edit onto the other keys). Keeping the original delta then avoids float rounding."""
        imported_key = original_basis + original_delta
        follows_basis = ~rows_differ(key, basis + original_delta)
        carried = ~rows_differ(key, imported_key + (basis - original_basis))
        return ~(follows_basis | carried)

    def write_accessor(self, accessor, values):
        self.gltf.set_accessor_data(accessor, values, "min" in self.gltf.accessor(accessor))

    def write_indices(self, states, old_to_new, kept, total):
        by_list = {(s.list.geometry, s.list.slot): s for s in states}
        for index_list in self.lists:
            original = self.gltf.accessor_array(index_list.accessor).ravel().astype(np.int64)
            state = by_list.get((index_list.geometry, index_list.slot))
            if state is None or state.topology_untouched():
                inside = original < self.count
                indices = np.where(inside, old_to_new[np.minimum(original, self.count - 1)], original)
                self.store_indices(index_list, indices, total, rewritten=False)
                continue
            vertex_map = np.empty(state.count, np.int64)
            vertex_map[state.claimed] = old_to_new[state.claimed_ids]
            vertex_map[state.new_rows] = kept + state.first_new + np.arange(len(state.new_rows))
            tris = vertex_map[state.triangles()]
            aside = importer.aside_triangles(state.obj).astype(np.int64)
            if len(aside):
                usable = (aside < self.count).all(axis=1)
                aside = aside[usable]
                usable = (old_to_new[aside] >= 0).all(axis=1)
                tris = np.concatenate([tris, old_to_new[aside[usable]]])
            if not len(tris):
                raise ExportError("%s has no faces left; an empty index list cannot be written (delete the geometry node instead, which this version does not support)" % state.obj.name)
            self.store_indices(index_list, tris.ravel(), total, rewritten=True)

    def store_indices(self, index_list, indices, total, rewritten):
        accessor = self.gltf.accessor(index_list.accessor)
        dtype = glb.COMPONENT_DTYPES[accessor["componentType"]]
        if total > np.iinfo(dtype).max + 1:
            raise ExportError("vertex buffer node %d would have %d vertices, more than %s indices can reach" % (self.buffer.node, total, np.dtype(dtype).name))
        if not self.gltf.set_accessor_data(index_list.accessor, indices.astype(dtype), False) and not rewritten:
            return
        node = self.gltf.extension["nodes"][index_list.geometry]
        count = len(indices)
        if index_list.slot == scenegraph.SINGLE_LIST:
            set_if_changed(node, "index_count", count)
            if rewritten:
                set_if_changed(node, "primitive", "list")
                set_if_changed(node, "primitives", count // 3)
        else:
            if count > 0xFFFF:
                raise ExportError("geometry node %d LOD %d would have %d indices; a LOD list holds at most 65535" % (index_list.geometry, index_list.level, count))
            lod = node["lods"][index_list.slot]
            set_if_changed(lod, "count", count)
            if lod.get("shadow_trim", 0) > count:
                lod["shadow_trim"] = count
        if rewritten and index_list.mesh is not None:
            for primitive in self.gltf.json["meshes"][index_list.mesh]["primitives"]:
                if primitive.get("indices") == index_list.accessor and primitive.get("mode", 4) != 4:
                    primitive["mode"] = 4

    def update_counts(self, old, new):
        nodes = self.gltf.extension["nodes"]
        node = nodes[self.buffer.node]
        node["vertex_count"] = new
        for stream in node.get("streams", []):
            if stream.get("stride"):
                set_if_changed(stream, "size", new * stream["stride"])
            elif old:
                set_if_changed(stream, "size", stream.get("size", 0) // old * new)
        for geometry in nodes:
            if geometry.get("vertex_buffer") == self.buffer.node and geometry.get("type") in ("geometry", "fur_geometry") and geometry.get("user_vertex_count") == old:
                geometry["user_vertex_count"] = new


def detip_collection(obj):
    """The imported collection holding `obj`, or None."""
    for collection in bpy.data.collections:
        if "_detip_gltf" in collection and obj.name in collection.all_objects:
            return collection
    return None


def export_collection(collection):
    """The glb bytes for an imported collection and a list of warnings."""
    if "_detip_gltf" not in collection:
        raise ExportError("%s was not imported with the DeTiP glb importer" % collection.name)
    gltf = glb.Gltf(collection["_detip_gltf"], bytes(collection.get("_detip_bin", b"")))
    extension = gltf.extension
    warnings = []
    buffers = scenegraph.vertex_buffers(extension)
    lists = scenegraph.index_lists(extension, gltf.json)

    objects = {}
    for obj in sorted(collection.all_objects, key=lambda o: o.name):
        if obj.type != "MESH" or "detip_geometry" not in obj:
            if obj.type == "MESH":
                warnings.append("%s was not imported from this glb and is not exported" % obj.name)
            continue
        key = (int(obj["detip_geometry"]), int(obj["detip_list"]))
        if key in objects:
            warnings.append("%s draws the same index list as %s and is not exported" % (obj.name, objects[key].name))
            continue
        objects[key] = obj

    for node, buffer in buffers.items():
        own = [l for l in lists if l.vertex_buffer == node]
        if any((l.geometry, l.slot) in objects for l in own):
            BufferExport(gltf, buffer, own, objects, warnings).run()
    return gltf.to_glb(), warnings


def export_glb(collection, filepath):
    data, warnings = export_collection(collection)
    with open(filepath, "wb") as f:
        f.write(data)
    return warnings
