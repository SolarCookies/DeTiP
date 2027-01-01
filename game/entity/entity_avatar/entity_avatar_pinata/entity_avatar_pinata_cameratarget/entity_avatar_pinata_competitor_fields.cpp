// entity_avatar_pinata_competitor_fields, native only: see the header.

#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_cameratarget/entity_avatar_pinata_competitor_fields.h"

#include "game/avatar/avatar.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_cameratarget/entity_avatar_pinata_cameratarget_types.h"

namespace detip::native::entity {

void entityAvatarPinataCompetitorSetState(avatar::avatarInst_s* avatar, int32_t state) {
  CompetitorOf(avatar)->state = state;
}

int32_t entityAvatarPinataCompetitorGetTag(const avatar::avatarInst_s* avatar) {
  return CompetitorOf(avatar)->tag;
}

uint32_t* entityAvatarPinataCompetitorGetReactionEmitters(avatar::avatarInst_s* avatar) {
  return &CompetitorOf(avatar)->emitterRefs[kCompetitorReactionEmitter];
}

void entityAvatarPinataCompetitorHideLapMarker(avatar::avatarInst_s* avatar) {
  avatar::avatarInst_s* const marker = CompetitorOf(avatar)->race.lapMarker;
  if (marker != nullptr && !(marker->_draw.hide > 0)) {
    ++marker->_draw.hide;
  }
}

int32_t* entityAvatarPinataCompetitorGetVariant(avatar::avatarInst_s* avatar) {
  return &CompetitorOf(avatar)->variant;
}

pinataactor::pinataactorAccessories_s* entityAvatarPinataCompetitorGetAccessories(avatar::avatarInst_s* avatar) {
  return &CompetitorOf(avatar)->accessories;
}

entityBodyPinataAnimalDragonTexture_s* entityAvatarPinataCompetitorGetTextures(avatar::avatarInst_s* avatar) {
  return CompetitorOf(avatar)->textures;
}

void entityAvatarPinataCompetitorParamsSetRole(obj::objParams_s* params, uint32_t role) {
  CompetitorParamsOf(params)->race.role = role;
}

void entityAvatarPinataCompetitorParamsSetLobbySlot(obj::objParams_s* params, uint32_t mode, int32_t tag, uint32_t pad, uint8_t user, uint32_t slot) {
  scenecontrol::competitionRace2RacerParams_s& race = CompetitorParamsOf(params)->race;
  race.mode = mode;
  race.tag = tag;
  race.padIndex = pad;
  race.user = user;
  race.slot = slot;
}

}  // namespace detip::native::entity
