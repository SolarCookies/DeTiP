// award_category, native: the award categories asset, looked up by "<category>_<subcategory>" name, and the scene load
// and kill callbacks sceneMainPinataInit installs, which the link put between the award objects.
// meLiveSystemsTickCallback and meLiveSystemsCallLastSlot, which run the Xbox Live systems' passes, are at the end
// (award_category_live.h).

#include "game/award/award.h"
#include "game/award/award_category_live.h"
#include "game/award/award_pending.h"
#include "game/live/live_types.h"
#include "game/obj/obj.h"
#include "game/requirements/requirements_support.h"
#include "game/serialise/serialise.h"
#include "core/native.h"
#include "core/native_alloc.h"

namespace detip::native::award {

namespace {

constexpr uint32_t kMsgSceneLoaded = 672;  // objMsgId_Pinata_UiAppScenePromoted
constexpr uint32_t kMsgSceneKilled = 673;  // objMsgId_Pinata_UiAppSceneDemoted

// The scene loaded message: its id and the scene.
struct SceneLoadedMsg {
  obj::objMsg_s header;
  Ptr<app::appScene_s> scene;
};

// The scene killed message: its id and the scene's name (a Ptr: in 32 bit pointer mode the name lives in the arena).
struct SceneKilledMsg {
  obj::objMsg_s header;
  Ptr<const char> sceneName;
};

}  // namespace

// The award category workspace (0x83A58728).
awardCategoryWorkspace_s* awardCategoryGetWorkspace() {
  static awardCategoryWorkspace_s* const workspace = New<awardCategoryWorkspace_s>();
  return workspace;
}

// meSceneLoadCallback(scene) (name proposed): the scene loaded message to the UI and the active player.
void meSceneLoadCallback(app::appScene_s* scene) {
  SceneLoadedMsg msg;
  obj::objMsgInit(&msg.header, kMsgSceneLoaded);
  msg.scene = scene;
  ui::uiSystemMessageHandler(&msg);
  player::playerInst_s* player = player::playerInstGetCurrentPlayer();
  if (player != nullptr) {
    player::playerInstSendMessage(player, &msg);
  }
}
DETIP_NATIVE(sub_822B0148, meSceneLoadCallback);

// meSceneKillCallback(sceneName) (name proposed): the scene killed message to the UI.
void meSceneKillCallback(const char* sceneName) {
  SceneKilledMsg msg;
  obj::objMsgInit(&msg.header, kMsgSceneKilled);
  msg.sceneName = sceneName;
  ui::uiSystemMessageHandler(&msg);
}
DETIP_NATIVE(sub_822B01C8, meSceneKillCallback);

// awardCategoryGetRosetteTexture(catId): the category entry named catId, or null. The retail build returns the entry
// itself (the beta's meGetStructureForId with the texture at its start).
const awardCategory_Insert_Structure_s* awardCategoryGetRosetteTexture(const char* catId) {
  char name[kCategoryIdSize];
  const awardCategoryWorkspace_s* workspace = awardCategoryGetWorkspace();
  for (int32_t index = 0; index < workspace->numCategories; ++index) {
    const awardCategory_Insert_Structure_s& entry = workspace->categories[index];
    libcmt::sprintf_s(name, kCategoryIdSize, kCategoryNameFormat, entry.category.c_str(), entry.subcategory.c_str());
    if (gl::glStringCompare(catId, name) == 0) {
      return &workspace->categories[index];
    }
  }
  return nullptr;
}
DETIP_NATIVE(sub_822B0208, awardCategoryGetRosetteTexture);

// awardCategoryWorkspace_Serialise(stream, workspace): the categories asset pointer and their count.
int32_t awardCategoryWorkspace_Serialise(serialise::serialiseStream_s* stream, awardCategoryWorkspace_s* workspace) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(awardCategoryWorkspace_s));
  RWAssetPointer(stream, &workspace->categories, "categories");
  RWInt(stream, &workspace->numCategories, "numCategories");
  return 1;
}
DETIP_NATIVE(sub_822B02A8, awardCategoryWorkspace_Serialise);

// awardCategoryId_Serialise(stream, catId): the name as a 44 byte string.
int32_t awardCategoryId_Serialise(serialise::serialiseStream_s* stream, awardCategoryId_s* catId) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(awardCategoryId_s));
  RWString(stream, catId->string, kCategoryIdSize, "string");
  return 1;
}
DETIP_NATIVE(sub_822B0368, awardCategoryId_Serialise);

// meLiveSystemsTickCallback(): the Xbox Live systems' post scene tick, allowed to tick.
int32_t meLiveSystemsTickCallback() {
  return live::liveMainTickPostScene(1);
}
DETIP_NATIVE(sub_822B00E0, meLiveSystemsTickCallback);

// meLiveSystemsCallLastSlot(): the last function of each initialised Xbox Live system (its draw), where it has one.
void meLiveSystemsCallLastSlot() {
  const live::liveMainSubProcessesTable_s* const systems = live::liveMainGetSubProcesses();
  const live::liveMainWorkspace_s* const main = live::liveMainGetWorkspace();
  for (uint32_t system = 0; system < live::kLiveMainSubProcesses; ++system) {
    if (main->initialised[system] == 0) {
      continue;
    }
    const live::liveMainFunc callback = systems[system].drawFn;
    if (callback != nullptr) {
      callback();
    }
  }
}
DETIP_NATIVE(sub_822B00E8, meLiveSystemsCallLastSlot);

}  // namespace detip::native::award
