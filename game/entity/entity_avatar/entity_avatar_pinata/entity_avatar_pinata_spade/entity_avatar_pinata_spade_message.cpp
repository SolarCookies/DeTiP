// entity_avatar_pinata_spade_message, native: the spade's messages: its scene and its cursor coming and going, the
// avatars it holds removed, its anim's action point, the abilities and actions the player's cursor asks for and runs,
// and its mode asked for and set.

#include <bit>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/cursor/cursor_marker_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_cursor/entity_avatar_pinata_cursor_types.h"
#include "game/avatar/avatar.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_seedhole_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_spade/entity_avatar_pinata_spade_support.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_spadepart/entity_avatar_pinata_spadepart.h"
#include "game/support/support_pinata_msg_types.h"

namespace detip::native::entity {

using namespace spade;

namespace {

// The messages the spade answers.
constexpr uint32_t kMsgAnimationEvent = 11;   // +12 the event, its id 55 the anim's action point
constexpr uint32_t kMsgAvatarRemoved = 160;
constexpr uint32_t kMsgSceneInserted = 163;
constexpr uint32_t kMsgCursorRemoved = 164;
constexpr uint32_t kMsgSceneRemoved = 167;
constexpr uint32_t kMsgAbilityQuery = 292;
constexpr uint32_t kMsgAbilityChanged = 293;
constexpr uint32_t kMsgActionPreExecute = 294;
constexpr uint32_t kMsgActionExecute = 295;
constexpr uint32_t kMsgActionCancelled = 298;
constexpr uint32_t kMsgGetMode = 310;
constexpr uint32_t kMsgSetMode = 311;
constexpr uint32_t kMsgCancelPrep = 313;
constexpr uint32_t kMsgSetCursor = 631;
constexpr uint32_t kMsgPlayerChanged = 702;
constexpr uint16_t kEventActionPoint = 55;

// The abilities the tutorial's lock answers as not allowed (message 292) once it has released the game.
constexpr uint32_t kLockedAbilities[] = {16, 33, 34, 35, 36, 41, 47, 48, 51, 52, 54, 56, 57, 65, 66, 69, 70, 71, 72, 82};

// The tutorial's line for the pond hole interface: its character 400, line 166.
constexpr uint32_t kEventSpade = 400;
constexpr uint32_t kEventSpadeLine = 166;

// The area actions applied over the area's shape (cursorAreaRasterizeAndApplyAction): fill (76) and dig (75), with
// its value 3 (0x8212B3DC).
constexpr uint32_t kAreaActionFill = 76;
constexpr uint32_t kAreaActionDig = 75;
constexpr float kRasterizeValue = 3.0f;

// The fill a blade keeps its lit cells with (0x82161490), and the multi hit's quit delay (0x820C92DC: 0.2).
constexpr float kBladeKeep = std::bit_cast<float>(0xC2F6E666u);
constexpr float kQuitMultiDelay = std::bit_cast<float>(0x3E4CCCCDu);

// The pond hole's reach a new cursor fits it to (0x82161200).
constexpr float kPondReachMax = 14.0f;

// The ability of an action message (its action's first word), 220 for none.
constexpr uint32_t kAbilityNone = 220;

// What the spade answers where the original returns its own address (a leftover r3 no caller reads): nonzero.
constexpr uint32_t kAnswerSelf = 1;

// What the spade answers where the original returns what an inner call left in r3: nothing natively.
constexpr uint32_t kAnswerLeftover = 0;

template <typename Msg>
Msg* As(obj::objMsg_s* msg) {
  return reinterpret_cast<Msg*>(msg);
}

uint32_t PassOn(avatarInst_s* spade, obj::objMsg_s* msg) {
  return pinataavatar::_pinataavatarMessageHandler(spade, msg);
}

uint32_t ActionAbility(const support::supportPinataMsgAction_s* msg) {
  const support::supportPinataActionExec_s* action = msg->action;
  return action != nullptr ? action->action : kAbilityNone;
}

// The phase an action message's +8 word carries (0 pressed, 1 held, 2 let go). Native support names the word the
// trigger and types it as a pointer; its low word is the phase the button menu sends.
uint32_t ActionPhase(const support::supportPinataMsgAction_s* msg) {
  uint32_t phase = 0;
  std::memcpy(&phase, &msg->trigger, sizeof(phase));
  return phase;
}

// The cursor's pond hole line (the tutorial's line 166 of character 400 for the controller's user) said when its
// controller is in state 0 or 2: whether the line took it.
bool SendPondHoleEvent(avatarInst_s* spade) {
  cursor::cursorInst_s* cursor = Cursor(spade);
  if (cursor == nullptr) {
    return false;
  }
  cursor::cursorController_s* controller = cursor::cursorInstGetController(cursor);
  if (controller == nullptr) {
    return false;
  }
  const int32_t state = cursor::cursorControllerGetState(controller);
  if (state != 0 && state != 2) {
    return false;
  }
  const uint32_t user = cursor::cursorControllerGetUser(cursor::cursorInstGetController(cursor));
  // The original hands the cursor over as the line's avatar.
  return game::gameEventSendCharacterFromTableWithArgs(kEventSpade, kEventSpadeLine, 0u, reinterpret_cast<avatarInst_s*>(Cursor(spade)), 0u, 1u, nullptr, nullptr, 0u, user) != 0xFFFFFFFFu;
}

// The area's action (fill or dig) applied over its shape in the spade's scene.
void ApplyAreaAction(avatarInst_s* spade, uint32_t action) {
  cursor::cursorAreaRasterizeAndApplyAction(cursor::cursorInstGetArea(Cursor(spade)), spade->scene, kRasterizeValue, action, nullptr, nullptr, 0.0f, 1u, 0u);
}

// Message 11: the anim reached its action point (event 55): the mode's action is done.
uint32_t HandleAnimationEvent(avatarInst_s* spade, obj::objMsg_s* msg) {
  if (As<support::supportPinataMsgAnimationEvent_s>(msg)->event->eventId != kEventActionPoint) {
    return PassOn(spade, msg);
  }
  entityAvatarPinataSpadeInst_s* part = Spade(spade);
  switch (static_cast<uint32_t>(part->mode)) {
    case 2:
      _entityAvatarPinataSpadeSendTap(spade, 0u, 1u);
      break;
    case 3:
    case 6:
      _entityAvatarPinataSpadeSendHit(spade, 0u);
      break;
    case 8:
      if (IsLocal(part->parentCursor)) {
        _entityAvatarPinataSpadeDigHole(spade, 1u, &part->targetPos);
      }
      break;
    case 9:
      if (IsLocal(part->parentCursor)) {
        _entityAvatarPinataSpadeDigHole(spade, 0u, &part->targetPos);
      }
      part->hasDugSeedHole = 1;
      break;
    case 10:
      if (IsLocal(part->parentCursor)) {
        _entityAvatarPinataSpadeFillHole(spade, 1u, &part->targetPos);
      }
      break;
    case 11:
      if (IsLocal(part->parentCursor)) {
        _entityAvatarPinataSpadeFillHole(spade, 0u, &part->targetPos);
      }
      break;
    case 14:
      if (part->interfaceId != kInterfaceDig) {
        break;
      }
      [[fallthrough]];
    case 12:
      entityAvatarPinataSpade_meScytheGrass(spade, &part->targetPos);
      break;
    case 18:
      if (!IsHosting()) {
        break;
      }
      ApplyAreaAction(spade, kAreaActionFill);
      garden::gardenHiddenItemsDigInArea(Garden(spade), part->parentCursor, cursor::cursorInstGetArea(part->parentCursor));
      cursor::cursorAreaClear(cursor::cursorInstGetArea(part->parentCursor));
      break;
    case 19:
      if (!IsHosting()) {
        break;
      }
      ApplyAreaAction(spade, kAreaActionDig);
      cursor::cursorAreaClear(cursor::cursorInstGetArea(part->parentCursor));
      break;
    case 29: {
      cursor::cursorInst_s* cursor = part->parentCursor;
      if (!IsLocal(cursor)) {
        break;
      }
      ml::mlRot_s rot;
      avatar::avatarRotGetPYR(spade, &rot);
      cursor::cursorAreaPushVertex(cursor::cursorInstGetArea(part->parentCursor), cursor::cursorInstGetPos(cursor), rot.y);
      if (entityAvatarPinataSpadeUpdateBlade(spade, kBladeKeep, 0u) != 0) {
        SetCursorAppearance(part->parentCursor);
      }
      entityAvatarPinataSpadeUpdateAbilities(spade, 0u);
      cursor::cursorNetSyncSendSpadePos(part->parentCursor);
      break;
    }
    default:
      break;
  }
  return PassOn(spade, msg);
}

// Message 294: whether the spade takes an action (its answer at +12): the seed and pond holes are prepared on, the
// area's dig and fill start their glides (21 and 20), and the interface's hit and tap prepare the hit on the target
// when the spade can hit or tap it; anything else is no preparation.
uint32_t HandleActionPreExecute(avatarInst_s* spade, obj::objMsg_s* msg) {
  auto* action = As<support::supportPinataMsgAction_s>(msg);
  entityAvatarPinataSpadeInst_s* part = Spade(spade);
  const uint32_t ability = ActionAbility(action);
  switch (ability) {
    case 35: {
      cursor::cursorInst_s* cursor = part->parentCursor;
      if (cursor != nullptr) {
        avatarInst_s* target = cursor::cursorTargetGetAvatar(cursor::cursorInstGetTarget(cursor));
        if (target != nullptr && target->_pinata.tagClass == 29u) {
          SeedHoleOf(target)->usable = 0;  // the hole is about to be filled
        }
      }
      [[fallthrough]];
    }
    case 33:
    case 34:
    case 36:
      part->preppingForAction = 1;
      part->hitPrep.target = nullptr;
      action->answer = 1;
      return PassOn(spade, msg);
    case 75:
      entityAvatarPinataSpade_meSetMode(spade, static_cast<uint32_t>(kSpadeModeAreaGlideFill));
      action->answer = 1;
      return PassOn(spade, msg);
    case 76:
      entityAvatarPinataSpade_meSetMode(spade, static_cast<uint32_t>(kSpadeModeAreaGlideDig));
      action->answer = 1;
      return PassOn(spade, msg);
    default:
      break;
  }
  const entityAvatarPinataSpadeInterface_s& row = Row(part->interfaceId);
  if (static_cast<int32_t>(ability) != static_cast<int32_t>(row.hit.ability) && static_cast<int32_t>(ability) != static_cast<int32_t>(row.tap.ability)) {
    part->preppingForAction = 0;
    action->answer = 1;
    return PassOn(spade, msg);
  }
  part->preppingForAction = 1;
  if (entityAvatarPinataSpade_meCanSpadeHitTap(spade, 0u, 0u) != 0) {
    part->hitPrep.target = part->target;
  }
  action->answer = 1;
  return PassOn(spade, msg);
}

// Message 295 pressed: an action starts (its mode set when the spade can do it); the message is answered (+12) for
// all but the area (71) and the area's take back (73).
void StartAction(avatarInst_s* spade, support::supportPinataMsgAction_s* action, uint32_t ability) {
  entityAvatarPinataSpadeInst_s* part = Spade(spade);
  switch (ability) {
    case 33:
    case 35:
      if (entityAvatarPinataSpade_meCanSpadeDigFillSeedHoles(spade, 0u, 0u) == 0) {
        part->preppingForAction = 0;
      } else {
        entityAvatarPinataSpade_meSetMode(spade, static_cast<uint32_t>(ability == 33 ? kSpadeModeSeedDig : kSpadeModeSeedFill));
      }
      action->answer = 1;
      return;
    case 34:
    case 36:
      if (entityAvatarPinataSpade_meCanSpadeDigFillPondHoles(spade, 0u, 0u) == 0) {
        part->preppingForAction = 0;
      } else if (!SendPondHoleEvent(spade)) {
        entityAvatarPinataSpade_meSetMode(spade, static_cast<uint32_t>(ability == 34 ? kSpadeModePondDig : kSpadeModeFill));
      }
      action->answer = 1;
      return;
    case 70:
      if (entityAvatarPinataSpade_meCanSpadeHitTap(spade, 0u, 0u) == 0) {
        part->preppingForAction = 0;
      } else {
        entityAvatarPinataSpade_meSetMode(spade, static_cast<uint32_t>(kSpadeModeScythe));
      }
      action->answer = 1;
      return;
    case 71:
      entityAvatarPinataSpade_meSetMode(spade, static_cast<uint32_t>(kSpadeModeArea));
      return;
    case 72:
      entityAvatarPinataSpade_meSetMode(spade, static_cast<uint32_t>(kSpadeModeAreaSeedDig));
      action->answer = 1;
      return;
    case 73: {
      cursor::cursorInst_s* cursor = part->parentCursor;
      if (IsLocal(cursor)) {
        cursor::cursorAreaPopVertex(cursor::cursorInstGetArea(cursor));
        entityAvatarPinataSpadeUpdateAbilities(spade, 1u);
        cursor::cursorNetSyncSendSpadeEvent(part->parentCursor);
      }
      return;
    }
    default:
      break;
  }
  const entityAvatarPinataSpadeInterface_s& row = Row(part->interfaceId);
  if (static_cast<int32_t>(ability) == static_cast<int32_t>(row.hit.ability)) {
    avatarInst_s* target = part->target;
    if (target != nullptr) {
      const int32_t kind = static_cast<int32_t>(target->_pinata.tagClass);
      if (kind != 3 && kind != 34) {
        entityAvatarPinataSpade_meSetMode(spade, static_cast<uint32_t>(kSpadeModeWhack));
      }
    }
    action->answer = 1;
  } else if (static_cast<int32_t>(ability) == static_cast<int32_t>(row.tap.ability)) {
    entityAvatarPinataSpade_meSetMode(spade, static_cast<uint32_t>(kSpadeModeTap));
    action->answer = 1;
  }
}

// Message 295: an action run in its phases (+8): pressed starts it; held holds it (the hit held into its loop, the
// pond holes prepared unless the tutorial's line takes them: then the preparation is kept and the handler skipped);
// let go ends it (the held whack hits or ends, the multi hit quits, the preparations end in their dig and fill). The
// preparation flag is cleared after, unless the pond hole preparation started.
uint32_t HandleActionExecute(avatarInst_s* spade, obj::objMsg_s* msg) {
  auto* action = As<support::supportPinataMsgAction_s>(msg);
  entityAvatarPinataSpadeInst_s* part = Spade(spade);
  const uint32_t ability = ActionAbility(action);
  const uint32_t phase = ActionPhase(action);
  if (phase < 1) {
    StartAction(spade, action, ability);
  } else if (phase == 1) {
    const int32_t signedAbility = static_cast<int32_t>(ability);
    if (signedAbility == 34 || signedAbility == 36) {
      bool prepared = false;
      if (entityAvatarPinataSpade_meCanSpadeDigFillPondHoles(spade, 0u, 0u) != 0 && !SendPondHoleEvent(spade)) {
        part->preppingForAction = 1;
        entityAvatarPinataSpade_meSetMode(spade, static_cast<uint32_t>(signedAbility == 34 ? kSpadeModePondPrep : kSpadeModeFillPrep));
        prepared = true;
      }
      action->answer = 1;
      if (prepared) {
        return PassOn(spade, msg);
      }
    } else if (signedAbility == static_cast<int32_t>(Row(part->interfaceId).hit.ability)) {
      entityAvatarPinataSpade_meSetMode(spade, static_cast<uint32_t>(kSpadeModeWhackInto));
      action->answer = 1;
    }
  } else if (phase < 3) {
    switch (static_cast<uint32_t>(part->mode)) {
      case 4:
        part->hitHoldDoHit = 1;
        break;
      case 5:
        entityAvatarPinataSpade_meSetMode(spade, static_cast<uint32_t>(part->target.get() != nullptr ? kSpadeModeWhackHit : kSpadeModeWhackOut));
        break;
      case 13:
        part->quitOutOfMultiSpank = 1;
        part->timer = kQuitMultiDelay;
        break;
      case 14:
        entityAvatarPinataSpade_meSetMode(spade, static_cast<uint32_t>(kSpadeModeMultiOut));
        break;
      case 22:
      case 23:
        entityAvatarPinataSpade_meSetMode(spade, static_cast<uint32_t>(kSpadeModePondPrepEnd));
        break;
      case 25:
      case 26:
        entityAvatarPinataSpade_meSetMode(spade, static_cast<uint32_t>(kSpadeModeFillPrepEnd));
        break;
      default:
        break;
    }
    action->answer = 1;
  }
  part->preppingForAction = 0;
  return PassOn(spade, msg);
}

}  // namespace

// entityAvatarPinataSpade_meInstMessage(spade, msg): the spade's messages: put in a scene (with a cursor the area's
// points shown as spades and an avatar near searched for, else its parts set again), an avatar removed (a part, its
// target, or itself), its cursor gone, taken out of a scene (the area's spades taken away), its anim's action point
// (the mode's hit, tap, dig, fill, scythe or area action), the tutorial's lock on abilities, an ability changed on its
// target, actions prepared, run and cancelled, its mode asked for and set, its preparation cancelled, a new cursor (its
// pond hole fitted to a reach of 14), and the cursor's player changed. Most end in the pinata avatar's handler, whose
// result is returned.
uint32_t entityAvatarPinataSpade_meInstMessage(avatarInst_s* spade, obj::objMsg_s* msg) {
  entityAvatarPinataSpadeInst_s* part = Spade(spade);
  switch (msg->id) {
    case kMsgSceneInserted: {
      if (part->parentCursor.get() == nullptr) {
        entityAvatarPinataSpadeSetHead(spade, part->partIndices[0]);
        entityAvatarPinataSpadeSetHandle(spade, part->partIndices[1]);
        entityAvatarPinataSpadeSetExtra(spade, part->partIndices[2]);
        return PassOn(spade, msg);
      }
      entityAvatarPinataSpade_meUpdateInterfaceToSuitNewTarget(spade);
      cursor::cursorToolSpadeAvatarHasBeenInserted(cursor::cursorInstGetTool(part->parentCursor), spade);
      cursor::cursorArea_s* area = cursor::cursorInstGetArea(part->parentCursor);
      const uint32_t count = cursor::cursorAreaGetVertexCount(area);
      *cursor::cursorAreaShowsSpades(area) = 1;
      cursor::cursorAreaSetSpade(area, spade);
      if (count > 0) {
        for (uint32_t i = 0; i < cursor::cursorAreaGetVertexCount(area); ++i) {
          cursor::cursorAreaCreateVertexSpade(area, cursor::cursorAreaGetVertex(area, i));
        }
      }
      entityAvatarPinataSpadeFindTarget(spade);
      entityAvatarPinataSpade_meSetAbilitiesEnabled(spade, 0u);
      return PassOn(spade, msg);
    }
    case kMsgAvatarRemoved: {
      avatarInst_s* removed = As<support::supportPinataMsgAvatar_s>(msg)->avatar;
      entityAvatarPinataSpadeParts_s& parts = part->parts;
      if (removed == parts.head.avatar.get()) {
        parts.head.avatar = nullptr;
      }
      if (removed == parts.handle.avatar.get()) {
        parts.handle.avatar = nullptr;
      }
      if (removed == parts.extra.avatar.get()) {
        parts.extra.avatar = nullptr;
      }
      if (removed == part->target.get()) {
        entityAvatarPinataSpadeSetTarget(spade, nullptr, &part->targetPos);
      }
      if (removed == spade) {
        entityAvatarPinataSpadePartUnitKill(&parts.head);
        entityAvatarPinataSpadePartUnitKill(&parts.handle);
        entityAvatarPinataSpadePartUnitKill(&parts.extra);
      }
      if (part->parentCursor.get() != nullptr) {
        cursor::cursorAreaAvatarRemoved(cursor::cursorInstGetArea(part->parentCursor), removed);
      }
      return PassOn(spade, msg);
    }
    case kMsgAnimationEvent:
      return HandleAnimationEvent(spade, msg);
    case kMsgCursorRemoved:
      if (As<support::supportPinataMsgPointer_s>(msg)->pointer.get() == part->parentCursor.get()) {
        part->parentCursor = nullptr;
      }
      return PassOn(spade, msg);
    case kMsgSceneRemoved: {
      cursor::cursorInst_s* cursor = part->parentCursor;
      if (cursor == nullptr) {
        return PassOn(spade, msg);
      }
      cursor::cursorArea_s* area = cursor::cursorInstGetArea(cursor);
      if (*cursor::cursorAreaShowsSpades(area) != 0 && cursor::cursorAreaGetVertexCount(area) > 0) {
        for (uint32_t i = 0; i < cursor::cursorAreaGetVertexCount(area); ++i) {
          cursor::cursorAreaRemoveVertexSpade(cursor::cursorAreaGetVertex(area, i));
        }
      }
      *cursor::cursorAreaShowsSpades(area) = 0;
      cursor::cursorAreaSetSpade(area, nullptr);
      if (part->targetLocked != 0) {
        RestoreCursorTargetMode(part->parentCursor);
        part->targetLocked = 0;
      }
      return PassOn(spade, msg);
    }
    case kMsgAbilityQuery: {
      if (ui::uiTutorialGetReleased() == 0) {
        return PassOn(spade, msg);
      }
      auto* query = As<support::supportPinataMsgAbilityQuery_s>(msg);
      for (const uint32_t locked : kLockedAbilities) {
        if (query->ability == locked) {
          query->answered = 1;
          query->answer = 0;
          return kAnswerSelf;
        }
      }
      return PassOn(spade, msg);
    }
    case kMsgAbilityChanged: {
      avatarInst_s* changed = As<support::supportPinataMsgAbilityModify_s>(msg)->target;
      if (changed == spade) {
        return PassOn(spade, msg);
      }
      if (changed != part->target.get()) {
        return kAnswerSelf;
      }
      entityAvatarPinataSpade_meSetSpadeInterface(spade, part->interfaceId, 1u);
      return kAnswerLeftover;
    }
    case kMsgActionPreExecute:
      return HandleActionPreExecute(spade, msg);
    case kMsgActionExecute:
      return HandleActionExecute(spade, msg);
    case kMsgActionCancelled: {
      const int32_t mode = part->mode;
      part->preppingForAction = 0;
      if (mode >= kSpadeModeMultiInto && mode <= kSpadeModeMulti) {
        part->quitOutOfMultiSpank = 1;
      }
      As<support::supportPinataMsgAction_s>(msg)->answer = 1;
      return PassOn(spade, msg);
    }
    case kMsgGetMode: {
      auto* words = As<support::supportPinataMsgWords2_s>(msg);
      words->second = 1;
      words->first = static_cast<uint32_t>(part->mode);
      return PassOn(spade, msg);
    }
    case kMsgSetMode: {
      auto* words = As<support::supportPinataMsgWords2_s>(msg);
      const uint32_t mode = words->first;
      words->second = 1;
      entityAvatarPinataSpade_meSetMode(spade, mode);
      return PassOn(spade, msg);
    }
    case kMsgCancelPrep: {
      const int32_t mode = part->mode;
      part->preppingForAction = 0;
      if (mode == kSpadeModePondPrep || mode == kSpadeModePondPrepGrow) {
        entityAvatarPinataSpade_meSetMode(spade, static_cast<uint32_t>(kSpadeModePondPrepEnd));
        SetCursorAppearance(part->parentCursor);
      } else if (mode == kSpadeModeFillPrep || mode == kSpadeModeFillPrepGrow) {
        entityAvatarPinataSpade_meSetMode(spade, static_cast<uint32_t>(kSpadeModeFillPrepEnd));
        SetCursorAppearance(part->parentCursor);
      }
      return PassOn(spade, msg);
    }
    case kMsgSetCursor: {
      const float growth = part->pondHole.growth;
      const float radius = part->pondHole.radius;
      auto* cursor = static_cast<cursor::cursorInst_s*>(As<support::supportPinataMsgPointer_s>(msg)->pointer.get());
      const float reach = growth + radius;
      part->parentCursor = cursor;
      part->pondHole.growth = kPondReachMax - reach;
      cursor::cursorMarker_s* marker = cursor::cursorInstGetMarker(cursor);
      const float markerRadius = part->pondHole.growth + radius;
      avatarInst_s* pondHole = marker->tokens[1];
      avatarInst_s* seedHole = marker->tokens[0];
      entity::CursorAvatarOf(seedHole)->size.target = markerRadius;
      entity::CursorAvatarOf(pondHole)->size.target = markerRadius;
      return PassOn(spade, msg);
    }
    case kMsgPlayerChanged: {
      cursor::cursorInst_s* cursor = part->parentCursor;
      if (cursor == nullptr) {
        return PassOn(spade, msg);
      }
      if (player::playerInstGetFromKey(cursor::cursorInstGetOwnerKey(cursor)) != As<support::supportPinataMsgPlayer_s>(msg)->player.get()) {
        return PassOn(spade, msg);
      }
      entityAvatarPinataSpade_meCanSpadeHitTap(spade, 1u, 0u);
      entityAvatarPinataSpade_meCanSpadeDigFillSeedHoles(spade, 1u, 0u);
      entityAvatarPinataSpade_meCanSpadeDigFillPondHoles(spade, 1u, 0u);
      entityAvatarPinataSpade_meSetAbilitiesEnabled(spade, 1u);
      return PassOn(spade, msg);
    }
    default:
      return PassOn(spade, msg);
  }
}
DETIP_NATIVE(sub_8236A3D0, entityAvatarPinataSpade_meInstMessage);

}  // namespace detip::native::entity
