// pinatajuice_message_handler, native (stage 1 game/pinatajuice/pinatajuice_inst.cpp): the juice's messages, every case
// of them. The live messages and the other long cases are helpers above the handler; the ability query (message 292,
// the largest case) is in pinatajuice_ability_query.cpp.

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/actor/actor_support.h"
#include "game/cursor/cursor_marker/cursor_marker_message.h"
#include "game/cursor/cursor_marker/cursor_marker_netsync.h"
#include "game/ds/ds_list.h"
#include "game/bif/bif_serialise.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_crate/entity_avatar_pinata_crate.h"
#include "game/garden/garden.h"
#include "game/live/live_session/live_session_send.h"
#include "game/pinataactor/pinataactor_types.h"
#include "game/pinatajuice/pinatajuice_message_support.h"
#include "game/pinatajuice/pinatajuice_netsync.h"
#include "game/scene/scene_obj_types.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata_avatar.h"
#include "game/support/support_pinata_shop.h"
#include "game/support/support_pinata_shop_types.h"
#include "game/ui/ui_game.h"

namespace detip::native::pinatajuice {

namespace {

using namespace message_support;

// The messages the juice handles (objMsg_e). What each carries is in support_pinata_msg_types.h unless noted.
constexpr uint32_t kMsgSceneInsert = 44;         // the scene: its garden kept
constexpr uint32_t kMsgLive = 124;               // pinataactorMsgLive_s
constexpr uint32_t kMsgAvatarRemoved = 160;
constexpr uint32_t kMsgSceneReady = 163;         // the avatar waiting for this one's insert is told
constexpr uint32_t kMsgLanded = 173;             // put down in the garden
constexpr uint32_t kMsgGetOwner = 259;           // receives the owner
constexpr uint32_t kMsgSetOwner = 260;
constexpr uint32_t kMsgPickedUp = 276;
constexpr uint32_t kMsgDropped = 279;            // also sent to the avatar when it lands (its word 0)
constexpr uint32_t kMsgValueChanged = 290;       // the avatar whose value changed
constexpr uint32_t kMsgAbilityQuery = 292;       // pinatajuice_ability_query.cpp
constexpr uint32_t kMsgAbilityModify = 293;
constexpr uint32_t kMsgAbilityUse = 295;
constexpr uint32_t kMsgActionQuery = 296;
constexpr uint32_t kMsgActionModify = 297;
constexpr uint32_t kMsgCursorTarget = 299;
constexpr uint32_t kMsgAvatarGone = 316;
constexpr uint32_t kMsgPacked = 317;             // a packed pinata that is no actor fades to 0.4
constexpr uint32_t kMsgUnpacked = 320;           // and comes back to full alpha
constexpr uint32_t kMsgQueryRottable = 367;      // these three queries are answered no
constexpr uint32_t kMsgQuery441 = 441;
constexpr uint32_t kMsgCanSuck = 442;
constexpr uint32_t kMsgStoreMark = 371;          // marked or not
constexpr uint32_t kMsgImpact = 456;             // for the juice's impact function
constexpr uint32_t kMsgSetXZ = 460;              // for the juice's set xz function
constexpr uint32_t kMsgSetResident = 476;        // resident, and 1 to start its memory afresh
constexpr uint32_t kMsgCanPlace = 479;           // see HandleCanPlace
constexpr uint32_t kMsgSetOpponent = 502;        // the opponent, or null
constexpr uint32_t kMsgGetOpponent = 503;        // receives the opponent
constexpr uint32_t kMsgGetBabyCount = 525;       // receives the count of baby relations
constexpr uint32_t kMsgIsAvailableForInteraction = 624;  // cleared while the pinata is busy
constexpr uint32_t kMsgSetDirector = 637;        // the tag it was made from (the IDB's director)
constexpr uint32_t kMsgGetSubject = 638;         // receives whether it is the subject of a special ability
constexpr uint32_t kMsgSetSubject = 639;
constexpr uint32_t kMsgSetMarkedForSale = 679;   // marked for sale or not (supportPinataShopSetMarkedForSale)

// The live message ids the juice receives (gameLiveMessageId).
constexpr uint16_t kLiveProperties = 181;
constexpr uint16_t kLiveRenameProposal = 182;
constexpr uint16_t kLiveRenamed = 183;
constexpr uint16_t kLiveAvatarOwner = 184;
constexpr uint16_t kLiveInteractionPossible = 185;
constexpr uint16_t kLiveSetOpponent = 206;
constexpr uint16_t kLiveCrateUnpacked = 216;
constexpr uint16_t kLiveCalloutExec = 234;
constexpr uint16_t kLiveSwitchState = 242;
constexpr uint16_t kLiveAccessoryReaction = 243;
constexpr uint16_t kLiveMarked = 244;
constexpr uint16_t kLiveMature = 245;
constexpr uint16_t kLiveProperty = 246;

// Property bits of the juice (props).
constexpr uint32_t kPropertyStoreMarked = 0x40000;
constexpr uint32_t kPropertyMarkedForSale = 0x200000;  // shows Costolot's float icon (pinatajuiceGetFloatIconsAlpha)
constexpr uint32_t kPropertiesBusy = 0x20C;  // any of them: not available for interaction

constexpr uint32_t kClassPaving = 24;
constexpr uint32_t kBodyFlagShown = 80;         // the flag of an actor's body that says it shows as a resident
constexpr uint8_t kSessionKeyDropped = 0xFE;
constexpr uint32_t kAxisCooldown = 5;           // the rotate flags of an axis just turned (1 backwards, 4 settling)
constexpr uint32_t kActionGroupSize = 16;       // actions a group
constexpr uint32_t kActionSize = 16;            // bytes an action
constexpr uint32_t kActionInfoDisplay = 94;

constexpr float kOwnedAlpha = 0.4f;                   // 0x820C9F6C
constexpr ml::mlVec kVecOrigin = {0.0f, 0.0f, 0.0f};  // 0x820EB760

template <typename T>
T* As(obj::objMsg_s* msg) {
  return reinterpret_cast<T*>(msg);
}

uint32_t& WordOf(obj::objMsg_s* msg) {
  return As<support::supportPinataMsgWord_s>(msg)->value;
}

Ptr<avatarInst_s>& AvatarIn(obj::objMsg_s* msg) {
  return As<support::supportPinataMsgAvatar_s>(msg)->avatar;
}

// Whether the avatar is in a scene and not on its delete list.
bool IsStaying(const avatarInst_s* avatar) {
  return avatar->scene != nullptr && avatar->deleteListNode.prevPtr == nullptr;
}

// Whether the juice's opponent has the game id of `inst`.
bool OpponentIs(const pinatajuiceInst_s* juice, const avatarInst_s* inst) {
  const game::gameIdComplete_s* id = avatar::avatarInstGetGameId(inst);
  return juice->opponentId.key == id->key && juice->opponentId.id == id->id && juice->opponentId.save == id->save && juice->opponentId.index == id->index;
}

// A property bit set or cleared here only: nothing is sent.
void SetProperty(pinatajuiceInst_s* juice, uint32_t bit, bool on) {
  juice->props = on ? (juice->props | bit) : (juice->props & ~bit);
}

// A live message for the juice (message 124): the properties, an owner or the maturity unpacked from it, or the net
// sync handler of its id called with the message and its offset.
void HandleLiveMessage(avatarInst_s* avatar, const pinataactor::pinataactorMsgLive_s* msg) {
  const live::liveMsg_s* live = msg->msg;
  const uint32_t offset = msg->offset;
  switch (msg->liveId) {
    case kLiveProperties:
      JuiceOf(avatar)->props = pinatajuiceNetSyncReadProperties(live, offset);
      return;
    case kLiveRenameProposal:
      pinatajuiceNetSyncHandleRenameProposal(avatar, live, offset);
      return;
    case kLiveRenamed:
      pinatajuiceNetSyncHandleRenamed(avatar, live, offset);
      return;
    case kLiveAvatarOwner: {
      const int32_t owner = pinatajuiceNetSyncReadOwner(live, offset);
      support::supportPinataMsg_Send_SetOwner(avatar, owner);
      if (owner == 0) {
        pinatajuice_meDropToGround(avatar);
      }
      return;
    }
    case kLiveInteractionPossible:
      pinatajuiceNetSyncReceiveInteractionPossible(avatar, live, offset);
      return;
    case kLiveSetOpponent:
      pinatajuiceNetSyncHandleSetOpponent(avatar, live, offset);
      return;
    case kLiveCrateUnpacked:
      if (IsStaying(avatar)) {
        entity::meEntityAvatarPinataCrateTellTargetItsUnpacked(nullptr, avatar);
      }
      return;
    case kLiveCalloutExec:
      support::supportPinataAvatarNetSyncHandleCalloutExec(avatar, live, offset);
      return;
    case kLiveSwitchState:
      support::meHandleSwitchState(avatar, live, offset);
      return;
    case kLiveAccessoryReaction:
      if (IsStaying(avatar)) {
        cursor::cursorMarker_meReactToAccessory(avatar);
      }
      return;
    case kLiveMarked:
      pinatajuiceNetSyncReceiveMarked(avatar, live, offset);
      return;
    case kLiveMature: {
      const uint32_t mature = pinatajuiceNetSyncReadMature(live, offset);
      avatar->_pinata.isMature = mature;
      pinataavatar::pinataavatarInstSetMature(avatar, mature);
      return;
    }
    case kLiveProperty:
      pinatajuiceNetSyncHandleProperty(avatar, live, offset);
      return;
    default:
      return;
  }
}

// Message 173, put down in the garden: the matrix rebuilt, a pending drop and select sent to the avatar, the tag added
// to the garden budget, and the last director set to the default user's session key (0xFF without one).
void HandleLanded(pinatajuiceInst_s* juice, avatarInst_s* avatar) {
  avatar::avatarMtxBuild(avatar);
  juice->avatar->_volume.lastTickUpdated = 0;
  if (juice->dropOnLanding != 0) {
    avatarInst_s* owner = juice->avatar;
    pinatajuiceInst_s* ownerJuice = JuiceOf(owner);
    support::supportPinataMsgAvatar_s dropped{};
    obj::objMsgInit(&dropped.head, kMsgDropped);
    obj::objInstSendMsg(AsObjInst(owner), &dropped.head);
    pinatajuiceClearPickedUp(ownerJuice);
    ownerJuice->pickup.offset = 0.0f;
    juice->dropOnLanding = 0;
  }
  if (juice->selectOnLanding != 0) {
    support::supportPinataMsg_Send_CursorSelect(AsObjInst(juice->avatar), 0u, nullptr);
    juice->selectOnLanding = 0;
  }
  garden::gardenBudgetAddTag(juice->tag, juice->tagClass);
  const uint32_t user = ui::uiSystemInstGetUserIndex();
  juice->lastDirectedBy = live::liveUserGroupIsUserSet(user) != 0 ? static_cast<uint8_t>(live::liveUserGroupGetSessionKey(user, 0)) : 0xFF;
}

// Message 160, an avatar removed: its relations dropped, the opponent cleared when it was the opponent (with the
// display closed when the scene has a cursor to show one), and the creator and the waiting avatar forgotten when it was
// them.
void HandleAvatarRemoved(pinatajuiceInst_s* juice, avatarInst_s* removed) {
  pinatajuiceRelationsAvatarRemoved(juice, &juice->juiceRelations, removed, 0);
  if (OpponentIs(juice, removed)) {
    ClearGameId(&juice->opponentId);
    const cursor::cursorMain_s* cursors = CursorsOf(juice->avatar->scene);
    if (cursors != nullptr && cursors->main != nullptr) {
      ui::uiGameAvatarCloseDisplay(nullptr, juice->avatar, 1);
    }
  }
  if (removed == juice->creator) {
    juice->creator = nullptr;
  }
  if (removed == juice->objToNotifyOnSceneInsert) {
    juice->objToNotifyOnSceneInsert = nullptr;
  }
}

// Message 290, an avatar's value changed: the relations marked dirty when it is in a scene, and the juice's status
// checked when it is a shown animal without an owner.
void HandleValueChanged(pinatajuiceInst_s* juice, const avatarInst_s* changed) {
  if (changed->scene != nullptr) {
    SetProperty(juice, kPropertyDirtyRelations, true);
  }
  if (ClassOf(changed) != kClassAnimal) {
    return;
  }
  if (avatar::avatarInstGetBody(changed) != nullptr && !BodyFlag(changed, kBodyFlagShown)) {
    return;
  }
  const pinatajuiceInst_s* changedJuice = JuiceOf(changed);
  if (changedJuice == nullptr || changedJuice->owner != 0) {
    return;
  }
  pinatajuiceStatusCheck(juice);
}

// Message 299, a cursor targets the pinata: when it is one of the box's two cursors in the scene (of the given state),
// its display shown (or closed, with ability 94 taken away when the action query offers it), then the cursor's actions
// modified.
void HandleCursorTarget(avatarInst_s* avatar, const support::supportPinataMsgCursorTarget_s* msg) {
  cursor::cursorInst_s* cursor = msg->cursor;
  const cursor::cursorMain_s* cursors = CursorsOf(app::appSceneGetSceneInState(msg->sceneId));
  const cursor::cursorInst_s* main = cursors != nullptr ? cursors->main.get() : nullptr;
  const cursor::cursorInst_s* couch = cursors != nullptr ? cursors->couch.get() : nullptr;
  if (cursor != main && cursor != couch) {
    return;
  }
  if (msg->shown != 0) {
    ui::uiGameAvatarShowDisplay(cursor, avatar);
  } else {
    ui::uiGameAvatarCloseDisplay(cursor, avatar, 0);
    uint32_t action[kActionSize / sizeof(uint32_t)] = {};
    if (support::supportPinataMsg_Send_ActionQuery(avatar, 3, 1, action) != 0 && action[0] == kActionInfoDisplay) {
      support::supportPinataMsg_Send_AbilityModify(avatar, kActionInfoDisplay, 0);
    }
  }
  // The guest passes the scene third, which nothing reads.
  meModifyActions(avatar, cursor, 0, msg->shown);
}

// Message 293, an ability's word in the table set; answered 1 when that changed it.
void HandleAbilityModify(pinatajuiceInst_s* juice, support::supportPinataMsgAbilityModify_s* msg) {
  msg->taken = 0;
  uint32_t* abilities = juice->abilities;
  if (abilities != nullptr && abilities[msg->ability] != msg->state) {
    abilities[msg->ability] = msg->state;
    msg->taken = 1;
  }
}

// Message 295, an ability used: a fresh use of the rotate tool turns the axis back a quarter (3 after 0), starts its
// cooldown and takes the ability away; the use is answered, and a local cursor carrying the pinata sends the rotation.
void HandleAbilityUse(pinatajuiceInst_s* juice, avatarInst_s* avatar, support::supportPinataMsgAction_s* msg) {
  const support::supportPinataActionExec_s* action = msg->action;
  if (action == nullptr || action->action != static_cast<uint32_t>(kToolRotate) || msg->trigger != nullptr) {
    return;
  }
  const cursor::cursorInst_s* cursor = cursor::cursorMainGetCursorCarryingAvatar(avatar);
  if (juice->rotate.flags == 0) {
    juice->rotate.flags = kAxisCooldown;
    juice->rotate.axis = juice->rotate.axis > 0 ? juice->rotate.axis - 1 : 3;
    support::supportPinataMsg_Send_AbilityModify(juice->avatar, static_cast<uint32_t>(kToolRotate), 0);
  }
  msg->answer = 1;
  if (cursor != nullptr && IsLocalCursor(cursor)) {
    cursor::cursorMarkerNetSyncSendRotateItem(cursor->marker);
  }
}

// An action of the juice's table, null without a table.
uint32_t* ActionOf(const pinatajuiceInst_s* juice, uint32_t group, uint32_t slot) {
  uint8_t* actions = juice->actions;
  return actions != nullptr ? reinterpret_cast<uint32_t*>(actions + (group * kActionGroupSize + slot) * kActionSize) : nullptr;
}

// Message 296, an action queried: its 16 bytes copied out.
void HandleActionQuery(const pinatajuiceInst_s* juice, support::supportPinataMsgActionQuery_s* msg) {
  const uint32_t* action = ActionOf(juice, msg->group, msg->slot);
  if (action == nullptr) {
    return;
  }
  std::memmove(msg->action.get(), action, kActionSize);
  msg->answer = 1;
}

// Message 297, an action modified: its 16 bytes replaced unless its first three words are the same already; the reply
// (+24) names the action in the table, which the button menu refreshes the slot showing it by.
void HandleActionModify(pinatajuiceInst_s* juice, support::supportPinataMsgActionModify_s* msg) {
  uint32_t* action = ActionOf(juice, msg->group, msg->slot);
  if (action == nullptr) {
    return;
  }
  const uint32_t* changed = msg->action;
  if (changed != nullptr && action[0] == changed[0] && action[1] == changed[1] && action[2] == changed[2]) {
    return;
  }
  std::memmove(action, changed, kActionSize);
  msg->changed = action;
  msg->taken = 1;
}

// Message 479, can the pinata be placed: unless already decided, paving always can and others when they intersect
// nothing, the answer written to whichever of the three asked; outside a scene it cannot, and in one the garden budget
// decides unless the message says it was checked. Decided is set.
void HandleCanPlace(avatarInst_s* avatar, support::supportPinataMsgCanBePlaced_s* msg) {
  if (msg->decided == 0) {
    uint32_t free = 1;
    if (ClassOf(avatar) != kClassPaving) {
      free = pinatajuiceGetIsIntersectingOtherAvatars(avatar, msg->scene, msg->notify, msg->blockers, msg->ignore) == 0 ? 1u : 0u;
    }
    if (msg->placeable != 0) {
      msg->placeable = free;
    }
    if (msg->first != 0) {
      msg->first = free;
    }
    if (msg->second != 0) {
      msg->second = free;
    }
  }
  if (msg->placeable != 0) {
    if (avatar->scene == nullptr) {
      msg->placeable = 0;
      msg->first = 0;
    } else if (msg->budgetChecked == 0) {
      msg->placeable = static_cast<uint32_t>(garden::gardenBudgetGetIsTagAvailable(TagOf(avatar), static_cast<int32_t>(ClassOf(avatar))));
    }
  }
  msg->decided = 1;
}

// Message 260, the owner set; a host tells the others, except while a shop gives its items to the garden.
void HandleSetOwner(pinatajuiceInst_s* juice, int32_t owner) {
  pinatajuiceSetOwner(juice, owner);
  if (!live::IsHosting() || support::supportPinataServiceGetWorkspace()->givingToGarden != 0) {
    return;
  }
  if (juice->avatar->scene != nullptr) {
    pinatajuiceNetSyncSendAvatarOwner(juice->avatar, owner);
  }
}

// Message 276, the pinata picked up: taken off the A star graph and the diggable surface while it affects them.
void HandlePickedUp(pinatajuiceInst_s* juice, avatarInst_s* avatar) {
  const pinatajuiceInst_s* avatarJuice = JuiceOf(avatar);
  if (avatarJuice != nullptr && avatarJuice->isAffectingAStar != 0) {
    pinataobj::pinataobjAffectAStar(avatar, 0);
  }
  if (juice->isAffectingDiggableSurface != 0) {
    pinatajuiceAffectDiggableSurface(juice, juice->avatar, 0);
  }
}

// Message 316, an avatar gone for good: its relations dropped with their reactions (unless it is a decoy), the creator
// forgotten when it was it, and the flag taken off when it is this pinata.
void HandleAvatarGone(pinatajuiceInst_s* juice, avatarInst_s* gone) {
  if (support::supportPinataObjIsDecoy(gone) == 0) {
    pinatajuiceRelationsAvatarRemoved(juice, &juice->juiceRelations, gone, 1);
  }
  if (gone == juice->creator) {
    juice->creator = nullptr;
  }
  if (gone == juice->avatar && juice->isFlagged != 0) {
    pinatajuiceSetIsFlagged(juice, 0);
  }
}

// Message 456, an impact, given to the juice's impact function at full force (a position or direction the message leaves
// out is the origin).
void HandleImpact(const pinatajuiceInst_s* juice, avatarInst_s* avatar, const support::supportPinataMsgImpactInstantDestruction_s* msg) {
  const pinatajuiceOnImpactFunc onImpact = juice->onImpact;
  if (onImpact == nullptr) {
    return;
  }
  const ml::mlVec* dir = msg->dir;
  const ml::mlVec* pos = msg->pos;
  onImpact(avatar, msg->from, pos != nullptr ? pos : &kVecOrigin, dir != nullptr ? dir : &kVecOrigin, msg->kind, 1, 1);
}

// Message 476, the avatar made a resident: unless it is a pest or a helper, the memory of what it saw is emptied when
// the message asks for a fresh start.
void HandleSetResident(const pinatajuiceInst_s* juice, const avatarInst_s* avatar, const support::supportPinataMsgWords2_s* msg) {
  if (msg->first == 0 || support::supportPinataTagIsPest(TagOf(avatar)) != 0 || support::supportPinataTagIsHiredHelp(TagOf(avatar)) != 0 || msg->second != 1) {
    return;
  }
  const requirements::requirementsMemoryUnit_s* memory = juice->memoryRequirements;
  if (memory == nullptr) {
    return;
  }
  ds::dsList_s* events = memory->memory;
  events->listSize = 0;
  events->top = events->base;
}

// Message 502, the opponent set; a host tells the others when it is another one.
void HandleSetOpponent(pinatajuiceInst_s* juice, avatarInst_s* avatar, const avatarInst_s* opponent) {
  if ((opponent == nullptr || !OpponentIs(juice, opponent)) && live::IsHosting()) {
    pinatajuiceNetSyncSendSetOpponent(avatar, opponent);
  }
  pinatajuiceSetOpponent(juice, opponent);
}

// Messages 317 and 320, an avatar packed into a crate or taken out: this pinata's alpha, unless it is an actor.
void HandlePacked(pinatajuiceInst_s* juice, const avatarInst_s* avatar, const avatarInst_s* packed, float alpha) {
  if (packed == avatar && !IsActorKind(avatar)) {
    juice->colour.persistentAlphaScalar = alpha;
  }
}

}  // namespace

// pinatajuiceInstMessageHandler(juice, msg): the juice's messages: its scene, owner, opponent, properties, abilities
// and actions, the live messages of its pinata, the placing and carrying of it, and the queries the game asks of it. It
// returns nothing: what the guest leaves in r3 is whatever a case last computed.
void pinatajuiceInstMessageHandler(pinatajuiceInst_s* juice, obj::objMsg_s* msg) {
  avatarInst_s* avatar = juice->avatar;
  switch (msg->id) {
    case kMsgSceneInsert:
      juice->garden = As<scene::sceneObjMsgSceneInsert_s>(msg)->scene->game->garden;
      return;
    case kMsgLive:
      HandleLiveMessage(avatar, As<pinataactor::pinataactorMsgLive_s>(msg));
      return;
    case kMsgAvatarRemoved:
      HandleAvatarRemoved(juice, AvatarIn(msg));
      return;
    case kMsgSceneReady:
      if (juice->objToNotifyOnSceneInsert != nullptr) {
        support::supportMsg_Send_NotifyOfAvatarInserted(actor::AsObj(juice->objToNotifyOnSceneInsert.get()), avatar);
        juice->objToNotifyOnSceneInsert = nullptr;
      }
      return;
    case kMsgLanded:
      HandleLanded(juice, avatar);
      return;
    case kMsgGetOwner:
      WordOf(msg) = static_cast<uint32_t>(juice->owner);
      return;
    case kMsgSetOwner:
      HandleSetOwner(juice, static_cast<int32_t>(WordOf(msg)));
      return;
    case kMsgPickedUp:
      HandlePickedUp(juice, avatar);
      return;
    case kMsgDropped:
      juice->sessionKey = kSessionKeyDropped;
      return;
    case kMsgValueChanged:
      HandleValueChanged(juice, AvatarIn(msg));
      return;
    case kMsgAbilityQuery:
      pinatajuiceHandleAbilityQuery(juice, avatar, As<support::supportPinataMsgAbilityQuery_s>(msg));
      return;
    case kMsgAbilityModify:
      HandleAbilityModify(juice, As<support::supportPinataMsgAbilityModify_s>(msg));
      return;
    case kMsgAbilityUse:
      HandleAbilityUse(juice, avatar, As<support::supportPinataMsgAction_s>(msg));
      return;
    case kMsgActionQuery:
      HandleActionQuery(juice, As<support::supportPinataMsgActionQuery_s>(msg));
      return;
    case kMsgActionModify:
      HandleActionModify(juice, As<support::supportPinataMsgActionModify_s>(msg));
      return;
    case kMsgCursorTarget:
      HandleCursorTarget(avatar, As<support::supportPinataMsgCursorTarget_s>(msg));
      return;
    case kMsgAvatarGone:
      HandleAvatarGone(juice, AvatarIn(msg));
      return;
    case kMsgPacked:
      HandlePacked(juice, avatar, AvatarIn(msg), kOwnedAlpha);
      return;
    case kMsgUnpacked:
      HandlePacked(juice, avatar, AvatarIn(msg), 1.0f);
      return;
    case kMsgQueryRottable:
    case kMsgQuery441:
    case kMsgCanSuck:
      WordOf(msg) = 0;
      return;
    case kMsgStoreMark:
      SetProperty(juice, kPropertyStoreMarked, WordOf(msg) != 0);
      return;
    case kMsgImpact:
      HandleImpact(juice, avatar, As<support::supportPinataMsgImpactInstantDestruction_s>(msg));
      return;
    case kMsgSetXZ: {
      const auto* move = As<support::supportPinataMsgSetXZ_s>(msg);
      if (avatar->scene != nullptr) {
        juice->onSetXZ(move->target, move->pos, move->rot);
      }
      return;
    }
    case kMsgSetResident:
      HandleSetResident(juice, avatar, As<support::supportPinataMsgWords2_s>(msg));
      return;
    case kMsgCanPlace:
      HandleCanPlace(avatar, As<support::supportPinataMsgCanBePlaced_s>(msg));
      return;
    case kMsgSetOpponent:
      HandleSetOpponent(juice, avatar, AvatarIn(msg));
      return;
    case kMsgGetOpponent:
      AvatarIn(msg) = game::gameIdFindOwner(&juice->opponentId, 1, 1);
      return;
    case kMsgGetBabyCount: {
      pinatajuiceRelationQuery_s count{};
      count.type = kRelationBaby;
      ds::dsListIterateAll(juice->juiceRelations.units, meCountById, &count);
      WordOf(msg) = count.result;
      return;
    }
    case kMsgIsAvailableForInteraction:
      if ((juice->props & kPropertiesBusy) != 0) {
        WordOf(msg) = 0;
      }
      return;
    case kMsgSetDirector:
      juice->tagBeforeTransmute = static_cast<int32_t>(WordOf(msg));
      return;
    case kMsgGetSubject:
      WordOf(msg) = juice->isSubjectOfSpecialAbility;
      return;
    case kMsgSetSubject:
      juice->isSubjectOfSpecialAbility = WordOf(msg);
      return;
    case kMsgSetMarkedForSale:
      SetProperty(juice, kPropertyMarkedForSale, WordOf(msg) != 0);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_8251CF58, pinatajuiceInstMessageHandler);

}  // namespace detip::native::pinatajuice
