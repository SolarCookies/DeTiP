// background_tick, native: a background's tick (its animation and model), the parameters the scene loader makes a
// background with, and the registration of the base asset types.

#include <cstdint>
#include <cstdio>
#include <cstring>

#include "core/native.h"
#include "game/anim/anim.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar.h"
#include "game/background/background.h"
#include "game/background/background_pending.h"
#include "game/db/db.h"
#include "game/obj/obj.h"

namespace detip::native::background {

namespace {

constexpr int32_t kDefIdBackground = 4;      // the class the parameters name
constexpr uint32_t kTagBackground = 9;       // objTag_Background
constexpr uint16_t kParamsSize = 464;        // the background's parameter size, as the original writes it
constexpr char kFormatObjDefId[] = "objDefId_%s";  // 0x82121C2C

}  // namespace

// _backgroundTickInst(inst): the animation updated and built, then the model ticked.
void _backgroundTickInst(avatar::avatarInst_s* inst) {
  avatar::avatarAnimUpdateAnimation(inst);
  avatar::avatarAnimBuildAnimation(inst);
  avatar::avatarModelTick(inst);
}
DETIP_NATIVE(sub_821F0280, _backgroundTickInst);

// backgroundInitParams(params): avatar parameters for the background the scene loader is making: its class
// ("objDefId_" and the class's name, read from the class table as the original does), the parameter size 464, the tag
// name objTag_Background, and no animation (the 8 zero bytes at 0x8210A230).
void backgroundInitParams(avatar::avatarParams_s* params) {
  avatar::avatarParamsInit(params);
  const obj::objDefWorkspace_s* defs = obj::objDefGetWorkspace();
  const char* className = defs->data[kDefIdBackground - defs->idMin].className;
  std::snprintf(params->objParams.classId, sizeof(params->objParams.classId), kFormatObjDefId, className);
  params->objParams.size = kParamsSize;
  std::snprintf(params->objParams.tag, sizeof(params->objParams.tag), "%.63s", obj::objTagGetName(kTagBackground));
  std::memset(params->animAid, 0, sizeof(params->animAid));
}
DETIP_NATIVE(sub_821F01A8, backgroundInitParams);

}  // namespace detip::native::background

namespace detip::native::base {

namespace {

// nullsub_1 (0x8249E9D0) as a relocate and a release, and j_nullsub_2 (0x821FA108) as a release.
void NoRelocate([[maybe_unused]] void* data, [[maybe_unused]] void* base, [[maybe_unused]] void* memTable) {}
void NoRelease([[maybe_unused]] void* data) {}
void ReleaseNullsub2([[maybe_unused]] void* data) {
  db::j_nullsub_2();
}

// The callbacks of the types, as the Types table takes them.
int32_t InitAnim(void* data) {
  return db::dbAnimInitCallback(data) ? 1 : 0;
}
int32_t InitAnimTable(void* data) {
  return static_cast<int32_t>(anim::animTableInit(static_cast<anim::animTable_s*>(data)));
}
int32_t InitAnimTableAsset(void* data) {
  return static_cast<int32_t>(anim::animTableInitAsset(static_cast<const anim::animTableAsset_s*>(data)));
}
int32_t InitTexture(void* data) {
  db::dbTextureInitTexture(static_cast<db::dbTexture_s*>(data));
  return 1;  // the original leaves the texture in r3
}
void RelocateCutscene(void* data, [[maybe_unused]] void* base, [[maybe_unused]] void* memTable) {
  db::dbCutsceneRelocataCallback(static_cast<db::dbCutscene_s*>(data));
}
int32_t InitCutscene(void* data) {
  return static_cast<int32_t>(db::dbCutsceneInitCallback(static_cast<db::dbCutscene_s*>(data)));
}
void ReleaseCutscene(void* data) {
  db::dbCutsceneReleaseCallback(static_cast<db::dbCutscene_s*>(data));
}
void RelocateCamera(void* data, void* base, [[maybe_unused]] void* memTable) {
  db::dbCameraRelocate(static_cast<db::dbCamera_s*>(data), reinterpret_cast<ptrdiff_t>(base));
}
int32_t InitLocText([[maybe_unused]] void* data) {
  return 1;  // ReturnOne (0x8237ACF8)
}
int32_t InitCallout(void* data) {
  return db::dbCalloutAsset_meInitAsset(static_cast<db::dbCallout_CommonAndSize_s*>(data));
}
void ReleaseCallout(void* data) {
  db::dbCalloutAsset_meReleaseAsset(static_cast<db::dbCallout_CommonAndSize_s*>(data));
}

struct BaseType {
  const char* name;
  asset::assetTypeRelocateFunc relocate;
  asset::assetTypeInitFunc init;
  asset::assetTypeReleaseFunc release;
};

// The type's entry of the Types table given its name and callbacks (a null callback for the original's 0).
void RegisterType(const BaseType& type) {
  asset::assetType_s* entry = asset::assetTypeGet(asset::meGetTypeFromName(type.name));
  entry->name = type.name;
  entry->relocateFunc = type.relocate;
  entry->initFunc = type.init;
  entry->releaseFunc = type.release;
}

}  // namespace

// baseAssetInit() (stage 1 rex_baseAssetInit): the asset types every scene needs registered (their callbacks set in
// the Types table), the model types through dbModelInit after the texture. Retail quirk: "animtable" is registered
// twice, so its second init (animTableInitAsset) is the one kept.
void baseAssetInit() {
  RegisterType({"anim", NoRelocate, InitAnim, ReleaseNullsub2});
  RegisterType({"animtable", NoRelocate, InitAnimTable, NoRelease});
  RegisterType({"animtable", NoRelocate, InitAnimTableAsset, NoRelease});
  RegisterType({"texture", NoRelocate, InitTexture, NoRelease});
  db::dbModelInit();
  RegisterType({"cutscene", RelocateCutscene, InitCutscene, ReleaseCutscene});
  RegisterType({"camera", RelocateCamera, nullptr, nullptr});
  RegisterType({"loctext", nullptr, InitLocText, NoRelease});
  RegisterType({"callout", nullptr, InitCallout, ReleaseCallout});
  RegisterType({"xcuelist", NoRelocate, nullptr, NoRelease});
}
DETIP_NATIVE(sub_821F02C0, baseAssetInit);

}  // namespace detip::native::base
