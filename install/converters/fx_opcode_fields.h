#pragma once

// What the fxemitter and fxparticle converters share (docs/native_install.md 10.4, docs/re/fx_assets.md 3 to 5): the
// opcode table of the fx streams, each opcode's record as its fields by the beta PDB's names, and the conversion of a
// stream into its json, content/<type>/<name>.json.
//
// An fx emitter or fx particle asset is the only asset of a plain caff: one .data section, no relocations, big endian.
// It is a stream of records, each an opcode word and the opcode's fields, exactly the size the game's opcode table
// (0x821096D0) gives the opcode, ending with the General_End record. The beta's records were its
// opCode_<group>_<name>_Structure_s with a sizeOf word first; the retail records dropped that word, hold an asset as its
// 64 bit aid (8 bytes, on an 8 byte boundary, so a zero word before some) and pad to 8 bytes. Each field here is a member
// of the beta's structure by its name; a member of one of the beta's nested structures is named by its path
// ("yawRange.min") and written as a nested object. Every byte no field holds must be zero (checked over all 962 retail
// streams), so nothing of a stream is left behind.
//
//   {"asset": "aid_fxemitter_common_demo_confettibomb", "aid": "34e0996224cf5b72", "opCodes": [
//    {"opCodeEnum": "Emitter_Create", "typeId": 0, "maxParticles": 255, "particleAid": "aid_fxparticle_common_demo_confettibomb", "sfxCue": "", "faceCamera": 0, "widthHeightRatio": 1},
//    ...
//    {"opCodeEnum": "General_End"}
//   ]}
//
// The opcode is written as its name without "opCode_". An aid is its asset's name (16 hex digits for one no asset has,
// empty for none), a cue its text, a colour its four bytes r, g, b, a. Refused: an opcode the table lacks, one of the
// table whose layout is not known (General 3 to 5, RunTime, Debug_Tester: no asset holds one), a record that runs past
// the asset, a byte no field holds that is not zero, text without its zero, a stream that does not end with exactly
// one General_End at the asset's end.

#include <cstdint>
#include <format>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "install/asset_reader.h"
#include "install/converters/converter.h"
#include "install/converters/record_fields.h"

namespace detip::install::fxopcodes {

using fields::Field;
using fields::Json;
using fields::Scalar;

// An opcode of the game's table: its number, its name without "opCode_", its record's size, and its fields (none known:
// `known` false).
struct OpCode {
  int32_t opcode;
  std::string_view name;
  uint32_t size;
  std::span<const Field> fields;
  bool known = true;
};

// The fields of each record, at their retail offsets (the opcode word at +0 is every record's).
constexpr Field kParticleSetRGBA[] = {{"rgba.r", Scalar::kU8, 4}, {"rgba.g", Scalar::kU8, 5}, {"rgba.b", Scalar::kU8, 6}, {"rgba.a", Scalar::kU8, 7}, {"blend", Scalar::kU8, 8}};
constexpr Field kParticleSetRGBARange[] = {
    {"min.r", Scalar::kU8, 4}, {"min.g", Scalar::kU8, 5}, {"min.b", Scalar::kU8, 6}, {"min.a", Scalar::kU8, 7},
    {"max.r", Scalar::kU8, 8}, {"max.g", Scalar::kU8, 9}, {"max.b", Scalar::kU8, 10}, {"max.a", Scalar::kU8, 11},
    {"minBlend", Scalar::kU8, 12}, {"maxBlend", Scalar::kU8, 13},
};
constexpr Field kParticleSetGravity[] = {{"gravity", Scalar::kF32, 4}};
constexpr Field kParticleMinMax[] = {{"min", Scalar::kF32, 4}, {"max", Scalar::kF32, 8}};
constexpr Field kParticleScriptPause[] = {{"condition", Scalar::kI32, 4}};
constexpr Field kParticleSetFadeAlpha[] = {{"target", Scalar::kU8, 4}, {"blend", Scalar::kU8, 5}, {"timeMin", Scalar::kF32, 8}, {"timeMax", Scalar::kF32, 12}};
constexpr Field kParticleSetFadeRGB[] = {{"target.r", Scalar::kU8, 4}, {"target.g", Scalar::kU8, 5}, {"target.b", Scalar::kU8, 6}, {"timeMin", Scalar::kF32, 8}, {"timeMax", Scalar::kF32, 12}};
constexpr Field kParticleSetMaxLifeTime[] = {{"time", Scalar::kF32, 4}};
constexpr Field kParticleSetMaxLifeTimeRange[] = {{"minTime", Scalar::kF32, 4}, {"maxTime", Scalar::kF32, 8}};
constexpr Field kParticleSet2DSpin[] = {{"spin", Scalar::kF32, 4}};
constexpr Field kParticleSet2DSpinRange[] = {{"minSpin", Scalar::kF32, 4}, {"maxSpin", Scalar::kF32, 8}};
constexpr Field kParticleSetScale[] = {{"scale", Scalar::kF32, 4}};
constexpr Field kParticleSetScaleRange[] = {{"minScale", Scalar::kF32, 4}, {"maxScale", Scalar::kF32, 8}};
constexpr Field kParticleSetFadeScale[] = {{"scale", Scalar::kF32, 4}, {"timeMin", Scalar::kF32, 8}, {"timeMax", Scalar::kF32, 12}};
constexpr Field kParticleSetPYRWithVelocity[] = {{"pitch", Scalar::kI32, 4}, {"yaw", Scalar::kI32, 8}};
constexpr Field kParticleSetHitParameters[] = {{"hitRadius", Scalar::kF32, 4}};
constexpr Field kParticleSetWibble[] = {
    {"scale.min.x", Scalar::kF32, 4}, {"scale.min.y", Scalar::kF32, 8}, {"scale.min.z", Scalar::kF32, 12},
    {"scale.max.x", Scalar::kF32, 16}, {"scale.max.y", Scalar::kF32, 20}, {"scale.max.z", Scalar::kF32, 24},
    {"randomPhase", Scalar::kI32, 28}, {"phase.x", Scalar::kF32, 32}, {"phase.y", Scalar::kF32, 36}, {"phase.z", Scalar::kF32, 40},
    {"rate.x", Scalar::kF32, 44}, {"rate.y", Scalar::kF32, 48}, {"rate.z", Scalar::kF32, 52},
};
constexpr Field kParticleEnd[] = {{"mode", Scalar::kU32, 4}};
constexpr Field kParticleSetDelay[] = {{"minSeconds", Scalar::kF32, 4}, {"maxSeconds", Scalar::kF32, 8}};
constexpr Field kParticleSetSpinRange[] = {
    {"minSpin.x", Scalar::kF32, 4}, {"minSpin.y", Scalar::kF32, 8}, {"minSpin.z", Scalar::kF32, 12},
    {"maxSpin.x", Scalar::kF32, 16}, {"maxSpin.y", Scalar::kF32, 20}, {"maxSpin.z", Scalar::kF32, 24},
};
constexpr Field kParticleSetHitVelocityScale[] = {{"velScaleDamping", Scalar::kF32, 4}, {"spinScaleDamping", Scalar::kF32, 8}};
constexpr Field kParticleSetDrag[] = {{"drag", Scalar::kF32, 4}};
constexpr Field kParticleSetRock[] = {
    {"rock.min.p", Scalar::kF32, 4}, {"rock.min.y", Scalar::kF32, 8}, {"rock.min.r", Scalar::kF32, 12},
    {"rock.max.p", Scalar::kF32, 16}, {"rock.max.y", Scalar::kF32, 20}, {"rock.max.r", Scalar::kF32, 24},
    {"randomPhase", Scalar::kI32, 28}, {"phase.p", Scalar::kF32, 32}, {"phase.y", Scalar::kF32, 36}, {"phase.r", Scalar::kF32, 40},
    {"rate.p", Scalar::kF32, 44}, {"rate.y", Scalar::kF32, 48}, {"rate.r", Scalar::kF32, 52},
};
// The OnHit records: useAStarHits, the hit window and the chance first.
constexpr Field kOnHitDebugPrint[] = {{"useAStarHits", Scalar::kI32, 4}, {"text", Scalar::kText, 8, 64}};
constexpr Field kOnHitExecAsset[] = {{"useAStarHits", Scalar::kI32, 4}, {"minHit", Scalar::kU32, 8}, {"maxHit", Scalar::kU32, 12}, {"randomChance", Scalar::kF32, 16}, {"asset", Scalar::kAid, 24}, {"passOnVelocityYaw", Scalar::kI32, 32}, {"particleEnd", Scalar::kI32, 36}};
constexpr Field kOnHitInsertCheapSplat[] = {{"useAStarHits", Scalar::kI32, 4}, {"hitMask", Scalar::kU8, 8}, {"minHit", Scalar::kU32, 12}, {"maxHit", Scalar::kU32, 16}, {"randomChance", Scalar::kF32, 20}, {"particleEnd", Scalar::kI32, 24}, {"splatIndex", Scalar::kI32, 28}};
constexpr Field kOnHitInsertWarp[] = {{"useAStarHits", Scalar::kI32, 4}, {"minHit", Scalar::kU32, 8}, {"maxHit", Scalar::kU32, 12}, {"randomChance", Scalar::kF32, 16}, {"particleEnd", Scalar::kI32, 20}};
constexpr Field kOnHitBounce[] = {{"useAStarHits", Scalar::kI32, 4}, {"minHit", Scalar::kU32, 8}, {"maxHit", Scalar::kU32, 12}, {"randomChance", Scalar::kF32, 16}, {"velocityScale", Scalar::kF32, 20}, {"spinScale", Scalar::kF32, 24}, {"rockerScale", Scalar::kF32, 28}, {"randomHitSpin", Scalar::kI32, 32}};
constexpr Field kOnHitPlayCue[] = {{"useAStarHits", Scalar::kI32, 4}, {"minHit", Scalar::kU32, 8}, {"maxHit", Scalar::kU32, 12}, {"randomChance", Scalar::kF32, 16}, {"cue", Scalar::kText, 20, 128}};
constexpr Field kOnHitDie[] = {{"useAStarHits", Scalar::kI32, 4}, {"hit", Scalar::kU32, 8}, {"randomChance", Scalar::kF32, 12}};
constexpr Field kOnHitPlayFootStep[] = {{"useAStarHits", Scalar::kI32, 4}, {"minHit", Scalar::kU32, 8}, {"maxHit", Scalar::kU32, 12}, {"randomChance", Scalar::kF32, 16}};
constexpr Field kOnHitInsertRumble[] = {{"useAStarHits", Scalar::kI32, 4}, {"minHit", Scalar::kU32, 8}, {"maxHit", Scalar::kU32, 12}, {"randomChance", Scalar::kF32, 16}, {"rumbleAid", Scalar::kAid, 24}, {"particleEnd", Scalar::kI32, 32}};

constexpr Field kEmitterLine[] = {{"length", Scalar::kF32, 4}};
constexpr Field kEmitterCircle[] = {{"surfaceOnly", Scalar::kI32, 4}, {"diameter", Scalar::kF32, 8}, {"yawRange.min", Scalar::kF32, 12}, {"yawRange.max", Scalar::kF32, 16}};
constexpr Field kEmitterEllipse[] = {{"surfaceOnly", Scalar::kI32, 4}, {"diameter.min", Scalar::kF32, 8}, {"diameter.max", Scalar::kF32, 12}, {"yawRange.min", Scalar::kF32, 16}, {"yawRange.max", Scalar::kF32, 20}};
constexpr Field kEmitterFrame[] = {{"surfaceOnly", Scalar::kI32, 4}, {"velocityFromCentre", Scalar::kI32, 8}, {"size.x", Scalar::kF32, 12}, {"size.z", Scalar::kF32, 16}};
constexpr Field kEmitterCuboid[] = {{"surfaceOnly", Scalar::kI32, 4}, {"size.x", Scalar::kF32, 8}, {"size.y", Scalar::kF32, 12}, {"size.z", Scalar::kF32, 16}};
constexpr Field kEmitterSphere[] = {{"surfaceOnly", Scalar::kI32, 4}, {"diameter", Scalar::kF32, 8}, {"yawRange.min", Scalar::kF32, 12}, {"yawRange.max", Scalar::kF32, 16}, {"pitchRange.min", Scalar::kF32, 20}, {"pitchRange.max", Scalar::kF32, 24}};
constexpr Field kEmitterEllipsoid[] = {
    {"surfaceOnly", Scalar::kI32, 4}, {"size.x", Scalar::kF32, 8}, {"size.y", Scalar::kF32, 12}, {"size.z", Scalar::kF32, 16},
    {"yawRange.min", Scalar::kF32, 20}, {"yawRange.max", Scalar::kF32, 24}, {"pitchRange.min", Scalar::kF32, 28}, {"pitchRange.max", Scalar::kF32, 32},
};
constexpr Field kEmitterTube[] = {{"surfaceOnly", Scalar::kI32, 4}, {"size.x", Scalar::kF32, 8}, {"size.y", Scalar::kF32, 12}, {"size.z", Scalar::kF32, 16}, {"pitchRange.min", Scalar::kF32, 20}, {"pitchRange.max", Scalar::kF32, 24}};
constexpr Field kEmitterPYR[] = {{"pyr.p", Scalar::kF32, 4}, {"pyr.y", Scalar::kF32, 8}, {"pyr.r", Scalar::kF32, 12}};
constexpr Field kEmitterOffset[] = {{"offset.x", Scalar::kF32, 4}, {"offset.y", Scalar::kF32, 8}, {"offset.z", Scalar::kF32, 12}};
constexpr Field kEmitterSetDraw25D[] = {
    {"aid", Scalar::kAid, 8}, {"normalAid", Scalar::kAid, 16}, {"isPerturbation", Scalar::kI32, 24}, {"zMode", Scalar::kI32, 28},
    {"mode", Scalar::kI32, 32}, {"framesPerSec", Scalar::kF32, 36}, {"framesPerSecVariation", Scalar::kF32, 40}, {"random1stFrame", Scalar::kI32, 44},
    {"flatToCamera", Scalar::kI32, 48}, {"normalFromVelocity", Scalar::kI32, 52}, {"blendMode", Scalar::kI32, 56}, {"depthSort", Scalar::kI32, 60},
    {"specularColour.r", Scalar::kU8, 64}, {"specularColour.g", Scalar::kU8, 65}, {"specularColour.b", Scalar::kU8, 66}, {"specularColour.a", Scalar::kU8, 67},
    {"specularSharpness", Scalar::kF32, 68}, {"perturbationAmount", Scalar::kF32, 72},
    {"perturbationHlTint.r", Scalar::kU8, 76}, {"perturbationHlTint.g", Scalar::kU8, 77}, {"perturbationHlTint.b", Scalar::kU8, 78}, {"perturbationHlTint.a", Scalar::kU8, 79},
    {"spatialTexturing", Scalar::kI32, 80}, {"spatialDist1", Scalar::kF32, 84}, {"spatialDist2", Scalar::kF32, 88}, {"dontDesaturate", Scalar::kI32, 92},
    {"unlit", Scalar::kI32, 96}, {"alphaToCoverage", Scalar::kI32, 100},
};
constexpr Field kEmitterSetDrawPrimitive[] = {{"type", Scalar::kI32, 4}};
constexpr Field kEmitterCreate[] = {{"typeId", Scalar::kU8, 4}, {"maxParticles", Scalar::kU16, 6}, {"particleAid", Scalar::kAid, 8}, {"sfxCue", Scalar::kText, 16, 128}, {"faceCamera", Scalar::kI32, 144}, {"widthHeightRatio", Scalar::kF32, 148}};
constexpr Field kEmitterSetReleaseRate[] = {{"rate", Scalar::kF32, 4}, {"instant", Scalar::kI32, 8}};
constexpr Field kEmitterSetLifeTime[] = {{"lifeTime", Scalar::kF32, 4}, {"forever", Scalar::kI32, 8}};
constexpr Field kEmitterSetParticle[] = {{"particleAid", Scalar::kAid, 8}};
constexpr Field kEmitterSetHitSfx[] = {{"smallParticleCue", Scalar::kText, 4, 128}, {"largeParticleCue", Scalar::kText, 132, 128}};
constexpr Field kEmitterSetHitFx[] = {{"emitterAid", Scalar::kAid, 8}};
constexpr Field kEmitterSetVelocityFromCentre[] = {{"whichCentre", Scalar::kI32, 4}, {"velocity.min", Scalar::kF32, 8}, {"velocity.max", Scalar::kF32, 12}, {"inheritedVelocityScalar", Scalar::kF32, 16}};
constexpr Field kEmitterSetVelocitySpray[] = {
    {"whichAxis", Scalar::kI32, 4}, {"velocity.min", Scalar::kF32, 8}, {"velocity.max", Scalar::kF32, 12}, {"inheritedVelocityScalar", Scalar::kF32, 16},
    {"direction.pitch.min", Scalar::kF32, 20}, {"direction.pitch.max", Scalar::kF32, 24}, {"direction.yaw.min", Scalar::kF32, 28}, {"direction.yaw.max", Scalar::kF32, 32},
    {"direction.roll.min", Scalar::kF32, 36}, {"direction.roll.max", Scalar::kF32, 40},
    {"boundRate.p", Scalar::kF32, 44}, {"boundRate.y", Scalar::kF32, 48}, {"boundRate.r", Scalar::kF32, 52},
    {"boundPhase.p", Scalar::kF32, 56}, {"boundPhase.y", Scalar::kF32, 60}, {"boundPhase.r", Scalar::kF32, 64},
    {"boundPhaseAdd", Scalar::kI32, 68}, {"form", Scalar::kI32, 72}, {"size.x", Scalar::kF32, 76}, {"size.y", Scalar::kF32, 80}, {"size.z", Scalar::kF32, 84},
    {"formMin.p", Scalar::kF32, 88}, {"formMin.y", Scalar::kF32, 92}, {"formMin.r", Scalar::kF32, 96},
    {"formMax.p", Scalar::kF32, 100}, {"formMax.y", Scalar::kF32, 104}, {"formMax.r", Scalar::kF32, 108},
    {"surfaceOnly", Scalar::kI32, 112}, {"velFromCentre", Scalar::kI32, 116},
};
constexpr Field kEmitterSetJitter[] = {{"range.x", Scalar::kF32, 4}, {"range.y", Scalar::kF32, 8}, {"range.z", Scalar::kF32, 12}};
constexpr Field kEmitterSetDrawModel[] = {{"aid", Scalar::kAid, 8}};
constexpr Field kEmitterSetScaleVariation[] = {{"scaleGlobal", Scalar::kF32, 4}, {"scaleVariation", Scalar::kF32, 8}};

constexpr std::span<const Field> kNoFields{};  // a record with no fields but its opcode

// The opcode table (0x821096D0), every opcode with its size, the game's name and its fields.
constexpr OpCode kOpCodes[] = {
    {2, "General_End", 8, kNoFields},
    {3, "General_ExitIfNot1InX", 8, kNoFields, false},
    {4, "General_SetNearFar", 16, kNoFields, false},
    {5, "General_ExecAsset", 16, kNoFields, false},
    {2001, "RunTime_SetWp", 8, kNoFields, false},
    {2002, "RunTime_SetPYR", 8, kNoFields, false},
    {2003, "RunTime_SetImpactScale", 8, kNoFields, false},
    {4001, "Debug_Tester_SetColour", 8, kNoFields, false},
    {4002, "Debug_Tester_SetFadeRate", 16, kNoFields, false},
    {4003, "Debug_Tester_SetLifeTime", 8, kNoFields, false},
    {4004, "Debug_Tester_SetLineWidth", 8, kNoFields, false},
    {4005, "Debug_Tester_RTSphere", 8, kNoFields, false},
    {4006, "Debug_Tester_RTAxisAlignCube", 8, kNoFields, false},
    {4007, "Debug_Tester_RTCube", 8, kNoFields, false},
    {4008, "Debug_Tester_RTCuboid", 16, kNoFields, false},
    {7001, "Particle_SetRGBA", 16, kParticleSetRGBA},
    {7002, "Particle_SetRGBARange", 16, kParticleSetRGBARange},
    {7003, "Particle_SetGravity", 8, kParticleSetGravity},
    {7004, "Particle_SetGravityRange", 16, kParticleMinMax},
    {7005, "Particle_Initialise", 8, kNoFields},
    {7006, "Particle_ScriptPause", 8, kParticleScriptPause},
    {7007, "Particle_Die", 8, kNoFields},
    {7008, "Particle_Disable", 8, kNoFields},
    {7009, "Particle_SetFadeAlpha", 16, kParticleSetFadeAlpha},
    {7010, "Particle_SetFadeRGB", 16, kParticleSetFadeRGB},
    {7011, "Particle_SetMaxLifeTime", 8, kParticleSetMaxLifeTime},
    {7012, "Particle_SetMaxLifeTimeRange", 16, kParticleSetMaxLifeTimeRange},
    {7013, "Particle_Set2DSpin", 8, kParticleSet2DSpin},
    {7014, "Particle_Set2DSpinRange", 16, kParticleSet2DSpinRange},
    {7015, "Particle_SetScale", 8, kParticleSetScale},
    {7016, "Particle_SetScaleRange", 16, kParticleSetScaleRange},
    {7017, "Particle_SetFadeScale", 16, kParticleSetFadeScale},
    {7018, "Particle_SetPYRWithVelocity", 16, kParticleSetPYRWithVelocity},
    {7019, "Particle_SetHitParameters", 8, kParticleSetHitParameters},
    {7020, "Particle_SetWibble", 56, kParticleSetWibble},
    {7021, "Particle_End", 8, kParticleEnd},
    {7022, "Particle_SetDelay", 16, kParticleSetDelay},
    {7023, "Particle_SetSpinRange", 32, kParticleSetSpinRange},
    {7024, "Particle_SetHitVelocityScale", 16, kParticleSetHitVelocityScale},
    {7025, "Particle_SetRandomHitSpin", 8, kNoFields},
    {7026, "Particle_SetDrag", 8, kParticleSetDrag},
    {7027, "Particle_SetRock", 56, kParticleSetRock},
    {7028, "Particle_OnHit_DebugPrint", 72, kOnHitDebugPrint},
    {7029, "Particle_OnHit_ExecAsset", 40, kOnHitExecAsset},
    {7030, "Particle_OnHit_InsertCheapSplat", 32, kOnHitInsertCheapSplat},
    {7031, "Particle_OnHit_InsertWarp", 24, kOnHitInsertWarp},
    {7032, "Particle_OnHit_Bounce", 40, kOnHitBounce},
    {7033, "Particle_OnHit_PlayCue", 152, kOnHitPlayCue},
    {7034, "Particle_OnHit_Die", 16, kOnHitDie},
    {7035, "Particle_OnHit_PlayFootStep", 24, kOnHitPlayFootStep},
    {7036, "Particle_OnHit_InsertEmitter", 40, kOnHitExecAsset},
    {7037, "Particle_OnHit_InsertRumble", 40, kOnHitInsertRumble},
    {8001, "Emitter_SetPrimitivePoint", 8, kNoFields},
    {8002, "Emitter_SetPrimitiveLine", 8, kEmitterLine},
    {8003, "Emitter_SetPrimitiveCircle", 24, kEmitterCircle},
    {8004, "Emitter_SetPrimitiveEllipse", 24, kEmitterEllipse},
    {8005, "Emitter_SetPrimitiveFrame", 24, kEmitterFrame},
    {8006, "Emitter_SetPrimitiveCuboid", 24, kEmitterCuboid},
    {8007, "Emitter_SetPrimitiveSphere", 32, kEmitterSphere},
    {8008, "Emitter_SetPrimitiveEllipsoid", 40, kEmitterEllipsoid},
    {8009, "Emitter_SetPrimitiveTube", 32, kEmitterTube},
    {8010, "Emitter_SetPrimitivePYR", 16, kEmitterPYR},
    {8011, "Emitter_SetPrimitiveSpin", 16, kEmitterPYR},
    {8012, "Emitter_SetPrimitiveOffset", 16, kEmitterOffset},
    {8013, "Emitter_SetBasePYR", 16, kEmitterPYR},
    {8014, "Emitter_SetBaseSpin", 16, kEmitterPYR},
    {8015, "Emitter_SetDraw25D", 104, kEmitterSetDraw25D},
    {8016, "Emitter_SetDrawPrimitive", 8, kEmitterSetDrawPrimitive},
    {8017, "Emitter_Create", 152, kEmitterCreate},
    {8018, "Emitter_SetReleaseRate", 16, kEmitterSetReleaseRate},
    {8019, "Emitter_SetLifeTime", 16, kEmitterSetLifeTime},
    {8020, "Emitter_SetParticle", 16, kEmitterSetParticle},
    {8021, "Emitter_SetHitSfx", 264, kEmitterSetHitSfx},
    {8022, "Emitter_SetHitFx", 16, kEmitterSetHitFx},
    {8023, "Emitter_SetVelocityFromCentre", 24, kEmitterSetVelocityFromCentre},
    {8024, "Emitter_SetVelocitySpray", 120, kEmitterSetVelocitySpray},
    {8025, "Emitter_SetJitter", 16, kEmitterSetJitter},
    {8026, "Emitter_SetDrawModel", 16, kEmitterSetDrawModel},
    {8027, "Emitter_SetScaleVariation", 16, kEmitterSetScaleVariation},
};
static_assert(sizeof(kOpCodes) / sizeof(kOpCodes[0]) == 79);

constexpr int32_t kEnd = 2;
constexpr uint32_t kOpcodeBytes = 4;

inline const OpCode* FindOpCode(int32_t opcode) {
  for (const OpCode& op : kOpCodes) {
    if (op.opcode == opcode) return &op;
  }
  return nullptr;
}

// The stream of an fx asset into its json, file.bytes and file.facts (the asset, its records and how many of each
// opcode); file.problem for a stream this refuses.
inline void ConvertStream(const CaffWork& work, ConvertedFile& file) {
  if (work.caff.assets.size() != 1) {
    file.problem = std::format("an {} caff holds {} assets, not one", work.owner.type, work.caff.assets.size());
    return;
  }
  const std::span<const uint8_t> data = AssetReader(work.caff, 0).data();
  std::vector<Json> records;
  std::map<std::string, uint32_t> counts;
  size_t at = 0;
  for (;;) {
    if (data.size() - at < kOpcodeBytes) {
      file.problem = std::format("its records end at +0x{:X} without their General_End", at);
      return;
    }
    const int32_t opcode = int32_t(LoadBigU32(data.data() + at));
    const OpCode* op = FindOpCode(opcode);
    if (op == nullptr) {
      file.problem = std::format("its record at +0x{:X} has the opcode {}, which the opcode table lacks", at, opcode);
      return;
    }
    if (!op->known) {
      file.problem = std::format("its record at +0x{:X} is a {}, whose layout is not known", at, op->name);
      return;
    }
    if (data.size() - at < op->size) {
      file.problem = std::format("its {} at +0x{:X} runs past the asset", op->name, at);
      return;
    }
    const std::span<const uint8_t> record = data.subspan(at, op->size);
    Json flat = Json::object();
    std::string why;
    if (!fields::Write(op->fields, record, work.aid_names, flat, &why) || !fields::RestZero(op->fields, record, kOpcodeBytes, &why)) {
      file.problem = std::format("its {} at +0x{:X}: {}", op->name, at, why);
      return;
    }
    Json entry = {{"opCodeEnum", op->name}};
    for (const auto& [name, value] : fields::Nested(flat).items()) entry[name] = value;
    records.push_back(std::move(entry));
    ++counts[std::string(op->name)];
    const size_t record_at = at;
    at += op->size;
    if (opcode != kEnd) continue;
    if (at != data.size()) {
      file.problem = std::format("it holds {} bytes after its General_End at +0x{:X}", data.size() - at, record_at);
      return;
    }
    break;
  }
  file.bytes = fields::Document(work.owner, Json::object(), {{"opCodes", records}});
  file.facts = {{"asset", work.owner.name}, {"aid", work.owner.aid}, {"size", data.size()}, {"records", records.size()}, {"opcodes", counts}};
}

inline std::vector<std::string> Columns() { return {"asset", "aid", "size", "records"}; }

inline std::vector<std::string> Row(const nlohmann::json& facts) {
  return {facts.value("asset", ""), facts.value("aid", ""), std::to_string(facts.value("size", 0)), std::to_string(facts.value("records", 0))};
}

// The run's records by opcode, the General_End records left out.
inline void Summarise(std::string_view what, std::span<const OutputRecord* const> outputs, ConverterSummary& summary) {
  if (outputs.empty()) return;
  std::map<std::string, uint64_t> counts;
  for (const OutputRecord* record : outputs) {
    if (!record->facts.contains("opcodes")) continue;
    for (const auto& [name, count] : record->facts["opcodes"].items()) counts[name] += count.get<uint64_t>();
  }
  uint64_t total = 0;
  std::string list;
  for (const auto& [name, count] : counts) {
    if (name == "General_End") continue;
    total += count;
    list += std::format("{}{} {}", list.empty() ? "" : ", ", name, count);
  }
  summary.lines.push_back(std::format("{}: {} assets, {} records ({})", what, outputs.size(), total, list));
}

}  // namespace detip::install::fxopcodes
