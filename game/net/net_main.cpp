// net_main, native: the network module's start up: every pack table the game sends with, worked out once. The scene
// controller's three packs are the net module's own (netMainInit is all that sets them up).


#include "core/native.h"
#include "game/actor/actor_netsync/actor_netsync_support.h"
#include "game/avatar/avatar.h"
#include "game/ml/ml_net/ml_net.h"
#include "game/net/net_main.h"
#include "game/net/net_pack.h"
#include "ml/ml_constants.h"

namespace detip::native::net {

namespace {

// The scene controller's create, update and destroy packs (0x83DBD340, 0x83DBD360 and 0x83DBD350 on the guest).
struct netMainSceneControlPacks_s {
  netPackInst_s create;
  netPackInst_s destroy;
  netPackInst_s update;
};

netMainSceneControlPacks_s g_sceneControlPacks;

// The entries netMainInit sets up itself, in its order: the actor body state update's (0x82BF60FC), the rotation
// packs' (pitch, yaw and roll at 0x82BF16E0, then yaw alone at 0x82BF10B4), and the scene controller's (0x82BEFDDC,
// 0x82BEFD74 and 0x82BEFDA8).
constexpr netPackEntry_s kActorStateEntries[] = {U32Entry(0u, 31u)};
constexpr netPackEntry_s kRotationEntries[] = {FloatEntry(10, -ml::kPi, ml::kPi), FloatEntry(12, -ml::kPi, ml::kPi), FloatEntry(10, -ml::kPi, ml::kPi)};
constexpr netPackEntry_s kYawEntries[] = {FloatEntry(12, -ml::kPi, ml::kPi)};
constexpr netPackEntry_s kSceneControlCreateEntries[] = {U32Entry(0u, 49u)};
constexpr netPackEntry_s kSceneControlUpdateEntries[] = {U32Entry(0u, 1u)};
constexpr netPackEntry_s kSceneControlDestroyEntries[] = {U32Entry(0u, 1u)};

}  // namespace

netPackInst_s* netMainGetSceneControlCreatePack() {
  return &g_sceneControlPacks.create;
}

netPackInst_s* netMainGetSceneControlUpdatePack() {
  return &g_sceneControlPacks.update;
}

netPackInst_s* netMainGetSceneControlDestroyPack() {
  return &g_sceneControlPacks.destroy;
}

// netMainInit(): the pack tables of the actors, avatars, positions, rotations and the common packs.
void netMainInit() {
  actor::actorNetSyncInitDataTables();
  netPackInstInit(actor::actorStateNetSyncGetPack(), kActorStateEntries);
  avatar::avatarNetSyncInitDataTable();
  ml::mlNetPosInitDataTable();
  netPackInstInit(ml::mlNetRotGetPack(), kRotationEntries);
  netPackInstInit(ml::mlNetRotGetYawPack(), kYawEntries);
  netPackCommonInitDataTable();
  netPackInstInit(&g_sceneControlPacks.create, kSceneControlCreateEntries);
  netPackInstInit(&g_sceneControlPacks.update, kSceneControlUpdateEntries);
  netPackInstInit(&g_sceneControlPacks.destroy, kSceneControlDestroyEntries);
}
DETIP_NATIVE(sub_8224D240, netMainInit);

}  // namespace detip::native::net
