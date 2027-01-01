// ui_xui_ingame_houseborder, native: HouseBorder, the border of a house's inside scene: it pushes the house's scene
// behind its loading loop and returns the player to the garden when the house goes, its cursor is lost, the player
// leaves or the 60 seconds run out.

#include <cstddef>
#include <cstdint>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/asset/asset_aid.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"
#include "game/scene/scene_pinata_saving.h"
#include "game/stats/stats.h"
#include "game/support/support_pinata_garden.h"
#include "game/ui/ui_game_types.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_border.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_border_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_houseborder.h"

namespace detip::native::ui {

// The opener (uiGameShowHouseBorder) builds the init data as uiGameHouseBorderInit_s: one layout at every pointer size.
static_assert(sizeof(uiGameHouseBorderInit_s) == sizeof(uiHouseBorderInit_s) && offsetof(uiGameHouseBorderInit_s, house) == offsetof(uiHouseBorderInit_s, house));
static_assert(offsetof(uiGameHouseBorderInit_s, houseTag) == offsetof(uiHouseBorderInit_s, houseTag) && offsetof(uiGameHouseBorderInit_s, couch) == offsetof(uiHouseBorderInit_s, otherCursor));

namespace {

constexpr uint32_t kSceneHouseBorder = 116;
constexpr uint32_t kAbilityLeave = 82;
constexpr float kTimeOutSeconds = 60.0f;  // 0x821611C0
constexpr int32_t kHouseThread = 3;

constexpr uint32_t kMsgHouseGone = 160;
constexpr uint32_t kMsgCursorLost = 164;
constexpr uint32_t kMsgAbility = 295;

// The return straight away when the scene allows leaving (the scene's abilities word of 82 is 1, which the original
// reads as +328 of the abilities at +460), else once the border has swept out.
void ReturnNowOrLater(uiHouseBorder_s* self) {
  const uint32_t* abilities = self->border.scene.abilities;
  if (abilities != nullptr && abilities[kAbilityLeave] == 1) {
    HouseBorder__ReturnToGarden(self);
  } else {
    self->returnPending = 1;
  }
}

// HouseBorder's table (0x821533D8): Border's with the house border's handlers.
const uiBorderVtable_s* HouseBorderVtable() {
  return ClassTable<uiBorderVtable_s>([](uiBorderVtable_s& table) {
    table = *Border_GetVtable();
    table.scene.onInit = +[](uiXuiScene_s* scene, void* init) { return HouseBorder__OnInit(SceneAs<uiHouseBorder_s>(scene), static_cast<const uiHouseBorderInit_s*>(init)); };
    table.scene.onDestroy = +[](uiXuiScene_s* scene) { HouseBorder__OnDestroy(SceneAs<uiBorder_s>(scene)); };
    table.scene.onTick = +[](uiXuiScene_s* scene, float seconds) { HouseBorder__OnTick(SceneAs<uiHouseBorder_s>(scene), seconds); };
    table.scene.gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { HouseBorder__GameMessageHandler(SceneAs<uiHouseBorder_s>(scene), msg); };
    table.appearSweptIn = +[](uiBorder_s* border) { HouseBorder___MeAppearSweptIn(reinterpret_cast<uiHouseBorder_s*>(border)); };
    table.loadingFinished = HouseBorder___MeLoadingFinished;
    table.appearSweptOut = +[](uiBorder_s* border) { HouseBorder___MeAppearSweptOut(reinterpret_cast<uiHouseBorder_s*>(border)); };
    table.disappearSweptIn = +[](uiBorder_s* border) { HouseBorder___MeDisappearSweptIn(reinterpret_cast<uiHouseBorder_s*>(border)); };
  });
}

}  // namespace

// HouseBorder::CreateInstance(handle, out): a new 596 byte house border (scene 116). kXuiOk, or kXuiOutOfMemory.
int32_t HouseBorder__CreateInstance(uiXuiHandle object, void** out) {
  return BorderCreateInstance<uiHouseBorder_s>(object, out, kSceneHouseBorder, HouseBorderVtable());
}
DETIP_NATIVE(sub_826043B8, HouseBorder__CreateInstance);

// HouseBorder::OnInit(this, init): the house, its tag and the cursor flag of the init block kept (the flag as the
// scene's local player word), the opening cursor noted (the other cursor with the flag, the main one without), the
// border set up, leaving forbidden, 60 seconds on the clock. Without a house the stats of the tag are opened and, when
// they have no interior scene, given back. Returns 1.
uint32_t HouseBorder__OnInit(uiHouseBorder_s* self, const uiHouseBorderInit_s* init) {
  self->house = init->house;
  uiXuiSystem_s* system = self->border.scene.scene.system;
  self->houseTag = init->houseTag;
  const uint32_t other = init->otherCursor;
  self->border.scene.localPlayer = other;
  self->cursor = BorderSceneCursor(system->scene, other != 0 ? 1 : 0);
  Border__OnInit(&self->border, const_cast<uiHouseBorderInit_s*>(init));
  XuiClass_Scene_Pinata__ModifyAbility(&self->border.scene, kAbilityLeave, 0);
  self->returning = 0;
  self->returnPending = 0;
  self->timeOut = kTimeOutSeconds;
  if (self->house == nullptr) {
    stats::statsManagerUnit_s* unit = stats::meLoadStats(self->houseTag);
    if (unit != nullptr) {
      const stats::statsCommon_s* stats = unit->common;
      // Retail quirk: stats with an interior scene are kept open.
      if (stats == nullptr || !asset::AidIsSet(stats::statsHouseGetInteriorAid(stats))) {
        unit->refCount -= 1;
      }
    }
  }
  return 1;
}
DETIP_NATIVE(sub_82604430, HouseBorder__OnInit);

// HouseBorder::GameMessageHandler(this, msg): the house gone (160) leaves the house mating's slots and ends the house
// (the return now or once swept out), the cursor's loss (164) likewise, and the leave ability (295 with 82) returns the
// player; then the pinata scene's handling.
void HouseBorder__GameMessageHandler(uiHouseBorder_s* self, obj::objMsg_s* msg) {
  const uint32_t id = msg->id;
  if (id == kMsgHouseGone) {
    auto* house = static_cast<avatar::avatarInst_s*>(reinterpret_cast<const uiBorderMsgObject_s*>(msg)->object.get());
    if (self->house == house) {
      support::supportPinataHouseMating_s* mating = support::supportPinataHouseGetMating();
      if (house == mating->a) {
        mating->a = nullptr;
      } else if (house == mating->b) {
        mating->b = nullptr;
      } else if (house == mating->house) {
        mating->house = nullptr;
      }
      self->house = nullptr;
      ReturnNowOrLater(self);
      self->border.refocusCursor = 1;
    }
  } else if (id == kMsgCursorLost) {
    if (reinterpret_cast<const uiBorderMsgObject_s*>(msg)->object.get() == self->cursor.get()) {
      self->house = nullptr;
      self->cursor = nullptr;
      ReturnNowOrLater(self);
    }
  } else if (id == kMsgAbility) {
    auto* button = reinterpret_cast<uiBorderMsgButton_s*>(msg);
    const int32_t* ability = button->button;
    if (ability != nullptr && *ability == static_cast<int32_t>(kAbilityLeave)) {
      HouseBorder__ReturnToGarden(self);
      button->handled = 1;
    }
  }
  XuiClass_Scene_Pinata__GameMessageHandler(&self->border.scene, msg);
}
DETIP_NATIVE(sub_82604550, HouseBorder__GameMessageHandler);

// HouseBorder::OnTick(this, seconds): the border's tick, then the clock runs down while it is above 0 and sends the
// player back as it reaches 0 (a NaN clock stands still).
void HouseBorder__OnTick(uiHouseBorder_s* self, float seconds) {
  Border__OnTick(&self->border);
  float timeOut = self->timeOut;
  if (!(timeOut > 0.0f)) {
    return;
  }
  timeOut -= seconds;
  self->timeOut = timeOut;
  if (timeOut > 0.0f) {
    return;
  }
  self->timeOut = 0.0f;
  HouseBorder__ReturnToGarden(self);
}
DETIP_NATIVE(sub_826046D0, HouseBorder__OnTick);

// HouseBorder::ReturnToGarden(this): once only, leaving forbidden and the border's swoop in played.
void HouseBorder__ReturnToGarden(uiHouseBorder_s* self) {
  if (self->returning != 0) {
    return;
  }
  XuiClass_Scene_Pinata__ModifyAbility(&self->border.scene, kAbilityLeave, 0);
  Border___MePlayDisappearSwoopIn(&self->border);
  self->returning = 1;
}
DETIP_NATIVE(sub_82604738, HouseBorder__ReturnToGarden);

// HouseBorder::_MeAppearSweptIn(this): with a house, a house with an interior scene becomes the house mating's house and
// that scene (named by its stats) is pushed on thread 3, then the loading loop plays; without one the scene closes at
// once (its table's slot +136).
void HouseBorder___MeAppearSweptIn(uiHouseBorder_s* self) {
  avatar::avatarInst_s* house = self->house;
  if (house == nullptr) {
    uiXuiScene_s* scene = &self->border.scene.scene;
    scene->vtable->closeImmediately(scene, 0);
    return;
  }
  const stats::statsManagerUnit_s* unit = entity::avatar_support::PinataAvatarOf(house)->juice.statsUnit;
  const stats::statsCommon_s* stats = unit != nullptr ? unit->common.get() : nullptr;
  // Retail quirk: without stats the original reads +848 of guest address 0; natively there is no interior.
  const uint8_t* interior = stats != nullptr ? stats::statsHouseGetInteriorAid(stats) : nullptr;
  if (interior != nullptr && asset::AidIsSet(interior)) {
    app::appScene_s* scene = house->scene;
    support::supportPinataHouseGetMating()->house = house;
    char aid[128];
    asset::assetDbFindByHash(aid, interior);
    app::appScenePush(scene, aid, kHouseThread, 1, 0, 1, 0);
  }
  Border___MePlayLoadingLoop(&self->border);
}
DETIP_NATIVE(sub_82604788, HouseBorder___MeAppearSweptIn);

// HouseBorder::_MeAppearSweptOut(this): leaving allowed again, and a pending return made.
void HouseBorder___MeAppearSweptOut(uiHouseBorder_s* self) {
  XuiClass_Scene_Pinata__ModifyAbility(&self->border.scene, kAbilityLeave, 1);
  if (self->returnPending != 0) {
    HouseBorder__ReturnToGarden(self);
  }
}
DETIP_NATIVE(sub_82604848, HouseBorder___MeAppearSweptOut);

// HouseBorder::_MeDisappearSweptIn(this): the house scene popped, a refocus asked for when the saving wants one (its
// word at +64 set, the request at +84), and the border's swoop out played.
void HouseBorder___MeDisappearSweptIn(uiHouseBorder_s* self) {
  app::appScenePop(self->border.scene.scene.system->scene, 0);
  scene::scenePinataSavingWorkspace_s* saving = scene::scenePinataSavingGetWorkspace();
  if (saving->autoSaveADone != 0) {
    saving->forceAutoSaveB = 1;
  }
  Border___MePlayDisappearSwoopOut(&self->border);
}
DETIP_NATIVE(sub_82604898, HouseBorder___MeDisappearSweptIn);

// HouseBorder::OnDestroy(this): the border's (a jump to Border::OnDestroy).
void HouseBorder__OnDestroy(uiBorder_s* self) {
  Border__OnDestroy(self);
}
DETIP_NATIVE(sub_82604548, HouseBorder__OnDestroy);

// HouseBorder::_MeLoadingFinished(this): the mate dance's appearance swoop (a jump to Border::_MePlayAppearSwoopOut).
void HouseBorder___MeLoadingFinished(uiBorder_s* self) {
  Border___MePlayAppearSwoopOut(self);
}
DETIP_NATIVE(sub_82604890, HouseBorder___MeLoadingFinished);

}  // namespace detip::native::ui
