#include "assets/authored/authored_look.h"
#include "core/byte_text.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <format>
#include <utility>

namespace detip::native::assets::authored {

namespace {

using json = nlohmann::json;

constexpr size_t kJsonAt = 20;  // where a binary glTF's description starts, after two headers
constexpr size_t kJsonSizeAt = 12;
constexpr const char* kSceneGraph = "DETIP_scenegraph";
constexpr const char* kShadowTechnique = "shadowmappingdepthpass";
constexpr uint32_t kPixelShaderInShadow = 1;  // of its node's flags: the shadow is only where the picture's alpha is more than a half

using Use = std::pair<std::string_view, VertexUse>;

constexpr std::array kPlainUses = {
    Use{"POSITION0", VertexUse::kPlace}, Use{"NORMAL0", VertexUse::kNormal}, Use{"TEXCOORD0", VertexUse::kPicture}, Use{"TEXCOORD1", VertexUse::kBones},
    Use{"TEXCOORD2", VertexUse::kWeights}, Use{"TEXCOORD3", VertexUse::kShine}, Use{"COLOR0", VertexUse::kColour},
};
constexpr std::array kFurUses = {
    Use{"POSITION0", VertexUse::kPlace}, Use{"NORMAL0", VertexUse::kNormal}, Use{"TEXCOORD0", VertexUse::kPattern}, Use{"TEXCOORD1", VertexUse::kPicture},
    Use{"TEXCOORD2", VertexUse::kBones}, Use{"TEXCOORD3", VertexUse::kWeights}, Use{"COLOR0", VertexUse::kColour},
};

constexpr std::array kKinds = {
    LookKind{.name = "fur", .help = "The paper fur of a pinata's body", .donor = "aid_model_pinata_actor_animal_badger_default", .vertexShader = "300B961314F88A14", .pixelShader = "69060D6E67031B5B", .fur = true, .coat = true, .uses = kFurUses, .picture = 1, .lengths = 2},
    LookKind{.name = "paper", .help = "A pinata's smooth parts: a beak, a hoof", .donor = "aid_model_pinata_actor_animal_bushbaby_default", .vertexShader = "54C94E1A81FD084A", .pixelShader = "888CD23BD4B0E0E7", .coat = true, .uses = kPlainUses},
    LookKind{.name = "eye", .help = "Glossy, and its colours are always the picture's: an eye, a mouth", .donor = "aid_model_pinata_actor_animal_catnew_default", .vertexShader = "54C94E1A81FD084A", .pixelShader = "523893CD069755FD", .uses = kPlainUses},
    LookKind{.name = "translucent", .help = "What is behind it shows through: an insect's wing", .donor = "aid_model_pinata_actor_animal_firefly_default", .vertexShader = "B02AD91238E2D016", .pixelShader = "2D769DBD38C63DC7", .sheer = true, .shadowVertexShader = "A0B4AB109D463EBC", .shadowPixelShader = "6189A36A7F2369D3", .gloss = 0.35f, .uses = kPlainUses},
    LookKind{.name = "leaves", .help = "Cut out by its picture's alpha and seen from both sides: leaves, grass, a fence", .donor = "aid_model_pinata_actor_animal_firefly_default", .vertexShader = "B02AD91238E2D016", .pixelShader = "523893CD069755FD", .cut = true, .shadowVertexShader = "A0B4AB109D463EBC", .shadowPixelShader = "6189A36A7F2369D3", .uses = kPlainUses},
};

json GraphOf(std::span<const uint8_t> model) {
  uint32_t size = 0;
  if (model.size() >= kJsonAt) {
    std::memcpy(&size, model.data() + kJsonSizeAt, sizeof(size));
  }
  if (model.size() < kJsonAt || size > model.size() - kJsonAt) {
    return {};
  }
  const auto text = model.subspan(kJsonAt, size);
  json file = json::parse(TextOf(text), nullptr, false);
  const json* const extensions = file.is_object() && file.contains("extensions") ? &file["extensions"] : nullptr;
  return extensions != nullptr && extensions->contains(kSceneGraph) ? (*extensions)[kSceneGraph] : json();
}

// The hash of one of a shader node's techniques.
std::string_view HashOf(const json& node, size_t technique) {
  const auto techniques = node.find("techniques");
  if (techniques == node.end() || technique >= techniques->size() || !(*techniques)[technique].is_object()) {
    return {};
  }
  const json& one = (*techniques)[technique];
  const auto hash = one.find("hash");
  return hash != one.end() && hash->is_string() ? std::string_view(hash->get_ref<const std::string&>()) : std::string_view();
}

// The nodes a geometry is drawn with: the last of each type on the way down to it.
struct Chain {
  const json* vertexShader = nullptr;
  const json* pixelShader = nullptr;
  const json* shaderParams = nullptr;
};

// The first geometry of a type drawn with two shaders, by the hashes of one of their techniques, with its chain.
const json* FindGeometry(const json& nodes, std::string_view type, size_t technique, std::string_view vertexShader, std::string_view pixelShader, Chain& chain) {
  std::vector<uint32_t> parents(nodes.size(), 0);
  for (uint32_t i = 0; i < nodes.size(); ++i) {
    for (const json& child : nodes[i].value("children", json::array())) {
      if (child.is_number_unsigned() && child.get<uint32_t>() < nodes.size() && child.get<uint32_t>() > i) {
        parents[child.get<uint32_t>()] = i;
      }
    }
  }
  for (uint32_t i = 0; i < nodes.size(); ++i) {
    if (nodes[i].value("type", "") != type) {
      continue;
    }
    chain = {};
    for (uint32_t up = parents[i]; up != 0; up = parents[up]) {
      const std::string above = nodes[up].value("type", "");
      const json** const place = above == "vertex_shader" ? &chain.vertexShader : above == "pixel_shader" ? &chain.pixelShader : above == "shader_params" ? &chain.shaderParams : nullptr;
      if (place != nullptr && *place == nullptr) {
        *place = &nodes[up];
      }
    }
    if (chain.vertexShader != nullptr && chain.pixelShader != nullptr && chain.shaderParams != nullptr && HashOf(*chain.vertexShader, technique) == vertexShader && HashOf(*chain.pixelShader, technique) == pixelShader) {
      return &nodes[i];
    }
  }
  return nullptr;
}

json WithoutChildren(const json& node) {
  json copy = node;
  copy["children"] = json::array();
  return copy;
}

// A shader node with nothing but one of its techniques: it draws in no other pass.
json OnlyTechnique(const json& node, size_t technique) {
  json copy = WithoutChildren(node);
  for (size_t i = 0; i < copy["techniques"].size(); ++i) {
    if (i != technique) {
      copy["techniques"][i] = nullptr;
    }
  }
  return copy;
}

// The nodes that draw a shadow cut by the picture: of a sheer look on their own, of a cut one as part of its own two, which are
// drawn in the light as well. False when the donor has no such two.
bool ReadShadow(const json& graph, Look& look) {
  const json& names = graph.at("techniques");
  const size_t technique = static_cast<size_t>(std::ranges::find(names, kShadowTechnique) - names.begin());
  Chain chain;
  if (FindGeometry(graph["nodes"], "geometry", technique, look.kind->shadowVertexShader, look.kind->shadowPixelShader, chain) == nullptr) {
    return false;
  }
  if (look.kind->cut) {
    look.vertexShader["techniques"][technique] = (*chain.vertexShader)["techniques"][technique];
    look.pixelShader["techniques"][technique] = (*chain.pixelShader)["techniques"][technique];
    look.pixelShader["flags"] = look.pixelShader["flags"].get<uint32_t>() | kPixelShaderInShadow;
    return true;
  }
  look.shadowVertexShader = OnlyTechnique(*chain.vertexShader, technique);
  look.shadowPixelShader = OnlyTechnique(*chain.pixelShader, technique);
  look.shadowPixelShader["flags"] = look.shadowPixelShader["flags"].get<uint32_t>() | kPixelShaderInShadow;
  return true;
}

}  // namespace

std::span<const LookKind> LookKinds() {
  return kKinds;
}

const LookKind* FindLookKind(std::string_view name) {
  const auto found = std::ranges::find(kKinds, name, &LookKind::name);
  return found != kKinds.end() ? &*found : nullptr;
}

std::optional<Look> ReadLook(const LookKind& kind, std::span<const uint8_t> donor, std::string* why) {
  const json graph = GraphOf(donor);
  Chain chain;
  const json* const geometry = graph.contains("nodes") && graph.contains("textures") ? FindGeometry(graph["nodes"], kind.fur ? "fur_geometry" : "geometry", 0, kind.vertexShader, kind.pixelShader, chain) : nullptr;
  if (geometry == nullptr) {
    *why = std::format("the look \"{}\" is not in {}: the game's files are not as this version has them", kind.name, kind.donor);
    return std::nullopt;
  }
  Look look{.kind = &kind, .vertexShader = WithoutChildren(*chain.vertexShader), .pixelShader = WithoutChildren(*chain.pixelShader), .shaderParams = WithoutChildren(*chain.shaderParams), .furGeometry = geometry->value("fur", json())};
  for (json& layer : look.shaderParams["layers"]) {
    json texture = graph["textures"].at(layer["texture"].get<size_t>());
    if (texture.contains("inner")) {
      texture["model"] = kind.donor;
    }
    layer["texture"] = look.textures.size();
    look.textures.push_back(std::move(texture));
  }
  look.colours = graph["colour_displacements"].get<std::vector<std::string>>();
  for (const char* const list : {"techniques", "vertex_constants", "vertex_constant_base", "pixel_constants", "pixel_constant_base", "fur_physics_constraint", "flags"}) {
    look.constants[list] = graph.at(list);
  }
  if ((kind.sheer || kind.cut) && !ReadShadow(graph, look)) {
    *why = std::format("the shadow of the look \"{}\" is not in {}: the game's files are not as this version has them", kind.name, kind.donor);
    return std::nullopt;
  }
  return look;
}

}  // namespace detip::native::assets::authored
