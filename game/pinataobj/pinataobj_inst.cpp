// pinataobj_inst, native: the pinata scene's objects (garden items an avatar carries, places and snaps), by the juice
// every pinata avatar keeps as its object data (avatarInst_s._teamData).

#include <bit>
#include <cmath>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_pos_ida.h"
#include "game/avatar/avatar_types.h"
#include "game/cheats/cheats_movement.h"
#include "game/garden/garden.h"
#include "game/gl/gl_string/gl_string_pending.h"
#include "game/live/live.h"
#include "game/live/live_session/live_session_send.h"
#include "game/net/net_pack.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/pinataobj/pinataobj.h"
#include "game/pinataobj/pinataobj_pending.h"
#include "game/player/player.h"
#include "game/scene/scene_region.h"
#include "game/stats/stats.h"
#include "game/support/support_pinata_msg.h"
#include "game/ui/ui_loctext.h"
#include "ml/ml_constants.h"
#include "ml/ml_fpu.h"

#pragma clang fp contract(off)

namespace detip::native::pinataobj {

namespace {

constexpr double kTwoPi = std::bit_cast<double>(UINT64_C(0x401921FB60000000));  // 0x821612B0: the float 2pi, widened

constexpr uint32_t kTypeOnGround = 2;  // the avatar's +136 (its pinata tag class word) for one that stands on the ground

// The default position and rotation the place here call gets (0x820EB760 and 0x8211A2EC, both zero).
constexpr ml::mlVec kDefaultPlaceHerePos = {0.0f, 0.0f, 0.0f};
constexpr ml::mlRot_s kDefaultPlaceHereRot = {0.0f, 0.0f, 0.0f};

constexpr int32_t kTagClassPlain = 0;
constexpr int32_t kTagClassTwo = 2;
constexpr int32_t kTagClassUnnamed = 46;  // its names come from the shared section
constexpr int32_t kTagNamedByHistory = 541;
constexpr uint32_t kHistoryEvent = 42;

}  // namespace

// pinataobjGetInteractionPossible(avatar): whether the object may be interacted with: set possible, and for one standing
// on the ground, with room for it at its position in its region.
uint32_t pinataobjGetInteractionPossible(avatar::avatarInst_s* avatar) {
  const pinatajuice::pinatajuiceInst_s* const object = pinatajuice::JuiceOf(avatar);
  if (object == nullptr) {
    return 1;
  }
  if (object->interactionPossible == 0) {
    return 0;
  }
  if (avatar->_pinata.tagClass != kTypeOnGround) {
    return 1;
  }
  // The original reads the actor's word at +2728: its embedded juice (+2720) and that juice's garden (+8).
  garden::gardenMain_s* const region = object->garden;
  const float space = support::supportPinataActorGetStandSpaceForFreeSpace(avatar);
  ml::mlVec position;
  avatar::avatarPosGet(avatar, &position);
  if (region == nullptr) {
    return 1;
  }
  if (garden::gardenRegionClipOffset(region, 3, &position, space) == 0) {
    return 1;
  }
  return 0;
}
DETIP_NATIVE(sub_825236F0, pinataobjGetInteractionPossible);

// pinataobjSetInteractionPossible(avatar, possible): the flag set and sent to the other machines, unless session 0 is
// running without its hosting flag (+484).
void pinataobjSetInteractionPossible(avatar::avatarInst_s* avatar, uint32_t possible) {
  pinatajuice::pinatajuiceInst_s* const object = pinatajuice::JuiceOf(avatar);
  if (object == nullptr) {
    return;
  }
  object->interactionPossible = possible;
  const live::liveSessionInst_s* const session = live::liveSessionGetWorkspace()->instances[0];
  if (session != nullptr && session->mode != 0 && session->hosting == 0) {
    return;
  }
  pinatajuice::pinatajuiceNetSyncSendInteractionPossible(object->avatar, possible, object->floaticons.pulseActive);
}
DETIP_NATIVE(sub_82523790, pinataobjSetInteractionPossible);

// pinataobjPlaceHere(avatar, pos, rot): the object's place here call asked (with zero defaults for pos and rot) and,
// when it agrees or there is none, the object put on the A star; what the call said, 1 without one.
int32_t pinataobjPlaceHere(avatar::avatarInst_s* avatar, const ml::mlVec* pos, const ml::mlRot_s* rot) {
  const pinatajuice::pinatajuiceInst_s* const object = pinatajuice::JuiceOf(avatar);
  if (object == nullptr) {
    return 1;
  }
  const pinatajuice::pinataobjPlaceHereFunc placeHere = pinatajuice::pinatajuiceInstGetPlaceHere(object);
  int32_t placed = 1;
  if (placeHere != nullptr) {
    if (rot == nullptr) {
      rot = &kDefaultPlaceHereRot;
    }
    if (pos == nullptr) {
      pos = &kDefaultPlaceHerePos;
    }
    placed = placeHere(object->avatar, pos, rot);
    if (placed == 0) {
      return placed;
    }
  }
  pinataobjAffectAStar(object->avatar, 1);
  return placed;
}
DETIP_NATIVE(sub_825237E0, pinataobjPlaceHere);

// pinataobjPlaceHereFromCrate(avatar, pos, rot): an object unpacked from a crate placed. A plain or class 2 tag is
// placed as pinataobjPlaceHere does (its call asked, then the A star told); any other first has its crate flag cleared
// and its insertion run, then only the call asked.
void pinataobjPlaceHereFromCrate(avatar::avatarInst_s* avatar, const ml::mlVec* pos, const ml::mlRot_s* rot) {
  pinatajuice::pinatajuiceInst_s* const object = pinatajuice::JuiceOf(avatar);
  if (object == nullptr) {
    return;
  }
  const int32_t tagClass = support::supportPinataTagClassify(avatar->_pinata.tag);
  const ml::mlVec* const placePos = pos != nullptr ? pos : &kDefaultPlaceHerePos;
  const ml::mlRot_s* const placeRot = rot != nullptr ? rot : &kDefaultPlaceHereRot;
  if (tagClass != kTagClassPlain && tagClass != kTagClassTwo) {
    object->dontAffectAStarUponInsert = 0;
    pinataavatar::pinataavatarInstRunInsertionStuff(avatar);
    const pinatajuice::pinataobjPlaceHereFunc placeHere = pinatajuice::pinatajuiceInstGetPlaceHere(object);
    if (placeHere != nullptr) {
      placeHere(object->avatar, placePos, placeRot);
    }
    return;
  }
  const pinatajuice::pinataobjPlaceHereFunc placeHere = pinatajuice::pinatajuiceInstGetPlaceHere(object);
  if (placeHere != nullptr && placeHere(object->avatar, placePos, placeRot) == 0) {
    return;
  }
  pinataobjAffectAStar(object->avatar, 1);
}
DETIP_NATIVE(sub_82523878, pinataobjPlaceHereFromCrate);

// pinataobjGetLocNameOfStats(stats) (the stats overload): the localised name of a stats entry, from its journal loctext
// in the section of its tag's class; tag 541 has a second key until the player's history records event 42. A missing
// or empty text gives the shared fallback string; natively so does a thing the game has no text of (the props 733 and 868),
// which the original shows the dirty disc error for.
const char16_t* pinataobjGetLocNameOfStats(const stats::statsCommon_s* stats) {
  static const char16_t kNoName[] = u"?";  // 0x8213BCB8: what a missing name shows
  char aid[256] = {};
  const int32_t tag = *reinterpret_cast<const int32_t*>(stats);
  stats::statsCommonGetJournalEntryLoctextAid(stats, aid);
  uint8_t textAid[asset::kAidSize] = {};
  asset::statsCommonGetStatsAidFromTag(aid, textAid);
  if (asset::assetDbExists(textAid) == 0) {
    return kNoName;
  }
  const int32_t tagClass = support::supportPinataTagClassify(tag);
  const char* const section = tagClass != kTagClassUnnamed ? support::supportPinataTagClassGetTables()->inlineNames[tagClass] : "Unknown";
  const char* key = "name";
  if (tag == kTagNamedByHistory) {
    const player::playerInst_s* const player = player::playerInstGetCurrentPlayer();
    if (player != nullptr && player::playerHistoryGetEventCount(player->history, 1, kHistoryEvent) == 0) {
      key = "hiddenname";
    }
  }
  const char16_t* const text = ui::uiLocTextGetText(aid, section, key);
  if (text != nullptr && xapi::lstrlenW(text) != 0) {
    return text;
  }
  return kNoName;
}
DETIP_NATIVE(sub_82523B88, pinataobjGetLocNameOfStats);

// pinataobjAffectAStar(avatar, on): the object's A star call told when its state changes (not for objects whose stats
// keep them off: hasPathObjectButNoAStarOccupancy, the guest's +680), and the avatar's path object's extra cost zone set
// or cleared. The stats are read by member: the native statsCommon_s is laid out tighter than the guest's asset, and its
// +680 is aStarOccupancyModel (1 for fences, animals and most objects), which kept every one of them off the A star.
void pinataobjAffectAStar(avatar::avatarInst_s* avatar, uint32_t affect) {
  if (cheats::cheatsFenceStaysOffAStar(avatar, affect)) {  // native only: the cheat Walk Through Walls (game/cheats)
    return;
  }
  pinatajuice::pinatajuiceInst_s* const object = pinatajuice::JuiceOf(avatar);
  const stats::statsCommon_s* stats = nullptr;
  if (object != nullptr && object->statsUnit != nullptr) {
    stats = object->statsUnit->common;
  }
  if (object != nullptr && (stats == nullptr || stats::statsCommonGetStaysHidden(stats) == 0)) {
    const pinatajuice::pinataobjAffectAStarFunc call = pinatajuice::pinatajuiceInstGetAffectAStar(object);
    if (call != nullptr && object->isAffectingAStar != affect) {
      call(avatar, affect);
      object->isAffectingAStar = affect;
    }
  }
  scene::scenePathObject_s* const pathObject = avatar->_pathObject.pathObject;
  if (pathObject == nullptr) {
    return;
  }
  if (affect != 0) {
    scene::scenePathObjectSetExtraCostZone(pathObject);
  } else {
    scene::scenePathObjectClearExtraCostZone(pathObject);
  }
}
DETIP_NATIVE(sub_82523990, pinataobjAffectAStar);

// pinataobjGetPickedUpYOffset(avatar): the height a picked up object is carried at (the pickup's carry offset), 0 when
// it is not picked up (the carrier's id's first half word is 0).
float pinataobjGetPickedUpYOffset(avatar::avatarInst_s* avatar) {
  const pinatajuice::pinatajuiceInst_s* const object = pinatajuice::JuiceOf(avatar);
  if (object != nullptr && *reinterpret_cast<const uint16_t*>(&object->pickup.pickedUpBy.id) != 0) {
    return object->pickup.offset;
  }
  return 0.0f;
}
DETIP_NATIVE(sub_82523A40, pinataobjGetPickedUpYOffset);

// pinataobjGetGarden(avatar): the garden the object belongs to, null without object data.
garden::gardenMain_s* pinataobjGetGarden(avatar::avatarInst_s* avatar) {
  const pinatajuice::pinatajuiceInst_s* const object = pinatajuice::JuiceOf(avatar);
  if (object == nullptr) {
    return nullptr;
  }
  return object->garden;
}
DETIP_NATIVE(sub_82523A70, pinataobjGetGarden);

// pinataobjSnapToAxis(avatar, axis): the axis (quarter turns) kept and the avatar's yaw set to it, wrapped as
// mlAngleModPI does, then its matrix rebuilt.
void pinataobjSnapToAxis(avatar::avatarInst_s* avatar, int32_t axis) {
  pinatajuice::pinatajuiceInst_s* const object = pinatajuice::JuiceOf(avatar);
  object->rotate.axis = axis;
  ml::mlRot_s rot;
  avatar::avatarRotGetPYR(object->avatar, &rot);
  const int32_t quarters = object->rotate.axis;
  const float angle = static_cast<float>(quarters) * ml::kHalfPi;
  const float turns = angle * ml::kInverseTwoPi;
  const float wholeTurns = static_cast<float>(ml::fpu::ConvertToInt64(turns));
  rot.y = static_cast<float>((static_cast<double>(turns) - static_cast<double>(wholeTurns)) * kTwoPi);
  avatar::avatarRotSetPYR(object->avatar, &rot);
  avatar::avatarMtxBuild(object->avatar);
}
DETIP_NATIVE(sub_82523A90, pinataobjSnapToAxis);

// pinataobjGetLocName(tag): the localised name of the tag's stats; the stats unit is released afterwards (the guest
// reads through a null unit when there is none; natively that case reads no stats).
const char16_t* pinataobjGetLocName(int32_t tag) {
  stats::statsManagerUnit_s* const unit = stats::meLoadStats(tag);
  const char16_t* const name = pinataobjGetLocNameOfStats(unit != nullptr ? unit->common.get() : nullptr);
  if (unit != nullptr) {
    --unit->refCount;
  }
  return name;
}
DETIP_NATIVE(sub_82523B38, pinataobjGetLocName);

}  // namespace detip::native::pinataobj

namespace detip::native::pinatajuice {

namespace {

constexpr uint32_t kMsgInteractionPossible = 185;
constexpr uint32_t kGameIdBits = 21;
constexpr uint32_t kBoolPack = 80;  // the pinata packs' bool pack

// The message buffer let go: the outbox buffer it is has its use count lowered.
void ReleaseDataBuffer(uint8_t* buffer) {
  ds::dsList2_s* const buffers = live::liveMsgsGetDataBuffers();
  live::liveMsgsDataBuffer_s* const first = reinterpret_cast<live::liveMsgsDataBuffer_s*>(buffers->base.get());
  live::liveMsgsDataBuffer_s* const end = reinterpret_cast<live::liveMsgsDataBuffer_s*>(buffers->top.get());
  for (live::liveMsgsDataBuffer_s* entry = first; entry < end; ++entry) {
    if (entry->data == buffer) {
      --entry->uses;
      return;
    }
  }
}

}  // namespace

// pinatajuiceNetSyncSendInteractionPossible(avatar, possible, a): message 185 sent to every connected member of the
// running session: the avatar's game id and the two flags.
void pinatajuiceNetSyncSendInteractionPossible(avatar::avatarInst_s* avatar, uint32_t possible, uint32_t a) {
  uint8_t* const buffer = static_cast<uint8_t*>(live::meLiveMsgsInstGetDataBuffer(1));
  net::netPackCommonAvatarTo(buffer, &avatar->objectInstance._id.complete, 0, 1);
  const net::netPackInst_s* const pack = net::netPackPinataGetPack(kBoolPack);
  uint32_t flag = possible != 0 ? 1u : 0u;
  net::netPackInstCompressTo(pack, buffer, &flag, 0, kGameIdBits);
  const uint32_t afterPossible = net::netPackInstGetEntryBits(pack, 0) + kGameIdBits;
  flag = a != 0 ? 1u : 0u;
  net::netPackInstCompressTo(pack, buffer, &flag, 0, afterPossible);
  const uint32_t bits = net::netPackInstGetEntryBits(pack, 0) + afterPossible;
  live::SendToSessionMembers(kMsgInteractionPossible, buffer, bits);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82520A68, pinatajuiceNetSyncSendInteractionPossible);

}  // namespace detip::native::pinatajuice
