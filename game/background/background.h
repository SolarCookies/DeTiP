#pragma once

// background, native (stage 2): the background class (stage 1 game/background): scenery avatars on the scene's
// background list. Its instance is an avatar followed by its own part (guest +0x960 to +0x970); the pinata background
// (game/pinatabg) builds on it.

#include <cstddef>
#include <cstdint>

#include "game/avatar/avatar_types.h"
#include "game/ds/ds_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::background {

// backgroundInst_s: the background's own part (guest +0x960): its node on the scene's background list and whether it
// is the scene's current background.
struct backgroundInst_s {
  ds::dsLinkedListNode_s node;  // +0x960
  int32_t framebufferClearDisabled;  // +0x968 the scene's current background, which turns the frame buffer clear off
  uint8_t unknown_96C[4];       // +0x96C
};

// backgroundParams_s: the background's own parameters (guest +0x1C8): the asset listing the models that disable the
// frame buffer clear.
struct backgroundParams_s {
  uint8_t clearDisablersAid[8];  // +0x1C8 assetId_s, a list of 8 byte aids ended by 0
};

// The background's function table (0x83EDF0E8 on the guest): the avatar's.
using backgroundFunc_s = avatar::avatarFunc_s;

// The triangle box the extents walk grows (min, max) and the hits' vertices it reads (meHitsExtentsCallback).
struct backgroundHitsBox_s {
  ml::mlVec min;
  ml::mlVec max;
  Ptr<const ml::mlVec> vertices;
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(backgroundInst_s) == 2416 - 0x960 && sizeof(backgroundParams_s) == 464 - 0x1C8);
#endif

// The background's part of an avatar and of its parameters.
backgroundInst_s* BackgroundOf(avatar::avatarInst_s* avatar);
const backgroundParams_s* BackgroundParamsOf(const obj::objParams_s* params);

// background_class.cpp
void background_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* backgroundClassFuncGet();
void backgroundClassFuncInit(backgroundFunc_s* funcs);
void backgroundClassFuncGetInstall();  // native only: objDefSetClassFuncGet(4, backgroundClassFuncGet)

// background_inst.cpp
uint32_t meCheckForBackgroundFrameBufferClearDisabling(const char* modelAid, const uint8_t* listAid);
int32_t _backgroundInstConstruct(avatar::avatarInst_s* inst, const obj::objParams_s* params, int32_t fromStream);
void _backgroundInstDestruct(avatar::avatarInst_s* inst);
int32_t backgroundInst_Serialise(serialise::serialiseStream_s* stream, avatar::avatarInst_s* inst);
void backgroundInstUpdateExtents(avatar::avatarInst_s* inst, app::appScene_s* scene);
int32_t meHitsExtentsCallback(const uint32_t* triangle, void* box);

// background_message.cpp
uint32_t _backgroundMessageHandler(avatar::avatarInst_s* inst, obj::objMsg_s* msg);

// background_tick.cpp
void backgroundInitParams(avatar::avatarParams_s* params);
void _backgroundTickInst(avatar::avatarInst_s* inst);

}  // namespace detip::native::background

namespace detip::native::base {

// background_tick.cpp: the asset types every scene needs (stage 1 rex_baseAssetInit).
void baseAssetInit();

}  // namespace detip::native::base
