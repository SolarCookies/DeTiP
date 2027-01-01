#pragma once

// support_pinata_service, native: what the service, permissions, xui, challenges and contract files call that neither
// support A's support_pinata_shop_pending.h nor a native header declares. Declared only, with the guest symbol each
// stands for; fields the original reads inline from structures with no native layout yet are accessors with the offset
// or address they stand for. Declarations other headers already have are repeated word for word.
//
// support_pinata_shop_pending.h comes first: these files reach most of what they call through it.

#include <cstdint>

#include "game/support/support_pinata_shop_pending.h"
#include "ml/ml_types.h"

namespace detip::native::entity::scenecontrol {

// meGetChallengeReqs() (sub_823AC7A0): the host player's challenge requirements, null without a host. Native in
// entity_scenecontrol_pinata_challenges.cpp, which no header declares yet; its definition's signature. (Support A's
// support_pinata_shop_pending.h declares it under challenge:: returning const uint8_t*.)
challenge::challengeRequirementInst_s* meGetChallengeReqs();

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::entity {

// The garden's three signposts (0x83DBDA34, set by entityAvatarPinataSignpost): slot 0 the way into the trap garden of
// service 10, slot 1 into that of service 11, slot 2 the way out of a sub garden (the post office's). Read inline.
avatar::avatarInst_s* entityAvatarPinataSignpostGetSlot(uint32_t slot);

}  // namespace detip::native::entity

namespace detip::native::d3dx {

// D3DXQuaternionRotationYawPitchRoll(out, yaw, pitch, roll) (sub_82712728): the rotation of a yaw, a pitch and a roll.
ml::mlQuat* D3DXQuaternionRotationYawPitchRoll(ml::mlQuat* out, float yaw, float pitch, float roll);

}  // namespace detip::native::d3dx

namespace detip::native::gl {

// glStringCompare(a, b) (sub_822276D0): strcmp. (As in asset_pending.h.)
int32_t glStringCompare(const char* a, const char* b);

}  // namespace detip::native::gl

namespace detip::native::ui {

// The ui's shared text buffer (g_uiTextBuffer, 0x83E9F4B0, 2048 wide characters). (As in
// entity_scenecontrol_pinata_slotmachine_pending.h.)
char16_t* uiGetTextBuffer();

// The ui system instance's request to close the saving screen (MeUiSystemInst +19116), set when a photo upload ends
// while it saved. Written inline.
int32_t& uiSystemInstSavingCloseRequest();

}  // namespace detip::native::ui

namespace detip::native::support {

// supportPinataTagGetFromName(name) (sub_825A1BD8): the tag a "supportPinataTag_<name>" string names, written over the
// string's first word. (As in support_pinata_msg.h, whose sibling defines it: the name is written to, so it is not
// const; support_pinata_shop_pending.h's const char* overload has no definition.)
int32_t supportPinataTagGetFromName(char* name);

// support_pinata_savegame's content record (0x82BA4C30) as the photo code reaches it besides the accessors of
// support_pinata_shop_pending.h: the word at +32, which appMainFileUnitInit takes as the content's largest file size
// (support_pinata_shop_pending.h's supportPinataSaveGameContentGetPath names the same word a path). The record itself
// is supportPinataSaveGameGetContent (support_pinata_garden.h).
uint32_t supportPinataSaveGameContentGetMaxFileSize();

}  // namespace detip::native::support
