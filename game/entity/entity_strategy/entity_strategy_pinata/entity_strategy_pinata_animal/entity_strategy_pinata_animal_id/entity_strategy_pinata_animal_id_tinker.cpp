// entity_strategy_pinata_animal_id_tinker, native: Tinker the handyman fixes up the garden's broken things.

#include <cmath>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/cam/cam.h"
#include "game/db/db_types.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_strategy/entity_strategy_params_types.h"
#include "game/entity/entity_strategy/entity_strategy_support_id11.h"
#include "game/fx/fx.h"
#include "game/fx/fx_types.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/scene/scene_misc.h"
#include "ml/ml_fpu.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

constexpr int32_t kTagTinker = 388;
constexpr uint32_t kStrategyIdTinker = 1220;
constexpr uint32_t kService = 6;                // the shop's tinker service
constexpr uint32_t kPropsTinkered = 224;        // the marks of an avatar Tinker means to tinker with (0xE0)
constexpr uint32_t kAbilityBroken = 10;
constexpr uint32_t kVisibilityFlags = scene::kVisibilityCheckSolid | scene::kVisibilityCheckSkipConnection;  // the safe spot search's A* checks
constexpr uint32_t kTinkerStateGoHome = 5;      // the tinker scene control's
constexpr uint32_t kQuoteAffordable = 181;
constexpr uint32_t kQuoteTooDear = 176;
constexpr uint32_t kStatTinkerQuote = 9052;
constexpr uint32_t kLineDeclined = 175;
constexpr uint32_t kLineCarriedOff = 177;
constexpr uint32_t kLineTrapped = 178;
constexpr uint32_t kLineFinished = 182;
constexpr uint32_t kLineAbandoned = 183;
constexpr uint32_t kLineBye = 186;
constexpr uint32_t kMsgQuoteAnswer = 584;       // +4: nonzero when the player accepted
constexpr uint32_t kMsgCarried = 603;           // +4 the avatar, +8 the answer: whether it may be carried off
constexpr uint32_t kMsgRemoved = 604;           // +4 the avatar
constexpr uint32_t kMsgMarked = 605;            // +4 the avatar marked, +8 the kind of tinkering
constexpr uint32_t kMsgQuoteNet = 128;          // +4 the player's box (a byte), +5 nonzero when accepted
constexpr uint32_t kMsgAlertOpened = 173;
constexpr uint32_t kAlertNoneYet = 0xEEEEEEEEu; // the alert of a quote not shown yet
constexpr uint32_t kNone = 0xFFFFFFFFu;

// The sub states.
constexpr uint32_t kStateApproach = 3;
constexpr uint32_t kStateFreeJob = 4;
constexpr uint32_t kStateQuote = 5;
constexpr uint32_t kStateTrapped = 19;
constexpr uint32_t kStateDone = 20;            // nothing to change: it already is what it is bought as
constexpr uint32_t kStateCelebrate = 24;
constexpr uint32_t kStateFailed = 40;
constexpr uint32_t kStateGoHome = 43;
constexpr uint32_t kStateCarriedOff = 64;
constexpr uint32_t kStateWaitTooLong = 65;
constexpr uint32_t kStateCarrying = 110;
constexpr uint32_t kStateTinkering = 169;

constexpr float kReachFactor = 1.25f;      // 0x821616CC
constexpr float kTinkerWaitTime = 5.0f;    // 0x820E6E90
constexpr float kCarryTime = 20.0f;        // 0x8215C718
constexpr float kFxScale = 0.15f;          // 0x82161138
constexpr float kStopped = -1.0f;          // 0x820F5ABC

// The 5.0 constant the near point search is handed by address (0x820E6E90).
constexpr float kTinkerWait = 5.0f;

const entityStrategyPinataAnimalIdTinkerParams_s* Params(entityStrategyPinataAnimalInst_s* strategy) {
  return reinterpret_cast<const entityStrategyPinataAnimalIdTinkerParams_s*>(entityStrategyPinataAnimalIdParamsGet(strategy, kStrategyIdTinker));
}

// objMsg_e 584: the player's answer to a quote.
struct entityMsgQuoteAnswer_s {
  obj::objMsg_s header;
  uint32_t accepted;  // +0x04
};

// objMsg_e 603 and 605: an avatar, and an answer or the kind of tinkering at +8.
struct entityMsgTinkerAvatar_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> avatar;  // +0x04
  uint32_t value;                    // +0x08
};

// objMsg_e 128: a quote answered on another box.
struct entityMsgQuoteNet_s {
  obj::objMsg_s header;
  uint8_t player;    // +0x04 the box's session key
  uint8_t accepted;  // +0x05 0: declined
};

// One path object another avoids (scenePathObjectAvoidUnit_s, 12 bytes): the target Tinker works on, as his own path
// object avoids it.
struct entityStrategyTinkerAvoid_s {
  Ptr<scene::scenePathObject_s> pathObject;
  Ptr<void> hotSpotNodeList;  // null while not set
  float distance;
};

// The scene effect (an emitter of the particle system) behind a handle: the scene's emitter list handle >> 8 & 0xFF,
// its slot handle & 0xFF (as avatar_emitter_support.h has it).
fx::fxNextGenEmitter_s* FxEmitter(app::appScene_s* scene, uint32_t handle) {
  fx::fxNextGenSceneWorkspace_s* workspace = app::appSceneGetFxNextGen(scene);
  const fx::fxNextGenEmitterGroup_s* group = workspace->lists[(static_cast<uint32_t>(static_cast<int32_t>(handle) >> 8)) & 0xFFu];
  return group->slots[handle & 0xFFu];
}

entityStrategyPinataAnimalTinker_s* Tinker(entityStrategyPinataAnimalInst_s* strategy) {
  return &strategy->_tinker;
}

// The service level as the unsigned word entitySceneControlPinataTinkerGetNextAvatarToTinker writes (the same 4 bytes,
// which the save keeps as an enum).
uint32_t* ServiceLevelWord(entityStrategyPinataAnimalTinker_s* tinker) {
  return reinterpret_cast<uint32_t*>(&tinker->serviceLevel);
}

avatar::avatarInst_s* Target(entityStrategyPinataAnimalInst_s* strategy) {
  return strategy->_tinker.target;
}

entitySceneControlPinataTinkerInst_s* TinkerControl(avatar::avatarInst_s* avatar) {
  return garden::gardenMainGetTinkerControl(AvatarGarden(avatar));
}

void SetSubState(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, actor::actorBodyInst_s* body, uint32_t subState) {
  entityStrategyPinataAnimalIdTinker_meSetSubState(strategy, actor, body, subState);
}

// Whether the juice may send: no live session running, or this box hosts it.
bool MaySendToSession() {
  const live::liveSessionInst_s* session = live::liveSessionsGetByKey(0);
  return session == nullptr || live::liveSessionInstGetState(session) == 0 || live::liveSessionInstGetIsHost(session) != 0;
}

// The tinker marks of an avatar cleared (pinatajuiceClearProperties with 224).
void ClearMarks(avatar::avatarInst_s* avatar) {
  pinatajuice::pinatajuiceClearProperties(JuiceOf(avatar), kPropsTinkered);
}

// The player whose stats and credits count: the tutorial's in the tutorial or just for fun mode when there is one,
// else the local.
player::playerInst_s* StatPlayer() {
  if ((player::playerInstGetTutorialFlag() != 0 || player::playerInstGetJustForFunFlag() != 0) && player::playerInstGetTutorialPlayer() != nullptr) {
    return player::playerInstGetTutorialPlayer();
  }
  return player::playerInstGetLocalPlayer();
}

// The signed in user's session key, -1 outside a session.
uint32_t SessionKey() {
  const uint32_t user = live::liveUiSystemGetUser();
  if (live::liveUserGroupIsSignedIn(user) == 0) {
    return kNone;
  }
  return live::liveUserGroupGetSessionKey(user, 0);
}

// Tinker turns to the camera.
void FaceCamera(actor::actorMindInst_s* mind) {
  ml::mlVec pos;
  cam::camMainGetPos(&pos);
  support::supportPinataActorMindGoalAdd_TurnToFacePointX(mind, &pos, 0);
}

// An avatar's model's extent (the model's unit 5), null without one; its radii are scaled by VolumeScale.
const db::dbExtent_s* FirstVolume(avatar::avatarInst_s* avatar) {
  const db::dbModel_s* model = avatar->_model.model;
  if (model == nullptr || static_cast<db::dbModelRuntime_s*>(model->runtime)->unit5 == nullptr) {
    return nullptr;
  }
  return static_cast<db::dbModelRuntime_s*>(model->runtime)->unit5;
}

float VolumeScale(avatar::avatarInst_s* avatar) {
  return avatar->_model.scale.z * avatar->scale.z;
}

// Sub state 3: Tinker walks or flies to a safe spot near the avatar (between 1.25 times its shape's reach and that plus
// twice his size); failing that, or when he cannot get there, he is trapped (19) unless the tinker control handles it.
void Approach(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, actor::actorBodyInst_s* body, actor::actorMindInst_s* mind) {
  entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(AnimalMind(Actor(strategy)), 1);
  ml::mlVec targetPos;
  ml::mlVec spot;
  avatar::avatarPosGet(Target(strategy), &targetPos);
  scene::sceneVisibilityAStarDebug_s* visibility = scene::sceneVisibilityAStarGetDebug();
  visibility->overridden = 1;
  visibility->flags = kVisibilityFlags;
  avatar::avatarInst_s* target = Target(strategy);
  const db::dbExtent_s* volume = FirstVolume(target);
  const float radius = volume != nullptr ? std::fabs(VolumeScale(target) * volume->boundingCylinderRadius) : 0.0f;
  actor::actorBodyInst_s* ownBody = ActorBody(actor);
  avatar::avatarInst_s* self = ownBody->actor;
  const float nearest = radius * kReachFactor;
  const float size = self->scale.z * ownBody->radius;
  // The original's r6 and r7 hold the wait time's address and the actor; the search does not read them.
  const int32_t found = support::supportPinataActorStrategyDestinationSelectNearPoint(strategy, &spot, &targetPos, 0, 0, 1, 1, nearest, size * 2.0f + nearest);
  visibility->overridden = 0;
  if (found != 0) {
    entityStrategyPinataAnimalMoveContext_s context;
    DefaultMoveContext(&context, strategy);
    context.moveMask = 3;
    context.urgency = 1.0f;
    context.isWillingToCrossBoundaries = 1;
    context.moveCloseWhenFail = 1;
    context.ignoreCloseEnoughCheck = 1;
    if (meMoveToPosition(&context, &spot) != 0) {
      AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
      return;
    }
  }
  if (scenecontrol::entitySceneControlTinkerTrappedHandler(AvatarGarden(actor)) == 0) {
    SetSubState(strategy, actor, body, kStateTrapped);
  }
}

// Sub state 5: Tinker quotes for the job when the avatar can be tinkered with: the kind of tinkering by its marks, his
// cost, and for the local player the quote alert (affordable or not) with the cost and the avatar's name, else the
// quote sent to the player who directed him. Otherwise he says goodbye and answers himself no (message 584).
void Quote(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, actor::actorMindInst_s* mind) {
  entityStrategyPinataAnimalTinker_s* tinker = Tinker(strategy);
  if (support::supportPinataShop_meIsTagAvailableWithList(kService, Target(strategy)) == 0) {
    pinatajuice::pinatajuiceInst_s* juice = JuiceOf(actor);
    if (pinatajuice::pinatajuiceGetLastDirectedByIsLocal(juice) != 0) {
      game::gameEventSendCharacterFromTable(static_cast<uint32_t>(kTagTinker), kLineBye, nullptr, nullptr, nullptr, 1);
    } else {
      game_event::gameEventNetSyncSendCharacterEvent(juice->lastDirectedBy, static_cast<uint32_t>(kTagTinker), kLineBye, nullptr, nullptr, nullptr);
    }
    entityMsgQuoteAnswer_s msg;
    obj::objMsgInit(&msg.header, kMsgQuoteAnswer);
    msg.accepted = 0;
    SendToAvatar(actor, &msg.header);
    return;
  }
  const uint32_t marks = JuiceOf(Target(strategy))->props;
  if ((marks & 0x80) != 0) {
    tinker->serviceLevel = 2;
  } else if ((marks & 0x40) != 0) {
    tinker->serviceLevel = 1;
  } else {
    tinker->serviceLevel = 0;
  }
  pinataobj::pinataobjSetInteractionPossible(actor, 0);
  const uint32_t cost = ui::uiGameShopTinkerGetCost(tinker->serviceLevel, Target(strategy));
  tinker->tinkerCost = static_cast<int32_t>(cost);
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(actor);
  if (pinatajuice::pinatajuiceGetLastDirectedByIsLocal(juice) != 0) {
    ui::uiLocTextArgList_s* args = ui::uiLocTextArgListInit();
    char16_t* text = ui::uiGetTextBuffer();
    gl::glStringUnicodePrintf(text, 2048, u"%u", static_cast<uint32_t>(tinker->tinkerCost));  // the format at 0x82134290
    ui::uiLocTextArgListAddTextArg(args, text, static_cast<uint32_t>(xapi::lstrlenW(text) + 1));
    avatar::avatarInst_s* target = Target(strategy);
    const char16_t* name = pinatajuice::pinatajuiceStatusGetUserDefinedNameAndStatus(JuiceOf(target));
    if (name == nullptr) {
      name = pinataobj::pinataobjGetLocName(target->_pinata.tag);
    }
    libcmt::wcsncpy_s(text, 2048, name, 2047);
    ui::uiLocTextArgListAddTextArg(args, text, static_cast<uint32_t>(xapi::lstrlenW(text) + 1));
    const uint32_t line = player::playerCreditsGetCanAfford(StatPlayer(), static_cast<uint32_t>(tinker->tinkerCost)) != 0 ? kQuoteAffordable : kQuoteTooDear;
    tinker->alertId = static_cast<int32_t>(line);
    tinker->alertHandle = game::gameEventSendCharacterFromTableArgList(static_cast<uint32_t>(kTagTinker), line, Target(strategy), actor, nullptr, args, 0);
    ui::uiLocTextArgListRelease(args);
  } else {
    const uint8_t player = juice->lastDirectedBy;
    tinker->waitingForPlayer = player;
    support::supportPinataShopNetSyncHelpersSendQuote(player, kService, cost, Target(strategy));
  }
  support::supportPinataMsg_Send_AbilityModify(Target(strategy), kAbilityBroken, 0);
  support::supportPinataActorMindGoalAdd_TurnToFaceAvatarX(mind, Target(strategy), 1.0f);
  AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
}

// mePlayerHasPickedUpTinkerAvatar(strategy): whether the avatar to tinker with is what the local cursor's marker
// holds. (Without a scene the original reads the marker at guest address 224; natively there is none.)
int32_t mePlayerHasPickedUpTinkerAvatar(entityStrategyPinataAnimalInst_s* strategy) {
  if (Target(strategy) == nullptr) {
    return 0;
  }
  app::appScene_s* scene = AvatarScene(Actor(strategy));
  cursor::cursorInst_s* cursor = scene != nullptr ? app::appSceneGetPinataCursor(scene) : nullptr;
  avatar::avatarInst_s* picked = cursor::cursorMarkerGetPickedUp(cursor != nullptr ? cursor::cursorInstGetMarker(cursor) : nullptr);
  return Target(strategy) == picked ? 1 : 0;
}
DETIP_NATIVE(sub_8249BBF0, mePlayerHasPickedUpTinkerAvatar);

}  // namespace

// entityStrategyPinataAnimalIdTinkerCanDo(strategy): 1 for Tinker, else 0.
float entityStrategyPinataAnimalIdTinkerCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  return Actor(strategy)->_pinata.tag == kTagTinker ? 1.0f : 0.0f;
}
DETIP_NATIVE(sub_82499BA0, entityStrategyPinataAnimalIdTinkerCanDo);

// entityStrategyPinataAnimalIdTinkerIntendToDo(strategy): 1 when the tinker control has something for him (it becomes
// the target, with its kind of tinkering and whether he was directed to it), else 0.
float entityStrategyPinataAnimalIdTinkerIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  entityStrategyPinataAnimalTinker_s* tinker = Tinker(strategy);
  avatar::avatarInst_s* target = scenecontrol::entitySceneControlPinataTinkerGetNextAvatarToTinker(AvatarGarden(Actor(strategy)), ServiceLevelWord(tinker), &tinker->tinkerWasDirectedToTinkerAvatar);
  tinker->target = target;
  return target != nullptr ? 1.0f : 0.0f;
}
DETIP_NATIVE(sub_82499BC8, entityStrategyPinataAnimalIdTinkerIntendToDo);

// entityStrategyPinataAnimalIdTinkerInit(strategy): the tinkering state reset (a five second retry timer, the tinker
// control's work time as the give up timer, no alert, no effect), then the approach.
void entityStrategyPinataAnimalIdTinkerInit(entityStrategyPinataAnimalInst_s* strategy) {
  entityStrategyPinataAnimalTinker_s* tinker = Tinker(strategy);
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorBodyInst_s* body = ActorBody(actor);
  tinker->cantReachTinkerAvatarRetryTimer = kTinkerWaitTime;
  tinker->alertHandle = kNone;
  tinker->giveUpOnTinkerAvatarTimer = entitySceneControlPinataTinkerGetWorkTime(TinkerControl(actor));
  tinker->complainingAboutTinkerAvatarAccess = 0;
  tinker->effectHandle = kNone;
  tinker->waitingForPlayer = 0;
  strategy->quoteRetryTicks = 0;
  SetSubState(strategy, actor, body, kStateApproach);
}
DETIP_NATIVE(sub_82499C40, entityStrategyPinataAnimalIdTinkerInit);

// entityStrategyPinataAnimalIdTinkerRelease(strategy): Tinker can be interacted with again (sent to the others unless
// a running session is not hosted here), then the effect let go.
void entityStrategyPinataAnimalIdTinkerRelease(entityStrategyPinataAnimalInst_s* strategy) {
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(Actor(strategy));
  if (juice != nullptr) {
    juice->interactionPossible = 1;
    if (MaySendToSession()) {
      // The original's third argument is the juice's +404 (its float icons' pulse flag).
      pinatajuice::pinatajuiceNetSyncSendInteractionPossible(juice->avatar, 1, juice->floaticons.pulseActive);
    }
  }
  entityStrategyPinataAnimalIdTinker_meReleaseHeldObject(strategy);
}
DETIP_NATIVE(sub_82499C98, entityStrategyPinataAnimalIdTinkerRelease);

// meForgetTinkerListAndGoHome(strategy): the target's tinker marks cleared, every avatar still marked for tinkering
// loses its marks (sent to the others unless a running session is not hosted here), and the tinker control goes home
// (5).
void meForgetTinkerListAndGoHome(entityStrategyPinataAnimalInst_s* strategy) {
  entityStrategyPinataAnimalTinker_s* tinker = Tinker(strategy);
  avatar::avatarInst_s* target = Target(strategy);
  garden::gardenMain_s* garden = AvatarGarden(Actor(strategy));
  if (target != nullptr) {
    ClearMarks(target);
  }
  for (avatar::avatarInst_s* avatar = scenecontrol::entitySceneControlPinataTinkerGetNextAvatarToTinker(garden, ServiceLevelWord(tinker), &tinker->tinkerWasDirectedToTinkerAvatar); avatar != nullptr; avatar = scenecontrol::entitySceneControlPinataTinkerGetNextAvatarToTinker(garden, ServiceLevelWord(tinker), &tinker->tinkerWasDirectedToTinkerAvatar)) {
    pinatajuice::pinatajuiceInst_s* juice = JuiceOf(avatar);
    const uint32_t properties = juice->props;
    const uint32_t cleared = properties & ~kPropsTinkered;
    if (cleared == properties) {
      continue;
    }
    juice->props = cleared;
    if (MaySendToSession()) {
      pinatajuice::pinatajuiceNetSyncSendProperty(juice->avatar, cleared);
    }
  }
  scenecontrol::entitySceneControlPinataTinker_meSetSubState(garden::gardenMainGetTinkerControl(garden), kTinkerStateGoHome);
}
DETIP_NATIVE(sub_8249BB20, meForgetTinkerListAndGoHome);

// meDoTinkering(strategy, actor, body): Tinker works on the target: its tinker marks cleared; when it already is what it
// is bought as he is done (20). Otherwise a weighted draw of the kind's outcomes: an improvement (the avatar changed to
// what it is bought as, 24, or when it cannot be, it breaks), breaking it (ability 10) or destroying it (taken out of
// the scene unless already going); the last two end in 40.
void meDoTinkering(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, actor::actorBodyInst_s* body) {
  const entityStrategyPinataAnimalIdTinkerParams_s* params = Params(strategy);
  const int32_t boughtAs = ui::uiGameShopTinkerGetTinkeredTag(Target(strategy));
  ClearMarks(Target(strategy));
  uint32_t next = kStateFailed;
  if (Target(strategy)->_pinata.tag == boughtAs) {
    next = kStateDone;
  } else {
    const entityStrategyPinataAnimalIdTinkerOutcome_s* outcome = &params->outcomes[Tinker(strategy)->serviceLevel];
    const int32_t total = static_cast<int32_t>(static_cast<uint32_t>(outcome->destroy) + static_cast<uint32_t>(outcome->improve) + static_cast<uint32_t>(outcome->breakIt));
    const float roll = actor::RandomUnit();
    const float weight = static_cast<float>(total);
    const int32_t draw = ml::fpu::ConvertToInt32TowardZero(static_cast<double>(roll * weight));
    bool breakIt = false;
    if (draw < outcome->improve) {
      avatar::avatarInst_s* target = Target(strategy);
      if (support::supportPinataTag_meChangeAvatarToTag(target, ui::uiGameShopTinkerGetTinkeredTag(target)) != 0) {
        next = kStateCelebrate;
      } else {
        breakIt = true;
      }
    } else if (draw < outcome->improve + outcome->breakIt) {
      breakIt = true;
    } else {
      scene::sceneAvatarRemoveInstX(Target(strategy));
    }
    if (breakIt) {
      support::supportPinataMsg_Send_AbilityModify(Target(strategy), kAbilityBroken, 1);
    }
  }
  SetSubState(strategy, actor, body, next);
}
DETIP_NATIVE(sub_8249B8F0, meDoTinkering);

// meTinkerNextMarkedAvatar(strategy): Tinker heads for the next avatar he marked: the approach (3), his work time (the
// tinker control's) and 5 seconds set; 1 then. Without one the tinker control goes home (5); 0.
int32_t meTinkerNextMarkedAvatar(entityStrategyPinataAnimalInst_s* strategy) {
  entityStrategyPinataAnimalTinker_s* tinker = Tinker(strategy);
  garden::gardenMain_s* garden = AvatarGarden(Actor(strategy));
  avatar::avatarInst_s* next = scenecontrol::entitySceneControlPinataTinkerGetNextAvatarToTinker(garden, ServiceLevelWord(tinker), &tinker->tinkerWasDirectedToTinkerAvatar);
  tinker->target = next;
  if (next == nullptr) {
    scenecontrol::entitySceneControlPinataTinker_meSetSubState(garden::gardenMainGetTinkerControl(garden), kTinkerStateGoHome);
    return 0;
  }
  avatar::avatarInst_s* actor = Actor(strategy);
  SetSubState(strategy, actor, ActorBody(actor), kStateApproach);
  entitySceneControlPinataTinkerInst_s* control = garden::gardenMainGetTinkerControl(garden);
  tinker->complainingAboutTinkerAvatarAccess = 0;
  tinker->giveUpOnTinkerAvatarTimer = entitySceneControlPinataTinkerGetWorkTime(control);
  tinker->cantReachTinkerAvatarRetryTimer = kTinkerWait;
  return 1;
}
DETIP_NATIVE(sub_8249BA78, meTinkerNextMarkedAvatar);

// meCreateParticles(strategy, aid): with an effect asset named (an "aid_" text), the tinkering effect starts at the
// target's centre, scaled to 0.15 of the target's shape radius, and its handle is kept; the other players are told.
void meCreateParticles(entityStrategyPinataAnimalInst_s* strategy, const char* aid) {
  if (!actor::IsAid(aid)) {
    return;
  }
  avatar::avatarInst_s* actor = Actor(strategy);
  avatar::dbOpCodeRunTime_s* runTime = avatar::avatarGetFxRunTime();
  runTime->flags = 0;
  fx::fxNextGenSceneWorkspace_s* fxScene = app::appSceneGetFxNextGen(AvatarScene(actor));
  ml::mlVec centre;
  avatar::avatarExtentGetApproxCentre(Target(strategy), &centre);
  avatar::avatarInst_s* target = Target(strategy);
  const db::dbExtent_s* volume = FirstVolume(target);
  const float radius = volume != nullptr ? std::fabs(VolumeScale(target) * volume->boundingSphereRadius) : 0.0f;
  runTime->wp = centre;
  runTime->flags = runTime->flags | avatar::kRunTimeHasWp | avatar::kRunTimeHasScale;
  runTime->scale = radius * kFxScale;
  uint8_t effect[asset::kAidSize];
  asset::statsCommonGetStatsAidFromTag(aid, effect);
  Tinker(strategy)->effectHandle = static_cast<uint32_t>(fx::fxNextGenSceneExecAsset(fxScene, effect, runTime));
  pinataactor::pinataactorNetSyncSendTinkerFX(actor, 1, Target(strategy), Tinker(strategy)->serviceLevel);
}
DETIP_NATIVE(sub_8249BC80, meCreateParticles);

// entityStrategyPinataAnimalIdTinker_meSetSubState(strategy, actor, body, subState): 3 approaches the avatar; 4 (a job
// that needs no quote) stops the tinker control's wait, turns to it and waits; 5 quotes; 19 is trapped (tells everyone
// once, then looks disappointed and calls); 20 shrugs (nothing to do), unmarks the avatar and moves on; 24 dances; 40
// is disappointed; 64 and 65 give up the list (carried off, or waited too long); 110 shrugs while the player carries
// the avatar (20 seconds); 169 tinkers, the effect named by the kind's parameters.
void entityStrategyPinataAnimalIdTinker_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, actor::actorBodyInst_s* body, uint32_t subState) {
  entityStrategyPinataAnimalTinker_s* tinker = Tinker(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  strategy->subState = static_cast<int32_t>(subState);
  switch (subState) {
    case kStateApproach:
      Approach(strategy, actor, body, mind);
      return;
    case kStateFreeJob:
      ClearMarks(Target(strategy));
      *entitySceneControlPinataTinkerGetBusy(TinkerControl(actor)) = 0;
      support::supportPinataMsg_Send_AbilityModify(Target(strategy), kAbilityBroken, 0);
      support::supportPinataActorMindGoalAdd_TurnToFaceAvatarX(mind, Target(strategy), kTinkerWaitTime);
      AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
      return;
    case kStateQuote:
      Quote(strategy, actor, mind);
      return;
    case kStateTrapped: {
      ml::mlVec pos;
      cam::camMainGetPos(&pos);
      if (tinker->complainingAboutTinkerAvatarAccess == 0) {
        const uint32_t tag = static_cast<uint32_t>(actor->_pinata.tag);
        game::gameEventSendCharacterFromTable(tag, kLineTrapped, actor, nullptr, nullptr, 1);
        game_event::gameEventNetSyncSendCharacterEvent(kNone, tag, kLineTrapped, actor, nullptr, nullptr);
        tinker->complainingAboutTinkerAvatarAccess = 1;
      }
      support::supportPinataActorMindGoalAdd_TurnToFacePointX(mind, &pos, 0);
      AddTransitionThenStand(mind, kTransitionDisappoint);
      AddTransitionThenStand(mind, kTransitionCall);
      tinker->cantReachTinkerAvatarRetryTimer = kTinkerWaitTime;
      return;
    }
    case kStateDone: {
      FaceCamera(mind);
      AddTransitionThenStand(mind, kTransitionShrug);
      AddTransitionThenStand(mind, kTransitionCall);
      support::supportPinataMsg_Send_AbilityModify(Target(strategy), kAbilityBroken, 1);
      support::supportPinataShopUnmarkAvatarForCallout(Target(strategy), kPropsTinkered);
      pinatajuice::pinatajuiceInst_s* juice = JuiceOf(actor);
      if (pinatajuice::pinatajuiceGetLastDirectedByIsLocal(juice) == 0) {
        game_event::gameEventNetSyncSendCharacterEvent(juice->lastDirectedBy, static_cast<uint32_t>(kTagTinker), kLineDeclined, Target(strategy), nullptr, nullptr);
      } else {
        support::supportPinataAlertCreateAlertWithAvatarNameAsArg(kLineDeclined, static_cast<uint32_t>(kTagTinker), Target(strategy));
      }
      meTinkerNextMarkedAvatar(strategy);
      return;
    }
    case kStateCelebrate:
      FaceCamera(mind);
      AddTransitionThenStand(mind, kTransitionDance);
      return;
    case kStateFailed:
      actor::actorMindGoalListClear(mind);
      AddTransitionGoal(mind, kTransitionDisappoint);
      return;
    case kStateCarriedOff:
      actor::actorMindGoalListClear(mind);
      support::supportPinataAlertCreateAlertWithAvatarNameAsArg(kLineAbandoned, static_cast<uint32_t>(kTagTinker), Target(strategy));
      meForgetTinkerListAndGoHome(strategy);
      return;
    case kStateWaitTooLong:
      support::supportPinataAlertCreateAlertWithAvatarNameAsArg(kLineFinished, static_cast<uint32_t>(kTagTinker), Target(strategy));
      meForgetTinkerListAndGoHome(strategy);
      return;
    case kStateCarrying:
      actor::actorMindGoalListClear(mind);
      FaceCamera(mind);
      AddTransitionThenStand(mind, kTransitionShrug);
      AddTransitionThenStand(mind, kTransitionCall);
      support::supportPinataAlertCreateAlertWithAvatarNameAsArg(kLineCarriedOff, static_cast<uint32_t>(kTagTinker), Target(strategy));
      tinker->playerHasPickedUpAvatarTimeout = kCarryTime;
      return;
    case kStateTinkering: {
      const entityStrategyPinataAnimalIdTinkerParams_s* params = Params(strategy);
      AddTransitionThenStand(mind, kTransitionTinker);
      meCreateParticles(strategy, params->outcomes[tinker->serviceLevel].effectAid);
      return;
    }
    default:
      return;
  }
}
DETIP_NATIVE(sub_8249AC80, entityStrategyPinataAnimalIdTinker_meSetSubState);

// entityStrategyPinataAnimalIdTinkerTick(strategy): while a quote is to be offered again, it is once the count runs out
// (5). Otherwise Tinker's path avoids the avatar he works on (within his reach), he takes the next marked avatar when
// idle, and the sub state runs: 3 walks there (carried off by the player: 110; there: done when it is what it is bought
// as, the free job (4) when he was not directed to it, or the quote (5) when the active scene is his; not there:
// trapped); 4, 40, 24 and 169 move on once the goals ran out (169 tinkers and drops the effect); 5 waits for the
// quote's answer (a declined or unaffordable quote breaks the avatar, an accepted one is paid for and tinkered); 19
// waits to approach again or gives up; 110 waits for the avatar to be put down.
void entityStrategyPinataAnimalIdTinkerTick(entityStrategyPinataAnimalInst_s* strategy) {
  entityStrategyPinataAnimalTinker_s* tinker = Tinker(strategy);
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorBodyInst_s* body = ActorBody(actor);
  garden::gardenMain_s* garden = AvatarGarden(actor);
  if (strategy->quoteRetryTicks != 0) {
    const uint32_t left = strategy->quoteRetryTicks - 1;
    strategy->quoteRetryTicks = left;
    if (left == 0) {
      SetSubState(strategy, actor, ActorBody(actor), kStateQuote);
    }
    return;
  }
  if (Target(strategy) != nullptr) {
    scene::scenePathObject_s* ignore = Target(strategy)->_pathObject.pathObject;
    scene::scenePathObject_s* own = actor->_pathObject.pathObject;
    if (ignore != nullptr) {
      actor::actorBodyInst_s* ownBody = ActorBody(actor);
      const float size = BodySize(body);
      const float again = BodySize(ownBody);
      auto* entry = static_cast<entityStrategyTinkerAvoid_s*>(ds::dsList2Insert(scene::scenePathObjectGetAvoidList(own)));
      entry->distance = again * 2.0f + size;
      entry->pathObject = ignore;
      entry->hotSpotNodeList = nullptr;
    }
  }
  if (Target(strategy) == nullptr && GoalListEmpty(ActorMind(actor)) && meTinkerNextMarkedAvatar(strategy) == 0) {
    return;
  }
  const auto goalsDone = [&] { return GoalListEmpty(ActorMind(actor)); };
  switch (static_cast<uint32_t>(strategy->subState)) {
    case kStateApproach: {
      if (Target(strategy) == nullptr) {
        SetSubState(strategy, actor, body, kStateFailed);
        return;
      }
      if (mePlayerHasPickedUpTinkerAvatar(strategy) != 0) {
        SetSubState(strategy, actor, body, kStateCarrying);
        return;
      }
      uint32_t reached = 0;
      if (entityStrategyPinataAnimalMoveTickX(strategy, &reached) == 0) {
        return;
      }
      if (reached == 0) {
        if (scenecontrol::entitySceneControlTinkerTrappedHandler(garden) == 0) {
          SetSubState(strategy, actor, body, kStateTrapped);
        }
        return;
      }
      avatar::avatarInst_s* target = Target(strategy);
      tinker->complainingAboutTinkerAvatarAccess = 0;
      if (target == nullptr) {
        SetSubState(strategy, actor, body, kStateFailed);
        return;
      }
      if (ui::uiGameShopTinkerGetTinkeredTag(target) == 1) {
        SetSubState(strategy, actor, body, kStateDone);
        return;
      }
      if (tinker->tinkerWasDirectedToTinkerAvatar == 0) {
        SetSubState(strategy, actor, body, kStateFreeJob);
        return;
      }
      if (app::appSceneGetActiveSlotScene() == AvatarScene(actor)) {
        SetSubState(strategy, actor, body, kStateQuote);
      }
      return;
    }
    case kStateFreeJob:
      if (goalsDone()) {
        SetSubState(strategy, actor, body, Target(strategy) != nullptr ? kStateTinkering : kStateFailed);
      }
      return;
    case kStateQuote: {
      if (!goalsDone()) {
        return;
      }
      if (Target(strategy) == nullptr) {
        SetSubState(strategy, actor, body, kStateFailed);
        return;
      }
      if (static_cast<int8_t>(tinker->waitingForPlayer) > 0 || static_cast<int32_t>(tinker->alertHandle) == -1) {
        return;
      }
      if (ui::uiGameAlertCheckViewed(tinker->alertHandle) == 0) {
        return;
      }
      ClearMarks(Target(strategy));
      if (tinker->alertId == static_cast<int32_t>(kQuoteTooDear) || support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatTinkerQuote, StatPlayer()) == 0) {
        support::supportPinataMsg_Send_AbilityModify(Target(strategy), kAbilityBroken, 1);
        meTinkerNextMarkedAvatar(strategy);
      } else {
        player::playerCreditsDebit(StatPlayer(), static_cast<uint32_t>(tinker->tinkerCost));
        SetSubState(strategy, actor, body, kStateTinkering);
      }
      tinker->alertHandle = kNone;
      pinataobj::pinataobjSetInteractionPossible(actor, 1);
      return;
    }
    case kStateTrapped: {
      avatar::avatarInst_s* target = Target(strategy);
      if (target == nullptr) {
        SetSubState(strategy, actor, body, kStateFailed);
        return;
      }
      if (CountDownTo0(&tinker->giveUpOnTinkerAvatarTimer, target)) {
        SetSubState(strategy, actor, body, kStateWaitTooLong);
        return;
      }
      if (CountDownTo0(&tinker->cantReachTinkerAvatarRetryTimer, Target(strategy))) {
        tinker->cantReachTinkerAvatarRetryTimer = kTinkerWaitTime;
        SetSubState(strategy, actor, body, kStateApproach);
      }
      return;
    }
    case kStateCelebrate:
      if (goalsDone() && meTinkerNextMarkedAvatar(strategy) == 0) {
        SetSubState(strategy, actor, body, kStateGoHome);
      }
      return;
    case kStateFailed:
      if (goalsDone()) {
        meTinkerNextMarkedAvatar(strategy);
      }
      return;
    case kStateCarrying:
      if (Target(strategy) == nullptr) {
        SetSubState(strategy, actor, body, kStateFailed);
        return;
      }
      if (mePlayerHasPickedUpTinkerAvatar(strategy) == 0) {
        SetSubState(strategy, actor, body, kStateApproach);
        return;
      }
      if (*reinterpret_cast<const uint32_t*>(&tinker->playerHasPickedUpAvatarTimeout) == 0) {
        return;
      }
      if (CountDownTo0(&tinker->playerHasPickedUpAvatarTimeout, Target(strategy))) {
        SetSubState(strategy, actor, body, kStateCarriedOff);
      }
      return;
    case kStateTinkering:
      if (!goalsDone()) {
        return;
      }
      if (Target(strategy) != nullptr) {
        meDoTinkering(strategy, actor, body);
      } else {
        SetSubState(strategy, actor, body, kStateFailed);
      }
      entityStrategyPinataAnimalIdTinker_meReleaseHeldObject(strategy);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_82499D20, entityStrategyPinataAnimalIdTinkerTick);

// entityStrategyPinataAnimalIdTinkerMessage(strategy, msg): the player's answer to a quote (584: tinkered, or broken
// and on to the next), whether the avatar may be carried off (603), a new avatar marked for tinkering (605: Tinker
// starts over with it when approaching), the avatar gone (160, 316, 317, 604: the effect dropped and the target
// cleared), a quote answered over the net (128) and the alert opened (173).
void entityStrategyPinataAnimalIdTinkerMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg) {
  entityStrategyPinataAnimalTinker_s* tinker = Tinker(strategy);
  avatar::avatarInst_s* actor = Actor(strategy);
  const uint32_t id = msg->id;
  actor::actorBodyInst_s* body = ActorBody(actor);
  switch (id) {
    case kMsgYoinkA:
    case kMsgYoinkB:
    case kMsgYoinkC:
    case kMsgRemoved:
      if (reinterpret_cast<entityMsgAvatar_s*>(msg)->avatar == Target(strategy)) {
        entityStrategyPinataAnimalIdTinker_meReleaseHeldObject(strategy);
        tinker->target = nullptr;
      }
      return;
    case kMsgQuoteNet: {
      const auto* net = reinterpret_cast<entityMsgQuoteNet_s*>(msg);
      if (net->player == tinker->waitingForPlayer && net->accepted == 0) {
        tinker->waitingForPlayer = 0;
        pinataobj::pinataobjSetInteractionPossible(actor, 1);
        ClearMarks(Target(strategy));
        support::supportPinataMsg_Send_AbilityModify(Target(strategy), kAbilityBroken, 1);
        const uint32_t key = SessionKey();
        JuiceOf(actor)->lastDirectedBy = static_cast<uint8_t>(key);
        meTinkerNextMarkedAvatar(strategy);
      }
      pinatajuice::pinatajuiceInst_s* juice = JuiceOf(actor);
      if (net->player == juice->lastDirectedBy) {
        juice->lastDirectedBy = static_cast<uint8_t>(SessionKey());
      }
      return;
    }
    case kMsgAlertOpened:
      pinataobj::pinataobjSetInteractionPossible(actor, 1);
      if (tinker->alertHandle == kAlertNoneYet || static_cast<int8_t>(tinker->waitingForPlayer) > 0) {
        strategy->quoteRetryTicks = 5;
      }
      tinker->waitingForPlayer = 0;
      return;
    case kMsgQuoteAnswer:
      ClearMarks(Target(strategy));
      if (reinterpret_cast<entityMsgQuoteAnswer_s*>(msg)->accepted != 0) {
        SetSubState(strategy, actor, body, kStateTinkering);
      } else {
        support::supportPinataMsg_Send_AbilityModify(Target(strategy), kAbilityBroken, 1);
        meTinkerNextMarkedAvatar(strategy);
      }
      tinker->waitingForPlayer = 0;
      pinataobj::pinataobjSetInteractionPossible(actor, 1);
      return;
    case kMsgCarried: {
      auto* carried = reinterpret_cast<entityMsgTinkerAvatar_s*>(msg);
      carried->value = (Target(strategy) != carried->avatar || strategy->subState == static_cast<int32_t>(kStateApproach)) ? 1u : 0u;
      return;
    }
    case kMsgMarked: {
      auto* marked = reinterpret_cast<entityMsgTinkerAvatar_s*>(msg);
      uint32_t kind = marked->value;
      if (support::supportPinataShopCanItemReallyBeMarkedForCallout(marked->avatar, kService) == 0) {
        return;
      }
      if (pinatajuice::pinatajuiceGetLastDirectedByIsLocal(JuiceOf(actor)) == 0) {
        entitySceneControlPinataTinkerInst_s* controller = reinterpret_cast<entitySceneControlPinataTinkerInst_s*>(support::supportPinataSceneGetTinkerController());
        kind = controller != nullptr ? entitySceneControlPinataTinkerGetKind(controller) : 0;
      }
      const uint32_t mark = kind == 0 ? 32u : kind == 1 ? 64u : 128u;
      support::supportPinataShopMarkAvatarForCallout(marked->avatar, mark);
      if (strategy->subState != static_cast<int32_t>(kStateApproach)) {
        return;
      }
      actor::actorMindGoalListClear(ActorMind(Actor(strategy)));
      if (tinker->tinkerWasDirectedToTinkerAvatar == 0) {
        avatar::avatarInst_s* avatar = marked->avatar;
        const int32_t job = tinker->serviceLevel;
        avatar::avatarInst_s* current = Target(strategy);
        scenecontrol::entitySceneControlTinkerAddToHeadOfTinkerList(AvatarGarden(avatar), current, job, 0);
      } else if (Target(strategy) != nullptr) {
        ClearMarks(Target(strategy));
      }
      meTinkerNextMarkedAvatar(strategy);
      return;
    }
    default:
      return;
  }
}
DETIP_NATIVE(sub_8249A5D0, entityStrategyPinataAnimalIdTinkerMessage);

// entityStrategyPinataAnimalIdTinker_meReleaseHeldObject(strategy): the tinkering effect stopped and forgotten, and the
// other players told (pinataactorNetSyncSendTinkerFX switched off, inlined by the original: message 125 with Tinker's
// game id and a cleared flag).
void entityStrategyPinataAnimalIdTinker_meReleaseHeldObject(entityStrategyPinataAnimalInst_s* strategy) {
  entityStrategyPinataAnimalTinker_s* tinker = Tinker(strategy);
  const uint32_t handle = tinker->effectHandle;
  if (handle == kNone) {
    return;
  }
  avatar::avatarInst_s* actor = Actor(strategy);
  fx::fxNextGenEmitter_s* effect = FxEmitter(AvatarScene(actor), handle);
  const uint32_t flags = effect->flags;
  effect->spawnPeriod = kStopped;
  effect->flags = flags | fx::kEmitterDeleteWhenDone;
  tinker->effectHandle = kNone;
  pinataactor::pinataactorNetSyncSendTinkerFX(actor, 0, nullptr, 0);
}
DETIP_NATIVE(sub_8249BD88, entityStrategyPinataAnimalIdTinker_meReleaseHeldObject);

}  // namespace detip::native::entity
