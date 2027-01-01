#pragma once

// fx, native (stage 2): the structures of the effects and the next generation particle system
// (stage 1 game/fx/fx_types.h and the offsets the stage 1 files name) on host data.
//
// Same names, fields and order as the guest structures, little endian, with every guest address a Ptr and every guest
// function pointer a Fn (native_ptr.h), so in 32 bit pointer mode the sizes and offsets are the guest's (checked
// below). Where stage 1 names a field only by its offset the name here is proposed. An effect whose full size is not
// known has only the fields its decompiled functions use; the rest of the guest's object follows them.
//
// Effects are C++ objects on the guest: a vtable of five slots (the deleting destructor, tick, preDrawSetup, draw and
// sendMsg) at +0. Natively the vtable is an effectFuncs_s of Fn slots, one arena object per class built on first use;
// a slot whose guest function has no native version is null.
//
// The particle programs and emitter streams are asset data: the fx loaders give them as blocks of fxNextGenOpCode_s
// records (fx_opcode_types.h), which the emitter and the particles point into. An asset id (assetId_s) is 8 bytes; its
// asset type is the top 7 bits of its first byte.

#include <cstddef>
#include <cstdint>

#include "game/fx/fx_opcode_types.h"
#include "game/ml/ml_types.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_sfx_unit_types.h"
#include "ml/ml_types.h"
#include "core/native_ptr.h"

namespace detip::native::assetman {

struct assetManUnit_s;  // an open asset (stage 1 game/asset/asset_man.cpp)

}  // namespace detip::native::assetman

namespace detip::native::avatar {

struct avatarInst_s;        // an object in the world (stage 1 game/avatar)
struct avatarVolumeUnit_s;  // one of an avatar's collision volumes, in its model's volume list
struct dbOpCodeRunTime_s;   // what an effect's op codes are run with: flags, a position, a rotation, a scale

}  // namespace detip::native::avatar

namespace detip::native::db {

struct dbLocator_s;      // the locators of a model asset
struct dbLocatorUnit_s;  // a locator of a model asset
struct dbTexture_s;  // an opened texture asset

}  // namespace detip::native::db

namespace detip::native::diggablesurface {

struct diggablesurfaceInst_s;  // the garden's diggable ground (game/diggablesurface)

}  // namespace detip::native::diggablesurface

namespace detip::native::hit {

struct HitResult_s;  // game/hit/hit_types.h

}  // namespace detip::native::hit

namespace detip::native::gpu {

struct D3DTexture;       // a texture of the GPU layer
struct D3DVertexBuffer;  // a vertex buffer of the GPU layer
struct D3DDevice;        // the Direct3D device

}  // namespace detip::native::gpu

namespace detip::native::model {

struct modelInst_s;  // a model (glModel_s): an avatar's, or one an effect makes

}  // namespace detip::native::model

namespace detip::native::fx {

using ml::mlMtx44;
using ml::mlRot_s;
using ml::mlVec;

struct effectBase;
struct fxNextGenEmitter_s;

// ---------------------------------------------------------------------------------------------------------------------
// Effects
// ---------------------------------------------------------------------------------------------------------------------

// effectNode_s: an effect's link in one of the scene's effect lists (+4 of the effect). A list head has the same
// shape: its next is the first effect's node, and the first node's prev is the head.
struct effectNode_s {
  Ptr<effectNode_s> prev;
  Ptr<effectNode_s> next;
};

// The functions of an effect's vtable. tick returns nonzero once the effect is over; preDrawSetup runs once for the
// effect list before its effects draw.
using effectDeletingDestructorFunc = effectBase* (*)(effectBase* effect, uint32_t flags);
using effectTickFunc = int32_t (*)(effectBase* effect, float dt);
using effectPreDrawSetupFunc = void (*)(effectBase* effect, gpu::D3DDevice* device);
using effectDrawFunc = void (*)(effectBase* effect, gpu::D3DDevice* device);
using effectSendMsgFunc = void (*)(effectBase* effect, const obj::objMsg_s* msg);

// effectFuncs_s: an effect class's vtable (the guest's at 0x821199D4 and on, 20 bytes each).
struct effectFuncs_s {
  Fn<effectDeletingDestructorFunc> deletingDestructor;
  Fn<effectTickFunc> tick;
  Fn<effectPreDrawSetupFunc> preDrawSetup;
  Fn<effectDrawFunc> draw;
  Fn<effectSendMsgFunc> sendMsg;
};

// effectBase: what every effect starts with (effectBase::effectBase, 82214660).
struct effectBase {
  Ptr<const effectFuncs_s> vtable;
  effectNode_s node;            // in the scene's effect list `list`
  mlVec pos;
  float radius;                 // the bounding sphere's
  float drawDistance;
  uint32_t visible;             // set by sceneEffectPrepareVisibility
  uint32_t list;                // the scene's effect list
  Ptr<app::appScene_s> scene;
  uint32_t flags;               // kEffect*
};

// The effectBase flags.
inline constexpr uint32_t kEffectAlwaysInFrustum = 1;
inline constexpr uint32_t kEffectAnyDistance = 2;
inline constexpr uint32_t kEffectHidden = 4;

// The bit of a deleting destructor's flags that frees the effect.
inline constexpr uint32_t kDeleteFree = 1;

// The messages effects answer (objMsg ids, retail numbering).
inline constexpr uint32_t kMsgAvatarRemoved = 160;
inline constexpr uint32_t kMsgKill = 188;
inline constexpr uint32_t kMsgAvatarRemovedB = 316;
inline constexpr uint32_t kMsgAvatarRemovedC = 317;
inline constexpr uint32_t kMsgRainbowGone = 657;

// effectMsgAvatar_s: a removal message: the avatar going (name proposed).
struct effectMsgAvatar_s {
  obj::objMsg_s msg;
  Ptr<avatar::avatarInst_s> avatar;
};

// effectMsgEffect_s: a message about an effect, the rainbow's 657 to its owner (name proposed).
struct effectMsgEffect_s {
  obj::objMsg_s msg;
  Ptr<effectBase> effect;
};

// effectDisintegrate's particle (24 bytes): where it is, its distance from the centre, its yaw (which turns) and its
// pitch.
struct effectDisintegrateParticle_s {
  mlVec pos;
  float length;
  float yaw;
  float pitch;
};

inline constexpr uint32_t kDisintegrateGridSide = 48;
inline constexpr uint32_t kDisintegrateParticleCount = kDisintegrateGridSide * kDisintegrateGridSide;

// The callback a disintegration runs once it lands: (avatar, data).
using effectDisintegrateCallback = void (*)(avatar::avatarInst_s* avatar, void* data);

// effectDisintegrate (55396 bytes): an avatar broken into a grid of particles thrown at a target.
struct effectDisintegrate {
  effectBase base;
  uint8_t unknown_30[4];
  Ptr<gpu::D3DTexture> texture;  // the avatar drawn into it
  mlVec target;
  effectDisintegrateParticle_s particles[kDisintegrateParticleCount];
  mlVec velocity;                // of the centre, the effect's position
  float particleSize;
  float time;                    // since the start
  Ptr<avatar::avatarInst_s> callbackAvatar;
  Ptr<void> callbackData;
  Fn<effectDisintegrateCallback> callback;
};

// effectDizzyStars: stars circling a dazed avatar's head (the fields its decompiled functions use).
struct effectDizzyStars {
  effectBase base;
  uint8_t unknown_30[4];
  Ptr<avatar::avatarInst_s> avatar;
  Ptr<db::dbTexture_s> texture;
  uint32_t ending;
  float alpha;
  float angle;  // the stars circle at
  float size;   // of the circle
};

// effectElectricityBolt_s (112 bytes): four jittering points around one of the avatar's volumes.
inline constexpr uint32_t kBoltPoints = 4;

struct effectElectricityBolt_s {
  mlVec points[kBoltPoints];
  float pitches[kBoltPoints];
  float yaws[kBoltPoints];
  Ptr<const avatar::avatarVolumeUnit_s> iterator;  // the volume iterator it came from
  float life;
  mlVec centre;                                    // of the volume
  float radius;
  float flicker;                                   // random
  uint8_t alpha;
  uint8_t pad_6D[3];
};

inline constexpr uint32_t kBoltCount = 128;

// effectElectricity (14412 bytes): sparks crackling over an avatar, a ring of bolts.
struct effectElectricity {
  effectBase base;
  uint8_t unknown_30[4];
  Ptr<avatar::avatarInst_s> avatar;
  float banked;                                          // time toward new bolts
  Ptr<const avatar::avatarVolumeUnit_s> volumeIterator;  // over the avatar's volumes
  Ptr<db::dbTexture_s> texture;
  effectElectricityBolt_s bolts[kBoltCount];
  int32_t oldest;
  int32_t next;                                          // free
};

// effectFadeOut: an avatar fading out (the fields its decompiled functions use; names proposed).
struct effectFadeOut {
  effectBase base;
  uint8_t unknown_30[4];
  Ptr<avatar::avatarInst_s> avatar;
  float duration;
  float timeLeft;
  uint32_t removeAfter;  // the avatar is removed from the scene at the end
};

// effectPerturbation (128 bytes): the screen distortion of heat and water, a sprite that grows, drifts and fades.
struct effectPerturbation {
  effectBase base;
  uint8_t unknown_30[4];
  uint32_t perturbationFlags;               // kPerturbation*
  Ptr<db::dbTexture_s> perturbationTexture;
  Ptr<db::dbTexture_s> colourTexture;
  uint32_t tint;                            // a, r, g, b bytes; the alpha faded by the tick
  uint32_t highlightTint;
  mlVec velocity;
  float gravity;
  float amount;
  float lifetime;
  float fadeStart;
  float age;
  float size;
  float sizeChange;                         // a second, as a share of the starting size
  float startSize;
  float aspect;                             // width to height
  Ptr<avatar::avatarInst_s> actor;          // followed across the ground
  int32_t alpha;                            // the tint's starting alpha
};

// The perturbation flags: an emitter's (effect list 25, else 12); drawn on the screen, so its bounds are kept as given
// (always drawn). The draw's billboard and velocity flags are in fx_effect_perturbation_draw.h.
inline constexpr uint32_t kPerturbationEmitter = 1;
inline constexpr uint32_t kPerturbationScreenSpace = 2;

// effectPerturbationEmitter (60 bytes): a perturbation drawn from a particle emitter.
struct effectPerturbationEmitter {
  effectBase base;
  uint8_t unknown_30[4];
  Ptr<fxNextGenEmitter_s> emitter;
  uint32_t ended;
};

// effectScreenBlur (80 bytes): the whole screen blurred, fading in over a time and held.
struct effectScreenBlur {
  effectBase base;
  uint8_t unknown_30[4];
  float fadeInTime;
  float holdTime;
  float time;
  uint32_t faded;        // the fade in is over
  uint32_t manualTime;   // nonzero: the tick does not move the time
  float strength;
  uint32_t holdForever;
};

// effectStarFlare: a sparkling flare at a point (the fields its decompiled functions use). The constructor sets both
// size and timer to its size; the tick counts the timer down, and time is kept.
struct effectStarFlare {
  effectBase base;
  uint8_t unknown_30[4];
  Ptr<db::dbTexture_s> texture;
  float size;
  float timer;
  float time;
};

// effectPinataCrocodileTears: drops thrown from a pinata's eyes (the fields its decompiled functions use).
struct effectPinataCrocodileTears {
  effectBase base;
  uint8_t unknown_30[4];
  uint32_t ended;
  Ptr<avatar::avatarInst_s> avatar;
  mlVec target;                       // the spot the tears fall toward
  Ptr<db::dbTexture_s> texture;       // each drop takes both
  Ptr<db::dbTexture_s> texture2;
  float banked;                       // drops
  mlVec eyeA;                         // where the eyes were when the tears began
  mlVec eyeB;
  uint32_t first;                     // set until those are taken
};

// effectPinataDarkenGround: a dark patch on the ground under a pinata (the fields its decompiled functions use).
struct effectPinataDarkenGround {
  effectBase base;
  uint8_t unknown_30[4];
  Ptr<db::dbTexture_s> texture;
  float timer;
  mlVec normal;    // of the ground
  float amount;    // the darkness
  uint32_t strong;
};

// effectPinataEvolveSpark_s (16 bytes): a spark circling an evolving pinata.
struct effectPinataEvolveSpark_s {
  float angle;
  float tilt;
  float radius;
  float speed;
};

inline constexpr uint32_t kEvolveSparkCount = 50;

// effectPinataEvolve (1684 bytes): two rings of sparks around an evolving pinata and its glow.
struct effectPinataEvolve {
  effectBase base;
  uint8_t unknown_30[4];
  Ptr<avatar::avatarInst_s> avatar;
  Ptr<db::dbTexture_s> texture;
  float timeLeft;
  effectPinataEvolveSpark_s rising[kEvolveSparkCount];
  effectPinataEvolveSpark_s falling[kEvolveSparkCount];
  float size;     // the avatar's
  float alpha;    // the glow's
  float scale;
  float fadeIn;
  uint32_t timed; // the time runs out on its own
};

// effectPinataMistBlock_s (32 bytes): a block of mist, its vertex buffer first.
struct effectPinataMistBlock_s {
  Ptr<gpu::D3DVertexBuffer> vertexBuffer;  // +0x00 its points, four vertices each
  uint32_t pointCount;                     // +0x04 61
  float boundsMin[3];                      // +0x08 x, y, z: the block's square and its points' heights, with a margin
  float boundsMax[3];                      // +0x14
};

inline constexpr uint32_t kMistBlockCount = 49;

// effectPinataMist (1632 bytes): the morning mist.
struct effectPinataMist {
  effectBase base;
  uint8_t unknown_30[4];
  effectPinataMistBlock_s blocks[kMistBlockCount];
  Ptr<db::dbTexture_s> texture;
  float alpha;    // the weather sets it, 0 to 1
  uint32_t kill;
};

// effectPinataRainbow: a rainbow over the garden (the fields its decompiled functions use).
struct effectPinataRainbow {
  effectBase base;
  uint8_t unknown_30[4];
  Ptr<db::dbTexture_s> texture;
  Ptr<gpu::D3DVertexBuffer> vertexBuffer;
  mlVec offset;                // from the garden's centre
  float size;                  // the arc's, also its bounding radius (1000)
  float yaw;
  float startHour;
  float endHour;
  float alpha;
  float speed;                 // of the alpha, a second
  Ptr<obj::objInst_s> owner;   // told when it has faded out
};

// effectPinataReformParticle_s (24 bytes): a reform particle, its position and a drift.
struct effectPinataReformParticle_s {
  mlVec pos;
  mlVec drift;
};

inline constexpr uint32_t kReformBitParticles = 32;

// effectPinataReformBit_s (36 bytes): the entry of one of the avatar's scenegraph bits. The particles follow the
// entries in the same allocation.
struct effectPinataReformBit_s {
  Ptr<effectPinataReformParticle_s> particles;  // kReformBitParticles of them
  uint8_t unknown_04[12];
  mlVec position;
  float factorA;
  float factorB;
};

// effectPinataReform (108 bytes): the shafts and particles of a pinata reforming.
struct effectPinataReform {
  effectBase base;
  uint8_t unknown_30[4];
  Ptr<avatar::avatarInst_s> avatar;
  Ptr<db::dbTexture_s> textureA;
  Ptr<db::dbTexture_s> textureB;
  int32_t bitCount;                    // the avatar's scenegraph bits
  int32_t stage;
  Ptr<effectPinataReformBit_s> bits;
  int32_t particlesMade;
  int32_t shafts;                      // shown
  int32_t shaftsGrow;
  float spread;                        // of the particles
  float shaftScale;
  float phaseA;                        // two scrolling phases in [0, 1)
  float phaseB;
  Ptr<gpu::D3DVertexBuffer> vertexBuffer;
};

inline constexpr uint32_t kStingInnerPoints = 6;

// effectPinataSting: the flash of a sting, a bolt from the stinger to its target (the fields its decompiled
// functions use). Its bolt set up is shared with the unicorn heal.
struct effectPinataSting {
  effectBase base;
  uint8_t unknown_30[4];
  mlVec from;
  mlVec points[kStingInnerPoints];
  mlVec to;
  Ptr<db::dbTexture_s> texture;
  float timeLeft;
  float stray;    // how far the points stray
  float flicker;
  float width;
};

// effectPinataUnicornHeal: a unicorn's healing bolt (the fields its decompiled functions use).
struct effectPinataUnicornHeal {
  effectBase base;
  uint8_t unknown_30[4];
  uint32_t ended;
  Ptr<avatar::avatarInst_s> unicorn;
  Ptr<avatar::avatarInst_s> pinata;  // healed
};

// effectPinataVampireDrop_s (28 bytes): a tumbling model drawn from the victim to the vampire's mouth.
struct effectPinataVampireDrop_s {
  float along;   // how far along the way
  mlRot_s angles;
  mlRot_s spin;  // a second
};

inline constexpr uint32_t kVampireDropCount = 8;

// effectPinataVampire (312 bytes): a vampire pinata's bite.
struct effectPinataVampire {
  effectBase base;
  uint8_t unknown_30[4];
  Ptr<avatar::avatarInst_s> vampire;
  Ptr<avatar::avatarInst_s> victim;
  mlVec victimPos;  // its middle
  mlVec mouthPos;
  effectPinataVampireDrop_s drops[kVampireDropCount];
  Ptr<model::modelInst_s> model;  // each drop draws
};

// effectPinataWakePoint_s (20 bytes): a trail point behind a swimming pinata.
struct effectPinataWakePoint_s {
  mlVec pos;
  float size;      // of the ring
  int32_t marked;  // the pinata was swimming
};

inline constexpr uint32_t kWakePointCount = 16;

// effectPinataWake (476 bytes): an effectPerturbation fed a trail of points sampled behind a swimming pinata.
struct effectPinataWake {
  effectPerturbation perturbation;
  float sampleTime;   // toward the next point
  float scroll;       // of the texture
  effectPinataWakePoint_s points[kWakePointCount];
  float speed;        // of the pinata
  float speedTime;    // toward the next speed sample
  mlVec lastPos;      // at the last one
};

// ---------------------------------------------------------------------------------------------------------------------
// The next generation particle system
// ---------------------------------------------------------------------------------------------------------------------

// fxNextGenDynamics_s (112 bytes): what a particle starts with: its motion and hit testing (names proposed).
struct fxNextGenDynamics_s {
  mlVec pos;
  mlRot_s rot;
  mlVec prevPos;
  mlVec velocity;
  mlRot_s spin;
  uint8_t unknown_3C[12];
  float radius;        // of the hit sphere, times size
  float restitution;
  float spinKeep;      // the share of the spin a bounce keeps
  float size;          // the particle's (drawn, and scaling the hit sphere)
  float gravity;
  float drag;
  int32_t wrapCountdown;
  int32_t hitCountdown;
  uint32_t flags;      // kDynamics*
  uint8_t stopped;
  uint8_t misses;      // hit tests in a row that found nothing
  uint8_t pad_6E[2];
};

// The dynamics flags.
inline constexpr uint32_t kDynamicsTestGround = 0x1;
inline constexpr uint32_t kDynamicsFacePitch = 0x2;
inline constexpr uint32_t kDynamicsRandomSpin = 0x4;
inline constexpr uint32_t kDynamicsFaceYaw = 0x8;
inline constexpr uint32_t kDynamicsTestCamera = 0x10;
inline constexpr uint32_t kDynamicsGroundFlag = 0x20;
inline constexpr uint32_t kDynamicsSpinning = 0x40;
inline constexpr uint32_t kDynamicsDrag = 0x80;

// fxNextGenFade_s (68 bytes): a particle's colour fades: five channels (red, green, blue, alpha and a fifth), their
// targets and rates a second (names proposed).
inline constexpr uint32_t kFadeChannels = 5;

struct fxNextGenFade_s {
  float current[kFadeChannels];
  float target[kFadeChannels];
  float rate[kFadeChannels];
  uint32_t flags;      // kFade*
  int32_t countdown;   // to the next check for finished fades
};

inline constexpr uint32_t kFadeColour = 0x1;
inline constexpr uint32_t kFadeAlpha = 0x2;
inline constexpr uint32_t kFadeFifth = 0x4;

// fxNextGenParticle_s (372 bytes): a particle of an emitter.
struct fxNextGenParticle_s {
  fxNextGenDynamics_s dynamics;
  uint16_t flags;                   // kParticle*
  uint16_t state;                   // kParticleAlive while alive, else the next free particle
  int32_t hits;
  fxNextGenFade_s fade;
  float sizeRate;
  float sizeTarget;
  float scale;
  float life;
  float rangeLow;                   // the random range it last drew from, and the pick
  float rangeHigh;
  float rangePick;
  ml::mlVecWibble_s wibble;         // its value the per axis scale
  ml::mlFloatPingPong_s frameAnim;  // the texture frame
  float age;
  ml::mlVecPingPong_s rock;         // the rotation offsets
  Ptr<fxNextGenEmitter_s> emitter;
  Ptr<const fxNextGenOpCode_s> program;  // the cursor in its particle program
};

// The particle flags.
inline constexpr uint16_t kParticleWibbles = 0x1;
inline constexpr uint16_t kParticleRocks = 0x2;
inline constexpr uint16_t kParticleAnimates = 0x4;
inline constexpr uint16_t kParticleFinite = 0x8;

// The particle states: alive, killed by its program; else the index of the next free particle, 0xFFFF ends the list.
inline constexpr uint16_t kParticleAlive = 0xFFFE;
inline constexpr uint16_t kParticleKilled = 0xFFFD;
inline constexpr uint16_t kParticleNoNext = 0xFFFF;

// fxNextGenSfxUnit_s (84 bytes): the scene's sound unit an emitter plays its cue through (its position the emitter's
// base, kept each tick).
using fxNextGenSfxUnit_s = scene::sceneSfxUnit_s;

struct fxNextGenSceneWorkspace_s;

// fxNextGenEmitter_s: a particle emitter: this header, then room for maxParticles particles and one particle's bytes
// more (names proposed where the beta has none).
struct fxNextGenEmitter_s {
  Ptr<fxNextGenSceneWorkspace_s> workspace;
  uint16_t liveCount;
  int16_t maxParticles;
  int16_t killed;                 // particles its programs killed
  uint16_t freeList;              // the first free particle
  float spawnPeriod;              // seconds between spawns, or kPeriod*
  float timer;                    // to the next spawn
  float life;                     // left, kPeriodStopped for ever
  uint32_t burstPending;          // a burst spawns once while set
  uint32_t ticks;
  uint32_t flags;                 // kEmitter*
  mlVec basePos;                  // the attach point in the world
  mlVec boxMin;
  mlVec boxMax;
  mlVec centre;                   // this tick's spawn centre
  mlVec prevCentre;
  mlVec velocity;                 // of the centre, times the inherit share
  float inherit;                  // the share of the centre's velocity particles take
  mlRot_s rot;
  mlRot_s emitRot;                // the emission rotation
  mlRot_s emitRotRate;
  mlVec boxHalf;                  // the random box offset's half sizes
  mlVec offset;                   // from the attach point
  mlVec velocityOffset;
  mlRot_s orient;                 // the orientation
  mlRot_s orientRate;
  mlMtx44 matrix;                 // the orientation as a matrix
  uint32_t matrixDirty;
  uint32_t offscreen;             // set by the tick, cleared by the draw
  int32_t skipped;
  float scaleBase;
  float scaleVariance;
  float aspect;
  uint32_t blend;
  uint32_t distortionColour;
  float distortionStrength;
  Ptr<effectPerturbationEmitter> distortion;
  uint32_t specularColour;
  float specularPower;
  float maskRadius;
  float spriteParam3;
  float sizeScale;
  float rangeSquared;             // particles beyond it jump to the program's resume point
  Ptr<avatar::avatarInst_s> avatar;
  uint32_t attachMode;            // kAttach*
  uint32_t attachVolumeMask;
  Ptr<const avatar::avatarVolumeUnit_s> attachVolumeCursor;
  uint16_t attachLocatorId;
  uint8_t pad_162[2];
  Ptr<const db::dbLocatorUnit_s> attachLocatorCursor;
  int32_t attachBone;             // -1 for none
  uint32_t shape;                 // kShape*
  mlVec shapeSize;
  float shapeAngles[6];           // pitch start, yaw start, unused, pitch end, yaw end, unused
  uint8_t unknown_194[12];
  uint32_t velocityMode;          // kVelocity*
  float speedMin;
  float speedMax;
  mlRot_s sprayStart;             // the pitch, yaw and roll ranges' starts
  mlRot_s sprayEnd;
  Ptr<const fxNextGenOpCode_s> program;       // the particle program
  Ptr<const fxNextGenOpCode_s> scriptPause;   // the program's resume point, found once
  Ptr<const fxNextGenOpCode_s> childEmitter;  // the 7036 InsertEmitter child's emitter stream, and what it opens
  Ptr<const fxNextGenOpCode_s> childProgram;
  Ptr<db::dbTexture_s> childTexture;
  Ptr<db::dbTexture_s> childTexture2;
  int32_t childSlot;              // the child's slot handle, -1 for none
  int32_t childFailed;
  uint32_t held;
  Ptr<fxNextGenEmitter_s> parent;
  int32_t programOwned;           // opened here, not passed in
  int32_t textureShared;
  int32_t texture2Shared;
  uint32_t renderType;            // kRender*
  uint32_t zMode;
  Ptr<db::dbTexture_s> texture;
  Ptr<db::dbTexture_s> texture2;
  uint32_t frameCount;            // the texture's frames less one
  float frameRateMin;
  float frameRateMax;
  uint8_t frameFlags;             // kFrame*
  uint8_t pad_215[3];
  Ptr<model::modelInst_s> model;
  char hitCueA[128];
  char hitCueB[128];
  uint8_t unknown_31C[4];
  uint8_t hitFx[8];               // the aid of the effect a hit plays
  fxNextGenSfxUnit_s sfxUnit;
  // the particles follow, at +892
};

inline constexpr uint32_t kEmitterHeaderBytes = 1264;  // the header and the bytes past the last particle

// The particle at an index of an emitter.
inline fxNextGenParticle_s* EmitterParticle(fxNextGenEmitter_s* emitter, int32_t index) {
  return reinterpret_cast<fxNextGenParticle_s*>(reinterpret_cast<uint8_t*>(emitter) + sizeof(fxNextGenEmitter_s)) + index;
}

// The emitter flags.
inline constexpr uint32_t kEmitterRotateStart = 0x2;
inline constexpr uint32_t kEmitterShell = 0x4;          // spawn on the shape's shell only
inline constexpr uint32_t kEmitterDeleteWhenDone = 0x8;
inline constexpr uint32_t kEmitterBoxOffset = 0x10;
inline constexpr uint32_t kEmitterFaceCamera = 0x80;
inline constexpr uint32_t kEmitterVelocityNormal = 0x100;
inline constexpr uint32_t kEmitterSort = 0x200;
inline constexpr uint32_t kEmitterMask = 0x400;
inline constexpr uint32_t kEmitterScreenAligned = 0x800;
inline constexpr uint32_t kEmitterParticlesSpin = 0x1000;
inline constexpr uint32_t kEmitterRange = 0x2000;
inline constexpr uint32_t kEmitterSpins = 0x4000;
inline constexpr uint32_t kEmitterAlphaRevSubtract = 0x10000;
inline constexpr uint32_t kEmitterUnlit = 0x20000;
inline constexpr uint32_t kEmitterAlphaToMask = 0x40000;

// Spawn periods that are not a rate.
inline constexpr float kPeriodStopped = -1.0f;  // 0x820F5ABC
inline constexpr float kPeriodBurst = -2.0f;    // 0x82161104
inline constexpr float kPeriodSpecial = -3.0f;  // 0x821611BC

// What an emitter is attached to.
inline constexpr uint32_t kAttachVolume = 0;
inline constexpr uint32_t kAttachLocator = 1;
inline constexpr uint32_t kAttachBone = 2;

// The spawn shapes.
enum fxNextGenShape : uint32_t { kShapePoint, kShapeLine, kShapeXZEllipse, kShapeXZFrame, kShapeCuboid, kShapeEllipsoid, kShapeXTube };

// The velocity modes: none, away from the base, away from the centre, and the three sprays.
enum fxNextGenVelocityMode : uint32_t { kVelocityNone, kVelocityFromBase, kVelocityFromCentre, kVelocitySpray, kVelocitySprayTurned, kVelocitySprayFresh };

// The render types.
inline constexpr uint32_t kRenderDistortion = 4;
inline constexpr uint32_t kRenderTriangle = 6;
inline constexpr uint32_t kRenderModel = 7;

// The frame animation flags.
inline constexpr uint8_t kFrameRandomStart = 0x1;
inline constexpr uint8_t kFrameRandomWay = 0x8;
inline constexpr uint8_t kFrameStill = 0x10;

// fxNextGenAttachData_s: the user data of an emitter's runtime: what it is attached to (names proposed).
struct fxNextGenAttachData_s {
  uint32_t kind;                     // kAttach*
  Ptr<avatar::avatarInst_s> avatar;
  union {
    uint32_t volumeMask;
    uint16_t locatorId;
    int32_t boneIndex;               // -1 for none
  };
};

// fxNextGenEmitterGroup_s: one of the scene's emitter lists: its slots and the sort list it fills (names proposed).
struct fxNextGenSortEntry_s {
  Ptr<void> item;  // an emitter or a particle
  float distanceSquared;
};

struct fxNextGenEmitterGroup_s {
  int32_t count;
  Ptr<Ptr<fxNextGenEmitter_s>> slots;   // 0 for a free slot
  Ptr<fxNextGenSortEntry_s> sorted;
};

inline constexpr uint32_t kEmitterLists = 6;  // three, then the second set

// fxNextGenSceneWorkspace_s: the scene's emitters (scene + 3072; names proposed).
struct fxNextGenSceneWorkspace_s {
  Ptr<fxNextGenEmitterGroup_s> lists[kEmitterLists];
  int32_t lastHandle;  // the slot handle of the emitter last made, -1 for none
  Ptr<app::appScene_s> scene;
};

// fxNextGenLastHit_s: the last hit a particle's dynamics found (the guest's 0x82C3AEF4; names proposed).
struct fxNextGenLastHit_s {
  uint32_t kind;       // kHit*
  uint8_t surface;     // the surface byte the ground test reported
  uint8_t pad_05[3];
  uint32_t surfaceFlags;
  mlVec normal;
};

inline constexpr uint32_t kHitNone = 0;
inline constexpr uint32_t kHitGround = 1;
inline constexpr uint32_t kHitCamera = 2;
inline constexpr uint32_t kHitBounces = 0x8;  // the surface flag that scales the bounce

// The particle sort list (g_fxParticleSortList, 0x82C3AF10): 512 entries of a particle and its squared distance.
inline constexpr uint32_t kParticleSortEntries = 512;

struct fxNextGenParticleSortList_s {
  fxNextGenSortEntry_s entries[kParticleSortEntries];
};

static_assert(sizeof(effectDisintegrateParticle_s) == 0x18 && sizeof(effectPinataEvolveSpark_s) == 0x10 && sizeof(effectPinataReformParticle_s) == 0x18);
static_assert(sizeof(effectPinataVampireDrop_s) == 0x1C && sizeof(effectPinataWakePoint_s) == 0x14 && sizeof(fxNextGenDynamics_s) == 0x70);
static_assert(sizeof(fxNextGenFade_s) == 0x44 && sizeof(fxNextGenLastHit_s) == 0x18);

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(effectFuncs_s) == 0x14 && sizeof(effectBase) == 0x30 && sizeof(effectMsgAvatar_s) == 0x8);
static_assert(sizeof(effectDisintegrate) == 55396 && offsetof(effectDisintegrate, velocity) == 0xD844 && offsetof(effectDisintegrate, callback) == 0xD860);
static_assert(sizeof(effectElectricityBolt_s) == 0x70 && sizeof(effectElectricity) == 14412 && offsetof(effectElectricity, oldest) == 0x3844);
static_assert(sizeof(effectPerturbation) == 128 && offsetof(effectPerturbation, actor) == 0x78 && sizeof(effectPerturbationEmitter) == 60);
static_assert(sizeof(effectScreenBlur) == 0x50 && offsetof(effectStarFlare, time) == 0x40 && offsetof(effectPinataCrocodileTears, first) == 0x6C);
static_assert(offsetof(effectPinataDarkenGround, strong) == 0x4C && sizeof(effectPinataEvolve) == 1684 && sizeof(effectPinataMist) == 1632);
static_assert(offsetof(effectPinataMist, texture) == 1620 && offsetof(effectPinataRainbow, owner) == 0x60 && sizeof(effectPinataReformBit_s) == 36);
static_assert(sizeof(effectPinataReform) == 108 && offsetof(effectPinataSting, width) == 0xA4 && offsetof(effectPinataUnicornHeal, pinata) == 0x3C);
static_assert(sizeof(effectPinataVampire) == 312 && sizeof(effectPinataWake) == 476 && offsetof(effectPinataWake, speed) == 0x1C8);
static_assert(sizeof(fxNextGenParticle_s) == 372 && offsetof(fxNextGenParticle_s, fade) == 120 && offsetof(fxNextGenParticle_s, wibble) == 216);
static_assert(offsetof(fxNextGenParticle_s, frameAnim) == 280 && offsetof(fxNextGenParticle_s, rock) == 304 && offsetof(fxNextGenParticle_s, emitter) == 364);
static_assert(sizeof(fxNextGenEmitter_s) == 892 && offsetof(fxNextGenEmitter_s, matrix) == 208 && offsetof(fxNextGenEmitter_s, distortion) == 308);
static_assert(offsetof(fxNextGenEmitter_s, avatar) == 336 && offsetof(fxNextGenEmitter_s, shape) == 364 && offsetof(fxNextGenEmitter_s, velocityMode) == 416);
static_assert(offsetof(fxNextGenEmitter_s, program) == 452 && offsetof(fxNextGenEmitter_s, childSlot) == 476 && offsetof(fxNextGenEmitter_s, renderType) == 504);
static_assert(offsetof(fxNextGenEmitter_s, model) == 536 && offsetof(fxNextGenEmitter_s, hitFx) == 800 && offsetof(fxNextGenEmitter_s, sfxUnit) == 808);
static_assert(sizeof(fxNextGenSfxUnit_s) == 0x54 && sizeof(fxNextGenAttachData_s) == 12 && sizeof(fxNextGenSortEntry_s) == 8 && sizeof(fxNextGenEmitterGroup_s) == 12);
static_assert(sizeof(fxNextGenSceneWorkspace_s) == 32 && sizeof(fxNextGenParticleSortList_s) == 4096);
#endif

}  // namespace detip::native::fx
