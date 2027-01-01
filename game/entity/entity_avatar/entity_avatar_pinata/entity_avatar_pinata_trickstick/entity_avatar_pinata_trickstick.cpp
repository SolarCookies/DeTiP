// entity_avatar_pinata_trickstick, native: the trick stick that teaches pinatas tricks: its class, its construction,
// its tick (back to standing once a trick animation ends, its abilities kept up to date), its messages and its
// abilities.

#include <cstdint>

#include "core/native.h"
#include "game/actor/actor_types.h"
#include "game/anim/anim_types.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_message_support.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_trickstick/entity_avatar_pinata_trickstick.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_trickstick/entity_avatar_pinata_trickstick_pending.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_animal/entity_body_pinata_animal_tricks.h"
#include "game/entity/entity_body_types.h"
#include "game/live/live_session/live_session_send.h"
#include "game/obj/obj.h"
#include "game/obj/obj_message.h"
#include "game/stats/stats_types.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_types.h"

namespace detip::native::entity {

using avatar::avatarInst_s;

namespace {

constexpr int32_t kDefIdTrickStick = 60;  // objDefId_e of the class

constexpr uint32_t kDirtyTrickStick = 0x00200000;  // the dirty flag the stick and its cursor take on a change

constexpr const char* kAnimStand = "stand";  // 0x8212D0D4
// The animations of the four tricks: poke, learn and the first and second tricks (0x8212EB14 to 0x8212EB2C).
constexpr const char* kTrickAnims[] = {"poke", "learn", "trick1", "trick2"};
constexpr const char* kNameFormat = "TrickStick of %s";  // 0x8212EB00
constexpr int32_t kTrickCount = 4;

constexpr uint32_t kActionFirstTrick = 179;  // the first action: show a trick (180 when the animal can learn one)
constexpr uint32_t kAbilityTrickOne = 181;
constexpr uint32_t kAbilityTrickTwo = 182;
constexpr uint32_t kActionNone = 220;        // what a missing action reads as
constexpr uint32_t kActionGroupUse = 3;
constexpr uint32_t kStageStarter = 2;        // a player below this stage cannot have the stick show a trick

// The pinata flag bytes of the animal's body that keep it from showing a trick (its body's flags at +1040 on).
constexpr uint32_t kTricksBusy[] = {5, 2, 14, 52, 62, 30, 23, 56, 8};

constexpr uint16_t kAnimEventWateringCan = 55;  // the anim event that shows the trick
constexpr uint32_t kImpactTrick = 9;
constexpr int32_t kToolActionPoke = 7;
constexpr int32_t kToolActionLearn = 8;
constexpr int32_t kToolActionTrickOne = 9;
constexpr int32_t kToolActionTrickTwo = 10;
constexpr uint32_t kNoKey = 0xFFFFFFFFu;

constexpr uint32_t kMsgAnimEvent = 11;
constexpr uint32_t kMsgBegin = 163;
constexpr uint32_t kMsgGetPoliteName = 261;
constexpr uint32_t kMsgActionExecute = 295;
constexpr uint32_t kMsgActionQuery = 296;
constexpr uint32_t kMsgGetMode = 310;
constexpr uint32_t kMsgSetMode = 311;
constexpr uint32_t kMsgSetTarget = 631;

// The cursor as the object it is.
obj::objInst_s* CursorObj(cursor::cursorInst_s* cursor) {
  return reinterpret_cast<obj::objInst_s*>(cursor);
}

// The animal's body (its actor part's body), where its tricks are.
entityBodyPinataAnimalInst_s* AnimalBody(avatarInst_s* animal) {
  auto* actor = reinterpret_cast<actor::actorInst_s*>(reinterpret_cast<uint8_t*>(animal) + PartOffset<actor::actorInst_s>(avatar_support::AvatarSizes().instance));
  return EntityAnimalBodyOf(actor->body);
}

// The stick and its cursor flagged as changed.
void FlagChanged(avatarInst_s* stick) {
  cursor::cursorInst_s* cursor = TrickStickOf(stick)->cursor;
  stick->objectInstance._netsync.actualDirtyFlags |= kDirtyTrickStick;
  if (cursor != nullptr) {
    CursorObj(cursor)->_netsync.actualDirtyFlags |= kDirtyTrickStick;
  }
}

// The cursor's tool action sent to the host for a trick on the animal.
void SendToolAction(cursor::cursorInst_s* cursor, int32_t action, avatarInst_s* animal) {
  cursor::cursorNetSyncSendToolAction(cursor, action, animal, nullptr, nullptr, 0u, 0u);
}

// The anim event from a watering can at an animal: the trick shown, when the cursor is this box's. A host does it (1
// impacts the animal, 2 teaches it a trick for the user's session, 3 and 4 ask for the first or second trick it knows);
// a client sends it as a tool action (7 to 10).
void ShowTrick(avatarInst_s* stick) {
  entityAvatarPinataTrickStickInst_s* part = TrickStickOf(stick);
  avatarInst_s* animal = part->animal;
  if (animal == nullptr) {
    return;
  }
  const int32_t trick = part->trick;
  if (static_cast<uint32_t>(trick - 1) >= static_cast<uint32_t>(kTrickCount)) {
    return;
  }
  cursor::cursorInst_s* cursor = part->cursor;
  if (!obj::IsLocal(CursorObj(cursor))) {
    return;
  }
  switch (trick) {
    case 1:
      if (live::IsClient()) {
        SendToolAction(cursor, kToolActionPoke, animal);
      } else {
        support::supportPinataMsg_Send_Impact(animal, stick, nullptr, 0u, kImpactTrick, 0u, cursor::cursorInstGetSessionKey(cursor), cursor);
      }
      break;
    case 2: {
      if (live::IsClient()) {
        SendToolAction(cursor, kToolActionLearn, animal);
        break;
      }
      entityBodyPinataAnimalInst_s* body = AnimalBody(animal);
      if (body->_tricks.learningWindowActive == 0) {
        break;
      }
      const uint32_t user = ui::uiSystemInstGetUserIndex();
      if (live::liveUserGroupGetMember(user) != 0) {
        entityBodyPinataAnimalTricksLearnTrick(body, live::liveUserGroupGetSessionKey(user, 0u), -1);
      } else {
        entityBodyPinataAnimalTricksLearnTrick(body, kNoKey, -1);
      }
      break;
    }
    case 3:
    case 4: {
      entityBodyPinataAnimalInst_s* body = AnimalBody(animal);
      const uint32_t known = trick == 3 ? body->_tricks.primaryTrickLearnt : body->_tricks.secondaryTrickLearnt;
      if (static_cast<int32_t>(known) != 1) {
        break;
      }
      if (live::IsClient()) {
        SendToolAction(cursor, trick == 3 ? kToolActionTrickOne : kToolActionTrickTwo, animal);
      } else {
        // The original passes a third argument (1), which the native definition does not take.
        entityBodyPinataAnimalTricksRequestTrick(body, trick == 3 ? kTrickPrimary : kTrickSecondary);
      }
      break;
    }
    default:
      break;
  }
}

// A trick (1 to 4) started unless it is shown: the stick flagged, its animation played and its abilities set.
void StartTrick(avatarInst_s* stick, int32_t trick) {
  entityAvatarPinataTrickStickInst_s* part = TrickStickOf(stick);
  if (part->trick == trick) {
    return;
  }
  FlagChanged(stick);
  part->trick = trick;
  avatar::PlayAnim(stick, kTrickAnims[trick - 1]);
  meSetAbilitiesDueToNewTargetOrModeChangeOrWhatever(stick);
}

// The stick (and its cursor) flagged, standing, with its abilities set.
void Stand(avatarInst_s* stick) {
  FlagChanged(stick);
  TrickStickOf(stick)->trick = 0;
  avatar::PlayAnim(stick, kAnimStand);
  meSetAbilitiesDueToNewTargetOrModeChangeOrWhatever(stick);
}

// The construct slot: the guest's constructor takes the instance alone.
int32_t ConstructSlot(obj::objInst_s* inst, [[maybe_unused]] const obj::objParams_s* params, [[maybe_unused]] int32_t fromStream) {
  return static_cast<int32_t>(entityAvatarPinataTrickStick_meInstConstruct(avatar_support::AsAvatar(inst)));
}

void Tick(avatarInst_s* stick) {
  entityAvatarPinataTrickStick_meInstTick(stick);
}

}  // namespace

// entityAvatarPinataTrickStick_meGetSize(sizeInfo): a stick's instance and parameter sizes (3792 and 616 bytes on the
// guest). Native only: the guest's table holds the camera target's meGetSize (8231FB10), which reports the same sizes
// there; natively the camera target's struct is not the stick's, so the stick sizes itself.
void entityAvatarPinataTrickStick_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = avatar_support::EntityInstanceSize<entityAvatarPinataTrickStickInst_s>();
  sizeInfo->parameters = avatar_support::PinataAvatarParamsSize();
}

// entityAvatarPinataTrickStickClassFuncGet(): the trick stick's function table, the pinata avatar's with the stick's
// own functions over it, filled on the first call (the init is inlined).
obj::objFunc_s* entityAvatarPinataTrickStickClassFuncGet() {
  auto& table = avatar_support::ClassFuncs<entityAvatarPinataTrickStickInst_s>();
  return avatar_support::ClassFuncGet(table, [&table] {
    pinataavatar::pinataavatarFunc_s* funcs = table.funcs;
    pinataavatar::pinataavatarClassFuncInit(funcs);
    obj::objFunc_s& objFuncs = funcs->avatar.objFunctions;
    objFuncs.getSize = entityAvatarPinataTrickStick_meGetSize;
    objFuncs.constructor = ConstructSlot;
    objFuncs.destructor = obj::objNullDestructor;  // nullsub_1 on the guest
    objFuncs.message = avatar_support::MessageSlot<entityAvatarPinataTrickStick_meInstMessage>;
    funcs->avatar.tickX = Tick;
    funcs->avatar.draw = pinataavatar::pinataavatarInstDraw;  // j_pinataavatarInstDraw on the guest
  });
}
DETIP_NATIVE(sub_82376CC0, entityAvatarPinataTrickStickClassFuncGet);

// entityAvatarPinataTrickStick_meInstConstruct(stick): standing, without an animal. Returns 1.
uint32_t entityAvatarPinataTrickStick_meInstConstruct(avatarInst_s* stick) {
  TrickStickOf(stick)->animal = nullptr;
  Stand(stick);
  return 1;
}
DETIP_NATIVE(sub_82376D58, entityAvatarPinataTrickStick_meInstConstruct);

// entityAvatarPinataTrickStick_meInstTick(stick): a trick (1 to 4) stands again when its animation ends; the abilities
// set again while it points at an animal; then the pinata avatar's tick.
void entityAvatarPinataTrickStick_meInstTick(avatarInst_s* stick) {
  entityAvatarPinataTrickStickInst_s* part = TrickStickOf(stick);
  const int32_t trick = part->trick;
  if (trick > 0 && trick <= kTrickCount && avatar::avatarAnimIsStreamAtEnd(stick, 0u) != 0 && part->trick != 0) {
    Stand(stick);
  }
  if (part->animal != nullptr) {
    meSetAbilitiesDueToNewTargetOrModeChangeOrWhatever(stick);
  }
  pinataavatar::pinataavatarInstTick(stick);
}
DETIP_NATIVE(sub_82376DF8, entityAvatarPinataTrickStick_meInstTick);

// entityAvatarPinataTrickStick_meInstMessage(stick, msg): its name printed (261), the tool list told of it (163), a
// watering can's anim event at the animal shows the trick (11), the trick actions (295, 179 to 182) start a trick and
// are answered, its trick asked (310) and set (311, 0 standing), its cursor set (631). Then the pinata avatar's
// handler, whose answer it returns.
uint32_t entityAvatarPinataTrickStick_meInstMessage(avatarInst_s* stick, obj::objMsg_s* msg) {
  entityAvatarPinataTrickStickInst_s* part = TrickStickOf(stick);
  switch (msg->id) {
    case kMsgGetPoliteName: {
      auto* name = reinterpret_cast<entityAvatarPinataTrickStickMsgName_s*>(msg);
      const stats::statsManagerUnit_s* unit = avatar_support::PinataAvatarOf(stick)->juice.statsUnit;
      const stats::statsCommon_s* stats = unit != nullptr ? unit->common.get() : nullptr;
      // The stick's name in its stats. Without stats the original prints from guest address 4; natively nothing.
      const char* stickName = stats != nullptr ? stats->name : "";
      libcmt::sprintf_s(name->buffer, name->size, kNameFormat, stickName);
      break;
    }
    case kMsgBegin: {
      cursor::cursorTool_s* tool = cursor::cursorInstGetTool(part->cursor);
      cursor::cursorTarget_s* list = cursor::cursorInstGetTarget(cursor::cursorToolGetCursor(tool));
      if (list != nullptr) {
        cursor::cursorTargetToolListAddAvatar(list, cursor::cursorToolGetAvatar(tool));
      }
      break;
    }
    case kMsgAnimEvent: {
      const auto* event = reinterpret_cast<const support::supportPinataMsgAnimationEvent_s*>(msg)->event.get();
      if (event->eventId == kAnimEventWateringCan) {
        ShowTrick(stick);
      }
      break;
    }
    case kMsgActionExecute: {
      auto* action = reinterpret_cast<support::supportPinataMsgAction_s*>(msg);
      const support::supportPinataActionExec_s* exec = action->action;
      const uint32_t index = (exec != nullptr ? exec->action : kActionNone) - kActionFirstTrick;
      if (index < static_cast<uint32_t>(kTrickCount)) {
        StartTrick(stick, static_cast<int32_t>(index) + 1);
        action->answer = 1u;
      }
      break;
    }
    case kMsgGetMode: {
      auto* mode = reinterpret_cast<entityAvatarPinataTrickStickMsgTrick_s*>(msg);
      mode->handled = 1u;
      mode->trick = part->trick;
      break;
    }
    case kMsgSetMode: {
      auto* mode = reinterpret_cast<entityAvatarPinataTrickStickMsgTrick_s*>(msg);
      const int32_t trick = mode->trick;
      mode->handled = 1u;
      if (trick == part->trick) {
        break;
      }
      FlagChanged(stick);
      part->trick = trick;
      if (static_cast<uint32_t>(trick) <= static_cast<uint32_t>(kTrickCount)) {
        avatar::PlayAnim(stick, trick == 0 ? kAnimStand : kTrickAnims[trick - 1]);
      }
      meSetAbilitiesDueToNewTargetOrModeChangeOrWhatever(stick);
      break;
    }
    case kMsgSetTarget:
      part->cursor = reinterpret_cast<entityAvatarPinataTrickStickMsgCursor_s*>(msg)->cursor;
      break;
    default:
      break;
  }
  return pinataavatar::_pinataavatarMessageHandler(stick, msg);
}
DETIP_NATIVE(sub_82376ED8, entityAvatarPinataTrickStick_meInstMessage);

// meSetAbilitiesDueToNewTargetOrModeChangeOrWhatever(stick): the stick's use action (group 3) and trick abilities for
// the animal it points at: the first action teaches (180) when the animal can learn, else shows (179, needing a player
// past the starter stage when nothing can be learnt); abilities 181 and 182 show the first and second known tricks
// while the animal is free to. Without an animal, or while a trick is shown, all are off. Returns the last ability
// message's answer.
uint32_t meSetAbilitiesDueToNewTargetOrModeChangeOrWhatever(avatarInst_s* stick) {
  entityAvatarPinataTrickStickInst_s* part = TrickStickOf(stick);
  uint32_t action = kActionFirstTrick;
  uint32_t actionOn = 0;
  uint32_t trickOne = 0;
  uint32_t trickTwo = 0;
  avatarInst_s* animal = part->animal;
  if (animal != nullptr) {
    entityBodyPinataAnimalInst_s* body = AnimalBody(animal);
    action = kActionFirstTrick + (body->_tricks.learningWindowActive != 0 ? 1u : 0u);
    if (part->trick == 0) {
      actionOn = 1;
      player::playerInst_s* player = player::playerInstGetCurrentPlayer();
      if ((player == nullptr || static_cast<uint32_t>(player::playerInstGetStage(player)) < kStageStarter) && action == kActionFirstTrick) {
        actionOn = 0;
      }
      trickOne = body->_tricks.primaryTrickLearnt == 1 ? 1u : 0u;
      trickTwo = body->_tricks.secondaryTrickLearnt == 1 ? 1u : 0u;
      if (action == kActionFirstTrick && (trickOne != 0 || trickTwo != 0)) {
        uint32_t free = 1;
        for (const uint32_t busy : kTricksBusy) {
          if (body->pinataBody.pinataBody.flags[busy] != 0) {
            free = 0;
            break;
          }
        }
        trickOne &= free;
        trickTwo &= free;
      }
    }
  }
  // The action the query fills (the original's frame slot, which it does not clear first).
  support::supportPinataActionExec_s value{};
  support::supportPinataMsgActionQuery_s query{};
  obj::objMsgInit(&query.head, kMsgActionQuery);
  query.group = kActionGroupUse;
  query.action = &value.action;
  query.slot = 0u;
  query.answer = 0;
  avatar_support::AsObj(stick)->func->message(avatar_support::AsObj(stick), &query.head);
  if (static_cast<int32_t>(value.action) != static_cast<int32_t>(action)) {
    value.action = action;
    value.unknown_0C = 1u;
    support::supportPinataMsg_Send_ActionModify(stick, kActionGroupUse, 0u, &value.action);
  }
  support::supportPinataMsg_Send_AbilityModify(stick, action, actionOn);
  support::supportPinataMsg_Send_AbilityModify(stick, kAbilityTrickOne, trickOne);
  return support::supportPinataMsg_Send_AbilityModify(stick, kAbilityTrickTwo, trickTwo);
}
DETIP_NATIVE(sub_823776A0, meSetAbilitiesDueToNewTargetOrModeChangeOrWhatever);

// The trick stick's class getter put on the native object factory (native only: the guest's class table has it from
// the start). Runs once before the first stick is made.
void entityAvatarPinataTrickStickInstall() {
  obj::objDefSetClassFuncGet(kDefIdTrickStick, entityAvatarPinataTrickStickClassFuncGet);
}

}  // namespace detip::native::entity
