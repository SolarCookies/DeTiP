// entity_avatar_pinata_fertiliser, native: a bag of fertiliser being poured: its class, what its stats give it, and its
// pour anims through its modes (stage 1 game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_fertiliser.cpp).

#include <bit>
#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar_message_support.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_fertiliser.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_fertiliser_pending.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"
#include "game/obj/obj.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/stats/stats_types.h"
#include "game/support/support_pinata_msg_types.h"

namespace detip::native::entity {

namespace {

using avatar::avatarInst_s;

constexpr int32_t kDefIdFertiliser = 35;

// The messages the fertiliser handles.
constexpr uint32_t kMsgAnimEvent = 11;     // supportPinataMsgAnimationEvent_s
constexpr uint32_t kMsgActionExecute = 295;  // supportPinataMsgAction_s: the fertiliser answers at +12
constexpr uint32_t kMsgGetMode = 310;      // the fertiliser answers its mode at +4 and 1 at +8
constexpr uint32_t kMsgSetMode = 311;      // the mode at +4; the fertiliser answers 1 at +8
constexpr uint32_t kMsgSetTarget = 631;    // the cursor that pours it at +4

// 310 and 311: the mode and whether the fertiliser took the message.
struct ModeMsg {
  obj::objMsg_s head;
  int32_t mode;
  uint32_t handled;
};

// 631: the cursor that pours the fertiliser.
struct TargetMsg {
  obj::objMsg_s head;
  Ptr<cursor::cursorInst_s> cursor;
};

constexpr uint32_t kAnimEventPour = 72;   // the pour anim's event that spreads the fertiliser
constexpr uint32_t kActionStop = 7;
constexpr uint32_t kActionStart = 27;
constexpr uint32_t kAbilityUse = 27;
constexpr int32_t kToolActionPour = 11;

constexpr float kPourTime = 5.0f;                                  // 0x820E6E90
constexpr float kAlmostCycle = std::bit_cast<float>(0x3F7FBE77u);  // 0.999, 0x821618F8

// The juice's stats record. The original reads it through the juice's stats unit, and without one reads the guest's
// address 0 plus the field; a native fertiliser always has its stats.
const stats::statsAvatarFertiliser_s* JuiceStats(avatarInst_s* inst) {
  const auto* juice = static_cast<const pinatajuice::pinatajuiceInst_s*>(inst->_teamData.get());
  if (juice == nullptr || juice->statsUnit.get() == nullptr) {
    return nullptr;
  }
  return stats::StatsAs<stats::statsAvatarFertiliser_s>(juice->statsUnit->common.get());
}

// The class's slots: the shared size (the journal's getSize on the guest, sub_8234C728, which gives every 56 byte
// pinata entity part its 3832 bytes), and the constructor and tick on the avatar.
void GetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = avatar_support::EntityInstanceSize<entityAvatarPinataFertiliserInst_s>();
  sizeInfo->parameters = avatar_support::PinataAvatarParamsSize();
}

int32_t ConstructSlot(obj::objInst_s* inst, [[maybe_unused]] const obj::objParams_s* params, [[maybe_unused]] int32_t fromStream) {
  return static_cast<int32_t>(entityAvatarPinataFertiliser_meInstConstruct(avatar_support::AsAvatar(inst)));
}

}  // namespace

// entityAvatarPinataFertiliserClassFuncGet(): the fertiliser's function table, the pinata avatar's with its own slots
// over it (getSize, constructor, destructor, message, tick and draw).
obj::objFunc_s* entityAvatarPinataFertiliserClassFuncGet() {
  auto& table = avatar_support::ClassFuncs<entityAvatarPinataFertiliserInst_s>();
  return avatar_support::ClassFuncGet(table, [&table] {
    pinataavatar::pinataavatarClassFuncInit(table.funcs);
    obj::objFunc_s& objFuncs = table.funcs->avatar.objFunctions;
    objFuncs.getSize = GetSize;
    objFuncs.constructor = ConstructSlot;
    objFuncs.destructor = avatar_support::DestructSlot<entityAvatarPinataFertiliser_meInstDestruct>;
    objFuncs.message = avatar_support::MessageSlot<entityAvatarPinataFertiliser_meInstMessage>;
    table.funcs->avatar.tickX = entityAvatarPinataFertiliser_meInstTick;
    table.funcs->avatar.draw = pinataavatar::pinataavatarInstDraw;  // j_pinataavatarInstDraw on the guest
  });
}
DETIP_NATIVE(sub_8233C730, entityAvatarPinataFertiliserClassFuncGet);

// meInstConstruct (the fertiliser's)(inst): what the stats give the fertiliser (strength, effects, radius, its colour
// on the model), a full amount, and it starts standing in mode 1.
uint32_t entityAvatarPinataFertiliser_meInstConstruct(avatarInst_s* inst) {
  entityAvatarPinataFertiliserInst_s* part = FertiliserOf(inst);
  const stats::statsAvatarFertiliser_s* stats = JuiceStats(inst);
  part->strength = stats->pourMoveSpeed;
  part->pourCount = 0;
  part->amount = 1.0f;
  part->effectA = stats->fertiliserEffectMask;
  part->effectB = stats->catalystMask;
  part->radius = stats->pourSpeed;
  model::modelInst_s* model = inst->_model.draw;
  if (model != nullptr) {
    gl::glModelSetColourDisplacementInBaseTargetFormat(model, 0, stats->colour & 0xFFu, 1.0f);
  }
  model::modelInst_s* shown = inst->_model.draw;
  if (shown != nullptr) {
    uint8_t* switches = gl::glModelGetSwitchStates(shown);
    const uint32_t bits = stats->switchId;
    *switches = static_cast<uint8_t>((*switches & 0xFCu) | bits);
  }
  part->pour = {};
  part->callback = nullptr;
  part->pourTime = kPourTime;
  part->callbackData = nullptr;
  meFertiliserSetMode(inst, kFertiliserModeStand);
  return 1;
}
DETIP_NATIVE(sub_8233C7C8, entityAvatarPinataFertiliser_meInstConstruct);

// meInstDestruct (the fertiliser's)(inst): a fertiliser destroyed while pouring gives its cursor back its speed.
void entityAvatarPinataFertiliser_meInstDestruct(avatarInst_s* inst) {
  entityAvatarPinataFertiliserInst_s* part = FertiliserOf(inst);
  if (part->mode != kFertiliserModePour) {
    return;
  }
  cursor::cursorInst_s* target = part->target;
  if (target == nullptr) {
    return;
  }
  *cursor::cursorInstGetSpeedScale(target) = part->amount;
}
DETIP_NATIVE(sub_8233C8B0, entityAvatarPinataFertiliser_meInstDestruct);

// meInstTick (the fertiliser's)(inst): pouring into ends in the pour, the pour passes its cycle into the pour out of,
// and at the end of that the callback runs after one pour (or the fertiliser stands again); then the pinata avatar's
// tick.
void entityAvatarPinataFertiliser_meInstTick(avatarInst_s* inst) {
  entityAvatarPinataFertiliserInst_s* part = FertiliserOf(inst);
  const int32_t mode = part->mode;
  if (mode == kFertiliserModePourInto) {
    if (avatar::avatarAnimIsStreamAtEnd(inst, 0) != 0) {
      meFertiliserSetMode(inst, kFertiliserModePour);
    }
  } else if (mode == kFertiliserModePour) {
    if (avatar::avatarAnimHasStreamJustPassedCycle(inst, 0, kAlmostCycle) != 0) {
      meFertiliserSetMode(inst, kFertiliserModePourOutOf);
    }
  } else if (mode == kFertiliserModePourOutOf) {
    if (avatar::avatarAnimIsStreamAtEnd(inst, 0) != 0) {
      entityAvatarPinataFertiliserDoneFunc callback = part->callback;
      if (callback != nullptr && part->pourCount == 1) {
        callback(inst, part->callbackData);
      } else {
        meFertiliserSetMode(inst, kFertiliserModeStand);
      }
    }
  }
  pinataavatar::pinataavatarInstTick(inst);
}
DETIP_NATIVE(sub_8233C8D8, entityAvatarPinataFertiliser_meInstTick);

// meFertiliserSetMode(inst, mode): a new mode plays its anim: 1 stands, 2 pours into, 3 pours (the cursor's speed scale
// kept in amount while it takes the strength, the pour's cycle time the default's times radius), 4 pours out of it
// (the cursor's speed given back). The fertiliser can be used (ability 27) standing, and pouring out while it has no
// callback.
void meFertiliserSetMode(avatarInst_s* inst, int32_t mode) {
  entityAvatarPinataFertiliserInst_s* part = FertiliserOf(inst);
  if (part->mode == mode) {
    return;
  }
  part->mode = mode;
  switch (mode) {
    case kFertiliserModeStand:
      avatar::PlayAnim(inst, "stand1");
      break;
    case kFertiliserModePourInto:
      avatar::PlayAnim(inst, "pourinto");
      break;
    case kFertiliserModePour: {
      cursor::cursorInst_s* target = part->target;
      if (target != nullptr) {
        float* speed = cursor::cursorInstGetSpeedScale(target);
        const float strength = part->strength;
        part->amount = *speed;
        *speed = strength;
      }
      avatar::PlayAnim(inst, "pour");
      const float cycle = avatar::avatarAnimGetStreamDefaultCycleTime(inst);
      anim::animMixer_s* mixer = inst->_anim.mixer;
      if (mixer != nullptr) {
        avatar::animMixerSetStreamCycleTime(mixer, 0, part->radius * cycle);
      }
      break;
    }
    case kFertiliserModePourOutOf: {
      cursor::cursorInst_s* target = part->target;
      if (target != nullptr) {
        *cursor::cursorInstGetSpeedScale(target) = part->amount;
      }
      avatar::PlayAnim(inst, "pouroutof");
      break;
    }
    default:
      break;
  }
  const int32_t now = part->mode;
  uint32_t usable = 0;
  if (now == kFertiliserModeStand) {
    usable = 1;
  } else if (now == kFertiliserModePourOutOf) {
    usable = part->callback == nullptr ? 1u : 0u;
  }
  support::supportPinataMsg_Send_AbilityModify(inst, kAbilityUse, usable);
}
DETIP_NATIVE(sub_8233CB80, meFertiliserSetMode);

// meInstMessage (the fertiliser's)(inst, msg): action 27 starts the pour (mode 2) and action 7 too, the first answering
// 1 and the second 0; the pour anim's event 72 while its cursor is this box's fertilises the area around the pour (on a
// client, sent to the host as the cursor's tool action 11 instead) and counts a pour; 310 reads the mode, 311 sets it
// and 631 sets the cursor. Then the pinata avatar's handler, whose answer it returns.
uint32_t entityAvatarPinataFertiliser_meInstMessage(avatarInst_s* inst, obj::objMsg_s* msg) {
  entityAvatarPinataFertiliserInst_s* part = FertiliserOf(inst);
  switch (msg->id) {
    case kMsgActionExecute: {
      auto* action = reinterpret_cast<support::supportPinataMsgAction_s*>(msg);
      const support::supportPinataActionExec_s* exec = action->action;
      if (exec == nullptr) {
        break;
      }
      if (exec->action == kActionStop) {
        meFertiliserSetMode(inst, kFertiliserModePourInto);
        action->answer = 0;
      } else if (exec->action == kActionStart) {
        meFertiliserSetMode(inst, kFertiliserModePourInto);
        action->answer = 1;
      }
      break;
    }
    case kMsgAnimEvent: {
      const auto* event = reinterpret_cast<const support::supportPinataMsgAnimationEvent_s*>(msg)->event.get();
      if (event->eventId != kAnimEventPour) {
        break;
      }
      cursor::cursorInst_s* cursor = part->target;
      const obj::gameIdComplete_s& id = reinterpret_cast<const obj::objInst_s*>(cursor)->_id.complete;
      if (static_cast<int8_t>(obj::objIdIsLocal(id.key, id.save)) != -1) {
        break;
      }
      if (live::liveSessionInstIsClient(0) == 0) {
        // The cursor goes to the fertilise message as the word support_pinata_msg.h declares (its c).
        auto* garden = static_cast<pinatajuice::pinatajuiceInst_s*>(inst->_teamData.get())->garden.get();
        support::supportPinataFertiliseArea(garden, &part->pour, 0, part->effectA, part->effectB, cursor, part->pourTime);
      } else {
        cursor::cursorNetSyncSendToolAction(cursor, kToolActionPour, nullptr, cursor::cursorInstGetPos(cursor), nullptr, 0, 0);
      }
      ++part->pourCount;
      break;
    }
    case kMsgGetMode: {
      auto* mode = reinterpret_cast<ModeMsg*>(msg);
      mode->handled = 1;
      mode->mode = part->mode;
      break;
    }
    case kMsgSetMode: {
      auto* mode = reinterpret_cast<ModeMsg*>(msg);
      mode->handled = 1;
      meFertiliserSetMode(inst, mode->mode);
      break;
    }
    case kMsgSetTarget:
      part->target = reinterpret_cast<TargetMsg*>(msg)->cursor;
      break;
    default:
      break;
  }
  return pinataavatar::_pinataavatarMessageHandler(inst, msg);
}
DETIP_NATIVE(sub_8233C9B0, entityAvatarPinataFertiliser_meInstMessage);

// The fertiliser's class getter put on the native object factory (native only).
void entityAvatarPinataFertiliserInstall() {
  obj::objDefSetClassFuncGet(kDefIdFertiliser, entityAvatarPinataFertiliserClassFuncGet);
}

}  // namespace detip::native::entity
