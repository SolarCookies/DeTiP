#include "game/modding/ui/stage/stage_model.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstring>
#include <format>
#include <utility>

#include "assets/asset_made_store.h"
#include "fabric/names.h"
#include "game/anim/anim.h"
#include "game/app/app_scene.h"
#include "game/asset/asset.h"
#include "game/asset/asset_pending.h"
#include "game/avatar/avatar.h"
#include "game/db/db.h"
#include "game/gl/gl_model.h"
#include "game/modding/materials/materials.h"
#include "game/modding/ui/stage/stage_textures.h"
#include "game/modding/variants/variant_looks.h"
#include "game/render/render_device.h"
#include "game/scene/scene_types.h"
#include "game/scenegraph/scenegraph.h"
#include "game/scenegraph/scenegraph_types.h"
#include "game/video/video.h"
#include "game/video/video_types.h"
#include "lib/anim/anim.h"
#include "ml/ml_d3dx.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::modding::ui {

namespace {

namespace sg = scenegraph;

constexpr uint32_t kPassFur = 8;
constexpr uint32_t kPassOpaque = 1;
constexpr uint32_t kPassTransparent = 2;
constexpr float kSunDistance = -1900.0f;  // rendermanager_capture.cpp's
constexpr float kNoon = 0.5f;
constexpr float kDefaultInfluence = -10.0f;  // the blend mode's own (anim_mixer.cpp)

constexpr uint32_t kSwitchesAByte = 4;  // of an instance's switch states, two bits each

constexpr std::string_view kDefaultColour = "default";
// The colours a pinata takes for a while, which none is made with (docs/game_assets.md, Variants).
constexpr std::array<std::string_view, 4> kPassingColours = {"sick", "nonerez", "specialability", "pink"};

constexpr ml::mlMtx44 kIdentity{{{1.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 1.0f}}};
constexpr ml::mlVec kOneToOne{1.0f, 1.0f, 1.0f};
constexpr char kBoneNumber = '#';

// An asset's id as the game's modules keep it.
struct Aid {
  uint8_t bytes[8] = {};
};

// Of a name the service has; false for one it hasn't.
bool FindAid(const std::string& name, Aid& aid) {
  asset::statsCommonGetStatsAidFromTag(name.c_str(), aid.bytes);
  return asset::assetDbExists(aid.bytes) != 0;
}

// What the props with lights have in the slot the game puts a texture in, as the game refers to it.
constexpr const char* kLightsTexture = "propLightsReplaceTexture";

// The texture the game has in such a slot of a model's; empty for any other slot.
std::string PutInSlot(const std::string& model, std::string_view slot) {
  std::string name = SwappedIn(model, slot);
  if (!name.empty() || !IsSwapSlot(slot)) {
    return name;
  }
  uint8_t lights[8] = {};
  game::gameAssetRefGetAid(kLightsTexture, lights);
  const int32_t row = assets::ServiceIndex().FindAid(asset::LoadAid(lights));
  return row >= 0 ? assets::ServiceIndex().Row(static_cast<uint32_t>(row)).name : std::string();
}

// The texture a draw is known by: of fur the one it's coloured with, else the first of its material's, set above it.
std::string TextureUnder(const sg::dbScenegraph_s& graph, const sg::ndGroup_s* node) {
  const auto slot = [&](uint32_t texture) { return static_cast<int32_t>(texture) < graph.textureMappingSize ? std::string(graph.textureMapping[texture].get()) : std::string(); };
  if (node->type == sg::kNodeFurGeometry) {
    return slot(reinterpret_cast<const sg::ndFurGeometry_s*>(node)->baseTexture);
  }
  for (; node != nullptr; node = node->parent) {
    if (node->type == sg::kNodeShaderParams) {
      const auto& params = *reinterpret_cast<const sg::ndShaderParams_s*>(node);
      return params.numLayers > 0 ? slot(params.layer[0].texture) : "no texture";
    }
  }
  return "no texture";
}

// Of its finest level.
uint32_t TrianglesOf(const sg::ndGeometry_s& geometry) {
  return geometry.numPrimitives != 0 ? geometry.numPrimitives : geometry.lods[0].numIndices / 3u;
}

const scene::sceneObjDrawView_s* ViewOf(const rendermanager::rendermanagerGlobalState_s& state) {
  return reinterpret_cast<const scene::sceneObjDrawView_s*>(&state);
}

const anim::animState_s& StateOf(const anim::animMixer_s& mixer) { return mixer.streamUnits[0].anCtrl->state.header; }

// What the mods' materials know a model that wears one by (materials.h), which they never look into.
const avatar::avatarInst_s* WearerOf(const ModelOnStage* model) { return reinterpret_cast<const avatar::avatarInst_s*>(model); }

// The number of a bone by its name or as "#12"; none when the animation has no such bone.
std::optional<uint32_t> JointNamed(const anim::animState_s& animation, std::string_view bone) {
  uint32_t joint = 0;
  if (bone.starts_with(kBoneNumber)) {
    const char* const end = bone.data() + bone.size();
    const auto read = std::from_chars(bone.data() + 1, end, joint);
    return read.ec == std::errc() && read.ptr == end ? std::optional(joint) : std::nullopt;
  }
  const char* name = nullptr;
  for (uint32_t i = 0; anim::animGetSymbolByIndexByType(&animation, 0, i, &name, &joint) != 0; ++i) {
    if (name != nullptr && fabric::Same(name, bone)) {
      return joint;
    }
  }
  return std::nullopt;
}

}  // namespace

std::unique_ptr<ModelOnStage> ModelOnStage::Open(const std::string& name, std::string* why) {
  Aid aid;
  if (!FindAid(name, aid)) {
    *why = name + " is not installed";
    return nullptr;
  }
  auto* const opened = static_cast<db::dbModel_s*>(asset::assetManOpen_821D1CD0(aid.bytes));
  if (opened == nullptr) {
    *why = name + " can't be read as a model";
    return nullptr;
  }
  model::modelInst_s* const draw = opened->runtime != nullptr && opened->runtime->scenegraph != nullptr ? gl::glModelMakeFromDbModel(aid.bytes, opened, 1) : nullptr;
  asset::assetManCloseData(opened);  // the instance has a reference of its own
  if (draw == nullptr) {
    *why = name + " has nothing to draw";
    return nullptr;
  }
  std::unique_ptr<ModelOnStage> made(new ModelOnStage(draw));
  made->Describe(name);
  return made;
}

ModelOnStage::ModelOnStage(model::modelInst_s* draw) : draw_(draw), place_(kIdentity), inverse_(kIdentity), state_(std::make_unique<rendermanager::rendermanagerGlobalState_s>()) {
  // Always its finest: the picture may be looked at from anywhere.
  draw_->sgInst.useLodDistanceOverride = 1;
  draw_->sgInst.lodDistanceOverride = 0.0f;
  avatar::avatarModelMembraneConstruct(draw_->model, &membranes_, &kOneToOne);
}

ModelOnStage::~ModelOnStage() {
  Stop();
  materials::MaterialTakeOff(WearerOf(this));
  avatar::avatarModelMembraneDestruct(&membranes_);
  gl::glModelReleaseTextureOverides(draw_);
  gl::glModelKill(draw_);
}

const db::dbModelRuntime_s& ModelOnStage::runtime() const { return *draw_->model->runtime; }

void ModelOnStage::Describe(const std::string& name) {
  if (const db::dbExtent_s* const extent = runtime().unit5) {
    about_.low = low_ = FromGame(extent->boundingBoxMin);
    about_.high = high_ = FromGame(extent->boundingBoxMax);
  }
  about_.joints = static_cast<uint32_t>(std::max(draw_->sgInst.numJoints, 0));
  AddParts();
  AddSwitches();
  AddTextures(name);
  const sg::scenegraphInst_s& inst = draw_->sgInst;
  for (int32_t i = 0; i < inst.colourDisplacementTableSize; ++i) {
    about_.colours.emplace_back(inst.colourDisplacementTable[i].name);
  }
  for (uint32_t i = 0; i < sg::kBlendShapeWeightCount; ++i) {
    const char* const shape = gl::glModelBlendShapeGetWeightNameFromAbsoluteIndex(draw_, i);
    if (shape == nullptr) {
      break;
    }
    about_.shapes.push_back({.name = shape, .value = inst.blendShapeWeights[i]});
  }
  // One colour is always on: without any its fur is black.
  if (!about_.colours.empty()) {
    SetColour(UsualColour());
  }
}

std::string ModelOnStage::UsualColour() const {
  const auto passing = [](const std::string& colour) { return std::ranges::find(kPassingColours, fabric::Lower(colour)) != kPassingColours.end(); };
  const auto standard = std::ranges::find_if(about_.colours, [](const std::string& colour) { return fabric::Same(colour, kDefaultColour); });
  const auto first = standard != about_.colours.end() ? standard : std::ranges::find_if_not(about_.colours, passing);
  return first != about_.colours.end() ? *first : std::string();
}

void ModelOnStage::PutAt(const ml::mlMtx44& place) {
  if (std::memcmp(&place, &place_, sizeof(place)) == 0) {
    return;
  }
  place_ = place;
  inverse_ = kIdentity;
  d3dx::D3DXMatrixInverse(&inverse_, nullptr, &place_);
  scale_ = {LengthOf(place_, 0), LengthOf(place_, 1), LengthOf(place_, 2)};
}

void ModelOnStage::ScaleTo(float scale) {
  ml::mlMtx44 place;
  PutAt(*d3dx::D3DXMatrixScaling(&place, scale, scale, scale));
  about_.low = low_ * scale;
  about_.high = high_ * scale;
}

// A part is a draw of its scene graph. It has no name of its own, so it goes by the texture it is drawn with.
void ModelOnStage::AddParts() {
  const sg::scenegraphInst_s& inst = draw_->sgInst;
  for (int32_t i = 0; i < inst.nodeCount; ++i) {
    const sg::ndGroup_s* const node = inst.nodeArray[i];
    if (node == nullptr || (node->type != sg::kNodeGeometry && node->type != sg::kNodeFurGeometry)) {
      continue;
    }
    const auto& geometry = *reinterpret_cast<const sg::ndGeometry_s*>(node);
    fabric::ui::StageModel::Part part{.name = TextureUnder(*inst.sg, node), .triangles = TrianglesOf(geometry), .fur = node->type == sg::kNodeFurGeometry};
    for (uint32_t needed = 0; needed < std::min<uint32_t>(geometry.numSwitchConditions, sg::kGeometryMaxSwitches); ++needed) {
      part.needs += std::format("{}switch {} at {}", needed == 0 ? "" : ", ", geometry.switchIds[needed], geometry.switchValues[needed]);
    }
    about_.parts.push_back(std::move(part));
    part_nodes_.push_back(static_cast<uint16_t>(i));
  }
}

void ModelOnStage::AddSwitches() {
  const db::dbModelSwitches_s* const present = runtime().unit24;
  for (uint32_t id = 0; present != nullptr && id < db::kModelMaxSwitches; ++id) {
    if ((present->present[id / 8] >> (id % 8) & 1) != 0) {
      about_.switches.push_back({.id = id});
    }
  }
  for (const uint16_t node : part_nodes_) {
    const auto& geometry = *reinterpret_cast<const sg::ndGeometry_s*>(draw_->sgInst.nodeArray[node].get());
    for (uint32_t needed = 0; needed < std::min<uint32_t>(geometry.numSwitchConditions, sg::kGeometryMaxSwitches); ++needed) {
      const auto found = std::ranges::find(about_.switches, static_cast<uint32_t>(geometry.switchIds[needed]), &fabric::ui::StageModel::Switch::id);
      if (found != about_.switches.end()) {
        found->most = std::max<int>(found->most, geometry.switchValues[needed]);
      }
    }
  }
}

void ModelOnStage::ReadSwitches() {
  for (fabric::ui::StageModel::Switch& one : about_.switches) {
    one.state = draw_->switchStateArray[0][one.id / kSwitchesAByte] >> (one.id % kSwitchesAByte * 2) & 3;
  }
  for (size_t i = 0; i < about_.parts.size(); ++i) {
    about_.parts[i].on = draw_->sgInst.visArray[part_nodes_[i]] != 0;
  }
}

void ModelOnStage::SetSwitch(size_t which, int state) { gl::glModelSetSwitchState(draw_, about_.switches[which].id, static_cast<uint32_t>(state)); }

void ModelOnStage::AddTextures(const std::string& name) {
  const sg::scenegraphInst_s& inst = draw_->sgInst;
  const sg::dbModelTextureUnit_s& shared = inst.sg->textureList;
  for (int32_t i = 0; i < inst.textureTableSize; ++i) {
    fabric::ui::StageModel::Texture texture{.slot = inst.textureTable[i].name != nullptr ? inst.textureTable[i].name.get() : ""};
    // The shared ones are kept by name (assets/loaders/model.cpp).
    const uint8_t* const item = shared.textureAssetId != nullptr && static_cast<uint32_t>(i) < shared.numTextures ? shared.textureAssetId[i].get() : nullptr;
    texture.item = item != nullptr ? std::string(reinterpret_cast<const char*>(item)) : OwnTexture(name, texture.slot);
    about_.textures.push_back(std::move(texture));
  }
  for (size_t slot = 0; slot < about_.textures.size(); ++slot) {
    usual_textures_.push_back(PutInSlot(name, about_.textures[slot].slot));
    if (std::string why; !usual_textures_[slot].empty()) {
      SetTexture(slot, usual_textures_[slot], &why);
    }
  }
}

bool ModelOnStage::SetTexture(size_t slot, const std::string& name, std::string* why) {
  db::dbTexture_s* opened = nullptr;
  if (!name.empty()) {
    Aid aid;
    opened = FindAid(name, aid) ? static_cast<db::dbTexture_s*>(asset::assetManOpen_821D1CD0(aid.bytes)) : nullptr;
    if (opened == nullptr) {
      *why = name + " can't be opened";
      return false;
    }
  }
  sg::scenegraphInstTextureTable_s& mapping = draw_->sgInst.textureTable[slot];
  if (mapping.currentTexture != mapping.originalTexture) {
    asset::assetManCloseData(mapping.currentTexture);
  }
  mapping.currentTexture = opened != nullptr ? opened : mapping.originalTexture.get();
  about_.textures[slot].shown = name;
  return true;
}

void ModelOnStage::SetColour(std::string_view name) {
  colour_ = name;
  for (const std::string& colour : about_.colours) {
    gl::glModelSetColourDisplacementBlendByName(draw_, colour.c_str(), colour == name ? 1.0f : 0.0f);
  }
}

void ModelOnStage::Dress(const fabric::ui::ThingLook& look, std::string* why) {
  const bool own_colour = look.colour >= 0 && static_cast<size_t>(look.colour) < about_.colours.size();
  SetColour(own_colour ? about_.colours[static_cast<size_t>(look.colour)] : UsualColour());
  draw_->sgInst.grayscaleRemappingValue = look.wild ? 1.0f : 0.0f;
  for (size_t slot = 0; slot < about_.textures.size(); ++slot) {
    const auto given = std::ranges::find_if(look.textures, [&](const auto& texture) { return fabric::Same(texture.first, about_.textures[slot].slot); });
    const std::string& wanted = given != look.textures.end() ? given->second : usual_textures_[slot];
    if (about_.textures[slot].shown != wanted) {
      SetTexture(slot, wanted, why);
    }
  }
  const variants::Requirement* const requirement = look.asset.empty() ? nullptr : variants::LoadedVariantAssets().FindRequirement(look.asset);
  painted_ = requirement != nullptr ? variants::LookOf(*requirement) : nullptr;
  if (!look.asset.empty() && painted_ == nullptr) {
    *why = look.asset + " was not loaded as the game started, or its pattern or its palette was not";
  }
}

bool ModelOnStage::PutOn(const std::string& material, std::string* why) {
  materials::MaterialTakeOff(WearerOf(this));
  return material.empty() || materials::MaterialPutOn(WearerOf(this), material, why);
}

void ModelOnStage::SetShape(size_t shape, float value) {
  about_.shapes[shape].value = value;
  draw_->sgInst.blendShapeWeights[shape] = value;
}

bool ModelOnStage::Play(const std::string& clip, std::string* why) {
  Stop();
  Aid aid;
  if (!FindAid(clip, aid)) {
    *why = clip + " is not installed";
    return false;
  }
  anim::animMixerStreamParams_s params{};
  params.influence = kDefaultInfluence;
  params.blendMode = anim::kBlendModeBlend;
  mixer_ = anim::animMixerAlloc(1);
  if (anim::animMixerStartStream(mixer_, 0, &params, aid.bytes, nullptr) == 0) {
    *why = clip + " can't be read as an animation";
    Stop();
    return false;
  }
  const anim::animState_s& state = StateOf(*mixer_);
  const uint32_t joints = anim::animGetNumJoints(&state);
  if (joints > about_.joints) {
    *why = std::format("{} moves {} joints, and this model has {}", clip, joints, about_.joints);
    Stop();
    return false;
  }
  clip_ = {.name = clip, .seconds = anim::animGetLength(&state), .frames = anim::animGetNumFrames(&state), .joints = joints};
  return true;
}

void ModelOnStage::Stop() {
  clip_ = {};
  if (mixer_ == nullptr) {
    return;
  }
  anim::animMixerFree(mixer_);
  mixer_ = nullptr;
  // As it was made: every joint where it is bound and no shape blended in.
  for (model::glModelPose_s& pose : draw_->pose) {
    if (pose.standard != nullptr) {
      anim::animPoseReset(pose.standard);
    }
  }
  for (size_t i = 0; i < about_.shapes.size(); ++i) {
    SetShape(i, 0.0f);
  }
}

void ModelOnStage::Seek(float position) {
  clip_.position = std::clamp(position, 0.0f, 1.0f);
  if (mixer_ != nullptr) {
    anim::animSetPosition(&mixer_->streamUnits[0].anCtrl->state.header, clip_.position);
  }
}

void ModelOnStage::Pose(float seconds) {
  const app::appScene_s* const active = app::appSceneGetActiveScene();
  pose_ = active != nullptr ? static_cast<uint32_t>(active->poseIndex) : 0;  // the buffer glModelGetPose gives
  if (mixer_ != nullptr) {
    // Built again even while it stands still: the pose has two buffers, and the last one built may be the other.
    mixer_->dirty = 1;
    anim::animMixerUpdate(mixer_, draw_, nullptr, 0, clip_.playing ? seconds * clip_.speed : 0.0f);
    anim::animMixerBuild(mixer_, draw_, nullptr);
    clip_.position = anim::animGetPosition(&StateOf(*mixer_));
    for (size_t i = 0; i < about_.shapes.size(); ++i) {
      about_.shapes[i].value = draw_->sgInst.blendShapeWeights[i];
    }
  }
  Settle(seconds);
}

bool ModelOnStage::FitsOn(const ModelOnStage& wearer) const {
  const anim::animPose_s* const own = draw_->pose[0].standard;
  const anim::animPose_s* const theirs = wearer.draw_->pose[0].standard;
  return own != nullptr && theirs != nullptr && own->numExtendedJoints == theirs->numExtendedJoints;
}

// As pinataactorAccessoryDraw does.
void ModelOnStage::PoseAs(const ModelOnStage& wearer, float seconds) {
  PutAt(wearer.place_);
  pose_ = wearer.pose_;
  for (size_t buffer = 0; buffer < std::size(draw_->pose); ++buffer) {
    anim::animPose_s* const own = draw_->pose[buffer].standard;
    if (const anim::animPose_s* const theirs = wearer.draw_->pose[buffer].standard; own != nullptr && theirs != nullptr) {
      std::memcpy(own, theirs, sizeof(anim::animPose_s) + own->numExtendedJoints * sizeof(ml::mlMtx44));
    }
  }
  Settle(seconds);
}

void ModelOnStage::Settle(float seconds) {
  if (membranes_.unitList != nullptr) {
    avatar::avatarModelMembraneTickWithComponents(draw_, Posed(), &membranes_, &place_, &inverse_, &scale_, seconds, 0);
  }
  state_->sceneSecs += seconds;
  state_->sceneDelta = seconds;
}

// The render state the game captures for a tick (rendermanagerCaptureGlobalState), of a scene that has only the model.
void ModelOnStage::FillState(const StageView& view) {
  rendermanager::rendermanagerGlobalState_s& state = *state_;
  state.matrices[rendermanager::kGlobalStateView] = view.view;
  state.matrices[rendermanager::kGlobalStateProjection] = view.projection;
  state.matrices[rendermanager::kGlobalStateWideProjection] = view.wide_projection;
  state.secondaryLightOrientation = kIdentity;
  state.sunDirection = view.light_direction;
  state.sunPosition = view.light_direction * kSunDistance;
  state.ambient = state.modelAmbient = view.ambient;
  state.sunColour = view.light_colour;
  state.cameraPosition = ToGame(view.camera.eye);
  state.viewDirection = ToGame(view.camera.back * -1.0f);
  state.nearDist = view.camera.near_plane;
  state.farDist = view.camera.far_plane;
  state.aspect = view.aspect;
  state.fovY = fabric::ui::StageCamera::kFieldOfView;
  state.viewport[2] = static_cast<int32_t>(view.width);
  state.viewport[3] = static_cast<int32_t>(view.height);
  state.dayFraction = kNoon;
  state.floatingPointDepth = static_cast<uint32_t>(video::videoMainGetWorkspace()->reversedDepth);
  state.poseBuffer = static_cast<int32_t>(pose_);
  // A tick of its own for each picture: what a model works out once a tick is worked out again.
  ++state.tick;
  state.toggleIndex ^= 1;
}

void ModelOnStage::DrawPass(uint32_t pass) {
  if (painted_ != nullptr) {
    sg::scenegraphDrawSetLook({{painted_, &painted_->look}, 1.0f});
  }
  {
    const materials::DressedModel dressed(WearerOf(this), &draw_->sgInst);
    gl::glModelDrawWithInvBasisMtx(draw_, &place_, nullptr, pass, ViewOf(*state_));
  }
  sg::scenegraphDrawSetLook({});
}

void ModelOnStage::DrawOpaque(const StageView& view) {
  FillState(view);
  const ml::mlVec eye = ToGame(view.camera.eye);
  gl::glModelSetAllVisible(draw_, &place_, 0, &eye);
  ReadSwitches();
  for (size_t i = 0; i < about_.parts.size(); ++i) {
    if (!about_.parts[i].shown) {
      draw_->sgInst.visArray[part_nodes_[i]] = 0;
    }
  }
  DrawPass(kPassFur);
  scenegraph::scenegraphDrawFurPhysicsPrepass(runtime().scenegraph, &draw_->sgInst, Posed(), &place_, render::renderGetDevice(), state_.get());
  DrawPass(kPassOpaque);
}

void ModelOnStage::DrawTransparent() { DrawPass(kPassTransparent); }

const anim::animPose_s* ModelOnStage::Posed() const { return draw_->pose[pose_].standard; }

const ml::mlMtx44* ModelOnStage::Matrices() const {
  const anim::animPose_s* const pose = Posed();
  return pose != nullptr && pose->noMtxBuffer == 0 ? reinterpret_cast<const ml::mlMtx44*>(pose + 1) : nullptr;
}

// The one its animation is made for; null without one.
const skeleton::skeleton* ModelOnStage::Skeleton() const {
  skeleton::skeleton* skeleton = nullptr;
  if (mixer_ != nullptr) {
    anim::animGetSkeleton(&StateOf(*mixer_), &skeleton);
  }
  return skeleton != nullptr && skeleton->jointBuffer != nullptr ? skeleton : nullptr;
}

std::vector<fabric::ui::StageBone> ModelOnStage::Bones() const {
  std::vector<fabric::ui::StageBone> bones;
  const ml::mlMtx44* const matrices = Matrices();
  const skeleton::skeleton* const skeleton = Skeleton();
  if (skeleton == nullptr || matrices == nullptr) {
    return bones;
  }
  bones.resize(skeleton->numJoints);
  for (size_t i = 0; i < bones.size(); ++i) {
    const skeleton::skeletonJoint& joint = skeleton->jointBuffer[i];
    bones[i].place = Moved(place_, Moved(matrices[i], {joint.worldPosition[0], joint.worldPosition[1], joint.worldPosition[2]}));
    bones[i].parent = joint.parent < bones.size() ? joint.parent : -1;
  }
  const char* name = nullptr;
  uint32_t joint = 0;
  for (uint32_t i = 0; anim::animGetSymbolByIndexByType(&StateOf(*mixer_), 0, i, &name, &joint) != 0; ++i) {
    if (joint < bones.size() && name != nullptr) {
      bones[joint].name = name;
    }
  }
  return bones;
}

std::optional<ml::mlMtx44> ModelOnStage::PlaceOfBone(std::string_view bone) const {
  const skeleton::skeleton* const skeleton = Skeleton();
  const ml::mlMtx44* const matrices = Matrices();
  const std::optional<uint32_t> joint = skeleton != nullptr && matrices != nullptr ? JointNamed(StateOf(*mixer_), bone) : std::nullopt;
  if (!joint || *joint >= skeleton->numJoints) {
    return std::nullopt;
  }
  const float* const at = skeleton->jointBuffer[*joint].worldPosition;
  ml::mlMtx44 placed;
  d3dx::D3DXMatrixTranslation(&placed, at[0], at[1], at[2]);
  d3dx::D3DXMatrixMultiply(&placed, &placed, &matrices[*joint]);
  return *d3dx::D3DXMatrixMultiply(&placed, &placed, &place_);
}

std::vector<fabric::ui::StageLocator> ModelOnStage::Locators() const {
  std::vector<fabric::ui::StageLocator> locators;
  const db::dbLocator_s* const list = runtime().locators;
  for (uint32_t i = 0; list != nullptr && i < list->numLocators; ++i) {
    const db::dbLocatorUnit_s& unit = list->units[i];
    ml::mlMtx44 placed;
    db::dbLocatorGetMtx(&unit, &place_, Posed(), &placed);
    locators.push_back({.name = std::to_string(unit.id), .joint = unit.joint, .place = PlaceOf(placed), .axes = AxesOf(placed)});
  }
  return locators;
}

std::vector<fabric::ui::StageVolume> ModelOnStage::Volumes() const {
  std::vector<fabric::ui::StageVolume> volumes;
  const db::dbModelVolumeList_s* const list = runtime().unit4;
  for (int32_t i = 0; list != nullptr && i < list->count; ++i) {
    const auto* const unit = reinterpret_cast<const db::dbModelVolume_s*>(&list->volumes[i]);
    fabric::ui::StageVolume volume{.name = std::format("surface {}, mask {:X}", unit->surfaceType, unit->surfaceMask), .from = {}, .to = {}};
    if (unit->type == db::kVolumeTypeCylinder) {
      const auto& cylinder = *reinterpret_cast<const db::dbVolumeCylinder_s*>(unit);
      const ml::mlVec top = cylinder.base + cylinder.axis * cylinder.height;
      ml::mlVec from, to;
      db::dbVolumeUnitTransform(unit, &place_, Posed(), &cylinder.base, &from);
      db::dbVolumeUnitTransform(unit, &place_, Posed(), &top, &to);
      volume.from = FromGame(from);
      volume.to = FromGame(to);
      volume.radius = unit->radius * scale_.x;
    } else {
      ml::mlVec centre;
      volume.radius = db::meSphereTransform(unit, &place_, Posed(), &centre);
      volume.from = volume.to = FromGame(centre);
    }
    volumes.push_back(std::move(volume));
  }
  return volumes;
}

}  // namespace detip::native::modding::ui
