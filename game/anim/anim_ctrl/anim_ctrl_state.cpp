// anim_ctrl_state, native: one animation of a controller: its asset, the anim library's state and the buffers it
// writes.

#include <cstring>

#include "game/anim/anim.h"
#include "game/anim/anim_pending.h"
#include "game/asset/asset.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "lib/anim/anim.h"
#include "core/native.h"

namespace detip::native::anim {

namespace {

// Whether a state names its asset by an aid (any of its 8 bytes set).
bool HasAid(const animCtrlState_s* state) {
  uint64_t aid;
  std::memcpy(&aid, state->animAid, sizeof(aid));
  return aid != 0;
}

}  // namespace

// animCtrlStateInit(state, anim, aid): state plays anim, or with an aid the asset it names (copied into the state and
// opened). Allocates the output buffer (the state's own skeleton's pose buffer) and, when the animation has blend
// shapes, their buffer.
void animCtrlStateInit(animCtrlState_s* state, const animBase* anim, const uint8_t* aid) {
  if (aid == nullptr) {
    std::memset(state->animAid, 0, sizeof(state->animAid));
  } else {
    if (state->animAid != aid) {
      std::memcpy(state->animAid, aid, sizeof(state->animAid));
    }
    anim = static_cast<const animBase*>(asset::assetManOpen_821D1CD0(state->animAid));
  }
  animState* const header = &state->header;
  animInitState(header, anim);
  const uint32_t size = animGetOutputBufferSize(header);
  header->_skeleton.poseBuffer = static_cast<float*>(gl::glMemAlloc(size));
  const uint32_t numBlendShapes = animGetNumBlendShapes(header);
  if (numBlendShapes == 0) {
    header->_skeleton.blendShapeBuffer = nullptr;
    return;
  }
  animSetBlendShapeBuffer(header, animBlendShapeAlloc(numBlendShapes));
}
DETIP_NATIVE(sub_821BFEE8, animCtrlStateInit);

// animCtrlStateFree(state): the buffers freed (only while the state has a skeleton) and the asset closed.
void animCtrlStateFree(animCtrlState_s* state) {
  animState* const header = &state->header;
  if (header->skeleton != nullptr && header->_skeleton.poseBuffer != nullptr) {
    gl::glMemFree(header->_skeleton.poseBuffer);
    header->_skeleton.poseBuffer = nullptr;
  }
  const animBase* const anim = header->header;
  if (anim != nullptr && HasAid(state)) {
    asset::assetManCloseData(anim);
    std::memset(state->animAid, 0, sizeof(state->animAid));
  }
  if (header->skeleton != nullptr && header->_skeleton.blendShapeBuffer != nullptr) {
    gl::glMemFree(header->_skeleton.blendShapeBuffer);
    header->_skeleton.blendShapeBuffer = nullptr;
  }
}
DETIP_NATIVE(sub_821BFFC8, animCtrlStateFree);

// animCtrlStateCopy(state, source, unused): state becomes a copy of source, its asset opened once more and its skeleton
// pointer moved to its own skeleton.
void animCtrlStateCopy(animCtrlState_s* state, const animCtrlState_s* source, uint32_t unused) {
  *state = *source;
  if (HasAid(state)) {
    asset::assetManOpen_821D1CD0(state->animAid);
  }
  state->header.skeleton = &state->header._skeleton;
}
DETIP_NATIVE(sub_821C0068, animCtrlStateCopy);

}  // namespace detip::native::anim
