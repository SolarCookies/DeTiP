// cursor_marker_token, native: the marker's tokens and the small queries (stage 1 game/cursor/cursor_marker.cpp): the
// shop checkout it finishes, the cue it plays, the tokens placed, aimed at targets, hidden and given their looks,
// recoiling and dropping, selecting a target, carrying, the accessory and the crate it draws, the display boxes, waiting
// for a live reply, the star menu, the blocked placement fade, the carry offset and surface flags, the cursor's
// deflection and the colour and transparency of what the marker carries and blocks.

#include <algorithm>
#include <bit>
#include <cstdint>

#include "core/native.h"
#include "core/native_ptr.h"
#include "game/app/app_scene.h"
#include "game/asset/asset.h"
#include "game/asset/asset_types.h"
#include "game/audio/audio.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_types.h"
#include "game/cam/cam.h"
#include "game/cam/cam_types.h"
#include "game/cursor/cursor.h"
#include "game/cursor/cursor_inst_tick_pending.h"
#include "game/cursor/cursor_marker.h"
#include "game/cursor/cursor_marker/cursor_marker_crate_pending.h"
#include "game/cursor/cursor_marker/cursor_marker_message_types.h"
#include "game/cursor/cursor_marker/cursor_marker_netsync.h"
#include "game/cursor/cursor_marker/cursor_marker_shop.h"
#include "game/cursor/cursor_marker_support.h"
#include "game/cursor/cursor_marker_tick.h"
#include "game/cursor/cursor_marker_token_pending.h"
#include "game/cursor/cursor_marker_types.h"
#include "game/cursor/cursor_pending.h"
#include "game/cursor/cursor_support.h"
#include "game/cursor/cursor_types.h"
#include "game/ds/ds_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_crate/entity_avatar_pinata_crate.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_crate/entity_avatar_pinata_crate_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_cursor/entity_avatar_pinata_cursor.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_cursor/entity_avatar_pinata_cursor_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_paving/entity_avatar_pinata_paving_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_netcorrect.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_slotmachine_types.h"
#include "game/garden/garden.h"
#include "game/modding/accessories/species_accessories.h"
#include "game/obj/obj.h"
#include "game/obj/obj_types.h"
#include "game/pinataactor/pinataactor_accessory.h"
#include "game/pinataactor/pinataactor_body_types.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/player/player.h"
#include "game/scene/scene_obj.h"
#include "game/scene/scene_pinata_saving.h"
#include "game/scene/scene_pinata_saving_types.h"
#include "game/scene/scene_region.h"
#include "game/scene/scene_region_types.h"
#include "game/scene/scene_sfx.h"
#include "game/scene/scene_types.h"
#include "game/stats/stats.h"
#include "game/stats/stats_types.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_shop.h"
#include "game/support/support_pinata_sweet.h"
#include "game/ui/ui_game.h"
#include "game/ui/ui_system.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_shop/ui_xui_ingame_shop_displaybox_types.h"
#include "game/ui/ui_xui/ui_xui_system.h"
#include "game/ui/ui_xui/ui_xui_types.h"
#include "ml/ml_fpu.h"
#include "ml/ml_types.h"

namespace detip::native::cursor {

namespace {

namespace fpu = ml::fpu;
using avatar::avatarInst_s;
using message_util::Juice;
using pinatajuice::pinatajuiceInst_s;

// ---------------------------------------------------------------------------------------------------------------------
// What the tokens file shares
// ---------------------------------------------------------------------------------------------------------------------

// The tag classes these functions tell apart: an animal, a shop's stand and the other pinatas a marker carries in its
// outer mode (0, 2 and 3), a crate (10), the class the selection gives its own mode (41), the hanging classes held at
// the marker's carry offset, the lamp classes, the classes a carried avatar tells the cursor's move to, and the class
// that matches every class.
constexpr int32_t kClassAnimal = 0;
constexpr int32_t kClassStand = 2;
constexpr int32_t kClassOuter = 3;
constexpr int32_t kClassAlignedA = 5;
constexpr int32_t kClassCrate = 10;
constexpr int32_t kClassMovedA = 13;
constexpr int32_t kClassMovedB = 24;
constexpr int32_t kClassLamp = 27;
constexpr int32_t kClassStore = 41;
constexpr int32_t kClassLamps = 42;
constexpr int32_t kClassAny = 46;

// The class type (util::TagClassType) of the classes that keep away from the tools: they take no transparency.
constexpr int32_t kClassTypeKeepsAway = 1;

// The tag of the lamp of class 27 held like the lamp classes, the class 5 tags that keep to the surface, the two
// shopkeepers whose wares the targets are filtered to, and the coloured paving tags (the disco slabs).
constexpr int32_t kTagLamp = 807;
constexpr int32_t kTagSurfaceA = 1089;
constexpr int32_t kTagSurfaceB = 1090;
constexpr int32_t kTagSurfaceC = 1091;
constexpr int32_t kTagShopkeeperA = 388;
constexpr int32_t kTagShopkeeperB = 394;
constexpr int32_t kTagColouredFirst = 1441;
constexpr int32_t kTagColouredLast = 1446;

// The target search flags a shopkeeper filters to, and the attributes a target falls back to without any.
constexpr uint32_t kSearchShopkeeperA = 0x8800;
constexpr uint32_t kSearchShopkeeperB = 0x404800;
constexpr uint32_t kSearchDefault = 2;

// The crate properties bit of a crate that is a home's (a homed crate unpacks).
constexpr uint32_t kCrateHomed = 0x8;

// The juice owners the marker gives back once it drops what it carries: held by a cursor (8) and bought from a shop
// (15); a juice owned as bought is carried in the placed carry mode.
constexpr int32_t kOwnerCursor = 8;
constexpr int32_t kOwnerBought = 15;

// A juice's session key that marks an avatar kept across scenes (the signed byte -2).
constexpr int8_t kSessionKeyKept = -2;

// The arguments the marker's mode change is given: a recoil (3), carrying (2) and carrying a placed avatar (20), the
// fertiliser shop's (10).
constexpr uint32_t kModeArgumentRecoil = 3;
constexpr uint32_t kModeArgumentCarry = 2;
constexpr uint32_t kModeArgumentCarryPlaced = 20;
constexpr uint32_t kModeArgumentFertiliser = 10;

// The arguments selecting a target passes on: a pinata (6), a crate (1), a homed crate (17) and the store class (19).
constexpr uint32_t kSelectPinata = 6;
constexpr uint32_t kSelectCrate = 1;
constexpr uint32_t kSelectHomedCrate = 17;
constexpr uint32_t kSelectStore = 19;

// The abilities the marker sets: the accessory it shows put on (12) and the cursor tool (194, off while a live reply is
// awaited).
constexpr uint32_t kAbilityAccessory = 12;
constexpr uint32_t kAbilityCursorTool = 194;

// The cursor tool kind a hide may be asked to leave alone (the camera).
constexpr int32_t kToolCamera = 7;

// The accessory tag of none, and the place the accessory's model aid takes for its stats (1).
constexpr int32_t kAccessoryNone = 1;
constexpr int32_t kAccessoryModelPlace = 1;

// The base tag of an animal that wears the default accessory model.
constexpr int32_t kBaseTagDefault = 1;

// The message a carried avatar is told the cursor's move with (objMsgId_Pinata_GetMovePosRot).
constexpr uint32_t kMsgGetMovePosRot = 459;

// The rates and sizes: the blocked placement fade's rate a second (0x821614E4), how high the accessory (0x820E6F80) and
// the crate (0x82152408) are drawn above their token, the crate's alpha (0x820CC434), the seconds a live reply is waited
// for (0x82109684), how high a lamp is carried (0x8212B3DC) and how see through a blocked avatar is made (0x820CC430).
constexpr float kFadeRate = std::bit_cast<float>(0x40600000u);
constexpr float kAccessoryLift = 2.0f;
constexpr float kCrateLift = std::bit_cast<float>(0x41000000u);
constexpr float kCrateAlpha = std::bit_cast<float>(0x3D4CCCCDu);
constexpr float kReplyTimeout = std::bit_cast<float>(0x41700000u);
constexpr float kLampOffset = std::bit_cast<float>(0x40400000u);
constexpr float kBlockedTransparency = std::bit_cast<float>(0x3F19999Au);

// The passes the accessory is drawn in, and the crate's.
constexpr uint32_t kAccessoryPasses[] = {8, 1, 2};
constexpr uint32_t kCratePass = 3;

// The tokens' rotation when made (zeroRot, 0x8211A2EC) and the create arguments of a token (0 and 7).
constexpr ml::mlRot_s kZeroRot = {0.0f, 0.0f, 0.0f};
constexpr uint32_t kTokenCreateA = 0;
constexpr uint32_t kTokenCreateB = 7;

// The eye a marker model is seen from without a camera (mlVecConstOrigin, 0x820EB760).
constexpr ml::mlVec kOrigin = {0.0f, 0.0f, 0.0f};

// The colours the accessory and the crate are drawn in: white (the crate red while blocked) at alpha 100.
constexpr uint8_t kDrawFull = 255;
constexpr uint8_t kDrawBlocked = 0;
constexpr uint8_t kDrawAlpha = 100;
constexpr uint8_t kTintAlpha = 255;

// The accessory colours' blend names (0x82BA6670, constant data of the executable).
constexpr uint32_t kAccessoryColours = 14;
constexpr const char* kColourNames[kAccessoryColours] = {"Default", "Red", "Orange", "Yellow", "Brown", "Pink", "Purple", "Green", "LGreen", "Blue", "LBlue", "Violet", "Black", "White"};

// The accessory models' aid formats (0x8213CD74 and 0x8213CD9C).
constexpr const char kAccessoryDefaultModel[] = "aid_accessorymodel_pinata_default_%s";
constexpr const char kAccessoryAnimalModel[] = "aid_accessorymodel_pinata_avatar_animal_%s_%s";

// The coloured paving's colours (0x82BD67C8, constant data of the executable), by the slab's colour index plus its
// tag's place from 1441.
constexpr uint32_t kTagColours[] = {0x2D3CFFFFu, 0xFF1400FFu, 0x14FF14FFu, 0xFFFF0AFFu, 0xFFFFFFFFu, 0xFF3CFFFFu, 0x05FFFFFFu, 0xFF8C14FFu, 0xAAFF46FFu, 0xFFB464FFu, 0x8CC8FFFFu, 0x6419FFFFu};

// The display boxes: the scene each opens, its class's name and the base class of both (u"XuiScene", 0x82127A3C).
constexpr uint32_t kShopBoxScene = 86;
constexpr uint32_t kCrateBoxScene = 79;
constexpr const char16_t kShopBoxClassName[] = u"ShopDisplayBox";    // 0x8212B52C
constexpr const char16_t kCrateBoxClassName[] = u"CrateDisplayBox";  // 0x8212B54C
constexpr const char16_t kBaseClassName[] = u"XuiScene";

// The open scene's arguments the boxes pass after the cursor (a -1 second).
constexpr uint32_t kOpenNone = 0xFFFFFFFFu;

// The star menu's scene handle while it is shut.
constexpr int32_t kStarMenuShut = -1;

// The session keys a token's colour is picked by (its player's, 0 to 3).
constexpr int8_t kLastColourKey = 3;

// The modes of the marker the target is set in without the select sound.
bool TargetSilentMode(int32_t mode) {
  return mode == kMarkerModePlace || mode == kMarkerModeCarry || mode == kMarkerModeBuyFromShop || mode == kMarkerModeDeliverCrate;
}

// The modes of the marker the target is set in with the select sound.
bool TargetSoundMode(int32_t mode) {
  switch (mode) {
    case kMarkerModeCombined:
    case kMarkerModeHeadCam:
    case kMarkerModeProcessing:
    case kMarkerModeAccessory:
    case kMarkerModeSellToShop:
    case kMarkerModeCallOut:
    case kMarkerModeSelectAccessoryAnimal:
    case kMarkerModeTutorial:
      return true;
    default:
      return false;
  }
}

// The tag class of an avatar, as the signed word the original compares.
int32_t ClassOf(const avatarInst_s* avatar) {
  return static_cast<int32_t>(avatar->_pinata.tagClass);
}

// What a token targets.
avatarInst_s* TokenTarget(avatarInst_s* token) {
  return entity::CursorAvatarOf(token)->target.inst;
}

// The scene's cursors of the marker's cursor's scene.
cursorMain_s* MarkerSceneCursors(cursorMarker_s* marker) {
  return util::SceneCursors(marker->cursor->base.scene);
}

// A colour as the word the models and juices keep it in (red in the top byte, alpha in the low).
uint32_t PackColour(uint8_t red, uint8_t green, uint8_t blue, uint8_t alpha) {
  return (static_cast<uint32_t>(red) << 24) | (static_cast<uint32_t>(green) << 16) | (static_cast<uint32_t>(blue) << 8) | alpha;
}

// stage 1's RaiseTutorialCounts (as cursor_marker_place.cpp has it): a can do count of the marker's scene's set raised,
// with the set's hold count; outside a sub garden the first set, inside one only while the set in use is the first.
void RaiseCanDoForScene(cursorMarker_s* marker, uint32_t offset) {
  const int32_t sub = support::supportSceneIsThisASubGardenScene(marker->cursor->base.scene);
  if (sub != 0 && ui::uiGameCanDoGetCurrentSet() != 1) {
    return;
  }
  marker_util::RaiseCanDo(static_cast<uint32_t>(sub), offset);
}

// ---------------------------------------------------------------------------------------------------------------------
// The marker's models and display boxes
// ---------------------------------------------------------------------------------------------------------------------

// The eye a marker model is shown from: the main camera's, or the origin without one.
const ml::mlVec* ModelView() {
  const cam::camVirt_s* camera = cam::camMainGetWorkspace()->virtCam;
  return camera != nullptr ? &camera->pos : &kOrigin;
}

// The two classes a display box scene needs, looked up the first time one opens (the original's words at 0x83D21628
// and 0x83D21624 for the shop's box, 0x83D1FB1C and 0x83D1FB18 for the crate's).
struct DisplayBoxClasses {
  ui::uiXuiClass_s* own;
  ui::uiXuiClass_s* base;
};

DisplayBoxClasses& ShopBoxClasses() {
  static DisplayBoxClasses classes = {};
  return classes;
}

DisplayBoxClasses& CrateBoxClasses() {
  static DisplayBoxClasses classes = {};
  return classes;
}

// A display box scene opened for the marker's cursor (its classes looked up the first time) and its object kept in
// `slot`. The original leaves its frame's word in the slot when the object is not found; null here.
void OpenDisplayBox(cursorMarker_s* marker, uint32_t sceneId, DisplayBoxClasses& classes, const char16_t* className, Ptr<ui::uiXuiScene_s>* slot) {
  ui::uiXuiSystem_s* system = ui::uiSystemInstGetXuiSystem();
  const uint32_t handle = ui::uiXuiSystemOpenScene(system, sceneId, nullptr, ui::uiSystemInstGetUserIndex(), marker->cursor.get(), 0u, kOpenNone, 0u, 0u, 0u, 0u);
  const uint32_t object = ui::uiXuiHandleManagerGetObj(system->handleManager, handle);
  if (classes.own == nullptr) {
    classes.own = ui::uiXuiFindClass(className);
    classes.base = ui::uiXuiFindClass(kBaseClassName);
  }
  void* box = nullptr;
  ui::uiXuiObjectFromHandle(object, &box);
  *slot = static_cast<ui::uiXuiScene_s*>(box);
}

// A display box's image set to the icon of `aid` (the box keeps the opened texture).
void SetDisplayBoxIcon(ui::uiXuiScene_s* scene, const uint8_t* aid) {
  auto* box = reinterpret_cast<ui::uiShopDisplayBox_s*>(scene);
  const void* texture = asset::assetManOpen_821D1CD0(aid);
  box->unitA = texture;
  ui::uiXuiSystemImageElementSetTexture(box->iconAssistant, texture);
}

// The icon aid of an avatar's stats. The original reads its stats at the guest's low memory without a juice or a unit;
// the aid is left cleared here.
void AvatarIconAid(avatarInst_s* avatar, uint8_t* aid) {
  const pinatajuiceInst_s* juice = avatar != nullptr ? Juice(avatar) : nullptr;
  const stats::statsManagerUnit_s* unit = juice != nullptr ? juice->statsUnit.get() : nullptr;
  const stats::statsCommon_s* stats = unit != nullptr ? unit->common.get() : nullptr;
  if (stats != nullptr) {
    stats::statsCommonGetIconAid(stats, aid);
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// The tokens' looks
// ---------------------------------------------------------------------------------------------------------------------

// The appearance the marker takes (cursorAppearance_s, a raw asset record of 92 bytes) as the marker reads it: per
// token 44 bytes, its wedge colours (from +0; the first word is its one colour), its goal size (+32), its style (+36)
// and whether it takes the one colour (+40); then whether the tokens show their ring (+88). Read through this view so a
// native loader fills one record.
struct TokenAppearance {
  uint8_t colour[4];         // +0x00 the one colour, red first
  uint8_t unknown_04[28];    // +0x04 the rest of the wedge colours
  float goal;                // +0x20
  uint32_t style;            // +0x24
  int32_t oneColour;         // +0x28
};

struct MarkerAppearance {
  TokenAppearance tokens[kMarkerTokens];  // +0x00
  uint32_t ring;                          // +0x58
};

static_assert(sizeof(TokenAppearance) == 44 && sizeof(MarkerAppearance) == sizeof(cursorAppearance_s));

// A token's wedges coloured from its half of the appearance: its one colour, or every wedge's.
void LoadTokenAppearance(cursorMarker_s* marker, avatarInst_s* token, const TokenAppearance* half) {
  const uint32_t carrying = marker_util::CarrierMode(marker) ? 1u : 0u;
  if (half->oneColour != 0) {
    entity::entityAvatarPinataCursorSetWedgeColour(token, PackColour(half->colour[0], half->colour[1], half->colour[2], half->colour[3]), static_cast<int32_t>(carrying));
  } else {
    entity::entityAvatarPinataCursorSetWedgeColours(token, reinterpret_cast<const cursorCookieCutterAppearance_s*>(half), carrying);
  }
}

// A token's ring spun or not (stage 1 calls the spin the ring); without it the ring's turn and its step are cleared.
void SetTokenRing(avatarInst_s* token, uint32_t ring) {
  entity::entityAvatarPinataCursorInst_s* part = entity::CursorAvatarOf(token);
  part->spin = ring;
  if (ring == 0) {
    part->rot.delta = 0.0f;
    part->rot.yaw = 0.0f;
  }
}

// Both of a token's effect flags (its projected texture shown and its light on) set to `shown`, its light only when it
// is shown or the effects are asked for.
void SetTokenShown(avatarInst_s* token, uint32_t shown, bool hiding, uint32_t effects) {
  entity::entityAvatarPinataCursorInst_s* part = entity::CursorAvatarOf(token);
  part->texture->shown = static_cast<int32_t>(shown);
  if (!hiding || effects != 0) {
    part->lightOn = shown;
  }
}

// The colour the second token's colour of the marker is drawn in, from the shared quarter colour by the marker's fade
// (the byte of each channel cut toward zero), alpha 255.
uint32_t BlockedColour(const cursorMarker_s* marker) {
  const float fade = marker->fade;
  const uint8_t* to = marker->colours[kMarkerTokenCarrier];
  const uint8_t* from = cursorMarkerGetQuarterColour();
  const auto toFloat = [](int64_t value) { return static_cast<float>(static_cast<double>(value)); };
  const auto channel = [&](uint32_t c) {
    const float value = toFloat(static_cast<int64_t>(to[c]) - static_cast<int64_t>(from[c])) * fade + toFloat(from[c]);
    return static_cast<uint8_t>(fpu::ConvertToInt64TowardZero(static_cast<double>(value)));
  };
  // The original works green out first, then red and blue.
  const uint8_t green = channel(1);
  const uint8_t red = channel(0);
  const uint8_t blue = channel(2);
  return PackColour(red, green, blue, kTintAlpha);
}

// The avatar's juice and drawn model tinted with the colour (the model's tint words set as a lit paving slab sets them).
void TintModel(avatarInst_s* avatar, uint32_t colour) {
  if (pinatajuiceInst_s* juice = Juice(avatar); juice != nullptr) {
    juice->colour.rgb = colour;
  }
  model::modelInstSetPavingLight(avatar->_model.draw, colour);
}

// cursorTargetSetSearchFlags, inlined: the three flag words, the first 2 when it would be 0.
void SetSearchFlags(cursorTarget_s* target, uint32_t attributes, uint32_t locations, uint32_t ignore) {
  target->searchFlags.attributes = attributes;
  target->searchFlags.ignore = ignore;
  target->searchFlags.locations = locations;
  if (attributes == 0) {
    target->searchFlags.attributes = kSearchDefault;
  }
}

}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// The shop checkout, the cue, and moving the tokens
// ---------------------------------------------------------------------------------------------------------------------

// cursorMarkerShopCheckout(marker): with items marked, the shop's buy (buying, and calling out) or sell checkout run,
// and for a local player the saving's second auto save forced once its first is done (stage 1 calls the two words the
// shop tutorial's). Returns 0 without items, else 1.
uint32_t cursorMarkerShopCheckout(cursorMarker_s* marker) {
  if (marker->shopCount == 0) {
    return 0;
  }
  const int32_t mode = marker->mode;
  if (mode == kMarkerModeBuyFromShop || mode == kMarkerModeCallOut) {
    cursorMarkerShopCheckoutBuy(marker);
  } else if (mode == kMarkerModeSellToShop) {
    cursorMarkerShopCheckoutSell(marker);
  } else {
    return 1;
  }
  scene::scenePinataSavingWorkspace_s* saving = scene::scenePinataSavingGetWorkspace();
  if (player::playerInstIsLocal(marker->shopPlayer) != 0 && saving->autoSaveADone != 0) {
    saving->forceAutoSaveB = 1;
  }
  return 1;
}
DETIP_NATIVE(sub_822D9E78, cursorMarkerShopCheckout);

// mePlaySoundEffect(cue): the cue played once in the active scene at full volume.
void mePlaySoundEffect(const char* cue) {
  app::appScene_s* scene = app::appSceneGetActiveScene();
  const uint32_t token = audio::audioCueIdGetToken(cue);
  scene::sceneSfxOneShotHash(scene, &token, nullptr, nullptr, 1.0f);
}
DETIP_NATIVE(sub_822D9F38, mePlaySoundEffect);

// cursorMarkerSetPosRot(marker, pos, rot): both tokens moved; in a carrying mode the first stays where it is. The set
// message keeps the rotation as a word (its low half in 64 bit) until it is retyped.
void cursorMarkerSetPosRot(cursorMarker_s* marker, const ml::mlVec* pos, const ml::mlRot_s* rot) {
  ml::mlVec kept;
  const ml::mlVec* first = pos;
  if (marker_util::CarrierMode(marker)) {
    avatar::avatarPosGet(marker->tokens[kMarkerTokenFirst], &kept);
    first = &kept;
  }
  support::supportPinataMsg_Send_SetXZ(marker->tokens[kMarkerTokenFirst], first, rot);
  support::supportPinataMsg_Send_SetXZ(marker->tokens[kMarkerTokenCarrier], pos, rot);
}
DETIP_NATIVE(sub_822DB5B8, cursorMarkerSetPosRot);

// cursorMarkerRefocus(marker): the cursor told its target again: the targeted avatar, else the tool's avatar, else the
// first token, with the marker's action group and the cursor's scene type. The message keeps the avatar as a word (its
// low half in 64 bit); the original passes a sixth word of 0 the send does not take.
uint32_t cursorMarkerRefocus(cursorMarker_s* marker) {
  cursorInst_s* cursor = marker->cursor;
  avatarInst_s* target = cursor->target->info.avatar;
  if (target == nullptr) {
    const cursorTool_s* tool = cursor->tool;
    target = tool != nullptr ? tool->avatar.get() : nullptr;
    if (target == nullptr) {
      target = marker->tokens[kMarkerTokenFirst];
    }
  }
  const int32_t sceneType = util::AppSceneType(cursor->base.scene);
  return support::supportPinataMsg_Send_CursorHasNewTargetEx(cursor, target, nullptr, static_cast<uint32_t>(marker->helpMode), static_cast<uint32_t>(sceneType));
}
DETIP_NATIVE(sub_822DB8B8, cursorMarkerRefocus);

// cursorMarkerSyncTarget(marker, target): the target set when the active token (the second in a carrying mode) has
// another. The original returns what it leaves in r3 (the marker, or what the set returned); no caller reads it.
void cursorMarkerSyncTarget(cursorMarker_s* marker, avatarInst_s* avatar) {
  avatarInst_s* token = marker->tokens[marker_util::CarrierMode(marker) ? kMarkerTokenCarrier : kMarkerTokenFirst];
  if (TokenTarget(token) == avatar) {
    return;
  }
  cursorMarker_meSetTarget(marker, avatar);
}
DETIP_NATIVE(sub_822DB940, cursorMarkerSyncTarget);

// cursorMarkerMoveCursorToCarrier(marker): the cursor put where the second token is, facing its way.
void cursorMarkerMoveCursorToCarrier(cursorMarker_s* marker) {
  ml::mlVec pos;
  ml::mlRot_s rot;
  avatar::avatarPosGet(marker->tokens[kMarkerTokenCarrier], &pos);
  avatar::avatarRotGetPYR(marker->tokens[kMarkerTokenCarrier], &rot);
  cursorInstSetPosAndRot(marker->cursor, &pos, &rot, 0u);
}
DETIP_NATIVE(sub_822DB9D8, cursorMarkerMoveCursorToCarrier);

// ---------------------------------------------------------------------------------------------------------------------
// Recoiling, targets and selecting
// ---------------------------------------------------------------------------------------------------------------------

// cursorMarkerRecoil(marker, send, recoil): the path object freed, the marker back to its default mode (Tutorial while
// the tutorial is frozen and not released), the recoil sent for a local cursor when asked, and the ui told.
void cursorMarkerRecoil(cursorMarker_s* marker, uint32_t a, uint32_t b) {
  if (scene::scenePathObject_s* path = marker->pathObject; path != nullptr) {
    path->avatar = nullptr;
    scene::scenePathObjectFree(marker->pathObject);
    marker->pathObject = nullptr;
  }
  cursorMarkerSetMarkerMode(marker, marker_util::DefaultMode(), kModeArgumentRecoil);
  if (marker_util::IsLocal(marker) && a != 0) {
    cursorMarkerNetSyncSendRecoil(marker, b);
  }
  marker_util::NotifyUi();
}
DETIP_NATIVE(sub_822DDD20, cursorMarkerRecoil);

// cursorMarker_meSetActiveTokenTarget(marker, target): the target set on the active token with its sound; when that is
// the first token and it took it, the second follows quietly. Returns what the active token's set returned.
uint32_t cursorMarker_meSetActiveTokenTarget(cursorMarker_s* marker, avatarInst_s* target) {
  avatarInst_s* first = marker->tokens[kMarkerTokenFirst];
  if (cursorMarkerGetActiveToken(marker) != first) {
    return entity::entityAvatarPinataCursorSetTarget(marker->tokens[kMarkerTokenCarrier], target, 1u, 0u);
  }
  const uint32_t taken = entity::entityAvatarPinataCursorSetTarget(first, target, 1u, 0u);
  if (taken != 0) {
    entity::entityAvatarPinataCursorSetTarget(marker->tokens[kMarkerTokenCarrier], target, 0u, 0u);
  }
  return taken;
}
DETIP_NATIVE(sub_822DDDD8, cursorMarker_meSetActiveTokenTarget);

// cursorMarker_meSelectTargetEx(marker, mode, argument): with a target, the marker in the mode (a client that is not
// selecting a corrected target asks the host and waits in Processing, the argument kept), and the ui told for a local
// cursor. Returns 0 without a target, else 1.
uint32_t cursorMarker_meSelectTargetEx(cursorMarker_s* marker, int32_t mode, uint32_t argument) {
  if (TokenTarget(marker->tokens[kMarkerTokenFirst]) == nullptr) {
    return 0;
  }
  uint32_t next = static_cast<uint32_t>(mode);
  if (live::liveSessionInstIsClient(0u) != 0 && *entity::scenecontrol::entitySceneControlPinataNetCorrectGetSelectingTarget() == 0) {
    cursorMarkerNetSyncSendSelectRequest(marker->cursor, static_cast<int32_t>(argument));
    marker->selectArgument = argument;
    next = kMarkerModeProcessing;
  }
  cursorMarkerSetMarkerMode(marker, next, argument);
  if (marker_util::IsLocal(marker)) {
    marker_util::NotifyUi();
  }
  return 1;
}
DETIP_NATIVE(sub_822DE3F8, cursorMarker_meSelectTargetEx);

// cursorMarkerBuySquibsOfFertiliserFromShop(marker, owner, player, price): a local cursor's shop state set to the shop
// (the player who pays, the price, nothing marked), and the marker in the fertiliser shop's mode.
void cursorMarkerBuySquibsOfFertiliserFromShop(cursorMarker_s* marker, void* owner, player::playerInst_s* player, int32_t price) {
  if (marker_util::IsLocal(marker)) {
    marker->shopPlayer = player;
    marker->shop = static_cast<entity::scenecontrol::entitySceneControlPinataSlotMachineInst_s*>(owner);
    marker->shopCost = price;
    marker->shopTotal = 0;
    marker->shopCount = 0;
  }
  cursorMarkerSetMarkerMode(marker, kMarkerModeFertiliserFromShop, kModeArgumentFertiliser);
}
DETIP_NATIVE(sub_822DE970, cursorMarkerBuySquibsOfFertiliserFromShop);

// cursorMarkerDrop(marker, release): what the active token picks up placed where it is (and given back by its cursor or
// shop owner when asked), then the marker recoils and the ui is told. The original recoils a null marker at the guest's
// low memory; natively a null marker only tells the ui. The original returns what the ui's handler returned; no caller
// reads it.
void cursorMarkerDrop(cursorMarker_s* marker, uint32_t release) {
  if (marker != nullptr) {
    pinatajuiceInst_s* juice = Juice(cursorMarkerGetActiveToken(marker));
    avatarInst_s* picker = juice != nullptr ? pinatajuice::pinatajuiceGetPickingUp(juice) : nullptr;
    if (picker != nullptr) {
      ml::mlVec pos;
      ml::mlRot_s rot;
      avatar::avatarPosGet(picker, &pos);
      avatar::avatarRotGetPYR(picker, &rot);
      pinataobj::pinataobjPlaceHere(picker, &pos, &rot);
      if (release != 0) {
        const int32_t owner = support::supportPinataMsg_Send_GetOwner(picker);
        if (owner == kOwnerCursor || owner == kOwnerBought) {
          support::supportPinataMsg_Send_SetOwner(picker, 0);
        }
      }
    }
    cursorMarkerRecoil(marker, 0u, 0u);
  }
  marker_util::NotifyUi();
}
DETIP_NATIVE(sub_822DF000, cursorMarkerDrop);

// cursorMarkerGetActiveToken(marker): the token in use: the second in Outer, PackCrate, UnpackCrate, UnpackCrateRemote
// and Store, else the first.
avatarInst_s* cursorMarkerGetActiveToken(cursorMarker_s* marker) {
  const int32_t mode = marker->mode;
  const bool second = mode == kMarkerModeOuter || mode == kMarkerModePackCrate || mode == kMarkerModeUnpackCrate || mode == kMarkerModeUnpackCrateRemote || mode == kMarkerModeStore;
  return marker->tokens[second ? kMarkerTokenCarrier : kMarkerTokenFirst];
}
DETIP_NATIVE(sub_822DF958, cursorMarkerGetActiveToken);

// cursorMarkerGetPickedUp(marker): what the active token picks up, null without a marker or a juice.
avatarInst_s* cursorMarkerGetPickedUp(cursorMarker_s* marker) {
  if (marker == nullptr) {
    return nullptr;
  }
  pinatajuiceInst_s* juice = Juice(cursorMarkerGetActiveToken(marker));
  if (juice == nullptr) {
    return nullptr;
  }
  return pinatajuice::pinatajuiceGetPickingUp(juice);
}
DETIP_NATIVE(sub_822DF9D0, cursorMarkerGetPickedUp);

// cursorMarker_meShouldSendMoveOutOfWayMessageCandidate(marker, avatar): any avatar but a decoy.
uint32_t cursorMarker_meShouldSendMoveOutOfWayMessageCandidate([[maybe_unused]] cursorMarker_s* marker, avatarInst_s* avatar) {
  return support::supportPinataObjIsDecoy(avatar) == 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_822E05A0, cursorMarker_meShouldSendMoveOutOfWayMessageCandidate);

// cursorMarkerIsCarrying(marker): whether the marker's mode carries something: Place, Carry, Outer, HeadCam, MindMeld,
// DeliverCrate, PackCrate, UnpackCrate, CallOut and Store.
uint32_t cursorMarkerIsCarrying(cursorMarker_s* marker) {
  switch (marker->mode) {
    case kMarkerModePlace:
    case kMarkerModeCarry:
    case kMarkerModeOuter:
    case kMarkerModeHeadCam:
    case kMarkerModeMindMeld:
    case kMarkerModeDeliverCrate:
    case kMarkerModePackCrate:
    case kMarkerModeUnpackCrate:
    case kMarkerModeCallOut:
    case kMarkerModeStore:
      return 1;
    default:
      return 0;
  }
}
DETIP_NATIVE(sub_822E0938, cursorMarkerIsCarrying);

// cursorMarkerCloseStarMenu(marker): the star menu's scene played back out of its transition, and forgotten.
void cursorMarkerCloseStarMenu(cursorMarker_s* marker) {
  if (marker->starMenuScene == kStarMenuShut) {
    return;
  }
  ui::uiXuiHandleManager_s* manager = ui::uiSystemInstGetXuiSystem()->handleManager;
  const uint32_t scene = ui::uiXuiHandleManagerGetObj(manager, static_cast<uint32_t>(marker->starMenuScene));
  if (scene != 0) {
    ui::uiXuiSceneInterruptTransitions(scene);
    ui::uiXuiScenePlayBackFromTransition(scene);
  }
  marker->starMenuScene = kStarMenuShut;
}
DETIP_NATIVE(sub_822E09B8, cursorMarkerCloseStarMenu);

// _cursorMarkerDropCrateAvatar(marker, crate, avatar): the avatar (what the marker carries without one) put down; the
// host undoes its unpacking from the crate (the unit before those still unpacked), anyone else removes it. The original
// passes the put down a 1 it does not read.
void _cursorMarkerDropCrateAvatar(cursorMarker_s* marker, avatarInst_s* crate, avatarInst_s* avatar) {
  const uint32_t count = entity::CrateOf(crate)->storage.numOfObj;
  avatarInst_s* dropped = avatar != nullptr ? avatar : cursorMarkerGetPickedUp(marker);
  if (dropped == nullptr) {
    return;
  }
  support::supportPinataPickUpPutMeDownBoth(dropped, 0u);
  if (live::liveSessionInstIsHosting(0u) != 0) {
    entity::entityAvatarPinataCrateStorageUndo(crate, count - marker->shopCount - 1u);
    return;
  }
  scene::sceneAvatarRemoveInstX(dropped);
}
DETIP_NATIVE(sub_822E0D00, _cursorMarkerDropCrateAvatar);

// cursorMarkerTickBlockedPlacementColours(marker): the blocked placement fade risen by 3.5 a second until past 1 (then
// falling), or fallen to 0 (then rising), by the active token's step.
void cursorMarkerTickBlockedPlacementColours(cursorMarker_s* marker) {
  if (marker->fadeRising != 0) {
    const avatarInst_s* token = cursorMarkerGetActiveToken(marker);
    const float fade = marker->fade + token->_timer.secs * kFadeRate;
    marker->fade = fade;
    if (fade > 1.0f) {
      marker->fadeRising = 0;
    }
    return;
  }
  const float fade = marker->fade;
  if (!(fade > 0.0f)) {
    return;
  }
  const avatarInst_s* token = cursorMarkerGetActiveToken(marker);
  const float next = fade - token->_timer.secs * kFadeRate;
  marker->fade = next;
  if (!(next > 0.0f)) {
    marker->fade = 0.0f;
    marker->fadeRising = 1;
  }
}
DETIP_NATIVE(sub_822E0D88, cursorMarkerTickBlockedPlacementColours);

// ---------------------------------------------------------------------------------------------------------------------
// The accessory, the tokens made, the scene's end and the target set
// ---------------------------------------------------------------------------------------------------------------------

// cursorMarker_meInitAccessory(marker, tag, colour, given, price): the accessory of the tag set up on the marker (shown,
// off any target, not worn): its model made from its stats' model (tinted by the colour when there is one), and its
// journal entry unlocked. The stats' use count is dropped. Without a unit the original reads its model name and drops
// the count at the guest's low memory (natively the name is empty and no count drops), and for a colour past White it
// reads its blend name past the table (natively none).
void cursorMarker_meInitAccessory(cursorMarker_s* marker, int32_t tag, uint32_t amount, uint32_t a, int32_t value) {
  stats::statsManagerUnit_s* unit = stats::meLoadStats(tag);
  const stats::statsCommon_s* stats = unit != nullptr ? unit->common.get() : nullptr;
  char modelTag[stats::kAidTextSize] = {};
  uint8_t aid[asset::kAidSize];
  if (stats != nullptr) {
    stats::statsAvatarAccessoryGetModelAid(stats::StatsAs<stats::statsAvatarAccessory_s>(stats), kAccessoryModelPlace, modelTag);
  }
  cursorMarkerAccessory_s& accessory = marker->accessory;
  accessory.colour = static_cast<int32_t>(amount);
  accessory.price = value;
  accessory.off = 1;
  accessory.worn = 0;
  accessory.tag = tag;
  accessory.shown = 1;
  accessory.given = a;
  asset::statsCommonGetStatsAidFromTag(modelTag, aid);
  model::modelInst_s* model = gl::glModelMake(aid, 1u);
  accessory.model = model;
  if (amount != 0) {
    const char* name = amount < kAccessoryColours ? kColourNames[amount] : nullptr;
    gl::glModelSetColourDisplacementBlendByName(model, name, 1.0f);
  }
  if (unit != nullptr) {
    unit->refCount -= 1;
  }
  support::supportPinataMsg_Send_JournalEntryUnlock(marker->accessory.tag);
}
DETIP_NATIVE(sub_822DFD28, cursorMarker_meInitAccessory);

namespace {

// The colour of the cursor's player in the description (session keys below 0 take player 0, above 3 player 3).
const uint8_t* PlayerColour(const cursorMarkerDesc_s* desc, int8_t key) {
  const int8_t player = key < 0 ? 0 : (std::min(key, kLastColourKey));
  return desc->playerColours[player];
}

}  // namespace

// cursorMarker_meCreateTokenAvatar(marker, scene, out, tag, desc): a token avatar of the tag made at the cursor (its
// bundles held while it is made, the garden budget asked about it), its projected texture set up, its colour the
// cursor's player's from the description, given the cursor's surface monitor, and added to the cursor's target list and
// the scene's first ignore list. The original reads the ignore list at the guest's low memory without a scene; natively
// it is not added then.
void cursorMarker_meCreateTokenAvatar(cursorMarker_s* marker, app::appScene_s* scene, Ptr<avatarInst_s>* out, int32_t tag, const cursorMarkerDesc_s* desc) {
  char stats[stats::kAidTextSize];
  uint8_t aid[asset::kAidSize];
  asset::assetDbPackageManagerLoadUnit_s unit;
  stats::statsCommonGetStatsAidFromTag(tag, stats);
  asset::statsCommonGetStatsAidFromTag(stats, aid);
  asset::assetDbPackageManagerInitLoadUnit(&unit);
  asset::assetDbPackageManagerLoadBundlesX(aid, &unit, 1u, 0);
  const int32_t kind = support::supportPinataTagClassify(tag);
  garden::gardenBudgetGetIsTagAvailable(tag, kind);
  // The original leaves a string address in the create's unused word.
  avatarInst_s* token = spawn::spawn_supportPinataCreateGeneralEx(scene, &marker->cursor->position, &kZeroRot, tag, kTokenCreateA, kTokenCreateB, 1.0f, 1.0f);
  *out = token;
  entity::entityAvatarPinataCursorProjectedTextureInit(token, marker->cursor);
  const uint8_t* colour = PlayerColour(desc, marker->cursor->sessionKey);
  entity::entityAvatarPinataCursorInst_s* part = entity::CursorAvatarOf(*out);
  part->drawColour = {colour[0], colour[1], colour[2], colour[3]};
  entity::CursorAvatarOf(*out)->surfaceMonitor = marker->cursor->surfaceMonitor;
  asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&unit);
  // The original passes the list's add a position and two floats of 0 it does not take.
  cursorTargetListAddAvatarToHead(marker->cursor->targetList, *out, marker->cursor);
  if (cursorMain_s* cursors = util::SceneCursors(scene); cursors != nullptr) {
    cursorTargetListAddAvatarToHead(cursors->ignoreLists[0], *out, marker->cursor);
  }
}
DETIP_NATIVE(sub_822D9FA8, cursorMarker_meCreateTokenAvatar);

// cursorMarkerEndOfScene(marker): at the scene's end the marker marked ended and back to its default mode, the avatars
// it lifted out of the way let go of their tint (the list emptied), and what it carries removed unless it is kept
// across scenes. Like the original, only the carried avatar's query takes a null marker.
void cursorMarkerEndOfScene(cursorMarker_s* marker) {
  avatarInst_s* picked = cursorMarkerGetPickedUp(marker);
  const bool remove = picked != nullptr && static_cast<int8_t>(Juice(picked)->sessionKey) != kSessionKeyKept;
  marker->ended = 1;
  cursorMarkerSetMarkerMode(marker, marker_util::DefaultMode(), kModeArgumentRecoil);
  auto* const end = reinterpret_cast<Ptr<avatarInst_s>*>(marker->lifted.top.get());
  for (auto* entry = reinterpret_cast<Ptr<avatarInst_s>*>(marker->lifted.base.get()); entry < end; ++entry) {
    avatarInst_s* avatar = *entry;
    if (avatar->_model.draw != nullptr) {
      model::modelInstClearPavingLight(avatar->_model.draw);
    }
  }
  uint8_t* const first = marker->lifted.base;
  marker->lifted.listSize = 0;
  marker->lifted.top = first;
  if (picked != nullptr && remove) {
    scene::sceneAvatarRemoveInstX(picked);
  }
}
DETIP_NATIVE(sub_822DA650, cursorMarkerEndOfScene);

// cursorMarker_meSetTarget(marker, target): the target (what the marker carries without one) given to the token of the
// marker's mode: the second in the carrying modes; the first otherwise, with its sound in the plain modes, the second
// following it when it took it. Returns what the token's set returned, 0 in the modes with no target.
uint32_t cursorMarker_meSetTarget(cursorMarker_s* marker, avatarInst_s* target) {
  if (target == nullptr) {
    target = cursorMarkerGetPickedUp(marker);
  }
  const int32_t mode = marker->mode;
  if (marker_util::CarrierMode(marker)) {
    return entity::entityAvatarPinataCursorSetTarget(marker->tokens[kMarkerTokenCarrier], target, 1u, 0u);
  }
  uint32_t sounds;
  if (TargetSilentMode(mode)) {
    sounds = 0;
  } else if (TargetSoundMode(mode)) {
    sounds = 1;
  } else {
    return 0;
  }
  const uint32_t taken = entity::entityAvatarPinataCursorSetTarget(marker->tokens[kMarkerTokenFirst], target, sounds, 0u);
  if (taken != 0) {
    entity::entityAvatarPinataCursorSetTarget(marker->tokens[kMarkerTokenCarrier], target, 0u, 0u);
  }
  return taken;
}
DETIP_NATIVE(sub_822DDE48, cursorMarker_meSetTarget);

// native only: the rings opened to a size round something that is no target of the game's, a mod's avatar the cursor is on
// (modding/avatars/interact.h), in the modes the marker sets a target in. `start` plays the effect and the select sound as
// for a new target; the size is given again each tick, as the marker's looks set it too.
void cursorMarkerOpenRings(cursorMarker_s* marker, float size, bool start) {
  const bool sounds = TargetSoundMode(marker->mode);
  if (!sounds && !TargetSilentMode(marker->mode)) {
    return;
  }
  for (const uint32_t token : {kMarkerTokenFirst, kMarkerTokenCarrier}) {
    avatarInst_s* const ring = marker->tokens[token];
    entity::entityAvatarPinataCursorInst_s* const part = entity::CursorAvatarOf(ring);
    if (part->target.inst != nullptr) {
      continue;
    }
    part->size.target = size;
    if (start) {
      entity::entityAvatarPinataCursor_meStopFx(ring);
      part->target.owner = sounds && token == kMarkerTokenFirst ? 1u : 0u;
      entity::entityAvatarPinataCursor_meStartFx(ring);
    }
  }
}

// native only: the rings closed again, as when a target goes.
void cursorMarkerCloseRings(cursorMarker_s* marker) {
  for (avatarInst_s* const ring : marker->tokens) {
    entity::entityAvatarPinataCursorInst_s* const part = entity::CursorAvatarOf(ring);
    if (part->target.inst == nullptr) {
      part->target.owner = 0;
      entity::entityAvatarPinataCursor_meGetTargetWaistSize(ring, 0);
      entity::entityAvatarPinataCursor_meStopFx(ring);
    }
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// Hiding, drawing and the display boxes
// ---------------------------------------------------------------------------------------------------------------------

// cursorMarkerHide(marker, hide, effects, keepWithTool): the tokens hidden (their effects stopped; the ui game's hidden
// count raised for the scene) or shown again (their effects started for a target, the scene's can do hold given back),
// unless they are so already or, when asked, while the camera tool is in hand.
void cursorMarkerHide(cursorMarker_s* marker, uint32_t hide, uint32_t effects, uint32_t keepWithTool) {
  if (keepWithTool != 0) {
    const cursorTool_s* tool = marker->cursor->tool;
    if (tool != nullptr && tool->type == kToolCamera) {
      return;
    }
  }
  if (static_cast<int32_t>(hide) == marker->hidden) {
    return;
  }
  const bool hiding = hide != 0;
  const uint32_t shown = hiding ? 0u : 1u;
  avatarInst_s* first = marker->tokens[kMarkerTokenFirst];
  SetTokenShown(first, shown, hiding, effects);
  if (hiding) {
    entity::entityAvatarPinataCursor_meStopFx(first);
  } else if (TokenTarget(first) != nullptr) {
    entity::entityAvatarPinataCursor_meStartFx(first);
  }
  avatarInst_s* second = marker->tokens[kMarkerTokenCarrier];
  SetTokenShown(second, shown, hiding, effects);
  if (hiding) {
    entity::entityAvatarPinataCursor_meStopFx(second);
    RaiseCanDoForScene(marker, marker_util::kCanDoHidden);
    marker->hidden = static_cast<int32_t>(hide);
    marker->hideHeld = 1;
    return;
  }
  if (TokenTarget(second) != nullptr) {
    entity::entityAvatarPinataCursor_meStartFx(second);
  }
  ui::uiGameCanDoReleaseForScene88(marker->cursor->base.scene);
  marker->hidden = static_cast<int32_t>(hide);
  marker->hideHeld = 0;
}
DETIP_NATIVE(sub_822DEC78, cursorMarkerHide);

// cursorMarker_meDrawAccessory(marker): an accessory off its target drawn faded 2 above the active token, seen from the
// first token's basis, in three passes.
void cursorMarker_meDrawAccessory(cursorMarker_s* marker) {
  if (marker->accessory.off == 0) {
    return;
  }
  avatarInst_s* token = cursorMarkerGetActiveToken(marker);
  ml::mlVec pos;
  ml::mlRot_s rot;
  avatar::avatarPosGet(token, &pos);
  pos.y += kAccessoryLift;
  avatar::avatarRotGetPYR(token, &rot);
  model::modelInst_s* model = marker->accessory.model;
  model::modelInstSetOwnColour(model, PackColour(kDrawFull, kDrawFull, kDrawFull, kDrawAlpha));
  gl::glModelSetAllVisible(marker->accessory.model, &marker->tokens[kMarkerTokenFirst]->_mtx.basis, 0u, ModelView());
  for (const uint32_t pass : kAccessoryPasses) {
    gl::glModelDrawPYR(marker->accessory.model, &pos, &rot, 1.0f, pass, 0u);
  }
}
DETIP_NATIVE(sub_822DFDF8, cursorMarker_meDrawAccessory);

// cursorMarker_meDrawCrate(marker): the carried crate drawn faint 8 above the second token, red while it may not go down
// there.
void cursorMarker_meDrawCrate(cursorMarker_s* marker) {
  avatarInst_s* carrier = marker->tokens[kMarkerTokenCarrier];
  ml::mlVec pos;
  ml::mlRot_s rot;
  avatar::avatarPosGet(carrier, &pos);
  pos.y += kCrateLift;
  avatar::avatarRotGetPYR(marker->tokens[kMarkerTokenCarrier], &rot);
  const uint8_t green = marker->crateBlocked != 0 ? kDrawBlocked : kDrawFull;
  model::modelInstSetOwnColour(marker->crateModel, PackColour(kDrawFull, green, green, kDrawAlpha));
  gl::glModelSetAllVisible(marker->crateModel, &marker->tokens[kMarkerTokenCarrier]->_mtx.basis, 0u, ModelView());
  gl::glModelDrawPYR(marker->crateModel, &pos, &rot, kCrateAlpha, kCratePass, 0u);
}
DETIP_NATIVE(sub_822DFF28, cursorMarker_meDrawCrate);

// cursorMarkerInitShopDisplayBox(marker): the shop's display box opened, its icon the shopkeeper's stats' (or, without
// a shop, the icon of the shop keeper of the cursor's player's slot).
void cursorMarkerInitShopDisplayBox(cursorMarker_s* marker) {
  OpenDisplayBox(marker, kShopBoxScene, ShopBoxClasses(), kShopBoxClassName, &marker->shopBox);
  uint8_t aid[asset::kAidSize] = {};
  entity::scenecontrol::entitySceneControlPinataSlotMachineInst_s* shop = marker->shop;
  if (shop != nullptr) {
    AvatarIconAid(shop->lottie, aid);
  } else {
    support::supportPinataShopGetShopKeeperIconAid(static_cast<uint32_t>(message_util::GiftSlot(marker->cursor)), aid);
  }
  SetDisplayBoxIcon(marker->shopBox, aid);
}
DETIP_NATIVE(sub_822E0030, cursorMarkerInitShopDisplayBox);

// cursorMarkerInitCrateDisplayBox(marker): the crate's display box opened, its icon that of what picked the first
// token's juice up.
void cursorMarkerInitCrateDisplayBox(cursorMarker_s* marker) {
  OpenDisplayBox(marker, kCrateBoxScene, CrateBoxClasses(), kCrateBoxClassName, &marker->crateBox);
  avatarInst_s* picked = pinatajuice::pinatajuiceGetPickedUp(Juice(marker->tokens[kMarkerTokenFirst]));
  uint8_t aid[asset::kAidSize] = {};
  AvatarIconAid(picked, aid);
  SetDisplayBoxIcon(marker->crateBox, aid);
}
DETIP_NATIVE(sub_822E0190, cursorMarkerInitCrateDisplayBox);

// cursorMarkerSetWaitingForLiveReply(marker, waiting, request): while the host's reply is awaited both tokens lose the
// cursor tool ability, the ui game's wait count of the set in use is raised (lowered once it comes, for the first two
// sets only) and the request is kept; either way the wait starts over at 15 seconds.
void cursorMarkerSetWaitingForLiveReply(cursorMarker_s* marker, uint32_t waiting, uint32_t a) {
  if (static_cast<int32_t>(waiting) == marker->busy) {
    return;
  }
  marker->busy = static_cast<int32_t>(waiting);
  const uint32_t ability = waiting != 0 ? 0u : 1u;
  support::supportPinataMsg_Send_AbilityModify(marker->tokens[kMarkerTokenCarrier], kAbilityCursorTool, ability);
  support::supportPinataMsg_Send_AbilityModify(marker->tokens[kMarkerTokenFirst], kAbilityCursorTool, ability);
  const uint32_t set = static_cast<uint32_t>(ui::uiGameCanDoGetCurrentSet());
  if (set == 0 || set == 1) {
    if (waiting != 0) {
      marker_util::RaiseCanDo(set, marker_util::kCanDoWaitReply);
    } else {
      marker_util::LowerCanDo(set, marker_util::kCanDoWaitReply);
    }
  }
  if (waiting != 0) {
    marker->waitRequest = a;
  }
  marker->waitTime = kReplyTimeout;
}
DETIP_NATIVE(sub_822E05D0, cursorMarkerSetWaitingForLiveReply);

// ---------------------------------------------------------------------------------------------------------------------
// Carrying: the offset, the surface flags and the cursor's deflection
// ---------------------------------------------------------------------------------------------------------------------

// _cursorMarkerGetPickingUpOffset(marker, avatar): how high a carried avatar is held: the marker's carry offset for the
// classes that hang from it, 3 for a lamp (tag 807 of class 27, or a class 42 tag with lamps), else 0.
float _cursorMarkerGetPickingUpOffset(cursorMarker_s* marker, avatarInst_s* avatar) {
  bool lamp = false;
  switch (ClassOf(avatar)) {
    case 7:
    case 16:
    case 17:
    case 21:
    case 25:
    case 28:
    case 35:
    case 36:
      return marker->carryOffset;
    case kClassLamp:
      lamp = avatar->_pinata.tag == kTagLamp;
      break;
    case kClassLamps:
      lamp = support::supportPinataTagGetNumberOfLamps(avatar->_pinata.tag) != 0;
      break;
    default:
      break;
  }
  return lamp ? kLampOffset : 0.0f;
}
DETIP_NATIVE(sub_822E0A30, _cursorMarkerGetPickingUpOffset);

// _cursorMarkerSetCarrySurfaceFlags(marker, avatar, fallback): whether a carried avatar keeps to the surface and aligns
// to it, by its class (and tag): an animal keeps to it and aligns by its juice's runtime flag (bit 9); the hanging and
// placed classes (and the class 5 surface tags, the class 42 tags with lamps) both; class 2 keeps to it only; the rest
// take the fallback without aligning. Other class 5 tags leave both as they are.
void _cursorMarkerSetCarrySurfaceFlags(cursorMarker_s* marker, avatarInst_s* avatar, uint32_t fallback) {
  uint32_t surface = fallback;
  uint32_t aligned = 0;
  switch (ClassOf(avatar)) {
    case kClassAnimal:
      marker->carrySurface = 1;
      marker->carryAligned = (Juice(avatar)->runtime.hasFlagsTo >> 9) & 1u;
      return;
    case kClassStand:
      surface = 1;
      break;
    case kClassAlignedA: {
      const int32_t tag = avatar->_pinata.tag;
      if (tag != kTagSurfaceB && tag != kTagSurfaceA && tag != kTagSurfaceC) {
        return;
      }
      surface = 1;
      aligned = 1;
      break;
    }
    case 7:
    case kClassCrate:
    case 12:
    case 16:
    case 17:
    case 19:
    case 21:
    case 25:
    case 28:
    case 35:
    case 36:
      surface = 1;
      aligned = 1;
      break;
    case kClassLamps:
      if (support::supportPinataTagGetNumberOfLamps(avatar->_pinata.tag) != 0) {
        surface = 1;
        aligned = 1;
      }
      break;
    default:
      break;
  }
  marker->carrySurface = surface;
  marker->carryAligned = aligned;
}
DETIP_NATIVE(sub_822E0B58, _cursorMarkerSetCarrySurfaceFlags);

// cursorMarkerGetEverythingBrentNeedsForCursorDeflection(marker, pos, dest, size, carrySize): where the cursor is and
// where it is heading (the first token's place while in Outer, the cursor's position heading there; a couch cursor's
// own position stands for both), and the two tokens' sizes. Returns whether it stays put. Like the original, the copy
// and the compare take both positions.
uint32_t cursorMarkerGetEverythingBrentNeedsForCursorDeflection(cursorMarker_s* marker, ml::mlVec* pos, ml::mlVec* dest, float* size, float* carrySize) {
  cursorInst_s* cursor = marker->cursor;
  const bool outer = marker->mode == kMarkerModeOuter;
  bool copy = true;
  if (cursor->couch != 0) {
    if (outer) {
      avatar::avatarPosGet(marker->tokens[kMarkerTokenFirst], pos);
      copy = false;
      if (dest != nullptr) {
        const cursorInst_s* now = marker->cursor;
        *dest = now->position;
      }
    } else if (pos != nullptr) {
      *pos = cursor->position;
    }
  } else if (outer) {
    avatar::avatarPosGet(marker->tokens[kMarkerTokenFirst], pos);
    cursor_meUpdatePosition(marker->cursor, dest);
    copy = false;
  } else {
    cursor_meUpdatePosition(cursor, pos);
  }
  if (copy) {
    *dest = *pos;
  }
  const float first = entity::CursorAvatarOf(marker->tokens[kMarkerTokenFirst])->size.current;
  *carrySize = entity::CursorAvatarOf(marker->tokens[kMarkerTokenCarrier])->size.current;
  *size = first;
  const bool same = pos->x == dest->x && pos->y == dest->y && pos->z == dest->z;
  return same ? 1u : 0u;
}
DETIP_NATIVE(sub_822E0E48, cursorMarkerGetEverythingBrentNeedsForCursorDeflection);

// ---------------------------------------------------------------------------------------------------------------------
// The marker's appearance and the move it lets what it carries make
// ---------------------------------------------------------------------------------------------------------------------

// cursorMarkerSetAppearance(marker, appearance, load): the tokens' wedge colours (loaded when asked, the carrying look in
// a carrying mode), goal sizes, styles and rings set from the appearance.
void cursorMarkerSetAppearance(cursorMarker_s* marker, const cursorAppearance_s* appearance, uint32_t load) {
  const auto* look = reinterpret_cast<const MarkerAppearance*>(appearance);
  if (load != 0) {
    LoadTokenAppearance(marker, marker->tokens[kMarkerTokenFirst], &look->tokens[kMarkerTokenFirst]);
    LoadTokenAppearance(marker, marker->tokens[kMarkerTokenCarrier], &look->tokens[kMarkerTokenCarrier]);
  }
  const float carrierGoal = look->tokens[kMarkerTokenCarrier].goal;
  entity::CursorAvatarOf(marker->tokens[kMarkerTokenFirst])->size.target = look->tokens[kMarkerTokenFirst].goal;
  entity::CursorAvatarOf(marker->tokens[kMarkerTokenCarrier])->size.target = carrierGoal;
  const uint32_t style = look->tokens[kMarkerTokenFirst].style;
  const uint32_t carrierStyle = look->tokens[kMarkerTokenCarrier].style;
  entity::CursorAvatarOf(marker->tokens[kMarkerTokenFirst])->alpha.forceMax = style;
  entity::CursorAvatarOf(marker->tokens[kMarkerTokenCarrier])->alpha.forceMax = carrierStyle;
  avatarInst_s* first = marker->tokens[kMarkerTokenFirst];
  const uint32_t ring = look->ring;
  marker->showRing = ring;
  SetTokenRing(first, ring);
  SetTokenRing(marker->tokens[kMarkerTokenCarrier], marker->showRing);
}
DETIP_NATIVE(sub_822DEAD0, cursorMarkerSetAppearance);

// cursorMarkerMove(marker, dest, rot, outDest, outRot, moved): in Place, Carry, BuyFromShop and (carrying) UnpackCrate a
// local cursor's carried avatar of classes 13, 24, 27 or 42 is asked where the cursor's move takes it (message 459:
// the destination and rotation, where to put the answer, and whether it moved), which may change it. The message keeps
// the guest's layout of the body's call message (pinataactor_body_types.h): the avatar as a word (its low half in 64
// bit) and the five arguments as pointer slots.
void cursorMarkerMove(cursorMarker_s* marker, const ml::mlVec* dest, const ml::mlRot_s* rot, ml::mlVec* outDest, ml::mlRot_s* outRot, uint32_t moved) {
  switch (marker->mode) {
    case kMarkerModeUnpackCrate:
      if (cursorMarkerGetPickedUp(marker) == nullptr) {
        return;
      }
      break;
    case kMarkerModePlace:
    case kMarkerModeCarry:
    case kMarkerModeBuyFromShop:
      break;
    default:
      return;
  }
  avatarInst_s* picked = cursorMarkerGetPickedUp(marker);
  if (picked == nullptr || !marker_util::IsLocal(marker)) {
    return;
  }
  switch (ClassOf(picked)) {
    case kClassMovedA:
    case kClassMovedB:
    case kClassLamp:
    case kClassLamps:
      break;
    default:
      return;
  }
  pinataactor::pinataactorBodyCallMethodMsg_s msg{};
  obj::objMsgInit(&msg.msg, kMsgGetMovePosRot);
  msg.unknown_04 = util::AddressWord(picked);
  msg.args[0] = const_cast<ml::mlVec*>(dest);
  msg.args[1] = outDest;
  msg.args[2] = const_cast<ml::mlRot_s*>(rot);
  msg.args[3] = outRot;
  msg.args[4] = reinterpret_cast<void*>(static_cast<uintptr_t>(moved));
  msg.result = 0;
  obj::objInstSendMsg(&picked->objectInstance, &msg.msg);
}
DETIP_NATIVE(sub_822DB408, cursorMarkerMove);

// ---------------------------------------------------------------------------------------------------------------------
// The accessory's target, selecting a target, carrying and the tint
// ---------------------------------------------------------------------------------------------------------------------

// cursorMarker_meSetTargetAccessory(marker, target, previous): the accessory the marker shows tried on the target (the
// previous target's taken off unless it wore it already). It goes on when the target is an animal with a model for it
// (the default one, or one for its animal's base tag), a place to wear it and the accessory alone in that place; the
// active token is then aimed at the target and its accessory ability set. Without a target the token is aimed at
// nothing and the accessory is off. Returns what aiming the token returned, or 0. The original passes the removal a 0
// it does not take.
uint32_t cursorMarker_meSetTargetAccessory(cursorMarker_s* marker, avatarInst_s* target, avatarInst_s* previous) {
  cursorMarkerAccessory_s& accessory = marker->accessory;
  if (accessory.shown == 0) {
    return 0;
  }
  if (previous != nullptr && accessory.worn == 0) {
    pinataactor::pinataactorAccessoryRemove(previous, accessory.tag);
  }
  if (target == nullptr) {
    const uint32_t aimed = cursorMarker_meSetActiveTokenTarget(marker, nullptr);
    accessory.worn = 0;
    accessory.off = 1;
    support::supportPinataMsg_Send_AbilityModify(cursorMarkerGetActiveToken(marker), kAbilityAccessory, 0u);
    return aimed;
  }
  const int32_t tag = accessory.tag;
  const int32_t targetTag = target->_pinata.tag;
  stats::statsManagerUnit_s* unit = stats::meLoadStats(tag);
  if (unit == nullptr) {
    return 0;
  }
  bool hasModel = false;
  const stats::statsCommon_s* stats = unit->common;
  if (stats != nullptr && support::supportPinataTagClassify(targetTag) == kClassAnimal) {
    char printed[stats::kAidTextSize];
    uint8_t aid[asset::kAidSize];
    const int32_t base = support::supportPinataAnimalGetBaseTag(targetTag);
    if (base == kBaseTagDefault) {
      asset::assetIdPrintf(printed, kAccessoryDefaultModel, stats->name);
    } else {
      const char* animal = support::supportPinataTagGetResourceName(modding::accessories::WornBySpecies(base));
      asset::assetIdPrintf(printed, kAccessoryAnimalModel, animal, stats->name);
    }
    asset::statsCommonGetStatsAidFromTag(printed, aid);
    hasModel = asset::assetDbExists(aid) != 0;
  }
  unit->refCount -= 1;
  if (!hasModel || support::supportPinataAccessoryGetAccessoryPos(targetTag, tag) == 0) {
    return 0;
  }
  const int32_t current = accessory.tag;
  if (current == kAccessoryNone || pinataactor::pinataactorAccessoryGetAccessoryInSamePos(target, current, 0) != 1) {
    return 0;
  }
  const uint32_t aimed = cursorMarker_meSetActiveTokenTarget(marker, target);
  pinataactor::pinataactorAccessoryAddEx(target, current, 0.0f, 1.0f, 0u, 1u, accessory.colour);
  accessory.off = 0;
  support::supportPinataMsg_Send_AbilityModify(cursorMarkerGetActiveToken(marker), kAbilityAccessory, 1u);
  return aimed;
}
DETIP_NATIVE(sub_822DDF88, cursorMarker_meSetTargetAccessory);

// _cursorMarkerSelectTarget(marker): the marker's mode set for what its first token points at, unless the cursor
// ignores it or another cursor directs it: an animal or an outer class Outer (a shopkeeper's stand also filters the
// cursor's targets to its wares), a crate PackCrate, or UnpackCrate (UnpackCrateRemote for another box's cursor) when it
// is a home's, class 41 Store, anything else Outer with the marker's action group. Returns what selecting returned, or 0.
uint32_t _cursorMarkerSelectTarget(cursorMarker_s* marker) {
  avatarInst_s* target = TokenTarget(marker->tokens[kMarkerTokenFirst]);
  if (target == nullptr) {
    return 0;
  }
  cursorInst_s* cursor = marker->cursor;
  if (cursorMainIsAvatarInIgnoreList(util::SceneCursors(cursor->base.scene), target, static_cast<uint32_t>(cursor->couch)) != 0) {
    return 0;
  }
  if (cursorMainGetCursorDirectingActor(target) != nullptr) {
    return 0;
  }
  switch (ClassOf(target)) {
    case kClassAnimal:
    case kClassOuter:
      return cursorMarker_meSelectTargetEx(marker, kMarkerModeOuter, kSelectPinata);
    case kClassStand: {
      const uint32_t selected = cursorMarker_meSelectTargetEx(marker, kMarkerModeOuter, kSelectPinata);
      const int32_t tag = target->_pinata.tag;
      uint32_t filter;
      if (tag == kTagShopkeeperA) {
        filter = kSearchShopkeeperA;
      } else if (tag == kTagShopkeeperB) {
        filter = kSearchShopkeeperB;
      } else {
        return selected;
      }
      SetSearchFlags(marker->cursor->target, filter, 0u, 0u);
      return selected;
    }
    case kClassCrate:
      if ((entity::CrateOf(target)->properties & kCrateHomed) != 0) {
        const int32_t mode = marker_util::IsLocal(marker) ? kMarkerModeUnpackCrate : kMarkerModeUnpackCrateRemote;
        return cursorMarker_meSelectTargetEx(marker, mode, kSelectHomedCrate);
      }
      return cursorMarker_meSelectTargetEx(marker, kMarkerModePackCrate, kSelectCrate);
    case kClassStore:
      return cursorMarker_meSelectTargetEx(marker, kMarkerModeStore, kSelectStore);
    default:
      return cursorMarker_meSelectTargetEx(marker, kMarkerModeOuter, static_cast<uint32_t>(marker->helpMode));
  }
}
DETIP_NATIVE(sub_822DE198, _cursorMarkerSelectTarget);

// cursorMarkerCarry(marker, avatar, ownSurface, offsetArgument, mode): the marker picks the avatar up. In a hosted
// session an avatar the cursor ignores is refused. Whoever carries it (another cursor or this marker) recoils first, and
// the cursor of the token that has it picked up (up to twice, as the original loops) stops ignoring it and puts it down.
// The cursor is kept in the garden, the avatar picked up by the active token at its offset (the offset argument passed
// on) and added to the net corrections, its carry flags set, and the marker goes to Carry (with an offset argument to
// the given mode, carrying a placed avatar for one bought from a shop); a local cursor sends the pick up, and the ui is
// told. The original returns 1 (0 when refused); no caller reads it.
void cursorMarkerCarry(cursorMarker_s* marker, avatarInst_s* avatar, uint32_t a, uint32_t b, uint32_t c) {
  if (avatar == nullptr) {
    return;
  }
  if (live::liveSessionInstIsHosting(0u) != 0) {
    cursorInst_s* cursor = marker->cursor;
    if (cursorMainIsAvatarInIgnoreList(util::SceneCursors(cursor->base.scene), avatar, static_cast<uint32_t>(cursor->couch)) != 0) {
      return;
    }
  }
  if (cursorInst_s* carrier = cursorMainGetCursorCarryingAvatar(avatar); carrier != nullptr) {
    cursorMarkerRecoil(carrier->marker, 0u, 0u);
  }
  if (cursorMarkerGetPickedUp(marker) != nullptr) {
    cursorMarkerRecoil(marker, 0u, 0u);
  }
  for (int32_t pass = 0; pass < 2; ++pass) {
    // pinatajuiceGetPickedUp, inlined: the token that has it, found from its game id the first time.
    avatarInst_s* holder = pinatajuice::pinatajuiceGetPickedUp(Juice(avatar));
    if (holder == nullptr) {
      break;
    }
    const uint8_t key = entity::CursorAvatarOf(holder)->user;
    cursorInst_s* owner = cursorMainGetCursor(cursorMainGetWorkspace(garden::gardenMainGetGardenScene()), key);
    cursorMainRemoveAvatarFromIgnoreList(MarkerSceneCursors(marker), avatar);
    // The put down's value is the owner's active token, as the word the message keeps (its low half in 64 bit); the
    // original passes a 1 the put down does not read.
    support::supportPinataPickUpPutMeDownBoth(avatar, cursorMarkerGetActiveToken(owner->marker));
  }
  cursorInstClampToGarden(marker->cursor, 1u);
  const float offset = _cursorMarkerGetPickingUpOffset(marker, avatar);
  support::supportPinataPickUpPickingUp(cursorMarkerGetActiveToken(marker), avatar, offset, b);
  entity::scenecontrol::entitySceneControlPinataNetCorrectAddObject(avatar, 0, static_cast<uint8_t>(marker->cursor->sessionKey));
  _cursorMarkerSetCarrySurfaceFlags(marker, avatar, a);
  uint32_t mode = kMarkerModeCarry;
  uint32_t argument = kModeArgumentCarry;
  if (b != 0) {
    const pinatajuiceInst_s* juice = Juice(avatar);
    argument = juice != nullptr && juice->owner == kOwnerBought ? kModeArgumentCarryPlaced : kModeArgumentCarry;
    mode = c;
  }
  cursorMarkerSetMarkerMode(marker, mode, argument);
  cursorInst_s* cursor = marker->cursor;
  if (util::IsLocal(cursor)) {
    cursorMarkerNetSyncSendPickUp(cursor, avatar, a);
  }
  marker_util::NotifyUi();
}
DETIP_NATIVE(sub_822DEDC8, cursorMarkerCarry);

// cursorMarkerAdjustAvatarColourAndTransparency(marker, avatar, tagColour, skip, unused, transparent): the avatar tinted
// with the marker's second colour faded from the shared quarter colour by the marker's fade (alpha 255). In Carry the
// model is tinted unless skipped. Otherwise the model is tinted, or with tagColour a coloured paving tag (1441 to 1446)
// takes its own colour (its juice's colour set and marked); then an avatar of a class that does not keep away from the
// tools, when transparent, is made 0.6 see through. The original marks a juiceless coloured tag at the guest's low
// memory; natively nothing is marked then.
void cursorMarkerAdjustAvatarColourAndTransparency(cursorMarker_s* marker, avatarInst_s* avatar, uint32_t a, uint32_t b, [[maybe_unused]] uint32_t c, uint32_t d) {
  const uint32_t colour = BlockedColour(marker);
  if (marker->mode == kMarkerModeCarry) {
    if (b == 0 && avatar->_model.draw != nullptr) {
      TintModel(avatar, colour);
    }
    return;
  }
  if (a == 0) {
    if (avatar->_model.draw != nullptr) {
      TintModel(avatar, colour);
    }
  } else {
    const int32_t tag = avatar->_pinata.tag;
    if (tag >= kTagColouredFirst && tag <= kTagColouredLast) {
      const uint32_t index = entity::PavingOf(avatar)->alternativeColourIndex + static_cast<uint32_t>(tag - kTagColouredFirst);
      pinatajuiceInst_s* juice = Juice(avatar);
      if (juice != nullptr) {
        juice->colour.rgb = kTagColours[index];
        // Stage 1 calls the juice's persistent colour the tag colour's set flag: the original writes 1 there.
        juice->colour.persistentRGB = 1;
      }
    }
  }
  const int32_t kind = ClassOf(avatar);
  if (kind != kClassAny && util::TagClassType(kind) == kClassTypeKeepsAway) {
    return;
  }
  if (d != 0) {
    if (pinatajuiceInst_s* juice = Juice(avatar); juice != nullptr) {
      juice->colour.persistentAlphaScalar = kBlockedTransparency;
    }
  }
}
DETIP_NATIVE(sub_822E0700, cursorMarkerAdjustAvatarColourAndTransparency);

float cursorMarkerGetTokenReach(const cursorMarker_s* marker, uint32_t token) {
  return entity::CursorAvatarOf(marker->tokens[token])->size.current;
}

}  // namespace detip::native::cursor
