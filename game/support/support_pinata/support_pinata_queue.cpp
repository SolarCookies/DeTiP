// support_pinata_queue, native: the queues of avatars waiting for something (a dsList2_s of {avatar, priority},
// highest priority first, the order of joining kept among equals), and the reward a player gets for an action.

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/ds/ds_serialise.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/serialise/serialise.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_animal_support.h"
#include "game/support/support_pinata_animal_types.h"
#include "ml/ml_fpu.h"

namespace detip::native::support {

using namespace pinata_animal;

namespace {

// The action rewards: the chocolate coins per action kind (0x820D35EC), doubled from level 21 (and for the tutorial's
// player in just for fun mode), half again from level 11. The guest's table is fifteen kinds long; a kind past it
// reads the data after it there, and gets nothing here.
constexpr int32_t kActionRewards[] = {10, 50, 10, 50, 50, 30, 30, 50, 60, 0, 50, 50, 50, 10, 30};
constexpr uint32_t kActionRewardKinds = sizeof(kActionRewards) / sizeof(kActionRewards[0]);
constexpr float kRewardDouble = 2.0f;     // 0x820E6F80
constexpr float kRewardAndAHalf = 1.5f;   // 0x820F5AA8
constexpr uint32_t kDoubleAbove = 20;
constexpr uint32_t kHalfAbove = 10;

// A reward scaled by a factor and truncated (fctiwz).
int32_t ScaledReward(int32_t amount, float factor) {
  return ml::ConvertToInt32TowardZero(static_cast<float>(amount) * factor);
}

}  // namespace

// supportPinataQueueJoin(queue, avatar, priority): the avatar added before the first entry of a lower priority, the
// list grown by its allocation size when full.
void supportPinataQueueJoin(ds::dsList2_s* queue, avatar::avatarInst_s* avatar, uint32_t priority) {
  uint8_t* base = queue->base;
  uint8_t* const top = queue->top;
  uint32_t place = 0;
  for (const uint8_t* entry = base; entry < top; entry += sizeof(supportPinataQueueEntry_s)) {
    if (static_cast<int32_t>(priority) > reinterpret_cast<const supportPinataQueueEntry_s*>(entry)->priority) {
      break;
    }
    ++place;
  }
  const uint32_t count = queue->listSize;
  if (top == queue->max.get()) {
    const uint32_t used = static_cast<uint32_t>(top - base);
    const uint32_t size = static_cast<uint32_t>(queue->allocSize) * static_cast<uint32_t>(queue->blockSize) + used;
    base = static_cast<uint8_t*>(base != nullptr ? gl::glMemRealloc(base, size) : gl::glMemAlloc(size));
    queue->base = base;
    queue->top = base + used;
    queue->max = base + size;
  }
  uint8_t* last = queue->top;
  const uint32_t blockSize = queue->blockSize;
  uint8_t* newTop = last + blockSize;
  queue->listSize = static_cast<uint16_t>(queue->listSize + 1);
  queue->top = newTop;
  if (place == count) {
    auto* entry = reinterpret_cast<supportPinataQueueEntry_s*>(last);
    entry->avatar = avatar;
    entry->priority = static_cast<int32_t>(priority);
    return;
  }
  // The entries from the place on moved up one block.
  uint8_t* slot = base + blockSize * place;
  std::memmove(slot + blockSize, slot, static_cast<size_t>(newTop - (base + (place + 1) * blockSize)));
  auto* entry = reinterpret_cast<supportPinataQueueEntry_s*>(slot);
  entry->avatar = avatar;
  entry->priority = static_cast<int32_t>(priority);
}
DETIP_NATIVE(sub_82590F68, supportPinataQueueJoin);

// supportPinataQueue_Serialise(stream, queue): the list, each entry's avatar as a pointer and its priority. Retail
// quirk: the priority's read or write result does not become the stream's success flag.
int32_t supportPinataQueue_Serialise(serialise::serialiseStream_s* stream, ds::dsList2_s* queue) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(ds::dsList2_s));
  for (uint8_t* block = ds::dsList2SerialiseInitX(stream, queue, static_cast<int32_t>(sizeof(supportPinataQueueEntry_s)), "list"); block != nullptr; block = ds::dsList2SerialiseLoopX(stream, queue, block)) {
    auto* entry = reinterpret_cast<supportPinataQueueEntry_s*>(block);
    serialise::RWPointer(stream, &entry->avatar, "avatar");
    serialise::RWIntLeaveSuccess(stream, &entry->priority, "priority");
  }
  return 1;
}
DETIP_NATIVE(sub_82591080, supportPinataQueue_Serialise);

// supportPinataRewardPlayerForAction(kind, key, cursor, avatar, remote): the player of a key rewarded for an action:
// with the cursor's tutorial tool out (the cursor's remote word), cells spawned at the avatar and the tool closed
// instead. A local player is credited directly (the tutorial's player in tutorial or just for fun mode), a remote one by
// the host over the net. The original returns what its last call left in r3, which no caller reads.
void supportPinataRewardPlayerForAction(uint32_t kind, uint32_t key, cursor::cursorInst_s* cursor, avatar::avatarInst_s* avatar, uint32_t remote) {
  if (cursor != nullptr && cursor::cursorInstGetRemote(cursor) != 0) {
    ml::mlVec position;
    float radius = 0.0f;
    supportPinataAvatarGetInteractPosAndRadius(avatar, &position, &radius, 1);
    cursor::cursorCookieCutterSpawnCells(cursor, &position, radius);
    cursor::cursorNetSyncSendSparkleOrCloseTool(cursor, avatar, 0);
    return;
  }
  const int32_t user = static_cast<int8_t>(key);
  if (!(user < -2) && user < 0) {
    return;
  }
  if (remote == 0) {
    if (live::liveSessionInstIsUserLocal(0, key) != 0) {
      return;
    }
  }
  const uint32_t local = live::liveSessionInstIsUserLocal(0, key);
  const int32_t justForFun = player::playerInstGetJustForFunFlag();
  player::playerInst_s* tutorialPlayer = player::playerInstGetTutorialPlayer();
  player::playerInst_s* player = nullptr;
  const bool credit = local != 0;
  if (credit) {
    const bool tutorial = player::playerInstGetTutorialFlag() != 0 || justForFun != 0;
    player = tutorial && tutorialPlayer != nullptr ? tutorialPlayer : player::playerInstGetLocalPlayer();
  } else {
    if (live::liveSessionInstIsHosting(0) == 0) {
      return;
    }
    player = player::playerInstGetFromKey(key);
  }
  if (player == nullptr) {
    return;
  }
  int32_t amount = kind < kActionRewardKinds ? kActionRewards[kind] : 0;
  if (amount == 0) {
    return;
  }
  const uint32_t level = player::playerInstGetGossipLevel(player);
  if ((justForFun != 0 && tutorialPlayer == player) || level > kDoubleAbove) {
    amount = ScaledReward(amount, kRewardDouble);
  } else if (level > kHalfAbove) {
    amount = ScaledReward(amount, kRewardAndAHalf);
  }
  if (!credit) {
    player::playerNetSyncStartupCreate(key, static_cast<uint32_t>(amount));
    return;
  }
  player::playerCreditsCredit(player, static_cast<uint32_t>(amount));
}
DETIP_NATIVE(sub_82591160, supportPinataRewardPlayerForAction);

}  // namespace detip::native::support
