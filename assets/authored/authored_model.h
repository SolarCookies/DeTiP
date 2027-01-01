#pragma once

// An author's model as a model of the game's (docs/native_fabric_models.md, 4): the pieces with their looks, and beside them
// what the game asks of every model: its size, the spheres it is touched and clicked by, the places things are put on it, and
// which of its joints is its head.

#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "assets/authored/authored_look.h"
#include "assets/authored/authored_mesh.h"
#include "assets/authored/authored_plot.h"
#include "assets/authored/authored_rig.h"

namespace detip::native::assets::authored {

// How one of the file's materials looks. Pictures are the game's texture assets by name; one left empty is the look's own.
struct Surface {
  std::string name;            // the material's, for whoever puts another picture on it
  const Look* look = nullptr;
  std::string picture;
  std::string lengths;         // how long the fur is, white the longest
  std::string shadow;          // of a sheer look: where its alpha is more than a half there is a shadow
  double hair = 0.45;          // the longest, in the game's units
  double pattern = 5.0;        // how many times the fur's paper is laid over the picture, each way
  float shade = 0.65f;         // how light the fur is at its root
  float shine = 12.0f;         // how small a highlight is
  bool doubleSided = false;
  std::optional<double> wildCut = {};  // how light its picture is from where on a wild pinata's is white (coat_tones.h), as the look has it when there is none
  uint32_t solid = 0;          // the surfaces it is to what comes up against it (authored_solid.h SolidKind), 0 to go through it
};

// The joints the game looks for by what they are, by the place each has in its list.
struct JointRole {
  std::string_view name;
  uint8_t place;
  std::string_view help;
};
std::span<const JointRole> JointRoles();
const JointRole* FindJointRole(std::string_view name);

struct ModelSettings {
  std::string name;                      // the model asset's
  std::vector<Surface> surfaces;         // of the file's materials, and one last for what has none
  std::map<std::string, uint32_t> roles;  // by JointRole::name, the rig's joints
  Box stands;                            // where all of it is as it stands
  std::vector<std::string> shapes = {};  // the blend shapes the pieces' vertices are moved by (ShapePlan::targets)
  const PlotGround* ground = nullptr;    // for a land: what the garden's plot in it starts as, null for bare soil
};

// The model as an asset's file; empty with *why when its numbers are none. The pieces of the plain model come first
// (PlainFirst): what is measured is measured on those.
std::vector<uint8_t> ModelFile(std::span<const Piece> pieces, const Rig& rig, const ModelSettings& settings, std::string* why);

}  // namespace detip::native::assets::authored
