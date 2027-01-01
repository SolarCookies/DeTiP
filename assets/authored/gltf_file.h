#pragma once

// An ordinary binary glTF 2.0 file (.glb) as an author's own tool writes it, read into plain parts: nodes, meshes, a skin's
// joints, materials with their pictures, and clips (docs/native_fabric_models.md, 2). Nothing here knows the game.
//
// The file is a stranger's, so nothing in it is believed: every index, size and offset is looked at before it is used, numbers
// that are none are refused, and what it can make this read is no more than kMostRead. A file that breaks a rule is refused
// with a line for its author.
//
//   GltfFile file;
//   std::string why;
//   if (!ReadGltf(bytes, file, &why)) ...   // `file` looks into `bytes`, which outlive it

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "assets/authored/authored_math.h"

namespace detip::native::assets::authored {

inline constexpr uint32_t kNone = 0xFFFFFFFF;

struct GltfNode {
  std::string name;
  uint32_t parent = kNone;
  uint32_t mesh = kNone;
  uint32_t skin = kNone;
  // Where it stands in its parent, and the whole of it when it is given as a matrix, which no clip may then move.
  Vec3 translation;
  Quat turn;
  Vec3 scale = {1.0, 1.0, 1.0};
};

inline constexpr size_t kInfluences = 4;

// A part of a mesh with one material. The lists are one entry a vertex; one the file does not have is empty.
struct GltfPart {
  uint32_t material = kNone;
  std::vector<Vec3> positions;
  std::vector<Vec3> normals;
  std::vector<std::array<float, 2>> uvs;
  std::vector<std::array<uint16_t, kInfluences>> joints;  // into the skin's
  std::vector<std::array<float, kInfluences>> weights;
  std::vector<uint32_t> triangles;  // three a triangle, counter clockwise from outside
  std::vector<std::vector<Vec3>> shapes;  // for each of the mesh's shape keys how far it moves each vertex
};

struct GltfMesh {
  std::string name;
  std::vector<std::string> shapes;  // its shape keys, by name
  std::vector<GltfPart> parts;
};

struct GltfSkin {
  std::vector<uint32_t> joints;     // nodes
  std::vector<Transform> toJoint;   // from where the mesh was bound into each joint
};

struct GltfImage {
  std::string name;
  std::span<const uint8_t> bytes;  // a png or a jpeg
};

struct GltfMaterial {
  std::string name;
  uint32_t image = kNone;                         // its colour picture
  std::array<float, 4> colour = {1.0f, 1.0f, 1.0f, 1.0f};
  bool doubleSided = false;
  bool sheer = false;  // it is blended with what is behind it
  bool cut = false;    // it is only there where its alpha is more than `cutoff`
  float cutoff = 0.5f;
};

enum class GltfPath : uint8_t { kTranslation, kTurn, kScale };

// What a clip does to one part of a node's place. A step holds each key until the next.
struct GltfTrack {
  uint32_t node = 0;
  GltfPath path = GltfPath::kTranslation;
  bool step = false;
  std::vector<float> times;               // rising
  std::vector<std::array<float, 4>> keys;  // x, y, z, and w for a turn
};

// How far a clip has a mesh go into its shape keys: for each time a share for every key of the mesh, 1 for all the way.
struct GltfShapeTrack {
  uint32_t mesh = 0;
  bool step = false;
  std::vector<float> times;   // rising
  std::vector<float> shares;  // the mesh's keys of a time, then those of the next
};

struct GltfClip {
  std::string name;
  double start = 0.0;
  double end = 0.0;
  std::vector<GltfTrack> tracks;
  std::vector<GltfShapeTrack> shapes;
};

struct GltfFile {
  std::vector<GltfNode> nodes;  // no node is its own ancestor
  std::vector<GltfMesh> meshes;
  std::vector<GltfSkin> skins;
  std::vector<GltfMaterial> materials;
  std::vector<GltfImage> images;
  std::vector<GltfClip> clips;
  std::vector<std::string> notes;  // what it has that is left out, a line each
};

// The most this reads out of one file, whatever the file says of itself.
inline constexpr size_t kMostRead = size_t{512} << 20;
inline constexpr size_t kMostNodes = 4096;

// False with *why for a file that is none, is broken, or needs what this cannot read.
bool ReadGltf(std::span<const uint8_t> bytes, GltfFile& out, std::string* why);

}  // namespace detip::native::assets::authored
