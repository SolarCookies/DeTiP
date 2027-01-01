// The cutscene converter (docs/native_install.md 2.5 and 10.4, Cutscene and cutsceneevents): the 556 cutscene assets,
// aid_cutscene_<name>, each to content/cutscene/<name>.json and, beside it, the glb of each object's animation,
// content/cutscene/<name>/<object>.glb. A cutscene is what the cutscene player plays (cutsceneInstCreate, 821F6988):
// its objects, each a model made from its name's stats and moved by its own animation, and its cameras, the last of
// which the game's camera follows. Its event list is an asset of its own (cutsceneevents, cutsceneevents.cpp).
//
// The caff holds the cutscene (asset 0), the pool of its animations' joint and blend shape names (asset 1), then one
// animation asset per object. The cutscene is one big endian .data block (dbCutscene_s, game/db/db_types.h; the beta
// PDB's names are not known, the names below are proposed after the cutscene player's readers):
//
//   +0   numFrames (16 bits), numCameras (8), numAnimations (8)
//   +4   duration (float, seconds)
//   +8   cameras: numCameras records of 0x70 bytes, each its name (a pointer to its text) and its dbCamera_s: nine
//        float streams (position x, y, z, rotation x, y, z, w, lens, aspect), each its key count (16 bits, then 16
//        zero bits), its duration and its keys (a pointer to that many floats, spread evenly over the duration)
//   +12  animations: numAnimations records of 20 bytes, each its name (a pointer to its text, the object's model aid
//        name), 4 zero bytes, its animation (a pointer to the start of an animation asset of the caff), its model
//        scale (float), its tag (byte), its flags (byte, bit 0 a shadow), 2 zero bytes
//
// then the names and the keys. Every pointer of the block is one of those, and every byte none of them covers is zero.
//
// The json keeps the head and the records by those names, the objects one a line, the cameras one a line, each stream
// {"duration", "keys"}; each object's "animation" is its glb, from the json's folder:
//
//   {"asset": "aid_cutscene_pinata_actor_animal_ant_appear", "aid": "...", "numFrames": 841, "duration": 14.0,
//    "animations": [{"name": "aid_model_pinata_actor_animal_ant_default", "modelScale": 0.275, "tag": 0, "flags": 1,
//                    "animation": "aid_cutscene_pinata_actor_animal_ant_appear/0.glb"}],
//    "cameras": [{"name": "perspShape", "position": [{"duration": 14.0, "keys": [...]}, ...], "rotation": [...],
//                 "lens": {...}, "aspect": {...}}]}
//
// Each object's animation is converted exactly as an animation asset is (animations.cpp: a glb with DETIP_animation,
// every frame decoded and written back bit for bit); a frame that does not write back refuses the cutscene. Refused
// too: a pointer the layout does not name, a name that is not text, a record or keys past the block, an animation
// pointer that does not start an animation asset of the caff, a byte nothing covers that is not zero.

#include <algorithm>
#include <format>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "install/animations.h"
#include "install/asset_reader.h"
#include "install/converters/converter.h"
#include "install/converters/record_fields.h"

namespace detip::install {

namespace {

using fields::Json;

constexpr uint32_t kVersion = 1;
constexpr std::string_view kTypes[] = {"cutscene"};
constexpr std::string_view kFolder = "cutscene/";

constexpr uint32_t kHeadBytes = 16;
constexpr uint32_t kNumFrames = 0, kNumCameras = 2, kNumAnimations = 3, kDuration = 4, kCameras = 8, kAnimations = 12;
constexpr uint32_t kCameraBytes = 0x70, kCameraName = 0, kCameraStreams = 4;
constexpr uint32_t kStreamBytes = 12, kStreamNumKeys = 0, kStreamDuration = 4, kStreamKeys = 8;
constexpr uint32_t kAnimationBytes = 20, kAnimationName = 0, kAnimationAsset = 8, kModelScale = 12, kTag = 16, kFlags = 17;
constexpr uint32_t kNameBytes = 128;  // dbCutsceneAnimation_s and dbCutsceneCamera_s keep a name in 128 bytes

// The nine streams of a camera, by the json's names: position x, y, z, rotation x, y, z, w, lens, aspect.
constexpr uint32_t kPositionStreams = 3, kRotationStreams = 4, kLensStream = 7, kStreams = 9;

std::string CutsceneFile(const CaffOwner& owner) { return std::string(kFolder) + owner.name + ".json"; }

// An object's animation glb, from the json's folder and from the content folder.
std::string AnimationName(const CaffOwner& owner, uint32_t object) { return std::format("{}/{}.glb", owner.name, object); }

void Plan(const CaffContents& contents, const CaffOwner& owner, std::vector<PlannedFile>& files) {
  if (owner.type == kTypes[0]) files.push_back({CutsceneFile(owner), owner.name});
}

// Reads the cutscene block, noting every byte it covers and every pointer slot it reads; the first problem is kept.
class Reader {
 public:
  explicit Reader(const Caff& caff) : caff_(caff), r_(caff, 0), covered_(r_.data().size(), false) {}

  const AssetReader& reader() const { return r_; }
  const std::string& problem() const { return problem_; }
  bool ok() const { return problem_.empty(); }

  void Fail(std::string why) {
    if (problem_.empty()) problem_ = std::move(why);
  }

  // The bytes [at, at + bytes) of the block are a record or keys; false (noted) past the block.
  bool Cover(uint32_t at, uint64_t bytes, std::string_view what) {
    if (!r_.Has(at, bytes)) {
      Fail(std::format("{} at +0x{:X} ({} bytes) runs past the cutscene's {} bytes", what, at, bytes, r_.data().size()));
      return false;
    }
    std::fill(covered_.begin() + at, covered_.begin() + at + bytes, true);
    return true;
  }

  // The offset a pointer slot of the block points at in the block, or none for a null slot (a slot that points
  // elsewhere is noted).
  std::optional<uint32_t> Pointer(uint32_t slot, std::string_view what) {
    slots_.insert(slot);
    const std::optional<AssetReader::Target> target = r_.Pointer(slot);
    if (!target) {
      if (r_.U32(slot) != 0) Fail(std::format("{} at +0x{:X} is not a pointer", what, slot));
      return std::nullopt;
    }
    if (target->section != r_.asset().data_section) {
      Fail(std::format("{} at +0x{:X} points out of the cutscene", what, slot));
      return std::nullopt;
    }
    return target->offset;
  }

  // The text a name slot points at, its zero covered.
  std::string Name(uint32_t slot, std::string_view what) {
    const std::optional<uint32_t> at = Pointer(slot, what);
    if (!at) {
      Fail(std::format("{} at +0x{:X} has no name", what, slot));
      return {};
    }
    const std::string text = r_.String(*at);
    if (!Cover(*at, text.size() + 1, what)) return {};
    if (text.size() >= kNameBytes || !std::all_of(text.begin(), text.end(), [](char c) { return c >= 0x20 && c < 0x7F; })) Fail(std::format("{} at +0x{:X}: \"{}\" is not a name of at most {} characters", what, *at, text, kNameBytes - 1));
    return text;
  }

  // One float stream: {"duration", "keys"}.
  Json Stream(uint32_t at, std::string_view what) {
    const uint32_t keys = r_.U16(at + kStreamNumKeys);
    if (r_.U16(at + kStreamNumKeys + 2) != 0) Fail(std::format("{} at +0x{:X} has bits after its key count", what, at));
    Json stream = {{"duration", fields::FloatJson(r_.U32(at + kStreamDuration))}, {"keys", Json::array()}};
    const std::optional<uint32_t> from = Pointer(at + kStreamKeys, what);
    if (keys != 0 && !from) Fail(std::format("{} at +0x{:X} has {} keys and no pointer to them", what, at, keys));
    if (!from || !Cover(*from, uint64_t(keys) * 4, what)) return stream;
    for (uint32_t k = 0; k < keys; ++k) stream["keys"].push_back(fields::FloatJson(r_.U32(*from + 4 * k)));
    return stream;
  }

  // The animation asset an object's pointer starts: its index in the caff, none (noted) for anything else.
  std::optional<uint32_t> Animation(uint32_t slot, std::string_view what) {
    slots_.insert(slot);
    const std::optional<AssetReader::Target> target = r_.Pointer(slot);
    for (uint32_t a = 1; target && target->offset == 0 && a < caff_.assets.size(); ++a) {
      if (caff_.assets[a].data_section == target->section && caff_.assets[a].tag.name != "pool") return a;
    }
    Fail(std::format("{} at +0x{:X} does not point at the start of an animation asset of the caff", what, slot));
    return std::nullopt;
  }

  // False (noted) when a pointer of the block is one the layout does not name, or a byte nothing covers is not zero.
  bool Rest() {
    const uint32_t section = r_.asset().data_section;
    for (const CaffRelocations& group : caff_.relocations) {
      if (group.source != section) continue;
      for (const uint32_t slot : group.slots) {
        if (!slots_.contains(slot)) Fail(std::format("the pointer at +0x{:X} is not one the layout names", slot));
      }
    }
    for (size_t i = 0; i < covered_.size() && ok(); ++i) {
      if (!covered_[i] && r_.data()[i] != 0) Fail(std::format("its byte at +0x{:X} is 0x{:02x}, which nothing holds", i, r_.data()[i]));
    }
    return ok();
  }

 private:
  const Caff& caff_;
  AssetReader r_;
  std::vector<bool> covered_;
  std::set<uint32_t> slots_;
  std::string problem_;
};

void Convert(const CaffWork& work, std::vector<ConvertedFile>& files) {
  ConvertedFile file;
  file.file = CutsceneFile(work.owner);
  file.asset = work.owner.name;
  const auto fail = [&](std::string why) {
    file.problem = std::move(why);
    files.push_back(std::move(file));
  };
  if (work.caff.assets.empty() || work.caff.assets[0].data.empty()) return fail("the caff has no cutscene asset");
  Reader read(work.caff);
  const AssetReader& r = read.reader();
  read.Cover(0, kHeadBytes, "the head");
  const uint32_t numCameras = r.U8(kNumCameras);
  const uint32_t numAnimations = r.U8(kNumAnimations);

  // The objects and their animations.
  std::vector<Json> animations;
  uint64_t framesChecked = 0, framesReencoded = 0, glbBytes = 0;
  const std::optional<uint32_t> animationsAt = read.Pointer(kAnimations, "the animations");
  if (numAnimations != 0 && (!animationsAt || !read.Cover(*animationsAt, uint64_t(numAnimations) * kAnimationBytes, "the animations"))) return fail(read.ok() ? "it has animations and no pointer to them" : read.problem());
  for (uint32_t i = 0; i < numAnimations && read.ok(); ++i) {
    const uint32_t at = *animationsAt + i * kAnimationBytes;
    const std::string what = std::format("animation {}", i);
    Json object = {{"name", read.Name(at + kAnimationName, what)}, {"modelScale", fields::FloatJson(r.U32(at + kModelScale))}, {"tag", r.U8(at + kTag)}, {"flags", r.U8(at + kFlags)}, {"animation", AnimationName(work.owner, i)}};
    if (r.U32(at + 4) != 0 || r.U16(at + kFlags + 1) != 0) read.Fail(std::format("{} at +0x{:X} has bytes no member holds", what, at));
    const std::optional<uint32_t> asset = read.Animation(at + kAnimationAsset, what);
    if (!asset) break;
    const CaffOwner owner{std::format("{}#{}", work.owner.name, *asset), "anim", work.owner.aid};
    ConvertedAnimation animation = ConvertAnimationAsset(work.caff, *asset, owner);
    if (!animation.problem.empty() || !animation.facts.problem.empty()) return fail(std::format("{}: {}", what, animation.problem.empty() ? animation.facts.problem : animation.problem));
    if (animation.facts.frames_reencoded != animation.facts.frames_checked) return fail(std::format("{}: {} of its {} frames did not write back bit for bit", what, animation.facts.frames_checked - animation.facts.frames_reencoded, animation.facts.frames_checked));
    framesChecked += animation.facts.frames_checked;
    framesReencoded += animation.facts.frames_reencoded;
    glbBytes += animation.glb.size();
    file.companions.push_back({std::string(kFolder) + AnimationName(work.owner, i), std::move(animation.glb)});
    animations.push_back(std::move(object));
  }

  // The cameras.
  std::vector<Json> cameras;
  const std::optional<uint32_t> camerasAt = read.Pointer(kCameras, "the cameras");
  if (numCameras != 0 && (!camerasAt || !read.Cover(*camerasAt, uint64_t(numCameras) * kCameraBytes, "the cameras"))) return fail(read.ok() ? "it has cameras and no pointer to them" : read.problem());
  for (uint32_t c = 0; c < numCameras && read.ok(); ++c) {
    const uint32_t at = *camerasAt + c * kCameraBytes;
    const std::string what = std::format("camera {}", c);
    Json camera = {{"name", read.Name(at + kCameraName, what)}, {"position", Json::array()}, {"rotation", Json::array()}};
    for (uint32_t s = 0; s < kStreams; ++s) {
      Json stream = read.Stream(at + kCameraStreams + s * kStreamBytes, std::format("{} stream {}", what, s));
      if (s < kPositionStreams) {
        camera["position"].push_back(std::move(stream));
      } else if (s < kPositionStreams + kRotationStreams) {
        camera["rotation"].push_back(std::move(stream));
      } else if (s == kLensStream) {
        camera["lens"] = std::move(stream);
      } else {
        camera["aspect"] = std::move(stream);
      }
    }
    cameras.push_back(std::move(camera));
  }
  if (!read.Rest()) return fail(read.problem());

  const Json head = {{"numFrames", r.U16(kNumFrames)}, {"duration", fields::FloatJson(r.U32(kDuration))}};
  file.bytes = fields::Document(work.owner, head, {{"animations", animations}, {"cameras", cameras}});
  file.facts = {{"asset", work.owner.name}, {"aid", work.owner.aid}, {"size", r.data().size()}, {"animations", numAnimations}, {"cameras", numCameras}, {"frames", r.U16(kNumFrames)}, {"duration", r.F32(kDuration)}, {"glb_bytes", glbBytes}, {"frames_checked", framesChecked}, {"frames_reencoded", framesReencoded}};
  files.push_back(std::move(file));
}

std::vector<std::string> Columns() { return {"asset", "aid", "size", "animations", "cameras", "frames", "duration", "glb_bytes"}; }

std::vector<std::string> Row(const nlohmann::json& facts) {
  return {facts.value("asset", ""), facts.value("aid", ""), std::to_string(facts.value("size", 0)), std::to_string(facts.value("animations", 0)), std::to_string(facts.value("cameras", 0)), std::to_string(facts.value("frames", 0)), std::format("{}", facts.value("duration", 0.0f)), std::to_string(facts.value("glb_bytes", uint64_t(0)))};
}

// The objects, cameras and animation frames of the run; a frame that did not write back fails it.
void Summarise(std::span<const OutputRecord* const> outputs, ConverterSummary& summary) {
  if (outputs.empty()) return;
  uint64_t animations = 0, cameras = 0, checked = 0, reencoded = 0, glbBytes = 0;
  for (const OutputRecord* record : outputs) {
    animations += record->facts.value("animations", 0u);
    cameras += record->facts.value("cameras", 0u);
    checked += record->facts.value("frames_checked", uint64_t(0));
    reencoded += record->facts.value("frames_reencoded", uint64_t(0));
    glbBytes += record->facts.value("glb_bytes", uint64_t(0));
  }
  summary.lines.push_back(std::format("Cutscenes: {} assets, {} objects ({:.1f} MiB of animation glb), {} cameras, {} of {} animation frames written back bit for bit", outputs.size(), animations, double(glbBytes) / (1024.0 * 1024.0), cameras, reencoded, checked));
  summary.failed = reencoded != checked;
}

}  // namespace

extern const Converter kCutsceneConverter;
const Converter kCutsceneConverter{
    .name = "cutscene",
    .option = "cutscenes",
    .version = kVersion,
    .types = kTypes,
    .plan = Plan,
    .convert = Convert,
    .facts_table = {"cutscene.csv", Columns, Row},
    .summarise = Summarise,
};

}  // namespace detip::install
