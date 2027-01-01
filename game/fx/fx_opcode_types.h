#pragma once

// fx, native: the records of the fx emitter and fx particle assets (aid_fxemitter_<name>, aid_fxparticle_<name>), the
// opcode streams an emitter is built from and a particle runs (docs/re/fx_assets.md 3 to 5). Built by the fxemitter and
// fxparticle loaders (assets/loaders/fxemitter.cpp, fxparticle.cpp) from content/fxemitter/<name>.json and
// content/fxparticle/<name>.json, written by the installer's converters of the same names (docs/native_install.md 10.4).
//
// The data assetManOpen gives for either asset is its first record: one block of fxNextGenOpCode_s records in the
// stream's order, the General_End record last. A record is one fixed size: its opcode (common.opCodeEnum) and a union of
// the opcode's structure, so the next record is the next element (fxNextGenOpCodeNext) and nothing steps by the opcode
// table's sizes. A reader switches on the opcode and reads the members of that opcode's structure.
//
// Every name is the beta PDB's (PinataParadiseR.pdb): the opcodes are its opCode enum, the structures its
// opCode_<group>_<name>_Structure_s with their members. The beta's records began with a sizeOf word, which the retail
// streams dropped; it is not kept. Where the beta held an asset as 128 bytes of text (assetId_s), the retail record holds
// its 64 bit aid, kept here as the eight bytes every native module keeps one in (big endian, its type in the top 7 bits
// of the first byte). The beta's nested structures without a name (a range's min and max, a colour's r, g and b) are
// given proposed names here; their members keep the PDB's.
//
// Only the opcodes the fx assets use have a structure: General_End, the 37 particle opcodes and the 27 emitter opcodes.
// General 3 to 5, RunTime and Debug_Tester records have no layout known (no asset holds one; docs/re/fx_assets.md 11)
// and are refused by the converters and the loaders.

#include <cstdint>

#include "game/ml/ml_types.h"
#include "ml/ml_types.h"

namespace detip::native::fx {

// The opcodes (the PDB's opCode enum, an unnamed enum there).
enum opCodeEnum_e : int32_t {
  opCode_None = 0,
  opCode_General_MIN = 1,
  opCode_General_End = 2,
  opCode_General_ExitIfNot1InX = 3,
  opCode_General_SetNearFar = 4,
  opCode_General_ExecAsset = 5,
  opCode_General_MAX = 6,
  opCode_RunTime_MIN = 2000,
  opCode_RunTime_MAX = 2004,
  opCode_Debug_Tester_MIN = 4000,
  opCode_Debug_Tester_MAX = 4009,
  opCode_Particle_MIN = 7000,
  opCode_Particle_SetRGBA = 7001,
  opCode_Particle_SetRGBARange = 7002,
  opCode_Particle_SetGravity = 7003,
  opCode_Particle_SetGravityRange = 7004,
  opCode_Particle_Initialise = 7005,
  opCode_Particle_ScriptPause = 7006,
  opCode_Particle_Die = 7007,
  opCode_Particle_Disable = 7008,
  opCode_Particle_SetFadeAlpha = 7009,
  opCode_Particle_SetFadeRGB = 7010,
  opCode_Particle_SetMaxLifeTime = 7011,
  opCode_Particle_SetMaxLifeTimeRange = 7012,
  opCode_Particle_Set2DSpin = 7013,
  opCode_Particle_Set2DSpinRange = 7014,
  opCode_Particle_SetScale = 7015,
  opCode_Particle_SetScaleRange = 7016,
  opCode_Particle_SetFadeScale = 7017,
  opCode_Particle_SetPYRWithVelocity = 7018,
  opCode_Particle_SetHitParameters = 7019,
  opCode_Particle_SetWibble = 7020,
  opCode_Particle_End = 7021,
  opCode_Particle_SetDelay = 7022,
  opCode_Particle_SetSpinRange = 7023,
  opCode_Particle_SetHitVelocityScale = 7024,
  opCode_Particle_SetRandomHitSpin = 7025,
  opCode_Particle_SetDrag = 7026,
  opCode_Particle_SetRock = 7027,
  opCode_Particle_OnHit_DebugPrint = 7028,
  opCode_Particle_OnHit_ExecAsset = 7029,
  opCode_Particle_OnHit_InsertCheapSplat = 7030,
  opCode_Particle_OnHit_InsertWarp = 7031,
  opCode_Particle_OnHit_Bounce = 7032,
  opCode_Particle_OnHit_PlayCue = 7033,
  opCode_Particle_OnHit_Die = 7034,
  opCode_Particle_OnHit_PlayFootStep = 7035,
  opCode_Particle_OnHit_InsertEmitter = 7036,
  opCode_Particle_OnHit_InsertRumble = 7037,
  opCode_Particle_MAX = 7038,
  opCode_Emitter_MIN = 8000,
  opCode_Emitter_SetPrimitivePoint = 8001,
  opCode_Emitter_SetPrimitiveLine = 8002,
  opCode_Emitter_SetPrimitiveCircle = 8003,
  opCode_Emitter_SetPrimitiveEllipse = 8004,
  opCode_Emitter_SetPrimitiveFrame = 8005,
  opCode_Emitter_SetPrimitiveCuboid = 8006,
  opCode_Emitter_SetPrimitiveSphere = 8007,
  opCode_Emitter_SetPrimitiveEllipsoid = 8008,
  opCode_Emitter_SetPrimitiveTube = 8009,
  opCode_Emitter_SetPrimitivePYR = 8010,
  opCode_Emitter_SetPrimitiveSpin = 8011,
  opCode_Emitter_SetPrimitiveOffset = 8012,
  opCode_Emitter_SetBasePYR = 8013,
  opCode_Emitter_SetBaseSpin = 8014,
  opCode_Emitter_SetDraw25D = 8015,
  opCode_Emitter_SetDrawPrimitive = 8016,
  opCode_Emitter_Create = 8017,
  opCode_Emitter_SetReleaseRate = 8018,
  opCode_Emitter_SetLifeTime = 8019,
  opCode_Emitter_SetParticle = 8020,
  opCode_Emitter_SetHitSfx = 8021,
  opCode_Emitter_SetHitFx = 8022,
  opCode_Emitter_SetVelocityFromCentre = 8023,
  opCode_Emitter_SetVelocitySpray = 8024,
  opCode_Emitter_SetJitter = 8025,
  opCode_Emitter_SetDrawModel = 8026,
  opCode_Emitter_SetScaleVariation = 8027,
  opCode_Emitter_MAX = 8028,
};

inline constexpr uint32_t kOpCodeAidBytes = 8;   // a retail record's assetId_s: the 64 bit aid
inline constexpr uint32_t kOpCodeCueBytes = 128;  // audioCueId_s: a cue's name
inline constexpr uint32_t kOpCodeDebugTextBytes = 64;

// opCode_Common_Structure_s: what every record starts with.
struct opCode_Common_Structure_s {
  int32_t opCodeEnum;  // opCodeEnum_e
};

// The PDB's nested structures without a name (names proposed).
struct opCodeRange_s {  // a range: min and max
  float min;
  float max;
};
struct opCodeSizeXZ_s {  // a frame's size across x and z
  float x;
  float z;
};
struct opCodeRGB_s {  // a colour without alpha, bytes
  uint8_t r;
  uint8_t g;
  uint8_t b;
};
struct opCodeVecRange_s {  // a wibble's scale range per axis
  ml::mlVec min;
  ml::mlVec max;
};
struct opCodeRotRange_s {  // a rock's angle range per axis
  ml::mlRot_s min;
  ml::mlRot_s max;
};
struct opCodeDirection_s {  // a spray's pitch, yaw and roll ranges, degrees
  opCodeRange_s pitch;
  opCodeRange_s yaw;
  opCodeRange_s roll;
};

// ---- The records with no data ----

// General_End (the stream's end), Emitter_SetPrimitivePoint, Particle_Initialise, Particle_Die, Particle_Disable,
// Particle_SetRandomHitSpin: the opcode alone.
struct opCode_Only_Structure_s {
  opCode_Common_Structure_s common;
};

// ---- Particle program records (fx particle assets; fxNextGenParticleOpcodeExec, meOnHit) ----

struct opCode_Particle_SetRGBA_Structure_s {
  opCode_Common_Structure_s common;
  ml::mlColour_s rgba;
  uint8_t blend;  // the fifth channel
};
struct opCode_Particle_SetRGBARange_Structure_s {
  opCode_Common_Structure_s common;
  ml::mlColour_s min;
  ml::mlColour_s max;
  uint8_t minBlend;
  uint8_t maxBlend;
};
struct opCode_Particle_SetGravity_Structure_s {
  opCode_Common_Structure_s common;
  float gravity;
};
struct opCode_Particle_SetGravityRange_Structure_s {
  opCode_Common_Structure_s common;
  float min;
  float max;
};
struct opCode_Particle_ScriptPause_Structure_s {
  opCode_Common_Structure_s common;
  int32_t condition;  // the wait: falling, falling fast, fading, third hit, first hit, delay over (0 to 5)
};
struct opCode_Particle_SetFadeAlpha_Structure_s {
  opCode_Common_Structure_s common;
  uint8_t target;
  uint8_t blend;  // read by nothing
  float timeMin;
  float timeMax;
};
struct opCode_Particle_SetFadeRGB_Structure_s {
  opCode_Common_Structure_s common;
  opCodeRGB_s target;
  float timeMin;
  float timeMax;
};
struct opCode_Particle_SetMaxLifeTime_Structure_s {
  opCode_Common_Structure_s common;
  float time;
};
struct opCode_Particle_SetMaxLifeTimeRange_Structure_s {
  opCode_Common_Structure_s common;
  float minTime;
  float maxTime;
};
struct opCode_Particle_Set2DSpin_Structure_s {
  opCode_Common_Structure_s common;
  float spin;  // degrees a second
};
struct opCode_Particle_Set2DSpinRange_Structure_s {
  opCode_Common_Structure_s common;
  float minSpin;
  float maxSpin;
};
struct opCode_Particle_SetScale_Structure_s {
  opCode_Common_Structure_s common;
  float scale;
};
struct opCode_Particle_SetScaleRange_Structure_s {
  opCode_Common_Structure_s common;
  float minScale;
  float maxScale;
};
struct opCode_Particle_SetFadeScale_Structure_s {
  opCode_Common_Structure_s common;
  float scale;
  float timeMin;
  float timeMax;
};
struct opCode_Particle_SetPYRWithVelocity_Structure_s {
  opCode_Common_Structure_s common;
  int32_t pitch;
  int32_t yaw;
};
struct opCode_Particle_SetHitParameters_Structure_s {
  opCode_Common_Structure_s common;
  float hitRadius;
};
struct opCode_Particle_SetWibble_Structure_s {
  opCode_Common_Structure_s common;
  opCodeVecRange_s scale;
  int32_t randomPhase;
  ml::mlVec phase;  // degrees
  ml::mlVec rate;   // degrees a second
};
struct opCode_Particle_End_Structure_s {
  opCode_Common_Structure_s common;
  uint32_t mode;  // 0 disabled (never reused), 1 dies (its slot freed)
};
struct opCode_Particle_SetDelay_Structure_s {
  opCode_Common_Structure_s common;
  float minSeconds;
  float maxSeconds;
};
struct opCode_Particle_SetSpinRange_Structure_s {
  opCode_Common_Structure_s common;
  ml::mlVec minSpin;  // pitch, yaw, roll in degrees a second
  ml::mlVec maxSpin;
};
struct opCode_Particle_SetHitVelocityScale_Structure_s {
  opCode_Common_Structure_s common;
  float velScaleDamping;
  float spinScaleDamping;  // retail writes it to the size
};
struct opCode_Particle_SetDrag_Structure_s {
  opCode_Common_Structure_s common;
  float drag;
};
struct opCode_Particle_SetRock_Structure_s {
  opCode_Common_Structure_s common;
  opCodeRotRange_s rock;  // radians
  int32_t randomPhase;
  ml::mlRot_s phase;
  ml::mlRot_s rate;       // radians a second
};

// The OnHit records: which hits of the particle they answer (minHit <= hits < maxHit, every hit for minHit 0) and the
// chance they act. useAStarHits is always set in the game data; its reader was not found.
struct opCode_Particle_OnHit_DebugPrint_Structure_s {
  opCode_Common_Structure_s common;
  int32_t useAStarHits;
  char text[kOpCodeDebugTextBytes];
};
struct opCode_Particle_OnHit_ExecAsset_Structure_s {
  opCode_Common_Structure_s common;
  int32_t useAStarHits;
  uint32_t minHit;
  uint32_t maxHit;
  float randomChance;
  uint8_t asset[kOpCodeAidBytes];  // the fx emitter played at the hit
  int32_t passOnVelocityYaw;
  int32_t particleEnd;
};
struct opCode_Particle_OnHit_InsertCheapSplat_Structure_s {
  opCode_Common_Structure_s common;
  int32_t useAStarHits;
  uint8_t hitMask;
  uint32_t minHit;
  uint32_t maxHit;
  float randomChance;
  int32_t particleEnd;
  int32_t splatIndex;
};
struct opCode_Particle_OnHit_InsertWarp_Structure_s {
  opCode_Common_Structure_s common;
  int32_t useAStarHits;
  uint32_t minHit;
  uint32_t maxHit;
  float randomChance;
  int32_t particleEnd;
};
struct opCode_Particle_OnHit_Bounce_Structure_s {
  opCode_Common_Structure_s common;
  int32_t useAStarHits;
  uint32_t minHit;
  uint32_t maxHit;
  float randomChance;
  float velocityScale;
  float spinScale;
  float rockerScale;
  int32_t randomHitSpin;
};
struct opCode_Particle_OnHit_PlayCue_Structure_s {
  opCode_Common_Structure_s common;
  int32_t useAStarHits;
  uint32_t minHit;
  uint32_t maxHit;
  float randomChance;
  char cue[kOpCodeCueBytes];
};
struct opCode_Particle_OnHit_Die_Structure_s {
  opCode_Common_Structure_s common;
  int32_t useAStarHits;
  uint32_t hit;  // from this hit on
  float randomChance;
};
struct opCode_Particle_OnHit_PlayFootStep_Structure_s {
  opCode_Common_Structure_s common;
  int32_t useAStarHits;
  uint32_t minHit;
  uint32_t maxHit;
  float randomChance;
};
struct opCode_Particle_OnHit_InsertEmitter_Structure_s {
  opCode_Common_Structure_s common;
  int32_t useAStarHits;
  uint32_t minHit;
  uint32_t maxHit;
  float randomChance;
  uint8_t asset[kOpCodeAidBytes];  // the child fx emitter, preloaded by the emitter
  int32_t passOnVelocityYaw;
  int32_t particleEnd;
};
struct opCode_Particle_OnHit_InsertRumble_Structure_s {
  opCode_Common_Structure_s common;
  int32_t useAStarHits;
  uint32_t minHit;
  uint32_t maxHit;
  float randomChance;
  uint8_t rumbleAid[kOpCodeAidBytes];  // an fx rumble
  int32_t particleEnd;
};

// ---- Emitter records (fx emitter assets; fxNextGenEmitterOpcodeReExecEmitter) ----

struct opCode_Emitter_SetPrimitiveLine_Structure_s {
  opCode_Common_Structure_s common;
  float length;
};
struct opCode_Emitter_SetPrimitiveCircle_Structure_s {
  opCode_Common_Structure_s common;
  int32_t surfaceOnly;
  float diameter;
  opCodeRange_s yawRange;  // degrees
};
struct opCode_Emitter_SetPrimitiveEllipse_Structure_s {
  opCode_Common_Structure_s common;
  int32_t surfaceOnly;
  opCodeRange_s diameter;  // min across x, max across z
  opCodeRange_s yawRange;
};
struct opCode_Emitter_SetPrimitiveFrame_Structure_s {
  opCode_Common_Structure_s common;
  int32_t surfaceOnly;
  int32_t velocityFromCentre;  // read by nothing
  opCodeSizeXZ_s size;
};
struct opCode_Emitter_SetPrimitiveCuboid_Structure_s {
  opCode_Common_Structure_s common;
  int32_t surfaceOnly;
  ml::mlVec size;
};
struct opCode_Emitter_SetPrimitiveSphere_Structure_s {
  opCode_Common_Structure_s common;
  int32_t surfaceOnly;
  float diameter;
  opCodeRange_s yawRange;
  opCodeRange_s pitchRange;
};
struct opCode_Emitter_SetPrimitiveEllipsoid_Structure_s {
  opCode_Common_Structure_s common;
  int32_t surfaceOnly;
  ml::mlVec size;
  opCodeRange_s yawRange;
  opCodeRange_s pitchRange;
};
struct opCode_Emitter_SetPrimitiveTube_Structure_s {
  opCode_Common_Structure_s common;
  int32_t surfaceOnly;
  ml::mlVec size;
  opCodeRange_s pitchRange;
};
// SetPrimitivePYR, SetPrimitiveSpin, SetBasePYR and SetBaseSpin: three angles in degrees (a second).
struct opCode_Emitter_SetPYR_Structure_s {
  opCode_Common_Structure_s common;
  ml::mlRot_s pyr;
};
using opCode_Emitter_SetPrimitivePYR_Structure_s = opCode_Emitter_SetPYR_Structure_s;
using opCode_Emitter_SetPrimitiveSpin_Structure_s = opCode_Emitter_SetPYR_Structure_s;
using opCode_Emitter_SetBasePYR_Structure_s = opCode_Emitter_SetPYR_Structure_s;
using opCode_Emitter_SetBaseSpin_Structure_s = opCode_Emitter_SetPYR_Structure_s;
struct opCode_Emitter_SetPrimitiveOffset_Structure_s {
  opCode_Common_Structure_s common;
  ml::mlVec offset;
};
struct opCode_Emitter_SetDraw25D_Structure_s {
  opCode_Common_Structure_s common;
  uint8_t aid[kOpCodeAidBytes];        // a texture, or a model
  uint8_t normalAid[kOpCodeAidBytes];  // a second texture: a normal map, or a mask
  int32_t isPerturbation;
  int32_t zMode;
  int32_t mode;                        // the frame animation: once, loop, ping pong, none
  float framesPerSec;
  float framesPerSecVariation;         // percent
  int32_t random1stFrame;
  int32_t flatToCamera;                // billboarded
  int32_t normalFromVelocity;
  int32_t blendMode;
  int32_t depthSort;
  ml::mlColour_s specularColour;
  float specularSharpness;
  float perturbationAmount;
  ml::mlColour_s perturbationHlTint;
  int32_t spatialTexturing;            // the second texture is a mask
  float spatialDist1;                  // the mask's radius
  float spatialDist2;                  // read by nothing in the fx code
  int32_t dontDesaturate;              // alpha blended REVSUBTRACT
  int32_t unlit;
  int32_t alphaToCoverage;
};
struct opCode_Emitter_SetDrawPrimitive_Structure_s {
  opCode_Common_Structure_s common;
  int32_t type;  // the render type
};
struct opCode_Emitter_Create_Structure_s {
  opCode_Common_Structure_s common;
  uint8_t typeId;                          // the emitter list, 0 to 2
  uint16_t maxParticles;
  uint8_t particleAid[kOpCodeAidBytes];    // the fx particle
  char sfxCue[kOpCodeCueBytes];            // played while it emits; empty for none
  int32_t faceCamera;
  float widthHeightRatio;
};
struct opCode_Emitter_SetReleaseRate_Structure_s {
  opCode_Common_Structure_s common;
  float rate;  // particles a second
  int32_t instant;  // a burst
};
struct opCode_Emitter_SetLifeTime_Structure_s {
  opCode_Common_Structure_s common;
  float lifeTime;
  int32_t forever;
};
struct opCode_Emitter_SetParticle_Structure_s {
  opCode_Common_Structure_s common;
  uint8_t particleAid[kOpCodeAidBytes];
};
struct opCode_Emitter_SetHitSfx_Structure_s {
  opCode_Common_Structure_s common;
  char smallParticleCue[kOpCodeCueBytes];
  char largeParticleCue[kOpCodeCueBytes];
};
struct opCode_Emitter_SetHitFx_Structure_s {
  opCode_Common_Structure_s common;
  uint8_t emitterAid[kOpCodeAidBytes];
};
struct opCode_Emitter_SetVelocityFromCentre_Structure_s {
  opCode_Common_Structure_s common;
  int32_t whichCentre;  // 0 the base, 1 the centre
  opCodeRange_s velocity;
  float inheritedVelocityScalar;
};
struct opCode_Emitter_SetVelocitySpray_Structure_s {
  opCode_Common_Structure_s common;
  int32_t whichAxis;            // the velocity mode
  opCodeRange_s velocity;       // the speed range
  float inheritedVelocityScalar;
  opCodeDirection_s direction;  // degrees
  ml::mlRot_s boundRate;        // the orientation's spin, radians a second
  ml::mlRot_s boundPhase;       // the orientation, radians
  int32_t boundPhaseAdd;        // the orientation added to the facing
  int32_t form;                 // the spawn shape
  ml::mlVec size;
  ml::mlRot_s formMin;          // the shape's pitch and yaw range starts (radians; r unread)
  ml::mlRot_s formMax;
  int32_t surfaceOnly;
  int32_t velFromCentre;
};
struct opCode_Emitter_SetJitter_Structure_s {
  opCode_Common_Structure_s common;
  ml::mlVec range;
};
struct opCode_Emitter_SetDrawModel_Structure_s {
  opCode_Common_Structure_s common;
  uint8_t aid[kOpCodeAidBytes];
};
struct opCode_Emitter_SetScaleVariation_Structure_s {
  opCode_Common_Structure_s common;
  float scaleGlobal;
  float scaleVariation;
};

// fxNextGenOpCode_s: one record of an fx stream, its opcode first (name proposed: the beta had no such union; its
// streams were records of their own sizes, each with its sizeOf).
struct fxNextGenOpCode_s {
  union {
    opCode_Common_Structure_s common;
    opCode_Only_Structure_s only;
    opCode_Particle_SetRGBA_Structure_s particleSetRGBA;
    opCode_Particle_SetRGBARange_Structure_s particleSetRGBARange;
    opCode_Particle_SetGravity_Structure_s particleSetGravity;
    opCode_Particle_SetGravityRange_Structure_s particleSetGravityRange;
    opCode_Particle_ScriptPause_Structure_s particleScriptPause;
    opCode_Particle_SetFadeAlpha_Structure_s particleSetFadeAlpha;
    opCode_Particle_SetFadeRGB_Structure_s particleSetFadeRGB;
    opCode_Particle_SetMaxLifeTime_Structure_s particleSetMaxLifeTime;
    opCode_Particle_SetMaxLifeTimeRange_Structure_s particleSetMaxLifeTimeRange;
    opCode_Particle_Set2DSpin_Structure_s particleSet2DSpin;
    opCode_Particle_Set2DSpinRange_Structure_s particleSet2DSpinRange;
    opCode_Particle_SetScale_Structure_s particleSetScale;
    opCode_Particle_SetScaleRange_Structure_s particleSetScaleRange;
    opCode_Particle_SetFadeScale_Structure_s particleSetFadeScale;
    opCode_Particle_SetPYRWithVelocity_Structure_s particleSetPYRWithVelocity;
    opCode_Particle_SetHitParameters_Structure_s particleSetHitParameters;
    opCode_Particle_SetWibble_Structure_s particleSetWibble;
    opCode_Particle_End_Structure_s particleEnd;
    opCode_Particle_SetDelay_Structure_s particleSetDelay;
    opCode_Particle_SetSpinRange_Structure_s particleSetSpinRange;
    opCode_Particle_SetHitVelocityScale_Structure_s particleSetHitVelocityScale;
    opCode_Particle_SetDrag_Structure_s particleSetDrag;
    opCode_Particle_SetRock_Structure_s particleSetRock;
    opCode_Particle_OnHit_DebugPrint_Structure_s particleOnHitDebugPrint;
    opCode_Particle_OnHit_ExecAsset_Structure_s particleOnHitExecAsset;
    opCode_Particle_OnHit_InsertCheapSplat_Structure_s particleOnHitInsertCheapSplat;
    opCode_Particle_OnHit_InsertWarp_Structure_s particleOnHitInsertWarp;
    opCode_Particle_OnHit_Bounce_Structure_s particleOnHitBounce;
    opCode_Particle_OnHit_PlayCue_Structure_s particleOnHitPlayCue;
    opCode_Particle_OnHit_Die_Structure_s particleOnHitDie;
    opCode_Particle_OnHit_PlayFootStep_Structure_s particleOnHitPlayFootStep;
    opCode_Particle_OnHit_InsertEmitter_Structure_s particleOnHitInsertEmitter;
    opCode_Particle_OnHit_InsertRumble_Structure_s particleOnHitInsertRumble;
    opCode_Emitter_SetPrimitiveLine_Structure_s emitterSetPrimitiveLine;
    opCode_Emitter_SetPrimitiveCircle_Structure_s emitterSetPrimitiveCircle;
    opCode_Emitter_SetPrimitiveEllipse_Structure_s emitterSetPrimitiveEllipse;
    opCode_Emitter_SetPrimitiveFrame_Structure_s emitterSetPrimitiveFrame;
    opCode_Emitter_SetPrimitiveCuboid_Structure_s emitterSetPrimitiveCuboid;
    opCode_Emitter_SetPrimitiveSphere_Structure_s emitterSetPrimitiveSphere;
    opCode_Emitter_SetPrimitiveEllipsoid_Structure_s emitterSetPrimitiveEllipsoid;
    opCode_Emitter_SetPrimitiveTube_Structure_s emitterSetPrimitiveTube;
    opCode_Emitter_SetPYR_Structure_s emitterSetPYR;  // SetPrimitivePYR, SetPrimitiveSpin, SetBasePYR, SetBaseSpin
    opCode_Emitter_SetPrimitiveOffset_Structure_s emitterSetPrimitiveOffset;
    opCode_Emitter_SetDraw25D_Structure_s emitterSetDraw25D;
    opCode_Emitter_SetDrawPrimitive_Structure_s emitterSetDrawPrimitive;
    opCode_Emitter_Create_Structure_s emitterCreate;
    opCode_Emitter_SetReleaseRate_Structure_s emitterSetReleaseRate;
    opCode_Emitter_SetLifeTime_Structure_s emitterSetLifeTime;
    opCode_Emitter_SetParticle_Structure_s emitterSetParticle;
    opCode_Emitter_SetHitSfx_Structure_s emitterSetHitSfx;
    opCode_Emitter_SetHitFx_Structure_s emitterSetHitFx;
    opCode_Emitter_SetVelocityFromCentre_Structure_s emitterSetVelocityFromCentre;
    opCode_Emitter_SetVelocitySpray_Structure_s emitterSetVelocitySpray;
    opCode_Emitter_SetJitter_Structure_s emitterSetJitter;
    opCode_Emitter_SetDrawModel_Structure_s emitterSetDrawModel;
    opCode_Emitter_SetScaleVariation_Structure_s emitterSetScaleVariation;
  };
};

// The record after this one in its stream.
inline const fxNextGenOpCode_s* fxNextGenOpCodeNext(const fxNextGenOpCode_s* op) {
  return op + 1;
}

}  // namespace detip::native::fx
