#pragma once

// avatar, native: what the avatar's files share beyond its types: the avatar of a tick tree node, the avatar an
// attached avatar hangs on, and the float constants most files use.

#include <cstddef>
#include <cstdint>

#include "game/avatar/avatar_types.h"

namespace detip::native::avatar {

// The avatar of its tick tree node.
inline avatarInst_s* AvatarOfTickTreeNode(ds::dsTreeNode_s* node) {
  return reinterpret_cast<avatarInst_s*>(reinterpret_cast<uint8_t*>(node) - offsetof(avatarInst_s, tickTreeNode));
}

// The avatar an attached avatar hangs on: the one it is waiting for, else its tick tree parent; null when not attached.
// (Without a tick tree parent the original computes an address 0x938 below 0; natively that is null.)
inline avatarInst_s* AttachParent(const avatarInst_s* inst) {
  const avatarAttach_s* attach = inst->_attach;
  if (attach == nullptr) {
    return nullptr;
  }
  if (attach->wantedParent != nullptr) {
    return attach->wantedParent;
  }
  ds::dsTreeNode_s* parent = inst->tickTreeNode.parentPtr;
  return parent != nullptr ? AvatarOfTickTreeNode(parent) : nullptr;
}

// [part anim]
// [end part anim]

// [part model]
// [end part model]

// [part volume]
// [end part volume]

// [part netsync]
// [end part netsync]

// [part emitter]
// [end part emitter]

// [part inst]
// [end part inst]

}  // namespace detip::native::avatar
