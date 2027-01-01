#pragma once

// pinatajuice net sync, native: what the juice's net sync files (pinatajuice_netsync.cpp, pinatajuice_donetsync.cpp,
// pinatajuice_dov2netsync.cpp) call that the headers they can include do not declare. Declared only, with the guest
// symbol each stands for; the signatures repeat the native definitions or other pending headers word for word.

#include <cstdint>

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::live {

struct netPackInst_s;  // a net pack instance, as the label module's pending header names it

}  // namespace detip::native::live

namespace detip::native::net {

// The label module's version 1 packs: the label (0x83DC1AF8) and a label element (0x83DC1B08). (As in
// support_pinata_label_pending.h; the type is net::netPackInst_s.)
live::netPackInst_s* netPackGetLabelDov1Pack();
live::netPackInst_s* netPackGetLabelDov1ElementPack();

}  // namespace detip::native::net

namespace detip::native::support {

// supportPinataMsg_Send_AvatarPacked(avatar) (sub_8258B600), supportPinataMsg_Send_AvatarUnmarked(avatar)
// (sub_8258B658) and supportPinataMsg_Send_StoreMark(target, mark) (sub_8258CE80): native in
// game/support/support_pinata_msg.h, which clashes with pinatajuice_pending.h.
uint32_t supportPinataMsg_Send_AvatarPacked(avatar::avatarInst_s* avatar);
uint32_t supportPinataMsg_Send_AvatarUnmarked(avatar::avatarInst_s* avatar);
uint32_t supportPinataMsg_Send_StoreMark(avatar::avatarInst_s* target, uint32_t mark);

}  // namespace detip::native::support

namespace detip::native::pinataavatar {

// pinataavatarInstSendPackedValue(avatar, value) (sub_825655B8): the avatar's packed value sent to the other boxes.
// (As in entity_body_pinata_animal_pending.h.)
void pinataavatarInstSendPackedValue(avatar::avatarInst_s* avatar, float value);

}  // namespace detip::native::pinataavatar
