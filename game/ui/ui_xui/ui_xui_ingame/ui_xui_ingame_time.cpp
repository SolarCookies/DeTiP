// ui_xui_ingame_time, native: the garden clock scene (Time, scene 136: hour and minute hands from the garden's time of
// day, sliding in and out on two player stats), and the tag editor's random list picks and callbacks the link placed
// before it.

#include <bit>
#include <cstdint>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/garden/garden.h"
#include "game/garden/garden_types.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/player/player.h"
#include "game/player/player_types.h"
#include "game/scene/scene_types.h"
#include "game/support/support_pinata_label.h"
#include "game/support/support_pinata_msg.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_support.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_tageditor.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_time.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_time_pending.h"
#include "ml/ml_fpu.h"
#include "ml/ml_vec_b3.h"

namespace detip::native::ui {

namespace {

namespace fpu = ml::fpu;

// The tag colours' draw: untinted second colour (0x820E8FFC).
constexpr uint32_t kNoTint = 0xFF;

// Time.
constexpr uint32_t kTimeScene = 136;
constexpr uint32_t kStatShowLeft = 9126;   // the clock slides in from the left
constexpr uint32_t kStatShowRight = 9127;  // the clock slides back home

constexpr float kMinutesToHours = std::bit_cast<float>(0x3C888889u);    // 1 / 60, 0x82161294
constexpr float kRadiansPerHour = std::bit_cast<float>(0x3F060A92u);    // pi / 6, 0x821613CC
constexpr float kRadiansPerMinute = std::bit_cast<float>(0x3DD67750u);  // pi / 30, 0x82161D70
constexpr float kSlideSpeed = 500.0f;                                   // 0x82161768
constexpr float kLeftOffset = 475.0f;                                   // 0x82161D6C
constexpr float kDownWide = 300.0f;                                     // 0x821614D4
constexpr float kDownNarrow = 320.0f;                                   // 0x82161650
constexpr float kNearlyEqual = std::bit_cast<float>(0x3C23D70Au);       // 0.01, 0x820E62A4

// A random block of a bar's list: the thread's next seed as a float in [0, 1) times the count (through a double),
// truncated. Returns the item the block holds.
uiTagEditorItem_s* RandomBlock(const ds::dsList2_s* list, uint32_t count) {
  uint32_t* seed = ml::mlRndGetGlobalPtr();
  const uint32_t next = *seed * ml::rnd::kMultiplier + ml::rnd::kIncrement;
  *seed = next;
  const float countF = static_cast<float>(static_cast<int32_t>(count));
  const float unit = std::bit_cast<float>((next & ml::rnd::kMantissa) | ml::rnd::kOneExponent) - 1.0f;
  const int32_t index = fpu::ConvertToInt32TowardZero(static_cast<double>(unit * countF));
  const uint8_t* block = list->base.get() + static_cast<uint32_t>(index) * static_cast<uint32_t>(list->blockSize);
  return reinterpret_cast<const Ptr<uiTagEditorItem_s>*>(block)->get();
}

// The garden of the top most garden scene, null without one.
garden::gardenMain_s* TopGarden() {
  const app::appScene_s* scene = garden::gardenMainGetTopMostGardenScene();
  return scene != nullptr ? scene->game->garden.get() : nullptr;
}

// The player the clock's stats are asked for: in a tutorial or just for fun garden its player when there is one, else
// the local player.
player::playerInst_s* StatPlayer() {
  const player::playerInstWorkspace_s* players = player::playerGetWorkspace();
  if ((players->tutorialFlag != 0 || players->justForFunFlag != 0) && players->tutorialPlayer != nullptr) {
    return players->tutorialPlayer;
  }
  return players->localPlayer;
}

// vtbl_Time: the pinata scene's table with the clock's init and tick.
const uiXuiSceneFuncs_s* TimeVtable() {
  return ClassTable<uiXuiSceneFuncs_s>([](uiXuiSceneFuncs_s& table) {
    table = *XuiClass_Scene_PinataGetFuncs();
    table.onInit = +[](uiXuiScene_s* scene, void*) { return Time__OnInit(SceneAs<uiTime_s>(scene)); };
    table.onTick = +[](uiXuiScene_s* scene, float seconds) { Time__OnTick(SceneAs<uiTime_s>(scene), seconds); };
  });
}

}  // namespace

// TagEditorList::PickRandomUsable(list): random items drawn until one says it can be selected (its table's slot 8).
// Returns that item.
uiTagEditorItem_s* TagEditorList__PickRandomUsable(const ds::dsList2_s* list) {
  const uint32_t count = list->listSize;
  uiTagEditorItem_s* item = nullptr;
  for (;;) {
    if (item != nullptr && item->vtable->isUsable(item) != 0) {
      return item;
    }
    item = RandomBlock(list, count);
  }
}
DETIP_NATIVE(sub_82643820, TagEditorList__PickRandomUsable);

// TagEditorList::OnAssetLoaded(self, aid, data): a texture list's asynchronous open done. The texture is kept (one more
// open texture) while it is wanted, else closed again; no longer loading, one load fewer under way.
void TagEditorList__OnAssetLoaded(void* self, [[maybe_unused]] const uint8_t* aid, void* data) {
  auto* list = static_cast<uiTagEditorTextureList_s*>(self);
  if (list->wanted != 0) {
    list->texture = static_cast<db::dbTexture_s*>(data);
    *TagEditorOpenTextureCount() += 1;
  } else {
    asset::assetManCloseUnitX(asset::meFindUnitByData(data));
  }
  list->loading = 0;
  *TagEditorAsyncLoadCount() -= 1;
}
DETIP_NATIVE(sub_82643900, TagEditorList__OnAssetLoaded);

// TagEditorList::DrawLabel(self, rect, label, workspace, alpha): a tag colour drawn: the workspace's spare texture
// (+16) over the rect, tinted with the colour.
void TagEditorList__DrawLabel(uiTagEditorItem_s* self, const support::supportPinataLabelRect_s* rect, [[maybe_unused]] support::supportPinataLabel_s* label, support::supportPinataLabelWorkspace_s* workspace, float alpha) {
  const auto* colour = reinterpret_cast<const uiTagEditorTagColour_s*>(self);
  support::supportPinataLabelDrawTexture(static_cast<db::dbTexture_s*>(workspace->spare.get()), rect, 1, colour->colour, kNoTint, alpha);
}
DETIP_NATIVE(sub_82643970, TagEditorList__DrawLabel);

// TagEditorList::PickRandom(list): a random item of the list.
uiTagEditorItem_s* TagEditorList__PickRandom(const ds::dsList2_s* list) {
  return RandomBlock(list, list->listSize);
}
DETIP_NATIVE(sub_82643990, TagEditorList__PickRandom);

// Time::CreateInstance(handle, out): a new clock scene (scene 136) without its elements yet. kXuiOk, or
// kXuiOutOfMemory.
int32_t Time__CreateInstance(uiXuiHandle object, void** out) {
  return CreateSceneInstance<uiTime_s>(object, out, kTimeScene, TimeVtable(), [](uiTime_s* time) {
    time->hourHand = 0;
    time->minuteHand = 0;
    time->countdown = 0;
    time->face = 0;
  });
}
DETIP_NATIVE(sub_82643A48, Time__CreateInstance);

// Time::OnInit(this): the hands, countdown and face found, the home position kept, both slide stats cleared, the hands
// running and the scene kept from the focus. Returns 1.
uint32_t Time__OnInit(uiTime_s* self) {
  const uiXuiHandle handle = self->scene.scene.handle;
  uiXuiElementGetChildById(handle, u"hour_hand", &self->hourHand);
  uiXuiElementGetChildById(handle, u"minute_hand", &self->minuteHand);
  uiXuiElementGetChildById(handle, u"countdown", &self->countdown);
  uiXuiElementGetChildById(handle, u"face", &self->face);
  uiXuiElementGetPosition(handle, &self->home);
  support::supportPinataMsg_Send_SetClearPlayerStat(kStatShowLeft, 0);
  support::supportPinataMsg_Send_SetClearPlayerStat(kStatShowRight, 0);
  self->frozen = 0;
  self->scene.scene.takesFocus = 0;
  return 1;
}
DETIP_NATIVE(sub_82643AD0, Time__OnInit);

// Time::OnTick(this, seconds): the hands set from the garden's time of day (1:01 without a garden): the hour hand at
// (hours + minutes / 60) * pi / 6 on a 12 hour face, the minute hand at minutes * pi / 30; then the clock slides.
void Time__OnTick(uiTime_s* self, float seconds) {
  if (self->frozen != 0) {
    return;
  }
  int32_t minutes = 1;
  int32_t hours = 1;
  const app::appScene_s* scene = garden::gardenMainGetTopMostGardenScene();
  if (scene != nullptr && scene->game->garden != nullptr) {
    const garden::gardenMain_s* world = TopGarden();
    const int32_t dayTime = fpu::ConvertToInt32TowardZero(static_cast<double>(pinata::pinataClockStateGetSecondsOfDay(world->time)));
    const int32_t rest = dayTime - (dayTime / 3600) * 3600;
    minutes = rest / 60;
    hours = (dayTime - rest) / 3600;
    if (hours >= 12) {
      hours -= 12;
    }
  }
  const float minutesF = static_cast<float>(minutes);
  const float hoursF = static_cast<float>(hours);
  ml::mlQuat rotation;
  const float hourAngle = (hoursF + minutesF * kMinutesToHours) * kRadiansPerHour;
  d3dx::D3DXQuaternionRotationYawPitchRoll(&rotation, 0.0f, 0.0f, hourAngle);
  uiXuiElementSetRotation(self->hourHand, &rotation);
  const float minuteAngle = minutesF * kRadiansPerMinute;
  d3dx::D3DXQuaternionRotationYawPitchRoll(&rotation, 0.0f, 0.0f, minuteAngle);
  uiXuiElementSetRotation(self->minuteHand, &rotation);
  Time__MeUpdatePosition(self, seconds);
}
DETIP_NATIVE(sub_82643C20, Time__OnTick);

// Time::_MeUpdatePosition(this, seconds): the clock moved towards its slide target (500 a second): left of home and down
// (300 on a wide screen, else 320) while the show left stat is set, home while the show right stat is; the stat cleared
// once it arrives.
void Time__MeUpdatePosition(uiTime_s* self, float seconds) {
  ml::mlVec target{0.0f, 0.0f, 0.0f};
  ml::mlVec position;
  uint32_t stat = 0;
  if (support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatShowLeft, StatPlayer()) != 0) {
    stat = kStatShowLeft;
    target.x = self->home.x - kLeftOffset;
    const float down = video::videoMainIsWideScreen() != 0 ? kDownWide : kDownNarrow;
    target.y = self->home.y + down;
  } else {
    if (support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatShowRight, StatPlayer()) == 0) {
      return;
    }
    stat = kStatShowRight;
    target.x = self->home.x;
    target.y = self->home.y;
  }
  const uiXuiHandle handle = self->scene.scene.handle;
  uiXuiElementGetPosition(handle, &position);
  ml::mlVecMoveTowards(&position, &target, kSlideSpeed, seconds);
  uiXuiElementSetPosition(handle, &position);
  if (ml::mlVecIsNearlyEqual(&position, &target, kNearlyEqual)) {
    support::supportPinataMsg_Send_SetClearPlayerStat(stat, 0);
  }
}
DETIP_NATIVE(sub_82643DB0, Time__MeUpdatePosition);

}  // namespace detip::native::ui
