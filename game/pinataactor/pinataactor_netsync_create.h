#pragma once

// pinataactor_netsync_create, native: what the pinata actor's create executes (the digital object versions 1 and 2
// and the net sync one) share: the scene they spawn in, the garden clock, the tests of a pest and of a garden helper,
// and the feelings and slots the messages carry.

#include <bit>
#include <cstdint>
#include <cstring>

#include "game/obj/obj.h"
#include "game/pinataactor/pinataactor_accessory_pending.h"
#include "game/pinataactor/pinataactor_accessory_types.h"
#include "game/pinataactor/pinataactor_support.h"
#include "game/stats/stats.h"
#include "game/tags/tags.h"
#include "ml/ml_fpu.h"

namespace detip::native::pinataactor::netsynccreate {

// A feeling's value: off, or held for ever.
inline constexpr float kFeelingOff = 0.0f;                                   // 0x8215C724
inline constexpr float kFeelingForever = std::bit_cast<float>(0xBF800000u);  // 0x820F5ABC, -1

// Feeling 14, and its flag byte in the pinata body's flags (the feelings table at 0x82BD4B08 gives each feeling's byte
// from body +1040: 146 for feeling 14).
inline constexpr uint32_t kFeeling14 = 14;
inline constexpr uint32_t kFeelingFlag14 = 146;

// The pinata body's flag byte the update message carries (+1181).
inline constexpr uint32_t kFlagNetSync141 = 141;

// The accessory tag sent for an empty slot.
inline constexpr int32_t kNoAccessory = 1903;

// The bytes of the dragon's override texture name in the body.
inline constexpr uint32_t kDragonTextureNameSize = 128;

// The garden of a scene (through its pinata workspace). Retail quirk: no null test on the scene.
inline garden::gardenMain_s* GardenOfScene(app::appScene_s* scene) {
  return scene::scenePinataGetGardenMain(app::appSceneGetPinata(scene));
}

// The actor of an entity body: an entity pinata body starts with the actor body, whose actor is at +104.
inline avatar::avatarInst_s* BodyActor(entity::entityBodyPinataInst_s* body) {
  return reinterpret_cast<actor::actorBodyInst_s*>(body)->actor;
}

// The networked word the feelings' set is given where the original passes the scene: its address, nonzero for a
// scene.
inline uint32_t Networked(const app::appScene_s* scene) {
  return scene != nullptr ? 1u : 0u;
}

// A word read back as a float: the unsigned word through a 64 bit integer and double.
inline float FloatFromWord(uint32_t word) {
  return static_cast<float>(word);
}

// Tags 390 to 393 and 403, the garden helpers.
inline bool IsHelperTag(int32_t tag) {
  return (tag >= 390 && tag <= 393) || tag == 403;
}

// A tag the classifier gives 0 whose shortest name contains "pest" (0x82131BEC).
inline bool IsPestTag(int32_t tag) {
  if (support::supportPinataTagClassify(tag) != 0) {
    return false;
  }
  return tags::IsSour(tag);
}

// The create params' tag (+60 or +44) is a pinata whose totem pole head in the garden is missing or not turned on. The
// stats unit opened for the tag is not closed, as in the original.
inline uint32_t IsPest(int32_t tag) {
  if (tag == 0) {
    return 0;
  }
  garden::gardenMain_s* garden = garden::gardenMainGetGarden();
  if (garden == nullptr) {
    return 0;
  }
  stats::statsManagerUnit_s* unit = stats::meLoadStats(tag);
  if (unit == nullptr) {
    return 0;
  }
  avatar::avatarInst_s* head = garden::gardenTotemPoleGetHeadFromTag(garden, stats::statsCommonGetTotemPoleTag(unit->common));
  if (head == nullptr) {
    return 1;
  }
  return support::supportPinataMsg_Send_GetTurnedOn(head) != 0 ? 0u : 1u;
}

// What the create executes set the same way.
inline constexpr float kDefaultBodyFloat = 10.0f;   // 0x8210A9F4
inline constexpr float kFloatIconPulseSpeed = -2.3f;  // 0x821611C4
inline constexpr float kJuiceWeight = 0.4f;         // 0x820C9F6C
inline constexpr uint32_t kMsgSetJuiceValue = 457;
inline constexpr uint32_t kMsgReadyToProduce = 567;
inline constexpr int32_t kTagDragon = 32;
inline constexpr int32_t kTagDinosaur = 29;
inline constexpr int32_t kTagHelper = 21;
inline constexpr int32_t kTagWithAbility19 = 387;
inline constexpr int32_t kOwnerHeldA = 11;  // the juice owners that weigh 0.4 unless their avatar's state weighs 1
inline constexpr int32_t kOwnerHeldC = 13;
inline constexpr int32_t kStateRemote = 46;
inline constexpr int32_t kStringVerifyAtOnce = 2;
inline constexpr uint32_t kStringVerifyFlags = 10;
inline constexpr uint32_t kStringVerifyPending = 4;

// i32 per actor state (0x820D36F0): 1 when the actor's colour keeps its full weight. States 0 to 44 have entries; state
// 45 reads the word after the table, as the original does (state 46 is tested first).
inline constexpr int32_t kStateWeightTable[] = {
    1, 1, 1, 2, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3,
    3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 0x12040006,
};

// The dragon's override textures by index (0x82BA65C0, an id and a name each; the names only are read).
inline constexpr const char* kDragonTextureNames[] = {
    "aid_texture_pinata_actor_animal_dragon_dirt",  "aid_texture_pinata_actor_animal_dragon_gold",  "aid_texture_pinata_actor_animal_dragon_grass", "aid_texture_pinata_actor_animal_dragon_grass",
    "aid_texture_pinata_actor_animal_dragon_grass", "aid_texture_pinata_actor_animal_dragon_water", "aid_texture_pinata_actor_animal_dragon_water", "aid_texture_pinata_actor_animal_dragon_water",
    "aid_texture_pinata_actor_animal_dragon_water", "aid_texture_pinata_actor_animal_dragon_sand",  "aid_texture_pinata_actor_animal_dragon_snow",
};

// The message 457: the juice's value set (its value at +4, three cleared words after it, and one more at +16).
struct SetJuiceValueMsg {
  obj::objMsg_s msg;
  float value;
  uint32_t unknown_08;
  uint32_t unknown_0C;
  uint32_t unknown_10;
};

inline void SendSetJuiceValue(avatar::avatarInst_s* actor, float value) {
  SetJuiceValueMsg msg;
  obj::objMsgInit(&msg.msg, kMsgSetJuiceValue);
  msg.unknown_08 = 0;
  msg.unknown_10 = 0;
  msg.value = value;
  msg.unknown_0C = 0;
  actor::SendMsg(actor, &msg.msg);
}

// Each feeling of the first twelve whose value is above 0 or -1 (held forever) set on the body.
inline void SetFeelings(entity::entityBodyPinataInst_s* body, const float* feelings, app::appScene_s* scene) {
  entity::entityBodyPinataAnimalInst_s* animal = reinterpret_cast<entity::entityBodyPinataAnimalInst_s*>(body);
  for (uint32_t feeling = 0; feeling < kDOV1Feelings; ++feeling) {
    const float value = feelings[feeling];
    if (value > kFeelingOff || value == kFeelingForever) {
      entity::entityBodyPinataAnimalFeelingsSet(animal, entity::entityBodyGetFeelings(animal), feeling, value, scene);
    }
  }
}

// The body's reconstruct word and float as the message carried them (the float 10 when it is not above 0); a word not
// above 0 explodes the pinata and builds it again.
inline void SetReconstruct(entity::entityBodyPinataInst_s* body, int32_t word, float value) {
  avatar::avatarInst_s* bodyActor = BodyActor(body);
  *entity::entityBodyGetReconstructWord(body) = word;
  *entity::entityBodyGetReconstructFloat(body) = value >= 0.0f ? value : kDefaultBodyFloat;
  if (!(word > 0)) {
    support::supportPinataActorExplodeAndReconstruct(bodyActor);
  }
}

// The label the other box's owner gave, put on with its texture override.
inline void SetOriginalOwnersLabel(avatar::avatarInst_s* actor, const uint8_t* label) {
  support::supportPinataLabelSetOriginalOwnersLabel(actor, reinterpret_cast<const support::supportPinataLabelRawData_s*>(label));
  avatar::avatarInstGetJuice(actor)->labelIsPlayerLabel = 0;
  db::dbTexture_s* texture = support::supportPinataLabelGetCurrentTexture(actor);
  if (texture != nullptr) {
    pinatajuice::pinatajuiceInst_s* labelJuice = avatar::avatarInstGetJuice(actor);
    support::supportPinataLabelClearTextureOverrides(labelJuice);
    labelJuice->labelTexOverride = support::supportPinataLabelCreateTextureOverride(actor, texture);
  }
}

// Whether this box sends the interaction possible message: no session, an idle one, or one it hosts.
inline bool SessionLetsSend() {
  const live::liveSessionInst_s* session = live::liveSessionsGetByKey(0u);
  return session == nullptr || live::liveSessionInstGetState(session) == 0 || live::liveSessionInstGetIsHost(session) != 0;
}

// The juice's owner set, and (when this box may) the interaction possible message sent.
inline void SetInteractionPossible(pinatajuice::pinatajuiceInst_s* juice, uint32_t possible) {
  juice->interactionPossible = possible;
  if (SessionLetsSend()) {
    pinatajuice::pinatajuiceNetSyncSendInteractionPossible(juice->avatar, possible, juice->floaticons.pulseActive);
  }
}

// The garden clock of the active scene; without one the original reads it from low guest memory, which is zero.
inline float ActiveGardenClock() {
  garden::gardenMain_s* garden = nullptr;
  app::appScene_s* active = ActiveScene();
  if (active != nullptr) {
    garden = GardenOfScene(active);
  }
  return garden != nullptr ? garden::gardenMainGetPlayedSeconds(garden) : 0.0f;
}

// The dragon's override texture or the dinosaur's colour and switches, as the message carried them.
inline void ApplyAnimalSwitches(avatar::avatarInst_s* actor, entity::entityBodyPinataInst_s* body, int32_t kind, const uint32_t* dragon, const uint32_t* dinosaur) {
  if (kind == kTagDragon) {
    entity::entityBodyPinataAnimalSetNetSyncSwitches(actor, dragon);
    entity::entityBodyPinataAnimalDragonTexture_s* texture = &entity::EntityAnimalBodyOf(&body->pinataBody.actorBody)->textures[entity::kAnimalTextureDragon];
    libcmt::strncpy_s(texture->textureAid, kDragonTextureNameSize, kDragonTextureNames[dragon[kDragonSwitches - 1]], kDragonTextureNameSize - 1);
    entity::entityBodyPinataAnimalDragonApplyOverrideTextures(actor, texture);
  } else if (kind == kTagDinosaur) {
    support::supportPinataAnimalDinosaurApplySwitches(actor, dinosaur);
    support::supportPinataAnimalDinosaurSetColourIndex(actor, dinosaur[kDinosaurSwitches - 1]);
  }
}

}  // namespace detip::native::pinataactor::netsynccreate
