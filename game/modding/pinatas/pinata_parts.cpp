#include "game/modding/pinatas/pinata_parts.h"

#include <cstdint>

#include "game/avatar/avatar.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_animal.h"
#include "game/entity/entity_body_types.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_animal_support.h"
#include "game/support/support_pinata_animal_types.h"

namespace detip::native::modding::pinatas {

namespace {

constexpr int32_t kTagChoclodocus = 29;
constexpr int32_t kTagDragonache = 32;

constexpr uint32_t kFirstKind = 1;        // the part and the colour the game gives an egg whose bones say nothing (DefaultDinoEgg)
constexpr uint32_t kJournalSurface = 16;  // the skin the journal shows a Dragonache in (JournalAvatarViewer___MeApplyUnlockedAppearance)

// A part of kind 0 is not drawn at all, so each is looked at by itself. Without a colour the model's own pictures are black.
void CompleteChoclodocus(avatar::avatarInst_s* pinata) {
  for (const support::supportPinataAnimalSwitch_s& part : support::kDinosaurSwitches) {
    if (avatar::avatarModelGetSwitchState(pinata, part.id) == 0) {
      avatar::avatarModelSetSwitchState(pinata, part.id, kFirstKind);
    }
  }
  entity::entityBodyPinataAnimalDragonTexture_s* const pictures = &support::pinata_animal::AnimalBody(pinata)->textures[support::kDinosaurTextureFirst];
  if (pictures[0].textureAid[0] == '\0') {
    support::meDinosaurSetTextures(pinata, &pictures[0], &pictures[1], &pictures[2], &pictures[3], &pictures[4], &pictures[5], kFirstKind);
  }
}

// No part at all is one of the looks a hatched one can have, so its skin tells whether it was given its look: that is always set.
void CompleteDragonache(avatar::avatarInst_s* pinata) {
  if (support::pinata_animal::AnimalBody(pinata)->textures[entity::kAnimalTextureDragon].textureAid[0] != '\0') {
    return;
  }
  support::supportPinataAnimalDragonRandomiseSwitches(pinata);
  entity::entityBodyPinataAnimalDragonSetupTextures(pinata, kJournalSurface);
}

}  // namespace

void GiveMissingParts(avatar::avatarInst_s* pinata) {
  if (pinata == nullptr) {
    return;
  }
  if (pinata->_pinata.tag == kTagChoclodocus) {
    CompleteChoclodocus(pinata);
  } else if (pinata->_pinata.tag == kTagDragonache) {
    CompleteDragonache(pinata);
  }
}

}  // namespace detip::native::modding::pinatas
