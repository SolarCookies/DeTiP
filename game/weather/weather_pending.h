#pragma once

// weather, native: what the native weather code calls that has no native version yet. Declared only, with the guest
// symbol each stands for; they get their definitions when their modules go native.
//
// A few are not guest functions but fields the original reads inline from structures that have no native layout yet
// (the scene, its clock, the post process constants, the last frame's camera). They are declared as accessors, with
// the guest address or offset the original reads, and are replaced by plain field reads once those structures are
// native. The scene's tick and pause seconds and the game's time scale come from cam_pending.h.

#include <cstdint>

#include "game/anim/anim_pending.h"  // asset::meFindUnitByData, asset::assetManCloseData
#include "game/asset/asset.h"
#include "game/audio/audio.h"
#include "game/cam/cam_pending.h"    // app::appSceneGetPauseSecs, app::appSceneGetTickSecs, app::appGetTimeScale, d3dx::D3DXMatrixMultiply
#include "game/scene/scene_fwd.h"
#include "game/scene/scene_sfx.h"
#include "game/weather/weather_types.h"
#include "lib/maths/maths.h"
#include "ml/ml_types.h"

namespace detip::native::libcmt {

// strncpy_s(dst, size, src, count) (sub_82ADE340): at most count characters of src copied into the size bytes of dst,
// terminated. Every caller here copies an asset id with (128, 127).
int32_t strncpy_s(char* dst, uint32_t size, const char* src, uint32_t count);

}  // namespace detip::native::libcmt

namespace detip::native::gpu {

// D3DResource_Release(resource) (D3DResource_Release, 0x8265CDA8): a reference to a vertex buffer given back.
void D3DResource_Release(D3DVertexBuffer* resource);

// D3DDevice_CreateVertexBuffer(length, usage, pool) (D3DDevice_CreateVertexBuffer, 0x8265CEE0): a new vertex buffer.
D3DVertexBuffer* D3DDevice_CreateVertexBuffer(uint32_t length, uint32_t usage, uint32_t pool);

}  // namespace detip::native::gpu

namespace detip::native::pinata {

struct pinataClockState_s;  // the game clock's state

// The clock state's +4: the seconds of the day. Read inline.
float pinataClockStateGetSecondsOfDay(const pinataClockState_s* state);

// The clock state's +12: the seconds the clock moved this frame. Read inline.
float pinataClockStateGetSecondsDelta(const pinataClockState_s* state);

}  // namespace detip::native::pinata

namespace detip::native::thread {

struct threadSpinLockNested_s;  // a spin lock the owning thread may take again

// threadSpinLockNestedLock(lock) (sub_8228D8C0).
void threadSpinLockNestedLock(threadSpinLockNested_s* lock);

// threadSpinLockNestedUnlock(lock) (sub_8220AEA0): one level less, freed at the last. Inlined by the original.
void threadSpinLockNestedUnlock(threadSpinLockNested_s* lock);

}  // namespace detip::native::thread

namespace detip::native::app {

// The scene's fog colour at +564: alpha, red, green, blue, then a word set to 1. meFogTick writes it inline.
float* appSceneGetFogColour(appScene_s* scene);

// The scene's sound units at +3504. Read inline.
scene::sceneSfx_s* appSceneGetSfx(appScene_s* scene);

// The scene's game clock state: its +18944, that one's +2276, that one's +19204. Read inline.
pinata::pinataClockState_s* appSceneGetClockState(appScene_s* scene);

}  // namespace detip::native::app

namespace detip::native::scene {

// meUnitReset, sceneSfxUnitRequestHash, sceneSfxUnitRelease, sceneSfxOneShotHash and sceneSfxGetLock are native in
// game/scene/scene_sfx.h.

// sceneEffectCreateCameraSplash(scene, perturbationAid, highlightAid) (sub_8225ECB8): a rain drop on the camera lens.
void sceneEffectCreateCameraSplash(app::appScene_s* scene, const char* perturbationAid, const char* highlightAid);

// scenePinataEffectCreateRipple(scene, position, aid, sizeLand, sizeWater) (sub_8253D768): a rain ripple, at random
// round the camera without a position.
void scenePinataEffectCreateRipple(app::appScene_s* scene, const ml::mlVec* position, const char* aid, float sizeLand, float sizeWater);

}  // namespace detip::native::scene

namespace detip::native::support {

// supportPinataTimeIsBetweenHours(state, from, to) (sub_825A4870): nonzero when the clock's time of day is from the hour
// from to the hour to, wrapping over midnight.
int32_t supportPinataTimeIsBetweenHours(const pinata::pinataClockState_s* state, float from, float to);

}  // namespace detip::native::support

namespace detip::native::audio {

// audioCueGetPlayingStatus, audioCueIdGetToken and the weather's cue names (audioMainGetWeatherCue) are native in
// game/audio/audio.h.

}  // namespace detip::native::audio

namespace detip::native::drawcommon {

// drawCommonGetPrevCamPos(out) (sub_82203FE0): where the camera was when the last frame was drawn.
void drawCommonGetPrevCamPos(ml::mlVec* out);

// The camera the last frame was drawn with (g_camMainWorkspace + 0x5838, 0x82C3A580): its projection, then its view
// at +0x40. Read inline.
const ml::mlMtx44* drawCommonGetPrevCamProjection();
const ml::mlMtx44* drawCommonGetPrevCamView();

// g_camMainWorkspace + 0x58D0 (0x82C3A618): nonzero once that camera is kept. Read inline.
uint32_t drawCommonGetPrevCamValid();

// 0x82BEFE2C + 8: nonzero on a camera cut, when the last frame's camera is not used. Read inline.
uint32_t drawCommonGetCameraCut();

}  // namespace detip::native::drawcommon

namespace detip::native::post {

// postSetDarknessTint(r, g, b, desaturation, gain, instant) (sub_822065B0).
void postSetDarknessTint(float r, float g, float b, float desaturation, float gain, uint32_t instant);

// The post process' heat haze constants (g_dofParam0 + 32, 0x82BF2D18). Written inline.
weather::weatherPostHeatHaze_s* postGetHeatHazeParams();

}  // namespace detip::native::post

namespace detip::native::serialise {
struct serialiseStream_s;
}  // namespace detip::native::serialise

namespace detip::native::ml {

// mlThreadId(): the calling thread's slot, 0 to 5 (KeTlsGetValue of the thread id slot, inlined).
uint32_t mlThreadId();

// mlMtxStackTranslate(x, y, z) (sub_82246C08) and mlMtxStackRotRad(axis, angle) (sub_82246B88): the calling thread's top
// matrix translated, or turned about 'x', 'y' or 'z'.
void mlMtxStackTranslate(float x, float y, float z);
void mlMtxStackRotRad(uint32_t axis, float angle);

}  // namespace detip::native::ml

namespace detip::native::weather {

// weatherExtractLightColours(aid, tableA, tableB) (sub_822A5AE8): the hourly tables from a two row texture asset; tableB
// may be null.
void weatherExtractLightColours(const char* aid, HourlyTable* tableA, HourlyTable* tableB);

// weatherExtractHighLowSkyColours(aid, high, low) (sub_822A62E8): the sky's high and low hourly tables from its ramp.
void weatherExtractHighLowSkyColours(const char* aid, HourlyTable* high, HourlyTable* low);

// The meshes the components build in their vertex buffers, from their definitions.
void weatherComponentsCloudTextured_meGenerateMeshVertices(cloudTexturedInstance* instance, const cloudTexturedDefinition_s* definition);  // sub_8229C678
void weatherComponentsHorizonCloud_meGenerateMeshVertices(horizonCloudInstance* instance, const horizonCloudDefinition_s* definition);  // sub_8229D8B0
void weatherComponentsSingleClouds_meGenerateMeshVertices(singleCloudsInstance* instance, const singleCloudsDefinition_s* definition);  // sub_822A0F30
void precipitation_CreateParticles(precipitationInstance_s* instance, const precipitationDefinition_s* definition);  // sub_8229FB38
void skyGlow_CreateVertices(skyGlowInstance_s* instance, const skyGlowDefinition_s* definition);  // sub_822A18F8
void skyRamp_CreateVertices(skyRampInstance_s* instance, const skyRampDefinition_s* definition);  // sub_822A2140
void stars_CreateVertices(starsInstance_s* instance, const starsDefinition_s* definition);  // sub_822A3590
void weatherSnowBuildVB(snowInstance_s* instance, const snowDefinition_s* definition);  // sub_822A2F28


// The rain's and the snow's ForceToCurrent slots, a tick each (weather_components_precipitation.cpp and _snow.cpp).
void precipitation_ForceToCurrent(weatherComponentBaseInstance_s* instance);  // sub_8229F660
void snow_ForceToCurrent(weatherComponentBaseInstance_s* instance);  // sub_822A2F20

// The render and glow slots. They draw on the Direct3D device, so they stay with the GPU layer; weatherCelestialDrawThunk
// is decompiled (weather_components_sun.cpp) but only forwards to weatherCelestialDraw, a draw.
void weatherComponentsCloudTextured_Render(weatherComponentBaseInstance_s* instance, gpu::D3DDevice* device, uint32_t pass);  // sub_8229C3C0
void weatherComponentsHorizonCloud_Render(weatherComponentBaseInstance_s* instance, gpu::D3DDevice* device, uint32_t pass);  // sub_8229D3A8
void weatherComponentsLightning_Render(weatherComponentBaseInstance_s* instance, gpu::D3DDevice* device, uint32_t pass);  // sub_8229E068
void precipitation_Render(weatherComponentBaseInstance_s* instance, gpu::D3DDevice* device, uint32_t pass);  // sub_8229F668
void weatherComponentsSingleClouds_Render(weatherComponentBaseInstance_s* instance, gpu::D3DDevice* device, uint32_t pass);  // sub_822A0528
void skyGlow_RenderGlow(weatherComponentBaseInstance_s* instance, gpu::D3DDevice* device, uint32_t pass);  // sub_822A1638
void skyRamp_Render(weatherComponentBaseInstance_s* instance, gpu::D3DDevice* device, uint32_t pass);  // sub_822A1BE0
void snow_Render(weatherComponentBaseInstance_s* instance, gpu::D3DDevice* device, uint32_t pass);  // sub_822A2878
void stars_Render(weatherComponentBaseInstance_s* instance, gpu::D3DDevice* device, uint32_t pass);  // sub_822A32A8
void weatherCelestialDrawThunk(weatherComponentBaseInstance_s* instance, gpu::D3DDevice* device, uint32_t pass);  // sub_822A4198

}  // namespace detip::native::weather
