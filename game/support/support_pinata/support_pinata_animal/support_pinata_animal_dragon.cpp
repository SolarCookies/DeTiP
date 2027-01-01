// support_pinata_animal_dragon, native: the dragon's nine model switches in five groups (set, randomised, copied and
// packed for the other box), and, placed here by the link order, the dinosaur's colour textures: the face, body and
// tail texture sets of each colour, loaded into and released from the body's texture units.

#include <bit>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_animal_support.h"
#include "game/support/support_pinata_animal_types.h"
#include "ml/ml_fpu.h"

namespace detip::native::support {

using namespace pinata_animal;

namespace {

constexpr int32_t kColourElite = 4;  // the colour that also wears the elite texture set

constexpr const char* kSwapHead = "swaphead";   // 0x8213D4B4
constexpr const char* kSwap = "swap";           // 0x8212E0FC
constexpr const char* kSwapTail = "swapTail";   // 0x8213D4C0
constexpr const char* kEliteFace = "aid_texture_pinata_actor_animal_zz3dinosaur_elite_face";  // 0x8213D260
constexpr const char* kEliteBody = "aid_texture_pinata_actor_animal_zz3dinosaur_elite_body";  // 0x8213D228
constexpr const char* kEliteTail = "aid_texture_pinata_actor_animal_zz3dinosaur_elite_tail";  // 0x8213D1F0
constexpr const char* kBlackHead = "black_head";  // 0x8213D490
constexpr const char* kBlackBody = "black_body";  // 0x8213D49C
constexpr const char* kBlackTail = "black_tail";  // 0x8213D4A8

// The texture name rewrite of the dinosaur's body texture: "dinosaur" replaced (8 characters) by the second or third
// body texture's name (13 characters).
constexpr const char* kDinosaur = "dinosaur";            // 0x8213D4CC
constexpr const char* kDinosaurBody2 = "dinosaurbody2";  // 0x8213D4D8
constexpr const char* kDinosaurBody3 = "dinosaurbody3";  // 0x8213D4E8
constexpr uint32_t kDinosaurLength = 8;
constexpr uint32_t kReplacementLength = 13;
constexpr uint32_t kNameBufferSize = 2048;  // the shared static buffer the name is rebuilt in

constexpr int32_t kDragonGroups = 6;  // groups 1 to 5
constexpr uint32_t kStatesPerSwitch = 3;

}  // namespace

// supportPinataAnimalDinosaurGetColourIndex(actor) (name proposed): the index of the colour whose face texture the
// body wears, 0 when it is none of them.
uint32_t supportPinataAnimalDinosaurGetColourIndex(avatar::avatarInst_s* actor) {
  const char* face = AnimalBody(actor)->textures[kDinosaurTextureFirst].textureAid;
  for (uint32_t i = 0; i < kDinosaurColourCount; ++i) {
    if (gl::glStringCompare(face, kDinosaurColours[i].face) == 0) {
      return i;
    }
  }
  return 0;
}
DETIP_NATIVE(sub_825594D0, supportPinataAnimalDinosaurGetColourIndex);

// meDinosaurLoadTexture(avatar, unit, swapName) (name proposed): an override of the model's swapName texture made and
// the unit's texture (named at its start) opened into it. Retail quirk: when the texture cannot be opened and the
// override is null, the original waits for the graphics thread and replaces and frees through the null override; a
// nonzero override is kept (only the unit is cleared).
void meDinosaurLoadTexture(avatar::avatarInst_s* avatar, entity::entityBodyPinataAnimalDragonTexture_s* unit, const char* swapName) {
  unit->texOverride = gl::glModelTexOverrideAlloc(avatar->_model.draw, swapName);
  void* asset = asset::assetManOpen(unit->textureAid);
  unit->data = asset;
  if (asset != nullptr) {
    gl::glModelTexOverrideReplaceTexture(unit->texOverride, asset, 0);
    return;
  }
  if (unit->texOverride == nullptr) {
    scene::sceneMainPinataStallUntilGraphicsThreadIdle(avatar->scene);
    gl::glModelTexOverride_s* override = unit->texOverride;
    gl::glModelTexOverrideReplaceTexture(override, nullptr, 0);
    gl::glMemFree(override);
    unit->texOverride = nullptr;
  }
  unit->data = nullptr;
}
DETIP_NATIVE(sub_82559548, meDinosaurLoadTexture);

// meDinosaurSetTextures(avatar, face, body, tail, eliteFace, eliteBody, eliteTail, colour) (name proposed): the face,
// body and tail textures of a colour named into their units and loaded; the elite colour also loads the elite set into
// the black parts. Nothing for an unknown colour.
void meDinosaurSetTextures(avatar::avatarInst_s* avatar, entity::entityBodyPinataAnimalDragonTexture_s* face, entity::entityBodyPinataAnimalDragonTexture_s* body, entity::entityBodyPinataAnimalDragonTexture_s* tail, entity::entityBodyPinataAnimalDragonTexture_s* eliteFace, entity::entityBodyPinataAnimalDragonTexture_s* eliteBody, entity::entityBodyPinataAnimalDragonTexture_s* eliteTail, uint32_t colour) {
  uint32_t i = 0;
  while (kDinosaurColours[i].colour != static_cast<int32_t>(colour)) {
    if (++i >= kDinosaurColourCount) {
      return;
    }
  }
  const supportPinataAnimalDinosaurColour_s& entry = kDinosaurColours[i];
  libcmt::strncpy_s(face->textureAid, entity::kAidTextSize, entry.face, entity::kAidTextSize - 1);
  libcmt::strncpy_s(body->textureAid, entity::kAidTextSize, entry.body, entity::kAidTextSize - 1);
  libcmt::strncpy_s(tail->textureAid, entity::kAidTextSize, entry.tail, entity::kAidTextSize - 1);
  meDinosaurLoadTexture(avatar, face, kSwapHead);
  meDinosaurLoadTexture(avatar, body, kSwap);
  meDinosaurLoadTexture(avatar, tail, kSwapTail);
  if (static_cast<int32_t>(colour) != kColourElite) {
    return;
  }
  libcmt::strncpy_s(eliteFace->textureAid, entity::kAidTextSize, kEliteFace, entity::kAidTextSize - 1);
  libcmt::strncpy_s(eliteBody->textureAid, entity::kAidTextSize, kEliteBody, entity::kAidTextSize - 1);
  libcmt::strncpy_s(eliteTail->textureAid, entity::kAidTextSize, kEliteTail, entity::kAidTextSize - 1);
  meDinosaurLoadTexture(avatar, eliteFace, kBlackHead);
  meDinosaurLoadTexture(avatar, eliteBody, kBlackBody);
  meDinosaurLoadTexture(avatar, eliteTail, kBlackTail);
}
DETIP_NATIVE(sub_825595E0, meDinosaurSetTextures);

// meDinosaurReleaseTexture(avatar, unit) (name proposed): the unit's override taken off and freed and its texture
// closed.
void meDinosaurReleaseTexture([[maybe_unused]] avatar::avatarInst_s* avatar, entity::entityBodyPinataAnimalDragonTexture_s* unit) {
  gl::glModelTexOverride_s* override = unit->texOverride;
  if (override != nullptr) {
    gl::glModelTexOverrideReplaceTexture(override, nullptr, 0);
    gl::glMemFree(override);
    unit->texOverride = nullptr;
  }
  void* asset = unit->data;
  if (asset != nullptr) {
    asset::assetManCloseUnitX(asset::meFindUnitByData(asset));
    unit->data = nullptr;
  }
}
DETIP_NATIVE(sub_82559760, meDinosaurReleaseTexture);

// supportPinataAnimalDinosaurReleaseTextures(avatar) (name proposed): the six texture units of the dinosaur's body
// released.
void supportPinataAnimalDinosaurReleaseTextures(avatar::avatarInst_s* avatar) {
  entity::entityBodyPinataAnimalInst_s* body = AnimalBody(avatar);
  for (uint32_t i = 0; i < kDinosaurTextureUnits; ++i) {
    meDinosaurReleaseTexture(avatar, &body->textures[kDinosaurTextureFirst + i]);
  }
}
DETIP_NATIVE(sub_825597C0, supportPinataAnimalDinosaurReleaseTextures);

// supportPinataAnimalDinosaurSetBodyTextureName(style, name) (name proposed): "dinosaur" in a texture name replaced by
// dinosaurbody2 or dinosaurbody3 when the player pinata's variant is 2 or 3 (the name is rebuilt in the shared static
// buffer and copied back, at most 127 characters); other variants leave it. The first argument is unused. Retail
// quirk: a name without "dinosaur" makes the original copy through address 0; natively that would stop the program.
void supportPinataAnimalDinosaurSetBodyTextureName([[maybe_unused]] uint32_t unused, char* name) {
  char* buffer = gl::glStringGetStaticBuffer();
  buffer[0] = 0;
  const uint32_t style = *player::playerGetPlayerPinataVariant();
  const char* rest = std::strstr(name, kDinosaur) + kDinosaurLength;
  libcmt::strncpy_s(buffer, kNameBufferSize, name, kNameBufferSize - 1);
  char* found = std::strstr(buffer, kDinosaur);
  const char* replacement = nullptr;
  if (style == 2) {
    replacement = kDinosaurBody2;
  } else if (style == 3) {
    replacement = kDinosaurBody3;
  } else {
    return;
  }
  libcmt::strncpy_s(found, kNameBufferSize, replacement, kNameBufferSize - 1);
  libcmt::strncpy_s(found + kReplacementLength, kNameBufferSize, rest, kNameBufferSize - 1);
  libcmt::strncpy_s(name, entity::kAidTextSize, buffer, entity::kAidTextSize - 1);
}
DETIP_NATIVE(sub_82559838, supportPinataAnimalDinosaurSetBodyTextureName);

// supportPinataAnimalDragonSetupSwitches(avatar, group, count): the switches of a group set from a running count: each
// switch takes min(count, 3) states' worth (1 to 3 through avatarModelSetSwitchState, else cleared in the model) and
// the count drops by 3 for the next one.
void supportPinataAnimalDragonSetupSwitches(avatar::avatarInst_s* avatar, uint32_t group, uint32_t count) {
  int32_t left = static_cast<int32_t>(count);
  for (const supportPinataAnimalSwitch_s& entry : kDragonSwitches) {
    if (entry.group != static_cast<int32_t>(group)) {
      continue;
    }
    const uint32_t id = entry.id;
    if (left > 0 && left <= static_cast<int32_t>(kStatesPerSwitch)) {
      avatar::avatarModelSetSwitchState(avatar, id, static_cast<uint32_t>(left) & 0xFFu);
    } else {
      model::modelInst_s* model = avatar->_model.draw;
      if (model != nullptr) {
        SwitchSet(model, id, 0);
      }
    }
    left -= static_cast<int32_t>(kStatesPerSwitch);
  }
}
DETIP_NATIVE(sub_82559908, supportPinataAnimalDragonSetupSwitches);

// supportPinataAnimalDragonRandomiseSwitches(avatar) (name proposed): each of the five switch groups set to a random
// count from 0 to the group's total number of states.
void supportPinataAnimalDragonRandomiseSwitches(avatar::avatarInst_s* avatar) {
  for (int32_t group = 1; group < kDragonGroups; ++group) {
    uint32_t states = 0;
    for (const supportPinataAnimalSwitch_s& entry : kDragonSwitches) {
      if (entry.group == group) {
        states = (entry.states + (states & 0xFFu)) & 0xFFu;
      }
    }
    const uint32_t seed = NextRandomSeed();
    const float choices = static_cast<float>(static_cast<int32_t>((states & 0xFFu) + 1));
    const float unit = std::bit_cast<float>((seed & ml::rnd::kMantissa) | ml::rnd::kOneExponent) - 1.0f;
    const float scaled = choices * unit;
    const int32_t count = ml::ConvertToInt32TowardZero(scaled);
    supportPinataAnimalDragonSetupSwitches(avatar, static_cast<uint32_t>(group), static_cast<uint32_t>(count) & 0xFFu);
  }
}
DETIP_NATIVE(sub_825599D0, supportPinataAnimalDragonRandomiseSwitches);

// supportPinataAnimalDragonSetSwitches(avatar, group1, group2, group3, group4, group5) (name proposed): the five switch
// groups set from their counts.
void supportPinataAnimalDragonSetSwitches(avatar::avatarInst_s* avatar, uint32_t group1, uint32_t group2, uint32_t group3, uint32_t group4, uint32_t group5) {
  supportPinataAnimalDragonSetupSwitches(avatar, 1, group1);
  supportPinataAnimalDragonSetupSwitches(avatar, 2, group2);
  supportPinataAnimalDragonSetupSwitches(avatar, 3, group3);
  supportPinataAnimalDragonSetupSwitches(avatar, 4, group4);
  supportPinataAnimalDragonSetupSwitches(avatar, 5, group5);
}
DETIP_NATIVE(sub_82559AD8, supportPinataAnimalDragonSetSwitches);

// supportPinataAnimalDragonCopySwitches(to, from): the nine switch states copied from one dragon's model to another's
// (0 from an animal without a model).
void supportPinataAnimalDragonCopySwitches(avatar::avatarInst_s* to, avatar::avatarInst_s* from) {
  for (const supportPinataAnimalSwitch_s& entry : kDragonSwitches) {
    model::modelInst_s* source = from->_model.draw;
    const uint32_t value = source != nullptr ? SwitchGet(source, entry.id) : 0u;
    model::modelInst_s* target = to->_model.draw;
    if (target != nullptr) {
      SwitchSet(target, entry.id, value);
    }
  }
}
DETIP_NATIVE(sub_82559B50, supportPinataAnimalDragonCopySwitches);

// supportPinataAnimalDragonPackSwitches(buffer, actor, bit) (name proposed): the nine switch states packed into a send
// buffer at *bit, which moves past them.
void supportPinataAnimalDragonPackSwitches(uint8_t* buffer, avatar::avatarInst_s* actor, uint32_t* bit) {
  for (const supportPinataAnimalSwitch_s& entry : kDragonSwitches) {
    model::modelInst_s* model = actor->_model.draw;
    const uint32_t value = (model != nullptr ? SwitchGet(model, entry.id) : 0u) & 0xFFu;
    live::netPackInst_s* pack = net::netPackGetPinataSwitchPack();
    net::netPackInstCompressTo(pack, buffer, &value, 0, *bit);
    *bit += net::netPackInstGetBits(pack);
  }
}
DETIP_NATIVE(sub_82559C30, supportPinataAnimalDragonPackSwitches);

}  // namespace detip::native::support
