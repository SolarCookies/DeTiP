#pragma once

// anim events, native: the records of an anim events asset (aid_animevents_<name>), the events an animation's event
// table places on its cycle. Built by the animevents loader (assets/loaders/animevents.cpp) from
// content/animevents/<name>.json, written by the installer's animevents converter (docs/native_install.md 10.4).
//
// The data assetManOpen gives for the asset is its first event: one block of animEvent_s records in the asset's order,
// the end event (eventId 0, animEvent_Null) last. Every holder of an event table keeps it as it did, a pointer to the
// first event's common part, and the next event is the next record (animEventNext); nothing steps by the event type
// table's sizes any more. A reader of an event's data casts the common part to its type's structure.
//
// Every name is the beta PDB's. On the console an event is the beta's animEventUnit_s head (the common part and its
// extra word, which pointed at the extra data in the beta and is 0 in every retail event), then its type's data, the
// beta's animEventExtra_<type>_s with each name an aid or a hash, padded to 8 bytes: the sizes of the event type table
// (anim_event.cpp). The structures keep those offsets, so a module's view of an event reads the same members.
//
// Only the types the retail event tables hold have a structure: 59 types besides the end event, 29 of them with data,
// which these 19 structures hold. An event of any other type with data is refused by the converter and the loader; the
// head only types (size 16) need none.

#include <cstddef>
#include <cstdint>

#include "game/anim/anim_types.h"
#include "game/marker/marker_types.h"  // audio::audioCueHash_s

namespace detip::native::anim {

// The event type table (0x82BF61D0): each type's name, the flags it adds to its events and its events' size in bytes on
// the console (the records are all one size). The animevents loader finds a type by its name here.
inline constexpr animEventType_s kAnimEventTypeTable[kAnimEventTypes] = {
    {"animEvent_Null", 0x0, 0x10},  // 0
    {"animEvent_AtomicSection1", 0x1, 0x10},  // 1
    {"animEvent_AttackVolume1", 0x1, 0x18},  // 2
    {"animEvent_DebugPrint", 0x0, 0x50},  // 3
    {"animEvent_DisableVolume", 0x1, 0x18},  // 4
    {"animEvent_FadeOutStream", 0x0, 0x18},  // 5
    {"animEvent_FootDown", 0x0, 0x20},  // 6
    {"animEvent_Invulnerability", 0x1, 0x18},  // 7
    {"animEvent_LookAtDisable", 0x1, 0x18},  // 8
    {"animEvent_VelocityBoost", 0x0, 0x18},  // 9
    {"animEvent_VelocityBoostToYaw", 0x0, 0x18},  // 10
    {"animEvent_WeaponAttackVolume1", 0x1, 0x18},  // 11
    {"animEvent_FxNextGen_CreateEmitter", 0x0, 0xB8},  // 12
    {"animEvent_SetActorFlag", 0x1, 0x40},  // 13
    {"animEvent_BodyImpactFloor", 0x0, 0x10},  // 14
    {"animEvent_BodyImpactWall", 0x0, 0x10},  // 15
    {"animEvent_CreateAndAttachProjectile", 0x0, 0x18},  // 16
    {"animEvent_FxNextGen_CreateEmitterLocatorId", 0x0, 0xB8},  // 17
    {"animEvent_Breath", 0x0, 0x10},  // 18
    {"animEvent_InsertScare", 0x4, 0x10},  // 19
    {"animEvent_DeleteWeapon", 0x0, 0x18},  // 20
    {"animEvent_CreateAndAttachWeapon", 0x0, 0x18},  // 21
    {"animEvent_InsertCameraShake", 0x0, 0x30},  // 22
    {"animEvent_WeaponSwing", 0x0, 0x10},  // 23
    {"animEvent_InsertFright", 0x0, 0x18},  // 24
    {"animEvent_ActorLimbChange", 0x0, 0x18},  // 25
    {"animEvent_ActorProjectileThrow", 0x0, 0x18},  // 26
    {"animEvent_ActorWeaponPlace", 0x0, 0x10},  // 27
    {"animEvent_PlayCue_Impact", 0x0, 0x20},  // 28
    {"animEvent_PlayCue_Looping", 0x0, 0x20},  // 29
    {"animEvent_PlayCue_Vocal", 0x0, 0x20},  // 30
    {"animEvent_KillCue_Looping", 0x1, 0x18},  // 31
    {"animEvent_PlayCue_Vocal2", 0x0, 0x20},  // 32
    {"animEvent_PlayCue_FootStep", 0x0, 0x20},  // 33
    {"animEvent_PinataTime_SetFlag", 0x1, 0x18},  // 34
    {"animEvent_PinataTime_SetFlagDuration", 0x1, 0x20},  // 35
    {"animEvent_ExecAsset", 0x0, 0x18},  // 36
    {"animEvent_InsertMotionBlur", 0x4, 0x20},  // 37
    {"animEvent_FxNextGen_CreateEmitterVolumeMask", 0x0, 0xB8},  // 38
    {"animEvent_FxNextGen_CreateEmitterJointId", 0x0, 0xB8},  // 39
    {"animEvent_KickedUp", 0x0, 0x28},  // 40
    {"animEvent_InsertRumble", 0x0, 0x20},  // 41
    {"animEvent_InsertFxCustom", 0x0, 0x18},  // 42
    {"animEvent_TriggerWeaponCallout", 0x0, 0x50},  // 43
    {"animEvent_TriggerProjectileCallout", 0x0, 0x50},  // 44
    {"animEvent_CreateAndAttachProjectileToLocator", 0x0, 0x20},  // 45
    {"animEvent_DisableInput", 0x1, 0x18},  // 46
    {"animEvent_PlayCue_VocalIfNotActive", 0x0, 0x20},  // 47
    {"animEvent_PlayCue_MultiChannel", 0x0, 0x20},  // 48
    {"animEvent_SetSwitch", 0x1, 0x18},  // 49
    {"animEvent_Pinata_AvatarShake", 0x1, 0x18},  // 50
    {"animEvent_Pinata_Soil", 0x0, 0x18},  // 51
    {"animEvent_Pinata_SetTargetYOffset", 0x0, 0x18},  // 52
    {"animEvent_Pinata_SetSwitch", 0x0, 0x20},  // 53
    {"animEvent_Pinata_SetScale", 0x0, 0x18},  // 54
    {"animEvent_Pinata_TriggerProduce", 0x0, 0x10},  // 55
    {"animEvent_Pinata_Blink", 0x0, 0x18},  // 56
    {"animEvent_Pinata_Mood", 0x0, 0x18},  // 57
    {"animEvent_SetActorFlagNotFlushed", 0x0, 0x40},  // 58
    {"animEvent_PinataTime_SetResidencyCheck", 0x1, 0x10},  // 59
    {"animEvent_SetColourDisplacement", 0x4, 0x18},  // 60
    {"animEvent_CreateAndAttachPinataProjectile", 0x4, 0x10},  // 61
    {"animEvent_TriggerCallout", 0x0, 0x58},  // 62
    {"animEvent_PlayCue_Bif", 0x0, 0x18},  // 63
    {"animEvent_WalkLeap", 0x1, 0x10},  // 64
    {"animEvent_Pinata_Fly_Flap", 0x0, 0x10},  // 65
    {"animEvent_Pinata_ValueIncrease", 0x0, 0x18},  // 66
    {"animEvent_Pinata_ToggleGravity", 0x1, 0x18},  // 67
    {"animEvent_Pinata_CheckForSameSpecies", 0x0, 0x10},  // 68
    {"animEvent_Pinata_Eat", 0x0, 0x10},  // 69
    {"animEvent_Pinata_SwitchPlantForVeg", 0x0, 0x10},  // 70
    {"animEvent_Pinata_ConfiscateTool", 0x0, 0x10},  // 71
    {"animEvent_Pinata_Water", 0x0, 0x10},  // 72
    {"animEvent_Pinata_ClickFingers", 0x0, 0x10},  // 73
    {"animEvent_Pinata_LaunchSweet", 0x0, 0x228},  // 74
    {"animEvent_Pinata_OpenGate", 0x0, 0x10},  // 75
    {"animEvent_Pinata_CloseGate", 0x0, 0x10},  // 76
    {"animEvent_Pinata_DastardosKillAnimal", 0x0, 0x10},  // 77
    {"animEvent_Pinata_SetAlphaFade", 0x4, 0x20},  // 78
    {"animEvent_Pinata_Drink", 0x4, 0x10},  // 79
    {"animEvent_Pinata_Scare", 0x0, 0x10},  // 80
    {"animEvent_Pinata_WaterStart", 0x0, 0x10},  // 81
    {"animEvent_Pinata_WaterEnd", 0x0, 0x10},  // 82
    {"animEvent_Pinata_Talk", 0x0, 0x10},  // 83
    {"animEvent_Pinata_ProduceSeed", 0x4, 0x10},  // 84
    {"animEvent_Pinata_ThrowSeed", 0x4, 0x10},  // 85
    {"animEvent_Pinata_SpecialAbilityEffect", 0x0, 0x10},  // 86
    {"animEvent_Pinata_SpecialAbilityNotifyTarget", 0x0, 0x18},  // 87
    {"animEvent_PinataTime_RechargeSpecialAbility", 0x1, 0x10},  // 88
    {"animEvent_Pinata_RuffianVandalise", 0x0, 0x10},  // 89
    {"animEvent_FreezeJoint", 0x0, 0x18},  // 90
    {"animEvent_Pinata_ProfessorLookedAround", 0x0, 0x10},  // 91
    {"animEvent_Pinata_StartSuck", 0x0, 0x10},  // 92
    {"animEvent_Pinata_LatchGate", 0x0, 0x10},  // 93
    {"animEvent_Pinata_RotTarget", 0x0, 0x10},  // 94
    {"animEvent_Pinata_DryUpTarget", 0x0, 0x10},  // 95
    {"animEvent_Pinata_CoughUpSoilRaiseDS", 0x0, 0x10},  // 96
    {"animEvent_Pinata_RemoveSurface", 0x0, 0x10},  // 97
    {"animEvent_Pinata_ToyPodRequestResponse", 0x1, 0x10},  // 98
};

// animEventUnit_s: the head of every event.
struct animEventUnit_s {
  animEvent_Common_Structure_s common;  // cycle, cycleEnd, eventId, flags
  uint32_t extra;                       // 0 in every retail event
};

// ---- The extras the retail events hold (animEventExtra_<type>_s), and the structures of their events ----

// animEvent_DisableVolume (4): the volumes of a label and surface mask switched off while it runs.
struct animEventExtra_DisableVolume_s {
  int16_t label;
  uint32_t mask;  // SurfaceMask_e
};
struct animEvent_DisableVolume_Structure_s {
  animEventUnit_s unit;
  animEventExtra_DisableVolume_s extra;
};

// animEvent_FootDown (6): a foot touching the ground.
struct animEventExtra_FootDown_s {
  uint32_t leftRight;           // 1 for the right foot
  int32_t adjustForModelScale;
  int32_t which;
};
struct animEvent_FootDown_Structure_s {
  animEventUnit_s unit;
  animEventExtra_FootDown_s extra;
};

// animEvent_FxNextGen_CreateEmitter (12), _CreateEmitterLocatorId (17), _CreateEmitterVolumeMask (38) and
// _CreateEmitterJointId (39): an effect emitter made where the third member says, with its sound.
struct animEventExtra_FxNextGen_CreateEmitter_s {
  uint8_t emitterAid[8];        // assetId_s
  union {
    uint32_t volumeMask;        // 12 and 38
    uint16_t locatorId;         // 17
    int32_t jointId;            // 39
  };
  int32_t useEventDuration;     // the emitter lasts the event's span of the stream's cycle time
  int32_t adjustForModelScale;
  int32_t passOnAvatarRotation;
  float prob;
  int32_t channel;              // the sound's channel
  char cue[128];                // audioCueId_s: the sound's cue, played when not empty
  float scale;
};
struct animEvent_FxNextGen_CreateEmitter_Structure_s {
  animEventUnit_s unit;
  animEventExtra_FxNextGen_CreateEmitter_s extra;
};

// animEvent_InsertCameraShake (22).
struct animEventExtra_InsertCameraShake_s {
  int32_t dir;
  float power;
  float decay;
  int32_t setSource;            // the shake is local, at the avatar
  float radiusInner;
  float radiusOuter;
  int32_t adjustForModelScale;
};
struct animEvent_InsertCameraShake_Structure_s {
  animEventUnit_s unit;
  animEventExtra_InsertCameraShake_s extra;
};

// animEvent_PlayCue (the types _Impact 28, _Looping 29, _Vocal 30, _Vocal2 32, _FootStep 33, _VocalIfNotActive 47 and
// _MultiChannel 48): a sound on one of the avatar's channels.
struct animEventExtra_PlayCue_s {
  int32_t channel;
  audio::audioCueHash_s cue;
  float prob;
};
struct animEvent_PlayCue_Structure_s {
  animEventUnit_s unit;
  animEventExtra_PlayCue_s extra;
};

// animEvent_KillCue_Looping (31): the looping sound of a channel stopped.
struct animEvent_KillCue_Looping_Structure_s {
  animEventUnit_s unit;
  int32_t channel;
};

// animEvent_PinataTime_SetFlag (34) and _SetFlagDuration (35): a time controller's flag set at the start (and, for 35,
// set to setOut at the end).
struct animEventExtra_PinataTime_SetFlag_s {
  int32_t flagId;
  int32_t set;
};
struct animEvent_PinataTime_SetFlag_Structure_s {
  animEventUnit_s unit;
  animEventExtra_PinataTime_SetFlag_s extra;
};
struct animEventExtra_PinataTime_SetFlagDuration_s {
  int32_t flagId;
  int32_t set;
  int32_t setOut;
};
struct animEvent_PinataTime_SetFlagDuration_Structure_s {
  animEventUnit_s unit;
  animEventExtra_PinataTime_SetFlagDuration_s extra;
};

// animEvent_InsertRumble (41): a pad rumble.
struct animEventExtra_InsertRumble_s {
  uint8_t rumbleAid[8];  // assetId_s
  int32_t adjustForModelScale;
  int32_t privateFlag;   // played on the avatar's own pad only
};
struct animEvent_InsertRumble_Structure_s {
  animEventUnit_s unit;
  animEventExtra_InsertRumble_s extra;
};

// animEvent_SetSwitch (49): a model switch set.
struct animEventExtra_SetSwitch_s {
  int32_t switchId;
  int32_t state;
};
struct animEvent_SetSwitch_Structure_s {
  animEventUnit_s unit;
  animEventExtra_SetSwitch_s extra;
};

// animEvent_Pinata_Blink (56) and animEvent_Pinata_Mood (57): the eyes' blink loop, or their mood for a time.
struct animEventExtra_Pinata_Blink_s {
  int32_t type;
};
struct animEvent_Pinata_Blink_Structure_s {
  animEventUnit_s unit;
  animEventExtra_Pinata_Blink_s extra;
};
struct animEventExtra_Pinata_Mood_s {
  int32_t type;
  float timeOut;
};
struct animEvent_Pinata_Mood_Structure_s {
  animEventUnit_s unit;
  animEventExtra_Pinata_Mood_s extra;
};

// animEvent_SetColourDisplacement (60): a colour displacement blended from base to target.
struct animEventExtra_SetColourDisplacement_s {
  int32_t base;
  int32_t target;
};
struct animEvent_SetColourDisplacement_Structure_s {
  animEventUnit_s unit;
  animEventExtra_SetColourDisplacement_s extra;
};

// animEvent_TriggerCallout (62): a callout run by its id's name.
struct animEventExtra_TriggerCallout_s {
  char calloutId[64];
  int32_t passAvatarRotation;
};
struct animEvent_TriggerCallout_Structure_s {
  animEventUnit_s unit;
  animEventExtra_TriggerCallout_s extra;
};

// animEvent_Pinata_ValueIncrease (66).
struct animEventExtra_Pinata_ValueIncrease_s {
  float valueIncrease;
};
struct animEvent_Pinata_ValueIncrease_Structure_s {
  animEventUnit_s unit;
  animEventExtra_Pinata_ValueIncrease_s extra;
};

// animEvent_Pinata_ToggleGravity (67).
struct animEvent_Pinata_ToggleGravity_Structure_s {
  animEventUnit_s unit;
  int32_t enableGravity;
};

// animEvent_Pinata_LaunchSweet (74): sweets thrown from a model locator, each the first tag or, by the chance, the
// second.
struct animEvent_Pinata_LaunchSweet_Structure_s {
  animEventUnit_s unit;
  char sweetTag[256];      // supportPinataTagDb_s: the tag's name
  char secondaryTag[256];  // supportPinataTagDb_s
  float secondaryProbability;
  uint16_t locatorId;
  float launchSpeed;
  uint8_t numSweets;
  float launchSpread;
};

// animEvent_Pinata_SetAlphaFade (78): the alpha faded from baseAlpha to targetAlpha between two cycles.
struct animEventExtra_Pinata_SetAlphaFade_s {
  float fadeStart;
  float fadeEnd;
  float baseAlpha;
  float targetAlpha;
};
struct animEvent_Pinata_SetAlphaFade_Structure_s {
  animEventUnit_s unit;
  animEventExtra_Pinata_SetAlphaFade_s extra;
};

// animEvent_Pinata_SpecialAbilityNotifyTarget (87): the special ability's use told to its target.
struct animEvent_Pinata_SpecialAbilityNotifyTarget_Structure_s {
  animEventUnit_s unit;
  uint32_t msg;  // specialAbilityNotify_e: 1 start, 2 end
};

// animEvent_s: one event record: its head, and its type's structure (the member its eventId names). The records of an
// asset follow each other in one block.
struct animEvent_s {
  union {
    animEventUnit_s unit;
    animEvent_DisableVolume_Structure_s disableVolume;
    animEvent_FootDown_Structure_s footDown;
    animEvent_FxNextGen_CreateEmitter_Structure_s createEmitter;
    animEvent_InsertCameraShake_Structure_s insertCameraShake;
    animEvent_PlayCue_Structure_s playCue;
    animEvent_KillCue_Looping_Structure_s killCueLooping;
    animEvent_PinataTime_SetFlag_Structure_s setFlag;
    animEvent_PinataTime_SetFlagDuration_Structure_s setFlagDuration;
    animEvent_InsertRumble_Structure_s insertRumble;
    animEvent_SetSwitch_Structure_s setSwitch;
    animEvent_Pinata_Blink_Structure_s blink;
    animEvent_Pinata_Mood_Structure_s mood;
    animEvent_SetColourDisplacement_Structure_s setColourDisplacement;
    animEvent_TriggerCallout_Structure_s triggerCallout;
    animEvent_Pinata_ValueIncrease_Structure_s valueIncrease;
    animEvent_Pinata_ToggleGravity_Structure_s toggleGravity;
    animEvent_Pinata_LaunchSweet_Structure_s launchSweet;
    animEvent_Pinata_SetAlphaFade_Structure_s setAlphaFade;
    animEvent_Pinata_SpecialAbilityNotifyTarget_Structure_s specialAbilityNotifyTarget;
  };
};

// An event's type structure from its common part (the record it starts).
template <typename Structure>
const Structure* animEventAs(const animEvent_Common_Structure_s* event) {
  return reinterpret_cast<const Structure*>(event);
}

// The event after `event`: the next record of its block.
inline const animEvent_Common_Structure_s* animEventNext(const animEvent_Common_Structure_s* event) {
  return &(reinterpret_cast<const animEvent_s*>(event) + 1)->unit.common;
}

// The console's offsets of the members its readers read, and each structure within its type's size.
static_assert(offsetof(animEventUnit_s, extra) == 12 && sizeof(animEventUnit_s) == 16);
static_assert(offsetof(animEvent_FxNextGen_CreateEmitter_Structure_s, extra.cue) == 48 && offsetof(animEvent_FxNextGen_CreateEmitter_Structure_s, extra.scale) == 176 && sizeof(animEvent_FxNextGen_CreateEmitter_Structure_s) <= 0xB8);
static_assert(offsetof(animEvent_InsertCameraShake_Structure_s, extra.adjustForModelScale) == 40 && offsetof(animEvent_InsertRumble_Structure_s, extra.privateFlag) == 28);
static_assert(offsetof(animEvent_TriggerCallout_Structure_s, extra.passAvatarRotation) == 80 && sizeof(animEvent_TriggerCallout_Structure_s) <= 0x58);
static_assert(offsetof(animEvent_Pinata_LaunchSweet_Structure_s, secondaryProbability) == 528 && offsetof(animEvent_Pinata_LaunchSweet_Structure_s, locatorId) == 532);
static_assert(offsetof(animEvent_Pinata_LaunchSweet_Structure_s, launchSpeed) == 536 && offsetof(animEvent_Pinata_LaunchSweet_Structure_s, numSweets) == 540 && offsetof(animEvent_Pinata_LaunchSweet_Structure_s, launchSpread) == 544);
static_assert(sizeof(animEvent_Pinata_LaunchSweet_Structure_s) <= 0x228 && sizeof(animEvent_Pinata_SetAlphaFade_Structure_s) == 32 && sizeof(animEvent_PinataTime_SetFlagDuration_Structure_s) == 28);

}  // namespace detip::native::anim
