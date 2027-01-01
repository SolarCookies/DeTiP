// entity_avatar_pinata_prop_message, native: a garden prop's messages: the net sync messages, avatars leaving, the
// scene's insertion and removal, loads, its owner, its name, turning on and off, settling, the actions chosen on it
// (the wishing well, the garden options, the journal), its health and impacts.

#include <cstdint>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/ds/ds_list.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_prop/entity_avatar_pinata_prop_support.h"
#include "game/scene/scene_obj.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_label_types.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_types.h"
#include "game/support/support_pinata_sweet.h"
#include "game/support/support_pinata_world.h"
#include "game/ui/ui_system.h"
#include "game/ui/ui_system_types.h"

namespace detip::native::entity {

using namespace prop;

namespace {

// The messages the prop handles itself.
constexpr uint32_t kMsgLive = 124;            // a live message: its message (+4), offset (+8) and id (+16)
constexpr uint32_t kMsgAvatarRemoved = 160;   // +4 the avatar leaving the scene
constexpr uint32_t kMsgSceneInsert = 163;
constexpr uint32_t kMsgSceneRemove = 167;
constexpr uint32_t kMsgPostLoad = 173;
constexpr uint32_t kMsgSetOwner = 260;
constexpr uint32_t kMsgGetName = 261;         // +4 the buffer, +8 its size
constexpr uint32_t kMsgTurnOn = 270;          // +4 set to 1 when taken
constexpr uint32_t kMsgTurnOff = 271;
constexpr uint32_t kMsgIsOn = 272;            // +4 whether it is on, +8 the range it reaches
constexpr uint32_t kMsgSettle = 279;
constexpr uint32_t kMsgActionChosen = 294;
constexpr uint32_t kMsgActionExecute = 295;
constexpr uint32_t kMsgClearFlag = 441;
constexpr uint32_t kMsgTellAttached = 455;
constexpr uint32_t kMsgSetHealth = 457;       // +4 the health
constexpr uint32_t kMsgImpactDestroy = 548;   // +4 the impact kind, 27 destroys
constexpr uint32_t kMsgGetStatsWord = 635;    // +4 receives the stats' shared word
constexpr uint32_t kMsgAttachedTold = 513;    // what the attached avatars are told

constexpr uint16_t kLiveMode = 226;
constexpr uint16_t kLiveWellMoneyRequest = 230;
constexpr uint16_t kLiveWellMoneyThrown = 231;

constexpr uint32_t kActionThrowMoney = 21;
constexpr uint32_t kActionOpenGardenScene = 116;
constexpr uint32_t kActionOpenJournal = 200;
constexpr uint32_t kActionOpenWishingWell = 188;

constexpr int32_t kImpactDestroy = 27;
constexpr int32_t kTagDiscoSlabFirst = 1441;  // the disco slabs' tags
constexpr int32_t kTagDiscoSlabLast = 1446;
constexpr uint32_t kStatMoneyThrown = 9199;   // the player stat of a first coin thrown into a well
constexpr uint32_t kCharacterWell = 798;
constexpr uint32_t kLineWellAgain = 200;
constexpr uint32_t kLineWellFirst = 201;
constexpr uint32_t kSceneGardenOptions = 27;
constexpr uint32_t kSceneWishingWell = 137;
constexpr uint32_t kSfxChannelThrow = 2;
constexpr uint32_t kJournalRequestKind = 4;   // the journal state that opens a page by its tag
constexpr int32_t kJournalRequestPage = 39;   // the page tag
constexpr float kOnRange = 10.0f;             // 0x8210A9F4
constexpr const char* kNameFormat = "%s";     // 0x8212E204

// The messages' shapes.
struct LiveMsg {
  obj::objMsg_s head;
  Ptr<platform::online::liveMsg_s> msg;
  uint32_t offset;
  const void* sender;  // the address of the box that sent it
  uint16_t liveId;
  uint8_t unknown_12[2];
};

struct AvatarMsg {
  obj::objMsg_s head;
  Ptr<avatarInst_s> avatar;
};

struct NameMsg {
  obj::objMsg_s head;
  Ptr<char> buffer;
  uint32_t size;
};

struct WordMsg {
  obj::objMsg_s head;
  uint32_t word;
};

struct IsOnMsg {
  obj::objMsg_s head;
  uint32_t on;
  float range;
};

struct HealthMsg {
  obj::objMsg_s head;
  float health;
};

// Message 160: the prop's base leaving takes the prop out with it; the prop itself leaving clears the ground under it
// (with a juice not on a floor and a model of more than one unit) and the disco lamp unlights its slabs; a disco slab
// leaving the disco lamp's scene is dropped from its lit slabs.
void HandleAvatarRemoved(avatarInst_s* prop, const AvatarMsg* msg, const pinatajuice::pinatajuiceInst_s* juice) {
  entityAvatarPinataPropInst_s* part = PropOf(prop);
  avatarInst_s* base = part->baseAvatar;
  avatarInst_s* removed = msg->avatar;
  if (removed == base) {
    avatar::avatarAttachDetachFromParent(prop);
    scene::sceneAvatarRemoveInstX(prop);
    return;
  }
  if (removed == prop) {
    if (juice != nullptr && juice->owner == 0) {
      model::modelInst_s* model = prop->_model.draw;
      if (model != nullptr && gl::glModelGetUnitCount(model) > 1) {
        entityAvatarPinataProp_meClearGround(prop);
      }
    }
    if (prop->_pinata.tag == kPropTagDiscoLamp) {
      entityAvatarPinataPropUnlightPavings(prop);
    }
    return;
  }
  if (prop->_pinata.tag != kPropTagDiscoLamp) {
    return;
  }
  const int32_t tag = removed->_pinata.tag;
  if (tag < kTagDiscoSlabFirst || tag > kTagDiscoSlabLast) {
    return;
  }
  for (Ptr<avatarInst_s>& slab : part->discoControl->slabs) {
    if (slab.get() == msg->avatar.get()) {
      slab = nullptr;
    }
  }
}

// Message 173, after a load: the locator emitters started again, the turn on and off button set, the lights texture of
// a prop turning or turned on replaced, and an ordered prop without an order takes the scene's next.
void HandlePostLoad(avatarInst_s* prop) {
  entityAvatarPinataPropInst_s* part = PropOf(prop);
  if (part->particlesOn != 0) {
    entityAvatarPinataProp_meStartLocatorEmitter(prop);
  }
  const int32_t mode = part->mode;
  entityAvatarPinataProp_meSetTurnOnOffButton(prop, mode == kPropModeTurningOff || mode == kPropModeOff ? 1u : 0u);
  const int32_t now = part->mode;
  if (now == kPropModeTurningOn || now == kPropModeOn) {
    asset::entityAvatarPinataProp_meReplaceLightsTexture(reinterpret_cast<entityAvatarPinataProp_s*>(prop));
  }
  if (PropStats(prop)->canBurn == 0) {
    return;
  }
  TakeOrder(prop);
}

// Message 279: the prop settled onto the garden's surface: its height the surface's at its position less the paving
// factor there.
void Settle(avatarInst_s* prop) {
  garden::gardenMain_s* garden = JuiceOf(prop)->garden;
  if (garden == nullptr) {
    return;
  }
  ml::mlVec pos;
  avatar::avatarPosGet(prop, &pos);
  const float height = support::supportPinataDiggableSurfaceGetSurfaceHeightAtAvatarWp(prop, garden);
  pos.y = height;
  const float factor = garden::gardenPavingGetPavingFactorAtPos(garden, &pos);
  pos.y = height - factor;
  avatar::avatarPosSet(prop, &pos);
  avatar::avatarMtxBuild(prop);
}

// Message 294, an action chosen on the prop: throwing money into a wishing well (the well character's line, the first
// coin's line once the player stat is cleared), opening the garden options scene (unless the labels are loaded) or the
// journal. Each marks the message taken.
void HandleActionChosen(avatarInst_s* prop, support::supportPinataMsgAction_s* msg) {
  const support::supportPinataActionExec_s* action = msg->action;
  if (action == nullptr) {
    return;
  }
  switch (action->action) {
    case kActionThrowMoney: {
      const uint32_t thrownBefore = support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatMoneyThrown, player::playerInstGetCurrentPlayer());
      const uint32_t user = msg->flag;
      support::supportPinataHelperGiveMoneyAmount() = 0;
      // The pip calls the well's callback with the prop, the kind and the amount, the callback's own types.
      const auto callback = reinterpret_cast<game::gameEventPipCallback>(reinterpret_cast<void (*)()>(entityAvatarPinataProp_meWishingWellPipFinishedCallback));
      if (thrownBefore != 0) {
        game::gameEventSendCharacterFromTablePipCallback(kCharacterWell, kLineWellAgain, 0u, prop, 0u, callback, prop, user);
      } else {
        game::gameEventSendCharacterFromTablePipCallback(kCharacterWell, kLineWellFirst, 0u, prop, 0u, callback, prop, user);
        support::supportPinataMsg_Send_SetClearPlayerStat(kStatMoneyThrown, 1u);
      }
      msg->answer = 1;
      return;
    }
    case kActionOpenGardenScene: {
      garden::gardenMain_s* garden = garden::gardenMainGetGarden();
      if (garden == nullptr || garden::gardenMainGetLabels(garden)->listsLoaded != 0) {
        return;
      }
      ui::uiXuiSystemOpenScene(ui::uiSystemInstGetXuiSystem(), kSceneGardenOptions, nullptr, msg->flag, prop, 0u, 0xFFFFFFFFu, 0u, 0u, 0u, 0u);
      msg->answer = 1;
      return;
    }
    case kActionOpenJournal: {
      app::appScene_s* scene = prop->scene;
      // The pinata ui system's journal request: the journal opens on page tag 39 once it is up.
      ui::uiSystemPinataState_s* const state = ui::uiSystemPinataGetState();
      if (state->journalState == ui::kJournalStateClosed) {
        state->journalState = kJournalRequestKind;
        state->journalTarget.tag = kJournalRequestPage;
        state->journalPage = 0xFFFFFFFFu;
        ui::meStartToJournalTransition(scene);
      }
      msg->answer = 1;
      return;
    }
    default:
      return;
  }
}

// Message 455: each avatar in the prop's deflect ignore list told (message 513, through its class's message slot); an
// empty slot is removed when the list starts at null (Retail quirk: never, as the walk needs a start below the end).
void TellAttached(avatarInst_s* prop) {
  ds::dsList_s* list = prop->_deflect.ignoreList;
  if (list == nullptr) {
    return;
  }
  auto* first = reinterpret_cast<Ptr<avatarInst_s>*>(list->base.get());
  auto* end = reinterpret_cast<Ptr<avatarInst_s>*>(list->top.get());
  obj::objMsg_s told{};
  obj::objMsgInit(&told, kMsgAttachedTold);
  for (auto* slot = first; slot < end; ++slot) {
    avatarInst_s* attached = *slot;
    if (attached != nullptr) {
      SendMsg(attached, &told);
    } else if (first == nullptr) {
      ds::dsListRemoveBlockQuick(list, slot);
      --slot;
    }
  }
}

}  // namespace

// entityAvatarPinataProp_meInstMessage(prop, msg): the prop's own messages: the live messages (handled alone), an
// avatar leaving, scene insert and remove (the gramophone count), after a load, the owner set, its name, turning on and
// off, whether it is on, settling, an action chosen or executed, its health, an impact, and the attached avatars told;
// then the pinata avatar's handler, after which a load of a prop turning or turned off switches its scene lights off.
// Returns the pinata avatar's answer (0 where the original returns from a call native code types as void). The
// original reads the stats from guest address 0 on when there are none.
uint32_t entityAvatarPinataProp_meInstMessage(avatarInst_s* prop, obj::objMsg_s* msg) {
  entityAvatarPinataPropInst_s* part = PropOf(prop);
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(prop);
  const StatsProp* stats = juice != nullptr ? PropStats(prop) : nullptr;
  switch (msg->id) {
    case kMsgLive: {
      auto* live = reinterpret_cast<LiveMsg*>(msg);
      switch (live->liveId) {
        case kLiveMode:
          entityAvatarPinataPropNetSyncHandleMode(prop, live->msg, live->offset);
          return 0;
        case kLiveWellMoneyRequest:
          entityAvatarPinataPropNetSyncHandleWishingWellMoneyRequest(prop, live->msg, live->offset);
          return 0;
        case kLiveWellMoneyThrown:
          entityAvatarPinataPropNetSyncHandleWishingWellMoneyThrown(prop, live->msg, live->offset);
          return 0;
        default:
          break;
      }
      break;
    }
    case kMsgAvatarRemoved:
      HandleAvatarRemoved(prop, reinterpret_cast<const AvatarMsg*>(msg), juice);
      break;
    case kMsgSceneInsert:
      entityAvatarPinataProp_meHandleSceneInsertMsg(prop);
      if (IsClient()) {
        garden::gardenObstacle_meSetIdleAnim(prop);
      }
      break;
    case kMsgSceneRemove:
      entityAvatarPinataProp_meAlterGlobalEffects(prop, stats, 0);
      entityAvatarPinataProp_meStopLocatorEmitter(prop);
      if (!IsClient() && prop->_pinata.tag == kPropTagGramophone && part->mode == kPropModeOn) {
        CountGramophones(prop, -1);
      }
      break;
    case kMsgPostLoad:
      HandlePostLoad(prop);
      break;
    case kMsgSetOwner:
      entityAvatarPinataProp_meHandleSetOwnerMsg(prop, stats, msg);
      break;
    case kMsgGetName: {
      auto* name = reinterpret_cast<NameMsg*>(msg);
      // Without stats the original prints from guest address 4; natively nothing.
      libcmt::sprintf_s(name->buffer, name->size, kNameFormat, stats != nullptr ? stats->avatarCommon.common.name : "");
      break;
    }
    case kMsgTurnOn: {
      const int32_t mode = part->mode;
      if (mode == 0 || mode == kPropModeLanded || mode == kPropModeTurningOff || mode == kPropModeOff) {
        entityAvatarPinataPropTurnOn(prop);
        reinterpret_cast<WordMsg*>(msg)->word = 1;
        if (IsClient()) {
          entityAvatarPinataPropNetSyncSendMode(prop, kPropModeTurningOn);
        }
      }
      break;
    }
    case kMsgTurnOff: {
      const int32_t mode = part->mode;
      if (mode == 0 || mode == kPropModeLanded || mode == kPropModeTurningOn || mode == kPropModeOn) {
        part->wantedMode = kPropModeTurningOn;
        entityAvatarPinataPropSetMode(prop, kPropModeTurningOff);
        reinterpret_cast<WordMsg*>(msg)->word = 1;
        if (IsClient()) {
          entityAvatarPinataPropNetSyncSendMode(prop, kPropModeTurningOff);
        }
      }
      break;
    }
    case kMsgIsOn: {
      auto* isOn = reinterpret_cast<IsOnMsg*>(msg);
      isOn->on = part->mode == kPropModeOn ? 1u : 0u;
      isOn->range = kOnRange;
      break;
    }
    case kMsgSettle:
      Settle(prop);
      break;
    case kMsgActionChosen:
      HandleActionChosen(prop, reinterpret_cast<support::supportPinataMsgAction_s*>(msg));
      break;
    case kMsgActionExecute:
      entityAvatarPinataProp_meInstMessageHandleActionExecute(prop, msg);
      break;
    case kMsgClearFlag:
      reinterpret_cast<WordMsg*>(msg)->word = 0;
      break;
    case kMsgTellAttached:
      TellAttached(prop);
      break;
    case kMsgSetHealth: {
      const float health = reinterpret_cast<const HealthMsg*>(msg)->health;
      part->health = health;
      // Retail quirk: without a juice the health is written at guest address 44.
      juice->health = health;
      break;
    }
    case kMsgImpactDestroy:
      if (static_cast<int32_t>(reinterpret_cast<const WordMsg*>(msg)->word) == kImpactDestroy) {
        pinataavatar::pinataavatarImpactDestroy(prop);
      }
      break;
    case kMsgGetStatsWord:
      reinterpret_cast<WordMsg*>(msg)->word = stats->isGardenJunk;
      break;
    default:
      break;
  }
  const uint32_t result = pinataavatar::_pinataavatarMessageHandler(prop, msg);
  if (msg->id == kMsgPostLoad) {
    const int32_t mode = part->mode;
    if (mode == kPropModeTurningOff || mode == kPropModeOff) {
      avatar::avatarModelSetAreAssociatedSceneLightsEnabled(prop, 0u);
      return 0;
    }
  }
  return result;
}
DETIP_NATIVE(sub_82358408, entityAvatarPinataProp_meInstMessage);

// entityAvatarPinataProp_meInstMessageHandleActionExecute(prop, msg): the execution of action 188 opens the wishing
// well's ui scene (137) for the player who did it (the second player's cursor when the message says so, with a subject
// line warning), and marks the message handled. The original reads the cursor's player from guest address 0 on when
// the XUI system has no scene.
void entityAvatarPinataProp_meInstMessageHandleActionExecute([[maybe_unused]] avatarInst_s* prop, obj::objMsg_s* msg) {
  auto* execute = reinterpret_cast<support::supportPinataMsgAction_s*>(msg);
  const support::supportPinataActionExec_s* action = execute->action;
  if (action == nullptr || static_cast<int32_t>(action->action) != static_cast<int32_t>(kActionOpenWishingWell)) {
    return;
  }
  const uint32_t second = execute->secondPlayer;
  ui::uiXuiSystem_s* system = ui::uiSystemInstGetXuiSystem();
  app::appScene_s* scene = ui::uiXuiSystemGetScene(system);
  cursor::cursorInst_s* player = nullptr;
  if (scene != nullptr) {
    const scene::scenePinataCursorTargets_s& targets = scene->game->cursorTargets;
    player = second != 0 ? targets.cursorOther.get() : targets.cursorShown.get();
  }
  if (second != 0) {
    ui::uiGameAddSubjectLineWarning();
  }
  const uint32_t userIndex = cursor::cursorInstGetUserIndex(player);
  ui::uiXuiSystemOpenScene(system, kSceneWishingWell, nullptr, userIndex, player, 0u, 0xFFFFFFFFu, 0u, 0u, 0u, 0u);
  execute->answer = 1;
}
DETIP_NATIVE(sub_82359398, entityAvatarPinataProp_meInstMessageHandleActionExecute);

// entityAvatarPinataProp_meWishingWellPipFinishedCallback(prop, kind, amount): money thrown into a wishing well (kind 1)
// by the current player (none: nothing happens): unless the well is used already, the host takes the money, plays the
// well's throw cue, chooses the bonus items and sends the throw; a client asks the host instead. Then the well
// remembers the amount and is used (mode 14).
void entityAvatarPinataProp_meWishingWellPipFinishedCallback(avatarInst_s* prop, int32_t kind, uint32_t amount) {
  if (kind != 1 || amount == 0) {
    return;
  }
  player::playerInst_s* player = player::playerInstGetCurrentPlayer();
  if (player == nullptr) {
    return;
  }
  entityAvatarPinataPropInst_s* part = PropOf(prop);
  if (part->mode == kPropModeWishingWellUsed) {
    return;
  }
  if (!IsClient()) {
    ml::mlVec pos;
    avatar::avatarPosGet(prop, &pos);
    player::playerCreditsDebit(player, amount);
    avatar::avatarSfxRequestExecDefault(prop, kSfxChannelThrow, PropWellCues(prop)->throwCue, 0u, 0u, 0u, 1.0f);
    support::supportPinataWishingWellChooseBonusItems(prop, static_cast<int32_t>(amount));
    entityAvatarPinataPropNetSyncSendMoneyThrownIntoWishingWell(prop, amount, player::playerInstGetKey(player));
  } else {
    entityAvatarPinataPropNetSyncSendWishingWellMoneyRequest(player, prop, amount);
  }
  part->wishingWell.coinInput = static_cast<int32_t>(amount);
  entityAvatarPinataPropSetMode(prop, kPropModeWishingWellUsed);
}
DETIP_NATIVE(sub_82359488, entityAvatarPinataProp_meWishingWellPipFinishedCallback);

}  // namespace detip::native::entity
