#pragma once

// entity_avatar_pinata_cameratarget, native (stage 2): the camera target and the competitor (stage 1
// game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_cameratarget.cpp, whose competitor the linker
// placed after the camera target, and the competitor functions of entity_avatar_pinata_contract_netsync.cpp).
//
// The camera target is an invisible pinata avatar the camera looks at: 3792 bytes on the guest, its parameters 616
// (entityAvatarPinataCameraTarget_meGetSize, 8231FB10): a pinata avatar, then its own part (guest +0xEC0 on).
//
// The competitor is a racer (or a watcher or cheerer) of the pinata race, built on the avatar alone: 6200 bytes on the
// guest, its parameters 560 (entityAvatarPinataCompetitor_meGetSize, 823213B0): an avatar, then its own part
// (entityAvatarPinataCompetitorInst_s, guest +0x960 on), found with CompetitorOf. Names are proposed from what the two
// stage 1 files do with each field; the guest offsets are in the comments and checked in 32 bit pointer mode.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"
#include "game/entity/entity_body_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_competitionrace2_types.h"
#include "game/obj/obj_types.h"
#include "game/pinataactor/pinataactor_types.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/stats/stats_types.h"
#include "ml/ml_types.h"

namespace detip::native::fx {

struct effectBase;  // an effect of the scene (game/fx/fx_types.h)

}  // namespace detip::native::fx

namespace detip::native::pad {

struct padInfo_s;  // a pad (stage 1 game/pad)

}  // namespace detip::native::pad

namespace detip::native::entity {

// ---------------------------------------------------------------------------------------------------------------------
// The camera target
// ---------------------------------------------------------------------------------------------------------------------

// entityAvatarPinataCameraTargetInst_s: the camera target's own part, guest +0xEC0 to +0xED0.
struct entityAvatarPinataCameraTargetInst_s {
  ml::mlVec wp;            // +0xEC0 where the camera looks
  uint8_t unknown_ECC[4];  // +0xECC
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityAvatarPinataCameraTargetInst_s) == 3792 - 0xEC0);
#endif

inline entityAvatarPinataCameraTargetInst_s* CameraTargetOf(avatar::avatarInst_s* avatar) {
  return avatar_support::EntityPartOf<entityAvatarPinataCameraTargetInst_s>(avatar);
}

// ---------------------------------------------------------------------------------------------------------------------
// The competitor
// ---------------------------------------------------------------------------------------------------------------------

// The lane change state (52 bytes, sent whole in message 440).
struct competitorLaneState_s {
  uint32_t lane;            // +0xAD4 (+0x00)
  uint32_t targetLane;      // +0xAD8 the lane it moves to
  float share;              // +0xADC the move's share across the lane
  int32_t state;            // +0xAE0 0 straight, 1 and 2 a change up or down, 3 and 7 a shove's wind up, 4 and 8 the
                            // shove, 5 and 9 its recovery, 6 and 10 a missed shove
  float timer;              // +0xAE4 the lane change's time left
  float move;               // +0xAE8 the lane change's progress
  float slow;               // +0xAEC the lane change's (negative) speed part
  uint32_t hop;             // +0xAF0 a lane change made while boosting is a hop
  float hopSpeed;           // +0xAF4 the hop's speed part
  float hopShare;           // +0xAF8
  float hopRise;            // +0xAFC
  float hopFall;            // +0xB00
  float stateTimer;         // +0xB04 a timed lane state's time left
};

// The slipstream state (28 bytes) and the knock timer (8), sent together in message 441. The slipstream's state: 0
// none, 1 drafting behind the racer it targets, 2 boosting, 3 knocked by a racer ahead.
struct competitorSlipState_s {
  float charge;                          // +0xB08 0 to 1
  float speed;                           // +0xB0C the slipstream's speed part
  int32_t state;                         // +0xB10
  Ptr<avatar::avatarInst_s> target;      // +0xB14 the racer drafted
  uint8_t unknown_B18[4];                // +0xB18
  float delay;                           // +0xB1C
  float cooldown;                        // +0xB20
};

struct competitorKnockState_s {
  float timer;        // +0xB24
  float speedFactor;  // +0xB28 every speed part is scaled by it
};

// The drive state (60 bytes, sent whole in message 442): the drive mode (0 driving, 1 the start's run up, 2 coasting on
// the racer's own cells) and the speed parts.
struct competitorDriveState_s {
  int32_t mode;           // +0xB2C
  float share;            // +0xB30 the run up's progress
  float speed;            // +0xB34 the drive speed part
  float unknown_B38;      // +0xB38 cleared with the speed parts
  float padThrottle;      // +0xB3C the pad's throttle speed part
  float sentThrottle;     // +0xB40 the throttle last sent
  uint32_t throttleTicks; // +0xB44
  float coastSpeed;       // +0xB48 the coast speed part
  float coast;            // +0xB4C 0 to 1
  float boost;            // +0xB50 the boost's time left
  float progress;         // +0xB54 the race's progress once finished (1 less the finish timer's share)
  float finishTimer;      // +0xB58 counts down to the rest anim once finished
  float groundTimer;      // +0xB5C counts down after it lands or takes off
  float groundCurve;      // +0xB60 the landing or take off curve's value
  float onGround;         // +0xB64 1 on the ground, 0 off it
};

// An anim state (284 bytes): the anim's and the blend's aid names, whether it is set up, its cycle time, its move per
// cycle, the speed it starts at, its speed against the next state, the state below's move and its move per second.
struct competitorAnimState_s {
  char anim[128];      // +0x000
  char blend[128];     // +0x080
  uint32_t used;       // +0x100
  float cycleTime;     // +0x104
  float move;          // +0x108
  float minSpeed;      // +0x10C
  float ratio;         // +0x110
  float prevMove;      // +0x114
  float speed;         // +0x118
};

// The anim states: walk, run, swim slow, swim fast, fly, fight block and fight block out of it; 7 is none.
inline constexpr uint32_t kCompetitorAnimStates = 7;
inline constexpr int32_t kCompetitorAnimWalk = 0;
inline constexpr int32_t kCompetitorAnimRun = 1;
inline constexpr int32_t kCompetitorAnimSwimSlow = 2;
inline constexpr int32_t kCompetitorAnimSwimFast = 3;
inline constexpr int32_t kCompetitorAnimFly = 4;
inline constexpr int32_t kCompetitorAnimKnocked = 5;
inline constexpr int32_t kCompetitorAnimBlockOut = 6;
inline constexpr int32_t kCompetitorAnimNone = 7;

// A lane row of the AI's lane choice (44 bytes): the slot weights (a table of `columns` floats) and its scores.
struct competitorLaneRow_s {
  Ptr<float> weights;  // +0x00
  float behind;        // +0x04 a rival close behind
  float drift;         // +0x08 a drift towards the lane
  float clear;         // +0x0C a clear run
  float ahead;         // +0x10 a rival close ahead
  float keep;          // +0x14 keeping the last choice
  float slipstream;    // +0x18
  float overtake;      // +0x1C
  float shove;         // +0x20
  int32_t nearest;     // +0x24 the cells to the nearest rival ahead in it, or a count
  uint32_t used;       // +0x28 whether nearest is set
};

// The reaction emitters: slot 0 the shove's electricity (an effect of its own), 1 the slipstream, 2 the trail on the
// ground, 3 and 4 the disappointment and 5 the cheer.
inline constexpr uint32_t kCompetitorEmitters = 6;

// The first of the three reaction emitters (3 to 5) the race and the show release together.
inline constexpr uint32_t kCompetitorReactionEmitter = 3;
inline constexpr uint32_t kCompetitorTextures = 6;

// entityAvatarPinataCompetitorInst_s: the competitor's own part, guest +0x960 to +0x1838.
struct entityAvatarPinataCompetitorInst_s {
  int32_t tag;                                    // +0x960 its stats tag
  int32_t mode;                                   // +0x964 1 driven by a pad of this box, 2 another box's, 3 the AI
  int32_t padIndex;                               // +0x968
  int32_t state;                                  // +0x96C 1 racing, 2 finished, 3 to 6 out of the race, 7 cheering,
                                                  // 9 disappointed
  Ptr<pad::padInfo_s> pad;                        // +0x970
  pinatajuice::pinatajuiceFloatIcons_s icons;     // +0x974
  competitorLaneState_s lane;                     // +0xAD4
  competitorSlipState_s slip;                     // +0xB08
  competitorKnockState_s knock;                   // +0xB24
  competitorDriveState_s drive;                   // +0xB2C
  uint32_t rank;                                  // +0xB68
  uint32_t rankAlt;                               // +0xB6C
  Ptr<const float> moveSpeeds;                    // +0xB70 a speed per anim state (its tag's row of the race's anim speeds)
  uint32_t moveKind;                              // +0xB74 0 walks and runs, 1 flies, 2 swims, 3 not set up
  float distance;                                 // +0xB78 along the track, in cells
  float lift;                                     // +0xB7C the anim's move up, also the offset along the track
  float travel;                                   // +0xB80 the anim's move along; also the anim state's time
  float bounce;                                   // +0xB84 a knock's bounce height share
  float syncedDistance;                           // +0xB88
  float speedBonus;                               // +0xB8C the gap to the distance another box sent
  Ptr<const scenecontrol::competitionRace2Tuning_s> course;  // +0xB90 the race's tuning (CourseOf reads it)
  Ptr<scenecontrol::entitySceneControlPinataCompetitionRace2Inst_s> track;  // +0xB94 the race
  uint32_t inboxHandler;                          // +0xB98 the handle of its net sync messages' handler (423 to 456)
  uint8_t user;                                   // +0xB9C its user, a signed byte; the first byte of its messages
  uint8_t unknown_B9D[3];                         // +0xB9D
  uint32_t padNumber;                             // +0xBA0 which racer a message is for
  Ptr<db::dbTexture_s> alertIcon;                 // +0xBA4 the cursor alert icon's asset data
  float iconAngle;                                // +0xBA8
  Ptr<fx::effectBase> electricity;                // +0xBAC a shove's electricity, the cheer effect (effect slot 0)
  float syncTimer;                                // +0xBB0
  Ptr<stats::statsManagerUnit_s> statsUnit;       // +0xBB4
  uint32_t surface;                               // +0xBB8 under it: 0 the ground, 1 to 4 off it
  int32_t role;                                   // +0xBBC 0 a racer, 1 watching its rival, 2 cheering, 3 standing
  uint32_t seed;                                  // +0xBC0 its random seed, from the race's start
  int32_t variant;                                // +0xBC4 its colour variant, -1 for none
  pinataactor::pinataactorAccessories_s accessories;  // +0xBC8
  uint8_t emitterAids[kCompetitorEmitters][avatar::kAidSize];  // +0xBD8
  uint32_t emitterRefs[kCompetitorEmitters];      // +0xC08 the emitters made, 0 for none (slot 0 unused)
  uint32_t emitterFlags[kCompetitorEmitters];     // +0xC20
  float emitterScales[kCompetitorEmitters];       // +0xC38
  competitorAnimState_s animStates[kCompetitorAnimStates];  // +0xC50
  int32_t animState;                              // +0x1414 the current anim state
  char footstepCue[128];                          // +0x1418 the footstep cue for its tag
  Ptr<competitorLaneRow_s> rows;                  // +0x1498 a row per lane
  uint32_t columns;                               // +0x149C the slots of each row, at most 10
  uint32_t rowCount;                              // +0x14A0
  uint8_t order;                                  // +0x14A4 which eighth of the frames it thinks on, 1 to 127
  uint8_t unknown_14A5[3];                        // +0x14A5
  float laneChoiceTimer;                          // +0x14A8 while above 0 the last lane choice scores
  int32_t laneChoice;                             // +0x14AC 1 right, 2 left
  float scale;                                    // +0x14B0 how well it races
  float weight;                                   // +0x14B4 between the easy and hard tuning
  float shoveCooldown;                            // +0x14B8
  scenecontrol::competitionRace2Competitor_s race;  // +0x14BC its place in the race: what it carries and drops
  Ptr<avatar::avatarInst_s> rival;                // +0x1504 the racer a watcher cheers at
  entityBodyPinataAnimalDragonTexture_s textures[kCompetitorTextures];  // +0x1508 its texture variant's textures
};

// entityAvatarPinataCompetitorParams_s: a competitor's parameters: the avatar's, the race's part (its tag, mode, pad
// index, tuning, race, lane look, user, pad number, role and move speeds), its rank icon's aid and its six emitter aids.
struct entityAvatarPinataCompetitorParams_s {
  avatar::avatarParams_s avatar;                     // +0x000
  scenecontrol::competitionRace2RacerParams_s race;  // +0x1C8
  uint8_t unknown_1F4[4];                            // +0x1F4
  uint8_t iconAid[avatar::kAidSize];                 // +0x1F8
  uint8_t emitterAids[kCompetitorEmitters][avatar::kAidSize];  // +0x200
};

static_assert(sizeof(competitorLaneState_s) == 52 && sizeof(competitorKnockState_s) == 8 && sizeof(competitorDriveState_s) == 60);
static_assert(sizeof(competitorAnimState_s) == 284 && sizeof(scenecontrol::competitionRace2MoveTuning_s) == 48);

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(competitorSlipState_s) == 28 && sizeof(competitorLaneRow_s) == 44);
static_assert(sizeof(entityAvatarPinataCompetitorInst_s) == 6200 - 0x960 && sizeof(entityAvatarPinataCompetitorParams_s) == 560);
static_assert(offsetof(entityAvatarPinataCompetitorInst_s, lane) == 2772 - 0x960 && offsetof(entityAvatarPinataCompetitorInst_s, drive) == 2860 - 0x960);
static_assert(offsetof(entityAvatarPinataCompetitorInst_s, rank) == 2920 - 0x960 && offsetof(entityAvatarPinataCompetitorInst_s, course) == 2960 - 0x960);
static_assert(offsetof(entityAvatarPinataCompetitorInst_s, user) == 2972 - 0x960 && offsetof(entityAvatarPinataCompetitorInst_s, variant) == 3012 - 0x960);
static_assert(offsetof(entityAvatarPinataCompetitorInst_s, emitterAids) == 3032 - 0x960 && offsetof(entityAvatarPinataCompetitorInst_s, animStates) == 3152 - 0x960);
static_assert(offsetof(entityAvatarPinataCompetitorInst_s, animState) == 5140 - 0x960 && offsetof(entityAvatarPinataCompetitorInst_s, rows) == 5272 - 0x960);
static_assert(offsetof(entityAvatarPinataCompetitorInst_s, order) == 5284 - 0x960 && offsetof(entityAvatarPinataCompetitorInst_s, race) == 5308 - 0x960);
static_assert(offsetof(entityAvatarPinataCompetitorInst_s, rival) == 5380 - 0x960 && offsetof(entityAvatarPinataCompetitorInst_s, textures) == 5384 - 0x960);
static_assert(offsetof(entityAvatarPinataCompetitorParams_s, iconAid) == 504 && offsetof(entityAvatarPinataCompetitorParams_s, emitterAids) == 512);
#endif

// The competitor's own part of an avatar, and the avatar a part belongs to.
inline entityAvatarPinataCompetitorInst_s* CompetitorOf(avatar::avatarInst_s* avatar) {
  return avatar_support::AvatarPartOf<entityAvatarPinataCompetitorInst_s>(avatar);
}

inline const entityAvatarPinataCompetitorInst_s* CompetitorOf(const avatar::avatarInst_s* avatar) {
  return avatar_support::AvatarPartOf<entityAvatarPinataCompetitorInst_s>(avatar);
}

// A competitor's parameters, from the object parameters it is made from.
inline entityAvatarPinataCompetitorParams_s* CompetitorParamsOf(obj::objParams_s* params) {
  return reinterpret_cast<entityAvatarPinataCompetitorParams_s*>(params);
}

// The race's tuning of a competitor, as the competitor reads it.
inline const scenecontrol::competitionRace2Tuning_s* CourseOf(const entityAvatarPinataCompetitorInst_s* part) {
  return part->course.get();
}

}  // namespace detip::native::entity
