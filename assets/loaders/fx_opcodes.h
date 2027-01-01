#pragma once

// What the fxemitter and fxparticle loaders and their check share (docs/native_install.md 10.4): every opcode of the fx
// streams with a record structure (game/fx/fx_opcode_types.h), and each member of its structure by the field the
// installed json names it with (the beta PDB's member, a nested one by its path, "yawRange.min"), its kind, where the
// member sits in fx::fxNextGenOpCode_s, and the offset of the retail record stage 1's readers read it at (the check
// compares the two; the loader only fills the member).
//
// The loader itself, LoadOpCodes, lives in fxemitter.cpp; fxparticle.cpp registers it under its own type.

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

#include "assets/loaders/loader.h"
#include "game/fx/fx_opcode_types.h"

namespace detip::native::assets::fxopcodes {

using fx::fxNextGenOpCode_s;

enum class Kind { kU8, kU16, kI32, kU32, kF32, kAid, kText };

// A member of a record: its json field, its kind, the retail record's offset of it, its offset in fxNextGenOpCode_s and
// its size there.
struct Field {
  std::string_view path;
  Kind kind;
  uint32_t at;
  uint32_t member;
  uint32_t bytes;
};

// An opcode with a record structure: its number, its name without "opCode_", its retail record's size (the game's
// opcode table, 0x821096D0) and its members.
struct OpCode {
  int32_t opcode;
  std::string_view name;
  uint32_t size;
  std::span<const Field> fields;
};

// A member of fxNextGenOpCode_s as a Field (its offset and size taken from the record itself).
#define DETIP_FX_FIELD(path, kind, at, member) Field{path, Kind::kind, at, offsetof(fxNextGenOpCode_s, member), sizeof(static_cast<fxNextGenOpCode_s*>(nullptr)->member)}

inline constexpr Field kParticleSetRGBA[] = {DETIP_FX_FIELD("rgba.r", kU8, 4, particleSetRGBA.rgba.r), DETIP_FX_FIELD("rgba.g", kU8, 5, particleSetRGBA.rgba.g), DETIP_FX_FIELD("rgba.b", kU8, 6, particleSetRGBA.rgba.b), DETIP_FX_FIELD("rgba.a", kU8, 7, particleSetRGBA.rgba.a), DETIP_FX_FIELD("blend", kU8, 8, particleSetRGBA.blend)};
inline constexpr Field kParticleSetRGBARange[] = {
    DETIP_FX_FIELD("min.r", kU8, 4, particleSetRGBARange.min.r), DETIP_FX_FIELD("min.g", kU8, 5, particleSetRGBARange.min.g), DETIP_FX_FIELD("min.b", kU8, 6, particleSetRGBARange.min.b), DETIP_FX_FIELD("min.a", kU8, 7, particleSetRGBARange.min.a),
    DETIP_FX_FIELD("max.r", kU8, 8, particleSetRGBARange.max.r), DETIP_FX_FIELD("max.g", kU8, 9, particleSetRGBARange.max.g), DETIP_FX_FIELD("max.b", kU8, 10, particleSetRGBARange.max.b), DETIP_FX_FIELD("max.a", kU8, 11, particleSetRGBARange.max.a),
    DETIP_FX_FIELD("minBlend", kU8, 12, particleSetRGBARange.minBlend), DETIP_FX_FIELD("maxBlend", kU8, 13, particleSetRGBARange.maxBlend),
};
inline constexpr Field kParticleSetGravity[] = {DETIP_FX_FIELD("gravity", kF32, 4, particleSetGravity.gravity)};
inline constexpr Field kParticleSetGravityRange[] = {DETIP_FX_FIELD("min", kF32, 4, particleSetGravityRange.min), DETIP_FX_FIELD("max", kF32, 8, particleSetGravityRange.max)};
inline constexpr Field kParticleScriptPause[] = {DETIP_FX_FIELD("condition", kI32, 4, particleScriptPause.condition)};
inline constexpr Field kParticleSetFadeAlpha[] = {DETIP_FX_FIELD("target", kU8, 4, particleSetFadeAlpha.target), DETIP_FX_FIELD("blend", kU8, 5, particleSetFadeAlpha.blend), DETIP_FX_FIELD("timeMin", kF32, 8, particleSetFadeAlpha.timeMin), DETIP_FX_FIELD("timeMax", kF32, 12, particleSetFadeAlpha.timeMax)};
inline constexpr Field kParticleSetFadeRGB[] = {DETIP_FX_FIELD("target.r", kU8, 4, particleSetFadeRGB.target.r), DETIP_FX_FIELD("target.g", kU8, 5, particleSetFadeRGB.target.g), DETIP_FX_FIELD("target.b", kU8, 6, particleSetFadeRGB.target.b), DETIP_FX_FIELD("timeMin", kF32, 8, particleSetFadeRGB.timeMin), DETIP_FX_FIELD("timeMax", kF32, 12, particleSetFadeRGB.timeMax)};
inline constexpr Field kParticleSetMaxLifeTime[] = {DETIP_FX_FIELD("time", kF32, 4, particleSetMaxLifeTime.time)};
inline constexpr Field kParticleSetMaxLifeTimeRange[] = {DETIP_FX_FIELD("minTime", kF32, 4, particleSetMaxLifeTimeRange.minTime), DETIP_FX_FIELD("maxTime", kF32, 8, particleSetMaxLifeTimeRange.maxTime)};
inline constexpr Field kParticleSet2DSpin[] = {DETIP_FX_FIELD("spin", kF32, 4, particleSet2DSpin.spin)};
inline constexpr Field kParticleSet2DSpinRange[] = {DETIP_FX_FIELD("minSpin", kF32, 4, particleSet2DSpinRange.minSpin), DETIP_FX_FIELD("maxSpin", kF32, 8, particleSet2DSpinRange.maxSpin)};
inline constexpr Field kParticleSetScale[] = {DETIP_FX_FIELD("scale", kF32, 4, particleSetScale.scale)};
inline constexpr Field kParticleSetScaleRange[] = {DETIP_FX_FIELD("minScale", kF32, 4, particleSetScaleRange.minScale), DETIP_FX_FIELD("maxScale", kF32, 8, particleSetScaleRange.maxScale)};
inline constexpr Field kParticleSetFadeScale[] = {DETIP_FX_FIELD("scale", kF32, 4, particleSetFadeScale.scale), DETIP_FX_FIELD("timeMin", kF32, 8, particleSetFadeScale.timeMin), DETIP_FX_FIELD("timeMax", kF32, 12, particleSetFadeScale.timeMax)};
inline constexpr Field kParticleSetPYRWithVelocity[] = {DETIP_FX_FIELD("pitch", kI32, 4, particleSetPYRWithVelocity.pitch), DETIP_FX_FIELD("yaw", kI32, 8, particleSetPYRWithVelocity.yaw)};
inline constexpr Field kParticleSetHitParameters[] = {DETIP_FX_FIELD("hitRadius", kF32, 4, particleSetHitParameters.hitRadius)};
inline constexpr Field kParticleSetWibble[] = {
    DETIP_FX_FIELD("scale.min.x", kF32, 4, particleSetWibble.scale.min.x), DETIP_FX_FIELD("scale.min.y", kF32, 8, particleSetWibble.scale.min.y), DETIP_FX_FIELD("scale.min.z", kF32, 12, particleSetWibble.scale.min.z),
    DETIP_FX_FIELD("scale.max.x", kF32, 16, particleSetWibble.scale.max.x), DETIP_FX_FIELD("scale.max.y", kF32, 20, particleSetWibble.scale.max.y), DETIP_FX_FIELD("scale.max.z", kF32, 24, particleSetWibble.scale.max.z),
    DETIP_FX_FIELD("randomPhase", kI32, 28, particleSetWibble.randomPhase),
    DETIP_FX_FIELD("phase.x", kF32, 32, particleSetWibble.phase.x), DETIP_FX_FIELD("phase.y", kF32, 36, particleSetWibble.phase.y), DETIP_FX_FIELD("phase.z", kF32, 40, particleSetWibble.phase.z),
    DETIP_FX_FIELD("rate.x", kF32, 44, particleSetWibble.rate.x), DETIP_FX_FIELD("rate.y", kF32, 48, particleSetWibble.rate.y), DETIP_FX_FIELD("rate.z", kF32, 52, particleSetWibble.rate.z),
};
inline constexpr Field kParticleEnd[] = {DETIP_FX_FIELD("mode", kU32, 4, particleEnd.mode)};
inline constexpr Field kParticleSetDelay[] = {DETIP_FX_FIELD("minSeconds", kF32, 4, particleSetDelay.minSeconds), DETIP_FX_FIELD("maxSeconds", kF32, 8, particleSetDelay.maxSeconds)};
inline constexpr Field kParticleSetSpinRange[] = {
    DETIP_FX_FIELD("minSpin.x", kF32, 4, particleSetSpinRange.minSpin.x), DETIP_FX_FIELD("minSpin.y", kF32, 8, particleSetSpinRange.minSpin.y), DETIP_FX_FIELD("minSpin.z", kF32, 12, particleSetSpinRange.minSpin.z),
    DETIP_FX_FIELD("maxSpin.x", kF32, 16, particleSetSpinRange.maxSpin.x), DETIP_FX_FIELD("maxSpin.y", kF32, 20, particleSetSpinRange.maxSpin.y), DETIP_FX_FIELD("maxSpin.z", kF32, 24, particleSetSpinRange.maxSpin.z),
};
inline constexpr Field kParticleSetHitVelocityScale[] = {DETIP_FX_FIELD("velScaleDamping", kF32, 4, particleSetHitVelocityScale.velScaleDamping), DETIP_FX_FIELD("spinScaleDamping", kF32, 8, particleSetHitVelocityScale.spinScaleDamping)};
inline constexpr Field kParticleSetDrag[] = {DETIP_FX_FIELD("drag", kF32, 4, particleSetDrag.drag)};
inline constexpr Field kParticleSetRock[] = {
    DETIP_FX_FIELD("rock.min.p", kF32, 4, particleSetRock.rock.min.p), DETIP_FX_FIELD("rock.min.y", kF32, 8, particleSetRock.rock.min.y), DETIP_FX_FIELD("rock.min.r", kF32, 12, particleSetRock.rock.min.r),
    DETIP_FX_FIELD("rock.max.p", kF32, 16, particleSetRock.rock.max.p), DETIP_FX_FIELD("rock.max.y", kF32, 20, particleSetRock.rock.max.y), DETIP_FX_FIELD("rock.max.r", kF32, 24, particleSetRock.rock.max.r),
    DETIP_FX_FIELD("randomPhase", kI32, 28, particleSetRock.randomPhase),
    DETIP_FX_FIELD("phase.p", kF32, 32, particleSetRock.phase.p), DETIP_FX_FIELD("phase.y", kF32, 36, particleSetRock.phase.y), DETIP_FX_FIELD("phase.r", kF32, 40, particleSetRock.phase.r),
    DETIP_FX_FIELD("rate.p", kF32, 44, particleSetRock.rate.p), DETIP_FX_FIELD("rate.y", kF32, 48, particleSetRock.rate.y), DETIP_FX_FIELD("rate.r", kF32, 52, particleSetRock.rate.r),
};
inline constexpr Field kOnHitDebugPrint[] = {DETIP_FX_FIELD("useAStarHits", kI32, 4, particleOnHitDebugPrint.useAStarHits), DETIP_FX_FIELD("text", kText, 8, particleOnHitDebugPrint.text)};
inline constexpr Field kOnHitExecAsset[] = {
    DETIP_FX_FIELD("useAStarHits", kI32, 4, particleOnHitExecAsset.useAStarHits), DETIP_FX_FIELD("minHit", kU32, 8, particleOnHitExecAsset.minHit), DETIP_FX_FIELD("maxHit", kU32, 12, particleOnHitExecAsset.maxHit), DETIP_FX_FIELD("randomChance", kF32, 16, particleOnHitExecAsset.randomChance),
    DETIP_FX_FIELD("asset", kAid, 24, particleOnHitExecAsset.asset), DETIP_FX_FIELD("passOnVelocityYaw", kI32, 32, particleOnHitExecAsset.passOnVelocityYaw), DETIP_FX_FIELD("particleEnd", kI32, 36, particleOnHitExecAsset.particleEnd),
};
inline constexpr Field kOnHitInsertCheapSplat[] = {
    DETIP_FX_FIELD("useAStarHits", kI32, 4, particleOnHitInsertCheapSplat.useAStarHits), DETIP_FX_FIELD("hitMask", kU8, 8, particleOnHitInsertCheapSplat.hitMask), DETIP_FX_FIELD("minHit", kU32, 12, particleOnHitInsertCheapSplat.minHit), DETIP_FX_FIELD("maxHit", kU32, 16, particleOnHitInsertCheapSplat.maxHit),
    DETIP_FX_FIELD("randomChance", kF32, 20, particleOnHitInsertCheapSplat.randomChance), DETIP_FX_FIELD("particleEnd", kI32, 24, particleOnHitInsertCheapSplat.particleEnd), DETIP_FX_FIELD("splatIndex", kI32, 28, particleOnHitInsertCheapSplat.splatIndex),
};
inline constexpr Field kOnHitInsertWarp[] = {
    DETIP_FX_FIELD("useAStarHits", kI32, 4, particleOnHitInsertWarp.useAStarHits), DETIP_FX_FIELD("minHit", kU32, 8, particleOnHitInsertWarp.minHit), DETIP_FX_FIELD("maxHit", kU32, 12, particleOnHitInsertWarp.maxHit), DETIP_FX_FIELD("randomChance", kF32, 16, particleOnHitInsertWarp.randomChance),
    DETIP_FX_FIELD("particleEnd", kI32, 20, particleOnHitInsertWarp.particleEnd),
};
inline constexpr Field kOnHitBounce[] = {
    DETIP_FX_FIELD("useAStarHits", kI32, 4, particleOnHitBounce.useAStarHits), DETIP_FX_FIELD("minHit", kU32, 8, particleOnHitBounce.minHit), DETIP_FX_FIELD("maxHit", kU32, 12, particleOnHitBounce.maxHit), DETIP_FX_FIELD("randomChance", kF32, 16, particleOnHitBounce.randomChance),
    DETIP_FX_FIELD("velocityScale", kF32, 20, particleOnHitBounce.velocityScale), DETIP_FX_FIELD("spinScale", kF32, 24, particleOnHitBounce.spinScale), DETIP_FX_FIELD("rockerScale", kF32, 28, particleOnHitBounce.rockerScale), DETIP_FX_FIELD("randomHitSpin", kI32, 32, particleOnHitBounce.randomHitSpin),
};
inline constexpr Field kOnHitPlayCue[] = {
    DETIP_FX_FIELD("useAStarHits", kI32, 4, particleOnHitPlayCue.useAStarHits), DETIP_FX_FIELD("minHit", kU32, 8, particleOnHitPlayCue.minHit), DETIP_FX_FIELD("maxHit", kU32, 12, particleOnHitPlayCue.maxHit), DETIP_FX_FIELD("randomChance", kF32, 16, particleOnHitPlayCue.randomChance),
    DETIP_FX_FIELD("cue", kText, 20, particleOnHitPlayCue.cue),
};
inline constexpr Field kOnHitDie[] = {DETIP_FX_FIELD("useAStarHits", kI32, 4, particleOnHitDie.useAStarHits), DETIP_FX_FIELD("hit", kU32, 8, particleOnHitDie.hit), DETIP_FX_FIELD("randomChance", kF32, 12, particleOnHitDie.randomChance)};
inline constexpr Field kOnHitPlayFootStep[] = {DETIP_FX_FIELD("useAStarHits", kI32, 4, particleOnHitPlayFootStep.useAStarHits), DETIP_FX_FIELD("minHit", kU32, 8, particleOnHitPlayFootStep.minHit), DETIP_FX_FIELD("maxHit", kU32, 12, particleOnHitPlayFootStep.maxHit), DETIP_FX_FIELD("randomChance", kF32, 16, particleOnHitPlayFootStep.randomChance)};
inline constexpr Field kOnHitInsertEmitter[] = {
    DETIP_FX_FIELD("useAStarHits", kI32, 4, particleOnHitInsertEmitter.useAStarHits), DETIP_FX_FIELD("minHit", kU32, 8, particleOnHitInsertEmitter.minHit), DETIP_FX_FIELD("maxHit", kU32, 12, particleOnHitInsertEmitter.maxHit), DETIP_FX_FIELD("randomChance", kF32, 16, particleOnHitInsertEmitter.randomChance),
    DETIP_FX_FIELD("asset", kAid, 24, particleOnHitInsertEmitter.asset), DETIP_FX_FIELD("passOnVelocityYaw", kI32, 32, particleOnHitInsertEmitter.passOnVelocityYaw), DETIP_FX_FIELD("particleEnd", kI32, 36, particleOnHitInsertEmitter.particleEnd),
};
inline constexpr Field kOnHitInsertRumble[] = {
    DETIP_FX_FIELD("useAStarHits", kI32, 4, particleOnHitInsertRumble.useAStarHits), DETIP_FX_FIELD("minHit", kU32, 8, particleOnHitInsertRumble.minHit), DETIP_FX_FIELD("maxHit", kU32, 12, particleOnHitInsertRumble.maxHit), DETIP_FX_FIELD("randomChance", kF32, 16, particleOnHitInsertRumble.randomChance),
    DETIP_FX_FIELD("rumbleAid", kAid, 24, particleOnHitInsertRumble.rumbleAid), DETIP_FX_FIELD("particleEnd", kI32, 32, particleOnHitInsertRumble.particleEnd),
};

inline constexpr Field kEmitterLine[] = {DETIP_FX_FIELD("length", kF32, 4, emitterSetPrimitiveLine.length)};
inline constexpr Field kEmitterCircle[] = {DETIP_FX_FIELD("surfaceOnly", kI32, 4, emitterSetPrimitiveCircle.surfaceOnly), DETIP_FX_FIELD("diameter", kF32, 8, emitterSetPrimitiveCircle.diameter), DETIP_FX_FIELD("yawRange.min", kF32, 12, emitterSetPrimitiveCircle.yawRange.min), DETIP_FX_FIELD("yawRange.max", kF32, 16, emitterSetPrimitiveCircle.yawRange.max)};
inline constexpr Field kEmitterEllipse[] = {
    DETIP_FX_FIELD("surfaceOnly", kI32, 4, emitterSetPrimitiveEllipse.surfaceOnly), DETIP_FX_FIELD("diameter.min", kF32, 8, emitterSetPrimitiveEllipse.diameter.min), DETIP_FX_FIELD("diameter.max", kF32, 12, emitterSetPrimitiveEllipse.diameter.max),
    DETIP_FX_FIELD("yawRange.min", kF32, 16, emitterSetPrimitiveEllipse.yawRange.min), DETIP_FX_FIELD("yawRange.max", kF32, 20, emitterSetPrimitiveEllipse.yawRange.max),
};
inline constexpr Field kEmitterFrame[] = {DETIP_FX_FIELD("surfaceOnly", kI32, 4, emitterSetPrimitiveFrame.surfaceOnly), DETIP_FX_FIELD("velocityFromCentre", kI32, 8, emitterSetPrimitiveFrame.velocityFromCentre), DETIP_FX_FIELD("size.x", kF32, 12, emitterSetPrimitiveFrame.size.x), DETIP_FX_FIELD("size.z", kF32, 16, emitterSetPrimitiveFrame.size.z)};
inline constexpr Field kEmitterCuboid[] = {DETIP_FX_FIELD("surfaceOnly", kI32, 4, emitterSetPrimitiveCuboid.surfaceOnly), DETIP_FX_FIELD("size.x", kF32, 8, emitterSetPrimitiveCuboid.size.x), DETIP_FX_FIELD("size.y", kF32, 12, emitterSetPrimitiveCuboid.size.y), DETIP_FX_FIELD("size.z", kF32, 16, emitterSetPrimitiveCuboid.size.z)};
inline constexpr Field kEmitterSphere[] = {
    DETIP_FX_FIELD("surfaceOnly", kI32, 4, emitterSetPrimitiveSphere.surfaceOnly), DETIP_FX_FIELD("diameter", kF32, 8, emitterSetPrimitiveSphere.diameter),
    DETIP_FX_FIELD("yawRange.min", kF32, 12, emitterSetPrimitiveSphere.yawRange.min), DETIP_FX_FIELD("yawRange.max", kF32, 16, emitterSetPrimitiveSphere.yawRange.max),
    DETIP_FX_FIELD("pitchRange.min", kF32, 20, emitterSetPrimitiveSphere.pitchRange.min), DETIP_FX_FIELD("pitchRange.max", kF32, 24, emitterSetPrimitiveSphere.pitchRange.max),
};
inline constexpr Field kEmitterEllipsoid[] = {
    DETIP_FX_FIELD("surfaceOnly", kI32, 4, emitterSetPrimitiveEllipsoid.surfaceOnly), DETIP_FX_FIELD("size.x", kF32, 8, emitterSetPrimitiveEllipsoid.size.x), DETIP_FX_FIELD("size.y", kF32, 12, emitterSetPrimitiveEllipsoid.size.y), DETIP_FX_FIELD("size.z", kF32, 16, emitterSetPrimitiveEllipsoid.size.z),
    DETIP_FX_FIELD("yawRange.min", kF32, 20, emitterSetPrimitiveEllipsoid.yawRange.min), DETIP_FX_FIELD("yawRange.max", kF32, 24, emitterSetPrimitiveEllipsoid.yawRange.max),
    DETIP_FX_FIELD("pitchRange.min", kF32, 28, emitterSetPrimitiveEllipsoid.pitchRange.min), DETIP_FX_FIELD("pitchRange.max", kF32, 32, emitterSetPrimitiveEllipsoid.pitchRange.max),
};
inline constexpr Field kEmitterTube[] = {
    DETIP_FX_FIELD("surfaceOnly", kI32, 4, emitterSetPrimitiveTube.surfaceOnly), DETIP_FX_FIELD("size.x", kF32, 8, emitterSetPrimitiveTube.size.x), DETIP_FX_FIELD("size.y", kF32, 12, emitterSetPrimitiveTube.size.y), DETIP_FX_FIELD("size.z", kF32, 16, emitterSetPrimitiveTube.size.z),
    DETIP_FX_FIELD("pitchRange.min", kF32, 20, emitterSetPrimitiveTube.pitchRange.min), DETIP_FX_FIELD("pitchRange.max", kF32, 24, emitterSetPrimitiveTube.pitchRange.max),
};
inline constexpr Field kEmitterPYR[] = {DETIP_FX_FIELD("pyr.p", kF32, 4, emitterSetPYR.pyr.p), DETIP_FX_FIELD("pyr.y", kF32, 8, emitterSetPYR.pyr.y), DETIP_FX_FIELD("pyr.r", kF32, 12, emitterSetPYR.pyr.r)};
inline constexpr Field kEmitterOffset[] = {DETIP_FX_FIELD("offset.x", kF32, 4, emitterSetPrimitiveOffset.offset.x), DETIP_FX_FIELD("offset.y", kF32, 8, emitterSetPrimitiveOffset.offset.y), DETIP_FX_FIELD("offset.z", kF32, 12, emitterSetPrimitiveOffset.offset.z)};
inline constexpr Field kEmitterSetDraw25D[] = {
    DETIP_FX_FIELD("aid", kAid, 8, emitterSetDraw25D.aid), DETIP_FX_FIELD("normalAid", kAid, 16, emitterSetDraw25D.normalAid), DETIP_FX_FIELD("isPerturbation", kI32, 24, emitterSetDraw25D.isPerturbation), DETIP_FX_FIELD("zMode", kI32, 28, emitterSetDraw25D.zMode),
    DETIP_FX_FIELD("mode", kI32, 32, emitterSetDraw25D.mode), DETIP_FX_FIELD("framesPerSec", kF32, 36, emitterSetDraw25D.framesPerSec), DETIP_FX_FIELD("framesPerSecVariation", kF32, 40, emitterSetDraw25D.framesPerSecVariation), DETIP_FX_FIELD("random1stFrame", kI32, 44, emitterSetDraw25D.random1stFrame),
    DETIP_FX_FIELD("flatToCamera", kI32, 48, emitterSetDraw25D.flatToCamera), DETIP_FX_FIELD("normalFromVelocity", kI32, 52, emitterSetDraw25D.normalFromVelocity), DETIP_FX_FIELD("blendMode", kI32, 56, emitterSetDraw25D.blendMode), DETIP_FX_FIELD("depthSort", kI32, 60, emitterSetDraw25D.depthSort),
    DETIP_FX_FIELD("specularColour.r", kU8, 64, emitterSetDraw25D.specularColour.r), DETIP_FX_FIELD("specularColour.g", kU8, 65, emitterSetDraw25D.specularColour.g), DETIP_FX_FIELD("specularColour.b", kU8, 66, emitterSetDraw25D.specularColour.b), DETIP_FX_FIELD("specularColour.a", kU8, 67, emitterSetDraw25D.specularColour.a),
    DETIP_FX_FIELD("specularSharpness", kF32, 68, emitterSetDraw25D.specularSharpness), DETIP_FX_FIELD("perturbationAmount", kF32, 72, emitterSetDraw25D.perturbationAmount),
    DETIP_FX_FIELD("perturbationHlTint.r", kU8, 76, emitterSetDraw25D.perturbationHlTint.r), DETIP_FX_FIELD("perturbationHlTint.g", kU8, 77, emitterSetDraw25D.perturbationHlTint.g), DETIP_FX_FIELD("perturbationHlTint.b", kU8, 78, emitterSetDraw25D.perturbationHlTint.b), DETIP_FX_FIELD("perturbationHlTint.a", kU8, 79, emitterSetDraw25D.perturbationHlTint.a),
    DETIP_FX_FIELD("spatialTexturing", kI32, 80, emitterSetDraw25D.spatialTexturing), DETIP_FX_FIELD("spatialDist1", kF32, 84, emitterSetDraw25D.spatialDist1), DETIP_FX_FIELD("spatialDist2", kF32, 88, emitterSetDraw25D.spatialDist2), DETIP_FX_FIELD("dontDesaturate", kI32, 92, emitterSetDraw25D.dontDesaturate),
    DETIP_FX_FIELD("unlit", kI32, 96, emitterSetDraw25D.unlit), DETIP_FX_FIELD("alphaToCoverage", kI32, 100, emitterSetDraw25D.alphaToCoverage),
};
inline constexpr Field kEmitterSetDrawPrimitive[] = {DETIP_FX_FIELD("type", kI32, 4, emitterSetDrawPrimitive.type)};
inline constexpr Field kEmitterCreate[] = {
    DETIP_FX_FIELD("typeId", kU8, 4, emitterCreate.typeId), DETIP_FX_FIELD("maxParticles", kU16, 6, emitterCreate.maxParticles), DETIP_FX_FIELD("particleAid", kAid, 8, emitterCreate.particleAid), DETIP_FX_FIELD("sfxCue", kText, 16, emitterCreate.sfxCue),
    DETIP_FX_FIELD("faceCamera", kI32, 144, emitterCreate.faceCamera), DETIP_FX_FIELD("widthHeightRatio", kF32, 148, emitterCreate.widthHeightRatio),
};
inline constexpr Field kEmitterSetReleaseRate[] = {DETIP_FX_FIELD("rate", kF32, 4, emitterSetReleaseRate.rate), DETIP_FX_FIELD("instant", kI32, 8, emitterSetReleaseRate.instant)};
inline constexpr Field kEmitterSetLifeTime[] = {DETIP_FX_FIELD("lifeTime", kF32, 4, emitterSetLifeTime.lifeTime), DETIP_FX_FIELD("forever", kI32, 8, emitterSetLifeTime.forever)};
inline constexpr Field kEmitterSetParticle[] = {DETIP_FX_FIELD("particleAid", kAid, 8, emitterSetParticle.particleAid)};
inline constexpr Field kEmitterSetHitSfx[] = {DETIP_FX_FIELD("smallParticleCue", kText, 4, emitterSetHitSfx.smallParticleCue), DETIP_FX_FIELD("largeParticleCue", kText, 132, emitterSetHitSfx.largeParticleCue)};
inline constexpr Field kEmitterSetHitFx[] = {DETIP_FX_FIELD("emitterAid", kAid, 8, emitterSetHitFx.emitterAid)};
inline constexpr Field kEmitterSetVelocityFromCentre[] = {
    DETIP_FX_FIELD("whichCentre", kI32, 4, emitterSetVelocityFromCentre.whichCentre), DETIP_FX_FIELD("velocity.min", kF32, 8, emitterSetVelocityFromCentre.velocity.min), DETIP_FX_FIELD("velocity.max", kF32, 12, emitterSetVelocityFromCentre.velocity.max),
    DETIP_FX_FIELD("inheritedVelocityScalar", kF32, 16, emitterSetVelocityFromCentre.inheritedVelocityScalar),
};
inline constexpr Field kEmitterSetVelocitySpray[] = {
    DETIP_FX_FIELD("whichAxis", kI32, 4, emitterSetVelocitySpray.whichAxis), DETIP_FX_FIELD("velocity.min", kF32, 8, emitterSetVelocitySpray.velocity.min), DETIP_FX_FIELD("velocity.max", kF32, 12, emitterSetVelocitySpray.velocity.max),
    DETIP_FX_FIELD("inheritedVelocityScalar", kF32, 16, emitterSetVelocitySpray.inheritedVelocityScalar),
    DETIP_FX_FIELD("direction.pitch.min", kF32, 20, emitterSetVelocitySpray.direction.pitch.min), DETIP_FX_FIELD("direction.pitch.max", kF32, 24, emitterSetVelocitySpray.direction.pitch.max),
    DETIP_FX_FIELD("direction.yaw.min", kF32, 28, emitterSetVelocitySpray.direction.yaw.min), DETIP_FX_FIELD("direction.yaw.max", kF32, 32, emitterSetVelocitySpray.direction.yaw.max),
    DETIP_FX_FIELD("direction.roll.min", kF32, 36, emitterSetVelocitySpray.direction.roll.min), DETIP_FX_FIELD("direction.roll.max", kF32, 40, emitterSetVelocitySpray.direction.roll.max),
    DETIP_FX_FIELD("boundRate.p", kF32, 44, emitterSetVelocitySpray.boundRate.p), DETIP_FX_FIELD("boundRate.y", kF32, 48, emitterSetVelocitySpray.boundRate.y), DETIP_FX_FIELD("boundRate.r", kF32, 52, emitterSetVelocitySpray.boundRate.r),
    DETIP_FX_FIELD("boundPhase.p", kF32, 56, emitterSetVelocitySpray.boundPhase.p), DETIP_FX_FIELD("boundPhase.y", kF32, 60, emitterSetVelocitySpray.boundPhase.y), DETIP_FX_FIELD("boundPhase.r", kF32, 64, emitterSetVelocitySpray.boundPhase.r),
    DETIP_FX_FIELD("boundPhaseAdd", kI32, 68, emitterSetVelocitySpray.boundPhaseAdd), DETIP_FX_FIELD("form", kI32, 72, emitterSetVelocitySpray.form),
    DETIP_FX_FIELD("size.x", kF32, 76, emitterSetVelocitySpray.size.x), DETIP_FX_FIELD("size.y", kF32, 80, emitterSetVelocitySpray.size.y), DETIP_FX_FIELD("size.z", kF32, 84, emitterSetVelocitySpray.size.z),
    DETIP_FX_FIELD("formMin.p", kF32, 88, emitterSetVelocitySpray.formMin.p), DETIP_FX_FIELD("formMin.y", kF32, 92, emitterSetVelocitySpray.formMin.y), DETIP_FX_FIELD("formMin.r", kF32, 96, emitterSetVelocitySpray.formMin.r),
    DETIP_FX_FIELD("formMax.p", kF32, 100, emitterSetVelocitySpray.formMax.p), DETIP_FX_FIELD("formMax.y", kF32, 104, emitterSetVelocitySpray.formMax.y), DETIP_FX_FIELD("formMax.r", kF32, 108, emitterSetVelocitySpray.formMax.r),
    DETIP_FX_FIELD("surfaceOnly", kI32, 112, emitterSetVelocitySpray.surfaceOnly), DETIP_FX_FIELD("velFromCentre", kI32, 116, emitterSetVelocitySpray.velFromCentre),
};
inline constexpr Field kEmitterSetJitter[] = {DETIP_FX_FIELD("range.x", kF32, 4, emitterSetJitter.range.x), DETIP_FX_FIELD("range.y", kF32, 8, emitterSetJitter.range.y), DETIP_FX_FIELD("range.z", kF32, 12, emitterSetJitter.range.z)};
inline constexpr Field kEmitterSetDrawModel[] = {DETIP_FX_FIELD("aid", kAid, 8, emitterSetDrawModel.aid)};
inline constexpr Field kEmitterSetScaleVariation[] = {DETIP_FX_FIELD("scaleGlobal", kF32, 4, emitterSetScaleVariation.scaleGlobal), DETIP_FX_FIELD("scaleVariation", kF32, 8, emitterSetScaleVariation.scaleVariation)};

#undef DETIP_FX_FIELD

inline constexpr std::span<const Field> kNoFields{};

// Every opcode with a record structure, from the game's opcode table.
inline constexpr OpCode kOpCodes[] = {
    {fx::opCode_General_End, "General_End", 8, kNoFields},
    {fx::opCode_Particle_SetRGBA, "Particle_SetRGBA", 16, kParticleSetRGBA},
    {fx::opCode_Particle_SetRGBARange, "Particle_SetRGBARange", 16, kParticleSetRGBARange},
    {fx::opCode_Particle_SetGravity, "Particle_SetGravity", 8, kParticleSetGravity},
    {fx::opCode_Particle_SetGravityRange, "Particle_SetGravityRange", 16, kParticleSetGravityRange},
    {fx::opCode_Particle_Initialise, "Particle_Initialise", 8, kNoFields},
    {fx::opCode_Particle_ScriptPause, "Particle_ScriptPause", 8, kParticleScriptPause},
    {fx::opCode_Particle_Die, "Particle_Die", 8, kNoFields},
    {fx::opCode_Particle_Disable, "Particle_Disable", 8, kNoFields},
    {fx::opCode_Particle_SetFadeAlpha, "Particle_SetFadeAlpha", 16, kParticleSetFadeAlpha},
    {fx::opCode_Particle_SetFadeRGB, "Particle_SetFadeRGB", 16, kParticleSetFadeRGB},
    {fx::opCode_Particle_SetMaxLifeTime, "Particle_SetMaxLifeTime", 8, kParticleSetMaxLifeTime},
    {fx::opCode_Particle_SetMaxLifeTimeRange, "Particle_SetMaxLifeTimeRange", 16, kParticleSetMaxLifeTimeRange},
    {fx::opCode_Particle_Set2DSpin, "Particle_Set2DSpin", 8, kParticleSet2DSpin},
    {fx::opCode_Particle_Set2DSpinRange, "Particle_Set2DSpinRange", 16, kParticleSet2DSpinRange},
    {fx::opCode_Particle_SetScale, "Particle_SetScale", 8, kParticleSetScale},
    {fx::opCode_Particle_SetScaleRange, "Particle_SetScaleRange", 16, kParticleSetScaleRange},
    {fx::opCode_Particle_SetFadeScale, "Particle_SetFadeScale", 16, kParticleSetFadeScale},
    {fx::opCode_Particle_SetPYRWithVelocity, "Particle_SetPYRWithVelocity", 16, kParticleSetPYRWithVelocity},
    {fx::opCode_Particle_SetHitParameters, "Particle_SetHitParameters", 8, kParticleSetHitParameters},
    {fx::opCode_Particle_SetWibble, "Particle_SetWibble", 56, kParticleSetWibble},
    {fx::opCode_Particle_End, "Particle_End", 8, kParticleEnd},
    {fx::opCode_Particle_SetDelay, "Particle_SetDelay", 16, kParticleSetDelay},
    {fx::opCode_Particle_SetSpinRange, "Particle_SetSpinRange", 32, kParticleSetSpinRange},
    {fx::opCode_Particle_SetHitVelocityScale, "Particle_SetHitVelocityScale", 16, kParticleSetHitVelocityScale},
    {fx::opCode_Particle_SetRandomHitSpin, "Particle_SetRandomHitSpin", 8, kNoFields},
    {fx::opCode_Particle_SetDrag, "Particle_SetDrag", 8, kParticleSetDrag},
    {fx::opCode_Particle_SetRock, "Particle_SetRock", 56, kParticleSetRock},
    {fx::opCode_Particle_OnHit_DebugPrint, "Particle_OnHit_DebugPrint", 72, kOnHitDebugPrint},
    {fx::opCode_Particle_OnHit_ExecAsset, "Particle_OnHit_ExecAsset", 40, kOnHitExecAsset},
    {fx::opCode_Particle_OnHit_InsertCheapSplat, "Particle_OnHit_InsertCheapSplat", 32, kOnHitInsertCheapSplat},
    {fx::opCode_Particle_OnHit_InsertWarp, "Particle_OnHit_InsertWarp", 24, kOnHitInsertWarp},
    {fx::opCode_Particle_OnHit_Bounce, "Particle_OnHit_Bounce", 40, kOnHitBounce},
    {fx::opCode_Particle_OnHit_PlayCue, "Particle_OnHit_PlayCue", 152, kOnHitPlayCue},
    {fx::opCode_Particle_OnHit_Die, "Particle_OnHit_Die", 16, kOnHitDie},
    {fx::opCode_Particle_OnHit_PlayFootStep, "Particle_OnHit_PlayFootStep", 24, kOnHitPlayFootStep},
    {fx::opCode_Particle_OnHit_InsertEmitter, "Particle_OnHit_InsertEmitter", 40, kOnHitInsertEmitter},
    {fx::opCode_Particle_OnHit_InsertRumble, "Particle_OnHit_InsertRumble", 40, kOnHitInsertRumble},
    {fx::opCode_Emitter_SetPrimitivePoint, "Emitter_SetPrimitivePoint", 8, kNoFields},
    {fx::opCode_Emitter_SetPrimitiveLine, "Emitter_SetPrimitiveLine", 8, kEmitterLine},
    {fx::opCode_Emitter_SetPrimitiveCircle, "Emitter_SetPrimitiveCircle", 24, kEmitterCircle},
    {fx::opCode_Emitter_SetPrimitiveEllipse, "Emitter_SetPrimitiveEllipse", 24, kEmitterEllipse},
    {fx::opCode_Emitter_SetPrimitiveFrame, "Emitter_SetPrimitiveFrame", 24, kEmitterFrame},
    {fx::opCode_Emitter_SetPrimitiveCuboid, "Emitter_SetPrimitiveCuboid", 24, kEmitterCuboid},
    {fx::opCode_Emitter_SetPrimitiveSphere, "Emitter_SetPrimitiveSphere", 32, kEmitterSphere},
    {fx::opCode_Emitter_SetPrimitiveEllipsoid, "Emitter_SetPrimitiveEllipsoid", 40, kEmitterEllipsoid},
    {fx::opCode_Emitter_SetPrimitiveTube, "Emitter_SetPrimitiveTube", 32, kEmitterTube},
    {fx::opCode_Emitter_SetPrimitivePYR, "Emitter_SetPrimitivePYR", 16, kEmitterPYR},
    {fx::opCode_Emitter_SetPrimitiveSpin, "Emitter_SetPrimitiveSpin", 16, kEmitterPYR},
    {fx::opCode_Emitter_SetPrimitiveOffset, "Emitter_SetPrimitiveOffset", 16, kEmitterOffset},
    {fx::opCode_Emitter_SetBasePYR, "Emitter_SetBasePYR", 16, kEmitterPYR},
    {fx::opCode_Emitter_SetBaseSpin, "Emitter_SetBaseSpin", 16, kEmitterPYR},
    {fx::opCode_Emitter_SetDraw25D, "Emitter_SetDraw25D", 104, kEmitterSetDraw25D},
    {fx::opCode_Emitter_SetDrawPrimitive, "Emitter_SetDrawPrimitive", 8, kEmitterSetDrawPrimitive},
    {fx::opCode_Emitter_Create, "Emitter_Create", 152, kEmitterCreate},
    {fx::opCode_Emitter_SetReleaseRate, "Emitter_SetReleaseRate", 16, kEmitterSetReleaseRate},
    {fx::opCode_Emitter_SetLifeTime, "Emitter_SetLifeTime", 16, kEmitterSetLifeTime},
    {fx::opCode_Emitter_SetParticle, "Emitter_SetParticle", 16, kEmitterSetParticle},
    {fx::opCode_Emitter_SetHitSfx, "Emitter_SetHitSfx", 264, kEmitterSetHitSfx},
    {fx::opCode_Emitter_SetHitFx, "Emitter_SetHitFx", 16, kEmitterSetHitFx},
    {fx::opCode_Emitter_SetVelocityFromCentre, "Emitter_SetVelocityFromCentre", 24, kEmitterSetVelocityFromCentre},
    {fx::opCode_Emitter_SetVelocitySpray, "Emitter_SetVelocitySpray", 120, kEmitterSetVelocitySpray},
    {fx::opCode_Emitter_SetJitter, "Emitter_SetJitter", 16, kEmitterSetJitter},
    {fx::opCode_Emitter_SetDrawModel, "Emitter_SetDrawModel", 16, kEmitterSetDrawModel},
    {fx::opCode_Emitter_SetScaleVariation, "Emitter_SetScaleVariation", 16, kEmitterSetScaleVariation},
};

// The bytes a kind's member holds (text: its array's, given by the member).
constexpr uint32_t KindBytes(Kind kind) {
  switch (kind) {
    case Kind::kU8: return 1;
    case Kind::kU16: return 2;
    case Kind::kI32:
    case Kind::kU32:
    case Kind::kF32: return 4;
    case Kind::kAid: return fx::kOpCodeAidBytes;
    case Kind::kText: return 0;
  }
  return 0;
}

// Every member's size is its kind's, and every one fits the retail record it comes from.
consteval bool FieldsMatchMembers() {
  for (const OpCode& op : kOpCodes) {
    for (const Field& field : op.fields) {
      const uint32_t bytes = field.kind == Kind::kText ? field.bytes : KindBytes(field.kind);
      if (field.bytes != bytes || field.at + bytes > op.size || field.member + field.bytes > sizeof(fxNextGenOpCode_s)) {
        return false;
      }
    }
  }
  return true;
}
static_assert(FieldsMatchMembers(), "an fx opcode field's kind does not match its member, or runs past its record");

// The opcode of a name, or null.
inline const OpCode* FindOpCode(std::string_view name) {
  for (const OpCode& op : kOpCodes) {
    if (op.name == name) {
      return &op;
    }
  }
  return nullptr;
}

// The opcode of a number, or null.
inline const OpCode* FindOpCode(int32_t opcode) {
  for (const OpCode& op : kOpCodes) {
    if (op.opcode == opcode) {
      return &op;
    }
  }
  return nullptr;
}

// The fxemitter and fxparticle loaders' load: the json's "opCodes" as one block of fxNextGenOpCode_s, General_End last.
bool LoadOpCodes(const LoadRequest& request, Loaded& out, std::string* problem);

}  // namespace detip::native::assets::fxopcodes
