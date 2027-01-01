// cursor_tool_cursor, native: the plain cursor tool (its function table, appearance, busy state, init and target
// change) and, before it in the retail link order, functions of the camera tool: whether it sees an avatar, a vision
// card's accessories and wildcard shot, its zoom effects (a screen blur and a sound while the zoom changes) started and
// released, its reticule, its pip and request callbacks, the subjects of a shot found, rated and sorted, and the vision
// card and photo stats a shot makes (stage 1 game/cursor/cursor_tool/cursor_tool_cursor.cpp).

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/actor/actor_support.h"
#include "game/actor/actor_types.h"
#include "game/app/app_access.h"
#include "game/avatar/avatar_types.h"
#include "game/cam/cam.h"
#include "game/cam/cam_types.h"
#include "game/cursor/cursor.h"
#include "game/cursor/cursor_marker.h"
#include "game/cursor/cursor_support.h"
#include "game/cursor/cursor_tool/cursor_tool_bag.h"
#include "game/cursor/cursor_tool/cursor_tool_bag_pending.h"
#include "game/cursor/cursor_tool/cursor_tool_bag_types.h"
#include "game/cursor/cursor_tool/cursor_tool_cursor.h"
#include "game/cursor/cursor_tool/cursor_tool_cursor_types.h"
#include "game/cursor/cursor_types.h"
#include "game/db/db.h"
#include "game/ds/ds_list.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_egg/entity_avatar_pinata_egg_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_prop/entity_avatar_pinata_prop_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_store/entity_avatar_pinata_store.h"
#include "game/entity/entity_body_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_store.h"
#include "game/fx/fx.h"
#include "game/fx/fx_types.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/modding/variants/variant_wearers.h"
#include "game/obj/obj.h"
#include "game/photos/photo_crates.h"
#include "game/pinataactor/pinataactor_accessory_types.h"
#include "game/pinataactor/pinataactor_support.h"
#include "game/render/render_photo.h"
#include "game/scene/scene_misc.h"
#include "game/scene/scene_obj.h"
#include "game/scene/scene_obj_types.h"
#include "game/scene/scene_sfx.h"
#include "game/scene/scene_types.h"
#include "game/stats/stats.h"
#include "game/stats/stats_types.h"
#include "game/support/support_core_types.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_avatar.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_msg.h"
#include "lib/crt/crt.h"
#include "math/math_trig.h"
#include "ml/ml_constants.h"
#include "ml/ml_fpu.h"
#include "ml/ml_rsqrt.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::cursor {

namespace {

// The CameraReticule and XuiScene classes the camera's reticule update looks up once (0x83D1FA94 and 0x83D1FA90).
ui::uiXuiClass_s* g_reticuleClass = nullptr;
ui::uiXuiClass_s* g_reticuleSceneClass = nullptr;

using avatar::avatarInst_s;
namespace fpu = ml::fpu;

constexpr uint32_t kNoHandle = 0xFFFFFFFFu;

// The screen blur the zoom makes: in over 0.3 seconds (0x8210AA10), held 0.75 (0x8212BF74), for ever, at full
// strength.
constexpr float kBlurFadeIn = std::bit_cast<float>(0x3E99999Au);
constexpr float kBlurHold = 0.75f;

// The fov's half in radians (0x820CC70C times 0x821611E0).

// A pinata's accessories the card keeps: tag 1904 is left out; an accessory the list cannot give is tag 1, colour 14.
constexpr int32_t kIgnoredAccessory = 1904;
constexpr int32_t kMissingTag = 1;
constexpr int32_t kMissingColour = 14;

// The hit tests: what a sight line and the frustum hit, and what keeps an avatar out of the frustum.
constexpr uint32_t kSightMask = 1030;
constexpr uint32_t kFrustumExclude = 8;
constexpr uint32_t kFrustumPartitionMask = 1;
constexpr uint32_t kRegionWater = 2;
constexpr uint32_t kRegionGarden = 3;

// The kinds (tag classes) of avatar a photo can have as a subject (their bit, 0 to 42).
constexpr uint64_t kSubjectKinds = (1ull << 0) | (1ull << 2) | (1ull << 5) | (1ull << 6) | (1ull << 12) | (1ull << 13) | (1ull << 15) | (1ull << 16) | (1ull << 17) | (1ull << 18) | (1ull << 21) | (1ull << 24) | (1ull << 25) | (1ull << 27) | (1ull << 28) | (1ull << 35) | (1ull << 36) | (1ull << 42);
constexpr uint32_t kLastSubjectKind = 42;

// The tag classes the camera and the cursor tool name.
constexpr int32_t kKindAnimal = 0;
constexpr int32_t kKindResident = 2;
constexpr int32_t kKindPlant = 5;
constexpr int32_t kKindTree = 6;
constexpr int32_t kKindEgg = 12;
constexpr int32_t kKindProp = 27;
constexpr int32_t kKindSweet = 28;
constexpr int32_t kKindSweetJar = 29;
constexpr int32_t kKindStore = 41;
constexpr int32_t kKindTrap = 43;

// The pinata body flag that says a pinata is resident (pinataactorBodyInst_s.flags, guest +0x460).
constexpr uint32_t kBodyFlagResident = 80;

// The order of subject kinds a photo prefers (the comparator builds it below its stack pointer); 18 for a kind not in
// it.
constexpr int32_t kKindOrder[] = {0, 2, 12, 28, 6, 5, 16, 17, 36, 25, 15, 21, 35, 42, 27, 18, 13, 24};
constexpr int32_t kKindRanks = 18;

// The tree mode whose badge a photo shows, and the badge bits.
constexpr int32_t kTreeModeRestartAnims = 13;
constexpr uint32_t kBadgeHappy = 1;
constexpr uint32_t kBadgeCatalyst = 2;
constexpr uint32_t kBadgeCatalysts = 4;
constexpr uint32_t kBadgeMature = 8 | 0x20;
constexpr uint32_t kBadgeTreeRestart = 64;
constexpr uint32_t kBadgeEntry = 256;
constexpr int32_t kAllCatalysts = 3;

// The photo stats: the messages that set a stat and a tag's stat, the stats counted and the chance's unlock.
constexpr uint32_t kMsgSetStat = 645;
constexpr uint32_t kMsgTagStat = 652;
constexpr uint32_t kStatPhotos = 9225;
constexpr uint32_t kStatPhotosJustForFun = 9381;
constexpr uint32_t kStatUnlocked = 9226;
constexpr uint32_t kStatPhotoKind = 9227;  // plus the photo's kind
constexpr uint32_t kStatTagPhotos = 35;
constexpr uint32_t kStatClassPhotos = 36;

// The marker's values (its word at +4) in which its carrier is the target a plain cursor shows, the info's interface
// a plain cursor leaves, and the marker modes and fade the cursor tool sets.
constexpr int32_t kMarkerCarrying = 4;
constexpr int32_t kInterfaceNone = 23;
constexpr int32_t kInterfaceStoreSell = 10;
constexpr uint32_t kMarkerFade = 344;
constexpr uint32_t kMarkerPlacingWord = 836;
constexpr uint32_t kMarkerStartFade = 50;
constexpr uint32_t kMarkerModePlacing = 10;
constexpr uint32_t kMarkerModeGift = 16;
constexpr uint32_t kMarkerModeMove = 17;
constexpr uint32_t kAbilityStore = 9;

// An avatar added to a hit test's ignore list.
void Ignore(scene::sceneObjHitWorkspace_s* test, avatarInst_s* avatar) {
  *static_cast<Ptr<avatarInst_s>*>(ds::dsListInsert(&test->ignoreList)) = avatar;
}

// Accessory `index` of a pinata's accessory list, null when the list is missing or too short (dsListGetBlock,
// inlined).
const pinataactor::pinataactorAccessory_s* AccessoryAt(const ds::dsList_s* list, uint32_t index) {
  if (list == nullptr || !(list->listSize > index)) {
    return nullptr;
  }
  return reinterpret_cast<const pinataactor::pinataactorAccessory_s*>(list->base.get() + static_cast<uint32_t>(list->blockSize) * index);
}

const ds::dsList_s* AccessoryList(avatarInst_s* pinata) {
  return pinataactor::PinataActorOf(pinata)->accessoryWorkspace.list;
}

// A value at most one and at least zero, as the original clamps with two fsel.
float Clamp01(float value, float zero, float one) {
  const float low = value >= 0.0f ? value : zero;
  return std::min(low, one);
}

// How far toward the view's centre the direction from `from` to `to` points: the cosine against the direction, scaled
// from the cone's edge (0) to its axis (1). Returns the squared distance in `distanceSquared`.
float Centrality(const ml::mlVec* from, const ml::mlVec* to, const ml::mlVec* direction, float edge, float span, float zero, float one, float& distanceSquared) {
  const ml::mlVec way = *to - *from;
  distanceSquared = LengthSq(way);
  const float cosine = Dot(*direction, way) * ml::mlFastInvSqrt(distanceSquared);
  return Clamp01((cosine - edge) / span, zero, one);
}

// The tags a photo makes no card for: 29, 32, 799 to 802 and 859 to 867.
bool MakesNoCard(int32_t tag) {
  if (tag > 802) {
    return tag >= 859 && tag <= 867;
  }
  return tag >= 799 || tag == 29 || tag == 32;
}

// The badge bits of a plant or a tree: 1 when it is happy for good, 2 or 4 (all three catalysts) when it has
// catalysts, 8 and 32 once mature.
uint32_t PlantBadges(uint32_t happy, int32_t catalysts, int32_t maturity) {
  uint32_t flags = happy != 0 ? kBadgeHappy : 0u;
  if (catalysts > 0) {
    flags = (flags & 0xFF) | (catalysts == kAllCatalysts ? kBadgeCatalysts : kBadgeCatalyst);
  }
  if (maturity > 2) {
    flags |= kBadgeMature;
  }
  return flags;
}

// Message 645 (a stat set on the player).
void SendStat(player::playerInst_s* player, uint32_t stat) {
  cursorToolCameraMsgStat_s msg{};
  obj::objMsgInit(&msg.header, kMsgSetStat);
  msg.stat = stat;
  msg.set = 1;
  player::playerInstSendMessage(player, &msg);
}

// Message 652 (a tag's stat set on the player).
void SendTagStat(player::playerInst_s* player, uint32_t stat, int32_t tag) {
  cursorToolCameraMsgTagStat_s msg{};
  obj::objMsgInit(&msg.header, kMsgTagStat);
  msg.stat = stat;
  msg.tag = tag;
  msg.set = 1;
  player::playerInstSendMessage(player, &msg);
}

// The chance roll once enough shots are in: a random whole number below the chance range, which must come up 1.
bool RollChance(uint32_t range, float one) {
  const float scale = static_cast<float>(static_cast<int32_t>(range));
  const float unit = ml::mlRndInstStepOneToTwo(ml::mlRndGetGlobalPtr()) - one;
  return fpu::ConvertToInt32TowardZero(static_cast<double>(unit * scale)) == 1;
}

// The marker's bundles loaded for placing the params' item: created with argument 11, carried in the marker's mode 10,
// not on its own surface, no callback.
void LoadBundles(cursorMarker_s* marker, const cursorToolCursorOpenParams_s* params) {
  cursorMarker_meLoadBundlesForPlacingItem(marker, params->owner, params->player.get(), params->tag, 11, params->price, 10, 0, params->count, nullptr);
}

// The marker set to a mode, and the mode sent to the other boxes.
void SetMarkerMode(cursorMarker_s* marker, uint32_t mode, uint32_t a) {
  cursorMarkerSetMarkerMode(marker, mode, a);
  cursorMarkerNetSyncSendMarkerMode(marker);
}

// The target a cursor's marker shows: its carrier in its values 4, 13 and 14, else its token.
avatarInst_s* MarkerTarget(const cursorMarker_s* marker) {
  const int32_t mode = cursorMarkerGetWantedMode(marker);
  return cursorMarkerGetWedge(marker, mode == kMarkerCarrying || (mode > 12 && mode <= 14) ? 1u : 0u);
}

}  // namespace

// cursorToolCameraUpdateReticule(camera) (name proposed): the camera reticule shown while the top garden is held and
// the tool is not, else hidden; its object is told only when that changes. The CameraReticule and XuiScene classes are
// looked up once.
void cursorToolCameraUpdateReticule(cursorToolCamera_s* camera) {
  const uint32_t id = camera->reticule;
  if (id == kNoHandle) {
    return;
  }
  ui::uiXuiHandleManager_s* manager = ui::uiXuiSystemGetHandleManager(ui::uiSystemInstGetXuiSystem());
  const uint32_t handle = ui::uiXuiHandleManagerGetObj(manager, id);
  if (g_reticuleClass == nullptr) {
    g_reticuleClass = ui::uiXuiFindClass(u"CameraReticule");
    g_reticuleSceneClass = ui::uiXuiFindClass(u"XuiScene");
  }
  void* found = nullptr;
  ui::uiXuiObjectFromHandle(handle, &found);
  ui::uiXuiObject_s* object = static_cast<ui::uiXuiObject_s*>(found);
  int32_t shown = 0;
  if (ui::uiGameIsHeldForTopGarden() != 0 && camera->tool.held == 0) {
    shown = 1;
  }
  if (camera->reticuleShown == shown) {
    return;
  }
  ui::uiXuiObject_s* reticule = object;
  camera->reticuleShown = shown;
  if (shown != 0) {
    ui::uiXuiObjectShow(reticule);
  } else {
    ui::uiXuiObjectHide(reticule);
  }
}
DETIP_NATIVE(sub_822EB100, cursorToolCameraUpdateReticule);

// cursorToolCameraCollectSubjects(card, pinata) (stage 1's name): the pinata's accessories added to the vision card,
// the coloured ones with their colour and the plain ones apart; tag 1904 is left out.
void cursorToolCameraCollectSubjects(cursorToolCameraCard_s* card, avatarInst_s* pinata) {
  const ds::dsList_s* first = AccessoryList(pinata);
  const uint32_t count = first != nullptr ? first->listSize : 0u;
  for (uint32_t index = 0; index < count; ++index) {
    const ds::dsList_s* list = AccessoryList(pinata);
    int32_t tag = kMissingTag;
    const pinataactor::pinataactorAccessory_s* tagged = AccessoryAt(list, index);
    if (tagged != nullptr) {
      tag = tagged->tag;
      if (tag == kIgnoredAccessory) {
        continue;
      }
    }
    int32_t colour = kMissingColour;
    const pinataactor::pinataactorAccessory_s* accessory = AccessoryAt(list, index);
    if (accessory != nullptr) {
      colour = accessory->colour;
      if (colour == 0) {
        card->plainTags[card->plainCount] = tag;
        ++card->plainCount;
        continue;
      }
    }
    card->colouredTags[card->colouredCount] = tag;
    card->colours[card->colouredCount] = colour;
    ++card->colouredCount;
  }
}
DETIP_NATIVE(sub_822EAD90, cursorToolCameraCollectSubjects);

// cursorToolCamera_meCanSee(camera, avatar, from, to) (name proposed): whether a line from `from` to `to` first hits
// the avatar, ignoring the camera's own avatar, the marker's two wedges and, in the garden or the water, the
// background.
uint32_t cursorToolCamera_meCanSee(cursorToolCamera_s* camera, avatarInst_s* avatar, const ml::mlVec* from, ml::mlVec* to) {
  app::appScene_s* scene = avatar->scene;
  scene::sceneObjHitWorkspace_s* test = scene::sceneObjHitLock(&scene->objhit);
  if (test == nullptr) {
    return 0;
  }
  Ignore(test, camera->tool.avatar);
  cursorMarker_s* marker = camera->tool.cursor->marker;
  Ignore(test, cursorMarkerGetWedge(marker, 0));
  Ignore(test, cursorMarkerGetWedge(marker, 1));
  const uint32_t region = support::supportPinataAvatarGetGardenRegionAtPosition(avatar);
  if (region == kRegionGarden || region == kRegionWater) {
    Ignore(test, app::appSceneGetFirstBackground(scene));
  }
  uint32_t seen = 0;
  if (scene::sceneObjHitTestMovingPointVol(test, from, to, kSightMask) != 0 && test->contacts[0].avatar.get() == avatar) {
    seen = 1;
  }
  scene::sceneObjHitUnlock(test);
  return seen;
}
DETIP_NATIVE(sub_822EA268, cursorToolCamera_meCanSee);

// cursorToolCameraTickZoomEffects(camera) (name proposed): on this box, the zoom effects started while the zoom changes
// and released once it holds still (or the reticule is down).
void cursorToolCameraTickZoomEffects(cursorToolCamera_s* camera) {
  cursorInst_s* cursor = camera->tool.cursor;
  if (!util::IsLocal(cursor)) {
    return;
  }
  if (camera->reticuleShown == 0) {
    camera->zoomEffects = 0;
    cursorToolCameraRelease(camera);
    return;
  }
  const cursorCamera_s* view = cursor->couch != 0 ? cursorInstGetPartnerCursor(cursor)->camera.get() : cursor->camera.get();
  const float zoom = cursorCameraGetZoom(view);
  const float change = std::fabs(zoom - camera->lastZoom);
  const int32_t running = camera->zoomEffects;
  if (change > 0.0f) {
    if (running == 0) {
      camera->zoomEffects = 1;
      cursorToolCameraStartZoomEffects(camera);
    }
  } else if (running != 0) {
    camera->zoomEffects = 0;
    cursorToolCameraRelease(camera);
  }
  camera->lastZoom = zoom;
}
DETIP_NATIVE(sub_822EAEF8, cursorToolCameraTickZoomEffects);

// cursorToolCameraStartZoomEffects(camera) (name proposed): a screen blur made on the cursor's scene and the zoom sound
// asked for on the camera's sound unit.
void cursorToolCameraStartZoomEffects(cursorToolCamera_s* camera) {
  auto* blur = static_cast<fx::effectScreenBlur*>(Allocate(sizeof(fx::effectScreenBlur)));
  if (blur != nullptr) {
    blur = fx::effectScreenBlur__effectScreenBlur(blur, camera->tool.cursor->base.scene, kBlurFadeIn, kBlurHold, 0, 1, 1.0f);
  }
  camera->blur = blur;
  scene::sceneSfxUnit_s* sfx = &camera->zoomSfx;
  ui::uiXuiSystem_s* system = ui::uiSystemInstGetXuiSystem();
  scene::sceneSfxUnitInit(sfx);
  app::appScene_s* scene = ui::uiXuiSystemGetSceneWorkspace(system, 0);
  const uint32_t token = audio::audioCueIdGetToken(camera->zoomCue);
  scene::sceneSfxUnitRequestHash(&scene->sfx, sfx, 0, nullptr, &token, 0, nullptr, 0, 1.0f);
}
DETIP_NATIVE(sub_822EAFE0, cursorToolCameraStartZoomEffects);

// cursorToolCameraCountShot(card, kind) (stage 1's name): a wildcard of kind 10, 20 or 21 counted on the vision card,
// kept as kind 1, 2 or 3.
void cursorToolCameraCountShot(cursorToolCameraCard_s* card, uint32_t kind) {
  uint32_t shot = 0;
  if (kind == 10) {
    shot = 1;
  } else if (kind == 20) {
    shot = 2;
  } else if (kind == 21) {
    shot = 3;
  } else {
    return;
  }
  const uint32_t shots = card->wildcardShots;
  card->wildcardKind = shot;
  card->wildcardShots = shots + 1;
}
DETIP_NATIVE(sub_822EAE98, cursorToolCameraCountShot);

// cursorToolCameraRelease(camera) (name proposed): its screen blur let go (no longer held for ever) and forgotten, and
// its sound unit released.
void cursorToolCameraRelease(cursorToolCamera_s* camera) {
  fx::effectScreenBlur* blur = camera->blur;
  if (blur != nullptr) {
    blur->holdForever = 0;
    camera->blur = nullptr;
  }
  app::appScene_s* scene = ui::uiXuiSystemGetSceneWorkspace(ui::uiSystemInstGetXuiSystem(), 0);
  scene::sceneSfxUnitRelease(&scene->sfx, &camera->zoomSfx);
}
DETIP_NATIVE(sub_822EB0A8, cursorToolCameraRelease);

// cursorToolCameraSetFlagB(result, camera) (name proposed): the content unit's callback: the camera's request answered.
void cursorToolCameraSetFlagB([[maybe_unused]] uint32_t result, void* camera) {
  static_cast<cursorToolCamera_s*>(camera)->pipAnswered = 1;
}
DETIP_NATIVE(sub_822EB1E0, cursorToolCameraSetFlagB);

// cursorToolCameraClearFlagA(camera) (name proposed): the pip's close callback: the camera has no pip.
void cursorToolCameraClearFlagA(void* camera) {
  static_cast<cursorToolCamera_s*>(camera)->pip = kNoHandle;
}
DETIP_NATIVE(sub_822EB1F0, cursorToolCameraClearFlagA);

// _cursorToolCursorSetFunctionTable(tool): the cursor tool's functions.
void _cursorToolCursorSetFunctionTable(cursorTool_s* tool) {
  cursorToolFunc_s& funcs = tool->funcs;
  funcs.init = cursorToolCursorInit;
  funcs.kill = cursorToolNullKill;
  funcs.draw = cursorToolNullDraw;
  funcs.preCursorTick = cursorToolNullTick;
  funcs.tick = cursorToolNullTick;
  funcs.postTick = cursorToolNullTick;
  funcs.setPosRot = cursorToolNullSetPosRot;
  funcs.setOpenClose = cursorToolNullOpenClose;
  funcs.message = cursorToolNullMessage;
  funcs.targetChange = cursorToolCursorTargetChange;
  funcs.setAppearance = cursorToolCursorSetAppearance;
  funcs.getIsBusy = cursorToolCursorGetIsBusy;
  funcs.setEnabled = cursorToolNullSetEnabled;
}
DETIP_NATIVE(sub_822EB200, _cursorToolCursorSetFunctionTable);

// cursorToolCursorGetIsBusy(tool): 1 unless the tool is the plain cursor (level 1).
int32_t cursorToolCursorGetIsBusy(cursorTool_s* tool) {
  return tool->level != kCursorToolKindPlain ? 1 : 0;
}
DETIP_NATIVE(sub_822EB860, cursorToolCursorGetIsBusy);

// cursorToolCursorSetAppearance(tool, target, appearance): the default appearance. Returns 1.
uint32_t cursorToolCursorSetAppearance(cursorTool_s* tool, avatarInst_s* target, cursorAppearance_s* appearance) {
  cursorToolGetDefaultAppearance(tool, target, appearance);
  return 1;
}
DETIP_NATIVE(sub_822ED4C0, cursorToolCursorSetAppearance);

// cursorToolCamera_meCompareSubjects(a, b) (qsort's comparator): the subject of the more preferred kind first, then the
// one whose closeness and centrality together are higher. Returns 1 when b comes first, -1 when a does, else 0.
int32_t cursorToolCamera_meCompareSubjects(const void* a, const void* b) {
  const auto* first = static_cast<const cursorToolCameraSubject_s*>(a);
  const auto* second = static_cast<const cursorToolCameraSubject_s*>(b);
  const int32_t kindA = first->kind;
  const int32_t kindB = second->kind;
  int32_t rankA = kKindRanks;
  int32_t rankB = kKindRanks;
  for (int32_t rank = 0; rank < kKindRanks && (rankA == kKindRanks || rankB == kKindRanks); ++rank) {
    const int32_t kind = kKindOrder[rank];
    if (kindA == kind) {
      rankA = rank;
    }
    if (kindB == kind) {
      rankB = rank;
    }
  }
  if (rankA > rankB) {
    return 1;
  }
  if (rankA < rankB) {
    return -1;
  }
  const float scoreB = (1.0f - second->closeness) + second->centrality;
  const float scoreA = (1.0f - first->closeness) + first->centrality;
  if (scoreB > scoreA) {
    return 1;
  }
  return scoreB < scoreA ? -1 : 0;
}
DETIP_NATIVE(sub_822EA390, cursorToolCamera_meCompareSubjects);

// cursorToolCamera_meRateSubject(camera, subject, from, direction, range, fov): the subject rated from the camera at
// `from` looking along `direction`: how central its position (or the most central of its model's volumes) is in the
// fov's cone, how close its nearest point is against the range, and whether any of them can be seen.
void cursorToolCamera_meRateSubject(cursorToolCamera_s* camera, cursorToolCameraSubject_s* subject, const ml::mlVec* from, const ml::mlVec* direction, float range, float fov) {
  const float halfFov = (fov * 0.5f) * ml::kDegreesToRadians;
  const float edge = math::mathCos(halfFov);
  ml::mlVec point{};
  avatar::avatarPosGet(subject->avatar, &point);
  const float span = 1.0f - edge;
  float nearest = 0.0f;
  subject->centrality = Centrality(from, &point, direction, edge, span, 0.0f, 1.0f, nearest);
  uint32_t seen = cursorToolCamera_meCanSee(camera, subject->avatar, from, &point);
  avatarInst_s* avatar = subject->avatar;
  const db::dbModel_s* model = avatar->_model.model;
  const db::dbModelVolumeList_s* volumes = model != nullptr ? db::dbModelGetVolumeList(model) : nullptr;
  if (model != nullptr && volumes != nullptr) {
    const ml::mlMtx44* matrix = &avatar->_mtx.basis;
    model::modelInst_s* inst = avatar->_model.draw;
    const anim::animPose_s* pose = inst != nullptr ? gl::glModelGetPose(inst) : nullptr;
    const auto* volume = reinterpret_cast<const uint8_t*>(db::dbModelVolumeListGetFirst(volumes));
    for (;;) {
      if (volume[0] == 0) {
        db::meSphereTransform(reinterpret_cast<const db::dbModelVolume_s*>(volume), matrix, pose, &point);
        float distanceSquared = 0.0f;
        const float central = Centrality(from, &point, direction, edge, span, 0.0f, 1.0f, distanceSquared);
        nearest = std::min(distanceSquared, nearest);
        float best = subject->centrality;
        best = std::max(central, best);
        subject->centrality = best;
        if (seen == 0) {
          seen = cursorToolCamera_meCanSee(camera, subject->avatar, from, &point);
        }
      }
      const uint32_t step = volume[1];
      if (step == 0) {
        break;
      }
      volume += step;
    }
  }
  subject->seen = static_cast<int32_t>(seen);
  subject->closeness = Clamp01(nearest / (range * range), 0.0f, 1.0f);
}
DETIP_NATIVE(sub_822EA000, cursorToolCamera_meRateSubject);

// cursorToolCameraFindSubjects(camera) (name proposed): unless the zoom is moving, the shown avatars in the camera's
// frustum (but its own, the marker's and the background) of a subject kind gathered as candidates with their tag,
// kind, value and whether they are resident; then every candidate rated, the seen ones kept as the shot's subjects and
// sorted, and the candidates emptied.
void cursorToolCameraFindSubjects(cursorToolCamera_s* camera) {
  ds::dsList2_s& subjects = camera->subjects;
  uint8_t* blocks = subjects.base;
  avatarInst_s* own = camera->tool.avatar;
  subjects.listSize = 0;
  subjects.top = blocks;
  if (camera->zoomEffects == 0) {
    app::appScene_s* scene = own->scene;
    scene::sceneObjHitWorkspace_s* test = scene::sceneObjHitLock(&scene->objhit);
    if (test != nullptr) {
      Ignore(test, camera->tool.avatar);
      cursorMarker_s* marker = camera->tool.cursor->marker;
      Ignore(test, cursorMarkerGetWedge(marker, 0));
      Ignore(test, cursorMarkerGetWedge(marker, 1));
      Ignore(test, app::appSceneGetFirstBackground(scene));
      test->numContacts = 0;
      scene::sceneObjHitFrustumVolData_s data{};
      data.frustum = &camera->frustum;
      data.excludeMask = kFrustumExclude;
      data.mask = kSightMask;
      data.workspace = test;
      // The frustum's first six points bound the partition walk.
      scene::_scenePartitionCubeMovingPointIterator(&test->scene->partition, reinterpret_cast<const ml::mlVec*>(&camera->frustum), kFrustumPartitionMask, scene::sceneObjHitTestFrustumVolCallback, static_cast<uint32_t>(test->index), &data);
      const int32_t count = test->numContacts;
      for (int32_t i = 0; i < count; ++i) {
        avatarInst_s* hit = test->contacts[i].avatar;
        if ((hit->_draw.visibilityFlags & 1u) == 0) {
          continue;
        }
        const uint32_t kind = hit->_pinata.tagClass;
        const int32_t tag = hit->_pinata.tag;
        if (kind > kLastSubjectKind || ((kSubjectKinds >> kind) & 1u) == 0) {
          continue;
        }
        auto* candidate = static_cast<cursorToolCameraSubject_s*>(ds::dsList2Insert(&camera->candidates));
        candidate->avatar = hit;
        candidate->kind = static_cast<int32_t>(kind);
        candidate->tag = tag;
        if (static_cast<int32_t>(kind) == kKindAnimal && support::supportPinataTagIsPest(tag) != 0) {
          candidate->value = 0;
          candidate->resident = 0;
          continue;
        }
        candidate->value = support::supportPinataMsg_Send_CalculateValue(candidate->avatar, 0, 0);
        avatarInst_s* subject = candidate->avatar;
        const int32_t subjectKind = static_cast<int32_t>(subject->_pinata.tagClass);
        uint32_t resident = 1;
        if (subjectKind == kKindAnimal || subjectKind == kKindResident) {
          actor::actorBodyInst_s* body = actor::ActorOf(subject)->body;
          if (body != nullptr) {
            resident = entity::EntityPinataBodyOf(body)->pinataBody.flags[kBodyFlagResident];
          }
        }
        candidate->resident = resident;
      }
      scene::sceneObjHitUnlock(test);
    }
  }
  const int32_t candidates = static_cast<int32_t>(camera->candidates.listSize);
  if (candidates > 0) {
    const cam::camMainWorkspace_s* workspace = cam::camMainGetWorkspace();
    const cam::camVirt_s* view = workspace->virtCam;
    const ml::mlVec from = view != nullptr ? view->pos : ml::mlVec{};
    const ml::mlVec direction = workspace->dirVec * ml::mlFastInvSqrt(LengthSq(workspace->dirVec));
    for (int32_t i = 0; i < candidates; ++i) {
      auto* candidate = reinterpret_cast<cursorToolCameraSubject_s*>(camera->candidates.base.get() + static_cast<int32_t>(camera->candidates.blockSize) * i);
      cursorToolCamera_meRateSubject(camera, candidate, &from, &direction, camera->farDist, camera->fov);
      if (candidate->seen == 0) {
        continue;
      }
      if (subjects.top == subjects.max) {
        ds::meRealloc(&subjects, subjects.allocSize);
      }
      uint8_t* copy = subjects.top;
      const uint16_t size = subjects.blockSize;
      subjects.listSize = static_cast<uint16_t>(subjects.listSize + 1);
      subjects.top = copy + size;
      if (copy == reinterpret_cast<uint8_t*>(candidate)) {
        continue;
      }
      std::memcpy(copy, candidate, sizeof(cursorToolCameraSubject_s));
    }
    if (subjects.top.get() > subjects.base.get()) {
      crt::qsort(subjects.base, subjects.listSize, subjects.blockSize, cursorToolCamera_meCompareSubjects);
    }
  }
  uint8_t* first = camera->candidates.base;
  camera->candidates.listSize = 0;
  camera->candidates.top = first;
}
DETIP_NATIVE(sub_822E9BC8, cursorToolCameraFindSubjects);

namespace {

// Whether any part of the avatar is in the frustum.
bool IsInFrustum(avatarInst_s* avatar, const ml::mlFrustum_s* frustum) {
  app::appScene_s* const scene = avatar->scene;
  scene::sceneObjHitWorkspace_s* const test = scene::sceneObjHitLock(&scene->objhit);
  if (test == nullptr) {
    return false;
  }
  const bool inside = avatar::avatarHitTestFrustumVol(avatar, frustum, kSightMask, kFrustumExclude, scene::sceneObjHitGetCurrentHitResultList(test)) != 0;
  scene::sceneObjHitUnlock(test);
  return inside;
}

}  // namespace

// The scene's own list is gone through, as the frustum test the subjects are found with leaves crates out and stops at
// 32 things.
std::vector<avatarInst_s*> cursorToolCameraFindCrates(cursorToolCamera_s* camera) {
  constexpr float kPhotoShape = static_cast<float>(render::kPhotoWidth) / static_cast<float>(render::kPhotoHeight);
  const cam::camMainWorkspace_s* const workspace = cam::camMainGetWorkspace();
  const cam::camVirt_s* const view = workspace->virtCam;
  const ml::mlVec from = view != nullptr ? view->pos : ml::mlVec{};
  const ml::mlVec direction = workspace->dirVec * ml::mlFastInvSqrt(LengthSq(workspace->dirVec));
  ml::mlFrustum_s frustum{};
  support::supportFrustumConstructClippingFrustum(workspace->fovY, std::min(kPhotoShape, cam::camMainGetAspectRatio()), camera->nearDist, camera->farDist, &workspace->visCamToWorldMtx, &frustum);
  std::vector<avatarInst_s*> crates;
  for (ds::dsLinkedListNode_s* node = app::appSceneGetFirstAvatarNode(camera->tool.avatar->scene); node != nullptr; node = node->nextPtr) {
    avatarInst_s* const avatar = avatar::avatarInstFromListNode(node);
    if (avatar->deleteListNode.prevPtr != nullptr || !photos::IsSharedCrate(avatar) || (avatar->_draw.visibilityFlags & 1u) == 0) {
      continue;
    }
    if (!IsInFrustum(avatar, &frustum)) {
      continue;
    }
    cursorToolCameraSubject_s crate{};
    crate.avatar = avatar;
    cursorToolCamera_meRateSubject(camera, &crate, &from, &direction, camera->farDist, workspace->fovY);
    if (crate.seen != 0) {
      crates.push_back(avatar);
    }
  }
  return crates;
}

// cursorToolCamera_meBuildVisionCards(camera): the vision card of the shot's main subject (unless its tag makes none):
// its tag, then what its kind shows (an animal's wildcard shot, variant, freshness and accessories, an egg's wildcard
// shot and variant, the badges of a plant or a tree), its photo entry, and its value cut to three digits with the
// digits dropped counted.
void cursorToolCamera_meBuildVisionCards(cursorToolCamera_s* camera) {
  camera->shotVariant = 1;
  camera->cardAvatar = nullptr;
  if (camera->subjects.listSize == 0) {
    return;
  }
  const auto* subject = reinterpret_cast<const cursorToolCameraSubject_s*>(camera->subjects.base.get());
  if (MakesNoCard(subject->tag)) {
    return;
  }
  camera->cardAvatar = subject->avatar;
  ui::meVisionFreeCards();
  // The original passes kind 1 in r3; the native card is made of kind 1 without it.
  auto* made = reinterpret_cast<support::supportPinataPhotoCard_s*>(ui::meVisionNewCard());
  camera->card = made;
  cursorToolCameraCard_s* card = CardOf(made);
  card->tags[card->tagCount] = subject->tag;
  ++card->tagCount;
  uint32_t badges = 0;
  switch (subject->kind) {
    case kKindAnimal: {
      avatarInst_s* avatar = subject->avatar;
      if (static_cast<int32_t>(avatar->_pinata.tagClass) == kKindAnimal) {
        const entity::entityBodyPinataAnimalInst_s* body = entity::EntityAnimalBodyOf(actor::ActorOf(avatar)->body.get());
        if (body->isWildcard != 0) {
          // The switch id is kept as a float natively; the original passes its word.
          cursorToolCameraCountShot(CardOf(camera->card), std::bit_cast<uint32_t>(body->wildcardSwitchId));
        }
      }
      avatarInst_s* animal = subject->avatar;
      if (support::supportPinataAnimalIsVariant(animal) != 0 && modding::variants::VariantWornBy(animal) == nullptr) {  // native only: a card has the game's variants
        const int32_t variant = entity::EntityAnimalBodyOf(actor::ActorOf(animal)->body.get())->variantColour;
        cursorToolCameraCard_s* cards = CardOf(camera->card);
        const uint32_t count = cards->variantCount;
        cards->variant = variant;
        cards->variantCount = count + 1;
        camera->shotVariant = static_cast<int32_t>(support::supportPinataAnimalGetVariantType(subject->avatar));
      }
      if (subject->avatar->_pinata.isMature == 0) {
        cursorToolCameraCard_s* cards = CardOf(camera->card);
        const uint32_t count = cards->freshCount;
        cards->fresh[0] = 0;
        cards->fresh[1] = 0;
        cards->fresh[2] = 1;
        cards->freshCount = count + 1;
      }
      cursorToolCameraCollectSubjects(CardOf(camera->card), subject->avatar);
      break;
    }
    case kKindEgg: {
      const entity::entityAvatarPinataEggInst_s* egg = entity::EggOf(subject->avatar.get());
      if (egg->isWildcard != 0) {
        cursorToolCameraCountShot(CardOf(camera->card), static_cast<uint32_t>(egg->wildcardId));
      }
      if (egg->isVariant == 0) {
        break;
      }
      cursorToolCameraCard_s* cards = CardOf(camera->card);
      const uint32_t count = cards->variantCount;
      cards->variant = egg->variantIndex;
      cards->variantCount = count + 1;
      int32_t variant = 1;
      if (egg->isVariant != 0) {
        // The baby's stats: the position of the egg's variant among its three variant colours gives the variant
        // type less one.
        const stats::statsManagerUnit_s* unit = stats::meLoadStats(egg->babyTag);
        const stats::statsActorAnimal_s* baby = unit != nullptr ? stats::StatsAs<stats::statsActorAnimal_s>(unit->common.get()) : nullptr;
        // Stage 1 reads guest address 2088 on without stats; natively the variant stays 1 then.
        if (baby != nullptr) {
          const uint32_t wanted = static_cast<uint32_t>(egg->variantIndex);
          if (baby->evolve.variant1ColourDisplacement == wanted) {
            variant = 2;
          } else if (baby->evolve.variant2ColourDisplacement == wanted) {
            variant = 3;
          } else if (baby->evolve.variant3ColourDisplacement == wanted) {
            variant = 4;
          }
        }
      }
      camera->shotVariant = variant;
      break;
    }
    case kKindTree: {
      const avatarInst_s* tree = subject->avatar;
      badges = PlantBadges(entity::entityAvatarPinataBifTreeGetIsPermanentlyHappy(tree), entity::entityAvatarPinataBifTreeGetNumCatalystsAdded(tree), entity::entityAvatarPinataBifTreeGetMaturity(tree));
      if (entity::entityAvatarPinataBifTreeGetMode(tree) == kTreeModeRestartAnims) {
        badges = (badges & 0xFF) | kBadgeTreeRestart;
      }
      badges &= 0xFF;
      break;
    }
    case kKindPlant: {
      const avatarInst_s* plant = subject->avatar;
      badges = PlantBadges(entity::entityAvatarPinataBifPlantGetIsPermanentlyHappy(plant), entity::entityAvatarPinataBifPlantGetNumCatalystsAdded(plant), entity::entityAvatarPinataBifPlantGetMaturity(plant)) & 0xFF;
      break;
    }
    default:
      break;
  }
  if (badges != 0) {
    cursorToolCameraCard_s* cards = CardOf(camera->card);
    cards->badges[cards->badgeCount] = static_cast<uint16_t>((badges & 0xFFFF) | kBadgeEntry);
    ++cards->badgeCount;
  }
  cursorToolCameraCard_s* entries = CardOf(camera->card);
  const uint32_t entryCount = entries->entryCount;
  entries->entry = 1;
  entries->entryCount = entryCount + 1;
  const uint32_t value = static_cast<uint32_t>(subject->value);
  const uint32_t sign = static_cast<uint32_t>(static_cast<int32_t>(value) >> 31);
  cursorToolCameraCard_s* cards = CardOf(camera->card);
  uint32_t digits = (value ^ sign) - sign;  // the magnitude (0x80000000 stays itself)
  uint32_t dropped = 0;
  while (digits > 100) {
    digits /= 10;
    ++dropped;
  }
  const uint32_t count = cards->valueCount;
  cards->valueDigits = digits;
  cards->valueScale = dropped;
  cards->valueCount = count + 1;
}
DETIP_NATIVE(sub_822EA988, cursorToolCamera_meBuildVisionCards);

// cursorToolCamera_meUpdatePhotoStats(camera): the saved photo counted on the player (the just for fun count while
// that mode is played, then nothing more); then, when hosting, each of the photo's three tag slots counted on its
// collection tag (or the tag's class), and once a tag has enough shots a chance roll may unlock it; a photo with no
// tags counts its kind the same way.
void cursorToolCamera_meUpdatePhotoStats(cursorToolCamera_s* camera) {
  const uint32_t needed = camera->statNeeded;
  const int32_t justForFun = player::playerInstGetJustForFunFlag();
  const uint32_t extra = camera->statExtra;
  const uint32_t chance = camera->statChance;
  player::playerInst_s* player = player::playerInstGetLocalPlayer();
  if (justForFun != 0) {
    if (player != nullptr) {
      SendStat(player, kStatPhotosJustForFun);
    }
    if (player::playerInstGetJustForFunFlag() != 0) {
      return;
    }
  } else if (player != nullptr) {
    SendStat(player, kStatPhotos);
    if (player::playerInstGetJustForFunFlag() != 0) {
      return;
    }
  }
  if (live::liveSessionInstIsHosting(0) == 0) {
    return;
  }
  const auto* info = static_cast<const support::supportPinataPhotoSource_s*>(app::appMainFileSubUnitGetData(camera->contentFile));
  bool noTags = true;
  for (uint32_t slot = 0; slot < kCameraPhotoSlots; ++slot) {
    const int32_t tag = info->tags[slot];
    if (tag == 1) {
      continue;
    }
    noTags = false;
    const int32_t kind = support::supportPinataTagClassify(tag);
    uint32_t stat = 0;
    if (kind == kKindAnimal) {
      if (info->counts[slot] == 0) {
        if (support::supportPinataTagIsPest(tag) == 0 || support::supportPinataTagIsUsable(support::supportPinataSaveGameGetCollectionTag(tag)) == 0) {
          camera->newTags[slot] = 1;
          continue;
        }
      }
      stat = kStatTagPhotos;
    } else if (kind == kKindResident) {
      stat = kStatClassPhotos;
    } else {
      camera->newTags[slot] = 1;
      continue;
    }
    const int32_t collection = support::supportPinataSaveGameGetCollectionTag(tag);
    const uint32_t shots = support::supportPinataMsg_Send_QueryAutoPlayerStat(stat, collection, player);
    if (shots < needed) {
      if (player != nullptr) {
        SendTagStat(player, stat, collection);
      }
      camera->newTags[slot] = 1;
      continue;
    }
    if (!(shots < extra + needed) || !RollChance(chance, 1.0f)) {
      camera->newTags[slot] = 1;
      continue;
    }
    if (player != nullptr) {
      SendStat(player, kStatUnlocked);
      SendTagStat(player, stat, collection);
    }
    camera->newTags[slot] = collection;
    if (camera->allUnlocked == 0) {
      camera->allUnlocked = static_cast<int32_t>(support::supportPinataSaveGame_meAllTagsUnlocked());
    }
  }
  if (!noTags) {
    return;
  }
  const uint32_t stat = info->level + kStatPhotoKind;
  const uint32_t shots = support::supportPinataMsg_Send_QueryPlayerStatForPlayer(stat, player);
  if (shots < needed) {
    if (player != nullptr) {
      SendStat(player, stat);
    }
    camera->newSlot = -1;
    return;
  }
  if (!(shots < extra + needed) || !RollChance(chance, 1.0f)) {
    camera->newSlot = -1;
    return;
  }
  if (player != nullptr) {
    SendStat(player, kStatUnlocked);
    SendStat(player, stat);
  }
  camera->newSlot = info->level;
  if (camera->allUnlocked == 0) {
    camera->allUnlocked = static_cast<int32_t>(support::supportPinataSaveGame_meAllTagsUnlocked());
  }
}
DETIP_NATIVE(sub_822EA5B0, cursorToolCamera_meUpdatePhotoStats);

// cursorToolCursorInit(tool, classParams, instParams, data): the tool takes the marker's active token as its avatar,
// and with params their type (in its skin word), then sets the marker up for its kind: a bundle's assets loaded, a
// placement or a move started, a crate delivered, a gift's item copied in.
void cursorToolCursorInit(cursorTool_s* tool, [[maybe_unused]] const void* classParams, [[maybe_unused]] const void* instParams, const void* data) {
  cursorMarker_s* marker = tool->cursor->marker;
  tool->avatar = cursorMarkerGetActiveToken(marker);
  if (data == nullptr) {
    return;
  }
  const auto* params = static_cast<const cursorToolCursorOpenParams_s*>(data);
  const int32_t type = params->type;
  tool->avatarSkin = type;
  switch (tool->level) {
    case kCursorToolKindPlacing:
      if (type == kCursorToolParamsBundle) {
        LoadBundles(marker, params);
      } else if (type == kCursorToolParamsPlacement) {
        *cursorMarkerGetShopWord(marker, kMarkerFade) = kMarkerStartFade;
        cursorMarkerSetShopPlayer(marker, params->player);
        cursorMarkerSetShopOwner(marker, params->owner);
        *cursorMarkerGetShopWord(marker, kMarkerPlacingWord) = 0;
        SetMarkerMode(marker, kMarkerModePlacing, 11);
      }
      return;
    case kCursorToolKindDelivery:
      if (type == kCursorToolParamsBundle) {
        LoadBundles(marker, params);
      } else if (type == kCursorToolParamsCrate) {
        cursorMarkerDeliverCrateFromPostOffice(marker, params->owner, params->player, params->extra);
      }
      return;
    case kCursorToolKindGift:
    case kCursorToolKindGiftToo:
      *cursorMarkerGetShopWord(marker, kMarkerPlacingWord) = 0;
      *cursorMarkerGetShopWord(marker, kMarkerFade) = kMarkerStartFade;
      cursorMarkerSetShopPlayer(marker, params->player);
      cursorMarkerSetShopOwner(marker, params->owner);
      cursorMarkerResetPlacedCount(marker);
      cursorMarkerSetGift(marker, params->image, params->imageSize, params->look, params->tag, params->extra);
      SetMarkerMode(marker, kMarkerModeGift, static_cast<uint32_t>(params->type));
      return;
    case kCursorToolKindMove:
      cursorMarkerSetShopOwner(marker, params->owner);
      cursorMarkerSetShopPlayer(marker, params->player);
      SetMarkerMode(marker, kMarkerModeMove, kMarkerModeGift);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_822EB2A8, cursorToolCursorInit);

// cursorToolCursorTargetChange(tool, info, current, suck, removing): the target info takes the tool's params type
// (unless the tool is the plain cursor); a store losing the target closes. In the placing interfaces the picked up item
// is what the cursor targets: with no new target the cursor is told it holds the item (the target dropped and told); a
// new sweet jar, store or trap may take it (a store opens when it can pack the item's tag). Otherwise, with no new
// target, the cursor is told the marker's avatar is its target and the info goes to interface 23. Returns 1 when the
// target is kept.
uint32_t cursorToolCursorTargetChange(cursorTool_s* tool, cursorTargetInfo_s* info, cursorTargetInfo_s* current, uint32_t* suck, [[maybe_unused]] uint32_t removing) {
  if (tool->type != 0 || tool->level != kCursorToolKindPlain) {
    info->interfaceId = tool->avatarSkin;
  }
  avatarInst_s* old = current->avatar;
  if (old != nullptr && static_cast<int32_t>(old->_pinata.tagClass) == kKindStore) {
    entity::entityAvatarPinataStoreClose(old);
    support::supportPinataMsg_Send_AbilityModify(current->avatar, kAbilityStore, 1);
  }
  bool placing = false;
  switch (info->interfaceId) {
    case 2:
    case 5:
    case 10:
    case 13:
    case 16:
    case 17:
    case 20:
      placing = true;
      break;
    case 9:
      if (info->avatar != nullptr) {
        return 1;
      }
      break;
    default:
      break;
  }
  avatarInst_s* picked = nullptr;
  if (placing) {
    picked = cursorMarkerGetPickedUp(tool->cursor->marker);
  }
  if (picked == nullptr) {
    if (info->avatar != nullptr) {
      return 1;
    }
    cursorInst_s* cursor = tool->cursor;
    const int32_t sceneType = util::AppSceneType(cursor->base.scene);
    avatarInst_s* target = MarkerTarget(cursor->marker);
    support::supportPinataMsg_Send_CursorHasNewTargetEx(cursor, target, current->avatar.get(), static_cast<uint32_t>(info->interfaceId), static_cast<uint32_t>(sceneType));
    info->interfaceId = kInterfaceNone;
    return 1;
  }
  avatarInst_s* target = info->avatar;
  if (target == nullptr) {
    cursorInst_s* cursor = tool->cursor;
    const int32_t sceneType = util::AppSceneType(cursor->base.scene);
    support::supportPinataMsg_Send_CursorHasNewTargetEx(cursor, picked, nullptr, static_cast<uint32_t>(info->interfaceId), static_cast<uint32_t>(sceneType));
    cursorTarget_s* targets = tool->cursor->target;
    avatarInst_s* held = targets->info.avatar;
    if (held != nullptr) {
      cursorInst_s* owner = targets->cursor;
      support::supportPinataMsg_Send_CursorTarget(owner->base.scene, &held->objectInstance, owner, 0, static_cast<uint8_t>(owner->sessionKey));
    }
    targets->info.avatar = nullptr;
    if (static_cast<int32_t>(picked->_pinata.tagClass) == kKindProp) {
      entity::entityAvatarPinataPropInst_s* prop = entity::PropOf(picked);
      if (prop->baseAvatar != nullptr) {
        prop->baseAvatar = nullptr;
        prop->baseAvatarChanged = 1;
      }
    }
    return 0;
  }
  if (picked == target) {
    return 1;
  }
  switch (static_cast<int32_t>(target->_pinata.tagClass)) {
    case kKindSweetJar:
      *suck = 0;
      return static_cast<int32_t>(picked->_pinata.tagClass) == kKindSweet ? 1u : 0u;
    case kKindStore: {
      if (info->interfaceId == kInterfaceStoreSell) {
        return 0;
      }
      const bool local = util::IsLocal(tool->cursor);
      const int32_t canPack = entity::scenecontrol::entitySceneControlPinataStoreCanPackTag(picked->_pinata.tag, local ? 1u : 0u);
      if (canPack != 0) {
        entity::entityAvatarPinataStoreOpen(info->avatar);
      } else {
        entity::entityAvatarPinataStoreClose(info->avatar);
      }
      support::supportPinataMsg_Send_AbilityModify(info->avatar, kAbilityStore, 0);
      *suck = static_cast<uint32_t>(canPack);
      return static_cast<uint32_t>(canPack);
    }
    case kKindTrap:
      *suck = 0;
      if (traps::trapsManagerCanTrapBeBaited(info->avatar) != 0 && support::supportPinataTagIsBait(picked->_pinata.tag) != 0) {
        return 1;
      }
      return 0;
    default:
      return 0;
  }
}
DETIP_NATIVE(sub_822EB508, cursorToolCursorTargetChange);

}  // namespace detip::native::cursor
