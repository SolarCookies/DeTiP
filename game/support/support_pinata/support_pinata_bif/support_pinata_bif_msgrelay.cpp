// support_pinata_bif_msgrelay, native: the message relay between the parts of a growing plant or tree (a bif): the
// messages one part passes on to the other members of its growth stage, and the relay's save data.

#include <cstddef>
#include <cstdint>

#include "core/native.h"
#include "game/bif/bif_types.h"
#include "game/obj/obj.h"
#include "game/serialise/serialise.h"
#include "game/support/support_pinata_world.h"

namespace detip::native::support {

namespace {

// The growth stage messages the relay passes on.
constexpr uint32_t kMsgCatchingUp = 373;
constexpr uint32_t kMsgPauseParts = 388;
constexpr uint32_t kMsgPause = 390;
constexpr uint32_t kMsgLargestProgress = 391;
constexpr uint32_t kMsgOtherBranches = 392;

// A member of a growth stage, from its link in the stage's list.
bif::bifPartInst_s* MemberOf(ds::dsLinkedListNode_s* link) {
  return reinterpret_cast<bif::bifPartInst_s*>(reinterpret_cast<uint8_t*>(link) - offsetof(bif::bifPartInst_s, groupLink));
}

}  // namespace

// supportPinataBifMsgRelayMessageHandler(relay, inst, msg): the growth stage messages passed on to the stage's other
// members, the catching up one only once.
void supportPinataBifMsgRelayMessageHandler(supportPinataBifMsgRelayGrowthStage_s* relay, [[maybe_unused]] avatar::avatarInst_s* inst, obj::objMsg_s* msg) {
  switch (msg->id) {
    case kMsgCatchingUp:
      if (relay->hasReceivedFinishedMsg == 0) {
        meEchoBifMsgToGrowthStageMembers(relay, meCheckIfOtherBranchesAreCatchingUpCallback, msg);
        relay->hasReceivedFinishedMsg = 1;
      }
      break;
    case kMsgPauseParts:
      meEchoBifMsgToGrowthStageMembers(relay, meNotifyOwnerToPauseBifPartsCallback, msg);
      break;
    case kMsgLargestProgress:
      meEchoBifMsgToGrowthStageMembers(relay, meGetBifPartLargestProgressCallback, msg);
      break;
    case kMsgOtherBranches:
      meEchoBifMsgToGrowthStageMembers(relay, meCheckIfOtherBranchesAreCatchingUpCallback, msg);
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_825720E0, supportPinataBifMsgRelayMessageHandler);

// meEchoBifMsgToGrowthStageMembers(relay, callback, msg): callback(member, msg) for every member of the stage but the
// sender (the message's +4 against the member's uid), until the message's pass flag says to stop.
void meEchoBifMsgToGrowthStageMembers(supportPinataBifMsgRelayGrowthStage_s* relay, uint32_t (*callback)(bif::bifPartInst_s* member, obj::objMsg_s* msg), obj::objMsg_s* msg) {
  const bif::bifMsg_s* const bifMsg = reinterpret_cast<const bif::bifMsg_s*>(msg);
  for (ds::dsLinkedListNode_s* link = relay->members.nextPtr; link != nullptr; link = link->nextPtr) {
    bif::bifPartInst_s* const member = MemberOf(link);
    if (member->uid == bifMsg->value.u) {
      continue;
    }
    if (bifMsg->pass == 0) {
      return;
    }
    callback(member, msg);
  }
}
DETIP_NATIVE(sub_825721E0, meEchoBifMsgToGrowthStageMembers);

// meCheckIfOtherBranchesAreCatchingUpCallback(inst, msg): the message handed to the member's own handler.
uint32_t meCheckIfOtherBranchesAreCatchingUpCallback(bif::bifPartInst_s* inst, obj::objMsg_s* msg) {
  return obj::objInstSendMsg(&inst->inst, msg);
}
DETIP_NATIVE(sub_82572240, meCheckIfOtherBranchesAreCatchingUpCallback);

// meNotifyOwnerToPauseBifPartsCallback(inst, msg): the member told to pause or to go on (message 390, its value the
// relayed message's first word: 1 while a fertilised branch catches the others up, 0 once it has), with the pass flag
// cleared so that the member keeps it from its own children.
uint32_t meNotifyOwnerToPauseBifPartsCallback(bif::bifPartInst_s* inst, obj::objMsg_s* msg) {
  bif::bifMsg_s pause{};
  obj::objMsgInit(&pause.header, kMsgPause);
  pause.value = reinterpret_cast<const bif::bifMsg_s*>(msg)->arg[0];
  pause.pass = 0;
  return obj::objInstSendMsg(&inst->inst, &pause.header);
}
DETIP_NATIVE(sub_82572250, meNotifyOwnerToPauseBifPartsCallback);

// meGetBifPartLargestProgressCallback(inst, msg): the message's progress (+16) raised to the member's, when that is
// larger. The original returns nothing; natively it returns 0 to share the echo's callback type.
uint32_t meGetBifPartLargestProgressCallback(bif::bifPartInst_s* inst, obj::objMsg_s* msg) {
  const bif::bifPartFunc_s* const funcs = reinterpret_cast<const bif::bifPartFunc_s*>(inst->inst.func.get());
  const float progress = funcs->calculateProgress(inst);
  bif::bifMsg_s* const bifMsg = reinterpret_cast<bif::bifMsg_s*>(msg);
  const float largest = bifMsg->arg[0].f;
  bifMsg->arg[0].f = !(progress > largest) ? largest : progress;
  return 0;
}
DETIP_NATIVE(sub_825722B8, meGetBifPartLargestProgressCallback);

// supportPinataBifMsgRelayGrowthStage_Serialise(stream, relay): whether the catching up message went out and the
// growth stage (16 bytes on the guest).
int32_t supportPinataBifMsgRelayGrowthStage_Serialise(serialise::serialiseStream_s* stream, supportPinataBifMsgRelayGrowthStage_s* relay) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(supportPinataBifMsgRelayGrowthStage_s));
  serialise::RWBool(stream, &relay->hasReceivedFinishedMsg, "hasReceivedFinishedMsg");
  serialise::RWInt(stream, &relay->finishedGrowing, "finishedGrowing");
  return 1;
}
DETIP_NATIVE(sub_82572318, supportPinataBifMsgRelayGrowthStage_Serialise);

}  // namespace detip::native::support
