// support_pinata_animal_anger, native: whether an animal can be made angry, and the dinosaur's look: its three colour
// switches and its colour (the texture set its face, body and tail wear), kept in the player's stats the first time
// they are chosen and sent to the other box.

#include <cstdint>

#include "core/native.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_animal_support.h"
#include "game/support/support_pinata_animal_types.h"

namespace detip::native::support {

using namespace pinata_animal;

namespace {

// The pinata body flags the anger test reads: the animal can be angered (+1063) and can fight (+1139).
constexpr uint32_t kFlagAngerable = 1063 - 1040;
constexpr uint32_t kFlagCanFight = 1139 - 1040;

// The player stats the dinosaur's first look is kept in.
constexpr uint32_t kStatSwitch0 = 9235;
constexpr uint32_t kStatSwitch1 = 9236;
constexpr uint32_t kStatSwitch2 = 9237;
constexpr uint32_t kStatColour = 9238;

// The dinosaur's textures set for a colour on the body's six texture units (face, body, tail and the elite face, body
// and tail after the dragon's unit).
void SetDinosaurTextures(avatar::avatarInst_s* actor, entity::entityBodyPinataAnimalInst_s* body, uint32_t colour) {
  entity::entityBodyPinataAnimalDragonTexture_s* units = &body->textures[kDinosaurTextureFirst];
  meDinosaurSetTextures(actor, &units[0], &units[1], &units[2], &units[3], &units[4], &units[5], colour);
}

// The player stat has never been set for the current player.
bool StatUnset(uint32_t stat) {
  return supportPinataMsg_Send_QueryPlayerStatForPlayer(stat, player::playerInstGetCurrentPlayer()) == 0;
}

}  // namespace

// supportPinataAnimalAngerIndirectIsEligable(source, actor, reason, anger): nonzero when a resting animal that can be
// angered and can fight would get angry from something it saw; anger receives half of how angry it would get.
int32_t supportPinataAnimalAngerIndirectIsEligable([[maybe_unused]] avatar::avatarInst_s* source, avatar::avatarInst_s* actor, [[maybe_unused]] uint32_t reason, float* anger) {
  if (TagClassOf(actor) != 0) {
    return 0;
  }
  actor::actorBodyInst_s* body = Body(actor);
  if (BodyFlag(body, kFlagAngerable) == 0 || BodyFlag(body, kFlagCanFight) == 0) {
    return 0;
  }
  float angry = 0.0f;
  supportPinataMsg_Send_GetAngry(actor, &angry);
  *anger = angry * 0.5f;
  return 1;
}
DETIP_NATIVE(sub_82558F90, supportPinataAnimalAngerIndirectIsEligable);

// supportPinataAnimalDinosaurSetSwitches(actor, switch0, switch1, switch2) (name proposed): the dinosaur's three colour
// switches (10, 11 and 12) set in its model, written straight into the switch bytes. The first time, the player's
// stats keep them. Each value is shifted in whole, so stray high bits land in the next switch, as in the original.
void supportPinataAnimalDinosaurSetSwitches(avatar::avatarInst_s* actor, uint32_t switch0, uint32_t switch1, uint32_t switch2) {
  if (StatUnset(kStatSwitch0)) {
    supportPinataMsg_Send_CheekilySetPlayerStat(kStatSwitch0, switch0 & 0xFFu);
    supportPinataMsg_Send_CheekilySetPlayerStat(kStatSwitch1, switch1 & 0xFFu);
    supportPinataMsg_Send_CheekilySetPlayerStat(kStatSwitch2, switch2 & 0xFFu);
  }
  model::modelInst_s* model = actor->_model.draw;
  if (model != nullptr) {
    uint8_t& states = gl::glModelGetSwitchStates(model)[2];
    states = static_cast<uint8_t>((static_cast<uint32_t>(states) & 0xFFFFFFCFu) | ((switch0 << 4) & 0xFF0u));
  }
  model::modelInst_s* second = actor->_model.draw;
  if (second != nullptr) {
    uint8_t& states = gl::glModelGetSwitchStates(second)[2];
    states = static_cast<uint8_t>((static_cast<uint32_t>(states) & ~0x3FC0u) | ((switch1 << 6) & 0x3FC0u));
  }
  model::modelInst_s* third = actor->_model.draw;
  if (third != nullptr) {
    uint8_t& states = gl::glModelGetSwitchStates(third)[3];
    states = static_cast<uint8_t>((static_cast<uint32_t>(states) & 0xFFFFFFFCu) | (switch2 & 0xFFu));
  }
}
DETIP_NATIVE(sub_82559028, supportPinataAnimalDinosaurSetSwitches);

// supportPinataAnimalDinosaurCopySwitches(to, from) (name proposed): the three colour switches copied from one
// dinosaur's model to another's (0 from an animal without a model).
void supportPinataAnimalDinosaurCopySwitches(avatar::avatarInst_s* to, avatar::avatarInst_s* from) {
  for (const supportPinataAnimalSwitch_s& entry : kDinosaurSwitches) {
    const uint32_t id = entry.id;
    model::modelInst_s* source = from->_model.draw;
    const uint32_t value = source != nullptr ? SwitchGet(source, id) : 0u;
    model::modelInst_s* target = to->_model.draw;
    if (target != nullptr) {
      SwitchSet(target, id, value);
    }
  }
}
DETIP_NATIVE(sub_82559118, supportPinataAnimalDinosaurCopySwitches);

// supportPinataAnimalDinosaurPackSwitches(buffer, actor, bit) (name proposed): the three colour switch states packed
// into a send buffer at *bit, which moves past them.
void supportPinataAnimalDinosaurPackSwitches(uint8_t* buffer, avatar::avatarInst_s* actor, uint32_t* bit) {
  for (const supportPinataAnimalSwitch_s& entry : kDinosaurSwitches) {
    model::modelInst_s* model = actor->_model.draw;
    const uint32_t value = (model != nullptr ? SwitchGet(model, entry.id) : 0u) & 0xFFu;
    live::netPackInst_s* pack = net::netPackGetPinataSwitchPack();
    net::netPackInstCompressTo(pack, buffer, &value, 0, *bit);
    *bit += net::netPackInstGetBits(pack);
  }
}
DETIP_NATIVE(sub_825591F8, supportPinataAnimalDinosaurPackSwitches);

// supportPinataAnimalDinosaurApplySwitches(actor, values) (name proposed): the three colour switches set from a
// received word array (the low byte of each).
void supportPinataAnimalDinosaurApplySwitches(avatar::avatarInst_s* actor, const uint32_t* values) {
  for (uint32_t i = 0; i < kDinosaurSwitchCount; ++i) {
    model::modelInst_s* model = actor->_model.draw;
    const uint32_t value = values[i] & 0xFFu;
    const uint32_t id = kDinosaurSwitches[i].id;
    if (model != nullptr) {
      SwitchSet(model, id, value);
    }
  }
}
DETIP_NATIVE(sub_825592B8, supportPinataAnimalDinosaurApplySwitches);

// supportPinataAnimalDinosaurSetColour(actor, body, colour) (name proposed): the dinosaur's colour set by its id; the
// first time on the hosting side, the player's stats keep the colour's index.
void supportPinataAnimalDinosaurSetColour(avatar::avatarInst_s* actor, entity::entityBodyPinataAnimalInst_s* body, uint32_t colour) {
  if (!IsClient() && StatUnset(kStatColour)) {
    for (uint32_t i = 0; i < kDinosaurColourCount; ++i) {
      if (kDinosaurColours[i].colour == static_cast<int32_t>(colour)) {
        supportPinataMsg_Send_CheekilySetPlayerStat(kStatColour, i);
        break;
      }
    }
  }
  SetDinosaurTextures(actor, body, colour);
}
DETIP_NATIVE(sub_82559350, supportPinataAnimalDinosaurSetColour);

// supportPinataAnimalDinosaurSetColourIndex(actor, index) (name proposed): the dinosaur's colour set by its index in
// the colour table; the first time on the hosting side, the player's stats keep it. The index is not checked, as in the
// original.
void supportPinataAnimalDinosaurSetColourIndex(avatar::avatarInst_s* actor, uint32_t index) {
  entity::entityBodyPinataAnimalInst_s* body = AnimalBody(actor);
  if (!IsClient() && StatUnset(kStatColour)) {
    supportPinataMsg_Send_CheekilySetPlayerStat(kStatColour, index);
  }
  SetDinosaurTextures(actor, body, static_cast<uint32_t>(kDinosaurColours[index].colour));
}
DETIP_NATIVE(sub_82559420, supportPinataAnimalDinosaurSetColourIndex);

// supportPinataAnimalAngerIndirectReaction(actor, anger): the animal made angry by the amount, as when something it
// saw happen angers it (a tail call to supportPinataMsg_Send_SetAngry, whose result it passes on).
uint32_t supportPinataAnimalAngerIndirectReaction(avatar::avatarInst_s* actor, float anger) {
  return supportPinataMsg_Send_SetAngry(actor, anger);
}
DETIP_NATIVE(sub_82559020, supportPinataAnimalAngerIndirectReaction);

}  // namespace detip::native::support
