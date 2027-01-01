#pragma once

// fx, native: the functions of the effects and the next generation particle system that have native versions, by the
// source file they mirror. Each is marked with its guest symbol where it is defined.
//
// An effect's constructor takes the memory its caller allocated (operator new on the guest; Allocate natively) and
// returns it built. Each effect class's vtable is an arena object built on first use (effectXGetFuncs, native only and
// unmarked: the guest's tables are constant data); its slots call the class's native functions on the effect they are
// given, and a slot whose guest function has no native version is null.
//
// Not native, and why:
// - The scene effects' draws and draw set ups (effectPerturbation::preDrawSetup and
//   effectPerturbationEmitter::preDrawSetup, which only call effectPerturbation::generalSetup; the draws stage 1 left
//   generated). The particles' draws are native (fx_draw.h) and go into the main device's effects record
//   (game/render/render_effects.h). The constructors and destructors that make or release a GPU resource are native,
//   the resource calls pending.
// - The file system functions stage 1 keeps in fx_effect_base.cpp (fsWriteFile, fsGetFileSystemType,
//   fsCheckFileExists, fsSetFileOffset, fsLoadFile, meLoadFileCompleted): they belong to fs and drive the console's
//   overlapped file IO and volumes.
// - No fx function serialises anything.

#include <cstdint>

#include "game/cam/cam_types.h"
#include "game/fx/fx_types.h"
#include "ml/ml_types.h"

namespace detip::native::fx {

// fx_effect/fx_effect_base.cpp
void effectNullDraw(effectBase* effect, gpu::D3DDevice* device);
void effectNullMessage(effectBase* effect, const obj::objMsg_s* msg);
const effectFuncs_s* effectBaseGetFuncs();
effectBase* effectBase__effectBase(effectBase* self, app::appScene_s* scene, uint32_t list);
void sceneEffectPrepareVisibility(effectBase* self);
effectBase* effectBase__vector_deleting_dtor(effectBase* self, uint32_t flags);

// fx_effect/fx_effect_main.cpp
void effectMainKillEffect(effectBase* self);

// fx_effect/fx_effect_disintegrate.cpp
const effectFuncs_s* effectDisintegrateGetFuncs();
effectDisintegrate* effectDisintegrate__vector_deleting_dtor(effectDisintegrate* self, uint32_t flags);
void effectDisintegrate__dtor(effectDisintegrate* self);
void effectDisintegrate__sendMsg(effectDisintegrate* self, const obj::objMsg_s* msg);
effectDisintegrate* effectDisintegrate__effectDisintegrate(effectDisintegrate* self, app::appScene_s* scene, avatar::avatarInst_s* avatar, const ml::mlVec* target, effectDisintegrateCallback callback, avatar::avatarInst_s* callbackAvatar, void* callbackData);
int32_t effectDisintegrate__tick(effectDisintegrate* self, float dt);
void effectDisintegrate__initParticles(effectDisintegrate* self, avatar::avatarInst_s* avatar);
void effectDisintegrate__renderToTexture(effectDisintegrate* self, avatar::avatarInst_s* avatar);
void effectDisintegrate__preDrawSetup(effectDisintegrate* self);
void effectDisintegrate__draw(effectDisintegrate* self);
void meGetBoundingExtents(avatar::avatarInst_s* avatar, ml::mlVec* centre, ml::mlVec* right, ml::mlVec* up, float* radius);
void meGetUnitCameraVectors(ml::mlVec* right, ml::mlVec* up);

// fx_effect/fx_effect_dizzystars.cpp
const effectFuncs_s* effectDizzyStarsGetFuncs();
effectDizzyStars* effectDizzyStars__vector_deleting_dtor(effectDizzyStars* self, uint32_t flags);
void effectDizzyStars__dtor(effectDizzyStars* self);
void effectDizzyStars__sendMsg(effectDizzyStars* self, const obj::objMsg_s* msg);
int32_t effectDizzyStars__tick(effectDizzyStars* self, float dt);

// fx_effect/fx_effect_electricity.cpp
const effectFuncs_s* effectElectricityGetFuncs();
effectElectricity* effectElectricity__vector_deleting_dtor(effectElectricity* self, uint32_t flags);
void effectElectricity__dtor(effectElectricity* self);
void effectElectricity__sendMsg(effectElectricity* self, const obj::objMsg_s* msg);
effectElectricity* effectElectricity__effectElectricity(effectElectricity* self, app::appScene_s* scene, avatar::avatarInst_s* avatar, const char* aid, const uint8_t* overrideAid);
int32_t effectElectricity__tick(effectElectricity* self, float dt);

// fx_effect/fx_effect_fadeout.cpp
const effectFuncs_s* effectFadeOutGetFuncs();
int32_t effectFadeOut__tick(effectFadeOut* self, float dt);
void effectFadeOut__sendMsg(effectFadeOut* self, const obj::objMsg_s* msg);

// fx_effect/fx_effect_perturbation.cpp
const effectFuncs_s* effectPerturbationGetFuncs();
effectPerturbation* effectPerturbation__scalar_deleting_dtor(effectPerturbation* self, uint32_t flags);
void effectPerturbation__dtor(effectPerturbation* self);
void effectPerturbation__sendMsg(effectPerturbation* self, const obj::objMsg_s* msg);
effectPerturbation* effectPerturbation__effectPerturbation(effectPerturbation* self, app::appScene_s* scene, uint32_t flags, const ml::mlVec* pos, db::dbTexture_s* perturbationTexture, db::dbTexture_s* colourTexture, float amount, float size, float sizeChange, float lifetime, float fadeFraction, const ml::mlVec* velocity, float gravity, float aspect, uint32_t tint, uint32_t highlightTint, avatar::avatarInst_s* actor, float initialTicks);
int32_t effectPerturbation__tick(effectPerturbation* self, float dt);
void effectPerturbation__draw(effectPerturbation* self);

// fx_effect/fx_effect_perturbationemitter.cpp
const effectFuncs_s* effectPerturbationEmitterGetFuncs();
int32_t effectPerturbationEmitter__tick(effectPerturbationEmitter* self, float dt);
void effectPerturbationEmitter__draw(effectPerturbationEmitter* self);

// fx_effect/fx_effect_screenblur.cpp
const effectFuncs_s* effectScreenBlurGetFuncs();
effectScreenBlur* effectScreenBlur__effectScreenBlur(effectScreenBlur* self, app::appScene_s* scene, float fadeInTime, float holdTime, uint32_t manualTime, uint32_t holdForever, float strength);
int32_t effectScreenBlur__tick(effectScreenBlur* self, float dt);
int32_t effectScreenBlur__tickInternal(effectScreenBlur* self, float dt);
void effectScreenBlur__draw(effectScreenBlur* self);
// The blur made on a block of its own (operator new and the constructor, which its makers inline), null when the
// block is not had; and the blur let go (holdForever cleared, so it ends once held for its hold time).
effectScreenBlur* effectScreenBlurNew(app::appScene_s* scene, uint32_t manualTime, uint32_t holdForever, float fadeInTime, float holdTime, float strength);
void effectScreenBlurRelease(effectScreenBlur* blur);

// fx_effect/fx_effect_starflare.cpp
const effectFuncs_s* effectStarFlareGetFuncs();
effectStarFlare* effectStarFlare__scalar_deleting_dtor(effectStarFlare* self, uint32_t flags);
void effectStarFlare__dtor(effectStarFlare* self);
int32_t effectStarFlare__tick(effectStarFlare* self, float dt);
effectStarFlare* effectStarFlare__effectStarFlare(effectStarFlare* self, app::appScene_s* scene, ml::mlVec pos, const uint8_t* aid, float size, float timer);

// fx_effect/fx_effect_pinata/fx_effect_pinata_crocodiletears.cpp
const effectFuncs_s* effectPinataCrocodileTearsGetFuncs();
effectPinataCrocodileTears* effectPinataCrocodileTears__scalar_deleting_dtor(effectPinataCrocodileTears* self, uint32_t flags);
void effectPinataCrocodileTears__dtor(effectPinataCrocodileTears* self);
void effectPinataCrocodileTears__sendMsg(effectPinataCrocodileTears* self, const obj::objMsg_s* msg);
int32_t effectPinataCrocodileTears__tick(effectPinataCrocodileTears* self, float dt);

// fx_effect/fx_effect_pinata/fx_effect_pinata_darkenground.cpp
const effectFuncs_s* effectPinataDarkenGroundGetFuncs();
effectPinataDarkenGround* effectPinataDarkenGround__scalar_deleting_dtor(effectPinataDarkenGround* self, uint32_t flags);
void effectPinataDarkenGround__dtor(effectPinataDarkenGround* self);
int32_t effectPinataDarkenGround__tick(effectPinataDarkenGround* self, float dt);
effectPinataDarkenGround* effectPinataDarkenGround__effectPinataDarkenGround(effectPinataDarkenGround* self, app::appScene_s* scene, const ml::mlVec* pos, const char* aid, uint32_t strong);

// fx_effect/fx_effect_pinata/fx_effect_pinata_evolve.cpp
const effectFuncs_s* effectPinataEvolveGetFuncs();
effectPinataEvolve* effectPinataEvolve__scalar_deleting_dtor(effectPinataEvolve* self, uint32_t flags);
void effectPinataEvolve__dtor(effectPinataEvolve* self);
void effectPinataEvolve__sendMsg(effectPinataEvolve* self, const obj::objMsg_s* msg);
effectPinataEvolve* effectPinataEvolve__effectPinataEvolve(effectPinataEvolve* self, app::appScene_s* scene, avatar::avatarInst_s* avatar, const char* texture, uint32_t timed);
int32_t effectPinataEvolve__tick(effectPinataEvolve* self, float dt);
int32_t effectPinataEvolve__setTimeLeft(effectPinataEvolve* self);
void effectPinataEvolveBlurScreen(app::appScene_s* scene, const ml::mlVec* pos);
int32_t effectPinataEvolveTestGround(const diggablesurface::diggablesurfaceInst_s* surface, const ml::mlVec* point, hit::HitResult_s* hit);

// fx_effect/fx_effect_pinata/fx_effect_pinata_mist.cpp
effectPinataMist* effectPinataMist__effectPinataMist(void* memory, app::appScene_s* scene, const char* aid);
const effectFuncs_s* effectPinataMistGetFuncs();
effectPinataMist* effectPinataMist__vector_deleting_dtor(effectPinataMist* self, uint32_t flags);
void effectPinataMist__dtor(effectPinataMist* self);
int32_t effectPinataMist__tick(effectPinataMist* self, float dt);
void effectPinataMist__sendMsg(effectPinataMist* self, const obj::objMsg_s* msg);

// fx_effect/fx_effect_pinata/fx_effect_pinata_rainbow.cpp
const effectFuncs_s* effectPinataRainbowGetFuncs();
effectPinataRainbow* effectPinataRainbow__scalar_deleting_dtor(effectPinataRainbow* self, uint32_t flags);
void effectPinataRainbow__dtor(effectPinataRainbow* self);
void effectPinataRainbowShowAt(effectPinataRainbow* rainbow, float yaw);
effectPinataRainbow* effectPinataRainbow__effectPinataRainbow(effectPinataRainbow* self, app::appScene_s* scene, const char* texture, obj::objInst_s* owner, float hours);
int32_t effectPinataRainbow__tick(effectPinataRainbow* self, float dt);

// fx_effect/fx_effect_pinata/fx_effect_pinata_reform.cpp
const effectFuncs_s* effectPinataReformGetFuncs();
effectPinataReform* effectPinataReform__scalar_deleting_dtor(effectPinataReform* self, uint32_t flags);
void effectPinataReform__dtor(effectPinataReform* self);
int32_t effectPinataReform__setStage(effectPinataReform* self, int32_t stage);
void effectPinataRainbowSetFadeHour(effectPinataRainbow* rainbow);
effectPinataReform* effectPinataReform__effectPinataReform(effectPinataReform* self, app::appScene_s* scene, avatar::avatarInst_s* avatar, const char* aid, const char* aidB);
int32_t effectPinataReform__tick(effectPinataReform* self, float dt);
void effectPinataReform__initParticles(effectPinataReform* self);
void effectPinataReform__preDrawSetup();
void effectPinataReform__draw(effectPinataReform* self);

// fx_effect/fx_effect_pinata/fx_effect_pinata_sting.cpp
const effectFuncs_s* effectPinataStingGetFuncs();
effectPinataSting* effectPinataSting__scalar_deleting_dtor(effectPinataSting* self, uint32_t flags);
void effectPinataSting__dtor(effectPinataSting* self);
effectPinataSting* effectPinataSting__effectPinataSting(effectPinataSting* self, app::appScene_s* scene, avatar::avatarInst_s* stinger, avatar::avatarInst_s* target, const uint8_t* aid);
int32_t effectPinataSting__tick(effectPinataSting* self, float dt);
void effectPinataSting__randomisePoints(effectPinataSting* self);

// fx_effect/fx_effect_pinata/fx_effect_pinata_unicornheal.cpp
const effectFuncs_s* effectPinataUnicornHealGetFuncs();
int32_t effectPinataUnicornHeal__tick(effectPinataUnicornHeal* self, float dt);
void effectPinataUnicornHeal__sendMsg(effectPinataUnicornHeal* self, const obj::objMsg_s* msg);
void effectPinataSting__initBolt(effectPinataSting* self, ml::mlVec* from, ml::mlVec* to, const uint8_t* aid, uint32_t level, float time);

// fx_effect/fx_effect_pinata/fx_effect_pinata_vampire.cpp
const effectFuncs_s* effectPinataVampireGetFuncs();
effectPinataVampire* effectPinataVampire__scalar_deleting_dtor(effectPinataVampire* self, uint32_t flags);
void effectPinataVampire__dtor(effectPinataVampire* self);
void effectPinataVampire__sendMsg(effectPinataVampire* self, const obj::objMsg_s* msg);
effectPinataVampire* effectPinataVampire__effectPinataVampire(effectPinataVampire* self, app::appScene_s* scene, avatar::avatarInst_s* vampire, avatar::avatarInst_s* victim, const char* tag);
int32_t effectPinataVampire__tick(effectPinataVampire* self, float dt);

// fx_effect/fx_effect_pinata/fx_effect_pinata_wake.cpp
const effectFuncs_s* effectPinataWakeGetFuncs();
effectPinataWake* effectPinataWake__effectPinataWake(effectPinataWake* self, app::appScene_s* scene, db::dbTexture_s* texture, db::dbTexture_s* texture2, avatar::avatarInst_s* avatar);
int32_t effectPinataWake__tick(effectPinataWake* self, float dt);
void effectPinataWake__preDrawSetup(effectPinataWake* self, gpu::D3DDevice* device);
void effectPinataWake__draw(effectPinataWake* self);

// fx_nextgen/fx_nextgen_avatar.cpp
const avatar::avatarVolumeUnit_s* fxNextGenAvatar_meGetNextVolume(const avatar::avatarInst_s* avatar, uint32_t mask, const avatar::avatarVolumeUnit_s* previous);
int32_t fxNextGenAvatarGetVolume(avatar::avatarInst_s* avatar, float* radius, ml::mlVec* position, uint32_t mask, Ptr<const avatar::avatarVolumeUnit_s>* iterator);
int32_t fxNextGenAvatarGetLocator(avatar::avatarInst_s* avatar, ml::mlVec* position, ml::mlRot_s* rotation, uint32_t id, Ptr<const db::dbLocatorUnit_s>* iterator);

// fx_nextgen/fx_nextgen_dynamics.cpp
fxNextGenLastHit_s* fxNextGenGetLastHit();
void fxNextGenDynamicsSetSpin(fxNextGenDynamics_s* dynamics, const ml::mlRot_s* spin);
uint32_t meTestHitOnModels(const ml::mlVec* from, ml::mlVec* to, uint32_t mask, uint32_t ignore, uint32_t flags, app::appScene_s* scene, float radius);
void fxNextGenDynamicsBounce(fxNextGenDynamics_s* dynamics);
uint32_t fxNextGenDynamicsTick(app::appScene_s* scene, fxNextGenDynamics_s* dynamics, uint32_t* result, fxNextGenParticle_s* particle, float dt);
uint32_t meTestHitOnCamera(const ml::mlVec* from, ml::mlVec* to, ml::mlVec* normalOut);
uint32_t supportProjectSphereToScreenRect(const cam::camViewport_s* viewport, ml::mlVec2* outMax, ml::mlVec2* outMin, const ml::mlVec* centre, float radius, float aspect, float focal);
void fxNextGenEmitterSetParticle(fxNextGenEmitter_s* emitter, const fxNextGenOpCode_s* program, const uint8_t* aid);
fxNextGenEmitter_s* fxNextGenEmitterCreateInSlot(fxNextGenSceneWorkspace_s* workspace, const fxNextGenOpCode_s* program, const uint8_t* aid, uint32_t capacity, const ml::mlVec* pos, const ml::mlRot_s* rot);
void fxNextGenEmitterFree(fxNextGenEmitter_s* emitter);

// fx_nextgen/fx_nextgen_emitter/fx_nextgen_emitter_opcode.cpp
int32_t fxNextGenCompareEmitterFarFirst(const void* a, const void* b);
int32_t fxNextGenSortEmittersFarFirst(fxNextGenEmitterGroup_s* group, const ml::mlVec* eye);
void fxNextGenEmitterReleaseAssets(fxNextGenEmitter_s* emitter);
uint32_t fxNextGenEmitterSetSpriteParams(fxNextGenEmitter_s* emitter, db::dbTexture_s* texture, db::dbTexture_s* texture2, uint32_t zMode, uint32_t animMode, uint32_t randomStart, uint32_t billboard, uint32_t velocityNormal, uint32_t blend, uint32_t sort, uint32_t specularColour, uint32_t mask, uint32_t revSubtract, uint32_t unlit, uint32_t alphaToMask, float fps, float fpsVariance, float specularPower, float maskRadius, float param3);
int32_t fxNextGenEmitterOpcodeReExecEmitter(fxNextGenSceneWorkspace_s* workspace, fxNextGenEmitter_s* emitter, const fxNextGenOpCode_s** cursor, const fxNextGenOpCode_s* program, db::dbTexture_s* texture, db::dbTexture_s* texture2, const avatar::dbOpCodeRunTime_s* runTime);

// fx_nextgen/fx_nextgen_emitter/fx_nextgen_emitter_tick.cpp
const fxNextGenOpCode_s* fxNextGenEmitterFindOpcode(const fxNextGenOpCode_s* stream, int32_t opcode);
uint32_t meEmitterCanBeFreed(const fxNextGenEmitter_s* emitter);
void fxNextGenEmitterSpawnParticle(app::appScene_s* scene, fxNextGenEmitter_s* emitter, float dt);
void fxNextGenEmitterForceTickInstant(app::appScene_s* scene, fxNextGenEmitter_s* emitter);
void fxNextGenEmitterFreeAllParticles(fxNextGenEmitter_s* emitter);
void fxNextGenEmitterGetInitialParticleVelocity(fxNextGenEmitter_s* emitter, const ml::mlVec* start, ml::mlVec* out);
void fxNextGenEmitter_meAddRandomBoxOffset(const fxNextGenEmitter_s* emitter, ml::mlVec* pos);
void meUpdatePrimitiveCentre(fxNextGenEmitter_s* emitter, float dt);
void meCalculateParticleStartPos(fxNextGenEmitter_s* emitter, ml::mlVec* out);
void meInitParticle(fxNextGenEmitter_s* emitter, fxNextGenParticle_s* particle);
void fxNextGenEmitterUpdateParticles(app::appScene_s* scene, fxNextGenEmitter_s* emitter, float dt);
uint32_t fxNextGenEmitterTickSecs(app::appScene_s* scene, fxNextGenEmitter_s* emitter, float dt);
void fxNextGenParticleReset(fxNextGenParticle_s* particle);

// fx_nextgen/fx_nextgen_particle/fx_nextgen_particle_draw.cpp
fxNextGenParticleSortList_s* fxNextGenGetParticleSortList();
int32_t meFindParticlesPerFrame(fxNextGenEmitter_s* emitter, uint8_t* counts);
int32_t fxNextGenCompareParticleFarFirst(const void* a, const void* b);
int32_t meSortParticles(fxNextGenEmitter_s* emitter);
void fxNextGenParticleInitFrameAnim(const fxNextGenEmitter_s* emitter, fxNextGenParticle_s* particle);

// fx_nextgen/fx_nextgen_particle/fx_nextgen_particle_opcode.cpp
void fxNextGenParticle_meCalculateFade(fxNextGenFade_s* fade, uint32_t r, uint32_t g, uint32_t b, float time);
uint32_t meWait(const fxNextGenParticle_s* particle, const opCode_Particle_ScriptPause_Structure_s* record);
void fxNextGenParticle_meTickFadeTargets(fxNextGenFade_s* fade, float dt);
void fxNextGenSceneTick(fxNextGenSceneWorkspace_s* workspace);
uint32_t fxNextGenParticleOpcodeExec(fxNextGenParticle_s* particle, Ptr<const fxNextGenOpCode_s>* cursor);

// fx_nextgen/fx_nextgen_particle/fx_nextgen_particle_tick.cpp
void meProcessHit(app::appScene_s* scene, fxNextGenParticle_s* particle, uint32_t* result);
const fxNextGenOpCode_s* fxNextGenParticle_meFindScriptPause(fxNextGenParticle_s* particle);
void meGetHitSurfaceWpPyr(const ml::mlVec* pos, ml::mlVec* outPos, ml::mlRot_s* outPyr);
uint32_t fxNextGenParticleUpdate(app::appScene_s* scene, fxNextGenParticle_s* particle, uint32_t* outHit, int32_t* outFirstHit, float dt);
void fxNextGenParticleSetWibble(fxNextGenParticle_s* particle, const ml::mlVec* phase, uint32_t randomPhase, const ml::mlVec* rate, const ml::mlVec* min, const ml::mlVec* max);
void fxNextGenParticleSetRock(fxNextGenParticle_s* particle, const ml::mlRot_s* value, uint32_t random, const ml::mlRot_s* rate, const ml::mlRot_s* min, const ml::mlRot_s* max);
uint32_t meOnHit(app::appScene_s* scene, fxNextGenParticle_s* particle);

// fx_nextgen/fx_nextgen_scene.cpp
int32_t fxNextGenAllocEmitterSlot(fxNextGenSceneWorkspace_s* workspace, int32_t level, const fxNextGenOpCode_s* program, const uint8_t* aid, uint32_t capacity, const ml::mlVec* pos, const ml::mlRot_s* rot, uint32_t second);
int32_t fxNextGenSceneExecAsset(fxNextGenSceneWorkspace_s* workspace, const uint8_t* aid, const avatar::dbOpCodeRunTime_s* runTime);
void fxNextGenSceneLetEmitterGo(fxNextGenSceneWorkspace_s* workspace, int32_t handle);

}  // namespace detip::native::fx
