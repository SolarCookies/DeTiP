"""Reading and writing the installer's glb files without Blender.

The installer (install/gltf.cpp) writes a glb as one json chunk and one binary chunk. The json is nlohmann's
compact dump: keys sorted, no spaces, every float printed from a 32 bit float widened to double. The binary chunk holds
every buffer view in index order, each starting on a 4 byte boundary, zero padded at the end.

To write a file back bit for bit, the json is parsed with every float keeping the text it was read from, and written
back in nlohmann's style. Floats the exporter computes (new min and max bounds) are printed the way nlohmann prints them.
"""

import json
import struct

import numpy as np

GLB_MAGIC = 0x46546C67
GLB_VERSION = 2
CHUNK_JSON = 0x4E4F534A
CHUNK_BIN = 0x004E4942

EXTENSION = "DETIP_scenegraph"

COMPONENT_DTYPES = {5120: np.int8, 5121: np.uint8, 5122: np.int16, 5123: np.uint16, 5125: np.uint32, 5126: np.float32}
TYPE_COMPONENTS = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT2": 4, "MAT3": 9, "MAT4": 16}


class GlbError(Exception):
    pass


class JsonFloat(float):
    """A float read from json that remembers its exact source text, so an untouched value is written as it was read."""

    def __new__(cls, text):
        value = super().__new__(cls, text)
        value.text = text
        return value


def load_json(text):
    return json.loads(text, parse_float=JsonFloat)


def format_float(value):
    """A double in nlohmann::json's layout: decimal notation for decimal exponents from -4 to 15 with ".0" after whole
    numbers, otherwise d.ddde+XX with at least two exponent digits; NaN and infinity as null. The digits are Python's
    shortest round trip ones. nlohmann's grisu2 now and then prints a 17 digit form of the same double instead (96 of
    649,407 floats in a sample), so a freshly computed bound can differ in its text, never in its value. Floats read
    from a file keep their own text and are not affected."""
    if value != value or value in (float("inf"), float("-inf")):
        return "null"
    if value == 0.0:
        return "-0.0" if str(value).startswith("-") else "0.0"
    # Python's repr gives the shortest digits that read back; split them into digits * 10^e as nlohmann's grisu2 does.
    sign = "-" if value < 0 else ""
    mantissa, _, exponent = repr(abs(value)).partition("e")
    whole, _, fraction = mantissa.partition(".")
    digits = (whole + fraction).lstrip("0")
    stripped = digits.rstrip("0")
    e = (int(exponent) if exponent else 0) - len(fraction) + (len(digits) - len(stripped))
    digits = stripped
    k = len(digits)
    n = k + e
    if k <= n <= 15:
        body = digits + "0" * (n - k) + ".0"
    elif 0 < n <= 15:
        body = digits[:n] + "." + digits[n:]
    elif -4 < n <= 0:
        body = "0." + "0" * (-n) + digits
    else:
        e = n - 1
        body = digits[0] + ("." + digits[1:] if k > 1 else "") + "e" + ("-" if e < 0 else "+") + ("%02d" % abs(e))
    return sign + body


_ESCAPES = {'"': '\\"', "\\": "\\\\", "\b": "\\b", "\f": "\\f", "\n": "\\n", "\r": "\\r", "\t": "\\t"}


def _string(text):
    out = []
    for ch in text:
        if ch in _ESCAPES:
            out.append(_ESCAPES[ch])
        elif ord(ch) < 0x20:
            out.append("\\u%04x" % ord(ch))
        else:
            out.append(ch)
    return '"' + "".join(out) + '"'


def dump_json(value):
    """The compact text nlohmann::json::dump() gives for the same value."""
    parts = []
    _dump(value, parts)
    return "".join(parts)


def _dump(value, parts):
    if value is None:
        parts.append("null")
    elif value is True:
        parts.append("true")
    elif value is False:
        parts.append("false")
    elif isinstance(value, JsonFloat):
        parts.append(value.text)
    elif isinstance(value, float):
        parts.append(format_float(value))
    elif isinstance(value, int):
        parts.append(str(value))
    elif isinstance(value, str):
        parts.append(_string(value))
    elif isinstance(value, dict):
        parts.append("{")
        for i, key in enumerate(sorted(value)):
            if i:
                parts.append(",")
            parts.append(_string(key))
            parts.append(":")
            _dump(value[key], parts)
        parts.append("}")
    elif isinstance(value, (list, tuple)):
        parts.append("[")
        for i, item in enumerate(value):
            if i:
                parts.append(",")
            _dump(item, parts)
        parts.append("]")
    else:
        raise TypeError("cannot write %r to json" % type(value))


def read_glb(data):
    """The json text and the binary chunk (empty when there is none) of a glb file's bytes."""
    if len(data) < 20:
        raise GlbError("too short for a glb")
    magic, version, total = struct.unpack_from("<III", data, 0)
    if magic != GLB_MAGIC or version != GLB_VERSION:
        raise GlbError("not a glTF 2.0 binary file")
    json_length, json_type = struct.unpack_from("<II", data, 12)
    if json_type != CHUNK_JSON:
        raise GlbError("the first chunk is not json")
    text = bytes(data[20:20 + json_length]).decode("utf-8")
    binary = b""
    at = 20 + json_length
    if at + 8 <= min(total, len(data)):
        bin_length, bin_type = struct.unpack_from("<II", data, at)
        if bin_type == CHUNK_BIN:
            binary = bytes(data[at + 8:at + 8 + bin_length])
    return text, binary


def write_glb(gltf, binary):
    """A glb file's bytes from the glTF json (a dict) and its binary chunk, laid out as GlbWriter::Finish does."""
    text = dump_json(gltf).encode("utf-8")
    text += b" " * (-len(text) % 4)
    binary = binary + b"\0" * (-len(binary) % 4)
    total = 12 + 8 + len(text) + (8 + len(binary) if binary else 0)
    out = bytearray(struct.pack("<III", GLB_MAGIC, GLB_VERSION, total))
    out += struct.pack("<II", len(text), CHUNK_JSON) + text
    if binary:
        out += struct.pack("<II", len(binary), CHUNK_BIN) + binary
    return bytes(out)


class Gltf:
    """A parsed glb: the json (floats keeping their text) and each buffer view's bytes, the unit the exporter replaces."""

    def __init__(self, json_text, binary):
        self.json = load_json(json_text)
        self.views = []
        for view in self.json.get("bufferViews", []):
            start = view.get("byteOffset", 0)
            self.views.append(binary[start:start + view["byteLength"]])

    @property
    def extension(self):
        return self.json.get("extensions", {}).get(EXTENSION)

    def accessor(self, index):
        return self.json["accessors"][index]

    def accessor_array(self, index):
        """An accessor's values as a numpy array of (count, components), tightly packed views only (the installer writes
        no strides)."""
        accessor = self.accessor(index)
        dtype = COMPONENT_DTYPES[accessor["componentType"]]
        components = TYPE_COMPONENTS[accessor["type"]]
        view = self.views[accessor["bufferView"]]
        if self.json["bufferViews"][accessor["bufferView"]].get("byteStride"):
            raise GlbError("accessor %d uses a strided view, which this add-on does not read" % index)
        values = np.frombuffer(view, dtype, accessor["count"] * components, accessor.get("byteOffset", 0))
        return values.reshape(accessor["count"], components)

    def set_accessor_data(self, index, values, bounds):
        """Replaces an accessor's data with `values` in its own component type, rewriting its view. The view must belong
        to this accessor alone, as the installer writes them. Count and, when `bounds`, min and max follow the data; json
        fields only change when their value does."""
        accessor = self.accessor(index)
        dtype = COMPONENT_DTYPES[accessor["componentType"]]
        values = np.ascontiguousarray(values, dtype)
        data = values.tobytes()
        if data == self.views[accessor["bufferView"]] and accessor["count"] == len(values):
            return False
        self.views[accessor["bufferView"]] = data
        accessor.pop("byteOffset", None)
        accessor["count"] = int(len(values))
        if bounds and len(values):
            low, high = float_bounds(values)
            if [float(v) for v in accessor.get("min", [])] != low:
                accessor["min"] = low
            if [float(v) for v in accessor.get("max", [])] != high:
                accessor["max"] = high
        return True

    def to_glb(self):
        """The glb bytes: views laid out in index order on 4 byte boundaries, as the installer does."""
        binary = bytearray()
        for view, data in zip(self.json.get("bufferViews", []), self.views):
            binary += b"\0" * (-len(binary) % 4)
            if view.get("byteOffset", 0) != len(binary):
                view["byteOffset"] = len(binary)
            if view["byteLength"] != len(data):
                view["byteLength"] = len(data)
            binary += data
        binary += b"\0" * (-len(binary) % 4)
        buffers = self.json.get("buffers")
        if buffers and buffers[0].get("byteLength") != len(binary):
            buffers[0]["byteLength"] = len(binary)
        return write_glb(self.json, bytes(binary))


def float_bounds(values):
    """Per component min and max as GlbWriter::Floats computes them: std::min and std::max from FLT_MAX and -FLT_MAX, so
    a NaN never wins; returned as Python floats (the float32 values widened)."""
    values = np.asarray(values, np.float32).reshape(len(values), -1)
    finite_max = np.float32(np.finfo(np.float32).max)
    low = np.where(np.isnan(values), finite_max, values).min(axis=0)
    high = np.where(np.isnan(values), -finite_max, values).max(axis=0)
    return [float(v) for v in low], [float(v) for v in high]
