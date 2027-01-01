// avatar_anim_manager, native: the scene's anim manager, which animates the avatars registered with it on alternate
// ticks from two lists kept the same length, so their cost is spread.

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "core/profile.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_pending.h"
#include "game/avatar/avatar_support.h"
#include "game/ds/ds_list2.h"

namespace detip::native::avatar {

namespace {

// avatarInst_s.animManagerList while the avatar waits in newlyRegisteredList.
constexpr int32_t kListNewlyRegistered = 3;

constexpr float kManagedDurationScale = 0.5f;  // 0x820CC70C: managed avatars animate at half speed, every other tick

// A block of the manager's lists: an avatar.
using Entry = Ptr<avatarInst_s>;

// The shorter list, which the next avatar is inserted into.
int32_t ShorterList(const avatarAnimManagerWorkspace_s* ws) {
  return ws->avatarLists[1]->listSize < ws->avatarLists[0]->listSize ? 1 : 0;
}

}  // namespace

// avatarAnimManagerRegister(inst): the avatar queued for the scene's anim manager, its animations told to play at half
// speed.
void avatarAnimManagerRegister(avatarInst_s* inst) {
  const avatarAnimManagerWorkspace_s* ws = inst->avatarAnimManager;
  Entry* block = static_cast<Entry*>(ds::dsList2Insert(ws->newlyRegisteredList));
  *block = inst;
  support::supportPinataMsg_Send_SetAnimDuration(inst, kManagedDurationScale, 0);
  inst->animDurationScale = kManagedDurationScale;
  inst->animManagerList = kListNewlyRegistered;
}
DETIP_NATIVE(sub_821DD3F8, avatarAnimManagerRegister);

// avatarAnimManagerUnRegister(inst): the avatar taken off the anim manager's list it is in. Leaving an avatar list
// lowers the count and picks the shorter list for the next insert; animManagerList is not reset.
void avatarAnimManagerUnRegister(avatarInst_s* inst) {
  const int32_t list = inst->animManagerList;
  avatarAnimManagerWorkspace_s* ws = inst->avatarAnimManager;
  if (list == kListNewlyRegistered) {
    ds::dsList2_s* newly = ws->newlyRegisteredList;
    uint8_t* top = newly->top;
    for (uint8_t* p = newly->base; p < top; p += sizeof(Entry)) {
      if (inst == reinterpret_cast<Entry*>(p)->get()) {
        ds::dsList2RemoveBlock(newly, p);
        return;
      }
    }
    return;
  }
  if (inst->animManagerList == -1) {
    return;
  }
  ds::dsList2_s* avatars = ws->avatarLists[list];
  uint8_t* top = avatars->top;
  for (uint8_t* p = avatars->base; p < top; p += sizeof(Entry)) {
    if (inst == reinterpret_cast<Entry*>(p)->get()) {
      ds::dsList2RemoveBlock(ws->avatarLists[list], p);
      break;
    }
  }
  --ws->totalNumAvatars;
  ws->curInsertList = ShorterList(ws);
}
DETIP_NATIVE(sub_821DD460, avatarAnimManagerUnRegister);

// meTickAnim(ws): every newly registered avatar animated once (when it is in a scene) and moved to the shorter list.
// The count is taken first and the first block is taken each time, as the removal moves the rest down.
void meTickAnim(avatarAnimManagerWorkspace_s* ws) {
  DETIP_ZONE("meTickAnim");
  const ds::dsList2_s* first = ws->newlyRegisteredList;
  uint8_t* top = first->top;
  uint8_t* base = first->base;
  if (top == base || base >= top) {
    return;
  }
  uint8_t* entry = base;
  uint32_t count = static_cast<uint32_t>(((top - base - 1) / static_cast<int64_t>(sizeof(Entry)))) + 1;
  do {
    avatarInst_s* avatar = reinterpret_cast<Entry*>(entry)->get();
    model::modelInst_s* model = avatar->_model.draw;
    if (avatar->scene != nullptr) {
      avatarAnimUpdateAnimation(avatar);
      avatarSkeletonTick(avatar);
      avatarAnimBuildAnimation(avatar);
      avatarModelTick(avatar);
      *gl::glModelGetDoubleBufferedPoseDirty(model) = 1;
    }
    const int32_t index = ws->curInsertList;
    avatarInst_s* moved = reinterpret_cast<Entry*>(entry)->get();
    ds::dsList2_s* list = ws->avatarLists[index];
    if (list->max == list->top) {
      ds::meRealloc(list, list->allocSize);
    }
    // dsList2Insert, inlined.
    uint8_t* block = list->top;
    uint8_t* newTop = block + list->blockSize;
    list->listSize = static_cast<uint16_t>(list->listSize + 1);
    list->top = newTop;
    moved->animManagerList = index;
    *reinterpret_cast<Entry*>(block) = moved;
    ++ws->totalNumAvatars;
    const int32_t shorter = ShorterList(ws);
    // dsList2RemoveBlock(newlyRegisteredList, entry), inlined.
    ds::dsList2_s* newly = ws->newlyRegisteredList;
    ws->curInsertList = shorter;
    const uint32_t blockSize = newly->blockSize;
    uint8_t* end = newly->top - blockSize;
    if (entry < end) {
      std::memmove(entry, entry + blockSize, static_cast<size_t>(end - entry));
    }
    newly->listSize = static_cast<uint16_t>(newly->listSize + 0xFFFF);
    newly->top -= newly->blockSize;
  } while (--count != 0);
}
DETIP_NATIVE(sub_821DD570, meTickAnim);

}  // namespace detip::native::avatar
