#pragma once

// entity_avatar_pinata_competitor_fields, native only: the competitor fields the show and the competition lobby read
// and write inline, for files that cannot take the competitor's types (the show's pending header clashes with them). Code that can include
// entity_avatar_pinata_cameratarget_types.h uses CompetitorOf(avatar) directly instead.

#include <cstdint>

namespace detip::native::avatar {
struct avatarInst_s;
}  // namespace detip::native::avatar

namespace detip::native::obj {
struct objParams_s;
}  // namespace detip::native::obj

namespace detip::native::pinataactor {
struct pinataactorAccessories_s;
}  // namespace detip::native::pinataactor

namespace detip::native::entity {

// Its race state (guest +0x96C: 1 racing, 4 to 6 on the podium, 7 cheering, 9 disappointed) and its stats tag (+0x960).
void entityAvatarPinataCompetitorSetState(avatar::avatarInst_s* avatar, int32_t state);
int32_t entityAvatarPinataCompetitorGetTag(const avatar::avatarInst_s* avatar);

// Its three reaction emitter references (guest +0xC14, emitter slots 3 to 5), 0 for none.
uint32_t* entityAvatarPinataCompetitorGetReactionEmitters(avatar::avatarInst_s* avatar);

// Its lap marker (guest +0x1500) hidden, its hide count one up while not above 0; nothing without a marker.
void entityAvatarPinataCompetitorHideLapMarker(avatar::avatarInst_s* avatar);

// Its colour variant (guest +0xBC4, -1 for none), its accessories (+0xBC8) and its variant's six textures (+0x1508), which
// the competition lobby sets from a slot's avatar data.
int32_t* entityAvatarPinataCompetitorGetVariant(avatar::avatarInst_s* avatar);
pinataactor::pinataactorAccessories_s* entityAvatarPinataCompetitorGetAccessories(avatar::avatarInst_s* avatar);
struct entityBodyPinataAnimalDragonTexture_s;
entityBodyPinataAnimalDragonTexture_s* entityAvatarPinataCompetitorGetTextures(avatar::avatarInst_s* avatar);

// The role its parameters give it (guest +0x1EC: 0 a racer, 1 watching its rival, 2 cheering).
void entityAvatarPinataCompetitorParamsSetRole(obj::objParams_s* params, uint32_t role);

// What a competitor's lobby slot gives its parameters (supportPinataCompetitionFillParams): its mode (guest +0x1CC, the
// slot's avatar type), stats tag (+0x1C8), pad (+0x1D0), lobby user (+0x1E4) and lobby slot (+0x1E8).
void entityAvatarPinataCompetitorParamsSetLobbySlot(obj::objParams_s* params, uint32_t mode, int32_t tag, uint32_t pad, uint8_t user, uint32_t slot);

}  // namespace detip::native::entity
