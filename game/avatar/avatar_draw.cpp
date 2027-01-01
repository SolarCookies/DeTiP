// avatar_draw, native: an avatar in the views' draw lists, its model drawn for a pass, its visibility against the main
// camera's frustum, and the draw state's serialising.
//
// The draw goes to the gl model module's glModelDrawWithInvBasisMtx, which natively becomes a render::DrawModel record
// (docs/native_renderer.md 3.5 and 3.14); the draw params, their view and their light are read through the accessors
// of avatar_pending.h.

#include <cstddef>
#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_pending.h"
#include "game/avatar/avatar_support.h"
#include "game/cam/cam.h"
#include "game/ds/ds_serialise.h"
#include "game/ml/ml_serialise.h"
#include "game/modding/materials/materials.h"
#include "game/modding/variants/variant_looks.h"
#include "game/scenegraph/scenegraph.h"
#include "game/serialise/serialise.h"
#include "game/stats/stats_pending.h"
#include "game/support/support_pinata_msg.h"
#include "ml/ml_isect.h"
#include "render/models/glow_rule.h"

namespace detip::native::avatar {

namespace {

using serialise::kStreamRead;
using serialise::kStreamReadStub;

constexpr uint32_t kNodeTypeColour = 1016;
constexpr uint32_t kNodeTypeListNode = 1003;
constexpr uint32_t kNodeTypeBool = 18;
constexpr uint32_t kNodeTypeStructure = 19;

// The pass and draw mode drawn without the avatar's colour.
constexpr uint32_t kPassNoColour = 4;
constexpr int32_t kModeNoColour = 2;
// supportPinataTagClassify's classes of a pinata (an animal) and of the characters (the helpers, the ruffian minions,
// Dastardos, Professor Pester).
constexpr int32_t kClassAnimal = 0;
constexpr int32_t kClassHelper = 2;
// Its classes of a plant and of a flower on one.
constexpr int32_t kClassPlant = 5;
constexpr int32_t kClassFlowerHead = 16;
// The ruffian guards on the mountain, props of their own.
constexpr int32_t kTagRuffianGuardMedium = 876;
constexpr int32_t kTagRuffianGuardHigh = 878;
constexpr int32_t kTagRuffianGuardLow = 879;

// Which emissive textures of an avatar's model are a glow (docs/native_deferred.md 11.24).
render::models::GlowRule GlowRuleOf(int32_t tag, int32_t tagClass) {
  if (tagClass == kClassAnimal) {
    return support::supportPinataTagIsPest(tag) != 0 ? render::models::GlowRule::kNever : render::models::GlowRule::kPinata;
  }
  const bool guard = tag == kTagRuffianGuardMedium || tag == kTagRuffianGuardHigh || tag == kTagRuffianGuardLow;
  const bool plant = tagClass == kClassPlant || tagClass == kClassFlowerHead;  // the bluebell is self lit by its own colours
  return guard || plant || tagClass == kClassHelper ? render::models::GlowRule::kOwnPattern : render::models::GlowRule::kAll;
}

// The avatar's number for its model's light (scenegraphDrawSetInstanceKey): its game id, 0 without one.
uint32_t InstanceKeyOf(const avatarInst_s* inst) {
  const obj::gameIdComplete_s& id = inst->objectInstance._id.complete;
  return id.id == 0 ? 0 : static_cast<uint32_t>(id.id) | static_cast<uint32_t>(id.key) << 16 | static_cast<uint32_t>(id.save) << 24;
}

// The avatar's node of a view taken out of its list (dsLinkedListNode_s removal, inlined). True when it was in one.
bool RemoveNode(ds::dsLinkedListNode_s& node) {
  if (node.prevPtr == nullptr) {
    return false;
  }
  node.prevPtr->nextPtr = node.nextPtr;
  if (node.nextPtr != nullptr) {
    node.nextPtr->prevPtr = node.prevPtr;
  }
  node.prevPtr = nullptr;
  node.nextPtr = nullptr;
  return true;
}

// A colour as the guest loads it as a word: red in the high byte.
uint32_t ColourWord(const ml::mlColour_s& colour) {
  return (static_cast<uint32_t>(colour.r) << 24) | (static_cast<uint32_t>(colour.g) << 16) | (static_cast<uint32_t>(colour.b) << 8) | colour.a;
}

// A colour of the draw state as its own structure; a failure clears it on a read and fails the stream.
void SerialiseColour(serialiseStream_s* stream, ml::mlColour_s* colour, const char* name) {
  if (serialise::serialiseStreamRW_BeginStructureX(stream, colour, name, kNodeTypeColour, 1) != 0) {
    ml::mlColour_Serialise(stream, colour);
    if (serialise::serialiseStreamRW_EndStructureX2(stream) != 0) {
      return;
    }
  }
  if (stream->streamType == kStreamRead && colour != nullptr) {
    *colour = ml::mlColour_s{};
  }
  stream->success = 0;
}

}  // namespace

// meDrawInst(inst, params): the avatar's model drawn for a pass: its fur LOD worked out from the pass's light and view,
// or from the main camera, its colour and opaque dithering set (no colour for mode 2 or pass 4), its draw callbacks
// around the draw, and in a light's pass its membranes ticked once a frame. 0 for a hidden avatar or one without a
// model, else 1.
int32_t meDrawInst(avatarInst_s* inst, const scene::sceneObjDrawParams_s* params) {
  if (inst->_draw.hide != 0) {
    return 0;
  }
  model::modelInst_s* model = inst->_model.draw;
  if (model == nullptr) {
    return 0;
  }
  const float distance = inst->_extent.proximitySphereRadius;
  const scene::sceneObjDrawView_s* view = scene::sceneObjDrawParamsGetView(params);
  const scene::sceneObjDrawLight_s* light = scene::sceneObjDrawParamsGetLight(params);
  if (view != nullptr && light != nullptr) {
    gl::glModelCalculateFurLOD(model, scene::sceneObjDrawLightGetEye(light), scene::sceneObjDrawViewGetCameraPos(view), view, scene::sceneObjDrawViewGetViewport(view), distance, scene::sceneObjDrawViewGetAspect(view), scene::sceneObjDrawViewGetFov(view));
  } else {
    mlVec pos;
    mlVec eye;
    cam::camViewport_s viewport;
    avatarPosGet(inst, &pos);
    cam::camMainGetPos(&eye);
    cam::camMainWorkspace_s* camera = cam::camMainGetWorkspace();
    const float fov = camera->virtCam->screenDist;
    cam::camMainGetOutputViewport(&viewport);
    const float aspect = cam::camMainGetAspectRatio();
    gl::glModelCalculateFurLOD(inst->_model.draw, &pos, &eye, camera, &viewport, distance, aspect, fov);
  }
  const uint32_t colour = light != nullptr ? scene::sceneObjDrawLightGetColour(light) : ColourWord(inst->_draw.colour);
  *gl::glModelGetSolidColourEnabled(model) = 1;
  scenegraph::scenegraphInst_s* sgInst = gl::glModelGetScenegraphInst(model);
  sgInst->solidColourEnabled = 1;
  *gl::glModelGetSolidColour(model) = colour;
  sgInst->solidColour = colour;
  const uint32_t dithering = light != nullptr ? scene::sceneObjDrawLightGetUseOpaqueDithering(scene::sceneObjDrawParamsGetLight(params)) : static_cast<uint32_t>(inst->_draw.useOpaqueDithering);
  sgInst->useOpaqueDithering = static_cast<uint8_t>(dithering);
  *gl::glModelGetUseOpaqueDithering(model) = dithering;
  if (scene::sceneObjDrawParamsGetMode(params) == kModeNoColour || scene::sceneObjDrawParamsGetPass(params) == kPassNoColour) {
    *gl::glModelGetSolidColourEnabled(model) = 0;
    sgInst->solidColourEnabled = 0;
  }
  if (inst->_draw.callbacks.preDraw != nullptr) {
    inst->_draw.callbacks.preDraw(inst, params, inst->_draw.callbacks.data);
  }
  const mlMtx44* basis = &inst->_mtx.basis;
  const mlMtx44* invBasis = &inst->_mtx.invBasis;
  if (scene::sceneObjDrawParamsGetLight(params) != nullptr) {
    avatarModelMembrane_s* membranes = &inst->_model.membraneList;
    if (inst->_model.membraneList.unitList != nullptr && inst->_model.lastTickOfMembraneConstruction != scene::sceneObjDrawViewGetFrame(scene::sceneObjDrawParamsGetView(params))) {
      inst->_model.lastTickOfMembraneConstruction = scene::sceneObjDrawViewGetFrame(scene::sceneObjDrawParamsGetView(params));
      avatarModelMembraneTickFromGraphicsThread(inst, model, membranes, scene::sceneObjDrawParamsGetLight(params), scene::sceneObjDrawParamsGetView(params));
    }
    basis = scene::sceneObjDrawLightGetBasis(scene::sceneObjDrawParamsGetLight(params));
    invBasis = nullptr;
  }
  // Native: an animal's model is a pinata's for the improved lighting, a character's self lighting is no glow, the model's
  // light is the avatar's wherever it walks, and a mod's custom variant wears its look (scenegraph.h
  // scenegraphDrawSetPinata, scenegraphDrawSetGlowRule, scenegraphDrawSetInstanceKey, and DrawnLook).
  const int32_t tag = avatarInstGetTag(inst);
  const int32_t tagClass = support::supportPinataTagClassify(tag);
  scenegraph::scenegraphDrawSetPinata(tagClass == kClassAnimal);
  scenegraph::scenegraphDrawSetGlowRule(GlowRuleOf(tag, tagClass));
  scenegraph::scenegraphDrawSetInstanceKey(InstanceKeyOf(inst));
  {
    const modding::variants::DrawnLook look(inst, tag, sgInst);
    const modding::materials::DressedModel dressed(inst, sgInst);  // in a mod's material, if it wears one
    gl::glModelDrawWithInvBasisMtx(model, basis, invBasis, scene::sceneObjDrawParamsGetPass(params), scene::sceneObjDrawParamsGetView(params));
  }
  scenegraph::scenegraphDrawSetPinata(false);
  scenegraph::scenegraphDrawSetInstanceKey(0);
  scenegraph::scenegraphDrawSetGlowRule(render::models::GlowRule::kAll);
  if (inst->_draw.callbacks.postDraw != nullptr) {
    inst->_draw.callbacks.postDraw(inst, params, inst->_draw.callbacks.data);
  }
  return 1;
}
DETIP_NATIVE(sub_821E0E40, meDrawInst);

// avatarIsVisible(inst, view): whether the view can see the avatar: always with kDrawFlagAlwaysVisible, never with no
// proximity sphere, else its sphere against the main camera's frustum, the plane that culls it kept in the view's slot.
int32_t avatarIsVisible(avatarInst_s* inst, const scene::sceneObjDrawView_s* view) {
  if ((inst->_draw.flags & kDrawFlagAlwaysVisible) != 0) {
    return 1;
  }
  mlVec pos;
  avatarPosGet(inst, &pos);
  const float radius = inst->_extent.proximitySphereRadius;
  if (radius == 0.0f) {
    return 0;
  }
  const uint32_t index = scene::sceneObjDrawViewGetCamera(view) + scene::sceneObjDrawViewGetIndex(view);
  uint8_t* cullPlane = &inst->_draw.cullPlaneIndex[0] + index;
  return ml::mlSphereInFrustum(&cam::camMainGetWorkspace()->clipFrustum, &pos, radius, cullPlane) ? 1 : 0;
}
DETIP_NATIVE(sub_821E0BE0, avatarIsVisible);

// _avatarDrawInst(inst, params): the class's draw slot, meDrawInst.
int32_t _avatarDrawInst(avatarInst_s* inst, const scene::sceneObjDrawParams_s* params) {
  return meDrawInst(inst, params);
}
DETIP_NATIVE(sub_821E0C80, _avatarDrawInst);

// avatarDrawAddToLists(inst, scene): the avatar put in each view's draw list it is not in yet, after the last node
// reached through the sentinel's first link. 1 when it was added to any. Retail quirk: without a scene it reads guest low
// memory; natively it is added to none, as a thing made hidden is shown before it is in its scene.
int32_t avatarDrawAddToLists(avatarInst_s* inst, app::appScene_s* scene) {
  if (scene == nullptr) {
    return 0;
  }
  int32_t added = 0;
  for (uint32_t view = 0; view < kDrawViews; ++view) {
    ds::dsLinkedListNode_s& node = inst->_draw.camera[view].listNode;
    if (node.prevPtr != nullptr) {
      continue;
    }
    ds::dsLinkedListNode_s* last = scene::sceneGetDrawListSentinel(scene, view);
    while (last->prevPtr != nullptr) {
      last = last->prevPtr;
    }
    ds::dsLinkedListNode_s* after = last->nextPtr;
    last->nextPtr = &node;
    node.prevPtr = last;
    node.nextPtr = after;
    if (after != nullptr) {
      after->prevPtr = &node;
    }
    added = 1;
  }
  return added;
}
DETIP_NATIVE(sub_821E0C88, avatarDrawAddToLists);

// avatarDrawRemoveFromLists(inst, view): the avatar taken out of the draw lists of views view, view + 1 and view + 2
// (callers pass 0 for all three; the original does not bound them). 1 when it was in any.
int32_t avatarDrawRemoveFromLists(avatarInst_s* inst, uint32_t view) {
  avatarDrawCamera_s* cameras = &inst->_draw.camera[0];
  int32_t removed = 0;
  for (uint32_t i = 0; i < kDrawViews; ++i) {
    if (RemoveNode(cameras[view + i].listNode)) {
      removed = 1;
    }
  }
  return removed;
}
DETIP_NATIVE(sub_821E0D10, avatarDrawRemoveFromLists);

// avatarDrawIsInDrawListAndNotHidden(inst): whether the avatar is in some view's draw list and not hidden.
int32_t avatarDrawIsInDrawListAndNotHidden(avatarInst_s* inst) {
  if (inst->_draw.hide != 0) {
    return 0;
  }
  for (uint32_t view = 0; view < kDrawViews; ++view) {
    if (inst->_draw.camera[view].listNode.prevPtr != nullptr) {
      return 1;
    }
  }
  return 0;
}
DETIP_NATIVE(sub_821E0DE8, avatarDrawIsInDrawListAndNotHidden);

// avatarDraw_Serialise(stream, draw): whether the avatar is in a draw list (a bool of its own; a read puts it back in
// the lists whatever it says), the visibility, flags and hide words, the two colours and the callbacks' data pointer.
int32_t avatarDraw_Serialise(serialiseStream_s* stream, avatarDraw_s* draw) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(avatarDraw_s));
  uint32_t isInList = 0;
  const uint32_t type = stream->streamType;
  if (type != kStreamRead && type != kStreamReadStub) {
    isInList = draw->camera[0].listNode.prevPtr != nullptr ? 1 : 0;
  }
  if (serialise::serialiseStreamRW_BeginStructureX(stream, &isInList, "avatarDrawCameraSerialise", kNodeTypeBool, 0) != 0) {
    serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(isInList));
    serialise::RWBool(stream, &isInList, "isInList");
    serialise::serialiseStreamRW_EndStructureX2(stream);
  } else {
    if (stream->streamType == kStreamRead) {
      isInList = 0;
    }
    stream->success = 0;
  }
  if (stream->streamType == kStreamRead) {
    avatarInst_s* inst = reinterpret_cast<avatarInst_s*>(reinterpret_cast<uint8_t*>(draw) - offsetof(avatarInst_s, _draw));
    avatarDrawAddToLists(inst, inst->scene);
  }
  serialise::RWInt(stream, &draw->visibilityFlags, "visibilityFlags");
  serialise::RWInt(stream, &draw->flags, "flags");
  serialise::RWInt(stream, &draw->hide, "hide");
  SerialiseColour(stream, &draw->colour, "colour");
  SerialiseColour(stream, &draw->blend, "blend");
  avatarDrawCallbacks_s* callbacks = &draw->callbacks;
  if (serialise::serialiseStreamRW_BeginStructureX(stream, callbacks, "callbacks", kNodeTypeStructure, 0) == 0) {
    serialise::serialiseStreamRW_Failed(stream, callbacks, static_cast<uint32_t>(sizeof(avatarDrawCallbacks_s)));
    return 1;
  }
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(avatarDrawCallbacks_s));
  serialise::RWPointer(stream, &callbacks->data, "data");
  serialise::serialiseStreamRW_EndStructureX2(stream);
  return 1;
}
DETIP_NATIVE(sub_821E1068, avatarDraw_Serialise);

// avatarDrawCamera_Serialise(stream, camera): the list node as a structure of its own (cleared on a failed read) and
// the distance.
int32_t avatarDrawCamera_Serialise(serialiseStream_s* stream, avatarDrawCamera_s* camera) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(avatarDrawCamera_s));
  serialise::RWStructure(stream, &camera->listNode, "listNode", kNodeTypeListNode, 1, ds::dsLinkedListNode_Serialise);
  serialise::RWFloat(stream, &camera->distanceSqr, "distanceSqr");
  return 1;
}
DETIP_NATIVE(sub_821E1408, avatarDrawCamera_Serialise);

}  // namespace detip::native::avatar
