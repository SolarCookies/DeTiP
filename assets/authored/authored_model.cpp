#include "assets/authored/authored_model.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <format>
#include <functional>
#include <initializer_list>
#include <iterator>
#include <set>
#include <utility>

#include <nlohmann/json.hpp>

#include "assets/authored/authored_solid.h"
#include "assets/authored/body_shape.h"
#include "assets/authored/glb_writer.h"

namespace detip::native::assets::authored {

namespace {

using json = nlohmann::json;

// Draw node pass masks: the fur's shells are drawn in the second pass, and its simulation is a pass of its own.
constexpr uint32_t kPassSolid = 1;
constexpr uint32_t kPassFur = 1 | 2 | 16;
constexpr uint32_t kPassSheer = 2;    // blended, after everything solid
constexpr uint32_t kPassShadow = 1;   // the shadow of a scene is of its solid pass

// Of a scene graph's flags (docs/re/fur.md 6.1).
constexpr uint32_t kGraphFurPhysics = 1;
constexpr uint32_t kGeometryDoubleSided = 1;
constexpr uint32_t kGeometryFarFirst = 0x100;  // of those marked with it the farthest is drawn first (game/scenegraph)
constexpr uint32_t kModelFlags = 8;    // as every pinata's
constexpr uint32_t kSwitchCount = 64;  // the places a model has for switches
constexpr uint32_t kNoBlendUnit = 255;
constexpr uint32_t kBlendUnit = 0;     // the one an author's model has
constexpr uint32_t kBlendedAtOnce = 4;  // as in every model of the game's: of the shapes that pull at a vertex the strongest four
constexpr uint32_t kDeltaBytes = 4;     // a vertex of a blend shape as the game's models store it

// How the game's vertices say what a part of one is stored as, by its count of numbers.
struct Stored {
  uint32_t format;
  const char* swizzle;  // the numbers it has, then a nothing or a one for the rest
};
constexpr Stored kStored[] = {{}, {36, "5440"}, {37, "5410"}, {57, "5210"}, {38, "3210"}};

// The joints the game has a place for in every model's list, with those the same place is in its own models.
constexpr std::array kRoles = {
    JointRole{"base", 0, "What everything else is on"},
    JointRole{"back", 1, "The back"},
    JointRole{"chest", 2, "The next one up the back"},
    JointRole{"neck", 3, "The neck"},
    JointRole{"head", 4, "The head, which turns to what it looks at and wears the hats"},
    JointRole{"jaw", 5, "The jaw or the mouth"},
    JointRole{"right_eye", 6, "The right eye"},
    JointRole{"left_eye", 7, "The left eye"},
    JointRole{"right_shoulder", 8, "The top of the right front leg"},
    JointRole{"left_shoulder", 9, "The top of the left front leg"},
    JointRole{"right_elbow", 10, "The middle of the right front leg"},
    JointRole{"left_elbow", 11, "The middle of the left front leg"},
    JointRole{"right_wrist", 12, "The end of the right front leg"},
    JointRole{"left_wrist", 13, "The end of the left front leg"},
    JointRole{"right_hip", 14, "The top of the right back leg"},
    JointRole{"left_hip", 15, "The top of the left back leg"},
    JointRole{"right_knee", 16, "The middle of the right back leg"},
    JointRole{"left_knee", 17, "The middle of the left back leg"},
    JointRole{"tail", 71, "The tail"},
};
constexpr size_t kJointPlaces = 76;
constexpr uint32_t kNoJoint = 255;

// The places on a model the game puts things at, by their ids.
constexpr uint32_t kLocatorBehind = 1;
constexpr uint32_t kLocatorLookAt = 3;
constexpr uint32_t kLocatorMouth = 5;
constexpr uint32_t kLocatorAbove = 26;  // the halo, the sleeper's Zs

// The spheres of a model: what each is for, and what it is touched by.
constexpr uint32_t kVolumeHead = 0;
constexpr uint32_t kVolumeBody = 1;
constexpr uint32_t kVolumeEnd = 19;  // how far it reaches
constexpr uint32_t kTouched = 4;
constexpr uint32_t kTouchedWide = 1024;
constexpr double kWideBody = 1.5;    // how much larger the wide sphere of the body is, as the game's are
constexpr double kEndRadius = 1.0;
constexpr double kCullRadius = 1.1;  // and the one it is not drawn outside of

// A texture asset as a model's list has it: one of its own by its name, one inside another model by that and its number there.
json TextureNamed(const std::string& name) {
  const size_t mark = name.rfind('#');
  uint32_t inner = 0;
  if (mark == std::string::npos || std::from_chars(name.data() + mark + 1, name.data() + name.size(), inner).ec != std::errc()) {
    return {{"name", name}};
  }
  return {{"model", name.substr(0, mark)}, {"inner", inner}};
}

json Listed(const Vec3& v) {
  return {v.x, v.y, v.z};
}

class ModelWriter {
 public:
  ModelWriter(std::span<const Piece> pieces, const Rig& rig, const ModelSettings& settings) : pieces_(pieces), plain_(PlainOf(pieces)), rig_(rig), settings_(settings) {}

  std::vector<uint8_t> Write(std::string* why) {
    if (plain_.empty()) {
      *why = "none of it is there without a wildcard";
      return {};
    }
    const bool fur = std::ranges::any_of(pieces_, [this](const Piece& piece) { return SurfaceOf(piece).look->kind->fur; });
    uint32_t passes = 0;
    for (const Piece& piece : pieces_) {
      passes |= PassesOf(piece);
    }
    AddNode("group", passes | kPassSolid, kNone);
    for (const Piece& piece : pieces_) {
      if (!SurfaceOf(piece).look->kind->sheer) {
        AddPiece(piece);
      }
    }
    // Over the fur's shells, or those would be missing behind it.
    for (const Piece& piece : pieces_) {
      if (SurfaceOf(piece).look->kind->sheer) {
        AddSheer(piece);
      }
    }
    const Look& any = *SurfaceOf(pieces_.front()).look;
    json graph = any.constants;
    graph["asset"] = settings_.name;
    graph["version"] = 3;
    graph["model_flags"] = kModelFlags;
    graph["flags"] = fur ? graph["flags"].get<uint32_t>() : graph["flags"].get<uint32_t>() & ~kGraphFurPhysics;
    graph["draw_node_count"] = nodes_.size();
    graph["nodes"] = std::move(nodes_);
    graph["cull_tree"] = {{"type", 0}, {"targets", json::array()}, {"children", json::array({{{"type", 1}, {"targets", drawn_}, {"children", json::array()}}})}};
    graph["textures"] = std::move(textures_);
    graph["texture_slot_names"] = std::move(slots_);
    graph["colour_displacements"] = colours_;
    graph["num_joints"] = rig_.Joints().size();
    graph["num_extended_joints"] = rig_.Joints().size();
    graph["blend_shape_units"] = settings_.shapes.empty() ? json::array() : json::array({settings_.shapes});
    graph["max_blend_shape_influences"] = settings_.shapes.empty() ? 0 : kBlendedAtOnce;
    graph["bits"] = json::array();
    graph["vertex_buffer_list_size"] = drawn_.size();
    graph["index_buffer_list_size"] = drawn_.size();
    graph["vertex_declaration_list_size"] = drawn_.size();
    graph["units"] = {
        {{"id", 0}, {"converted", true}},
        {{"id", 24}, {"converted", true}, {"switches", {{"count", kSwitchCount}, {"present", SwitchesPresent()}, {"unknown_01", 4}}}},
        {{"id", 2}, {"converted", true}, {"locators", Locators()}},
        {{"id", 4}, {"converted", true}, {"volumes", Volumes()}},
        {{"id", 5}, {"converted", true}, {"extent", Extent()}},
        {{"id", 8}, {"converted", true}, {"joint_map", JointMap()}},
    };
    if (json hits = Hits(); !hits.is_null()) {
      graph["units"].push_back({{"id", 6}, {"converted", true}, {"triangle_hits", std::move(hits)}});
    }
    if (settings_.ground != nullptr) {
      graph["units"].push_back({{"id", 10}, {"converted", true}, {"garden_setup", GardenSetup(*settings_.ground, writer_)}});
    }
    writer_.root["extensionsUsed"] = json::array({"DETIP_scenegraph"});
    writer_.root["extensions"]["DETIP_scenegraph"] = std::move(graph);
    if (!writer_.Good() || !good_) {
      *why = "it has numbers that are none, or a size of nothing";
      return {};
    }
    return writer_.Finish();
  }

 private:
  const Surface& SurfaceOf(const Piece& piece) const {
    return settings_.surfaces[std::min<size_t>(piece.material, settings_.surfaces.size() - 1)];
  }

  // The switches any of it asks for, each once and in their order.
  std::vector<uint32_t> SwitchesPresent() const {
    std::set<uint32_t> present;
    for (const Piece& piece : pieces_) {
      std::ranges::transform(piece.shownWhen, std::inserter(present, present.end()), &ModelSwitch::id);
    }
    return {present.begin(), present.end()};
  }

  uint32_t PassesOf(const Piece& piece) const {
    const LookKind& kind = *SurfaceOf(piece).look->kind;
    return kind.fur ? kPassFur : kind.sheer ? kPassSheer : kPassSolid;
  }

  // A draw node below another; the game's trees have every node after the one it is below.
  uint32_t AddNode(const char* type, uint32_t passes, uint32_t parent, json fields = json::object()) {
    const uint32_t id = static_cast<uint32_t>(nodes_.size());
    fields["type"] = type;
    fields["id"] = id;
    fields["pass_mask"] = passes;
    fields["children"] = json::array();
    nodes_.push_back(std::move(fields));
    if (parent != kNone) {
      nodes_[parent]["children"].push_back(id);
    }
    return id;
  }

  void AddPiece(const Piece& piece) { AddDrawn(piece, SurfaceOf(piece), PassesOf(piece), 0, BoxOf(plain_, [](uint32_t) { return true; }).Middle()); }

  // What shows what is behind it is drawn part by part, the farthest first, so that one wing is seen through the other. The
  // game leaves it out of the shadows, so its shadow is a draw of its own that has no shaders for any light.
  void AddSheer(const Piece& piece) {
    for (const Piece& part : PartsOf(piece)) {
      // The inside of a closed one is as thick as its front is: drawn as well it would be there twice, in some places only.
      Surface surface = SurfaceOf(piece);
      surface.doubleSided = surface.doubleSided && !IsClosed(part);
      AddDrawn(part, surface, kPassSheer, kGeometryFarFirst, BoxOf(std::span(&part, 1), [](uint32_t) { return true; }).Middle());
    }
    Surface shadow = SurfaceOf(piece);
    Look look = *shadow.look;
    shadow.look = &look;
    shadow.picture = shadow.shadow;
    shadow.name += "_shadow";
    look.vertexShader = look.shadowVertexShader;
    look.pixelShader = look.shadowPixelShader;
    AddDrawn(piece, shadow, kPassShadow, 0, BoxOf(std::span(&piece, 1), [](uint32_t) { return true; }).Middle());
  }

  void AddDrawn(const Piece& piece, const Surface& surface, uint32_t passes, uint32_t flags, const Vec3& centre) {
    const Look& look = *surface.look;
    std::vector<uint32_t> bones;  // the joints that hold it, by the numbers its vertices have them by
    for (const Vertex& vertex : piece.vertices) {
      for (const uint16_t joint : vertex.joints) {
        if (std::ranges::find(bones, joint) == bones.end()) {
          bones.push_back(joint);
        }
      }
    }
    const uint32_t palette = AddNode("rigid_index", passes, 0, {{"joints", bones}});
    json elements = json::array();
    json shader = VertexParts(piece, surface, bones, elements);
    json buffer = {
        {"dynamic", 0}, {"vertex_count", piece.vertices.size()}, {"blend_unit", kNoBlendUnit}, {"blend_influences", 0}, {"blend_scale", 1.0},
        {"streams", json::array({{{"size", piece.vertices.size() * stride_ * sizeof(float)}, {"stride", stride_ * sizeof(float)}}})}, {"elements", std::move(elements)},
    };
    if (std::ranges::any_of(piece.vertices, [](const Vertex& vertex) { return !vertex.shapes.empty(); })) {
      AddShapes(piece, buffer);
      shader["blend_shapes"] = kBlendedAtOnce;
    }
    const uint32_t vertexShader = AddNode("vertex_shader", passes, palette, std::move(shader));
    const uint32_t vertices = AddNode("vertex_buffer", passes, vertexShader, std::move(buffer));
    const uint32_t pixelShader = AddNode("pixel_shader", passes, vertices, look.pixelShader);
    const std::vector<uint32_t> textures = AddTextures(surface);
    const uint32_t params = AddNode("shader_params", passes, pixelShader, ShaderParams(surface, textures));
    json geometry = {
        {"centre", Listed(centre)}, {"flags", flags | (surface.doubleSided || look.kind->cut ? kGeometryDoubleSided : 0)}, {"primitive", "list"},
        {"index_count", piece.triangles.size()}, {"primitives", piece.triangles.size() / 3}, {"indices", writer_.AddIndices(piece.triangles)}, {"user_vertex_count", piece.vertices.size()},
        {"lod_distances", std::array<float, 7>{}}, {"shadow_trim", 0}, {"switches", SwitchesOf(piece)}, {"tessellation", {0.0, 0.0}}, {"tessellation_ramp", {0.0, 0.0, 0.0, 0.0}}, {"vertex_buffer", vertices},
    };
    if (look.kind->fur) {
      geometry["fur"] = look.furGeometry;
      geometry["fur"]["hair_length"] = surface.hair;
      geometry["fur"]["shell_texture"] = textures.front();
      geometry["fur"]["base_texture"] = textures[look.kind->picture];
    }
    drawn_.push_back(AddNode(look.kind->fur ? "fur_geometry" : "geometry", passes, params, std::move(geometry)));
  }

  static json SwitchesOf(const Piece& piece) {
    json switches = json::array();
    for (const ModelSwitch& each : piece.shownWhen) {
      switches.push_back({{"id", each.id}, {"value", each.on}});
    }
    return switches;
  }

  // Every blend shape of the model for a piece that any of them moves: the game takes those that pull the most in turn and
  // stops at one a piece does not have.
  void AddShapes(const Piece& piece, json& buffer) {
    buffer["blend_unit"] = kBlendUnit;
    buffer["blend_influences"] = kBlendedAtOnce;
    buffer["targets"] = json::array();
    for (uint32_t shape = 0; shape < settings_.shapes.size(); ++shape) {
      std::vector<float> moved;
      for (const Vertex& vertex : piece.vertices) {
        const Vec3 by = shape < vertex.shapes.size() ? vertex.shapes[shape] : Vec3{};
        moved.insert(moved.end(), {static_cast<float>(by.x), static_cast<float>(by.y), static_cast<float>(by.z)});
      }
      buffer["streams"].push_back({{"size", piece.vertices.size() * kDeltaBytes}, {"stride", kDeltaBytes}});
      buffer["targets"].push_back({{"accessor", writer_.AddFloats(moved, 3)}, {"name", settings_.shapes[shape]}, {"stream", shape + 1}});
    }
  }

  // The parts of a vertex the look's shader reads, stored one after the other, and the shader told where each is.
  json VertexParts(const Piece& piece, const Surface& surface, const std::vector<uint32_t>& bones, json& elements) {
    const Look& look = *surface.look;
    json shader = look.vertexShader;
    std::map<std::string, std::pair<uint32_t, uint32_t>, std::less<>> stored;  // each part's place and count of numbers
    stride_ = 0;
    for (const auto& [name, use] : look.kind->uses) {
      uint32_t width = 0;
      const std::vector<float> numbers = NumbersOf(piece, surface, use, bones, width);
      elements.push_back({{"attribute", name == "POSITION0" ? "POSITION" : std::format("_{}", name)}, {"components", width}, {"offset_dwords", stride_}, {"format", kStored[width].format}, {"signed", true}, {"integer", false}, {"accessor", writer_.AddFloats(numbers, width)}});
      stored[std::string(name)] = {stride_, width};
      stride_ += width;
    }
    for (json& technique : shader["techniques"]) {
      for (json& input : technique.is_object() ? technique["inputs"] : technique) {
        const auto found = stored.find(std::format("{}{}", input["usage"].get<std::string>(), input["usage_index"].get<uint32_t>()));
        if (input["stream"] == 0 && found != stored.end()) {
          const auto& [offset, width] = found->second;
          input.update({{"offset_dwords", offset}, {"stride_dwords", stride_}, {"format", kStored[width].format}, {"swizzle", kStored[width].swizzle}, {"signed", true}, {"integer", false}, {"exp_adjust", 0}});
        }
      }
    }
    return shader;
  }

  static std::vector<float> NumbersOf(const Piece& piece, const Surface& surface, VertexUse use, const std::vector<uint32_t>& bones, uint32_t& width) {
    std::vector<float> numbers;
    const auto add = [&numbers](std::initializer_list<double> parts) {
      for (const double part : parts) {
        numbers.push_back(static_cast<float>(part));
      }
    };
    for (const Vertex& vertex : piece.vertices) {
      switch (use) {
        case VertexUse::kPlace: add({vertex.place.x, vertex.place.y, vertex.place.z}); break;
        case VertexUse::kNormal: add({vertex.normal.x, vertex.normal.y, vertex.normal.z}); break;
        case VertexUse::kPicture: add({vertex.uv[0], vertex.uv[1]}); break;
        case VertexUse::kPattern: add({vertex.uv[0] * surface.pattern, vertex.uv[1] * surface.pattern}); break;
        case VertexUse::kBones:
          for (const uint16_t joint : vertex.joints) {
            numbers.push_back(static_cast<float>(std::ranges::find(bones, joint) - bones.begin()));
          }
          break;
        case VertexUse::kWeights: numbers.insert(numbers.end(), vertex.weights.begin(), vertex.weights.end()); break;
        case VertexUse::kShine: add({surface.shine}); break;
        // A fur's is what its root's colour is times; elsewhere it is how light the highlights are.
        case VertexUse::kColour: {
          const LookKind& kind = *surface.look->kind;
          const double light = kind.fur ? surface.shade : kind.gloss;
          add({light, light, light, kind.fur ? 0.0 : 1.0});
          break;
        }
      }
    }
    width = static_cast<uint32_t>(numbers.size() / piece.vertices.size());
    return numbers;
  }

  // The look's textures with the author's in their places: the model's numbers of each layer's.
  std::vector<uint32_t> AddTextures(const Surface& surface) {
    std::vector<uint32_t> places;
    for (uint32_t layer = 0; layer < surface.look->textures.size(); ++layer) {
      const std::string& own = layer == surface.look->kind->picture ? surface.picture : layer == surface.look->kind->lengths ? surface.lengths : std::string();
      json texture = own.empty() ? surface.look->textures[layer] : TextureNamed(own);
      const auto found = std::ranges::find(textures_, texture);
      places.push_back(static_cast<uint32_t>(found - textures_.begin()));
      if (found == textures_.end()) {
        slots_.push_back(own.empty() ? std::format("{}_{}", surface.look->kind->name, layer) : layer == surface.look->kind->picture ? surface.name : std::format("{}_fur", surface.name));
        textures_.push_back(std::move(texture));
      }
    }
    return places;
  }

  // The look's parameters with the model's own textures and names of colour changes. A model has one list of those, and each
  // of its materials an entry for every one.
  json ShaderParams(const Surface& surface, const std::vector<uint32_t>& textures) {
    const Look& look = *surface.look;
    json params = look.shaderParams;
    if (surface.wildCut) {
      // The game asks a fur how light its root is, which is the picture times the shade.
      params["grayscale_cutoff"] = std::lround(std::clamp(*surface.wildCut * (look.kind->fur ? surface.shade : 1.0), 0.0, 1.0) * 255.0);
    }
    for (size_t layer = 0; layer < textures.size(); ++layer) {
      params["layers"][layer]["texture"] = textures[layer];
    }
    if (params["colour_displacement"].empty()) {
      return params;
    }
    if (colours_.empty()) {
      colours_ = look.colours;
    }
    const json unchanged = {0.0, 0.0, 0.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0};
    json changes = json::array();
    for (const std::string& colour : colours_) {
      const size_t at = static_cast<size_t>(std::ranges::find(look.colours, colour) - look.colours.begin());
      changes.push_back(at < look.shaderParams["colour_displacement"].size() ? look.shaderParams["colour_displacement"][at] : unchanged);
    }
    params["colour_displacement"] = std::move(changes);
    return params;
  }

  // The joint with a role, or the one a model without it has in its place.
  uint32_t Role(std::string_view name, uint32_t otherwise) const {
    const auto found = settings_.roles.find(std::string(name));
    return found != settings_.roles.end() ? found->second : otherwise;
  }

  json Locators() const {
    const Box head = HeadBoxOf(plain_, rig_, settings_.roles);
    const Box body = BodyBoxOf(plain_, rig_, settings_.roles);
    const Vec3 face = {head.Middle().x, head.Middle().y, head.high.z};
    const uint32_t headJoint = Role("head", 0);
    const auto at = [](uint32_t id, uint32_t joint, const Vec3& place) {
      return json{{"id", id}, {"joint", joint}, {"matrix", {1.0, 0.0, 0.0, place.x, 0.0, 1.0, 0.0, place.y, 0.0, 0.0, 1.0, place.z}}};
    };
    return {
        at(kLocatorBehind, Role("tail", Role("base", 0)), {body.Middle().x, body.Middle().y, body.low.z}),
        at(kLocatorAbove, headJoint, {head.Middle().x, head.high.y + head.Size().y * 0.25, head.Middle().z}),
        at(kLocatorLookAt, headJoint, face),
        at(kLocatorMouth, headJoint, {face.x, head.low.y + head.Size().y * 0.25, face.z}),
    };
  }

  json Volumes() const {
    json volumes = json::array();
    const auto add = [&](uint32_t what, uint32_t mask, uint32_t joint, const Vec3& centre, double radius) {
      volumes.push_back({{"type", "sphere"}, {"switch", what}, {"surface_mask", mask}, {"surface_flags", 0}, {"surface_type", 0}, {"joint", joint}, {"centre", Listed(centre)}, {"radius", radius}});
    };
    const Ball head = BallIn(HeadBoxOf(plain_, rig_, settings_.roles));
    const Ball body = BallIn(BodyBoxOf(plain_, rig_, settings_.roles));
    const uint32_t bodyJoint = Role("back", Role("base", 0));
    add(kVolumeHead, kTouched, Role("head", 0), head.centre, head.radius);
    add(kVolumeBody, kTouched, bodyJoint, body.centre, body.radius);
    add(kVolumeBody, kTouchedWide, bodyJoint, body.centre, body.radius * kWideBody);
    for (const Vertex* const end : Ends()) {
      add(kVolumeEnd, 0, end->joints[0], end->place, kEndRadius);
    }
    return {{"cull_radius", SphereRadius() * kCullRadius}, {"volumes", std::move(volumes)}};
  }

  // The vertices farthest to each side, to the front and to the back.
  std::array<const Vertex*, 4> Ends() const {
    std::array<const Vertex*, 4> ends{};
    const auto farther = [&ends](size_t end, const Vertex& vertex, double by, double than) {
      if (ends[end] == nullptr || by > than) {
        ends[end] = &vertex;
      }
    };
    for (const Piece& piece : plain_) {
      for (const Vertex& vertex : piece.vertices) {
        farther(0, vertex, vertex.place.x, ends[0] != nullptr ? ends[0]->place.x : 0.0);
        farther(1, vertex, -vertex.place.x, ends[1] != nullptr ? -ends[1]->place.x : 0.0);
        farther(2, vertex, vertex.place.z, ends[2] != nullptr ? ends[2]->place.z : 0.0);
        farther(3, vertex, -vertex.place.z, ends[3] != nullptr ? -ends[3]->place.z : 0.0);
      }
    }
    return ends;
  }

  json Hits() {
    std::vector<uint32_t> surfaces;
    std::ranges::transform(pieces_, std::back_inserter(surfaces), [this](const Piece& piece) { return SurfaceOf(piece).solid; });
    return TriangleHits(pieces_, surfaces, writer_);
  }

  // How far around the place it is put at the game looks for it, to draw it and to hit it: to its farthest vertex, as in
  // the game's own models, so a mesh that stands off its origin is seen as long as any of it is.
  double Proximity() const {
    double farthest = SphereRadius();
    for (const Piece& piece : pieces_) {
      for (const Vertex& vertex : piece.vertices) {
        farthest = std::max(farthest, Length(vertex.place));
      }
    }
    return farthest;
  }

  double SphereRadius() const { return Length(settings_.stands.Size()) / 2.0; }

  json Extent() {
    const Box& box = settings_.stands;
    good_ = good_ && !box.Empty() && SphereRadius() > 0.0;
    const double around = std::max({std::fabs(box.low.x), std::fabs(box.high.x), std::fabs(box.low.z), std::fabs(box.high.z)});
    return {
        {"bounding_box_min", Listed(box.low)}, {"bounding_box_max", Listed(box.high)}, {"bounding_cylinder_offset", {0.0, box.low.y, 0.0}}, {"bounding_cylinder_height", box.Size().y},
        {"bounding_cylinder_radius", around}, {"bounding_sphere_centre", Listed(box.Middle())}, {"bounding_sphere_radius", SphereRadius()}, {"proximity_sphere_radius", Proximity()},
    };
  }

  json JointMap() const {
    std::vector<uint32_t> map(kJointPlaces, kNoJoint);
    map[0] = 0;
    for (const auto& [name, joint] : settings_.roles) {
      if (const JointRole* const role = FindJointRole(name); role != nullptr && joint < kNoJoint) {
        map[role->place] = joint;
      }
    }
    return map;
  }

  std::span<const Piece> pieces_;
  std::span<const Piece> plain_;  // the first of them: the model without what only a wildcard has
  const Rig& rig_;
  const ModelSettings& settings_;
  GlbWriter writer_;
  json nodes_ = json::array();
  std::vector<uint32_t> drawn_;
  std::vector<json> textures_;
  std::vector<std::string> slots_;
  std::vector<std::string> colours_;
  uint32_t stride_ = 0;  // of the piece's vertices, in numbers
  bool good_ = true;
};

}  // namespace

std::span<const JointRole> JointRoles() {
  return kRoles;
}

const JointRole* FindJointRole(std::string_view name) {
  const auto found = std::ranges::find(kRoles, name, &JointRole::name);
  return found != kRoles.end() ? &*found : nullptr;
}

std::vector<uint8_t> ModelFile(std::span<const Piece> pieces, const Rig& rig, const ModelSettings& settings, std::string* why) {
  return ModelWriter(pieces, rig, settings).Write(why);
}

}  // namespace detip::native::assets::authored
