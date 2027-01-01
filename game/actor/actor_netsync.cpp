// actor_netsync, native: an actor's net sync tick: the time since the last update counted, and a remote actor following
// dead reckoning, or its perch while perching.
// The actor's net sync packs set up.

#include <cstdint>

#include "core/native.h"
#include "game/actor/actor.h"
#include "game/actor/actor_body.h"
#include "game/actor/actor_pending.h"
#include "game/actor/actor_support.h"
#include "game/actor/actor_netsync/actor_netsync_support.h"
#include "game/net/net_pack.h"

namespace detip::native::actor {

namespace {

constexpr float kSinceUpdateMax = 999999.875f;  // 0x8210AA00

// The body states of perching (on the perch's position and rotation) and the one left alone.
constexpr uint32_t kStatePerch = 26;
constexpr uint32_t kStatePerchTurn = 80;
constexpr uint32_t kStatePerchIdle = 101;
constexpr uint32_t kStateNoSync = 147;

actorNetSyncWorkspace_s g_actorNetSync;

// The pack entries (a file static table at 0x82BF619C): the version 2 create's (+0), the version 1 create's (+1240),
// the create's (+1360) and the update's (+2428); the body state update's is netMainInit's.
constexpr net::netPackEntry_s kDOV2CreateEntries[] = {net::U32Entry(0u, 139u)};
constexpr net::netPackEntry_s kDOV1CreateEntries[] = {net::U32Entry(0u, 139u)};
constexpr net::netPackEntry_s kCreateEntries[] = {net::U32Entry(0u, 156u)};
constexpr net::netPackEntry_s kUpdateEntries[] = {net::IntEntry(0, 1), net::IntEntry(0, 1)};

}  // namespace

actorNetSyncWorkspace_s* actorNetSyncGetWorkspace() {
  return &g_actorNetSync;
}

net::netPackInst_s* actorStateNetSyncGetPack() {
  return &g_actorNetSync.statePack;
}

// _actorNetSyncTick(actor): the time since the last update counted (up to its maximum); a remote actor's position
// follows dead reckoning, or (perching) the perch's position and rotation; state 147 is left alone.
void _actorNetSyncTick(avatar::avatarInst_s* actor) {
  actorInst_s* self = ActorOf(actor);
  float since = self->_netsync.deadReckoning.timer;
  if (since < kSinceUpdateMax) {
    since += app::appGetDeltaTick();
    self->_netsync.deadReckoning.timer = since;
    if (!(since < kSinceUpdateMax)) {
      self->_netsync.deadReckoning.timer = kSinceUpdateMax;
    }
  }
  const obj::gameIdComplete_s& id = AsObj(actor)->_id.complete;
  if (static_cast<int8_t>(obj::objIdIsLocal(id.key, id.save)) == -1) {
    return;
  }
  actorBodyInst_s* body = self->body;
  const uint32_t state = body->_state.id;
  if (state == kStateNoSync) {
    return;
  }
  if (state == kStatePerch || state == kStatePerchTurn || state == kStatePerchIdle) {
    ml::mlVec position;
    ml::mlRot_s pyr;
    if (support::supportPinataActorPathGetTargetPerchPosRot(body, &position, &pyr) != 0) {
      actorPosSet(actor, &position);
      avatar::avatarRotSetPYR(actor, &pyr);
      actorBodyInst_s* actorBody = ActorOf(actor)->body;
      if (actorBody != nullptr) {
        actorBodyRotationClearWantedRotation(actorBody);
      }
      return;
    }
  }
  actorNetSyncPosCheckTick(actor);
}
DETIP_NATIVE(sub_821BD4E8, _actorNetSyncTick);

// actorNetSyncInitDataTables(): the packs of the create (1 entry), update (2), and dynamic object version 1 and 2
// create messages (1 each).
void actorNetSyncInitDataTables() {
  net::netPackInstInit(&g_actorNetSync.createPack, kCreateEntries);
  net::netPackInstInit(&g_actorNetSync.updatePack, kUpdateEntries);
  net::netPackInstInit(&g_actorNetSync.dov1CreatePack, kDOV1CreateEntries);
  net::netPackInstInit(&g_actorNetSync.dov2CreatePack, kDOV2CreateEntries);
}
DETIP_NATIVE(sub_821BE078, actorNetSyncInitDataTables);

}  // namespace detip::native::actor
