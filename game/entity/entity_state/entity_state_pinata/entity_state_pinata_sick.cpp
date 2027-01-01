// entity_state_pinata_sick, native: the sick state: a sick pinata twitches, shows its sick effect and offers the
// doctor.

#include <cstdint>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/cheats/cheats_shops.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_anim2stand_support.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_sick.h"
#include "game/stats/stats.h"
#include "game/tags/tags.h"

namespace detip::native::entity {

using namespace anim2stand;

namespace {

constexpr uint32_t kNoEmitter = 0xFFFFFFFFu;

// The pinata body flag bytes the state reads (pinataactorBodyInst_s flags, from +0x410).
constexpr uint32_t kFlagNoSelect = 8;       // +0x418
constexpr uint32_t kFlagResident = 13;      // +0x41D the pinata lives in the garden
constexpr uint32_t kFlagWantResident = 80;  // +0x460 supportPinataMsg_Send_GetResident, inlined

// The juice's property of a pinata marked for the doctor.
constexpr uint32_t kJuiceMarkedForDoctor = 0x10;

// The doctor service's user while the player's doctor shortcut is on offer, and the pinatascriptPlayerStat_e that
// unlocks the shortcut.
constexpr uint8_t kDoctorServiceOffered = 254;
constexpr uint32_t kStatDoctorShortcut = 4634;

// actionCommand_e and the A button of the selected interface.
constexpr uint32_t kCommandNone = 0;
constexpr uint32_t kCommandSelectByInner = 3;
constexpr uint32_t kCommandSell = 9;
constexpr uint32_t kCommandCrateAdd = 122;
constexpr uint32_t kCommandDoctorCallOut = 152;
constexpr uint32_t kCommandDoctorCancelHeal = 154;
constexpr uint32_t kInterfaceSelected = 3;
constexpr uint32_t kVkA = 0;

constexpr uint32_t kLocatorZed = 26;         // the locator of the sick effect
constexpr uint32_t kMsgAvatarRemoved = 167;  // the effect goes with it

constexpr const char* kNameSickTwitch = "sicktwitch";
constexpr const char* kNameEmpty = "";

// The tag classes whose resident flag the A button checks (supportPinataMsg_Send_GetResident).
constexpr uint32_t kTagClassGarden = 0;
constexpr uint32_t kTagClassResident = 2;

// The serialise tree node of the death effect's name.
constexpr uint32_t kNodeDeathFx = 1001;

// The sick state's table (0x83EDDCE8) and its ready byte (0x83EDDD98).
actor::ClassFuncTable<actor::actorStateFunc_s>& SickFuncs() {
  static actor::ClassFuncTable<actor::actorStateFunc_s> table{New<actor::actorStateFunc_s>(), false};
  return table;
}

entityStatePinataSickInst_s* SickOf(obj::objInst_s* inst) {
  return reinterpret_cast<entityStatePinataSickInst_s*>(inst);
}

// The sick effect's emitter let go, when there is one.
void ReleaseSickEmitter(entityStatePinataSickInst_s* state, avatar::avatarInst_s* actor) {
  const uint32_t emitter = state->sickEmitterRef;
  if (emitter != kNoEmitter) {
    avatar::avatarEmitterReleaseFromRef(actor, emitter);
    state->sickEmitterRef = kNoEmitter;
  }
}

}  // namespace

// entityStatePinataSick_meGetSize(sizeInfo): the sizes of a sick state and of its parameters (432 and 472 bytes on the
// guest).
void entityStatePinataSick_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = sizeof(entityStatePinataSickInst_s);
  sizeInfo->parameters = sizeof(entityStatePinataSickParams_s);
}
DETIP_NATIVE(sub_8242C470, entityStatePinataSick_meGetSize);

// entityStatePinataSickClassFuncGet(): the sick state's function table, filled on the first call:
// entityStatePinataAnim2StandClassFuncInit's, with its own slots.
obj::objFunc_s* entityStatePinataSickClassFuncGet() {
  actor::ClassFuncTable<actor::actorStateFunc_s>& table = SickFuncs();
  return actor::ClassFuncGet(table, [&table] {
    actor::actorStateFunc_s* funcs = table.funcs;
    entityStatePinataAnim2StandClassFuncInit(funcs);
    funcs->obj.getSize = entityStatePinataSick_meGetSize;
    funcs->obj.constructor = entityStatePinataSick_meInstConstruct;
    funcs->obj.destructor = entityStatePinataSick_meInstDestruct;
    funcs->obj.message = entityStatePinataSick_meInstMessage;
    funcs->preAnim = entityStatePinataSick_meInstPreAnim;
  });
}
DETIP_NATIVE(sub_8242C488, entityStatePinataSickClassFuncGet);

// entityStatePinataSick_meInitNextTwitch(state): a random delay to the next twitch, a random twitch anim and its label.
void entityStatePinataSick_meInitNextTwitch(entityStatePinataSickInst_s* state) {
  state->twitchTimer = support::supportPinataActorStateAnimRandomGetTime(state->twitchMinDelay, state->twitchMaxDelay);
  const int32_t index = support::supportPinataActorStateAnimRandomGetNew(state->numAnims, &state->animCounter, 0);
  state->animIndex = index;
  avatar::avatarAnimTableGetLabel(kNameSickTwitch, index, kNameEmpty, state->twitchLabel);
}
DETIP_NATIVE(sub_8242C518, entityStatePinataSick_meInitNextTwitch);

// entityStatePinataSick_meInstConstruct(inst, params, fromStream): a new sick state takes its twitch delays, both
// sticks' translation modes, its twitch anims (the first twitch timed when there are any), the effect's locator, the
// normal mode and the death effect's name; a garden pinata's juice meter is hidden, and its juice's flag at +0x190 (the
// float icons' base joint override) raised when statsActorAnimalIsSpecialTag allows it. Selling and crating are
// switched off either way. Always succeeds.
int32_t entityStatePinataSick_meInstConstruct(obj::objInst_s* inst, const obj::objParams_s* params, int32_t fromStream) {
  entityStatePinataSickInst_s* state = SickOf(inst);
  entityBodyPinataInst_s* body = StateBody(&state->anim2Stand.state);
  avatar::avatarInst_s* actor = BodyActor(body);
  if (fromStream == 0) {
    const auto* own = reinterpret_cast<const entityStatePinataSickParams_s*>(params);
    state->twitchMinDelay = own->twitchMinDelay;
    state->twitchMaxDelay = own->twitchMaxDelay;
    SetBothStickTranslationModes(ActorBodyOf(body));
    // supportPinataActorStateAnimRandomSetup, inlined (its counter's address is never null).
    state->numAnims = avatar::avatarAnimTableGetAnimCount(actor, kNameSickTwitch);
    state->animCounter = 1;
    if (state->numAnims > 0) {
      entityStatePinataSick_meInitNextTwitch(state);
    }
    state->sickEmitterRef = kNoEmitter;
    const db::dbLocatorUnit_s* locator = avatar::avatarModelLocatorGetFirst(actor, kLocatorZed);
    state->mode = kSickModeNormal;
    state->zedLocator = static_cast<uint16_t>(locator != nullptr ? kLocatorZed : 0u);
    libcmt::strncpy_s(state->deathFx, kSickDeathFxSize, own->deathFx, kSickDeathFxSize - 1);
    if (actor->_pinata.tagClass == kTagClassGarden) {
      if (BodyFlag(body, kFlagResident) != 0) {
        JuiceOf(actor)->display.showMeter = 0;
      }
      const auto* stats = stats::StatsAs<stats::statsActorAnimal_s>(ActorStats(actor));
      if (stats::statsActorAnimalIsSpecialTag(stats) != 0) {
        JuiceOf(actor)->floaticons.isBaseJointOverrideActive = 1;
      }
    }
  }
  support::supportPinataMsg_Send_AbilityModify(actor, kCommandSell, 0);
  support::supportPinataMsg_Send_AbilityModify(actor, kCommandCrateAdd, 0);
  return 1;
}
DETIP_NATIVE(sub_8242C588, entityStatePinataSick_meInstConstruct);

// entityStatePinataSick_meInstDestruct(inst): the sick effect stopped, a garden pinata's juice meter shown again,
// selling and crating back on, the A button back to its usual command and the juice's flag at +0x190 dropped.
void entityStatePinataSick_meInstDestruct(obj::objInst_s* inst) {
  entityStatePinataSickInst_s* state = SickOf(inst);
  entityBodyPinataInst_s* body = StateBody(&state->anim2Stand.state);
  avatar::avatarInst_s* actor = BodyActor(body);
  ReleaseSickEmitter(state, actor);
  if (actor->_pinata.tagClass == kTagClassGarden && BodyFlag(body, kFlagResident) != 0) {
    JuiceOf(actor)->display.showMeter = 1;
  }
  support::supportPinataMsg_Send_AbilityModify(actor, kCommandSell, 1);
  support::supportPinataMsg_Send_AbilityModify(actor, kCommandCrateAdd, 1);
  entityStatePinataSick_meSetAButton(actor, 0);
  JuiceOf(actor)->floaticons.isBaseJointOverrideActive = 0;
}
DETIP_NATIVE(sub_8242C6C0, entityStatePinataSick_meInstDestruct);

// entityStatePinataSick_meInstPreAnim(state, pad): the anim to stand state's pre anim step (inlined), the wanted
// rotation cleared again but the yaw, the doctor call out offered on the A button while the doctor shortcut is
// available and the pinata is not marked yet (meSetDoctorShortcuttingAbility, inlined), then the twitches.
void entityStatePinataSick_meInstPreAnim(actor::actorStateInst_s* state, pad::padInfo_s* pad) {
  auto* own = reinterpret_cast<entityStatePinataSickInst_s*>(state);
  entityBodyPinataInst_s* body = StateBody(state);
  avatar::avatarInst_s* actor = BodyActor(body);
  PreAnimStep(&own->anim2Stand, pad);
  actor::actorBodyRotationSetZeroWantedRotButKeepYaw(ActorBodyOf(body));
  uint32_t callOut = 0;
  if (*scene::sceneShopGetDoctorService() == kDoctorServiceOffered) {
    player::playerInst_s* host = player::playerMainGetHost();
    const cheats::ShopsOpen shops(true);  // native only: the cheat Unlock All Shops (the doctor's shop opens from here)
    if (support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatDoctorShortcut, host) != 0) {
      callOut = (JuiceOf(actor)->props & kJuiceMarkedForDoctor) == 0 ? 1u : 0u;
    }
  }
  entityStatePinataSick_meSetAButton(actor, callOut);
  entityStatePinataSick_meUpdateAnimation(own, body);
}
DETIP_NATIVE(sub_8242C758, entityStatePinataSick_meInstPreAnim);

// entityStatePinataSick_meInstMessage(inst, msg): the sick effect stops when its avatar goes; the transition message
// goes to the anim to stand state's code. The original returns nothing.
uint32_t entityStatePinataSick_meInstMessage(obj::objInst_s* inst, obj::objMsg_s* msg) {
  entityStatePinataSickInst_s* state = SickOf(inst);
  if (msg->id == kMsgAvatarRemoved) {
    ReleaseSickEmitter(state, StateActor(&state->anim2Stand.state));
  }
  if (msg->id == kMsgStateTransition) {
    entityStatePinataAnim2Stand_meProcessTransitionMsg(&state->anim2Stand, reinterpret_cast<entityMsgStateTransition_s*>(msg));
  }
  return 0;
}
DETIP_NATIVE(sub_8242C818, entityStatePinataSick_meInstMessage);

// entityStatePinataSick_meUpdateAnimation(state, body): while the anim to stand state runs, the sick effect starts on
// the zed locator (once, scaled by the stats and the actor; meStartFx inlined) and the twitch timer counts down to a
// twitch; a twitch ends with its anim; once the state leaves, the effect stops and the A button is reset (meStopFx
// inlined).
void entityStatePinataSick_meUpdateAnimation(entityStatePinataSickInst_s* state, entityBodyPinataInst_s* body) {
  avatar::avatarInst_s* actor = BodyActor(body);
  const int32_t mode = state->anim2Stand.mode;
  if (mode == kAnim2StandModeRunning) {
    if (state->sickEmitterRef == kNoEmitter && state->zedLocator != 0) {
      uint8_t aid[stats::kAidSize];
      avatar::dbOpCodeRunTime_s* runTime = avatar::avatarGetFxRunTime();
      runTime->flags = 0;  // the exec parameters cleared, then given their flags
      const float scale = stats::statsGetFxScale(ActorStats(actor)) * actor->_model.scale.x;
      runTime->flags = avatar::kRunTimeHasScale;
      runTime->scale = scale * actor->scale.x;
      asset::statsCommonGetStatsAidFromTag(state->deathFx, aid);
      state->sickEmitterRef = avatar::avatarCalloutExecAttachedEmitter(actor, aid, kLocatorZed, 1, runTime);
    }
    if (avatar::avatarTimerCountDown(actor, &state->twitchTimer) != 0) {
      if (state->mode == kSickModeTwitch) {
        entityStatePinataSick_meInitNextTwitch(state);
      }
      state->mode = kSickModeTwitch;
      entityStatePinataAnim2Stand_meSetMode(&state->anim2Stand, kAnim2StandModeCustom);
      actor::actorBodyAnimSetAnim(ActorBodyOf(body), state->twitchLabel);
    }
  } else if (mode == kAnim2StandModeCustom) {
    if (state->mode != kSickModeTwitch || avatar::avatarAnimIsStreamAtEnd(actor, 0) == 0) {
      return;
    }
    if (state->mode == kSickModeTwitch) {
      entityStatePinataSick_meInitNextTwitch(state);
    }
    state->mode = kSickModeNormal;
    entityStatePinataAnim2Stand_meSetMode(&state->anim2Stand, kAnim2StandModeRunning);
  } else if (static_cast<uint32_t>(mode) >= static_cast<uint32_t>(kAnim2StandModeOutOf) && static_cast<uint32_t>(mode) <= static_cast<uint32_t>(kAnim2StandModeDone)) {
    ReleaseSickEmitter(state, actor);
    entityStatePinataSick_meSetAButton(actor, 0);
  }
}
DETIP_NATIVE(sub_8242C890, entityStatePinataSick_meUpdateAnimation);

// entityStatePinataSick_meSetAButton(actor, enable): for a resident pinata that is not a pest, the selected interface's
// A button set to the doctor call out (enable), the doctor cancel (marked for the doctor while the doctor is free), or
// the usual select (none while body flag 8 is set); a changed command is modified and made available.
void entityStatePinataSick_meSetAButton(avatar::avatarInst_s* actor, uint32_t enable) {
  uint32_t action[4] = {};  // the query fills all four words of the interface action
  const int32_t tag = actor->_pinata.tag;
  // supportPinataTagIsPest, inlined.
  if (support::supportPinataTagClassify(tag) == 0) {
    if (tags::IsSour(tag)) {
      return;
    }
  }
  // supportPinataMsg_Send_GetResident, inlined.
  const uint32_t tagClass = actor->_pinata.tagClass;
  if (tagClass == kTagClassGarden || tagClass == kTagClassResident) {
    actor::actorBodyInst_s* body = actor::ActorOf(actor)->body;
    if (body != nullptr && pinataactor::PinataBodyOf(body)->flags[kFlagWantResident] == 0) {
      return;
    }
  }
  uint32_t command;
  if (enable != 0) {
    command = kCommandDoctorCallOut;
  } else {
    const int8_t doctorUser = static_cast<int8_t>(*scene::sceneShopGetDoctorService());
    const bool marked = (JuiceOf(actor)->props & kJuiceMarkedForDoctor) != 0;
    if (marked && (doctorUser < -1 || doctorUser >= 4)) {
      command = kCommandDoctorCancelHeal;
    } else {
      command = pinataactor::PinataBodyOf(actor::ActorOf(actor)->body)->flags[kFlagNoSelect] != 0 ? kCommandNone : kCommandSelectByInner;
    }
  }
  support::supportPinataMsg_Send_ActionQuery(actor, kInterfaceSelected, kVkA, action);
  if (action[0] == command) {
    return;
  }
  action[0] = command;
  support::supportPinataMsg_Send_ActionModify(actor, kInterfaceSelected, kVkA, action);
  support::supportPinataMsg_Send_AbilityModify(actor, command, 1);
}
DETIP_NATIVE(sub_8242CA68, entityStatePinataSick_meSetAButton);

// entityStatePinataSickInst_Serialise(stream, state): a sick state instance (432 bytes on the guest): mode, zedLocator,
// twitchLabel, twitchTimer, twitchMinDelay, twitchMaxDelay, numAnims, animCounter, animIndex, deathFx. A read state has
// no effect running yet.
int32_t entityStatePinataSickInst_Serialise(serialise::serialiseStream_s* stream, entityStatePinataSickInst_s* state) {
  using namespace serialise;
  actor::SetSize<entityStatePinataSickInst_s>(stream);
  RWIntLeaveSuccess(stream, &state->mode, "mode");
  state->sickEmitterRef = stream->streamType == kStreamRead ? kNoEmitter : state->sickEmitterRef;
  RWShort(stream, &state->zedLocator, "zedLocator");
  RWString(stream, state->twitchLabel, kAnim2StandLabelSize, "twitchLabel");
  RWFloat(stream, &state->twitchTimer, "twitchTimer");
  RWFloat(stream, &state->twitchMinDelay, "twitchMinDelay");
  RWFloat(stream, &state->twitchMaxDelay, "twitchMaxDelay");
  RWInt(stream, &state->numAnims, "numAnims");
  RWInt(stream, &state->animCounter, "animCounter");
  RWInt(stream, &state->animIndex, "animIndex");
  actor::SerialiseMember(stream, &state->deathFx, "deathFx", kNodeDeathFx, 1, [&] { audio::assetIdText_Serialise(stream, state->deathFx); });
  return 1;
}
DETIP_NATIVE(sub_8242CBA8, entityStatePinataSickInst_Serialise);

}  // namespace detip::native::entity
