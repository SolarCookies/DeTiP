"""What the DETIP_scenegraph extension says about a model's geometry, read without Blender.

A vertex buffer node owns the vertices: POSITION (three floats, also the glTF attribute), every other element the
techniques fetch as its own float accessor, and the blend shape targets as float3 delta accessors. A geometry or fur
geometry node draws from the vertex buffer before it in the walk with one index list ("indices") or up to eight LOD
lists ("lods"). Several geometry nodes can share a vertex buffer. The add-on makes one Blender object per index list,
each holding all of its vertex buffer's vertices so that a Blender vertex index is the buffer's vertex index.
"""

from dataclasses import dataclass, field

import numpy as np

SINGLE_LIST = -1  # IndexList.slot of a geometry node's "indices" list; LOD lists use their position in "lods"


@dataclass
class Element:
    name: str          # the extension's attribute name: "POSITION", "_NORMAL0", "_TEXCOORD1_AT5" ...
    accessor: int
    components: int


@dataclass
class VertexBuffer:
    node: int
    vertex_count: int
    position: Element
    elements: list     # every element but POSITION, in the extension's order
    targets: list      # (name, accessor) of each blend shape target, in stream order


@dataclass
class IndexList:
    geometry: int      # the geometry node
    slot: int          # SINGLE_LIST or the position in the node's "lods"
    level: int         # the LOD level (0 for a single list)
    accessor: int
    strip: bool
    vertex_buffer: int
    mesh: int = None   # the glTF mesh drawing this list, when there is one
    users: list = field(default_factory=list)


def vertex_buffers(extension):
    """The vertex buffer nodes with a POSITION element, by node index."""
    found = {}
    for index, node in enumerate(extension.get("nodes", [])):
        if node.get("type") != "vertex_buffer":
            continue
        position, others = None, []
        for e in node.get("elements", []):
            element = Element(e["attribute"], e["accessor"], e["components"])
            if element.name == "POSITION":
                position = element
            else:
                others.append(element)
        if position is None:
            continue
        targets = [(t["name"], t["accessor"]) for t in node.get("targets", [])]
        found[index] = VertexBuffer(index, node["vertex_count"], position, others, targets)
    return found


def index_lists(extension, gltf_json):
    """Every index list of a geometry or fur geometry node, in node order. Strips only come from a single list (the
    installer writes LOD lists as triangle lists)."""
    meshes = gltf_json.get("meshes", [])
    lists = []
    for index, node in enumerate(extension.get("nodes", [])):
        if node.get("type") not in ("geometry", "fur_geometry") or "vertex_buffer" not in node:
            continue
        mesh = node.get("mesh")
        mesh_indices = None
        if mesh is not None and mesh < len(meshes) and meshes[mesh].get("primitives"):
            mesh_indices = meshes[mesh]["primitives"][0].get("indices")
        candidates = []
        if "indices" in node:
            candidates.append((SINGLE_LIST, 0, node["indices"], node.get("primitive") == "strip"))
        for slot, lod in enumerate(node.get("lods", [])):
            candidates.append((slot, lod["level"], lod["accessor"], False))
        for slot, level, accessor, strip in candidates:
            lists.append(IndexList(index, slot, level, accessor, strip, node["vertex_buffer"], mesh if accessor == mesh_indices else None))
    return lists


def triangles(indices, strip):
    """The (T, 3) triangles an index list draws: list triplets, or a strip's triangles with every odd one flipped back
    to the strip's winding (glTF's rule)."""
    indices = np.asarray(indices, np.int64).ravel()
    if not strip:
        usable = len(indices) - len(indices) % 3
        return indices[:usable].reshape(-1, 3)
    if len(indices) < 3:
        return np.zeros((0, 3), np.int64)
    a, b, c = indices[:-2], indices[1:-1], indices[2:]
    odd = (np.arange(len(a)) % 2) == 1
    return np.stack([a, np.where(odd, c, b), np.where(odd, b, c)], axis=1)


def split_triangles(tris, vertex_count):
    """Splits triangles into the ones Blender holds as faces and the ones it cannot hold. Degenerate triangles (a
    repeated vertex) draw nothing and are dropped. A second triangle over the same three vertices (a double sided
    pair) or one reaching past the vertex count is kept aside, so a rewritten index list still has it. Returns
    (faces, kept_aside, dropped_count)."""
    if len(tris) == 0:
        return tris.reshape(0, 3), tris.reshape(0, 3), 0
    degenerate = (tris[:, 0] == tris[:, 1]) | (tris[:, 1] == tris[:, 2]) | (tris[:, 0] == tris[:, 2])
    out_of_range = (tris >= vertex_count).any(axis=1) | (tris < 0).any(axis=1)
    usable = ~degenerate & ~out_of_range
    first = np.zeros(len(tris), bool)
    candidates = np.nonzero(usable)[0]
    if len(candidates):
        _, first_of_set = np.unique(np.sort(tris[candidates], axis=1), axis=0, return_index=True)
        first[candidates[first_of_set]] = True
    faces = tris[first]
    aside = tris[(usable & ~first) | (out_of_range & ~degenerate)]
    return faces, aside, int(degenerate.sum())
