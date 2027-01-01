#include "game/modding/models/model_maker.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <utility>

#include "assets/asset_made.h"
#include "assets/authored/authored_solid.h"
#include "assets/authored/body_shape.h"
#include "fabric/content/content.h"
#include "fabric/names.h"
#include "game/modding/models/model_clips.h"
#include "game/modding/models/model_egg.h"
#include "game/modding/models/model_faces.h"
#include "game/modding/models/model_gaze.h"
#include "game/modding/models/model_pictures.h"
#include "game/modding/models/model_portrait.h"
#include "game/modding/models/model_wild.h"
#include "game/modding/things/thing_class.h"
#include "game/modding/things/thing_names.h"
#include "game/modding/things/thing_record.h"
#include "platform/platform_log.h"

namespace detip::native::modding::models {

using namespace assets::authored;

namespace {

constexpr std::string_view kDefaultLook = "paper";
constexpr std::string_view kSheerLook = "translucent";  // of a material the file has blended with what is behind it
constexpr std::string_view kCutLook = "leaves";         // and of one it has cut out
constexpr std::string_view kPinataKind = "pinata_actor_animal";
constexpr std::string_view kKindPrefix = "pinata_";
constexpr std::string_view kFlyerLike = "dragonfly";  // what a pinata is like when nothing says so
constexpr std::string_view kWalkerLike = "worm";
constexpr std::string_view kTimelineEvents = "timeline";  // those every pinata has whatever it is doing
constexpr double kSolid = 0.98;                           // an alpha over this is a solid one
constexpr double kHairShare = 0.015;                      // the fur's length of the model's, about what most of the game's pinatas have
constexpr double kLandingRoom = 1.5;                      // the game has a pinata land from this far over its size, or from as high as its landing clip starts
constexpr double kUnlike = 1.5;                           // how many times as fast as what it is like, or as slow, is worth a word
constexpr double kLargestSkew = 0.1;                      // a bone further out of square than this is seen to be wrong

std::string Listed(const std::vector<std::string>& names) {
  std::string list;
  for (const std::string& name : names) {
    list += list.empty() ? name : ", " + name;
  }
  return list;
}

// Of what a triangle is on a picture, the middle of its corners' texels and its own middle's.
double OnPicture(const Picture& picture, const Triangle& triangle, const std::function<double(const uint8_t* texel)>& read) {
  constexpr size_t kChannels = 4;
  const auto at = [&](double u, double v) {
    const auto place = [](double part, uint32_t size) { return std::min(static_cast<size_t>((part - std::floor(part)) * size), size_t{size} - 1); };
    return read(&picture.rgba[(place(v, picture.height) * picture.width + place(u, picture.width)) * kChannels]);
  };
  double sum = 0.0;
  double u = 0.0;
  double v = 0.0;
  for (const Vertex* const corner : triangle) {
    sum += at(corner->uv[0], corner->uv[1]);
    u += corner->uv[0] / 3.0;
    v += corner->uv[1] / 3.0;
  }
  return (sum + at(u, v)) / 4.0;
}

}  // namespace

std::optional<MadeModel> ModelMaker::Make(std::string* why) {
  if (!ReadFile(why)) {
    return std::nullopt;
  }
  PlanBody();
  if (!Fit(why) || !MakeSurfaces(why)) {
    return std::nullopt;
  }
  if (kind_ == kPinataKind) {
    ReadColours();
    FitWild();
  }
  if (!MakeBody(why)) {
    return std::nullopt;
  }
  MakePictures();
  MakeGaze();
  FindLike();
  MakeClips();
  return MadeModel{.name = name_, .asset = AssetOf("model", "default"), .like = like_, .likeAlone = likeAlone_, .icon = icon_, .shape = shape_, .wearing = model_.accessories};
}

void ModelMaker::FindLike() {
  const things::ThingClass* const thingClass = things::ClassOfKind(std::string_view(kind_).substr(kKindPrefix.size()));
  if (thingClass == nullptr) {
    return;
  }
  if (!profile_.like.empty()) {
    like_ = things::GameTagNamed(thingClass->tagClass, profile_.like);
    if (like_ == tags::kNoTag || !things::HasRecord(like_)) {
      Warn("its rig says it is like \"{}\", which is no {} of the game{}", profile_.like, thingClass->word, things::DidYouMean(profile_.like, things::GameNamesOf(thingClass->tagClass)));
      like_ = tags::kNoTag;
    }
  }
  if (like_ == tags::kNoTag && kind_ == kPinataKind) {
    likeAlone_ = things::GameTagNamed(thingClass->tagClass, OwnClip(kFlyClip) ? kFlyerLike : kWalkerLike);
  }
  if (const int32_t like = like_ != tags::kNoTag ? like_ : likeAlone_; like != tags::kNoTag) {
    std::string why;
    things::StatsRecord record;
    if (record.Read(assets::ReadAsset(things::StatsAssetOf(like), &why).Text(), &why)) {
      likeModel_ = record.CommonText(things::kAssetModel);
      likeScale_ = record.Number(thingClass->Common(things::kDrawnScale));
    }
  }
}

std::string ModelMaker::AssetOf(std::string_view type, std::string_view end) const {
  return std::format("aid_{}_{}_{}_{}", type, kind_, name_, end);
}

bool ModelMaker::ReadFile(std::string* why) {
  const std::optional<std::filesystem::path> path = fabric::content::MeshModelOf(model_.mesh, why);
  if (!path) {
    return false;
  }
  std::ifstream stream(*path, std::ios::binary);
  bytes_.assign(std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>());
  if (!ReadGltf(bytes_, file_, why)) {
    *why = std::format("{}: {}", fabric::Utf8(path->filename()), *why);
    return false;
  }
  for (const std::string& note : file_.notes) {
    Warn("{}", note);
  }
  return true;
}

void ModelMaker::PlanBody() {
  std::vector<std::string> notes;
  for (const auto& [key, role] : model_.shapes) {
    if (std::ranges::none_of(file_.meshes, [&key](const GltfMesh& mesh) { return std::ranges::find(mesh.shapes, key) != mesh.shapes.end(); })) {
      notes.push_back(std::format("it has no shape key \"{}\", which its \"shapes\" names", key));
    }
  }
  body_.shapes = PlanShapes(file_, model_.shapes, notes);
  if (kind_ == kPinataKind) {
    body_.shownWhen = ShownWhen(file_, model_.wildcards ? *model_.wildcards : WildcardsByName(file_), notes);
  }
  for (const std::string& note : notes) {
    Warn("{}", note);
  }
}

bool ModelMaker::TakeBody(double scale, std::vector<std::string>& notes, std::string* why) {
  notes.clear();
  pieces_.clear();
  RigSettings settings{.scale = scale, .facing = profile_.facing, .root = profile_.root};
  for (const auto& [role, bone] : profile_.joints) {
    settings.keep.push_back(bone);
  }
  if (!profile_.lift.empty()) {
    settings.keep.push_back(profile_.lift);
  }
  if (!Rig::Make(file_, settings, rig_, notes, why) || !TakePieces(file_, rig_, body_, pieces_, notes, why)) {
    return false;
  }
  if (PlainFirst(pieces_) == 0) {
    *why = "all its meshes are its wildcards', and none is there without one";
    return false;
  }
  SampledClip stands;
  const Playing playing = ClipFor(kStandClip);
  if (!SampleClip(*playing.clip, rig_, playing.settings, stands, why)) {
    return false;
  }
  stance_ = stands.PoseAt(rig_, 0);
  stands_ = {};
  for (const Piece& piece : PlainOf(pieces_)) {
    for (const Vertex& vertex : piece.vertices) {
      stands_.Add(PosedPlace(vertex, stance_));
    }
  }
  return true;
}

bool ModelMaker::Fit(std::string* why) {
  std::vector<std::string> notes;
  if (!TakeBody(1.0, notes, why)) {
    return false;
  }
  const double length = stands_.Size().z;
  if (model_.length == 0.0) {
    Warn("it has no \"length\", so it is as large as its file says: {:.1f} long, and a dragonfly is 18", length);
  } else if (!(length > 0.0)) {
    *why = "it is flat from front to back, so it can't be made as long as its \"length\" says";
    return false;
  } else if (!TakeBody(model_.length / length, notes, why)) {
    return false;
  }
  for (const std::string& note : notes) {
    Warn("{}", note);
  }
  if (!profile_.lift.empty() && rig_.Find(profile_.lift) == kNone) {
    Warn("it has no bone \"{}\", which its rig says lifts it", profile_.lift);
  }
  return true;
}

const Look* ModelMaker::LookNamed(std::string_view name, std::string* why) {
  if (const auto found = looks_.find(name); found != looks_.end()) {
    return &found->second;
  }
  const LookKind& kind = *FindLookKind(name);
  const assets::ContentBytes donor = assets::ReadAsset(kind.donor, why);
  std::optional<Look> look = donor ? ReadLook(kind, donor.Bytes(), why) : std::nullopt;
  return look ? &looks_.emplace(name, *std::move(look)).first->second : nullptr;
}

bool ModelMaker::MakeSurfaces(std::string* why) {
  for (const auto& [name, material] : model_.materials) {
    if (std::ranges::find(file_.materials, name, &GltfMaterial::name) == file_.materials.end()) {
      std::vector<std::string> names;
      std::ranges::transform(file_.materials, std::back_inserter(names), &GltfMaterial::name);
      Warn("materials \"{}\" is no material of its file, which has {}", name, Listed(names));
    }
  }
  CoverPieces();
  surfaces_.resize(coverings_.size());
  for (size_t i = 0; i < surfaces_.size(); ++i) {
    const bool used = std::ranges::any_of(pieces_, [&](const Piece& piece) { return std::min<size_t>(piece.material, surfaces_.size() - 1) == i; });
    if (used && !MakeSurface(i, why)) {
      return false;
    }
  }
  return true;
}

void ModelMaker::CoverPieces() {
  coverings_.clear();
  for (const GltfMaterial& material : file_.materials) {
    const auto found = model_.materials.find(material.name);
    coverings_.push_back({.material = material, .given = found != model_.materials.end() ? found->second : ModelMaterial{}, .name = material.name.empty() ? std::format("material_{}", coverings_.size()) : material.name});
  }
  for (uint32_t i = 0; i < file_.materials.size(); ++i) {
    const auto parts = model_.parts.find(file_.materials[i].name);
    if (parts == model_.parts.end()) {
      continue;
    }
    for (const ModelPart& part : parts->second) {
      const uint32_t material = static_cast<uint32_t>(coverings_.size());
      if (const auto belongs = TrianglesOf(coverings_[i], part)) {
        SplitPieces(pieces_, i, material, belongs);
        if (std::ranges::find(pieces_, material, &Piece::material) == pieces_.end()) {
          Warn("part \"{}\" of material \"{}\" is nothing: no triangle is where it says", part.name, coverings_[i].name);
        }
      }
      Covering covering{.material = coverings_[i].material, .given = part, .name = std::format("{}.{}", coverings_[i].name, part.name)};
      if (covering.given.picture.empty()) {
        covering.given.picture = coverings_[i].given.picture;
      }
      if (covering.given.collision.empty()) {
        covering.given.collision = coverings_[i].given.collision;
      }
      coverings_.push_back(std::move(covering));
    }
  }
  coverings_.push_back({.material = {}, .given = {}, .name = std::format("material_{}", coverings_.size())});
  PlainFirst(pieces_);  // a part that was split off is behind all others
}

std::vector<bool> ModelMaker::WithTheirOwn(std::vector<bool> joints) const {
  // A joint comes after the one it is on.
  for (size_t joint = 0; joint < joints.size(); ++joint) {
    const uint32_t parent = rig_.Joints()[joint].parent;
    joints[joint] = joints[joint] || (parent != kNone && joints[parent]);
  }
  return joints;
}

std::function<bool(const Triangle&)> ModelMaker::TrianglesHeldBy(const std::vector<std::string>& bones, std::string_view what) const {
  std::vector<bool> holds(rig_.Joints().size(), false);
  for (const std::string& bone : bones) {
    if (const uint32_t joint = rig_.Find(bone); joint != kNone) {
      holds[joint] = true;
    } else {
      Warn("it has no bone \"{}\", which part \"{}\" of a material is said to be held by", bone, what);
    }
  }
  return [holds = WithTheirOwn(std::move(holds))](const Triangle& triangle) {
    double held = 0.0;
    for (const Vertex* const corner : triangle) {
      for (size_t i = 0; i < kInfluences; ++i) {
        held += holds[corner->joints[i]] ? corner->weights[i] : 0.0;
      }
    }
    return held > static_cast<double>(triangle.size()) / 2.0;
  };
}

std::function<bool(const Triangle&)> ModelMaker::TrianglesOf(const Covering& whole, const ModelPart& part) const {
  if (!part.bones.empty()) {
    return TrianglesHeldBy(part.bones, part.name);
  }
  std::string why;
  std::optional<Picture> picture = part.clear ? ColoursOf(whole, file_.images, &why) : ReadPictureOf(part.where, &why);
  if (!picture) {
    Warn("part \"{}\" of material \"{}\" is left as the rest of it: {}", part.name, whole.name, why);
    return {};
  }
  const auto solid = [](const uint8_t* texel) { return texel[3] / 255.0; };
  const auto light = [](const uint8_t* texel) { return (texel[0] + texel[1] + texel[2]) / (3.0 * 255.0); };
  if (part.clear) {
    return [picture = *std::move(picture), solid](const Triangle& triangle) { return OnPicture(picture, triangle, solid) < kSolid; };
  }
  return [picture = *std::move(picture), light](const Triangle& triangle) { return OnPicture(picture, triangle, light) > 0.5; };
}

std::optional<Picture> ModelMaker::ColoursOf(const Covering& covering, std::span<const GltfImage> images, std::string* why) {
  if (IsGamePicture(covering.given.picture)) {
    *why = std::format("material \"{}\" needs the colours of its picture, which can't be read from one of the game's", covering.name);
    return std::nullopt;
  }
  if (!covering.given.picture.empty()) {
    return ReadPictureOf(covering.given.picture, why);
  }
  if (covering.material.image != kNone) {
    return DecodePicture(images[covering.material.image].bytes, std::format("the picture of material \"{}\"", covering.name), why);
  }
  return Picture{.width = 1, .height = 1, .rgba = {255, 255, 255, 255}};
}

bool ModelMaker::MakeSheer(size_t index, const std::string& name, const std::string& shadow, std::string* why) const {
  const Covering& covering = coverings_[index];
  std::optional<Picture> picture = ColoursOf(covering, file_.images, why);
  if (!picture) {
    return false;
  }
  std::vector<std::array<float, 2>> corners;
  for (const Piece& piece : pieces_) {
    if (piece.material == index) {
      std::ranges::transform(piece.triangles, std::back_inserter(corners), [&](uint16_t vertex) { return piece.vertices[vertex].uv; });
    }
  }
  // A picture of the mod's own has its colours as they are to be; the file's are times the material's.
  const std::array<float, 4> colour = covering.given.picture.empty() ? covering.material.colour : std::array{1.0f, 1.0f, 1.0f, 1.0f};
  return MakeSheerPicture(name, shadow, *std::move(picture), colour, corners, {.whole = covering.given.solid, .marks = covering.given.marks, .edge = covering.given.edge}, why);
}

uint32_t ModelMaker::SolidOf(const Covering& covering, const Look& look) const {
  if (!model_.collision) {
    if (!covering.given.collision.empty()) {
      Warn("material \"{}\" says its collision, but the model's own \"collision\" is not true", covering.name);
    }
    return 0;
  }
  const std::string_view kind = !covering.given.collision.empty() ? std::string_view(covering.given.collision) : look.kind->sheer || look.kind->cut ? kNoSolidKind : kGroundKind;
  return FindSolidKind(kind)->surfaces;
}

bool ModelMaker::MakeSurface(size_t index, std::string* why) {
  const GltfMaterial& material = coverings_[index].material;
  const ModelMaterial& given = coverings_[index].given;
  Surface& surface = surfaces_[index];
  surface.name = coverings_[index].name;
  surface.look = LookNamed(!given.look.empty() ? std::string_view(given.look) : material.sheer ? kSheerLook : material.cut ? kCutLook : kDefaultLook, why);
  if (surface.look == nullptr) {
    return false;
  }
  surface.doubleSided = material.doubleSided;
  surface.solid = SolidOf(coverings_[index], *surface.look);
  surface.hair = given.hair.value_or(kHairShare * stands_.Size().z);
  surface.pattern = given.pattern.value_or(surface.pattern);
  surface.shade = static_cast<float>(given.shade.value_or(surface.shade));
  surface.shine = static_cast<float>(given.shine.value_or(surface.shine));

  // A picture that can't be had is a plain one, and said: the model is there to be looked at all the same.
  std::string problem;
  const std::string own = AssetOf("texture", std::format("picture{}", index));
  if (surface.look->kind->sheer) {
    const std::string shadow = AssetOf("texture", std::format("shadow{}", index));
    if (MakeSheer(index, own, shadow, &problem)) {
      surface.picture = own;
      surface.shadow = shadow;
    }
  } else if (!given.picture.empty()) {
    surface.picture = TextureNamed(given.picture, &problem);
  } else if (material.image != kNone && MakeModelPicture(own, file_.images[material.image].bytes, material.colour, surface.look->kind->cut ? std::optional(material.cutoff) : std::nullopt, std::format("the picture of material \"{}\"", surface.name), &problem)) {
    surface.picture = own;
  }
  if (!problem.empty()) {
    Warn("{}", problem);
  }
  if (surface.picture.empty()) {
    if (!MakePlainPicture(own, material.colour, why)) {
      return false;
    }
    surface.picture = own;
  }
  if (surface.shadow.empty()) {
    surface.shadow = surface.picture;
  }

  if (!surface.look->kind->sheer && (given.solid || given.marks || given.edge)) {
    Warn("material \"{}\" says how solid it is, but its look is {}", surface.name, surface.look->kind->name);
  }

  problem.clear();
  if (surface.look->kind->lengths == kNoLayer) {
    if (!given.bald.empty() || !given.fur.empty()) {
      Warn("material \"{}\" says where its fur is, but its look is {}", surface.name, surface.look->kind->name);
    }
    return true;
  }
  const std::string lengths = AssetOf("texture", std::format("fur{}", index));
  if (!given.fur.empty()) {
    surface.lengths = TextureNamed(given.fur, &problem);
  } else if (!given.bald.empty() && MakeFurFromBald(lengths, given.bald, &problem)) {
    surface.lengths = lengths;
  }
  if (!problem.empty()) {
    Warn("{}", problem);
  }
  if (surface.lengths.empty()) {
    if (!MakePlainPicture(lengths, {1.0f, 1.0f, 1.0f, 1.0f}, why)) {
      return false;
    }
    surface.lengths = lengths;
  }
  return true;
}

void ModelMaker::ReadColours() {
  // A picture that can't be read is left white: the model itself has said why.
  std::string why;
  colours_.clear();
  for (const Covering& covering : coverings_) {
    Picture& picture = colours_.emplace_back(ColoursOf(covering, file_.images, &why).value_or(Picture{.width = 1, .height = 1, .rgba = {255, 255, 255, 255}}));
    if (covering.given.picture.empty()) {
      Tint(picture, covering.material.colour);
    }
  }
}

void ModelMaker::FitWild() {
  // What is seen through is black all over, and an eye has its colours. Of the game's own pictures the colours are not known.
  std::vector<const Picture*> coat(colours_.size(), nullptr);
  for (size_t i = 0; i < coat.size(); ++i) {
    if (const Look* const look = surfaces_[i].look; look != nullptr && look->kind->coat && !IsGamePicture(coverings_[i].given.picture)) {
      coat[i] = &colours_[i];
    }
  }
  const double cut = WildCutOf(PlainOf(pieces_), coat, model_.wildWhite);
  for (size_t i = 0; i < coat.size(); ++i) {
    if (coat[i] != nullptr) {
      surfaces_[i].wildCut = cut;
    }
  }
}

bool ModelMaker::MakeBody(std::string* why) {
  ModelSettings settings{.name = AssetOf("model", "default"), .surfaces = surfaces_, .roles = {}, .stands = stands_, .shapes = body_.shapes.targets, .ground = FindPlotGround(model_.ground)};
  for (const auto& [role, bone] : profile_.joints) {
    if (const uint32_t joint = rig_.Find(bone); joint != kNone) {
      settings.roles[role] = joint;
    } else {
      Warn("it has no bone \"{}\", which its rig says is its {}", bone, role);
    }
  }
  if (kind_ == kPinataKind && !settings.roles.contains("head")) {
    Warn("no bone is its \"head\", so it does not look at things and hats are on its root");
  }
  if (kind_ == kPinataKind) {
    shape_ = std::make_shared<const BodyShape>(ShapeOf(PlainOf(pieces_), rig_, settings.roles, stance_));
  }
  std::vector<uint8_t> file = ModelFile(pieces_, rig_, settings, why);
  return !file.empty() && assets::MakeAsset(settings.name, std::move(file), why);
}

void ModelMaker::MakePictures() {
  if (kind_ != kPinataKind) {
    return;
  }
  std::string why;
  // An egg of the mod's own, made before the model, stays.
  if (const std::string pattern = std::format("aid_texture_pinata_avatar_egg_{}_light", name_); !assets::HasAsset(pattern)) {
    const Picture egg = DrawEgg(PlainOf(pieces_), colours_);
    if (!assets::MakeTexture(pattern, egg.width, egg.height, egg.rgba, &why)) {
      Warn("its egg has another's pattern: {}", why);
    }
  }

  // What is seen through has no part in the head's picture, where it would be solid.
  for (size_t i = 0; i < colours_.size(); ++i) {
    if (surfaces_[i].look != nullptr && surfaces_[i].look->kind->sheer) {
      colours_[i] = {};
    }
  }
  std::vector<bool> shown(rig_.Joints().size(), false);
  shown[shape_->headJoint] = true;
  shown = WithTheirOwn(std::move(shown));
  const std::optional<Picture> head = DrawPortrait(PlainOf(pieces_), colours_, [&shown](uint32_t joint) { return shown[joint]; });
  std::string icon = std::format("aid_texture_pinata_ui_icon_{}_{}", std::string_view(kPinataKind).substr(kKindPrefix.size()), name_);
  if (!head) {
    Warn("it has no picture for the journal: nothing of it is on its head");
  } else if (!assets::MakeTexture(icon, head->width, head->height, head->rgba, &why)) {
    Warn("it has no picture for the journal: {}", why);
  } else {
    icon_ = std::move(icon);
  }
}

void ModelMaker::MakeGaze() {
  if (kind_ != kPinataKind) {
    return;
  }
  std::map<std::string, Gaze> parts;
  for (const auto& [role, bone] : profile_.joints) {
    const auto given = profile_.gaze.find(role);
    const std::optional<Gaze> gaze = given != profile_.gaze.end() ? given->second : GazesByItself(role) ? std::optional(GazeOf(role)) : std::nullopt;
    if (gaze && rig_.Find(bone) != kNone) {
      parts[role] = *gaze;
    }
  }
  for (const auto& [role, gaze] : profile_.gaze) {
    if (gaze && !parts.contains(role)) {
      Warn("its {} can't turn to what it looks at: its rig names no bone for it", role);
    }
  }
  // The game finds it by the model's name, and the bones in it by the model's list of them.
  const std::string asset = AssetOf("skeleton", "default");
  const std::string file = GazeFile(asset, parts);
  if (std::string why; !file.empty() && !assets::MakeAsset(asset, {file.begin(), file.end()}, &why)) {
    Warn("it does not turn to what it looks at: {}", why);
  }
}

const GltfClip* ModelMaker::FileClip(std::string_view name) const {
  const auto found = std::ranges::find_if(file_.clips, [name](const GltfClip& clip) { return fabric::Lower(clip.name) == fabric::Lower(name); });
  return found != file_.clips.end() ? &*found : nullptr;
}

std::optional<ModelMaker::Playing> ModelMaker::OwnClip(std::string_view gameClip) const {
  const auto given = profile_.clips.find(std::string(gameClip));
  const RigClip clip = given != profile_.clips.end() ? given->second : RigClip{.clip = std::string(gameClip)};
  const GltfClip* const file = FileClip(clip.clip);
  if (file == nullptr) {
    return std::nullopt;
  }
  const GameClip game = GameClipNamed(gameClip);
  return Playing{.clip = file, .settings = {.way = clip.way.value_or(game.way), .turn = clip.turn.value_or(game.turn), .height = clip.height.value_or(game.height), .lift = profile_.lift, .backwards = clip.backwards, .speed = clip.speed.value_or(1.0)}, .instead = {}};
}

ModelMaker::Playing ModelMaker::ClipFor(std::string_view gameClip) const {
  if (std::optional<Playing> own = OwnClip(gameClip)) {
    return *own;
  }
  const GameClip game = GameClipNamed(gameClip);
  for (const StandIn& standIn : game.standIns) {
    if (std::optional<Playing> other = OwnClip(standIn.clip)) {
      ClipSettings& settings = other->settings;
      settings.way = standIn.stays ? ClipWay::kStays : settings.way;
      settings.heading = standIn.heading;
      settings.turn = game.turn;
      settings.backwards = settings.backwards != standIn.backwards;
      other->instead = standIn.clip;
      return *other;
    }
  }
  Playing stand = OwnClip(kStandClip).value_or(Playing{.clip = file_.clips.empty() ? &still_ : &file_.clips.front(), .settings = {.way = ClipWay::kStays}, .instead = {}});
  stand.settings.turn = game.turn;
  stand.instead = gameClip != kStandClip ? kStandClip : std::string_view();
  return stand;
}

std::set<std::string> ModelMaker::ClipsToMake() const {
  std::set<std::string> clips;
  if (kind_ == kPinataKind) {
    const bool flies = OwnClip(kFlyClip).has_value();
    for (const GameClip& clip : GameClips()) {
      if (flies || !clip.flies) {
        clips.emplace(clip.name);
      }
    }
  }
  for (const auto& [name, clip] : profile_.clips) {
    if (FileClip(clip.clip) == nullptr) {
      Warn("it has no clip \"{}\", which its rig says is its {}", clip.clip, name);
    } else {
      clips.insert(name);
    }
  }
  return clips;
}

double ModelMaker::LikeSpeed(std::string_view gameClip) const {
  const std::string asset = std::format("aid_anim_{}_{}_{}", kind_, likeModel_, gameClip);
  std::string why;
  return !likeModel_.empty() && assets::HasAsset(asset) ? GroundSpeedOf(assets::ReadAsset(asset, &why).Bytes()) * likeScale_ : 0.0;
}

void ModelMaker::Pace(std::string_view gameClip, Playing& playing, std::vector<std::string>& unlike) const {
  const GameClip game = GameClipNamed(gameClip);
  ClipSettings& settings = playing.settings;
  if (settings.height == ClipHeight::kMove) {
    settings.lead = game.lead;
    settings.least = Length(stands_.Size()) / 2.0 + kLandingRoom;
    return;
  }
  if (settings.way != ClipWay::kTravels || game.flies) {
    return;
  }
  // Only its way is wanted here, which takes no more than the clip as it was made.
  SampledClip sampled;
  std::string why;
  if (!SampleClip(*playing.clip, rig_, settings, sampled, &why)) {
    return;
  }
  const double own = std::hypot(sampled.way.back().x, sampled.way.back().z) / sampled.seconds;
  const double like = LikeSpeed(gameClip);
  if (!(own > 0.0) || !(like > 0.0)) {
    return;
  }
  const auto given = profile_.clips.find(std::string(gameClip));
  if (profile_.pacedLike && !(given != profile_.clips.end() && given->second.speed)) {
    settings.speed *= like / own;
  } else if (own * kUnlike < like || own > like * kUnlike) {
    unlike.push_back(std::format("{} {:.1f} ({:.1f})", gameClip, own, like));
  }
}

void ModelMaker::ShapeClip(std::string_view gameClip, const Playing& playing, SampledClip& sampled) const {
  const ShapesMoved moved = SampleShapes(*playing.clip, body_.shapes, sampled);
  if (moved == ShapesMoved::kCarried && playing.instead.empty()) {
    Warn("clip \"{}\" moves all its shape keys as one, so what drives them in its file was only carried along, and it is left out", playing.clip->name);
  }
  if (moved != ShapesMoved::kMoved && model_.faces && kind_ == kPinataKind) {
    PullFace(gameClip, sampled);
  }
}

void ModelMaker::MakeClips() {
  std::vector<std::string> standIns;
  std::vector<std::string> unlike;
  std::set<std::string> played;
  const std::set<std::string> clips = ClipsToMake();
  if (!clips.empty() && !OwnClip(kStandClip)) {
    Warn("no clip is its {}, so it stands {}", kStandClip, file_.clips.empty() ? "as its file has it" : std::format("in the first, \"{}\"", file_.clips.front().name));
  }
  for (const std::string& name : clips) {
    Playing playing = ClipFor(name);
    Pace(name, playing, unlike);
    SampledClip sampled;
    std::string why;
    const std::string asset = AssetOf("anim", name);
    std::vector<uint8_t> file;
    if (SampleClip(*playing.clip, rig_, playing.settings, sampled, &why)) {
      ShapeClip(name, playing, sampled);
      file = ClipFile(sampled, rig_, asset, &why);
    }
    if (file.empty() || !assets::MakeAsset(asset, std::move(file), &why)) {
      Warn("its {} is left out: {}", name, why);
      continue;
    }
    if (sampled.skew > kLargestSkew && playing.instead.empty()) {
      Warn("clip \"{}\" stretches bone \"{}\" aslant, which the game can't show: a size that is not the same each way does that to the bones below it", playing.clip->name, sampled.skewed);
    }
    played.insert(playing.clip->name);
    if (!playing.instead.empty()) {
      standIns.push_back(std::format("{} for {}", playing.instead, name));
    }
    MakeEvents(name);
  }
  if (!clips.empty()) {
    MakeEvents(kTimelineEvents);
  }
  std::vector<std::string> unused;
  for (const GltfClip& clip : file_.clips) {
    if (!played.contains(clip.name)) {
      unused.push_back(clip.name);
    }
  }
  size_t triangles = 0;
  for (const Piece& piece : pieces_) {
    triangles += piece.triangles.size() / 3;
  }
  const Vec3 size = stands_.Size();
  platform::LogInfo("mods: {} is the model {}: {} bones, {} triangles, {} clips, {:.1f} wide, {:.1f} high and {:.1f} long", model_.path, AssetOf("model", "default"), rig_.Joints().size(), triangles, clips.size(), size.x, size.y, size.z);
  if (!standIns.empty()) {
    platform::LogInfo("mods: {} has not every clip of the game's, so it plays {}", model_.path, Listed(standIns));
  }
  if (!unlike.empty()) {
    platform::LogInfo("mods: {} goes over the ground at another pace than the {} it is like, in units a second (that one's in brackets): {}. \"pace\": \"like\" in its rig makes them the same", model_.path, likeModel_, Listed(unlike));
  }
  if (!unused.empty()) {
    platform::LogInfo("mods: {} has clips the game has no use for by its rig: {}", model_.path, Listed(unused));
  }
}

void ModelMaker::MakeEvents(std::string_view clip) const {
  if (likeModel_.empty()) {
    return;
  }
  const std::string installed = std::format("aid_animevents_{}_{}_{}", kind_, likeModel_, clip);
  if (std::string why; assets::HasAsset(installed) && !assets::MakeAlias(AssetOf("animevents", clip), installed, &why)) {
    Warn("the sounds of its {} are left out: {}", clip, why);
  }
}

}  // namespace detip::native::modding::models
