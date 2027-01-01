#pragma once

// An author's meshes as the pieces a model of the game's is drawn in (docs/native_fabric_models.md, 4): one for each material,
// where the skin binds them, held by the joints of the rig. And what is measured on them: the size of the whole as a clip has
// it stand, and the parts of it a joint holds.

#include <array>
#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <vector>

#include "assets/authored/authored_rig.h"
#include "assets/authored/authored_shape.h"

namespace detip::native::assets::authored {

struct Vertex {
  Vec3 place;   // in the game's units, where it is bound
  Vec3 normal;
  std::array<float, 2> uv{};
  std::array<uint16_t, kInfluences> joints{};  // the rig's, the one that holds it most first
  std::array<float, kInfluences> weights{};    // one in all
  std::vector<Vec3> shapes = {};               // how far each of the model's blend shapes moves it; empty when none does
};

// One of a model's switches as something of it asks for it. All are off on a model that nothing is said of.
struct ModelSwitch {
  uint32_t id = 0;
  uint32_t on = 0;

  bool operator==(const ModelSwitch&) const = default;
};

struct Piece {
  uint32_t material = kNone;  // the file's
  std::vector<Vertex> vertices = {};
  std::vector<uint16_t> triangles = {};
  std::vector<ModelSwitch> shownWhen = {};  // it is there when each of them is as it says

  // Whether it is part of the model as it is by itself.
  bool Plain() const;
};

inline constexpr size_t kMostVertices = 65535;  // of a piece: its triangles are of 16 bit numbers
inline constexpr size_t kMostJoints = 80;       // that hold one piece

// The most switches one thing can ask for.
inline constexpr size_t kMostSwitches = 4;

struct PieceSettings {
  ShapePlan shapes = {};
  std::vector<std::vector<ModelSwitch>> shownWhen = {};  // by node, for the meshes on them; empty for a file whose meshes are always there
};

// False with *why for meshes the game cannot have.
bool TakePieces(const GltfFile& file, const Rig& rig, const PieceSettings& settings, std::vector<Piece>& out, std::vector<std::string>& notes, std::string* why);

// Puts the pieces that are not part of the plain model behind those that are, and says how many those are.
size_t PlainFirst(std::vector<Piece>& pieces);
// The pieces of the plain model, of a list that is in that order.
std::span<const Piece> PlainOf(std::span<const Piece> pieces);

// Moves the triangles that belong to a part of a material to pieces of the material `to`, which come last.
using Triangle = std::array<const Vertex*, 3>;
void SplitPieces(std::vector<Piece>& pieces, uint32_t from, uint32_t to, const std::function<bool(const Triangle& corners)>& belongs);

// The piece in as many as it has parts that do not touch each other.
std::vector<Piece> PartsOf(const Piece& piece);

// Whether it has an inside: along every edge another triangle goes on, so that only its front can be seen.
bool IsClosed(const Piece& piece);

struct Box {
  Vec3 low = {1e30, 1e30, 1e30};
  Vec3 high = {-1e30, -1e30, -1e30};

  bool Empty() const { return low.x > high.x; }
  void Add(const Vec3& point);
  Vec3 Middle() const { return (low + high) * 0.5; }
  Vec3 Size() const { return high - low; }
};

// Where a vertex is in a pose (Rig::PoseOf, SampledClip::PoseAt).
Vec3 PosedPlace(const Vertex& vertex, std::span<const Transform> pose);

// The box of the vertices whose first joint is one of those asked for, where they are bound.
Box BoxOf(std::span<const Piece> pieces, const std::function<bool(uint32_t joint)>& holds);

}  // namespace detip::native::assets::authored
