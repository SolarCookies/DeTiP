// entity_scenecontrol_pinata_digitalobjects, native: the pinata digital objects scene controller: the checks for
// received crates and gifts (the digital objects of the marketplace) while the user is signed in to Live, and the
// callbacks the digital objects call back into the garden with.

#include <bit>
#include <cstdint>
#include <vector>

#include "core/native.h"
#include "game/app/app.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_misc_support.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_common.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_digitalobjects.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_support.h"
#include "game/game/game_digitalobjects.h"
#include "game/scene/scene_control.h"
#include "game/support/support_pinata_garden.h"
#include "platform/platform_win32.h"

namespace detip::native::entity::scenecontrol {

namespace {

constexpr uint32_t kFlagReturned = 2;    // a gift of ours the service rolled back
constexpr uint32_t kFlagRetrievedOnCommit = 64;
constexpr uint32_t kStatGiftRetrieved = 9257;
constexpr uint32_t kCharacterLeafos = 383;
constexpr uint32_t kLineRollback = 44;
constexpr uint32_t kNone = 0xFFFFFFFFu;
constexpr float kCountdownDone = std::bit_cast<float>(0x3A83126Fu);  // 0.001, 0x8204A4A0

// meInstDestruct(inst): the digital objects workspace, when there is one, told so (meAppMainDigitalObjectsSetMode(0)).
void meInstDestruct([[maybe_unused]] entitySceneControlPinataDigitalObjectsInst_s* inst) {
  if (*app::appMainDigitalObjectsGetState() != 0) {
    app::meAppMainDigitalObjectsSetMode(0);
  }
}
DETIP_NATIVE(sub_823C6268, meInstDestruct);

// meEntitySceneControlPinataDigitalObjectsRetrieveOnCommitStart(retrieve): whether the digital objects are retrieved
// when a commit starts (1 for any nonzero value).
void meEntitySceneControlPinataDigitalObjectsRetrieveOnCommitStart(uint32_t retrieve) {
  *game::gameDigitalObjectsGetRetrieveOnCommit() = retrieve != 0 ? 1 : 0;
}
DETIP_NATIVE(sub_823C66E0, meEntitySceneControlPinataDigitalObjectsRetrieveOnCommitStart);

// A received digital object added to the crate table (gameDigtialObjectsAdd) when it is a finished gift, its header's
// flags first given `flags`, with the wall clock time now as its arrival, and counted as added since the last mail. The
// original sets the flags in the received data's own header, which is also the header it adds; natively the data is
// the caller's, so a copy of it takes them.
void AddGift(const void* data, uint32_t size, uint32_t flags) {
  if (size < sizeof(game::gameDigitalObjectsHeader_s)) {
    return;
  }
  std::vector<uint8_t> copy(static_cast<const uint8_t*>(data), static_cast<const uint8_t*>(data) + size);
  auto* const header = reinterpret_cast<game::gameDigitalObjectsHeader_s*>(copy.data());
  if (header->kind != game::kDigitalObjectKindCrate || header->giftKind != game::kDigitalObjectGift) {
    return;
  }
  header->flags |= flags;
  platform::SystemTime_s now{};
  platform::SystemTimeGet(&now);
  *game::gameDigitalObjectsGetAddedCount() += 1;
  game::gameDigtialObjectsAdd(copy.data(), size, header, reinterpret_cast<const uint8_t*>(&now));
}

// meEntitySceneControlPinataDigitalObjectsRetrieveOnCommit(userIndex, data, size, fromService): a gift received (from
// the service, or sent to oneself) is added to the crate table, flagged 0x40 when it came from the service; one from
// the service also sets the player stat 9257.
void meEntitySceneControlPinataDigitalObjectsRetrieveOnCommit([[maybe_unused]] uint32_t userIndex, const void* data, uint32_t size, uint32_t fromService) {
  AddGift(data, size, fromService != 0 ? kFlagRetrievedOnCommit : 0u);
  if (fromService != 0) {
    support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatGiftRetrieved);
  }
}
DETIP_NATIVE(sub_823C6700, meEntitySceneControlPinataDigitalObjectsRetrieveOnCommit);

// meEntitySceneControlPinataDigitalObjectsGiftOnRollback(userIndex, sendTo, description, size, data, result): a gift
// that could not be sent comes back: Leafos says line 44, and the gift is added back to the crate table marked
// returned (0x2).
void meEntitySceneControlPinataDigitalObjectsGiftOnRollback([[maybe_unused]] uint32_t userIndex, [[maybe_unused]] uint64_t sendTo, [[maybe_unused]] const char16_t* description, uint32_t size, const void* data, [[maybe_unused]] uint32_t result) {
  game::gameEventSendCharacterFromTableEx(kCharacterLeafos, kLineRollback, kNone, 0, 0, 0, 0, 0, nullptr, 0, 0, 0, 1, kNone, 0, kNone);
  AddGift(data, size, kFlagReturned);
}
DETIP_NATIVE(sub_823C6608, meEntitySceneControlPinataDigitalObjectsGiftOnRollback);

// The digital objects' end of a retrieve and its rollback: the next check asked for (RequestRetrieve).
void RetrieveEnded() {
  entitySceneControlPinataDigitalObjectsRequestRetrieve();
}

void RetrieveRolledBack([[maybe_unused]] uint32_t result) {
  entitySceneControlPinataDigitalObjectsRequestRetrieve();
}

// The gift committed callback, which the guest fills with nullsub_1.
void GiftCommitted([[maybe_unused]] uint32_t userIndex, [[maybe_unused]] uint64_t sendTo, [[maybe_unused]] const char16_t* description, [[maybe_unused]] uint32_t size, [[maybe_unused]] const void* data, [[maybe_unused]] uint32_t context) {}

// entitySceneControlPinataDigitalObjects_meInstConstruct(inst): the digital objects' callbacks put in their table, the
// controller idle (mode 1) with its countdown at 0, and the digital objects marked running (+0 1, +4 0). Always 1.
int32_t meInstConstruct(entitySceneControlPinataDigitalObjectsInst_s* inst, [[maybe_unused]] const scene::sceneControlObjParams_s* params, [[maybe_unused]] int32_t isSerialising) {
  app::appMainDigitalObjectsCallbacks_s* const callbacks = app::appMainDigitalObjectsGetCallbacks();
  callbacks->giftOnCommit = GiftCommitted;
  callbacks->giftOnRollback = meEntitySceneControlPinataDigitalObjectsGiftOnRollback;
  callbacks->retrieveOnCommit = meEntitySceneControlPinataDigitalObjectsRetrieveOnCommit;
  callbacks->retrieveOnCommitEnd = RetrieveEnded;
  callbacks->retrieveOnCommitStart = meEntitySceneControlPinataDigitalObjectsRetrieveOnCommitStart;
  inst->countdown = 0.0f;
  callbacks->retrieveOnRollback = RetrieveRolledBack;
  inst->mode = 0;
  *game::gameDigitalObjectsGetRunning() = 1;
  *game::gameDigitalObjectsGetRetrieveOnCommit() = 0;
  meEntitySceneControlPinataDigitalObjectsSetMode(inst, kDigitalObjectsModeSignedOut);
  return 1;
}
DETIP_NATIVE(sub_823C61B8, meInstConstruct);

// The countdown stepped by the scene's timer: whether it is still running (at or above 0.001, or NaN).
bool CountdownRunning(entitySceneControlPinataDigitalObjectsInst_s* inst) {
  scene::sceneTimerCountDown(app::appSceneGetTime(inst->base.scene), &inst->countdown);
  return !(inst->countdown < kCountdownDone);
}

// The mode to go to this tick, 0 for none.
int32_t NextMode(entitySceneControlPinataDigitalObjectsInst_s* inst) {
  const int32_t mode = inst->mode;
  if (static_cast<uint32_t>(mode) - 1 > 3) {
    return 0;
  }
  const bool signedIn = live::liveUserGroupIsDefaultUserSignedInLive() != 0;
  if (mode == kDigitalObjectsModeSignedOut) {
    return signedIn ? kDigitalObjectsModeSignedIn : 0;
  }
  if (!signedIn) {
    return kDigitalObjectsModeSignedOut;
  }
  const int32_t workspace = *app::appMainDigitalObjectsGetState();
  if (workspace == 0) {
    return kDigitalObjectsModeSignedOut;
  }
  if (mode == kDigitalObjectsModeSignedIn) {
    return workspace == 2 ? kDigitalObjectsModeWaiting : 0;
  }
  if (mode == kDigitalObjectsModeWaiting) {
    if (CountdownRunning(inst) || game::gameProfileIsAvailableForSave() == 0) {
      return 0;
    }
    const uint32_t user = ui::uiSystemInstGetUserIndex();
    if (live::liveUserPrivilegeCanCommunicate(user) == 1 || live::liveUserPrivilegeCanViewUserCreateContent(user) == 1) {
      return 0;
    }
    return support::supportPinataPhotoGetSubmit()->state == 0 ? kDigitalObjectsModeChecking : 0;
  }
  int32_t* const pending = game::gameDigitalObjectsGetRunning();
  if (*pending == 0 && CountdownRunning(inst)) {
    return 0;
  }
  *pending = 1;
  return kDigitalObjectsModeWaiting;
}

// entitySceneControlPinataDigitalObjects_meInstTick(inst): the received crates check's modes (a jump table on mode
// 1 to 4): signed out waits for a Live sign in, then for the digital objects workspace; waiting counts down and starts
// a check when the profile can be saved, the user may communicate and view user content and no photo is being
// submitted; a running check goes back to waiting once its countdown runs out or a check is pending. Then the clock
// steps on and the net sync ticks.
void entitySceneControlPinataDigitalObjects_meInstTick(entitySceneControlPinataDigitalObjectsInst_s* inst) {
  const int32_t mode = NextMode(inst);
  if (mode != 0) {
    meEntitySceneControlPinataDigitalObjectsSetMode(inst, mode);
  }
  SceneControlTick(&inst->base, SceneStep(inst->base.scene));
}
DETIP_NATIVE(sub_823C6288, entitySceneControlPinataDigitalObjects_meInstTick);

// The class's getSize: bifPartPerchPath_meGetSize (0x822BB1B8) on the guest, a bif getter whose sizes (176 and 208
// bytes) are this class's. Natively the class reports its own structs' sizes, so this stands for no function.
void DigitalObjectsGetSize(obj::objSizeInfo_s* sizeInfo) {
  SetClassSizes<entitySceneControlPinataDigitalObjectsInst_s, scene::sceneControlObjParams_s>(sizeInfo);
}

}  // namespace

// entitySceneControlPinataDigitalObjectsClassFuncGet(): the class table, filled on the first call: the scene
// controller's functions, then the class's own.
obj::objFunc_s* entitySceneControlPinataDigitalObjectsClassFuncGet() {
  static SceneControlClassTable table = MakeClassTable();
  return SceneControlClassFuncGet(table, [](scene::sceneControlObjFunc_s& funcs) {
    funcs.__objFunc.getSize = DigitalObjectsGetSize;
    funcs.__objFunc.constructor = ConstructSlot<meInstConstruct>;
    funcs.__objFunc.destructor = DestructSlot<meInstDestruct>;
    funcs.__objFunc.message = SceneControlMessageSlot;
    funcs.tick = TickSlot<entitySceneControlPinataDigitalObjects_meInstTick>;
    funcs.draw = NullDraw;
  });
}
DETIP_NATIVE(sub_823C6120, entitySceneControlPinataDigitalObjectsClassFuncGet);

void entitySceneControlPinataDigitalObjectsInstall() {
  obj::objDefSetClassFuncGet(kDefIdPinataDigitalObjects, entitySceneControlPinataDigitalObjectsClassFuncGet);
}

}  // namespace detip::native::entity::scenecontrol
