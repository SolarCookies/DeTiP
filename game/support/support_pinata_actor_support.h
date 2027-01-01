#pragma once

// support pinata actor group, native: what the native support_pinata_actor files share (stage 1
// support_pinata_support1.h and support_pinata_support1f.h): a pinata actor's body, mind and strategy as the entity
// objects they are in the game, its juice and stats, the body flags the support code names, the A* node positions, the
// inlined node list push, the live message sends the original inlines and the random numbers.
//
// Everything lives in detip::native::support::pinata_actor, so these inline helpers never collide with another support
// group's.

#include <cstdint>
#include <cstring>

#include "core/native_ptr.h"
#include "core/part_offset.h"
#include "game/actor/actor.h"
#include "game/actor/actor_body_types.h"
#include "game/actor/actor_mind_goal.h"
#include "game/actor/actor_mind_goal_types.h"
#include "game/actor/actor_mind_types.h"
#include "game/actor/actor_types.h"
#include "game/avatar/avatar.h"
#include "game/astar/astar_types.h"
#include "game/avatar/avatar_message_support.h"
#include "game/avatar/avatar_types.h"
#include "game/ds/ds_list2.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/live/live_session/live_session_send.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/obj/obj_message.h"
#include "game/obj/obj_types.h"
#include "game/entity/entity_types.h"
#include "game/entity/entity_strategy/entity_strategy_types.h"
#include "game/pinataactor/pinataactor_types.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/stats/stats_types.h"
#include "game/support/support_pinata_actor_pending.h"
#include "ml/ml_types.h"

namespace detip::native::support::pinata_actor {

// The avatar class's instance size, where the actor's own part starts (guest +0x960), and the actor's instance size
// (guest 2720), where the pinata actor's own part starts (guest +0xAA0).
inline uint32_t AvatarInstanceSize() {
  static const uint32_t size = [] {
    obj::objSizeInfo_s info{};
    avatar::avatar_meGetSize(&info);
    return info.instance;
  }();
  return size;
}

inline uint32_t ActorPartOffset() {
  return PartOffset<actor::actorInst_s>(AvatarInstanceSize());
}

// The actor's own part of an actor instance.
inline actor::actorInst_s* ActorOf(avatar::avatarInst_s* actor) {
  return reinterpret_cast<actor::actorInst_s*>(reinterpret_cast<uint8_t*>(actor) + ActorPartOffset());
}

using avatar::AsObj;

inline avatar::avatarInst_s* AsAvatar(obj::objInst_s* inst) {
  return reinterpret_cast<avatar::avatarInst_s*>(inst);
}

using obj::SendMsg;
using avatar::SendMsg;

// The actor's body, mind and strategy as the entity objects of a pinata (entityBodyPinataInst_s,
// entityMindPinataAnimalInst_s, entityStrategyPinataAnimalInst_s), whose first parts are the actor's.
inline entity::entityBodyPinataInst_s* PinataBody(actor::actorBodyInst_s* body) {
  return reinterpret_cast<entity::entityBodyPinataInst_s*>(body);
}

inline entity::entityBodyPinataInst_s* PinataBody(avatar::avatarInst_s* actor) {
  return PinataBody(static_cast<actor::actorBodyInst_s*>(ActorOf(actor)->body));
}

inline entity::entityMindPinataAnimalInst_s* AnimalMind(actor::actorMindInst_s* mind) {
  return reinterpret_cast<entity::entityMindPinataAnimalInst_s*>(mind);
}

inline actor::actorMindInst_s* Mind(avatar::avatarInst_s* actor) {
  return ActorOf(actor)->mind;
}

inline entity::entityStrategyPinataAnimalInst_s* AnimalStrategy(actor::actorStrategyInst_s* strategy) {
  return reinterpret_cast<entity::entityStrategyPinataAnimalInst_s*>(strategy);
}

inline entity::entityStrategyPinataAnimalInst_s* AnimalStrategy(avatar::avatarInst_s* actor) {
  return AnimalStrategy(static_cast<actor::actorStrategyInst_s*>(ActorOf(actor)->strategy));
}

inline actor::actorStrategyInst_s* AsActorStrategy(entity::entityStrategyPinataAnimalInst_s* strategy) {
  return &strategy->_strategy;
}

// The actor a strategy drives, and a body's actor.
inline avatar::avatarInst_s* StrategyActor(const entity::entityStrategyPinataAnimalInst_s* strategy) {
  return strategy->_strategy.actor;
}

inline avatar::avatarInst_s* BodyActor(const actor::actorBodyInst_s* body) {
  return body->actor;
}

// The pinata's juice (the avatar's team data, +0x78).
inline pinatajuice::pinatajuiceInst_s* Juice(avatar::avatarInst_s* avatar) {
  return static_cast<pinatajuice::pinatajuiceInst_s*>(static_cast<void*>(avatar->_teamData));
}

inline const pinatajuice::pinatajuiceInst_s* Juice(const avatar::avatarInst_s* avatar) {
  return static_cast<const pinatajuice::pinatajuiceInst_s*>(static_cast<const void*>(avatar->_teamData));
}

// The stats of a juice's stats unit (juice +48, its +0), null without a juice or a unit.
inline stats::statsActorCommon_s* JuiceStats(const pinatajuice::pinatajuiceInst_s* juice) {
  if (juice == nullptr || juice->statsUnit == nullptr) {
    return nullptr;
  }
  return stats::StatsAs<stats::statsActorCommon_s>(static_cast<stats::statsCommon_s*>(juice->statsUnit->common));
}

inline stats::statsActorCommon_s* AvatarStats(const avatar::avatarInst_s* avatar) {
  return JuiceStats(Juice(avatar));
}

// The pinata actor's own part (guest +0xAA0) and the stats of its own juice's stats unit (guest actor +0xAD0, its +0),
// null without a unit.
inline pinataactor::pinataactorInst_s* PinataActor(avatar::avatarInst_s* actor) {
  return reinterpret_cast<pinataactor::pinataactorInst_s*>(reinterpret_cast<uint8_t*>(actor) + PartOffset<pinataactor::pinataactorInst_s>(ActorPartOffset() + static_cast<uint32_t>(sizeof(actor::actorInst_s))));
}

inline stats::statsActorCommon_s* OwnStats(avatar::avatarInst_s* actor) {
  stats::statsManagerUnit_s* unit = PinataActor(actor)->juice.statsUnit;
  return unit != nullptr ? stats::StatsAs<stats::statsActorCommon_s>(static_cast<stats::statsCommon_s*>(unit->common)) : nullptr;
}

// The scale an avatar's sizes take: its model scale's z times its own scale's z (guest +592 times +184).
inline float AvatarScale(const avatar::avatarInst_s* avatar) {
  return avatar->_model.scale.z * avatar->scale.z;
}

// The pinata body's flag bytes the support code names, by their byte (their guest offset less 0x410). Some flags carry
// different meanings in different places of the original; the names say what the support code reads them as.
inline constexpr uint32_t kFlagWantsToPerch = 5;        // +0x415
inline constexpr uint32_t kFlagEating = 8;              // +0x418
inline constexpr uint32_t kFlagBusy11 = 11;             // +0x41B
inline constexpr uint32_t kFlagHovers = 22;             // +0x426 also the panic flag, and helper mode 4
inline constexpr uint32_t kFlagOnPath = 52;             // +0x444 also "carried"
inline constexpr uint32_t kFlagClimbing = 56;           // +0x448 also "animals only" and helper mode 3
inline constexpr uint32_t kFlagPathBlocked = 57;        // +0x449
inline constexpr uint32_t kFlagTalking = 58;            // +0x44A
inline constexpr uint32_t kFlagBusy62 = 62;             // +0x44E
inline constexpr uint32_t kFlagBusy70 = 70;             // +0x456
inline constexpr uint32_t kFlagTalkPending = 71;        // +0x457
inline constexpr uint32_t kFlagMeetReady = 80;          // +0x460 also "may fight"
inline constexpr uint32_t kFlagListening = 87;          // +0x467
inline constexpr uint32_t kFlagTrapped = 99;            // +0x473 also "can meet"
inline constexpr uint32_t kFlagCaught = 100;            // +0x474
inline constexpr uint32_t kFlagExploded = 114;          // +0x482
inline constexpr uint32_t kFlagMovement = 112;          // +0x480 passed to the anim speeds
inline constexpr uint32_t kFlagAvoiding = 124;          // +0x48C
inline constexpr uint32_t kFlagAlwaysRun = 141;         // +0x49D
inline constexpr uint32_t kFlagGrounded = 144;          // +0x4A0

inline uint8_t& Flag(entity::entityBodyPinataInst_s* body, uint32_t flag) {
  return body->pinataBody.flags[flag];
}

// The garden region kind a body is meant for: 3 trapped, 2 caught, else 1.
inline int32_t BodyRegionKind(entity::entityBodyPinataInst_s* body) {
  if (Flag(body, kFlagTrapped) != 0) {
    return 3;
  }
  return Flag(body, kFlagCaught) != 0 ? 2 : 1;
}

// The position of an A* node of a graph.
inline ml::mlVec* NodePosition(const astar::aStarData_s* data, uint32_t node) {
  return &reinterpret_cast<astar::aStarNodeData_s*>(static_cast<uint8_t*>(data->nodes) + data->nodeStride * node)->position;
}

// The units of an A* node list, two bytes each: the node in the top 15 bits, a partial flag in the low bit.
inline uint16_t* NodeListBegin(const astar::aStarNodeList_s* list) {
  return reinterpret_cast<uint16_t*>(static_cast<uint8_t*>(list->nodeList.base));
}

inline uint16_t* NodeListEnd(const astar::aStarNodeList_s* list) {
  return reinterpret_cast<uint16_t*>(static_cast<uint8_t*>(list->nodeList.top));
}

inline bool NodeListEmpty(const astar::aStarNodeList_s* list) {
  return list->nodeList.top == list->nodeList.base;
}

// A unit pushed on a node list (the dsList2Insert the original inlines).
inline void NodeListPush(astar::aStarNodeList_s* list, uint16_t unit) {
  *static_cast<uint16_t*>(ds::dsList2Insert(&list->nodeList)) = unit;
}

// A node list the A* code allocated, destroyed and freed.
inline void NodeListFree(astar::aStarNodeList_s* list) {
  ds::dsList2Destruct(&list->nodeList);
  gl::glMemFree(list);
}

using avatar::IsLocal;

// The session user byte of an object's game id (its +2), which a live message is sent to.
inline uint8_t IdUser(const avatar::avatarInst_s* avatar) {
  return AsObj(avatar)->_id.complete.key;
}

using live::IsClient;
using live::IsHosting;

// The current session when it is running (states 2, 3 and 4), as the senders test it; null otherwise.
inline live::liveSessionInst_s* RunningSession() {
  live::liveSessionInst_s* const session = live::liveSessionsGetInstance(live::kSessionKeyCurrent);
  if (session == nullptr) {
    return nullptr;
  }
  const int32_t state = live::liveSessionInstGetState(session);
  return state == 2 || state == 4 || state == 3 ? session : nullptr;
}

// Whether a running session holds back the interaction possible message: the current session in a state, with its
// flag at +484 clear.
inline bool SessionHoldsInteraction() {
  live::liveSessionInst_s* const session = live::liveSessionsGetInstance(live::kSessionKeyCurrent);
  return session != nullptr && live::liveSessionInstGetState(session) != 0 && live::liveSessionInstGetEnding(session) == 0;
}

// The message sent to one member of the running session (its index, -1 for none), when the member is connected.
inline void SendToMember(uint8_t member, uint32_t messageId, const void* buffer, uint32_t bits, const void* header, uint32_t channel) {
  live::liveSessionInst_s* const session = RunningSession();
  if (session == nullptr || static_cast<int8_t>(member) == -1) {
    return;
  }
  if (live::liveSessionInstIsMemberConnected(session, member) == 0) {
    return;
  }
  void* const address = live::liveSessionGroupGetAddress(live::liveSessionInstGetMembers(session), member);
  if (address == nullptr) {
    return;
  }
  live::liveMsgsOutboxSendEx(0, live::kSessionKeyCurrent, 1, messageId, channel, header, buffer, bits, address, 0, 1, 0, 0);
}

using live::SendToSessionMembers;

// The bits a game id takes at the start of a live message, and the channel the pinata messages go on.
inline constexpr uint32_t kGameIdBits = 21;
inline constexpr uint32_t kPinataChannel = 6;

// A live message's data buffer, cleared, with the object's game id packed at bit 0.
inline uint8_t* NewMessage(const avatar::avatarInst_s* avatar) {
  auto* buffer = static_cast<uint8_t*>(live::meLiveMsgsInstGetDataBuffer(1));
  net::netPackCommonAvatarTo(buffer, &AsObj(avatar)->_id.complete, 0, 1);
  return buffer;
}

// A value packed with a pack table at `bit`; the bits up to its end.
inline uint32_t PackValue(live::netPackInst_s* pack, uint8_t* buffer, uint32_t value, uint32_t bit) {
  net::netPackInstCompressTo(pack, buffer, &value, 0, bit);
  return net::netPackInstGetFirstEntryBits(pack) + bit;
}

using ml::RandomUnit;

// The inlined random float between low and high: (high - low) * u + low.
inline float RandomRange(float low, float high) {
  const float unit = RandomUnit();
  return low + (high - low) * unit;
}

// The goals the support code adds to a mind. A goal's own data follows the actorMindGoal_s it starts with.
template <typename Goal>
Goal* GoalAs(actor::actorMindGoal_s* goal) {
  return reinterpret_cast<Goal*>(goal);
}

// strncpy_s(dst, size, src, size - 1) as the goals' names are copied: at most size - 1 characters, then the terminator.
inline void CopyName(char* dst, uint32_t size, const char* src) {
  const size_t length = strnlen(src, size - 1);
  std::memcpy(dst, src, length);
  dst[length] = '\0';
}

using actor::actorMindGoalAdd;

// The state transition names the support code plays (supportPinataActorStateTransition_e, 0x820D6048 on, 128 bytes
// apart) and the body flag it waits on (actorBodyFlagId_e names, 0x82BF6FD0 on, entry 50).
inline constexpr const char* kTransitionCheer = "supportPinataActorStateTransition_Cheer";
inline constexpr const char* kTransitionDisappoint = "supportPinataActorStateTransition_Disappoint";
inline constexpr const char* kTransitionExplode = "supportPinataActorStateTransition_Explode";
inline constexpr const char* kTransitionPerchQuick = "supportPinataActorStateTransition_PerchQuick";
inline constexpr const char* kTransitionPopState = "supportPinataActorStateTransition_PopState";
inline constexpr const char* kTransitionStandQuick = "supportPinataActorStateTransition_StandQuick";
inline constexpr const char* kBodyFlagIsStanding = "actorBodyFlagId_IsStanding";

// The bytes of a goal's transition name and of a flag's name in the goal data.
inline constexpr uint32_t kGoalTransitionSize = 64;
inline constexpr uint32_t kGoalFlagSize = 48;

// A GoToStateUsingButtons goal (38) of a state transition, filled in after it was added.
inline actor::actorMindGoal_s* SetTransition(actor::actorMindGoal_s* goal, const char* transition) {
  CopyName(GoalAs<actor::actorMindGoal_GoToStateUsingButtons_s>(goal)->extra.transitionDb, kGoalTransitionSize, transition);
  return goal;
}

inline actor::actorMindGoal_s* AddTransitionGoal(actor::actorMindInst_s* mind, const char* transition) {
  return SetTransition(actor::actorMindGoalAdd(mind, actor::actorMindGoalId_GoToStateUsingButtons), transition);
}

// A WaitForFlag goal (86) on a body flag and the value it waits for, filled in after it was added.
inline actor::actorMindGoal_s* SetWaitForFlag(actor::actorMindGoal_s* goal, const char* flag, int32_t value) {
  auto* waitForFlag = GoalAs<actor::actorMindGoal_WaitForFlag_s>(goal);
  CopyName(waitForFlag->extra.flag, kGoalFlagSize, flag);
  waitForFlag->extra.value = value;
  return goal;
}

inline actor::actorMindGoal_s* AddWaitForBodyFlag(actor::actorMindInst_s* mind, const char* flag, int32_t value) {
  return SetWaitForFlag(actor::actorMindGoalAdd(mind, actor::actorMindGoalId_WaitForFlag), flag, value);
}

}  // namespace detip::native::support::pinata_actor
