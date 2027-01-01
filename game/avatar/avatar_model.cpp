// avatar_model, native: an avatar's model: making it from its asset, its switches and colour displacements, its pose,
// the scene lights and blend shape weights it drives, and the message that tells the avatar its model changed.

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_pending.h"
#include "game/avatar/avatar_support.h"
#include "game/db/db.h"
#include "game/ds/ds_serialise.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/light/light_types.h"
#include "game/ml/ml_serialise.h"
#include "game/modding/variants/variant_traits.h"
#include "game/obj/obj.h"
#include "game/scenegraph/scenegraph.h"
#include "game/serialise/serialise.h"

namespace detip::native::avatar {

namespace {

using serialise::kStreamRead;

// The bytes of the static buffer avatarModelGetDbModelAid fills (0x83EA06C0), as long as an asset name.
constexpr uint32_t kAidNameBufferSize = 128;

// The name given for an avatar without a model (0x8210A1B0, an empty string).
constexpr const char* kNoModelName = "";

// The colour displacement a variant blends over (0x82115BCC).
constexpr const char* kNameVariantDisplacement = "default";

// The avatar a model part is in. Native only.
const avatarInst_s* AvatarOf(const avatarModel_s* model) {
  return reinterpret_cast<const avatarInst_s*>(reinterpret_cast<const uint8_t*>(model) - offsetof(avatarInst_s, _model));
}

constexpr uint32_t kMsgModelSet = 37;  // objMsg_e: the avatar's model was set

constexpr uint32_t kNodeTypeVec = 1014;
constexpr uint32_t kNodeTypeDraw = 6004;

// The room a message gets in the original's frame (0x50 to the end of its 112 bytes).
constexpr uint32_t kMsgRoom = 32;

// The pose a buffer of a model draws with: its override when it has one, else its standard pose.
anim::animPose_s* BufferPose(model::modelInst_s* model, uint32_t buffer) {
  anim::animPose_s* override = gl::glModelGetPoseOverride(model, buffer);
  return override != nullptr ? override : gl::glModelGetPoseStandard(model, buffer);
}

// The joint matrices of a pose, null for a pose without them.
ml::mlMtx44* PoseMatrices(anim::animPose_s* pose) {
  return pose->noMtxBuffer == 0 ? reinterpret_cast<ml::mlMtx44*>(pose + 1) : nullptr;
}

// Where switch index's two bits sit in the model's switch bytes: the byte and the shift in it.
uint8_t* SwitchByte(model::modelInst_s* model, uint32_t index) {
  const int32_t bit = static_cast<int32_t>((index << 1) & 0x1FEu);
  return gl::glModelGetSwitchStates(model) + bit / 8;
}

uint32_t SwitchShift(uint32_t index) {
  const int32_t bit = static_cast<int32_t>((index << 1) & 0x1FEu);
  return static_cast<uint32_t>(bit - (bit / 8) * 8);
}

// The model's colour displacements.
scenegraph::scenegraphInst_s* Displacements(model::modelInst_s* model) {
  return gl::glModelGetScenegraphInst(model);
}

float TotalDisplacement(model::modelInst_s* model) {
  return scenegraph::scenegraphInstGetTotalColourDisplacementBlendValue(gl::glModelGetScenegraphInst(model));
}

// The aid's 8 bytes as the word the original compares (null reads as 0; the guest reads address 0).
uint64_t AidWord(const uint8_t* aid) {
  uint64_t word = 0;
  if (aid != nullptr) {
    std::memcpy(&word, aid, sizeof(word));
  }
  return word;
}

// The scene light of the scene's point lights with the id, null for none.
light::lightMainPointLight_s* FindLight(ds::dsList_s* list, int32_t id) {
  if (list == nullptr) {
    return nullptr;
  }
  const uint8_t* top = list->top;
  for (uint8_t* entry = list->base; entry < top; entry += list->blockSize) {
    light::lightMainPointLight_s* light = reinterpret_cast<light::lightMainPointLight_s*>(entry);
    if (light->ref == id) {
      return light;
    }
  }
  return nullptr;
}

}  // namespace

// avatarModelGetDbModelAid(inst): the asset name of the avatar's model, in a static buffer.
const char* avatarModelGetDbModelAid(avatarInst_s* inst) {
  static char aidNameBuffer[kAidNameBufferSize];
  model::modelInst_s* model = inst->_model.draw;
  if (model == nullptr) {
    return kNoModelName;
  }
  asset::assetDbFindByHash(aidNameBuffer, gl::glModelGetAid(model));
  return aidNameBuffer;
}
DETIP_NATIVE(sub_821E9C78, avatarModelGetDbModelAid);

// avatarModelGetPose(inst): the model's pose, null without a model.
anim::animPose_s* avatarModelGetPose(avatarInst_s* inst) {
  model::modelInst_s* model = inst->_model.draw;
  if (model == nullptr) {
    return nullptr;
  }
  return gl::glModelGetPose(model);
}
DETIP_NATIVE(sub_821E9CD8, avatarModelGetPose);

// avatarModelCopyPoseFromAvatar(inst, other): the pose of other's model in the active buffer copied into both buffers
// of the avatar's model, joint by joint (as many as the avatar's scenegraph has), and both marked valid. (The original
// works with the distances between the three matrix arrays; a pose without matrices there writes near address 0.)
void avatarModelCopyPoseFromAvatar(avatarInst_s* inst, avatarInst_s* other) {
  model::modelInst_s* model = inst->_model.draw;
  anim::animPose_s* first = BufferPose(model, 0);
  ml::mlMtx44* firstMatrices = PoseMatrices(first);
  anim::animPose_s* second = BufferPose(model, 1);
  ml::mlMtx44* secondMatrices = PoseMatrices(second);
  anim::animPose_s* source = gl::glModelGetPose(other->_model.draw);
  const ml::mlMtx44* sourceMatrices = PoseMatrices(source);
  for (int32_t joint = 0;; ++joint) {
    const scenegraph::dbScenegraph_s* scenegraph = db::dbModelGetScenegraph(gl::glModelGetDbModel(inst->_model.draw));
    const int32_t joints = scenegraph != nullptr ? scenegraph->numJoints : 0;
    if (joint >= joints) {
      break;
    }
    const ml::mlMtx44* matrix = &sourceMatrices[joint];
    ml::mlMtx44* intoSecond = &secondMatrices[joint];
    ml::mlMtx44* intoFirst = &firstMatrices[joint];
    *intoFirst = *matrix;
    *intoSecond = *matrix;
  }
  first->valid = 1;
  second->valid = 1;
}
DETIP_NATIVE(sub_821E9CF0, avatarModelCopyPoseFromAvatar);

// avatarModelSetDbModel(inst, aid): the avatar's model made from aid (the old one killed with its membranes) unless it
// is that model already. 1 on success; an empty aid only tells the avatar.
int32_t avatarModelSetDbModel(avatarInst_s* inst, const uint8_t* aid) {
  model::modelInst_s* model = inst->_model.draw;
  if (model != nullptr) {
    // The aid is read before it is tested, as the original does.
    if (AidWord(aid) == AidWord(gl::glModelGetAid(model))) {
      return 1;
    }
    gl::glModelKill(model);
    inst->_model.draw = nullptr;
    avatarModelMembraneDestruct(&inst->_model.membraneList);
  }
  if (aid != nullptr && AidWord(aid) != 0) {
    inst->_model.draw = gl::glModelMake(aid, 1);
    return meConstructModel(inst) != 0 ? 1 : 0;
  }
  meSendModelSetMsg(inst);
  return 1;
}
DETIP_NATIVE(sub_821E9E40, avatarModelSetDbModel);

// avatarModelSetSwitchState(inst, index, state): the model's switch index set to state (two bits).
void avatarModelSetSwitchState(avatarInst_s* inst, uint32_t index, uint32_t state) {
  model::modelInst_s* model = inst->_model.draw;
  if (model == nullptr) {
    return;
  }
  const uint32_t shift = SwitchShift(index);
  uint8_t* byte = SwitchByte(model, index);
  const uint32_t cleared = *byte & ~(3u << shift);
  *byte = static_cast<uint8_t>(cleared | ((state & 0xFFu) << shift));
}
DETIP_NATIVE(sub_821E9EE0, avatarModelSetSwitchState);

// avatarModelGetSwitchState(inst, index): the state of the model's switch index, 0 without a model.
uint32_t avatarModelGetSwitchState(avatarInst_s* inst, uint32_t index) {
  model::modelInst_s* model = inst->_model.draw;
  if (model == nullptr) {
    return 0;
  }
  return (static_cast<uint32_t>(*SwitchByte(model, index)) >> (SwitchShift(index) & 0xFFu)) & 3u;
}
DETIP_NATIVE(sub_821E9F38, avatarModelGetSwitchState);

// meSendModelSetMsg(inst): the avatar told its model was set (message 37) through its class's handler, when it is in a
// scene.
void meSendModelSetMsg(avatarInst_s* inst) {
  if (inst->scene == nullptr) {
    return;
  }
  alignas(8) uint8_t room[kMsgRoom] = {};
  obj::objMsg_s* msg = reinterpret_cast<obj::objMsg_s*>(room);
  obj::objMsgInit(msg, kMsgModelSet);
  obj::objFunc_s* func = inst->objectInstance.func;
  func->message(&inst->objectInstance, msg);
}
DETIP_NATIVE(sub_821E9F88, meSendModelSetMsg);

// avatarModelClearColourDisplacement(inst): every colour displacement of the model blended out.
void avatarModelClearColourDisplacement(avatarInst_s* inst) {
  model::modelInst_s* model = inst->_model.draw;
  if (model == nullptr || Displacements(model)->colourDisplacementTableSize <= 0) {
    return;
  }
  for (int32_t i = 0; i < Displacements(model)->colourDisplacementTableSize; ++i) {
    Displacements(model)->colourDisplacementTable[i].blend = 0.0f;
  }
}
DETIP_NATIVE(sub_821E9FE0, avatarModelClearColourDisplacement);

// avatarModelSetColourDisplacementByIndex(inst, index, blend): one colour displacement's blend, clamped to 0..1.
void avatarModelSetColourDisplacementByIndex(avatarInst_s* inst, uint32_t index, float blend) {
  model::modelInst_s* model = inst->_model.draw;
  if (model == nullptr) {
    return;
  }
  const int32_t slot = static_cast<int32_t>(index & 0xFFu);
  const float positive = std::max(0.0f, blend);
  if (slot >= Displacements(model)->colourDisplacementTableSize) {
    return;
  }
  Displacements(model)->colourDisplacementTable[slot].blend = std::min(positive, 1.0f);
}
DETIP_NATIVE(sub_821EA030, avatarModelSetColourDisplacementByIndex);

// avatarModelCopyColourDisplacements(inst, other): the avatar's colour displacement blends copied to other's model.
void avatarModelCopyColourDisplacements(avatarInst_s* inst, avatarInst_s* other) {
  model::modelInst_s* model = inst->_model.draw;
  if (model == nullptr) {
    return;
  }
  model::modelInst_s* target = other->_model.draw;
  if (target == nullptr || Displacements(model)->colourDisplacementTableSize <= 0) {
    return;
  }
  for (int32_t i = 0; i < Displacements(model)->colourDisplacementTableSize; ++i) {
    Displacements(target)->colourDisplacementTable[i].blend = Displacements(model)->colourDisplacementTable[i].blend;
  }
}
DETIP_NATIVE(sub_821EA210, avatarModelCopyColourDisplacements);

// avatarModelSetAreAssociatedSceneLightsEnabled(inst, enabled): the scene lights the model uses switched on or off.
// The original tests neither the model nor the scene, and a light the scene does not have gets its word written at
// address 0; natively a missing model, scene or light is passed over.
void avatarModelSetAreAssociatedSceneLightsEnabled(avatarInst_s* inst, uint32_t enabled) {
  model::modelInst_s* model = inst->_model.draw;
  app::appScene_s* scene = inst->scene;
  if (model == nullptr || gl::glModelGetLightsUsed(model) == 0 || gl::glModelGetLightCount(model) <= 0) {
    return;
  }
  for (int32_t i = 0; i < gl::glModelGetLightCount(model); ++i) {
    const int32_t id = gl::glModelGetLightIds(model)[i];
    ds::dsList_s* list = scene != nullptr ? scene::sceneGetPointLightList(scene) : nullptr;
    light::lightMainPointLight_s* found = FindLight(list, id);
    if (found != nullptr) {
      found->enabled = enabled;
    }
  }
}
DETIP_NATIVE(sub_821EA270, avatarModelSetAreAssociatedSceneLightsEnabled);

// meConstructModel(inst): the avatar's model asset and locators taken from its model, its membranes built at its
// scale, the avatar told and the model dirtied. 0 (after telling the avatar) without a model.
int32_t meConstructModel(avatarInst_s* inst) {
  if (inst->_model.draw == nullptr) {
    meSendModelSetMsg(inst);
    return 0;
  }
  const db::dbModel_s* model = gl::glModelGetDbModel(inst->_model.draw);
  inst->_model.model = model;
  inst->_model.locators = db::dbModelGetLocators(model);
  mlVec scale{inst->scale.x * inst->_model.scale.x, inst->_model.scale.y * inst->scale.y, inst->_model.scale.z * inst->scale.z};
  avatarModelMembraneConstruct(inst->_model.model, &inst->_model.membraneList, &scale);
  meSendModelSetMsg(inst);
  inst->objectInstance._netsync.actualDirtyFlags |= kDirtyModel;
  return 1;
}
DETIP_NATIVE(sub_821EA300, meConstructModel);

// avatarModelIsSwitchPresent(model, index): whether a model's asset has switch index (its switch unit's bit).
int32_t avatarModelIsSwitchPresent(model::modelInst_s* model, uint32_t index) {
  return db::dbModelSwitchesHas(db::dbModelGetSwitches(gl::glModelGetDbModel(model)), index) ? 1 : 0;
}
DETIP_NATIVE(sub_822259D8, avatarModelIsSwitchPresent);

// glModelDumpAllNow(): every model waiting in the dump list destroyed and freed, and the list emptied (gl_model's; the
// source file map puts it here). The end is the first list's, the list reread after each model, as the original does.
void glModelDumpAllNow() {
  *gl::glModelDumpGetWord04() = 0;
  ds::dsList_s* list = *gl::glModelDumpGetList();
  const uint8_t* top = list->top;
  for (uint8_t* entry = list->base; entry < top; entry += list->blockSize) {
    model::modelInst_s* model = reinterpret_cast<gl::glModelDumpEntry_s*>(entry)->model;
    gl::meModelDestruct(model);
    gl::glMemFree(model);
    list = *gl::glModelDumpGetList();
  }
  list->listSize = 0;
  list->top = list->base;
}
DETIP_NATIVE(sub_82225A30, glModelDumpAllNow);

// avatarModel_Serialise(stream, model): the scale (cleared on a failed read, failing the stream) and the drawn model
// (forgotten on a failed read).
int32_t avatarModel_Serialise(serialiseStream_s* stream, avatarModel_s* model) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(avatarModel_s));
  // Native: a mod's variant is saved in its species' size. The saved scale stands in the model for the write, as the stream
  // gives every address it writes an id and a load joins what has the same one.
  const bool sized = stream->streamType != kStreamRead && modding::variants::VariantHasSize(AvatarOf(model));
  const ml::mlVec scale = model->scale;
  if (sized) {
    model->scale = modding::variants::VariantSavedScale(AvatarOf(model));
  }
  serialise::RWStructure(stream, &model->scale, "scale", kNodeTypeVec, 1, ml::mlVec_Serialise);
  if (sized) {
    model->scale = scale;
  }
  model::modelInst_s* draw = model->draw;
  if (serialise::serialiseStreamRW_BeginStructureX(stream, draw, "draw", kNodeTypeDraw, 1) != 0) {
    gl::glModel_Serialise(stream, draw);
    serialise::serialiseStreamRW_EndStructureX2(stream);
    return 1;
  }
  if (stream->streamType == kStreamRead) {
    model->draw = nullptr;
  }
  return 1;
}
DETIP_NATIVE(sub_821E99F8, avatarModel_Serialise);

// avatarModelTick(inst): when the model uses scene lights, each of them (found by id among the scene's point lights)
// moved to the avatar's basis; then every linked blend shape weight copied to the weights linked to it.
void avatarModelTick(avatarInst_s* inst) {
  model::modelInst_s* model = inst->_model.draw;
  if (model != nullptr && gl::glModelGetLightCount(model) != 0) {
    app::appScene_s* scene = inst->scene;
    ds::dsList_s* lights = scene != nullptr ? scene::sceneGetPointLightList(scene) : nullptr;
    if (gl::glModelGetLightsUsed(model) != 0 && gl::glModelGetLightCount(model) > 0) {
      for (int32_t i = 0; i < gl::glModelGetLightCount(model); ++i) {
        const int32_t id = gl::glModelGetLightIds(model)[i];
        if (scene == nullptr || lights == nullptr) {
          continue;
        }
        light::lightMainPointLight_s* light = FindLight(lights, id);
        if (light != nullptr && &light->basisMtx != &inst->_mtx.basis) {
          std::memcpy(&light->basisMtx, &inst->_mtx.basis, sizeof(ml::mlMtx44));
        }
      }
    }
  }
  const support::supportBlendShapeBaseLODMapping_s& links = inst->_model.blendShapeMapping;
  if (links.mapping == nullptr || links.numBaseBlendShapes <= 0) {
    return;
  }
  float* weights = gl::glModelGetScenegraphInst(inst->_model.draw)->blendShapeWeights;
  for (int32_t j = 0; j < links.numBaseBlendShapes; ++j) {
    const support::supportBlendShapeIndividualMapping_s& entry = links.mapping[j];
    const float weight = weights[static_cast<uint32_t>(entry.baseWeightIndex)];
    for (int32_t k = 0; k < links.numLodLevels; ++k) {
      const int32_t target = links.mapping[j].lodWeightIndex[k];
      if (target != -1) {
        weights[static_cast<uint32_t>(target)] = weight;
      }
    }
  }
}
DETIP_NATIVE(sub_821E9B00, avatarModelTick);

// avatarModelSetColourDisplacementForVariant(inst, variant, blend): the variant's colour displacement blended in by
// blend over the base displacement, both out of what the other displacements leave (1 less their total, at most 1);
// a variant fully on is remembered in the model. When the displacements then add up to more than 1 they are scaled
// back to a total of 1. A negative variant puts the base displacement back.
void avatarModelSetColourDisplacementForVariant(avatarInst_s* inst, int32_t variant, float blend) {
  if (inst->_model.draw != nullptr) {
    gl::glModelSetColourDisplacementBlendByName(inst->_model.draw, kNameVariantDisplacement, 0.0f);
  }
  if (variant >= 0) {
    avatarModelSetColourDisplacementByIndex(inst, static_cast<uint32_t>(variant) & 0xFFu, 0.0f);
  }
  float total = 0.0f;
  if (inst->_model.draw != nullptr) {
    total = TotalDisplacement(inst->_model.draw);
  }
  float rest = 1.0f - total;
  if (rest < 0.0f) {
    return;
  }
  rest = std::min(1.0f, rest);
  if (variant >= 0) {
    if (!(blend < 1.0f) && inst->_model.draw != nullptr) {
      Displacements(inst->_model.draw)->curVariantColourIndex = static_cast<uint8_t>(variant);
    }
    if (inst->_model.draw != nullptr) {
      gl::glModelSetColourDisplacementBlendByName(inst->_model.draw, kNameVariantDisplacement, (1.0f - blend) * rest);
    }
    avatarModelSetColourDisplacementByIndex(inst, static_cast<uint32_t>(variant) & 0xFFu, rest * blend);
  } else if (inst->_model.draw != nullptr) {
    gl::glModelSetColourDisplacementBlendByName(inst->_model.draw, kNameVariantDisplacement, rest);
  }
  if (inst->_model.draw == nullptr || !(TotalDisplacement(inst->_model.draw) > 1.0f)) {
    return;
  }
  const float sum = TotalDisplacement(inst->_model.draw);
  if (!(sum > 0.0f)) {
    return;
  }
  scenegraph::scenegraphInst_s* displacements = Displacements(inst->_model.draw);
  if (displacements->colourDisplacementTableSize <= 0) {
    return;
  }
  const float scale = 1.0f / sum;
  for (int32_t i = 0; i < displacements->colourDisplacementTableSize; ++i) {
    scenegraph::scenegraphInstColourDisplacement_s& entry = displacements->colourDisplacementTable[i];
    entry.blend *= scale;
  }
}
DETIP_NATIVE(sub_821EA088, avatarModelSetColourDisplacementForVariant);

}  // namespace detip::native::avatar
