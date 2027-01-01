#pragma once

// entity body, native (stage 2): the entity body classes (stage 1 game/entity/entity_body and the offsets its files
// name): the pinata body (class 65, 2592 bytes on the guest), the animal body built on it (class 66, 4152 bytes) and
// the parts both are made of. Offsets come from entityBodyPinataInst_Serialise (8238C6D0),
// entityBodyPinataAnimalInst_Serialise and the serialisers of each part; the pincam body is in entity_pincam_types.h.
//
// Same conventions as game/actor/actor_types.h: guest field order, Ptr and Fn for addresses, guest offsets in the
// comments (from the start of the body) and unknown_NN padding for what is not pinned yet. Each body is whole: the
// pinata body starts with the pinata actor's body (pinataactor_body_types.h), the animal body with the pinata body.

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "core/native_ptr.h"
#include "game/actor/actor_body_types.h"
#include "game/actor/actor_types.h"
#include "game/ds/ds_types.h"
#include "game/obj/obj_types.h"
#include "game/pinataactor/pinataactor_body_types.h"
#include "game/scene/scene_fwd.h"
#include "game/stats/stats_types.h"
#include "ml/ml_types.h"
#include "game/ml/ml_types.h"

namespace detip::native::scene {

struct scenePinataTargetGroupUnit_s;  // a group of targets (game/scene/scene_pinata_target_types.h)

}  // namespace detip::native::scene

namespace detip::native::db {

struct dbLocatorUnit_s;  // a locator of a model (game/db)

}  // namespace detip::native::db

namespace detip::native::gl {

struct glModelTexOverride_s;  // a texture of a model replaced (stage 1 game/gl, glModelTexOverrideAlloc)

}  // namespace detip::native::gl

namespace detip::native::turningcircle {

struct turningCircleInst_s;  // an actor's turning circles (game/turningcircle/turningcircle.h)

}  // namespace detip::native::turningcircle


namespace detip::native::fx {

struct effectPinataWake;  // the wake a swimming pinata leaves (game/fx/fx_types.h, 476 bytes on the guest)
struct effectDizzyStars;  // stars circling a dazed avatar's head (game/fx/fx_types.h, 80 bytes on the guest)

}  // namespace detip::native::fx

namespace detip::native::entity {

// The entity body classes' ids in the class table (objDefId_e).
inline constexpr int32_t kDefIdEntityBodyPinata = 65;
inline constexpr int32_t kDefIdEntityBodyPinataAnimal = 66;
inline constexpr int32_t kDefIdEntityBodyPincam = 67;

// The bytes of an asset id's text form (an aid_ name) in the entity structures.
inline constexpr uint32_t kAidTextSize = 128;

// entityBodyPinataFunc_s: the pinata body classes' table (entityBodyPinataClassFuncInit, 8238AD58): the pinata actor
// body's table (setXZ in its unknown_C0 slot, getMovePosRot after it) and the patch up step (0xCC bytes before the
// ready flag).
using entityBodyPinataSetXZFunc = void (*)(actor::actorBodyInst_s* body, const ml::mlVec* pos, const ml::mlRot_s* rot);
using entityBodyPinataPatchUpFunc = void (*)(actor::actorBodyInst_s* body);

struct entityBodyPinataFunc_s {
  actor::actorBodyFunc_s body;                                   // +0x00
  Fn<entityBodyPinataSetXZFunc> setXZ;                           // +0xC0 (body, pos, rot)
  Fn<pinataactor::pinataactorBodyGetMovePosRotFunc> getMovePosRot;  // +0xC4 (body, pos, outPos, rot, outRot, flag)
  Fn<entityBodyPinataPatchUpFunc> patchUpBody;                   // +0xC8
};

// entityBodyPinataBlink_s: the eyes' blink (entityBodyPinataBlink_Serialise; 8 bytes).
struct entityBodyPinataBlink_s {
  float timer;
  uint8_t blink;
  uint8_t pos;
  uint8_t mode;  // +6: 1 when the loop has ended (or the eyes are held closed), 2 while it plays
  uint8_t unknown_07;
};

// The blink states (entityBodyPinataBlink_s.mode).
inline constexpr uint8_t kBlinkModeEnded = 1;
inline constexpr uint8_t kBlinkModePlaying = 2;

// entityBodyPinataEyes_s: the eyes (entityBodyPinataEyes_Serialise; 20 bytes).
struct entityBodyPinataEyes_s {
  int32_t state;
  int32_t mood;
  int32_t nextMood;
  float speed;
  float pos;
};

// entityBodyPinataMood_s: the mood the body shows (entityBodyPinataMood_Serialise; 12 bytes).
struct entityBodyPinataMood_s {
  int32_t defaultMood;
  int32_t currentMood;
  float currentTimer;
};

// entityBodyPinataHaloEffect_s: one effect of the halo (entityBodyPinataHaloEffect_Serialise; 12 bytes). A read
// stream clears the handle to -1 and the object to null.
struct entityBodyPinataHaloEffect_s {
  Ptr<const db::dbLocatorUnit_s> locator;
  uint32_t handle;                    // the emitter's handle, -1 for none
  Ptr<fx::effectDizzyStars> object;   // the dizzy stars, null for none
};

inline constexpr uint32_t kHaloEffects = 4;

// entityBodyPinataHaloAsset_s: a halo asset (aid_misc_pinata_fx_halo_*; entityBodyPinataHaloShow opens it), the data
// assetManOpen gives for it (docs/native_install.md 10.4, Misc as native records), the json's fields of the same names
// (128 bytes each on the console): the effect started on each halo locator, the sound played with it and the texture
// of the dizzy stars, each an aid_ name or none.
struct entityBodyPinataHaloAsset_s {
  std::string fxAid;
  std::string cue;       // a cue's name
  std::string starsAid;
};

// entityBodyPinataHalo_s: the halo over a dizzy or special pinata (entityBodyPinataHalo_Serialise; 64 bytes).
struct entityBodyPinataHalo_s {
  Ptr<avatar::avatarInst_s> actor;  // +0x00 not saved
  float timer;                      // +0x04 -1 for a halo that stays
  uint32_t sfxRunning;              // +0x08
  entityBodyPinataHaloEffect_s effects[kHaloEffects];  // +0x0C
  int32_t effectCount;              // +0x3C
};

// The wake and ripple effect assets (the body's "effect", 392 bytes; saved as an empty structure): three asset id
// names from the parameters (front, back and ripple), the ripple timer and the wake effect object.
inline constexpr uint32_t kBodyEffectAids = 3;

struct entityBodyPinataEffect_s {
  char aid[kBodyEffectAids][kAidTextSize];  // +0x000 the wake's front and back, the ripple (+256)
  float rippleTimer;                        // +0x180 counts down while the body is under the water level
  Ptr<fx::effectPinataWake> wake;           // +0x184 made when the juice's runtime has flag 0x200
};

// A meter event (12 bytes, the blocks of a meter's events list).
struct entityBodyPinataMeterEvent_s {
  int32_t eventId;
  int32_t value;
  float timer;
};

// One mode of a meter's mode asset (the json's modes[i]): the value range it covers and whether it holds events.
struct entityBodyPinataMeterMode_s {
  int32_t min;
  int32_t max;
  int32_t holdsEvents;
};

// entityBodyPinataMeterModeTable_s: a meter's mode asset (aid_misc_pinata_happymeter_zone, its kMeterModes modes, and
// aid_misc_pinata_sweetnsourmeter_zone, its three zones), the data assetManOpen gives for it (docs/native_install.md
// 10.4, Misc as native records).
struct entityBodyPinataMeterModeTable_s {
  std::vector<entityBodyPinataMeterMode_s> modes;
};

inline constexpr uint32_t kMeterModes = 7;

// The wildcardParams asset's data, as the happy meter reads it: how much faster a sad event passes (its time divided by
// this), at +0; and the value multiplier a wildcard animal's juice gets (entityBodyPinataAnimalSetIsWildcard), at +4. Its
// native record (aid_misc_pinata_actor_animal_wildcard_params, the json's fields of the same names).
struct entityBodyPinataWildcardParams_s {
  float sadEventTimeDivisor;
  float valueBonus;
};

// entityBodyPinataHappyMeter_s: the happy meter (entityBodyPinataHappyMeter_Serialise; 132 bytes).
struct entityBodyPinataHappyMeter_s {
  ds::dsList2_s events;               // +0x00 entityBodyPinataMeterEvent_s blocks
  ds::dsList2_s happyBlendShapes;     // +0x14 int32_t: the model's HAPPY blend shape indices
  ds::dsList2_s sadBlendShapes;       // +0x28 int32_t: the SAD ones
  uint32_t initialised;               // +0x3C nonzero while the meter takes events
  int32_t value;                      // +0x40 the sum of the events
  uint32_t isCrying;                  // +0x44
  support::supportAvatarTrail_s trail;  // +0x48 the tears; a read stream clears its effect
  Ptr<const entityBodyPinataMeterModeTable_s> modeTable;  // +0x6C the happyMeterZone asset, kMeterModes modes
  int32_t currentMode;                // +0x70
  Ptr<const entityBodyPinataWildcardParams_s> wildcardParams;  // +0x74 the wildcardParams asset's data
  uint32_t disabled;                  // +0x78 set from the stats' wildcard default; a visitor's meter takes no events
  int32_t mode;                       // +0x7C the mode a remote box sent
  uint32_t locked;                    // +0x80
};

// entityBodyPinataSweetNSourMeter_s: the sweet n sour meter (entityBodyPinataSweetNSourMeter_Serialise; 80 bytes).
struct entityBodyPinataSweetNSourMeter_s {
  ds::dsList2_s events;               // +0x00 entityBodyPinataMeterEvent_s blocks
  uint32_t initialised;               // +0x14
  int32_t value;                      // +0x18
  support::supportAvatarTrail_s trail;  // +0x1C a read stream clears its effect
  Ptr<const entityBodyPinataMeterModeTable_s> zoneTable;  // +0x40 the SweetNSourMeterZone asset
  int32_t currentMode;                // +0x44
  uint32_t disabled;                  // +0x48
  int32_t mode;                       // +0x4C the mode a remote box sent
};

// entityBodyPinataDeflect_s: the avatars the body touches (entityBodyPinataDeflect_Serialise; 40 bytes).
struct entityBodyPinataDeflect_s {
  ds::dsList2_s anticipatedContacts;  // +0x00 Ptr<avatarInst_s> blocks: the avatars it touched last frame
  ds::dsList2_s contacts;             // +0x14 Ptr<avatarInst_s> blocks: the avatars it touches this frame
};

// The body's turning circle (saved as a sub structure; 12 bytes).
struct entityBodyPinataTurningCircle_s {
  Ptr<turningcircle::turningCircleInst_s> circles;  // +0x00 the radius data by gait and direction, null for none (not saved)
  float currentRadius;    // +0x04
  float smallestRadius;   // +0x08
};

inline constexpr uint32_t kPathPrevNodes = 2;
inline constexpr uint32_t kPathAvoidNodes = 6;

// entityBodyPinataPathNetSyncParams_s: the path message unpacked (entity_body_pinata_path_netsync; 32 bytes, no
// pointers): whether the details came, whether the path has no avatar to name, the details and the path avatar's id.
struct entityBodyPinataPathNetSyncParams_s {
  int32_t hasDetails;
  int32_t unnamed;
  int32_t currentNode;
  int32_t nextNode;
  int32_t perch;
  int32_t wantedDirection;  // avatarVertexPathDirection_e
  obj::gameIdComplete_s avatarId;
  uint8_t unknown_1E[2];
};

// entityBodyPinataPathMovement_s: how the body moves along a vertex path (entityBodyPinataPathMovement_Serialise; 92
// bytes). The last 32 bytes are the path message last applied (entity_body_pinata_path_netsync), cleared by the
// constructor.
struct entityBodyPinataPathMovement_s {
  int32_t nextNodeIdx;                      // +0x00
  int32_t prevNodeIdx[kPathPrevNodes];      // +0x04
  int32_t avoidNodeIdx[kPathAvoidNodes];    // +0x0C
  Ptr<avatar::avatarInst_s> avoidAvatar;    // +0x24
  Ptr<avatar::avatarInst_s> avatarInFront;  // +0x28
  float personalSpaceRadius;                // +0x2C
  int32_t wantedDirection;                  // +0x30
  float pathScale;                          // +0x34
  float escapeCollisionTimeout;             // +0x38
  entityBodyPinataPathNetSyncParams_s wanted;  // +0x3C not saved
};

// entityBodyPinataPath_s: a path the body is on (entityBodyPinataPath_Serialise; 20 bytes), the blocks of its path
// list, the top block the current one.
struct entityBodyPinataPath_s {
  Ptr<avatar::avatarInst_s> pathAvatar;  // +0x00 the avatar whose vertex path it is
  int32_t currentNodeIdx;                // +0x04
  int32_t startingNodeIdx;               // +0x08
  int32_t perchIdx;                      // +0x0C
  uint32_t isOccupied;                   // +0x10
};

// The targets a remote box gave the body (saved as an empty sub structure; 18 bytes and 2 of padding).
struct entityBodyPinataRemoteTargets_s {
  obj::gameIdComplete_s eatTarget;     // +0x00
  obj::gameIdComplete_s drinkTarget;   // +0x06
  obj::gameIdComplete_s remoteTarget;  // +0x0C the target a remote box sent
  uint8_t unknown_12[2];
};

// The player controlled values (saved as a sub structure; 8 bytes).
struct entityBodyPinataPlayerControlled_s {
  float walkStateMoveYawTweak;
  float pushStrengthAccumulator;
};

// entityBodyPinataSurfaceMonitor_s: the surface the body is on (entityBodyPinataSurfaceMonitor_Serialise; 16 bytes).
struct entityBodyPinataSurfaceMonitor_s {
  float onExcludedSurfaceTimer;
  ml::mlVec lastKnownSafeWp;
};

// The garden's paving slabs a pinata body can light at once (entityBodyPinata_meUpdatePaving; meSceneRemove lets them
// go).
inline constexpr uint32_t kBodyPavingSlabs = 9;

// entityBodyPinataInst_s: the pinata body (2592 bytes on the guest; entityBodyPinata meGetSize, 8238ACE0).
struct entityBodyPinataInst_s {
  pinataactor::pinataactorBodyInst_s pinataBody;            // +0x000 (1480 bytes)
  entityBodyPinataBlink_s _blink;                           // +0x5C8
  entityBodyPinataEyes_s _eyes;                             // +0x5D0
  entityBodyPinataMood_s _mood;                             // +0x5E4
  entityBodyPinataHalo_s _halo;                             // +0x5F0
  entityBodyPinataEffect_s _effect;                         // +0x630
  entityBodyPinataHappyMeter_s _happyMeter;                 // +0x7B8
  entityBodyPinataSweetNSourMeter_s _sweetNSourMeter;       // +0x83C
  entityBodyPinataDeflect_s _deflect;                       // +0x88C
  entityBodyPinataTurningCircle_s _turningCircle;           // +0x8B4
  entityBodyPinataPathMovement_s _pathMovement;             // +0x8C0
  ds::dsList2_s pathList;                                   // +0x91C entityBodyPinataPath_s blocks
  int32_t noCursorSelectCounter;                            // +0x930
  Ptr<ds::dsHandleUnit_s> personalTargetGroup;              // +0x934 a handle on a scenePinataTargetGroupUnit_s (scene's scenePinataTargetHandle_s)
  Ptr<ds::dsHandleUnit_s> targetGroup;                      // +0x938 a handle on its scenePinataTargetGroupUnit_s (object at +4, disable mask at +0x20 of that)
  Ptr<ds::dsHandleUnit_s> landTarget;                       // +0x93C a handle on the target it lands at
  float noFlyTimer;                                         // +0x940
  float urgency;                                            // +0x944
  stats::statsActorMovementAnimSpeeds_s initialSpeeds;      // +0x948
  stats::statsActorMovementAnimSpeeds_s currentSpeeds;      // +0x980
  int32_t currentRegion;                                    // +0x9B8 the garden region the actor is in
  entityBodyPinataRemoteTargets_s remoteTargets;            // +0x9BC
  entityBodyPinataPlayerControlled_s playerControlled;      // +0x9D0
  entityBodyPinataSurfaceMonitor_s _surfaceMonitor;         // +0x9D8
  Ptr<avatar::avatarInst_s> pavingSlabs[kBodyPavingSlabs];  // +0x9E8 the lit paving slabs it stands on, each holding a lit count
  uint32_t pavingCount;                                     // +0xA0C how many slabs it covers, 1 to 9 from its size
  uint8_t randomSlot;                                       // +0xA10 this pinata's turn of the scene's counter
  uint8_t unknown_A11[3];                                   // +0xA11
  uint32_t stuckTick;                                       // +0xA14 the scene tick a visitor was last outside the garden on
  uint32_t stuckCount;                                      // +0xA18 the ticks in a row it has been outside
  uint8_t unknown_A1C[4];                                   // +0xA1C
};

// entityBodyPinataParams_s: what a pinata body is made from (1016 bytes on the guest): the pinata actor body's
// parameters and the pinata body's own (the effect's three asset names at +632).
struct entityBodyPinataParams_s {
  pinataactor::pinataactorBodyParams_s pinataBody;   // +0x000 (632 bytes)
  char effectAid[kBodyEffectAids][kAidTextSize];     // +0x278 copied to the body's effect
};

// entityBodyPinataAnimalFeelingsUnit_s: one feeling of an animal (entityBodyPinataAnimalFeelingsUnit_Serialise; 12
// bytes).
struct entityBodyPinataAnimalFeelingsUnit_s {
  float timer;
  uint32_t hasExpired;
  float pathTimer;
};

inline constexpr uint32_t kAnimalFeelings = 16;

// entityBodyPinataAnimalFeelings_s: an animal's feelings (entityBodyPinataAnimalFeelings_Serialise; 192 bytes).
struct entityBodyPinataAnimalFeelings_s {
  entityBodyPinataAnimalFeelingsUnit_s units[kAnimalFeelings];
};

// entityBodyPinataAnimalImpact_s: how an animal takes hits (entityBodyPinataAnimalImpact_Serialise; 12 bytes).
struct entityBodyPinataAnimalImpact_s {
  float successionTimer;
  int32_t hitPoints;
  int32_t successivePokesRequired;
};

// entityBodyPinataAnimalLifecycle_s: an animal's life cycle (entityBodyPinataAnimalLifecycle_Serialise; 16 bytes).
// extraValue is saved as a double.
struct entityBodyPinataAnimalLifecycle_s {
  float adultHoursLived;
  int32_t mode;
  double extraValue;
};

// entityBodyPinataAnimalSpecialAbility_s: an animal's special ability (entityBodyPinataAnimalSpecialAbility_Serialise;
// 60 bytes).
struct entityBodyPinataAnimalSpecialAbility_s {
  uint32_t hasSpecialAbility;                  // +0x00
  uint32_t hasUnlimitedUses;                   // +0x04
  int32_t maxUses;                             // +0x08
  int32_t usageCount;                          // +0x0C
  uint32_t canUseAutomatically;                // +0x10
  int32_t displacementMode;                    // +0x14
  uint32_t hasColourDisplacement;              // +0x18
  float displacementBlend;                     // +0x1C
  float displacementOnOffTimer;                // +0x20
  float displacementPulseStartingBlend;        // +0x24
  float displacementPulseTimer;                // +0x28
  Ptr<avatar::avatarInst_s> potentialTarget;   // +0x2C
  float delayTimer;                            // +0x30
  uint32_t isProducer;                         // +0x34
  uint32_t canProduceNow;                      // +0x38
};

// entityBodyPinataAnimalDragonTexture_s: a texture an animal overrides its own with
// (entityBodyPinataAnimalDragonTexture_Serialise saves the name; 136 bytes): the texture's asset id name, the model's
// texture override that shows it and the opened texture.
struct entityBodyPinataAnimalDragonTexture_s {
  char textureAid[kAidTextSize];          // +0x00
  Ptr<gl::glModelTexOverride_s> texOverride;  // +0x80 the model's "swap" texture override, or null
  Ptr<void> data;                         // +0x84 the opened texture asset
};

// The animal's override textures: the dragon's, the dinosaur's head, body and tail and their incandescence (saved), and
// the texture variant of the other animals (+0xF40, not saved; supportPinataAnimalSetTextureVariant fills it).
inline constexpr uint32_t kAnimalTextures = 8;
inline constexpr uint32_t kAnimalTexturesSaved = 7;
inline constexpr uint32_t kAnimalTextureDragon = 0;
inline constexpr uint32_t kAnimalTextureVariant = 7;

// entityBodyPinataAnimalColourCycle_s: an animal's colour cycle (entityBodyPinataAnimalColourCycle_Serialise; 12
// bytes).
struct entityBodyPinataAnimalColourCycle_s {
  float displacementTimer;
  float displacementBlend;
  int32_t currentColourNode;
};

// entityBodyPinataAnimalPulse_s: an animal's colour pulse (entityBodyPinataAnimalPulse_Serialise, 823812A0; 44 bytes).
struct entityBodyPinataAnimalPulse_s {
  uint32_t pulseActive;
  float colourAmount;
  float timer;
  float startPulsePerSecond;
  float endPulsePerSecond;
  float blendTime;
  ml::mlPulse_s pulse;
};

// entityBodyPinataAnimalTricks_s: an animal's tricks (entityBodyPinataAnimalTricks_Serialise; 28 bytes).
struct entityBodyPinataAnimalTricks_s {
  uint32_t primaryTrickLearnt;
  uint32_t secondaryTrickLearnt;
  float trickRequestedTimer;
  uint32_t timerDisabled;
  int32_t requestedTrick;
  int32_t currentTrick;
  uint32_t learningWindowActive;
};

// The floor colour under an animal (saved as a sub structure; 12 bytes).
struct entityBodyPinataAnimalFloorColour_s {
  float r;
  float g;
  float b;
};

// entityBodyPinataAnimalInst_s: the animal body (4152 bytes on the guest; entityBodyPinataAnimal meGetSize).
struct entityBodyPinataAnimalInst_s {
  entityBodyPinataInst_s pinataBody;                            // +0x000 (2592 bytes)
  entityBodyPinataAnimalFeelings_s _feelings;                   // +0xA20
  entityBodyPinataAnimalImpact_s _impact;                       // +0xAE0
  uint8_t unknown_AEC[4];                                       // +0xAEC
  entityBodyPinataAnimalLifecycle_s _lifecycle;                 // +0xAF0
  entityBodyPinataAnimalSpecialAbility_s _specialAbility;       // +0xB00
  uint8_t loadBalanceKey;                                       // +0xB3C the ticks it acts on (the scene's counter 5)
  uint8_t interactLoadBalanceKey;                               // +0xB3D the ticks it tests interaction on (counter 2)
  uint8_t unknown_B3E[2];                                       // +0xB3E
  float scaredPanicLimit;                                       // +0xB40
  ml::mlVec scaredWp;                                           // +0xB44 where the spade impact that scared it was
  Ptr<avatar::avatarInst_s> scarerAvatar;                       // +0xB50
  uint32_t unknown_B54;                                         // +0xB54 cleared by the constructor
  uint32_t unknown_B58;                                         // +0xB58 cleared by the constructor
  float health;                                                 // +0xB5C
  int32_t numberOfTimesHealedByDoctor;                          // +0xB60
  entityBodyPinataAnimalFloorColour_s floorColour;              // +0xB64
  float growUpTimer;                                            // +0xB70
  uint32_t isSpeciesAlone;                                      // +0xB74
  uint32_t isWildcard;                                          // +0xB78
  float wildcardSwitchId;                                       // +0xB7C
  uint32_t readyToProduce;                                      // +0xB80
  int32_t variantColour;                                        // +0xB84 -1 for none
  entityBodyPinataAnimalDragonTexture_s textures[kAnimalTextures];  // +0xB88 dragon, dino head, body, tail, their incandescence, one more
  Ptr<avatar::avatarInst_s> rivalTarget;                        // +0xFC8
  Ptr<avatar::avatarInst_s> cheerTarget;                        // +0xFCC the avatar that cheered the animal
  float stuckInWaterTimer;                                      // +0xFD0
  entityBodyPinataAnimalColourCycle_s _colourCycle;             // +0xFD4
  float burnTimer;                                              // +0xFE0
  entityBodyPinataAnimalPulse_s _pulse;                         // +0xFE4
  entityBodyPinataAnimalTricks_s _tricks;                       // +0x1010
  int32_t overrideCoughUpSweetTag;                              // +0x102C the tag of what it coughs up, 32000 for none
  int32_t fightsWonThisLevelCount;                              // +0x1030
  int32_t fightLevel;                                           // +0x1034
};

// entityBodyPinataAnimalParams_s: what an animal body is made from (1016 bytes on the guest, the pinata body's).
using entityBodyPinataAnimalParams_s = entityBodyPinataParams_s;

// A body as the entity body it is.
inline entityBodyPinataInst_s* EntityPinataBodyOf(actor::actorBodyInst_s* body) {
  return reinterpret_cast<entityBodyPinataInst_s*>(body);
}

inline const entityBodyPinataInst_s* EntityPinataBodyOf(const actor::actorBodyInst_s* body) {
  return reinterpret_cast<const entityBodyPinataInst_s*>(body);
}

inline entityBodyPinataAnimalInst_s* EntityAnimalBodyOf(actor::actorBodyInst_s* body) {
  return reinterpret_cast<entityBodyPinataAnimalInst_s*>(body);
}

inline const entityBodyPinataAnimalInst_s* EntityAnimalBodyOf(const actor::actorBodyInst_s* body) {
  return reinterpret_cast<const entityBodyPinataAnimalInst_s*>(body);
}

// The actor body part of an entity body.
inline actor::actorBodyInst_s* ActorBodyOf(entityBodyPinataInst_s* body) {
  return &body->pinataBody.actorBody;
}

inline actor::actorBodyInst_s* ActorBodyOf(entityBodyPinataAnimalInst_s* body) {
  return &body->pinataBody.pinataBody.actorBody;
}

static_assert(sizeof(entityBodyPinataBlink_s) == 8 && sizeof(entityBodyPinataEyes_s) == 20 && sizeof(entityBodyPinataMood_s) == 12);
static_assert(sizeof(entityBodyPinataMeterEvent_s) == 12 && sizeof(entityBodyPinataMeterMode_s) == 12);
static_assert(sizeof(entityBodyPinataRemoteTargets_s) == 20 && sizeof(entityBodyPinataSurfaceMonitor_s) == 16 && sizeof(entityBodyPinataPathNetSyncParams_s) == 32);
static_assert(sizeof(entityBodyPinataAnimalFeelings_s) == 192 && sizeof(entityBodyPinataAnimalImpact_s) == 12 && sizeof(entityBodyPinataAnimalLifecycle_s) == 16);
static_assert(sizeof(entityBodyPinataAnimalColourCycle_s) == 12 && sizeof(entityBodyPinataAnimalPulse_s) == 44 && sizeof(entityBodyPinataAnimalTricks_s) == 28);

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityBodyPinataFunc_s) == 0xCC && sizeof(entityBodyPinataTurningCircle_s) == 12);
static_assert(sizeof(entityBodyPinataHalo_s) == 64 && sizeof(entityBodyPinataEffect_s) == 392);
static_assert(sizeof(entityBodyPinataHappyMeter_s) == 132 && sizeof(entityBodyPinataSweetNSourMeter_s) == 80 && sizeof(entityBodyPinataDeflect_s) == 40);
static_assert(sizeof(entityBodyPinataPathMovement_s) == 92 && sizeof(entityBodyPinataPath_s) == 20);
static_assert(sizeof(entityBodyPinataInst_s) == 2592 && offsetof(entityBodyPinataInst_s, _blink) == 0x5C8 && offsetof(entityBodyPinataInst_s, _effect) == 0x630);
static_assert(offsetof(entityBodyPinataInst_s, _happyMeter) == 0x7B8 && offsetof(entityBodyPinataInst_s, _deflect) == 0x88C && offsetof(entityBodyPinataInst_s, pathList) == 0x91C);
static_assert(offsetof(entityBodyPinataInst_s, initialSpeeds) == 0x948 && offsetof(entityBodyPinataInst_s, currentRegion) == 0x9B8 && offsetof(entityBodyPinataInst_s, pavingSlabs) == 0x9E8);
static_assert(offsetof(entityBodyPinataInst_s, randomSlot) == 0xA10 && offsetof(entityBodyPinataInst_s, stuckCount) == 0xA18);
static_assert(sizeof(entityBodyPinataParams_s) == 1016);
static_assert(sizeof(entityBodyPinataAnimalSpecialAbility_s) == 60 && sizeof(entityBodyPinataAnimalDragonTexture_s) == 136);
static_assert(sizeof(entityBodyPinataAnimalInst_s) == 4152 && offsetof(entityBodyPinataAnimalInst_s, _lifecycle) == 0xAF0 && offsetof(entityBodyPinataAnimalInst_s, loadBalanceKey) == 0xB3C);
static_assert(offsetof(entityBodyPinataAnimalInst_s, health) == 0xB5C && offsetof(entityBodyPinataAnimalInst_s, textures) == 0xB88 && offsetof(entityBodyPinataAnimalInst_s, rivalTarget) == 0xFC8);
static_assert(offsetof(entityBodyPinataAnimalInst_s, _pulse) == 0xFE4 && offsetof(entityBodyPinataAnimalInst_s, _tricks) == 0x1010 && offsetof(entityBodyPinataAnimalInst_s, fightLevel) == 0x1034);
#endif

}  // namespace detip::native::entity

