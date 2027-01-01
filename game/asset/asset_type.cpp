// asset_type, native: the asset types: the Types table, and finding one in it by name.

#include <cstring>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/asset/asset_pending.h"
#include "game/asset/asset_support.h"

namespace detip::native::asset {

namespace {

// The names of the guest's Types table (0x82BF5B28, 73 entries of 20 bytes): a type's number in an aid is its index.
// The callbacks start empty; the db and base modules install theirs (dbModelInit and the others).
constexpr const char* kTypeNames[kAssetTypeCount] = {
    "Vehicle", "Texture", "Anim", "Pfont", "Model", "AnimEvents", "Expression", "Cutscene",
    "CutsceneEvents", "Movie", "Misc", "Actorgoals", "Marker", "Callout", "AidList", "AccessoryModel",
    "Loctext", "XWavebank", "XSoundbank", "Camera", "XCuelist", "Font", "VehicleBlock", "XWavebankLoc",
    "Script", "ActorAttribs", "FxEmitter", "FxParticle", "FxRumble", "FxCamShake", "ObjParams", "AnimTable",
    "AttackData", "HitReaction", "ScriptTable", "StateTable", "SaveGamePinata", "LiveSessionParams", "LiveTemplate", "GardenFeature",
    "UIMenuItems", "StatsPinata", "ReqsPinata", "BifSpecPinata", "UiPageSelect", "XuiPackage", "XuiCacheFile", "XuiScene",
    "XuiSkin", "XuiFont", "XuiLoadList", "XuiExtension", "TTFont", "EntryPoint", "TagGroup", "VinceData",
    "XenonTV", "XlsData", "XGlobalSettings", "LuaScript", "AStar", "TestingTasks", "ScriptPinata", "Actionxls",
    "Action", "Skeleton", "Challenge", "Pip", "TurningCircle", "ModelExtras", "InterruptMethods", "FontCacheABC",
    "FontCacheSBM",
};

// The table, made on first use. Its names are copied into native allocations, so a Ptr can hold them in either pointer
// mode.
assetType_s* Types() {
  static assetType_s* const table = [] {
    assetType_s* types = NewArray<assetType_s>(kAssetTypeCount);
    for (int32_t i = 0; i < kAssetTypeCount; ++i) {
      const uint32_t length = static_cast<uint32_t>(std::strlen(kTypeNames[i])) + 1;
      char* name = static_cast<char*>(Allocate(length));
      std::memcpy(name, kTypeNames[i], length);
      types[i].name = name;
      types[i].nameLength = length;
      types[i].relocateFunc = nullptr;
      types[i].initFunc = nullptr;
      types[i].releaseFunc = nullptr;
    }
    return types;
  }();
  return table;
}

}  // namespace

assetType_s* assetTypeGet(int32_t index) {
  if (index < 0 || index >= kAssetTypeCount) {
    return nullptr;
  }
  return &Types()[index];
}

// meGetTypeFromName(name): the index of the type called name (ignoring case) in the Types table, or -1.
int32_t meGetTypeFromName(const char* name) {
  for (int32_t i = 0; i < kAssetTypeCount; ++i) {
    if (gl::glStringCompareI(Type(static_cast<uint32_t>(i))->name, name) == 0) {
      return i;
    }
  }
  return -1;
}
DETIP_NATIVE(sub_821D38D8, meGetTypeFromName);

}  // namespace detip::native::asset
