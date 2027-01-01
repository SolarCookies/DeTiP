// An author's own model read and built (assets/authored, docs/native_fabric_models.md), without the game: a small one made
// here, whose bones lie along their limbs as Blender's do, is posed the author's way and the game's way and has to be the same
// at every frame; then the file is broken in every way that has a message, and at random, and must be refused or read, never
// more than that.
//
//   authored_check [--content <an install's content folder>] [an author's .glb]...
//
// With an install the sample is made with every look, and what is made is read back by the game's loaders. Each author's file
// given is read too and what is in it is said.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <map>
#include <numeric>
#include <optional>
#include <random>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

#include "assets/asset_index.h"
#include "assets/authored/authored_clip.h"
#include "assets/authored/authored_look.h"
#include "assets/authored/authored_mesh.h"
#include "assets/authored/authored_model.h"
#include "assets/authored/authored_rig.h"
#include "assets/authored/authored_shape.h"
#include "assets/authored/authored_solid.h"
#include "assets/authored/body_shape.h"
#include "assets/authored/coat_tones.h"
#include "assets/authored/glb_writer.h"
#include "assets/authored/gltf_file.h"
#include "assets/loaders/anim_glb.h"
#include "assets/loaders/loader.h"
#include "assets/loaders/model_loader.h"
#include "game/render/render_device.h"

// The renderer's calls the texture loader makes for a model's own textures: no renderer runs in the check.
namespace detip::native::render {

TextureId renderFindInstalledTexture([[maybe_unused]] Aid aid, [[maybe_unused]] std::string_view name) {
  return {};
}

void renderLoadInstalledTexture([[maybe_unused]] TextureId texture) {}

void renderReleaseInstalledTexture([[maybe_unused]] TextureId texture) {}

}  // namespace detip::native::render

namespace {

using namespace detip::native::assets::authored;
using json = nlohmann::json;

int g_failed = 0;

void Check(bool holds, std::string_view what) {
  if (!holds) {
    ++g_failed;
    std::printf("FAILED %.*s\n", static_cast<int>(what.size()), what.data());
  }
}

constexpr double kClose = 1e-3;
constexpr double kScale = 0.02;

// A body along z with a head at its front and a wing on each side, every bone turned to lie along its limb, one bone that
// holds nothing, and a clip that walks forward, turns the head and flaps.
class Sample {
 public:
  Sample() {
    AddBone("Root", kNoBone, {0, 0, 0}, {});
    AddBone("Body", 0, {0, 100, 0}, {0.7071068, 0, 0, 0.7071068});
    AddBone("Head", 1, {0, 80, 10}, {0, 0.3826834, 0, 0.9238795});
    AddBone("Wing.L", 1, {30, 0, 0}, {0, 0, 0.7071068, 0.7071068});
    AddBone("Wing.R", 1, {-30, 0, 0}, {0, 0, -0.7071068, 0.7071068});
    AddBone("Helper", 0, {50, 0, 0}, {});
    AddMesh();
    AddClip();
  }

  // The file, after `change` has had its description.
  std::vector<uint8_t> File(const std::function<void(json&)>& change = {}) const {
    GlbWriter writer = writer_;
    writer.root = root_;
    std::vector<uint8_t> file = writer.Finish();
    if (!change) {
      return file;
    }
    uint32_t size = 0;
    std::memcpy(&size, file.data() + 12, sizeof(size));
    json description = json::parse(file.begin() + 20, file.begin() + 20 + size);
    change(description);
    std::string text = description.dump();
    text.resize((text.size() + 3) / 4 * 4, ' ');
    std::vector<uint8_t> changed(file.begin(), file.begin() + 20);
    size = static_cast<uint32_t>(text.size());
    std::memcpy(changed.data() + 12, &size, sizeof(size));
    changed.insert(changed.end(), text.begin(), text.end());
    changed.insert(changed.end(), file.begin() + 20 + static_cast<ptrdiff_t>(OldSize(file)), file.end());
    return changed;
  }

 private:
  static constexpr uint32_t kNoBone = kNone;

  static size_t OldSize(const std::vector<uint8_t>& file) {
    uint32_t size = 0;
    std::memcpy(&size, file.data() + 12, sizeof(size));
    return size;
  }

  void AddBone(const char* name, uint32_t parent, const Vec3& at, const Quat& turn) {
    const uint32_t index = static_cast<uint32_t>(places_.size());
    const Transform local = FromParts(at, turn, {1, 1, 1});
    places_.push_back(parent != kNoBone ? places_[parent] * local : local);
    root_["nodes"].push_back({{"name", name}, {"translation", {at.x, at.y, at.z}}, {"rotation", {turn.x, turn.y, turn.z, turn.w}}});
    if (parent != kNoBone) {
      root_["nodes"][parent]["children"].push_back(index);
    }
    root_["skins"][0]["joints"].push_back(index);
  }

  void AddMesh() {
    std::vector<float> places;
    std::vector<float> normals;
    std::vector<float> uvs;
    std::vector<float> weights;
    std::vector<float> bones;
    std::vector<uint16_t> triangles;
    for (uint16_t bone = 1; bone < 5; ++bone) {
      for (int corner = 0; corner < 3; ++corner) {
        const Vec3 at = places_[bone].origin + Vec3{corner == 1 ? 20.0 : 0.0, corner == 2 ? 20.0 : 0.0, bone * 1.0};
        places.insert(places.end(), {static_cast<float>(at.x), static_cast<float>(at.y), static_cast<float>(at.z)});
        normals.insert(normals.end(), {0.0f, 0.0f, 1.0f});
        uvs.insert(uvs.end(), {corner == 1 ? 1.0f : 0.0f, corner == 2 ? 1.0f : 0.0f});
        bones.insert(bones.end(), {static_cast<float>(bone), 1.0f, 0.0f, 0.0f});
        weights.insert(weights.end(), {0.75f, 0.25f, 0.0f, 0.0f});
        triangles.push_back(static_cast<uint16_t>(triangles.size()));
      }
    }
    std::vector<float> binds;
    for (const Transform& place : places_) {
      const Transform back = Inverse(place);
      for (const Vec3& column : {back.axis[0], back.axis[1], back.axis[2]}) {
        binds.insert(binds.end(), {static_cast<float>(column.x), static_cast<float>(column.y), static_cast<float>(column.z), 0.0f});
      }
      binds.insert(binds.end(), {static_cast<float>(back.origin.x), static_cast<float>(back.origin.y), static_cast<float>(back.origin.z), 1.0f});
    }
    json& part = root_["meshes"][0]["primitives"][0];
    part["attributes"] = {{"POSITION", writer_.AddFloats(places, 3)}, {"NORMAL", writer_.AddFloats(normals, 3)}, {"TEXCOORD_0", writer_.AddFloats(uvs, 2)}, {"JOINTS_0", writer_.AddFloats(bones, 4)}, {"WEIGHTS_0", writer_.AddFloats(weights, 4)}};
    part["indices"] = writer_.AddIndices(triangles);
    part["material"] = 0;
    // Three shape keys that each move one corner of the head.
    root_["meshes"][0]["extras"]["targetNames"] = {"Blink", "Angry.L", "Angry Blink"};
    for (size_t key = 0; key < 3; ++key) {
      std::vector<float> moved(places.size());
      moved[(3 + key) * 3 + 1] = kKeyMoves;
      part["targets"].push_back({{"POSITION", writer_.AddFloats(moved, 3)}});
    }
    root_["materials"] = json::array({{{"name", "Skin"}, {"doubleSided", true}}});
    root_["skins"][0]["inverseBindMatrices"] = writer_.AddFloats(binds, 4);
    matrices_ = root_["skins"][0]["inverseBindMatrices"].get<uint32_t>();
    root_["nodes"].push_back({{"name", "Mesh"}, {"mesh", 0}, {"skin", 0}});
  }

  void AddClip() {
    root_["animations"][0]["name"] = "Walk";
    const uint32_t times = writer_.AddFloats(std::vector<float>{0.0f, 0.5f, 1.0f}, 1);
    const auto track = [&](uint32_t node, const char* path, const std::vector<float>& keys, uint32_t width, const char* between) {
      json& clip = root_["animations"][0];
      clip["channels"].push_back({{"sampler", clip.contains("samplers") ? clip["samplers"].size() : 0}, {"target", {{"node", node}, {"path", path}}}});
      clip["samplers"].push_back({{"input", times}, {"output", writer_.AddFloats(keys, width)}, {"interpolation", between}});
    };
    track(0, "translation", {0, 0, 0, 0, 5, 150, 0, 0, 300}, 3, "LINEAR");
    track(2, "rotation", {0, 0.3826834f, 0, 0.9238795f, 0.5f, 0.5f, 0.5f, 0.5f, 0, 0, 0, 1}, 4, "LINEAR");
    track(3, "rotation", {0, 0, 0.7071068f, 0.7071068f, 0, 0, 0, 1, 0, 0, 0.7071068f, 0.7071068f}, 4, "STEP");
    track(4, "scale", {1, 1, 1, 1.5f, 1.5f, 1.5f, 1, 1, 1}, 3, "LINEAR");
    track(6, "weights", {0, 0, 0, 1.5f, 0, 0, 0, 0.5f, 0}, 1, "LINEAR");
  }

 public:
  static constexpr float kKeyMoves = -10.0f;
  uint32_t matrices_ = 0;  // the accessor of the bind matrices, which the writer has no type for

 private:
  GlbWriter writer_;
  json root_ = {{"asset", {{"version", "2.0"}}}};
  std::vector<Transform> places_;
};

// The bind matrices are written as rows of four.
void MatrixType(const Sample& sample, json& file) {
  json& accessor = file["accessors"][sample.matrices_];
  accessor["type"] = "MAT4";
  accessor["count"] = accessor["count"].get<uint32_t>() / 4;
}

std::vector<uint8_t> SampleFile(const Sample& sample, const std::function<void(json&)>& change = {}) {
  return sample.File([&](json& file) {
    MatrixType(sample, file);
    if (change) {
      change(file);
    }
  });
}

bool Near(const Vec3& a, const Vec3& b, double by = kClose) {
  return Length(a - b) < by;
}

// Everything a file is read for, as the game's side does it. False with *why, as each step.
bool ReadAll(const std::vector<uint8_t>& bytes, std::string* why) {
  GltfFile file;
  Rig rig;
  std::vector<Piece> pieces;
  std::vector<std::string> notes;
  if (!ReadGltf(bytes, file, why) || !Rig::Make(file, {.scale = kScale}, rig, notes, why)) {
    return false;
  }
  const PieceSettings settings{.shapes = PlanShapes(file, {}, notes)};
  if (!TakePieces(file, rig, settings, pieces, notes, why)) {
    return false;
  }
  for (const GltfClip& clip : file.clips) {
    SampledClip sampled;
    if (!SampleClip(clip, rig, {.way = ClipWay::kTravels}, sampled, why)) {
      return false;
    }
    SampleShapes(clip, settings.shapes, sampled);
    if (ClipFile(sampled, rig, "aid_anim_sample", why).empty()) {
      return false;
    }
  }
  return true;
}

void CheckPoses() {
  const Sample sample;
  GltfFile file;
  std::string why;
  Check(ReadGltf(SampleFile(sample), file, &why), "the sample is read: " + why);
  Rig rig;
  std::vector<std::string> notes;
  Check(Rig::Make(file, {.scale = kScale}, rig, notes, &why), "its bones are taken: " + why);
  Check(rig.Joints().size() == 5, "the bone that holds nothing is left out");
  Check(notes.size() == 1 && notes.front().contains("\"Helper\""), "and that is said");
  Check(rig.Joints()[0].name == "Root" && rig.Joints()[1].name == "Body" && rig.Joints()[1].parent == 0, "the joints are in order");
  Check(rig.Depths() == std::vector<uint32_t>{0, 1, 2, 5}, "and counted by their depths");
  Check(rig.Joints()[rig.Find("Wing.L")].mirror == rig.Find("Wing.R") && rig.Joints()[rig.Find("Wing.R")].mirror == kNone, "the wings mirror each other");
  Check(Near(rig.Joints()[1].bind, {0, 2, 0}), "a bind is in the game's units");

  std::vector<Piece> pieces;
  Check(TakePieces(file, rig, {}, pieces, notes, &why) && pieces.size() == 1 && pieces.front().vertices.size() == 12, "its mesh is taken: " + why);
  SampledClip clip;
  Check(SampleClip(file.clips.front(), rig, {.way = ClipWay::kTravels}, clip, &why), "its clip is taken: " + why);
  Check(clip.frames == 31 && std::fabs(clip.seconds - 1.0) < kClose, "at 30 frames a second");
  Check(clip.skew < 0.02, "with every bone square");
  Check(clip.way.size() == clip.frames && Near(clip.way.back(), {0, 0, 300 * kScale}), "the root's way is movement");
  Check(clip.turned.empty(), "and it does not turn");
  Check(std::fabs(GroundSpeedOf(ClipFile(clip, rig, "aid_anim_sample", &why)) - 300 * kScale) < kClose, "how fast it goes can be read from its asset");
  Check(GroundSpeedOf({}) == 0.0 && GroundSpeedOf(SampleFile(sample)) == 0.0, "and what is no animation goes nowhere");
  for (uint32_t frame = 0; frame < clip.frames; ++frame) {
    const std::vector<Transform> theirs = rig.PoseOf(&file.clips.front(), frame / kFrameRate);
    const std::vector<Transform> ours = clip.PoseAt(rig, frame);
    for (const Vertex& vertex : pieces.front().vertices) {
      Check(Near(PosedPlace(vertex, theirs), PosedPlace(vertex, ours) + clip.way[frame]), "a vertex is where the author has it");
    }
  }
  // Turned to face the other way, and played as a turn on the spot, lifted off the ground.
  Check(Rig::Make(file, {.scale = kScale, .facing = 180.0}, rig, notes, &why) && Near(rig.Joints()[rig.Find("Head")].bind, {0, 1.8, -1.6}, 0.05), "a model that faces away is turned round");
  Check(SampleClip(file.clips.front(), rig, {.turn = 90.0, .height = ClipHeight::kMove}, clip, &why), "a clip can turn and rise");
  Check(std::fabs(clip.turned.back() - 1.5707963) < kClose && std::fabs(clip.way[15].y) < kClose, "by as much as is asked, and a hop on the way is part of the pose");
  const std::array<double, 7> landing = {9, 6, -1, 7, 3, 0, 0};
  const std::array<double, 5> leap = {0, -2, 5, 8, 6};
  Check(CarriedHeights(landing) == std::vector<double>{9, 6, 0, 0, 0, 0, 0}, "a clip that lands comes down once, and its bounce is not movement");
  Check(CarriedHeights(leap) == std::vector<double>{0, 0, 5, 6, 6}, "and one that takes off goes up once, without its crouch");
  Check(CarriedHeights(std::array<double, 3>{2, 7, 2}) == std::vector<double>{2, 2, 2}, "one that ends as high as it starts does neither");
  Check(SampleClip(file.clips.front(), rig, {.way = ClipWay::kTravels, .heading = 90.0}, clip, &why) && Near(clip.way.back(), {-300 * kScale, 0, 0}), "a way ahead can be made one to a side");
  Check(SampleClip(file.clips.front(), rig, {.way = ClipWay::kTravels, .speed = 2.0, .lead = 0.5}, clip, &why) && clip.frames == 61 && std::fabs(clip.seconds - 1.0) < kClose && Near(clip.way.back(), {0, 0, -600 * kScale}), "and it can be led into, going as it starts");
  Check(SampleClip(file.clips.front(), rig, {.way = ClipWay::kStays}, clip, &why) && clip.way.empty(), "or be left out");
  Check(!Rig::Make(file, {.root = "Hips"}, rig, notes, &why) && why.contains("\"Hips\""), "a root it does not have is refused");
}

// What the names of shape keys are taken for: the targets, or "" for one that is left out.
std::vector<std::string> Known(const std::vector<std::string>& keys, const std::map<std::string, std::string>& given = {}) {
  GltfFile file;
  file.meshes.push_back({.name = "Head", .shapes = keys, .parts = {}});
  std::vector<std::string> notes;
  const ShapePlan plan = PlanShapes(file, given, notes);
  std::vector<std::string> known;
  for (size_t key = 0; key < keys.size(); ++key) {
    const uint32_t target = plan.TargetOf(0, key);
    known.push_back(target != kNone ? plan.targets[target] : std::string());
  }
  return known;
}

// Shape keys, from their names to the weights of a clip.
void CheckShapes() {
  using Names = std::vector<std::string>;
  const std::string blink(kBlinkTarget);
  const std::string bottom(kBlinkBottomTarget);
  const std::string angry(kAngryTarget);
  Check(Known({"Blink", "Angry", "Angry Blink", "Sad", "Sad Blink"}) == Names{blink, angry, "", std::string(kSadTarget), ""}, "a blink and two moods are known, and the two in one left out");
  Check(Known({"TopEyelid", "BottomEyelid", "SadSleep"}) == Names{blink, bottom, ""}, "a lid each is known");
  Check(Known({"Blink", "Upper_Eyelid", "Lower_Eyelid"}) == Names{blink, "", ""}, "and needless beside a key for both");
  Check(Known({"eyeBlinkLeft", "eyeBlinkRight", "MORPH_TARGET_RT_EYES_BIG"}) == Names{blink, blink, "MORPH_TARGET_RT_EYES_BIG"}, "one eye's is part of the blink, and the game's own names are known");
  Check(Known({"Blink", "Grin", "Upper Lid"}, {{"Grin", "happy"}, {"Blink", "none"}}) == Names{"", std::string(kHappyTarget), blink}, "what the author says goes first");

  const Sample sample;
  std::string why;
  std::vector<std::string> notes;
  // The same with the second key said only where it is not nothing: one vertex, by the bytes of the first index and the first key.
  const auto sparse = [](json& f) {
    json& part = f["meshes"][0]["primitives"][0];
    json& places = f["accessors"][part["targets"][0]["POSITION"].get<size_t>()];
    json& list = f["accessors"][part["targets"][1]["POSITION"].get<size_t>()];
    list = {{"componentType", 5126}, {"type", "VEC3"}, {"count", 12}, {"sparse", {{"count", 1}, {"indices", {{"bufferView", f["accessors"][part["indices"].get<size_t>()]["bufferView"]}, {"byteOffset", 8}, {"componentType", 5123}}}, {"values", {{"bufferView", places["bufferView"]}, {"byteOffset", 36}}}}}};
  };
  for (const std::function<void(json&)>& change : {std::function<void(json&)>(), std::function<void(json&)>(sparse)}) {
    GltfFile file;
    Rig rig;
    std::vector<Piece> pieces;
    Check(ReadGltf(SampleFile(sample, change), file, &why) && Rig::Make(file, {.scale = kScale}, rig, notes, &why), "a file with shape keys is read: " + why);
    const PieceSettings settings{.shapes = PlanShapes(file, {}, notes)};
    Check(settings.shapes.targets.size() == 2 && TakePieces(file, rig, settings, pieces, notes, &why), "and taken with two of them: " + why);
    const std::vector<Vertex>& vertices = pieces.front().vertices;
    const Vec3 down = {0, Sample::kKeyMoves * kScale, 0};
    Check(vertices[0].shapes.empty() && vertices[3].shapes.size() == 2 && Near(vertices[3].shapes[0], down) && Near(vertices[3].shapes[1], {}) && Near(vertices[4].shapes[1], down) && vertices[5].shapes.empty(), "each moves what it moved, in the game's units");

    SampledClip clip;
    Check(SampleClip(file.clips.front(), rig, {.lead = 1.0}, clip, &why) && SampleShapes(file.clips.front(), settings.shapes, clip) == ShapesMoved::kMoved, "a clip moves them: " + why);
    const auto weight = [&clip](uint32_t frame, size_t shape) { return clip.weights[frame * 2 + shape]; };
    Check(clip.frames == 61 && weight(30, 0) == 0.0f && weight(45, 0) == 1.0f && weight(60, 0) == 0.0f && std::fabs(weight(60, 1) - 0.5f) < kClose && weight(45, 1) == 0.0f, "at its own times, and never past all the way");

    // All of them by the same is something the model was carried by, not a face.
    for (GltfShapeTrack& track : file.clips.front().shapes) {
      track.shares = {0, 0, 0, 1, 1, 1, 0.5f, 0.5f, 0.5f};
    }
    Check(SampleShapes(file.clips.front(), settings.shapes, clip) == ShapesMoved::kCarried && std::ranges::all_of(clip.weights, [](float each) { return each == 0.0f; }), "one that moves all of them as one is left out");
  }
}

// A part of a material taken from the rest of it, and the parts of a piece that do not touch.
void CheckSplit() {
  const Sample sample;
  GltfFile file;
  Rig rig;
  std::vector<Piece> pieces;
  std::vector<std::string> notes;
  std::string why;
  Check(ReadGltf(SampleFile(sample, [](json& json) { json["materials"][0]["alphaMode"] = "BLEND"; }), file, &why) && file.materials.front().sheer, "a material that is blended is known: " + why);
  Check(Rig::Make(file, {.scale = kScale}, rig, notes, &why) && TakePieces(file, rig, {}, pieces, notes, &why), "the sample to split is taken: " + why);
  const std::vector<Piece> whole = pieces;
  const auto isWing = [&](const Triangle& corners) { return corners[0]->joints[0] == rig.Find("Wing.L") || corners[0]->joints[0] == rig.Find("Wing.R"); };
  SplitPieces(pieces, 0, 7, isWing);
  Check(pieces.size() == 2 && pieces[0].material == 0 && pieces[1].material == 7, "a part of a material is a piece of its own, after the rest");
  Check(pieces[0].triangles.size() == 6 && pieces[1].triangles.size() == 6 && pieces[0].vertices.size() == 6 && pieces[1].vertices.size() == 6, "each has its own triangles and no vertex more");
  Check(std::ranges::all_of(pieces[1].vertices, [&](const Vertex& vertex) { return isWing({&vertex, &vertex, &vertex}); }), "and the part only what it is asked to be");
  const auto placesOf = [](std::span<const Piece> of) {
    std::vector<std::array<double, 3>> places;
    for (const Piece& piece : of) {
      for (const uint16_t corner : piece.triangles) {
        places.push_back({piece.vertices[corner].place.x, piece.vertices[corner].place.y, piece.vertices[corner].place.z});
      }
    }
    std::ranges::sort(places);
    return places;
  };
  Check(placesOf(whole) == placesOf(pieces), "nothing is lost or moved by it");
  std::vector<Piece> all = whole;
  SplitPieces(all, 0, 7, [](const Triangle&) { return true; });
  Check(all.size() == 1 && all.front().material == 7, "a part that is everything leaves no empty piece");
  SplitPieces(all, 3, 8, [](const Triangle&) { return true; });
  Check(all.size() == 1 && all.front().material == 7, "and a material that is not there has no part");
  Check(PartsOf(pieces[1]).size() == 2, "two wings are two parts");
  // Two triangles that meet along an edge without a vertex in common, as at a seam.
  Piece seam;
  for (const Vec3& place : {Vec3{0, 0, 0}, Vec3{1, 0, 0}, Vec3{0, 1, 0}, Vec3{1, 0, 0}, Vec3{0, 1, 0}, Vec3{1, 1, 0}}) {
    seam.triangles.push_back(static_cast<uint16_t>(seam.vertices.size()));
    seam.vertices.push_back({.place = place, .normal = {0, 0, 1}});
  }
  Check(PartsOf(seam).size() == 1 && PartsOf(seam).front().triangles.size() == 6, "and a seam does not part a wing");
  Check(!IsClosed(seam), "a sheet has an open rim");
  Piece solid;
  for (const Vec3& place : {Vec3{0, 0, 0}, Vec3{1, 0, 0}, Vec3{0, 1, 0}, Vec3{0, 0, 1}, Vec3{0, 0, 0}}) {
    solid.vertices.push_back({.place = place, .normal = {0, 0, 1}});
  }
  solid.triangles = {0, 2, 1, 4, 1, 3, 1, 2, 3, 2, 0, 3};
  Check(IsClosed(solid), "a solid has none, whatever seams it has");
}

// How a translucent look is written: every part of it a draw of its own after what is solid, and a shadow that is drawn in no
// light, for each piece it has.
void CheckSheer(const std::vector<uint8_t>& model, size_t parts, size_t pieces) {
  uint32_t size = 0;
  std::memcpy(&size, model.data() + 12, sizeof(size));
  const json nodes = json::parse(model.begin() + 20, model.begin() + 20 + size)["extensions"]["DETIP_scenegraph"]["nodes"];
  size_t sheer = 0;
  size_t shadows = 0;
  size_t cut = 0;
  for (const json& node : nodes) {
    if (node["type"] == "geometry" && node["pass_mask"] == 2 && (node["flags"].get<uint32_t>() & 0x100) != 0) {
      ++sheer;
    }
    if (node["type"] == "vertex_shader" && node["pass_mask"] == 1) {
      const json& techniques = node["techniques"];
      shadows += techniques[0].is_null() && std::ranges::count_if(techniques, [](const json& technique) { return !technique.is_null(); }) == 1 ? 1 : 0;
    }
    cut += node["type"] == "pixel_shader" && node["pass_mask"] == 1 && (node["flags"].get<uint32_t>() & 1) != 0 ? 1 : 0;
  }
  Check(sheer == parts && shadows == pieces && cut == pieces, "look translucent: its parts are drawn one by one, and its shadow apart from them, cut by its picture");
}

// How a cut out look is written: seen from both sides, in the solid pass, with a shadow cut by its picture in the same draw.
void CheckCut(const std::vector<uint8_t>& model) {
  uint32_t size = 0;
  std::memcpy(&size, model.data() + 12, sizeof(size));
  const json graph = json::parse(model.begin() + 20, model.begin() + 20 + size)["extensions"]["DETIP_scenegraph"];
  const size_t shadow = static_cast<size_t>(std::ranges::find(graph["techniques"], "shadowmappingdepthpass") - graph["techniques"].begin());
  Check(std::ranges::all_of(graph["nodes"], [shadow](const json& node) {
          const uint32_t flags = node.value("flags", 0u);
          return node["type"] == "geometry" ? node["pass_mask"] == 1 && (flags & 1) != 0 : node["type"] != "pixel_shader" || ((flags & 1) != 0 && node["techniques"][0].is_object() && node["techniques"][shadow].is_object());
        }), "look leaves: it is drawn once, from both sides, and its shadow is cut by its picture");
}

// The numbers of an accessor of a file as it was written.
template <typename Number>
std::vector<Number> NumbersOf(const std::vector<uint8_t>& file, const json& description, const json& accessor) {
  const json& numbers = description["accessors"][accessor.get<size_t>()];
  const json& view = description["bufferViews"][numbers["bufferView"].get<size_t>()];
  uint32_t size = 0;
  std::memcpy(&size, file.data() + 12, sizeof(size));
  std::vector<Number> out(numbers["count"].get<size_t>() * (numbers["type"] == "VEC3" ? 3 : 1));
  std::memcpy(out.data(), file.data() + 28 + size + view.value("byteOffset", size_t{0}) + numbers.value("byteOffset", size_t{0}), out.size() * sizeof(Number));
  return out;
}

// Hills to stand on beside water that is gone through: every place on a triangle is in a cell that lists it, once, and it is
// hit from above however the author wound it.
void CheckSolid() {
  constexpr int kAcross = 24;
  constexpr double kStep = 37.0;
  Piece hills;
  for (int z = 0; z <= kAcross; ++z) {
    for (int x = 0; x <= kAcross; ++x) {
      hills.vertices.push_back({.place = {(x - 12) * kStep, 90.0 * std::sin(x * 0.7) * std::cos(z * 0.9), (z - 12) * kStep}, .normal = {0, 1, 0}});
    }
  }
  for (int z = 0; z < kAcross; ++z) {
    for (int x = 0; x < kAcross; ++x) {
      const uint16_t at = static_cast<uint16_t>(z * (kAcross + 1) + x);
      const uint16_t next = static_cast<uint16_t>(at + kAcross + 1);
      hills.triangles.insert(hills.triangles.end(), {at, next, static_cast<uint16_t>(at + 1)});
      hills.triangles.insert(hills.triangles.end(), {static_cast<uint16_t>(at + 1), static_cast<uint16_t>(next + 1), next});  // the other way around
    }
  }
  const std::vector<Piece> pieces = {hills, hills};
  const uint32_t ground = FindSolidKind(kGroundKind)->surfaces;
  GlbWriter none;
  Check(TriangleHits(pieces, std::vector<uint32_t>{0, 0}, none).is_null(), "solid: nothing is written when all of it is gone through");

  GlbWriter writer;
  const json hits = TriangleHits(pieces, std::vector<uint32_t>{ground, 0}, writer);
  const std::vector<uint8_t> file = writer.Finish();
  uint32_t size = 0;
  std::memcpy(&size, file.data() + 12, sizeof(size));
  const json written = json::parse(file.begin() + 20, file.begin() + 20 + size);
  const json& cubes = hits["units"][0];
  const std::vector<float> places = NumbersOf<float>(file, written, hits["positions"]);
  const std::vector<uint32_t> perCell = NumbersOf<uint32_t>(file, written, cubes["triangles_per_cell"]);
  const std::vector<uint32_t> corners = NumbersOf<uint32_t>(file, written, cubes["corners"]);
  const std::vector<uint32_t> masks = NumbersOf<uint32_t>(file, written, cubes["surface_masks"]);
  Check(places.size() == hills.vertices.size() * 3 && corners.size() == masks.size() * 3 && std::ranges::all_of(masks, [ground](uint32_t mask) { return mask == ground; }), "solid: only the solid piece is written, as ground");

  const auto placeOf = [&places](uint32_t i) { return Vec3{places[i * 3], places[i * 3 + 1], places[i * 3 + 2]}; };
  const std::array<int32_t, 3> low = cubes["low_cell"].get<std::array<int32_t, 3>>();
  std::vector<size_t> firstOf(perCell.size() + 1, 0);
  std::partial_sum(perCell.begin(), perCell.end(), firstOf.begin() + 1, std::plus<size_t>());
  const auto listed = [&](const Vec3& place, const std::array<uint32_t, 3>& triangle) {
    size_t cell = 0;
    size_t stride = 1;
    for (size_t axis = 0; axis < 3; ++axis) {
      cell += static_cast<size_t>(static_cast<int32_t>(std::floor(place[axis] / 100.0)) - low[axis]) * stride;
      stride = axis == 0 ? cubes["row"].get<size_t>() : cubes["layer"].get<size_t>();
    }
    size_t times = 0;
    for (size_t t = firstOf[cell]; t < firstOf[cell + 1]; ++t) {
      times += std::ranges::is_permutation(std::span(corners).subspan(t * 3, 3), triangle) ? 1 : 0;
    }
    return times;
  };
  std::mt19937 random(7);
  std::uniform_real_distribution<double> share(0.02, 0.98);
  size_t missed = 0;
  size_t turned = 0;
  for (size_t t = 0; t + 2 < hills.triangles.size(); t += 3) {
    const std::array<uint32_t, 3> triangle = {hills.triangles[t], hills.triangles[t + 1], hills.triangles[t + 2]};
    for (int i = 0; i < 8; ++i) {
      const double a = share(random);
      const double b = share(random) * (1.0 - a);
      missed += listed(placeOf(triangle[0]) * (1.0 - a - b) + placeOf(triangle[1]) * a + placeOf(triangle[2]) * b, triangle) != 1 ? 1 : 0;
    }
  }
  for (size_t t = 0; t + 2 < corners.size(); t += 3) {
    turned += Cross(placeOf(corners[t + 1]) - placeOf(corners[t]), placeOf(corners[t + 2]) - placeOf(corners[t])).y <= 0.0 ? 1 : 0;
  }
  Check(missed == 0 && turned == 0, "solid: " + std::to_string(missed) + " places are not in the cell they lie in, " + std::to_string(turned) + " triangles face down");
}

// Without a skin everything is on one joint, where the nodes put it.
void CheckRigid() {
  const Sample sample;
  const std::vector<uint8_t> bytes = SampleFile(sample, [](json& file) {
    file["nodes"].back() = {{"name", "Ball"}, {"mesh", 0}, {"translation", {0, 50, 0}}, {"scale", {-1, 1, 1}}};
    file.erase("skins");
    file.erase("animations");
  });
  GltfFile file;
  Rig rig;
  std::vector<Piece> pieces;
  std::vector<std::string> notes;
  std::string why;
  Check(ReadGltf(bytes, file, &why) && Rig::Make(file, {.scale = kScale}, rig, notes, &why) && TakePieces(file, rig, {}, pieces, notes, &why), "a model without bones is read: " + why);
  Check(rig.Joints().size() == 1 && rig.Joints()[0].name == "base", "it has one joint");
  const Vertex& vertex = pieces.front().vertices.front();
  Check(Near(vertex.place, {0, 3, 0.02}) && vertex.joints[0] == 0 && vertex.weights[0] == 1.0f, "which holds everything where its node has it");
  Check(pieces.front().triangles[1] == 2, "and one that is mirrored is turned the right way out");
}

void CheckBroken() {
  struct Broken {
    const char* says;
    std::function<void(json&)> change;
  };
  const Broken broken[] = {
      {"needs KHR_draco", [](json& f) { f["extensionsRequired"] = json::array({"KHR_draco_mesh_compression"}); }},
      {"in another file", [](json& f) { f["buffers"][0]["uri"] = "other.bin"; }},
      {"runs past the end", [](json& f) { f["bufferViews"][0]["byteLength"] = 1 << 30; }},
      {"more than can be read", [](json& f) { f["accessors"][0]["count"] = 4000000000u; }},
      {"runs past the end", [](json& f) { f["accessors"][0]["count"] = 400000u; }},
      {"runs past the end", [](json& f) { f["accessors"][0]["byteOffset"] = -4; }},
      {"runs past the end", [](json& f) { f["bufferViews"][0]["byteStride"] = 3; }},
      {"not a list of 3", [](json& f) { f["accessors"][0]["type"] = "VEC2"; }},
      {"not a list of 3", [](json& f) { f["accessors"][0]["componentType"] = 7; }},
      {"sparse", [](json& f) { f["accessors"][0]["sparse"] = json::object(); }},
      {"names a list that is not there", [](json& f) { f["meshes"][0]["primitives"][0]["attributes"].erase("POSITION"); }},
      {"not one for each", [](json& f) { f["accessors"][1]["count"] = 3; }},
      {"without weights", [](json& f) { f["meshes"][0]["primitives"][0]["attributes"].erase("WEIGHTS_0"); }},
      {"triangle of a vertex", [](json& f) { f["accessors"][0]["count"] = 6; for (int i : {1, 2, 3, 4}) f["accessors"][i]["count"] = 6; }},
      {"names one that is not there", [](json& f) { f["meshes"][0]["primitives"][0]["material"] = 9; }},
      {"names one that is not there", [](json& f) { f["nodes"].back()["mesh"] = 5; }},
      {"child that is not there", [](json& f) { f["nodes"][0]["children"].push_back(99); }},
      {"child that is not there", [](json& f) { f["nodes"][4]["children"].push_back(2); }},
      {"inside itself", [](json& f) { f["nodes"][0]["children"] = json::array({0}); }},
      {"bone that is not there", [](json& f) { f["skins"][0]["joints"][0] = 1; }},
      {"one bind matrix for each", [](json& f) { f["skins"][0]["joints"].erase(0); }},
      {"what is no number", [](json& f) { f["nodes"][0]["translation"][0] = "x"; }},
      {"is not 3 numbers", [](json& f) { f["nodes"][0]["scale"] = {1, 1}; }},
      {"do not go with its times", [](json& f) { f["animations"][0]["samplers"][0]["interpolation"] = "CUBICSPLINE"; }},
      {"do not go with its times", [](json& f) { f["animations"][0]["samplers"][0]["output"] = f["animations"][0]["samplers"][1]["input"]; f["accessors"][f["animations"][0]["samplers"][0]["output"].get<int>()]["type"] = "VEC3"; f["accessors"][f["animations"][0]["samplers"][0]["output"].get<int>()]["count"] = 1; f["animations"][0]["samplers"][0]["input"] = f["meshes"][0]["primitives"][0]["indices"]; }},
      {"at a scale of nothing", [](json& f) { f["nodes"][1]["scale"] = {0, 0, 0}; }},
      {"no mesh with triangles", [](json& f) { f["nodes"].back().erase("mesh"); }},
      {"more than", [](json& f) { for (int i = 0; i < 5000; ++i) f["nodes"].push_back(json::object()); }},
  };
  const Sample sample;
  std::string why;
  Check(ReadAll(SampleFile(sample), &why), "the whole sample is read: " + why);
  for (const Broken& each : broken) {
    why.clear();
    const bool read = ReadAll(SampleFile(sample, each.change), &why);
    Check(!read && why.contains(each.says), std::string("refused as \"") + each.says + "\", and it says \"" + why + "\"");
  }
  std::vector<uint8_t> cut = SampleFile(sample);
  Check(!ReadAll({}, &why) && !ReadAll({cut.begin(), cut.begin() + 15}, &why) && !ReadAll({cut.begin(), cut.end() - 40}, &why), "a file that is cut off is refused");
}

// Bytes and numbers changed at random, always the same way.
void CheckRandom() {
  constexpr int kRounds = 3000;
  const Sample sample;
  const std::vector<uint8_t> good = SampleFile(sample);
  std::mt19937 random(7);
  int read = 0;
  for (int round = 0; round < kRounds; ++round) {
    std::vector<uint8_t> bytes = good;
    const int changes = 1 + static_cast<int>(random() % 4);
    for (int change = 0; change < changes; ++change) {
      const size_t at = random() % bytes.size();
      // In the description a digit for a digit, or it is hardly ever a description still.
      bytes[at] = bytes[at] >= '0' && bytes[at] <= '9' ? static_cast<uint8_t>('0' + random() % 10) : round % 2 == 0 ? static_cast<uint8_t>(random()) : bytes[at];
    }
    std::string why;
    read += ReadAll(bytes, &why) ? 1 : 0;
  }
  std::printf("of %d files changed at random %d were read, the others refused\n", kRounds, read);
}

std::vector<uint8_t> FileBytes(const std::filesystem::path& path) {
  std::ifstream stream(path, std::ios::binary);
  return {std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
}

// The shape keys and the switches of a made model as the renderer looks for them.
void CheckMade(const std::vector<uint8_t>& model) {
  uint32_t size = 0;
  std::memcpy(&size, model.data() + 12, sizeof(size));
  const json graph = json::parse(model.begin() + 20, model.begin() + 20 + size)["extensions"]["DETIP_scenegraph"];
  Check(graph["blend_shape_units"].size() == 1 && graph["blend_shape_units"][0] == json::array({kBlinkTarget, kAngryTarget}), "a model has its shape keys by the game's names");
  size_t shaped = 0;
  size_t hidden = 0;
  size_t drawn = 0;
  for (const json& node : graph["nodes"]) {
    const std::string type = node["type"].get<std::string>();
    if (type == "vertex_buffer" && node["blend_unit"] == 0) {
      ++shaped;
      Check(node["targets"].size() == 2 && node["targets"][1]["stream"] == 2 && node["streams"].size() == 3, "and what they move has all of them");
    }
    if (type == "geometry" || type == "fur_geometry") {
      ++drawn;
      hidden += node["switches"] == json::array({{{"id", 10}, {"value", 1}}}) ? 1 : 0;
    }
  }
  Check(shaped > 0 && hidden * 2 == drawn, "what only a wildcard has waits for its switch");
}

// The sample with a look, and its clip, made and read back by the loaders the game has for an install's.
void CheckLoaded(const LookKind& kind, const std::filesystem::path& donor, const detip::native::assets::Index& index) {
  const std::string what = std::string("look ") + std::string(kind.name) + ": ";
  std::string why;
  const std::vector<uint8_t> installed = FileBytes(donor);
  const std::optional<Look> look = ReadLook(kind, installed, &why);
  Check(look.has_value(), what + "it is in the model it is from: " + why);
  if (!look) {
    return;
  }
  const Sample sample;
  const std::vector<uint8_t> bytes = SampleFile(sample);
  GltfFile file;
  Rig rig;
  std::vector<Piece> pieces;
  std::vector<std::string> notes;
  SampledClip clip;
  Check(ReadGltf(bytes, file, &why) && Rig::Make(file, {.scale = kScale}, rig, notes, &why), what + why);
  const PieceSettings taking{.shapes = PlanShapes(file, {}, notes)};
  Check(TakePieces(file, rig, taking, pieces, notes, &why) && SampleClip(file.clips.front(), rig, {.way = ClipWay::kTravels}, clip, &why), what + why);
  SampleShapes(file.clips.front(), taking.shapes, clip);
  // Once more for a wildcard alone.
  pieces.push_back(pieces.front());
  pieces.back().shownWhen = {{.id = 10, .on = 1}};
  Surface surface{.name = "Skin", .look = &*look, .picture = "aid_texture_sample"};
  surface.lengths = "aid_texture_sample_fur";
  surface.shadow = "aid_texture_sample_shadow";
  surface.solid = FindSolidKind(kGroundKind)->surfaces;
  Surface other = surface;
  if (const std::string inner = std::string(kind.donor) + "#0"; index.FindName(inner) >= 0) {
    other.picture = inner;  // one inside a model of the game's
  }
  ModelSettings settings{.name = "aid_model_sample", .surfaces = {surface, other}, .roles = {{"head", rig.Find("Head")}}, .stands = BoxOf(pieces, [](uint32_t) { return true; }), .shapes = taking.shapes.targets, .ground = FindPlotGround("sand")};
  const std::vector<uint8_t> model = ModelFile(pieces, rig, settings, &why);
  Check(!model.empty(), what + "a model is made: " + why);
  if (kind.sheer && !model.empty()) {
    CheckSheer(model, 8, 2);
  }
  if (!model.empty()) {
    CheckMade(model);
  }
  if (kind.cut && !model.empty()) {
    CheckCut(model);
  }

  const detip::native::assets::IndexRow row{.name = settings.name, .type = "model", .file = "model/sample.glb"};
  const std::filesystem::path sampleFile = donor.parent_path() / "sample.glb";  // which is not there: it says where the donor's textures are
  detip::native::assets::Loaded loaded;
  const bool read = detip::native::assets::LoadModelGlb(model, {row, sampleFile, index}, loaded, &why);
  Check(read, what + "the model is loaded: " + why);
  if (read && loaded.release != nullptr) {
    loaded.release(loaded.data);
  }

  const std::vector<uint8_t> animation = ClipFile(clip, rig, "aid_anim_sample", &why);
  const std::filesystem::path place = std::filesystem::temp_directory_path() / "authored_check.glb";
  std::ofstream(place, std::ios::binary).write(reinterpret_cast<const char*>(animation.data()), static_cast<std::streamsize>(animation.size()));
  loaded = {};
  const bool played = detip::native::assets::LoadAnimationGlb(place, loaded, &why);
  Check(played, what + "the clip is loaded: " + why);
  if (played && loaded.release != nullptr) {
    loaded.release(loaded.data);
  }
  std::error_code error;
  std::filesystem::remove(place, error);
}

// From where on a wild coat is white: between two of its colours however near they are to each other, and not where one has
// only a grain.
void CheckWild() {
  CoatTones pale;
  pale.Add(0.76, 5.0);
  pale.Add(0.78, 1.0);
  pale.Add(0.87, 4.0);
  Check(pale.WildCut() > 0.79 && pale.WildCut() < 0.86, "a pale coat is black and white between its two colours");
  Check(pale.WildCutFor(0.5) > 0.76 && pale.WildCutFor(0.5) < 0.78 && pale.WildCutFor(0.35) > 0.8 && pale.WildCutFor(1.0) < 0.76, "and as white as it is asked to be");
  CoatTones spotted;
  spotted.Add(0.2, 0.5);
  spotted.Add(0.6, 5.0);
  spotted.Add(0.9, 4.5);
  Check(spotted.WildCut() > 0.6 && spotted.WildCut() < 0.9, "a small dark spot does not leave all the rest white");
  CoatTones plain;
  plain.Add(0.79, 1.0);
  plain.Add(0.80, 1.0);
  Check(plain.WildCut() >= 1.0, "a coat of one colour is all black");
}

// A body bound with its legs stretched out to the sides, and what is worn on it as it stands: a shoe is upright under the foot
// then, glasses are at the eyes whatever hair the head has, and a saddle is on the back and not on a foot.
void CheckStretched() {
  BodyShape game;
  game.joints = {{.low = {-2, 2, -3}, .high = {2, 8, 3}}, {.low = {-2, 6, 3}, .high = {2, 10, 7}}, {.low = {1, 0, -1}, .high = {2, 3, 0}}, {.low = {-2, 0, -1}, .high = {-1, 3, 0}}, {.low = {-1, 1, -5}, .high = {1, 5, -3}}, {.low = {-1.5, 7, 6}, .high = {-0.5, 8, 7}}, {.low = {0.5, 7, 6}, .high = {1.5, 8, 7}}};
  game.head = {.centre = {0, 8, 5}, .radius = 2};
  game.body = {.centre = {0, 5, 0}, .radius = 3.5};
  game.headJoint = 1;
  game.rightEyeJoint = 5;
  game.leftEyeJoint = 6;

  // The same with legs of two joints that lie flat at a height of 3, and with a head twice as high for its hair.
  BodyShape own = game;
  own.joints[1].high.y = 14;
  own.head = {.centre = {0, 10, 5}, .radius = 3};
  own.joints[2] = {.low = {4, 2.5, -1}, .high = {5, 3.5, 0}};
  own.joints[3] = {.low = {-5, 2.5, -1}, .high = {-4, 3.5, 0}};
  own.joints.push_back({.low = {2, 2.5, -1}, .high = {4, 3.5, 0}});
  own.joints.push_back({.low = {-4, 2.5, -1}, .high = {-2, 3.5, 0}});
  own.parents = {kNone, 0, 7, 8, 0, 1, 1, 0, 0};
  own.standing = own.joints;
  own.stance.resize(own.joints.size());
  const double turn = std::sqrt(0.5);
  for (const auto& [foot, shin, side] : {std::array{2, 7, 1}, std::array{3, 8, -1}}) {
    // Turned down about the hip, which is 2 out and 4 up as it stands.
    const Transform hangs = Moved({2.0 * side, 4.0, 0.0}) * FromParts({}, {0.0, 0.0, -side * turn, turn}, {1.0, 1.0, 1.0}) * Moved({-2.0 * side, -3.0, 0.0});
    for (const int joint : {foot, shin}) {
      own.stance[joint] = hangs;
      own.standing[joint] = {};
      own.standing[joint].Add(hangs.Apply(own.joints[joint].low));
      own.standing[joint].Add(hangs.Apply(own.joints[joint].high));
    }
  }

  const std::vector<WornJoint> byHead = FitWorn(game, own, WornBy::kHead);
  const std::vector<WornJoint> byEyes = FitWorn(game, own, WornBy::kEyes);
  const auto putOn = [](const WornJoint& joint, const Vec3& at) { return joint.held.Apply(at * joint.size + joint.move); };
  Check(byHead[2].joint == 2 && byHead[3].joint == 3, "a shoe is on the foot and not on the shin");
  const Vec3 sole = own.stance[2].Apply(putOn(byHead[2], {1.5, 0.0, -0.5}));
  const Vec3 above = own.stance[2].Apply(putOn(byHead[2], {1.5, 1.0, -0.5}));
  Check(std::fabs(sole.y - own.standing[2].low.y) < 1e-9 && std::fabs(above.x - sole.x) < 1e-9 && above.y > sole.y, "and it is upright under it as the body stands");
  Check(Length(putOn(byEyes[1], {0.0, 7.5, 7.0}) - Vec3{0.0, 7.5, 7.0}) < 1e-9, "glasses are at the eyes");
  Check(byHead[1].size > 1.4 && putOn(byHead[1], {0.0, 10.0, 5.0}).y > 12.0, "a hat is on the top of the head");
  Check(byHead[4].joint == 4 && Length(putOn(byHead[4], {0.0, 6.0, -3.0}) - Vec3{0.0, 6.0, -3.0}) < 1e-9, "a saddle is where the back is");
}

// Every pinata of the game's has a shape, and what is worn on it is worn where it was when it is put on the same body.
void CheckWorn(const std::filesystem::path& content) {
  int shapes = 0;
  for (const auto& entry : std::filesystem::directory_iterator(content / "model")) {
    const std::string name = entry.path().filename().string();
    if (!name.starts_with("aid_model_pinata_actor_animal_") || !name.ends_with("_default.glb")) {
      continue;
    }
    std::string why;
    const std::optional<BodyShape> shape = ReadShape(FileBytes(entry.path()), &why);
    Check(shape.has_value(), name + " has a shape: " + why);
    if (!shape) {
      continue;
    }
    ++shapes;
    const std::vector<WornJoint> worn = FitWorn(*shape, *shape, WornBy::kHead);
    bool same = worn.size() == shape->joints.size();
    for (const std::vector<WornJoint>& joints : {worn, FitWorn(*shape, *shape, WornBy::kEyes)}) {
      for (const WornJoint& joint : joints) {
        same = same && std::fabs(joint.size - 1.0) < 1e-9 && Length(joint.move) < 1e-6;
      }
    }
    Check(same, name + " wears its own as it is");
    WornJoint larger = worn.front();
    larger.Adjust(2.0, {0.0, 1.0, 0.0});
    Check(Length(larger.centre * larger.size + larger.move - larger.centre - Vec3{0.0, 1.0, 0.0}) < 1e-9, name + ": what is made larger stays around its middle");
  }
  std::printf("%d of the game's pinatas have a shape\n", shapes);
}

void CheckWithInstall(const std::filesystem::path& content) {
  detip::native::assets::Index index;
  if (std::string why; !index.Load(content, &why)) {
    std::printf("the game's loaders are left out: %s\n", why.c_str());
    return;
  }
  for (const LookKind& kind : LookKinds()) {
    const std::filesystem::path donor = content / "model" / (std::string(kind.donor) + ".glb");
    if (std::filesystem::exists(donor)) {
      CheckLoaded(kind, donor, index);
    } else {
      std::printf("look %s is not checked: there is no %s\n", std::string(kind.name).c_str(), donor.string().c_str());
    }
  }
  CheckWorn(content);
}

void Describe(const char* path) {
  const std::vector<uint8_t> bytes = FileBytes(path);
  GltfFile file;
  Rig rig;
  std::vector<Piece> pieces;
  std::vector<std::string> notes;
  std::string why;
  Check(ReadGltf(bytes, file, &why) && Rig::Make(file, {}, rig, notes, &why), path + std::string(" is read: ") + why);
  const PieceSettings settings{.shapes = PlanShapes(file, {}, notes)};
  Check(TakePieces(file, rig, settings, pieces, notes, &why), path + std::string(" is taken: ") + why);
  for (const std::string& target : settings.shapes.targets) {
    std::printf("  shape key for %s\n", target.c_str());
  }
  for (const std::string& note : file.notes) {
    std::printf("  %s\n", note.c_str());
  }
  for (const std::string& note : notes) {
    std::printf("  %s\n", note.c_str());
  }
  for (const RigJoint& joint : rig.Joints()) {
    std::printf("  joint %-16s parent %3d mirror %3d at %8.1f %8.1f %8.1f\n", joint.name.c_str(), static_cast<int>(joint.parent), static_cast<int>(joint.mirror), joint.bind.x, joint.bind.y, joint.bind.z);
  }
  for (const Piece& piece : pieces) {
    std::printf("  piece of \"%s\": %zu vertices, %zu triangles\n", piece.material != kNone ? file.materials[piece.material].name.c_str() : "", piece.vertices.size(), piece.triangles.size() / 3);
  }
  for (const GltfClip& clip : file.clips) {
    SampledClip sampled;
    Check(SampleClip(clip, rig, {.way = ClipWay::kTravels}, sampled, &why), "clip \"" + clip.name + "\" is taken: " + why);
    double farthest = 0.0;
    Box box;
    for (uint32_t frame = 0; frame < sampled.frames; ++frame) {
      const std::vector<Transform> theirs = rig.PoseOf(&clip, sampled.at[frame]);
      const std::vector<Transform> ours = sampled.PoseAt(rig, frame);
      for (const Piece& piece : pieces) {
        for (const Vertex& vertex : piece.vertices) {
          const Vec3 place = PosedPlace(vertex, ours);
          box.Add(place);
          farthest = std::max(farthest, Length(PosedPlace(vertex, theirs) - place - sampled.way[frame]));
        }
      }
    }
    std::printf("  clip %-16s %3u frames, moves %8.1f %8.1f, box %6.0f %6.0f %6.0f to %6.0f %6.0f %6.0f, skew %.3f %s, off by %.3f\n", clip.name.c_str(), sampled.frames, sampled.way.back().x, sampled.way.back().z, box.low.x, box.low.y, box.low.z, box.high.x, box.high.y, box.high.z, sampled.skew, sampled.skewed.c_str(), farthest);
  }
}

}  // namespace

int main(int argc, char** argv) {
  CheckPoses();
  CheckShapes();
  CheckStretched();
  CheckWild();
  CheckSplit();
  CheckRigid();
  CheckSolid();
  CheckBroken();
  CheckRandom();
  for (int i = 1; i < argc; ++i) {
    if (std::string_view(argv[i]) == "--content" && i + 1 < argc) {
      CheckWithInstall(argv[++i]);
    } else {
      Describe(argv[i]);
    }
  }
  std::printf("%s\n", g_failed == 0 ? "every check holds" : "some checks failed");
  return g_failed == 0 ? 0 : 1;
}
