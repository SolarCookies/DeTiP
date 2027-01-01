"""File > Import > DeTiP model glb: builds Blender objects from an installed model glb.

One collection per file, named after the asset. It keeps the original glb in two hidden custom properties, the whole
glTF json text ("_detip_gltf": accessors and their formats, the DETIP_scenegraph extension with its node tree, LODs,
switches, textures and tables) and the binary chunk ("_detip_bin": every original buffer view). The exporter starts from
those and only replaces what changed in Blender.

Inside the collection an empty named after the asset turns the game's Y up into Blender's Z up; under it is one mesh
object per index list (see scenegraph.py). Mesh data is never converted: positions, attributes and shape keys hold the
glb's float values bit for bit.
"""

import hashlib
import json
import math
import os

import bpy
import numpy as np

from . import glb
from . import scenegraph

ADDON_FORMAT = 1

# Blender attribute types for 1 to 4 float components; every one stores 32 bit floats as given.
ATTRIBUTE_TYPES = {1: "FLOAT", 2: "FLOAT2", 3: "FLOAT_VECTOR", 4: "FLOAT_COLOR"}
ATTRIBUTE_KEYS = {"FLOAT": "value", "FLOAT2": "vector", "FLOAT_VECTOR": "vector", "FLOAT_COLOR": "color"}

# Each Blender vertex's vertex buffer index plus one, how the exporter follows edits. A vertex Blender makes from
# nothing gets 0, so it can never pass for buffer vertex 0.
VERTEX_ID = "detip_vertex"


def faces_hash(mesh):
    """A hash of a mesh's faces (every loop's vertex and every face's size), to tell an untouched topology."""
    loops = np.empty(len(mesh.loops), np.int32)
    mesh.loops.foreach_get("vertex_index", loops)
    sizes = np.empty(len(mesh.polygons), np.int32)
    mesh.polygons.foreach_get("loop_total", sizes)
    return hashlib.sha1(loops.tobytes() + b"|" + sizes.tobytes()).hexdigest()


def aside_triangles(obj):
    """The triangles kept aside on an object (vertex buffer indices, (T, 3)). They are stored as bytes of int32; an int
    array property (an older file or a hand edit) reads too."""
    value = obj.get("_detip_aside", b"")
    if isinstance(value, (bytes, bytearray)):
        flat = np.frombuffer(bytes(value), np.int32)
    else:
        flat = np.asarray(list(value), np.int32)
    return flat[:len(flat) - len(flat) % 3].reshape(-1, 3)


def object_name(index_list, multi_lod):
    name = "geometry %d" % index_list.geometry
    if index_list.slot != scenegraph.SINGLE_LIST and multi_lod:
        name += " lod%d" % index_list.level
    return name


def build_mesh(name, positions, faces):
    mesh = bpy.data.meshes.new(name)
    mesh.vertices.add(len(positions))
    mesh.vertices.foreach_set("co", np.ascontiguousarray(positions, np.float32).ravel())
    if len(faces):
        mesh.loops.add(faces.size)
        mesh.loops.foreach_set("vertex_index", faces.astype(np.int32).ravel())
        mesh.polygons.add(len(faces))
        mesh.polygons.foreach_set("loop_start", np.arange(0, faces.size, 3, dtype=np.int32))
        # Blender 4.0 and later derive each face's size from the starts; older builds need it set, or every face is
        # empty (and Blender 3.0 crashes on the update).
        if not bpy.types.MeshPolygon.bl_rna.properties["loop_total"].is_readonly:
            mesh.polygons.foreach_set("loop_total", np.full(len(faces), 3, np.int32))
    mesh.update(calc_edges=True)
    if len(mesh.polygons) != len(faces) or len(mesh.loops) != faces.size or (len(faces) and not len(mesh.edges)):
        raise glb.GlbError("Blender %s did not build the faces of %s" % (bpy.app.version_string, name))
    return mesh


def add_attribute(mesh, name, values):
    data_type = ATTRIBUTE_TYPES[values.shape[1]]
    attribute = mesh.attributes.new(name, data_type, "POINT")
    attribute.data.foreach_set(ATTRIBUTE_KEYS[data_type], np.ascontiguousarray(values, np.float32).ravel())
    return attribute


def add_shape_keys(obj, positions, gltf, buffer):
    """A Basis and one key per blend shape target, each key at position + delta (float32, as the renderer adds them).
    Returns the key names in target order (Blender renames duplicates)."""
    if not buffer.targets:
        return []
    obj.shape_key_add(name="Basis", from_mix=False)
    names = []
    for target_name, accessor in buffer.targets:
        key = obj.shape_key_add(name=target_name or "target", from_mix=False)
        moved = positions + gltf.accessor_array(accessor).astype(np.float32)
        key.data.foreach_set("co", np.ascontiguousarray(moved, np.float32).ravel())
        names.append(key.name)
    obj.active_shape_key_index = 0  # edit mode edits the Basis, as after any import
    return names


def element_info(gltf, buffer):
    """The accessor format of every element, for reading in the custom properties panel."""
    info = []
    for element in [buffer.position] + buffer.elements:
        accessor = gltf.accessor(element.accessor)
        info.append({"attribute": element.name, "accessor": element.accessor, "componentType": accessor["componentType"], "type": accessor["type"]})
    return json.dumps(info)


def import_glb(filepath, parent=None):
    """Imports one glb; returns its collection. `parent` is the collection it goes under (the scene's by default)."""
    with open(filepath, "rb") as f:
        data = f.read()
    json_text, binary = glb.read_glb(data)
    gltf = glb.Gltf(json_text, binary)
    extension = gltf.extension
    if extension is None:
        raise glb.GlbError("%s has no %s extension, so it is not an installed DeTiP model" % (os.path.basename(filepath), glb.EXTENSION))
    asset = extension.get("asset") or os.path.splitext(os.path.basename(filepath))[0]

    collection = bpy.data.collections.new(asset)
    (parent or bpy.context.scene.collection).children.link(collection)
    collection["_detip_gltf"] = json_text
    collection["_detip_bin"] = binary
    collection["detip_format"] = ADDON_FORMAT
    collection["detip_asset"] = asset
    collection["detip_source"] = filepath

    root = bpy.data.objects.new(asset, None)
    root.empty_display_type = "ARROWS"
    root.rotation_euler = (math.pi / 2, 0.0, 0.0)  # the game is Y up
    root["detip_root"] = True
    collection.objects.link(root)

    buffers = scenegraph.vertex_buffers(extension)
    lists = scenegraph.index_lists(extension, gltf.json)
    lists_per_node = {}
    for index_list in lists:
        lists_per_node[index_list.geometry] = lists_per_node.get(index_list.geometry, 0) + 1

    first_of_node = set()
    for index_list in lists:
        buffer = buffers.get(index_list.vertex_buffer)
        if buffer is None:
            continue
        positions = gltf.accessor_array(buffer.position.accessor).astype(np.float32)
        tris = scenegraph.triangles(gltf.accessor_array(index_list.accessor), index_list.strip)
        faces, aside, dropped = scenegraph.split_triangles(tris, len(positions))

        name = object_name(index_list, lists_per_node[index_list.geometry] > 1)
        mesh = build_mesh(name, positions, faces)
        for element in buffer.elements:
            add_attribute(mesh, element.name, gltf.accessor_array(element.accessor).astype(np.float32))
        ids = mesh.attributes.new(VERTEX_ID, "INT", "POINT")
        ids.data.foreach_set("value", np.arange(1, len(positions) + 1, dtype=np.int32))

        obj = bpy.data.objects.new(name, mesh)
        collection.objects.link(obj)
        obj.parent = root
        shape_keys = add_shape_keys(obj, positions, gltf, buffer)

        obj["detip_geometry"] = index_list.geometry
        obj["detip_list"] = index_list.slot
        obj["detip_lod_level"] = index_list.level
        obj["detip_vertex_buffer"] = index_list.vertex_buffer
        obj["detip_index_accessor"] = index_list.accessor
        obj["detip_vertex_count"] = len(positions)
        obj["detip_strip"] = index_list.strip
        obj["detip_faces"] = faces_hash(mesh)
        obj["detip_shape_keys"] = json.dumps(shape_keys)
        obj["detip_elements"] = element_info(gltf, buffer)
        obj["detip_degenerate_triangles"] = dropped
        obj["_detip_aside"] = aside.astype(np.int32).tobytes()

        # Only the first list of a node shows; the others are its lower LODs and would overlap it.
        if index_list.geometry in first_of_node and obj.name in bpy.context.view_layer.objects:
            obj.hide_set(True)
        first_of_node.add(index_list.geometry)
    return collection
