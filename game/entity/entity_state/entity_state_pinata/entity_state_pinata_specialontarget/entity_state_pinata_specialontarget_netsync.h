#pragma once

// entity state pinata special on target netsync, native: the special on target state's target, sent to the other
// boxes (stage 1 entity_state_pinata_specialontarget/entity_state_pinata_specialontarget_netsync.cpp).

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::entity {

void entityStatePinataSpecialOnTargetNetSyncSendTarget(avatar::avatarInst_s* actor, avatar::avatarInst_s* target);

}  // namespace detip::native::entity
