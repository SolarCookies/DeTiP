// ui_xui_ingame_experiencebar, native: the player's experience bar (twelve wedges filling as points come in, a bead per
// level gained), and the guide text and harvest menu scenes that are its link neighbours.

#include <cstring>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/asset/asset_misc_types.h"
#include "game/cheats/cheats_ui.h"
#include "game/cursor/cursor_marker_types.h"
#include "game/cursor/cursor_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_cursor/entity_avatar_pinata_cursor.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_cursor/entity_avatar_pinata_cursor_types.h"
#include "game/garden/garden.h"
#include "game/garden/garden_types.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/player/player.h"
#include "game/player/player_types.h"
#include "game/scene/scene_access.h"
#include "game/scene/scene_pinata.h"
#include "game/scene/scene_sfx.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_types.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_experiencebar.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_experiencebar_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal_alerts_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal_alerts_support.h"
#include "math/math_trig.h"

namespace detip::native::ui {

namespace {

constexpr const char16_t* kEmptyText = u"";  // 0x82119F44

HarvestMenu_s* g_openHarvestMenu = nullptr;  // 0x83DC35F0

// ---------------------------------------------------------------------------------------------------------------------
// ExperienceBar
// ---------------------------------------------------------------------------------------------------------------------

constexpr int32_t kSceneExperienceBar = 126;
constexpr uint32_t kNoHandle = 0xFFFFFFFFu;
constexpr uint32_t kStatLevel = 9343;
constexpr uint32_t kCoupleLevel = 9999;    // the just for fun player's level
constexpr uint32_t kCoupleCategory = 9;    // and its level category, the top one
constexpr int32_t kBeadNoState = 3;        // a bead with no state waiting
constexpr int32_t kWedgeNoState = 5;       // a wedge with no substate waiting

constexpr uint32_t kMsgGameEvent = 482;
constexpr uint32_t kMsgResetPoints = 340;
constexpr uint32_t kGameEventPoints = 13;

constexpr const char16_t* kNameEmptyEnd = u"EmptyEnd";   // 0x8214AB9C
constexpr const char16_t* kNameFillEnd = u"FillEnd";     // 0x8214AB8C
constexpr const char16_t* kNamePopEnd = u"PopEnd";       // 0x8214AB44
constexpr const char16_t* kNameAppearEnd = u"AppearEnd"; // 0x8214AB30
constexpr const char* kFlashAllCue = "XACT_CUE_MENUTOOLS_SELECTITEM1";  // 0x82152D34
constexpr const char* kAidPlayerParams = "playerparams";               // 0x8213BD44

constexpr float kSegmentAngle = 0.52359879f;   // 0x821613CC, pi / 6 (0x3F060A92)
constexpr float kBeadSpin = 0.39269909f;       // 0x82161504, pi / 8 (0x3EC90FDB)
constexpr float kBeadRotOffset = 0.8f;         // 0x8204CCD0

// The player params' wedges a level takes: an aid text at +384 (a raw record of the player params asset, filled by its
// native loader), whose asset is the word.

// Every game class's element class is looked up once by name (the original's class statics); natively each getter
// looks its class up itself, so the lookups are made and the answers dropped.
void EnsureElementClasses(const char16_t* name) {
  uiXuiFindClass(name);
  uiXuiFindClass(u"XuiControl");  // 0x82127E90
}

// The instance of a handle's element.
template <typename T>
T* InstanceOf(uiXuiHandle handle) {
  void* object = nullptr;
  uiXuiObjectFromHandle(handle, &object);
  return static_cast<T*>(object);
}

// Whether the player is the just for fun player of a couch game (the players' +52 flag set and the tutorial player).
bool IsCouplePlayer(const player::playerInst_s* player) {
  const player::playerInstWorkspace_s* players = player::playerGetWorkspace();
  return players->justForFunFlag != 0 && players->tutorialPlayer.get() == player;
}

// The level of a player as the bar counts it.
uint32_t PlayerLevel(const player::playerInst_s* player) {
  return IsCouplePlayer(player) ? kCoupleLevel : player->level;
}

// The beads the next level brings: what is left of its points after one, in wedges' worth of beads, 0 when negative.
// The original traps (twllei) on a zero divisor; natively the bar gets no beads then.
uint32_t BeadsForPoints(uint32_t points) {
  const uint32_t perLevel = *uiGetExperienceBarWedgesPerLevel();
  if (perLevel == 0) {
    return 0;
  }
  const uint32_t pointsPerBead = 12u / perLevel;
  if (pointsPerBead == 0) {
    return 0;
  }
  const uint32_t beads = points / pointsPerBead;
  return static_cast<int32_t>(beads) >= 0 ? beads : 0u;
}

// A timeline range played to its end at once (XuiControlPlayVisualRangeEx from and to the same frame).
void ShowFrame(uiXuiHandle element, const char16_t* frame) {
  uiXuiControlPlayVisualRange(element, frame, nullptr, frame);
}

// A bead placed on the bar at an angle: its angle, the bar's bead rotation, outer radius and centre given, then its
// position worked out.
void PlaceBead(ExperienceBar_s* self, ExperienceBarBead_s* bead, float angle) {
  bead->angle = angle;
  bead->turn = self->beadRot;
  bead->radius = self->outerRadius;
  bead->centre = self->centre;
  ExperienceBarBead__SetPos(bead);
}

// A bead set to appear (1), telling the bar when it has.
void StartBeadAppearing(ExperienceBar_s* self, ExperienceBarBead_s* bead) {
  bead->appearedUser = self;
  bead->appeared = meBeadAppearedCallback;
  ExperienceBarBead___MeSetSubstate(bead, 1);
}

// A wedge given the filled callback and a substate (1 fill, 3 empty).
void SetWedgeFilling(ExperienceBar_s* self, ExperienceBarWedge_s* wedge, uint32_t substate) {
  wedge->filledUser = self;
  wedge->filled = meWedgeFilledCallback;
  ExperienceBarWedge___MeSetSubstate(wedge, substate);
}

// A wedge set flashing (4), the first one of a run telling the bar when it is done.
void SetWedgeFlashing(ExperienceBar_s* self, ExperienceBarWedge_s* wedge, bool first) {
  if (first) {
    wedge->flashedUser = self;
    wedge->flashed = meWedgeFlashedCallback;
  } else {
    wedge->flashed = nullptr;
    wedge->flashedUser = nullptr;
  }
  ExperienceBarWedge___MeSetSubstate(wedge, 4);
}

// Every count of the bar cleared (the order of OnInit and _MeReset).
void ClearCounts(ExperienceBar_s* self) {
  self->currentWedge = 0;
  self->pendingWedgeFill = 0;
  self->pendingWedgeEmpty = 0;
  self->substate = 0;
  self->wedgeFlashCount = 0;
  self->beadCount = 0;
  self->flashingBeforeEmpty = 0;
  self->filledWedgeCount = 0;
  self->pendingBeadCount = 0;
  self->expectedNextLevel = 0;
}

// The player levelled up (substate 5 with no bead to pop): the level raised and sent, the level stat set and the beads
// of the next level made pending.
void LevelUp(ExperienceBar_s* self) {
  player::playerInst_s* player = player::playerInstGetCurrentPlayer();
  if (player == nullptr) {
    return;
  }
  const bool couple = IsCouplePlayer(player);
  const uint32_t oldLevel = couple ? kCoupleLevel : player->level;
  const uint32_t oldCategory = couple ? kCoupleCategory : player->category;
  const uint32_t level = oldLevel + 1;
  player::playerLevelSet(player, static_cast<int32_t>(level));
  self->expectedNextLevel = level + 1;
  const uint32_t newCategory = IsCouplePlayer(player) ? kCoupleCategory : player->category;
  const uint32_t pointsThis = player::playerLevelGetPointsForLevel(static_cast<int32_t>(level));
  const uint32_t pointsNext = player::playerLevelGetPointsForLevel(static_cast<int32_t>(level + 1));
  self->levelChangeHandle = game::gameEventSendPlayerLevelChange(level, player, newCategory != oldCategory ? 1u : 0u, 1);
  support::supportPinataMsg_Send_CheekilySetPlayerStat(kStatLevel, level);
  if (static_cast<int32_t>(pointsNext) > 0) {
    self->pendingBeadCount = BeadsForPoints(pointsNext - pointsThis - 1u);
  }
}

// The category of a level from the points table: the row of the level, or the top category past the table.
uint32_t LevelCategory(uint32_t level) {
  return static_cast<int32_t>(level) < player::kPlayerTableLevels ? (*player::playerLevelGetPointsTable())->levels[level].category : kCoupleCategory;
}

// ---------------------------------------------------------------------------------------------------------------------
// GuideText
// ---------------------------------------------------------------------------------------------------------------------

constexpr int32_t kSceneGuideText = 7;
constexpr const char* kTagGuide = "guide";                                 // 0x82152E08
constexpr const char* kAidUiParams = "aid_misc_pinata_ui_params_cached_";  // 0x8214BC90

// ---------------------------------------------------------------------------------------------------------------------
// HarvestMenu
// ---------------------------------------------------------------------------------------------------------------------

constexpr int32_t kSceneHarvestMenu = 84;
constexpr uint32_t kOpenCountHarvestMenu = 116;
constexpr uint32_t kCountCursorFxStopped = 136;
constexpr uint32_t kCountEveryScene = 244;
constexpr int32_t kToolEffectPage = 7;      // the cursor tool that shows the garden's effect page
constexpr uint32_t kAbilityAccept = 80;
constexpr uint32_t kAbilityHideClass = 81;
constexpr uint32_t kMsgAction = 295;
constexpr uint32_t kMsgProposeAlertsBarSwitch = 660;

// The tag classes of the garden's synced global effects (g_gardenGlobalEffects_syncedTypes, 0x820E6514).
constexpr int32_t kSyncedTypes[garden::kSyncedEffectCount] = {17, 16, 25, 28, 36};

// The garden of the top most garden scene, null without one.
garden::gardenMain_s* TopGarden() {
  app::appScene_s* scene = garden::gardenMainGetTopMostGardenScene();
  return scene != nullptr ? app::appSceneGetGarden(scene) : nullptr;
}

// The first ui game cursor of the top garden's own scene, null along any missing step (the original reads its target
// through a null garden as well).
cursor::cursorInst_s* TopGardenCursor() {
  garden::gardenMain_s* garden = TopGarden();
  if (garden == nullptr || garden->scene == nullptr) {
    return nullptr;
  }
  scene::scenePinata_s* pinata = app::appSceneGetPinata(garden->scene);
  return pinata != nullptr ? scene::scenePinataGetUiGameCursor(pinata, 0) : nullptr;
}

// Whether the marker's cursor has the garden's effect page up (its tool of type 7).
bool EffectPageUp(const cursor::cursorMarker_s* marker) {
  const cursor::cursorTool_s* tool = cursor::cursorMarkerGetCursor(marker)->tool;
  return tool != nullptr && tool->type == kToolEffectPage;
}

}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// ExperienceBar
// ---------------------------------------------------------------------------------------------------------------------

// ExperienceBar's vtable (vtbl_ExperienceBar 0x82152D58): XuiClass_Scene_Pinata's with its init, tick and game message
// handler.
const uiXuiSceneFuncs_s* ExperienceBarGetFuncs() {
  static const uiXuiSceneFuncs_s* const table = [] {
    uiXuiSceneFuncs_s* funcs = NewSceneFuncs<uiXuiSceneFuncs_s>();
    funcs->onInit = +[](uiXuiScene_s* scene, [[maybe_unused]] void* init) { return ExperienceBar__OnInit(reinterpret_cast<ExperienceBar_s*>(scene)); };
    funcs->onTick = +[](uiXuiScene_s* scene, float seconds) { ExperienceBar__OnTick(reinterpret_cast<ExperienceBar_s*>(scene), seconds); };
    funcs->gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { ExperienceBar__GameMessageHandler(reinterpret_cast<ExperienceBar_s*>(scene), msg); };
    return funcs;
  }();
  return table;
}

// The html control told of message 2035 (name proposed), with the block BuildMessage2035 makes. The original loads 5, 2
// and 10 into f1 to f3 for the builder, which never reads them.
int32_t ExperienceBar__SendMessage2035(uiXuiHandle control) {
  uiXuiMessage_s msg = {};
  ExperienceBarMessage2035_s data = {};
  ExperienceBar__BuildMessage2035(&msg, &data);
  return uiXuiSendMessage(control, &msg);
}
DETIP_NATIVE(sub_826010A0, ExperienceBar__SendMessage2035);

// The 2035 message built (name proposed): message 2035 with its 24 byte block: 0, 1, then 5, 2 and 10 as floats.
void ExperienceBar__BuildMessage2035(uiXuiMessage_s* msg, ExperienceBarMessage2035_s* data) {
  EndCredits__MeInitMessage2035(msg);
  EndCredits__MeAttachMessageData(msg, data);
  data->d = 2.0f;  // 0x820E6F80
  data->a = 0;
  data->b = 1;
  data->c = 5.0f;   // 0x820E6E90
  data->e = 10.0f;  // 0x8210A9F4
}
DETIP_NATIVE(sub_82601108, ExperienceBar__BuildMessage2035);

// ExperienceBar::CreateInstance(hObj, out): a new experience bar (scene 126). S_OK, or E_OUTOFMEMORY.
int32_t ExperienceBar__CreateInstance(uiXuiHandle object, void** out) {
  ExperienceBar_s* bar = NewSceneInstance<ExperienceBar_s>(out);
  if (bar == nullptr) {
    return kXuiOutOfMemory;
  }
  XuiClass_Scene_Pinata__XuiClass_Scene_Pinata(&bar->base, kSceneExperienceBar);
  bar->base.scene.vtable = ExperienceBarGetFuncs();
  return BindSceneInstance(&bar->base, object, out);
}
DETIP_NATIVE(sub_82601180, ExperienceBar__CreateInstance);

// ExperienceBar::OnInit(this): the bar's geometry taken from its inside and outside markers (their heights the radii),
// the twelve wedges placed and turned round the centre, the twelve beads placed on the outer circle. Returns 1.
uint32_t ExperienceBar__OnInit(ExperienceBar_s* self) {
  const uiXuiHandle handle = self->base.scene.handle;
  uiXuiHandle inside = 0;
  uiXuiHandle outside = 0;
  ClearCounts(self);
  self->levelChangeHandle = kNoHandle;
  uiXuiHandle child = 0;
  uiXuiElementGetChildById(handle, u"barMarkerInside", &inside);    // 0x82152CC0
  uiXuiElementGetChildById(handle, u"barMarkerOutside", &outside);  // 0x82152CE0
  uiXuiElementGetBounds(inside, &self->innerRadius, &self->innerRadius);
  self->innerRadius *= 0.5f;
  uiXuiElementGetPosition(inside, &self->centre);
  {
    const float inner = self->innerRadius;
    const float y = self->centre.y;
    self->centre.x += inner;
    self->centre.y = inner + y;
  }
  uiXuiElementGetBounds(outside, &self->outerRadius, &self->outerRadius);
  const float outer = self->outerRadius * 0.5f;
  const float inner = self->innerRadius;
  self->outerRadius = outer;
  ml::mlVec position{self->centre.x, self->centre.y - outer, 0.0f};
  float angle = 0.0f;
  self->barWidth = outer - inner;
  const float arc = outer * kSegmentAngle;
  uiXuiElementGetChildById(handle, u"wedges", &child);  // 0x82152D04
  const uiXuiHandle wedges = child;
  char16_t* name = uiTextBuffer();
  for (uint32_t i = 0; i < kExperienceBarSegments; ++i) {
    child = 0;
    gl::glStringUnicodePrintf(name, kUiTextBufferSize, u"wedge%u", i + 1);  // 0x82152D14
    uiXuiElementGetChildById(wedges, name, &child);
    EnsureElementClasses(u"ExperienceBarWedge");  // 0x8214BB60
    ExperienceBarWedge_s* wedge = InstanceOf<ExperienceBarWedge_s>(child);
    self->wedges[i] = wedge;
    uiXuiControlAttachVisual(wedge->impl.handle);
    uiXuiElementSetBounds(wedge->impl.handle, arc, self->barWidth);
    uiXuiElementSetPosition(wedge->impl.handle, &position);
    ml::mlQuat rotation;
    d3dx::D3DXQuaternionRotationYawPitchRoll(&rotation, 0.0f, 0.0f, angle);
    // Inlined XuiElementSetRotation: the original writes the element object's rotation (+72) and marks it changed
    // (+240 bit 2) once the XuiElement class has been looked up (0x83E9D28C).
    uiXuiElementSetRotation(wedge->impl.handle, &rotation);
    angle += kSegmentAngle;
    const float sine = math::mathSin(angle);
    const float cosine = math::mathCos(angle);
    const float radius = self->outerRadius;
    position.x = self->centre.x + radius * sine;
    position.y = self->centre.y - radius * cosine;
  }
  float beadAngle = -math::mathATan2(self->barWidth * 0.5f, self->outerRadius);
  self->beadRot = beadAngle - kBeadRotOffset;
  for (uint32_t i = 0; i < kExperienceBarSegments; ++i) {
    child = 0;
    gl::glStringUnicodePrintf(name, kUiTextBufferSize, u"bead%u", i + 1);  // 0x82152D24
    uiXuiElementGetChildById(handle, name, &child);
    EnsureElementClasses(u"ExperienceBarBead");  // 0x8214BB3C, its lookup inlined under the class map's lock
    ExperienceBarBead_s* bead = InstanceOf<ExperienceBarBead_s>(child);
    self->beads[i] = bead;
    uiXuiControlAttachVisual(bead->impl.handle);
    const float width = self->barWidth;
    uiXuiElementSetBounds(bead->impl.handle, width, width);
    PlaceBead(self, bead, beadAngle);
    self->thetas[i] = beadAngle;
    beadAngle -= kSegmentAngle;
  }
  self->base.scene.takesFocus = 0;
  return 1;
}
DETIP_NATIVE(sub_826011F8, ExperienceBar__OnInit);

// ExperienceBar::_MeReset(this): every count cleared, every wedge emptied (no substate waiting) and every bead popped
// (no state waiting), their visuals played to their end.
void ExperienceBar___MeReset(ExperienceBar_s* self) {
  self->levelChangeHandle = kNoHandle;
  ClearCounts(self);
  for (Ptr<ExperienceBarWedge_s>& wedge : self->wedges) {
    wedge->state = 0;
    wedge->filled = nullptr;
    wedge->filledUser = nullptr;
    wedge->flashed = nullptr;
    wedge->flashedUser = nullptr;
    wedge->wantedSubstate = kWedgeNoState;
    ShowFrame(wedge->impl.handle, kNameEmptyEnd);
  }
  for (Ptr<ExperienceBarBead_s>& bead : self->beads) {
    bead->targetAngle = 0.0f;
    bead->state = 0;
    bead->appeared = nullptr;
    bead->appearedUser = nullptr;
    bead->popped = nullptr;
    bead->poppedUser = nullptr;
    bead->spinning = 0;
    bead->pendingState = kBeadNoState;
    ShowFrame(bead->impl.handle, kNamePopEnd);
  }
}
DETIP_NATIVE(sub_82601648, ExperienceBar___MeReset);

// ExperienceBar::_MeSetSubstate(this, substate): the old substate's leftovers settled, then the new one started: 1 fills
// the current wedge, 2 empties from the first, 3 flashes the wedges just filled, 4 flashes them all with a sound, 5
// levels the player up (a bead pops first while there are beads), 6 brings the first bead in.
void ExperienceBar___MeSetSubstate(ExperienceBar_s* self, int32_t substate) {
  switch (self->substate) {
    case 2:
      self->flashingBeforeEmpty = 0;
      break;
    case 4:
      self->flashingBeforeEmpty = 1;
      break;
    case 5:
      self->pendingWedgeEmpty = kExperienceBarSegments;
      break;
    case 6:
      self->currentBead = 0;
      break;
    default:
      break;
  }
  self->substate = substate;
  switch (substate) {
    case 1:
      SetWedgeFilling(self, self->wedges[self->currentWedge], 1);
      return;
    case 2:
      self->currentWedge = 0;
      SetWedgeFilling(self, self->wedges[0], 3);
      return;
    case 3:
      for (uint32_t i = 0; i < self->wedgeFlashCount; ++i) {
        const int32_t index = static_cast<int32_t>(self->currentWedge - i - 1u);
        if (index < 0) {
          break;
        }
        SetWedgeFlashing(self, self->wedges[index], i == 0);
      }
      self->wedgeFlashCount = 0;
      return;
    case 4: {
      char cue[128] = {};
      std::memcpy(cue, kFlashAllCue, std::strlen(kFlashAllCue) + 1);
      for (uint32_t i = 0; i < kExperienceBarSegments; ++i) {
        SetWedgeFlashing(self, self->wedges[i], i == 0);
      }
      self->wedgeFlashCount = 0;
      self->flashingBeforeEmpty = 0;
      app::appScene_s* sound = uiXuiSystemGetSceneWorkspace(self->base.scene.system, 0);
      const uint32_t token = audio::audioCueIdGetToken(cue);
      scene::sceneSfxOneShotHash(sound, &token, nullptr, nullptr, 1.0f);
      return;
    }
    case 5: {
      if (self->beadCount != 0) {
        ExperienceBarBead_s* bead = self->beads[self->currentBead];
        bead->popped = meBeadPoppedCallback;
        bead->poppedUser = self;
        ExperienceBarBead___MeSetSubstate(bead, 2);
        bead->targetAngle = bead->angle;
        bead->spinning = 0;
        return;
      }
      LevelUp(self);
      ExperienceBar___MeSetSubstate(self, 0);
      return;
    }
    case 6: {
      self->currentBead = 0;
      ExperienceBarBead_s* bead = self->beads[0];
      PlaceBead(self, bead, self->thetas[0]);
      StartBeadAppearing(self, bead);
      return;
    }
    default:
      return;
  }
}
DETIP_NATIVE(sub_82601758, ExperienceBar___MeSetSubstate);

// ExperienceBar::NotifyBeadAppeared(this): one more bead shown; while beads are pending the next one comes in, else the
// bar rests.
void ExperienceBar__NotifyBeadAppeared(ExperienceBar_s* self) {
  const uint32_t next = (self->currentBead + 1u) % kExperienceBarSegments;
  const uint32_t pending = self->pendingBeadCount - 1u;
  ++self->beadCount;
  self->pendingBeadCount = pending;
  self->currentBead = next;
  if (pending == 0 || next == 0) {
    ExperienceBar___MeSetSubstate(self, 0);
    return;
  }
  ExperienceBarBead_s* bead = self->beads[next];
  PlaceBead(self, bead, self->thetas[next]);
  StartBeadAppearing(self, bead);
}
DETIP_NATIVE(sub_82601B98, ExperienceBar__NotifyBeadAppeared);

// ExperienceBar::GameMessageHandler(this, msg): a points event (482 of type 13) updates the bar; 340 resets it to the
// player's points and, on a host, tells every level the player is past since the level stat and sets the stat.
void ExperienceBar__GameMessageHandler(ExperienceBar_s* self, obj::objMsg_s* msg) {
  if (msg->id == kMsgGameEvent) {
    const support::supportPinataGameEvent_s* event = reinterpret_cast<support::supportPinataMsgGameEvent_s*>(msg)->event;
    if (event->type == kGameEventPoints) {
      ExperienceBar___MeUpdatePoints(self, event->alert[0], event->alert[1]);
    }
    return;
  }
  if (msg->id != kMsgResetPoints) {
    return;
  }
  player::playerInst_s* player = player::playerInstGetCurrentPlayer();
  if (player == nullptr) {
    return;
  }
  ExperienceBar___MeUpdatePoints(self, player->pointsValid != 0 ? player->points : 0u, 1);
  if (live::liveSessionInstIsClient(0) != 0) {
    return;
  }
  uint32_t maxLevel = kCoupleLevel;
  bool tell = true;
  if (!IsCouplePlayer(player)) {
    maxLevel = player->level;
    tell = maxLevel > 1;
  }
  if (tell) {
    uint32_t level = support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatLevel, player::playerInstGetCurrentPlayer()) + 1u;
    while (level <= maxLevel) {
      const uint32_t before = LevelCategory(level - 1u);
      const uint32_t after = LevelCategory(level);
      game::gameEventSendPlayerLevelChange(level, player, after != before ? 1u : 0u, 1);
      ++level;
    }
  }
  support::supportPinataMsg_Send_CheekilySetPlayerStat(kStatLevel, maxLevel);
}
DETIP_NATIVE(sub_82601C90, ExperienceBar__GameMessageHandler);

// ExperienceBar::OnTick(this, seconds): the wedges tick; beads take their waiting states once the game runs and the
// front buffer is free, and spin into place; a resting bar starts what is waiting (flash all, fill, empty, flash,
// beads).
void ExperienceBar__OnTick(ExperienceBar_s* self, float seconds) {
  for (Ptr<ExperienceBarWedge_s>& wedge : self->wedges) {
    ExperienceBarWedge__OnTick(wedge, seconds);
  }
  for (Ptr<ExperienceBarBead_s>& bead : self->beads) {
    const int32_t pending = bead->pendingState;
    if (pending != kBeadNoState) {
      if (app::appMainGetPauseMode() != 2 && render::renderGetFrontBufferBusy() <= 0) {
        ExperienceBarBead___MeSetSubstate(bead, static_cast<uint32_t>(pending));
        bead->pendingState = kBeadNoState;
      }
      continue;
    }
    if (bead->spinning == 0 || app::appMainGetPauseMode() == 2) {
      continue;
    }
    const float angle = bead->angle + seconds * kBeadSpin;
    const float target = bead->targetAngle;
    bead->angle = angle;
    if (!(angle < target)) {
      bead->angle = target;
      bead->spinning = 0;
    }
    ExperienceBarBead__SetPos(bead);
  }
  if (self->substate != 0) {
    return;
  }
  int32_t next = 0;
  if (self->currentWedge == kExperienceBarSegments && self->flashingBeforeEmpty == 0) {
    next = 4;
  } else if (self->pendingWedgeFill != 0 && self->flashingBeforeEmpty == 0) {
    next = self->pendingBeadCount != 0 ? 6 : 1;
  } else if (self->pendingWedgeEmpty != 0) {
    next = 2;
  } else if (self->wedgeFlashCount != 0) {
    next = 3;
  } else if (self->pendingBeadCount != 0) {
    next = 6;
  } else {
    return;
  }
  ExperienceBar___MeSetSubstate(self, next);
}
DETIP_NATIVE(sub_82601E38, ExperienceBar__OnTick);

// ExperienceBar::_MeUpdatePoints(this, points, reset): reset, the bar is rebuilt for the player's points (level set,
// beads of the level's progress shown, wedges filled to the points' remainder); else new points add pending fills and
// flashes.
void ExperienceBar___MeUpdatePoints(ExperienceBar_s* self, uint32_t points, uint32_t reset) {
  if (cheats::cheatsQuietLevelUp(points, reset)) {  // native only: the cheat Quiet Level Up sets the bar at once (game/cheats)
    ExperienceBar___MeUpdatePoints(self, points, 1);
    cheats::cheatsQuietLevelUpTell();
    return;
  }
  const uint32_t perLevel = *uiGetExperienceBarWedgesPerLevel();
  if (reset == 0) {
    if (points == 0) {
      return;
    }
    const uint32_t filled = self->filledWedgeCount;
    const int32_t added = static_cast<int32_t>(perLevel * points - filled);
    if (added <= 0) {
      return;
    }
    self->filledWedgeCount = filled + static_cast<uint32_t>(added);
    self->pendingWedgeFill += static_cast<uint32_t>(added);
    self->wedgeFlashCount += static_cast<uint32_t>(added);
    return;
  }
  ExperienceBar___MeReset(self);
  player::playerInst_s* player = player::playerInstGetCurrentPlayer();
  player::playerLevelSetFromPoints(player, points);
  const uint32_t level = PlayerLevel(player);
  self->expectedNextLevel = level + 1;
  uint32_t beads = 0;
  if (static_cast<int32_t>(player::playerLevelGetPointsForLevel(static_cast<int32_t>(level))) >= 0) {
    const uint32_t pointsNext = player::playerLevelGetPointsForLevel(static_cast<int32_t>(level + 1));
    if (static_cast<int32_t>(pointsNext) > 0) {
      self->filledWedgeCount = *uiGetExperienceBarWedgesPerLevel() * points;
      beads = BeadsForPoints(pointsNext - points - 1u);
    }
  }
  self->beadCount = 0;
  for (uint32_t i = 0; i < kExperienceBarSegments; ++i) {
    const uiXuiHandle bead = self->beads[i]->impl.handle;
    if (i < beads) {
      ShowFrame(bead, kNameAppearEnd);
      ++self->beadCount;
    } else {
      ShowFrame(bead, kNamePopEnd);
    }
  }
  const uint32_t filled = self->filledWedgeCount % kExperienceBarSegments;
  self->currentBead = 0;
  for (uint32_t i = 0; i < kExperienceBarSegments; ++i) {
    ShowFrame(self->wedges[i]->impl.handle, i < filled ? kNameFillEnd : kNameEmptyEnd);
  }
  self->currentWedge = filled;
  self->pendingWedgeFill = 0;
  self->pendingWedgeEmpty = 0;
}
DETIP_NATIVE(sub_82601FF0, ExperienceBar___MeUpdatePoints);

// meWedgeFilledCallback(bar, filled): a wedge done filling (or emptying): the next one goes on until the pending fills
// (empties) run out or the bar is full (empty), then the bar rests. The original returns what its last call leaves in
// r3, which no caller reads.
void meWedgeFilledCallback(void* bar, uint32_t filled) {
  ExperienceBar_s* self = static_cast<ExperienceBar_s*>(bar);
  if (filled != 0) {
    const uint32_t pending = self->pendingWedgeFill - 1u;
    self->pendingWedgeFill = pending;
    const uint32_t current = self->currentWedge + 1u;
    self->currentWedge = current;
    if (pending == 0 || current == kExperienceBarSegments) {
      ExperienceBar___MeSetSubstate(self, 0);
      return;
    }
    SetWedgeFilling(self, self->wedges[current], 1);
    return;
  }
  const uint32_t pending = self->pendingWedgeEmpty - 1u;
  self->pendingWedgeEmpty = pending;
  const uint32_t current = (self->currentWedge + 1u) % kExperienceBarSegments;
  self->currentWedge = current;
  if (pending == 0 || current == 0) {
    ExperienceBar___MeSetSubstate(self, 0);
    return;
  }
  SetWedgeFilling(self, self->wedges[current], 3);
}
DETIP_NATIVE(sub_82602230, meWedgeFilledCallback);

// meWedgeFlashedCallback(bar): the flashing done: a flash run rests the bar, a full bar's flash levels it up.
void meWedgeFlashedCallback(void* bar) {
  ExperienceBar_s* self = static_cast<ExperienceBar_s*>(bar);
  if (self->substate == 3) {
    ExperienceBar___MeSetSubstate(self, 0);
  } else if (self->substate == 4) {
    ExperienceBar___MeSetSubstate(self, 5);
  }
}
DETIP_NATIVE(sub_82602300, meWedgeFlashedCallback);

// meBeadPoppedCallback(bar): a bead gone: the bar rests and the remaining beads move up one place, spinning to their
// new angles. The beads after the current one are taken without wrapping round, as in the original.
void meBeadPoppedCallback(void* bar) {
  ExperienceBar_s* self = static_cast<ExperienceBar_s*>(bar);
  --self->beadCount;
  ++self->currentBead;
  ExperienceBar___MeSetSubstate(self, 0);
  for (uint32_t i = 0; i < self->beadCount; ++i) {
    ExperienceBarBead_s* bead = self->beads[self->currentBead + i];
    bead->targetAngle = self->thetas[i];
    bead->spinning = 1;
  }
}
DETIP_NATIVE(sub_82602328, meBeadPoppedCallback);

// meBeadAppearedCallback(bar): the experience bar told its bead appeared (a jump to NotifyBeadAppeared).
void meBeadAppearedCallback(void* bar) {
  ExperienceBar__NotifyBeadAppeared(static_cast<ExperienceBar_s*>(bar));
}
DETIP_NATIVE(sub_826023C0, meBeadAppearedCallback);

// uiXuiIngameExperienceBarRegisterClasses(): the experience bar registered, and the wedges a level takes read from the
// asset the player params name (player::playerParams_s.experienceBar, its record asset::assetMiscWords_s). The original
// leaves the player params open.
void uiXuiIngameExperienceBarRegisterClasses() {
  RegisterSceneClass(u"ExperienceBar", ExperienceBar__CreateInstance);  // 0x82152CA4
  char aid[128] = {};
  game::gameAssetRefGetAidString(kAidPlayerParams, aid);
  const auto* params = static_cast<const player::playerParams_s*>(asset::assetManOpen(aid));
  const auto* wedges = static_cast<const asset::assetMiscWords_s*>(asset::assetManOpen(params->experienceBar.c_str()));
  *uiGetExperienceBarWedgesPerLevel() = wedges->values[0];
  asset::assetManCloseData(wedges);
}
DETIP_NATIVE(sub_826023C8, uiXuiIngameExperienceBarRegisterClasses);

// ---------------------------------------------------------------------------------------------------------------------
// GuideText
// ---------------------------------------------------------------------------------------------------------------------

// GuideText's vtable (0x82152E20): XuiClass_Scene_Pinata's with its init, destroy, tick, open and close.
const uiXuiSceneFuncs_s* GuideTextGetFuncs() {
  static const uiXuiSceneFuncs_s* const table = [] {
    uiXuiSceneFuncs_s* funcs = NewSceneFuncs<uiXuiSceneFuncs_s>();
    funcs->onInit = +[](uiXuiScene_s* scene, [[maybe_unused]] void* init) { return GuideText__OnInit(reinterpret_cast<GuideText_s*>(scene)); };
    funcs->onDestroy = +[](uiXuiScene_s* scene) { GuideText__OnDestroy(reinterpret_cast<GuideText_s*>(scene)); };
    funcs->onTick = +[](uiXuiScene_s* scene, [[maybe_unused]] float seconds) { GuideText__OnTick(reinterpret_cast<GuideText_s*>(scene)); };
    funcs->onOpenStart = +[](uiXuiScene_s* scene) { GuideText__OnOpenShow(reinterpret_cast<GuideText_s*>(scene)); };
    funcs->onClosed = +[](uiXuiScene_s* scene) { GuideText__OnCloseHide(reinterpret_cast<GuideText_s*>(scene)); };
    return funcs;
  }();
  return table;
}

// GuideText::CreateInstance(hObj, out): a new guide text (scene 7), no html control yet. S_OK, or E_OUTOFMEMORY.
int32_t GuideText__CreateInstance(uiXuiHandle object, void** out) {
  GuideText_s* guide = NewSceneInstance<GuideText_s>(out);
  if (guide == nullptr) {
    return kXuiOutOfMemory;
  }
  XuiClass_Scene_Pinata__XuiClass_Scene_Pinata(&guide->base, kSceneGuideText);
  guide->base.scene.vtable = GuideTextGetFuncs();
  guide->text = 0;
  return BindSceneInstance(&guide->base, object, out);
}
DETIP_NATIVE(sub_82602508, GuideText__CreateInstance);

// GuideText::OnInit(this): the html control and a new html text for it, no text, the empty fallback, out of the focus.
// Returns 1. (The original writes the control into the html text even when there is none.)
uint32_t GuideText__OnInit(GuideText_s* self) {
  uiXuiElementGetChildById(self->base.scene.handle, u"text", &self->text);  // 0x8214A220
  uiXuiHtmlText_s* html = uiXuiHtmlTextCreate();
  self->html = html;
  if (html != nullptr) {
    uiXuiHtmlTextSetControl(html, self->text);
  }
  self->current[0] = 0;
  self->delay = 0;
  self->opened = 0;
  self->changed = 0;
  uiTextExpandIconTokens(self->html, kEmptyText, 0, 1, 1, 1);
  libcmt::wcsncpy_s(self->fallback, kGuideTextSize, kEmptyText, kGuideTextSize - 1);
  self->base.scene.takesFocus = 0;
  return 1;
}
DETIP_NATIVE(sub_82602580, GuideText__OnInit);

// GuideText::OnDestroy(this): the html text's textures dropped and the html text deleted.
void GuideText__OnDestroy(GuideText_s* self) {
  XuiHTMLText___MeClearTextureCache(self->html);
  if (self->html != nullptr) {
    uiXuiHtmlTextDestroy(self->html);
  }
  self->html = nullptr;
}
DETIP_NATIVE(sub_82602630, GuideText__OnDestroy);

// GuideText::OnOpenShow(this): opened once, then the scene's own open.
void GuideText__OnOpenShow(GuideText_s* self) {
  self->opened = 1;
  XuiClass_Scene__OnOpenShow(&self->base.scene);
}
DETIP_NATIVE(sub_82602690, GuideText__OnOpenShow);

// GuideText::OnCloseHide(this): the html text emptied.
void GuideText__OnCloseHide(GuideText_s* self) {
  uiTextExpandIconTokens(self->html, kEmptyText, 0, 1, 1, 1);
}
DETIP_NATIVE(sub_826026A0, GuideText__OnCloseHide);

// GuideText::OnTick(this): a changed text waits its delay, then an empty one hides an idle scene and a new one is
// written (a closed scene shown again first: opened before, or navigated to the first time) unless the scene is in a
// transition out; the scene shows as the guide allows.
void GuideText__OnTick(GuideText_s* self) {
  uiXuiScene_s* scene = &self->base.scene;
  if (self->changed != 0) {
    if (self->delay != 0) {
      --self->delay;
    } else if (self->current[0] == 0) {
      if (scene->state == 0) {
        scene->vtable->hide(scene);
        self->changed = 0;
      }
    } else {
      const int32_t state = scene->state;
      if (!(state >= 3 && state <= 4)) {
        if (state == 5) {
          if (self->opened != 0) {
            scene->vtable->show(scene);
          } else {
            uiXuiSceneNavigateFirst(scene->system->root, scene->handle, scene->user);
          }
        }
        uiTextExpandIconTokens(self->html, self->current, 0, 1, 1, 1);
        self->changed = 0;
      }
    }
  }
  const int32_t show = uiGameCanShowGuideText();
  if (uiXuiElementIsShown(scene->handle) != show) {
    uiXuiElementSetShow(scene->handle, static_cast<uint32_t>(show));
  }
}
DETIP_NATIVE(sub_826026C0, GuideText__OnTick);

// GuideText::SetGuideText(this, name, keep): the guide text of a name from the scene's loc text (empty for none), kept
// as the fallback when asked, then shown.
void GuideText__SetGuideText(GuideText_s* self, const char* name, uint32_t keep) {
  const char16_t* text = kEmptyText;
  if (name != nullptr && name[0] != 0) {
    char id[160] = {};
    XuiClass_Scene_Pinata__GetStaticTextLoctextId(&self->base, id);
    const void* locText = XuiClass_Scene_Pinata__GetStaticTextLoctext(self->base.scene.desc.package, reinterpret_cast<const uint8_t*>(id));
    text = uiLocTextPinataGetParsedTextFromOpenAsset(locText, kTagGuide, name, nullptr);
  }
  if (keep != 0) {
    libcmt::wcsncpy_s(self->fallback, kGuideTextSize, text, kGuideTextSize - 1);
  }
  GuideText__SetText(self, text);
}
DETIP_NATIVE(sub_826027F8, GuideText__SetGuideText);

// GuideText::SetText(this, text): the text (the fallback when empty) to show after the delay the scene's params give.
void GuideText__SetText(GuideText_s* self, const char16_t* text) {
  const char16_t* source = (text == nullptr || text[0] == 0) ? self->fallback : text;
  libcmt::wcsncpy_s(self->current, kGuideTextSize, source, kGuideTextSize - 1);
  const void* params = XuiClass_Scene_Pinata__MeGetDefaultResource(&self->base, self->base.scene.sceneId, kAidUiParams);
  self->changed = 1;
  self->delay = static_cast<const GuideTextParams_s*>(params)->delayFrames;
}
DETIP_NATIVE(sub_82602898, GuideText__SetText);

// ---------------------------------------------------------------------------------------------------------------------
// HarvestMenu
// ---------------------------------------------------------------------------------------------------------------------

// HarvestMenu's vtable (0x82152EF0): XuiClass_Scene_Pinata's with its init, destroy, tick, key and game messages.
const uiXuiSceneFuncs_s* HarvestMenuGetFuncs() {
  static const uiXuiSceneFuncs_s* const table = [] {
    uiXuiSceneFuncs_s* funcs = NewSceneFuncs<uiXuiSceneFuncs_s>();
    funcs->onInit = +[](uiXuiScene_s* scene, [[maybe_unused]] void* init) { return HarvestMenu__OnInit(reinterpret_cast<HarvestMenu_s*>(scene)); };
    funcs->onDestroy = +[](uiXuiScene_s* scene) { HarvestMenu__OnDestroy(reinterpret_cast<HarvestMenu_s*>(scene)); };
    funcs->onTick = +[](uiXuiScene_s* scene, float seconds) { HarvestMenu__OnTick(reinterpret_cast<HarvestMenu_s*>(scene), seconds); };
    funcs->onNotifyKeyUp = +[](uiXuiScene_s* scene, uiXuiHandle object, [[maybe_unused]] uint32_t key, [[maybe_unused]] uint32_t user) { return HarvestMenu__OnPressing(reinterpret_cast<HarvestMenu_s*>(scene), object); };
    funcs->gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { HarvestMenu__GameMessageHandler(reinterpret_cast<HarvestMenu_s*>(scene), msg); };
    return funcs;
  }();
  return table;
}

// HarvestMenu::CreateInstance(hObj, out): a new harvest menu (scene 84), its cursor and portrait handles cleared. S_OK,
// or E_OUTOFMEMORY.
int32_t HarvestMenu__CreateInstance(uiXuiHandle object, void** out) {
  HarvestMenu_s* menu = NewSceneInstance<HarvestMenu_s>(out);
  if (menu == nullptr) {
    return kXuiOutOfMemory;
  }
  XuiClass_Scene_Pinata__XuiClass_Scene_Pinata(&menu->base, kSceneHarvestMenu);
  menu->base.scene.vtable = HarvestMenuGetFuncs();
  menu->pages.element = 0;
  menu->pages.buttonLeft = 0;
  menu->pages.buttonRight = 0;
  menu->pages.buttonUp = 0;
  menu->pages.buttonDown = 0;
  menu->textClass = 0;
  for (HarvestMenuPortraitRow_s& row : menu->portraits.rows) {
    row.image = 0;
    row.backdrop = 0;
    row.cross = 0;
  }
  return BindSceneInstance(&menu->base, object, out);
}
DETIP_NATIVE(sub_82602910, HarvestMenu__CreateInstance);

// HarvestMenu::_MeUpdateAcceptAbility() (name proposed): the open menu lets accepting through while the ui's player is
// past the starter stage. The original returns what ModifyAbility leaves in r3, which no caller reads.
void HarvestMenu__MeUpdateAcceptAbility() {
  HarvestMenu_s* menu = *uiHarvestMenuGetOpen();
  if (menu == nullptr) {
    return;
  }
  player::playerInst_s* player = player::playerInstGetCurrentPlayer();
  if (player == nullptr) {
    return;
  }
  XuiClass_Scene_Pinata__ModifyAbility(&menu->base, kAbilityAccept, player->permissions > 1u ? 1u : 0u);
}
DETIP_NATIVE(sub_826029D8, HarvestMenu__MeUpdateAcceptAbility);

HarvestMenu_s** uiHarvestMenuGetOpen() {
  return &g_openHarvestMenu;
}

// HarvestMenu::OnInit(this): its parts set up, the scene timer paused, counted open, the top garden cursor's two wedge
// effects stopped (counted in the garden's ui state) unless its effect page is up or they already are, then it becomes
// the open menu. Returns 1. (The original reads the cursor's marker through a missing cursor; natively there is
// nothing to stop then.)
uint32_t HarvestMenu__OnInit(HarvestMenu_s* self) {
  uiXuiElementGetChildById(self->base.scene.handle, u"text_class", &self->textClass);  // 0x82152ED4
  HarvestMenu___MeInitEffects(&self->effects, self);
  HarvestMenu___MeInitPortraits(&self->portraits, self);
  HarvestMenu___MeInitPages(&self->pages, self);
  self->base.scene.pauseSceneTimer = 1;
  uiStateRaiseOpenCounts(kOpenCountHarvestMenu);
  cursor::cursorInst_s* target = TopGardenCursor();
  cursor::cursorMarker_s* marker = target != nullptr ? target->marker.get() : nullptr;
  if (marker != nullptr && !EffectPageUp(marker) && marker->hidden != 1) {
    for (uint32_t which = 0; which < 2; ++which) {
      avatar::avatarInst_s* wedge = cursor::cursorMarkerGetWedge(marker, which);
      entity::CursorAvatarOf(wedge)->texture->shown = 0;
      entity::entityAvatarPinataCursor_meStopFx(wedge);
    }
    const int32_t subGarden = support::supportSceneIsThisASubGardenScene(cursor::cursorMarkerGetCursor(marker)->base.scene);
    if (subGarden == 0 || uiStateGetIndex() == 1) {
      *uiStateGetCounterOf(static_cast<uint32_t>(subGarden), kCountCursorFxStopped) += 1;
      *uiStateGetCounterOf(static_cast<uint32_t>(subGarden), kCountEveryScene) += 1;
    }
    marker->hideHeld = 1;
    marker->hidden = 1;
  }
  *uiHarvestMenuGetOpen() = self;
  HarvestMenu__MeUpdateAcceptAbility();
  return 1;
}
DETIP_NATIVE(sub_82602A48, HarvestMenu__OnInit);

// HarvestMenu::OnDestroy(this): the effects' and the cursor's textures closed, counted gone, the top garden cursor's
// wedges shown again with their effects (for a wedge with a target) when the menu stopped them, and no menu open any
// more.
void HarvestMenu__OnDestroy(HarvestMenu_s* self) {
  for (int32_t i = 0; i < self->effects.count; ++i) {
    asset::assetManCloseData(self->effects.entries[i].texture);
  }
  asset::assetManCloseData(self->pages.texture);
  uiStateLowerOpenCounts(kOpenCountHarvestMenu);
  cursor::cursorInst_s* target = TopGardenCursor();
  if (target != nullptr) {
    cursor::cursorMarker_s* marker = target->marker;
    if (!EffectPageUp(marker) && marker->hidden != 0) {
      for (uint32_t which = 0; which < 2; ++which) {
        avatar::avatarInst_s* wedge = cursor::cursorMarkerGetWedge(marker, which);
        entity::entityAvatarPinataCursorInst_s* part = entity::CursorAvatarOf(wedge);
        part->texture->shown = 1;
        const avatar::avatarInst_s* targeted = part->target.inst;
        part->lightOn = 1;
        if (targeted != nullptr) {
          entity::entityAvatarPinataCursor_meStartFx(wedge);
        }
      }
      uiGameCanDoReleaseForScene88(cursor::cursorMarkerGetCursor(marker)->base.scene);
      marker->hideHeld = 0;
      marker->hidden = 0;
    }
  }
  *uiHarvestMenuGetOpen() = nullptr;
}
DETIP_NATIVE(sub_82602BD0, HarvestMenu__OnDestroy);

// HarvestMenu::OnTick(this, seconds): the portraits and the cursor tick.
void HarvestMenu__OnTick(HarvestMenu_s* self, float seconds) {
  HarvestMenu___MeTickPortraits(&self->portraits, seconds);
  HistoryCursor_meTick(&self->pages, seconds);
}
DETIP_NATIVE(sub_82602D58, HarvestMenu__OnTick);

// HarvestMenu::OnPressing(this, control): the cursor's left and right buttons move the cursor a cell while it is not
// moving. Returns whether one of them was pressed.
uint32_t HarvestMenu__OnPressing(HarvestMenu_s* self, uiXuiHandle control) {
  int32_t direction = 0;
  uint32_t pressed = 0;
  if (control == self->pages.buttonLeft) {
    direction = -1;
    pressed = 1;
  } else if (control == self->pages.buttonRight) {
    direction = 1;
    pressed = 1;
  }
  if (self->pages.moving == 0 && direction != 0) {
    HistoryCursor_meMove(&self->pages, direction);
  }
  return pressed;
}
DETIP_NATIVE(sub_82602DA0, HarvestMenu__OnPressing);

// HarvestMenu::GameMessageHandler(this, msg): 660 closes the menu (unless only a query); an action (295) of ability 81
// hides the cursor, of 80 toggles the effect under the cursor (the garden's synced flag set on a host), shows its cross
// and sends it. Then the scene's handling. (The original writes the flag before the garden's flags for an effect that
// is not synced, and through a missing garden; natively neither is written.)
void HarvestMenu__GameMessageHandler(HarvestMenu_s* self, obj::objMsg_s* msg) {
  if (msg->id == kMsgProposeAlertsBarSwitch) {
    support::supportPinataMsgProposeAlertsBarSwitch_s* propose = reinterpret_cast<support::supportPinataMsgProposeAlertsBarSwitch_s*>(msg);
    if (propose->a != 0) {
      propose->accepted = 0;
    } else {
      self->base.scene.childScene = kNoHandle;
      XuiClass_Scene__Close(&self->base.scene);
    }
  } else if (msg->id == kMsgAction) {
    support::supportPinataMsgAction_s* action = reinterpret_cast<support::supportPinataMsgAction_s*>(msg);
    if (action->action != nullptr) {
      const uint32_t ability = action->action->action;
      if (ability == kAbilityHideClass) {
        uiXuiElementSetShow(self->pages.element, 0);
      } else if (ability == kAbilityAccept) {
        HarvestMenuPortraitRow_s& row = self->portraits.rows[self->pages.row * static_cast<int32_t>(kHarvestMenuRows) + self->pages.column];
        HarvestMenuEffect_s* effect = row.effect;
        effect->active = effect->active == 0 ? 1u : 0u;
        if (live::liveSessionInstIsClient(0) == 0) {
          garden::gardenMain_s* garden = TopGarden();
          int32_t index = -1;
          for (int32_t i = 0; i < static_cast<int32_t>(garden::kSyncedEffectCount); ++i) {
            if (kSyncedTypes[i] == effect->type) {
              index = i;
              break;
            }
          }
          if (garden != nullptr && index >= 0) {
            garden->harvestMenu.ignored[index] = effect->active;
          }
        }
        uiXuiElementSetShow(row.cross, row.effect->active);
        garden::gardenGlobalEffectsNetSyncSendEffect(static_cast<uint32_t>(row.effect->type), row.effect->active);
        action->answer = 1;
      }
    }
  }
  XuiClass_Scene_Pinata__GameMessageHandler(&self->base, msg);
}
DETIP_NATIVE(sub_82602E28, HarvestMenu__GameMessageHandler);

}  // namespace detip::native::ui
