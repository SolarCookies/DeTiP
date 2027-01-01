#pragma once

// weather, native (stage 2): the structures of the weather system (stage 1 game/weather/weather_types.h) on host
// data: the weather object, the component function tables, every component's instance and the definition records the
// scene script builds them from.
//
// Same names, fields and order as the guest structures, little endian, with every guest address a Ptr and every guest
// function pointer a Fn (native_ptr.h), so in 32 bit pointer mode the sizes and offsets are the guest's (checked
// below). Fields stage 1 reached by offset are named here, from the weather object's serialiser where it names them
// and proposed otherwise.
//
// The definition records (skyRampDefinition_s and the rest) are the native records of the weather's misc assets
// (aid_misc_common_weather_default_*, docs/native_install.md 10.4, Weather): the misc loader fills each by field name
// from the installed json (assets/loaders/misc/misc_weather.cpp), its members named as the beta PDB names them.
// Each starts with the header weatherNewComponent reads the type from; past it a record is laid out for the host, not
// as the guest's bytes. Its asset ids are the console's 128 byte strings (assetId_s), which the readers open by text.

#include <cstddef>
#include <cstdint>

#include "game/ml/ml_types.h"
#include "game/scene/scene_sfx_unit_types.h"
#include "ml/ml_types.h"
#include "core/native_ptr.h"

namespace detip::native::app {

struct appScene_s;  // the scene a weather object belongs to (sceneMainWorkspace_s)

}  // namespace detip::native::app

namespace detip::native::db {

struct dbTexture_s;  // an opened texture asset

}  // namespace detip::native::db

namespace detip::native::fx {

struct effectPinataMist;  // the morning mist effect (game/fx)

}  // namespace detip::native::fx

namespace detip::native::gpu {

struct D3DDevice;        // the Direct3D device the components draw with
struct D3DVertexBuffer;  // a component's mesh

}  // namespace detip::native::gpu

namespace detip::native::weather {

using ml::mlFloatBlend_s;
using ml::mlFloatColour_s;

// The component types, the index into the class table and the weather object's per type lists.
enum weatherComponentType : uint32_t {
  kSkyRamp = 0,
  kSkyGlow = 1,
  kStars = 2,
  kSun = 3,
  kMoon = 4,
  kClouds = 5,  // the beta's Weather_Clouds: the high and low cloud layers, no function table in the retail build
  kPrecipitation = 6,
  kDesaturation = 7,
  kFog = 8,
  kHeatHaze = 9,
  kMist = 10,
  kCloudTextured = 11,
  kHorizonCloud = 12,
  kUnused13 = 13,
  kSingleClouds = 14,
  kLightning = 15,
  kSnow = 16,
  kComponentTypes = 17,
};

// An hourly table: one colour an hour (weatherHourlyTableLerp reads it at the time of day).
using HourlyTable = mlFloatColour_s[24];

// An asset id as the scene script stores it: the "aid_..." string in a 128 byte field.
using AssetIdString = char[128];

// The first four characters of an asset id string that holds one, as meSingleCloudsReInitialise tests them.
inline constexpr char kAidPrefix[4] = {'a', 'i', 'd', '_'};

struct weatherComponentBaseInstance_s;
struct weatherObject_s;

// weatherComponentBaseDefinition_s: the header every definition record starts with (its member base), the component
// type, which picks the record the definition is read as.
struct weatherComponentDefinition_s {
  uint32_t type;
};

// cloudsDefinition_s: the definition of type 5, the high and low cloud layers (aid_misc_common_weather_default_highcloud
// and lowcloud). The retail build's type 5 has no function table (weatherNewComponent makes none), and neither the
// beta's PDB nor the IDB has a reader of its other fields, so only the header is named; the rest stays in the json.
struct cloudsDefinition_s {
  weatherComponentDefinition_s base;
};

// The functions of a component type, as its table holds them. Every one is handed the instance as its base; the
// constructor also gets the weather object and the address of its list head for the type.
using weatherSizeOfFunc = uint32_t (*)();
using weatherConstructorFunc = int32_t (*)(weatherComponentBaseInstance_s* instance, const weatherComponentDefinition_s* definition, weatherObject_s* weather, Ptr<weatherComponentBaseInstance_s>* listHead);
using weatherDestructorFunc = void (*)(weatherComponentBaseInstance_s* instance);
using weatherReInitialiseFunc = int32_t (*)(weatherComponentBaseInstance_s* instance, const weatherComponentDefinition_s* definition);
using weatherTickFunc = void (*)(weatherComponentBaseInstance_s* instance);
using weatherRenderFunc = void (*)(weatherComponentBaseInstance_s* instance, gpu::D3DDevice* device, uint32_t pass);
using weatherForceToCurrentFunc = void (*)(weatherComponentBaseInstance_s* instance);

// weatherComponentFunctions_s: a component type's functions (the tables at 0x82BDAED4 to 0x82BDB0B4). The glow slot
// has the render slot's type: the sun's holds the same function as its render slot.
struct weatherComponentFunctions_s {
  Fn<weatherSizeOfFunc> sizeOf;                  // () -> bytes
  Fn<weatherConstructorFunc> constructor;        // 0, or 1 on failure
  Fn<weatherDestructorFunc> destructor;
  Fn<weatherReInitialiseFunc> reInitialise;      // 0, or 1 on failure
  Fn<weatherTickFunc> tick;
  Fn<weatherRenderFunc> render;
  Fn<weatherRenderFunc> renderGlow;
  Fn<weatherForceToCurrentFunc> forceToCurrent;
};

// The getter of a type's function table, as the class table (g_weatherEffectClassTable, 0x82BDAE90) holds them.
using weatherGetFunctionsFunc = weatherComponentFunctions_s* (*)();

// weatherComponentBaseInstance_s: the header of every component (base_Constructor, 8229C1C8).
struct weatherComponentBaseInstance_s {
  uint32_t type;                                         // weatherComponentType
  Ptr<weatherComponentFunctions_s> functions;
  Ptr<weatherObject_s> parent;
  Ptr<Ptr<weatherComponentBaseInstance_s>> listHead;     // the weather object's first instance of this type
  Ptr<weatherComponentBaseInstance_s> next;              // the next instance of this type
};

// The scene's sound unit the weather plays its rain through (84 bytes).
using weatherSfxUnit_s = scene::sceneSfxUnit_s;

// weatherObject_s: the scene's weather (weatherConstructor, 822A4620; weatherObject_Serialise names the fields).
struct weatherObject_s {
  Ptr<app::appScene_s> scene;
  uint32_t active;
  mlFloatBlend_s cloudCover;
  uint32_t precipitationInstant;         // nonzero: the rendered rain and snow follow their blends, else jump to them
  mlFloatBlend_s precipitationLevel;
  mlFloatBlend_s precipitationRenderLevel;
  mlFloatBlend_s snowLevel;
  mlFloatBlend_s snowRenderLevel;
  mlFloatBlend_s windSpeed;
  mlFloatBlend_s windDirection;          // degrees, wrapping
  ml::mlVec windVector;
  float lengthOfDayInRealtimeSecs;
  float lengthOfYearInGametimeDays;
  float dailyTimeFrac;                   // the time of day, 0 to 1
  float annualTimeDays;
  float annualTimeFrac;
  float dailyTimeDelta;
  int32_t componentListSize[17];         // instances per type
  Ptr<weatherComponentBaseInstance_s> componentList[17];  // first instance per type
  float gustXWavelength;
  float gustXOffset;
  float gustXOffsetDelta;
  float gustXAmplitude;
  float gustZWavelength;
  float gustZOffset;
  float gustZOffsetDelta;
  float gustZAmplitude;
  uint32_t isBeingReflectedXZ[6];        // per thread
  float reflectionY[6];                  // per thread
  ml::mlMtx44 viewMtx[6];                // per thread
  ml::mlMtx44 projectionMtx[6];          // per thread
  uint32_t setInstantly;
  uint32_t setInstantlyApplied;          // cleared by a read
  weatherSfxUnit_s rainSfxUnit;
  uint32_t isMistOverrideActive;         // set by scripts
  uint32_t mistOverrideChanged;
};

// overcastCloudInstance: the beta's instance of type 13, which the retail build never makes (its constructor refuses);
// only its size is asked for (weatherStubComponent_SizeOf).
struct overcastCloudInstance {
  weatherComponentBaseInstance_s base;
  Ptr<db::dbTexture_s> texture;
  Ptr<gpu::D3DVertexBuffer> meshVertices;
  HourlyTable ambientColours;
  HourlyTable directionalColours;
  float alpha;
};

// cloudTexturedInstance: the cloud dome, type 11 (cloudTextured_SizeOf, 8229C2D8).
struct cloudTexturedInstance {
  weatherComponentBaseInstance_s base;
  Ptr<db::dbTexture_s> texture;
  Ptr<gpu::D3DVertexBuffer> meshVertices;
};

// cloudTexturedDefinition_s: the cloud dome (aid_misc_common_weather_default_hightexturedcloud). The mesh is made from
// the plane's radius and height (weatherComponentsCloudTextured_meGenerateMeshVertices, 8229C678).
struct cloudTexturedDefinition_s {
  weatherComponentDefinition_s base;
  AssetIdString textureAid;
  AssetIdString normalAid;
  float planeRadius;
  float planeHeight;
  float tiles;
  float scrollSpeed;
};

// desaturationInstance_s: type 7, six hourly tables (2324 bytes).
struct desaturationInstance_s {
  weatherComponentBaseInstance_s base;
  HourlyTable gainColours;
  HourlyTable scalars;
  HourlyTable gainScalars;
  HourlyTable gainColoursRain;
  HourlyTable scalarsRain;
  HourlyTable gainScalarsRain;
};

// desaturateDefinition_s: one sky's three tables of the desaturation, each a texture whose rows meDesaturationReInitialise
// reads as an hourly table.
struct desaturateDefinition_s {
  AssetIdString colourTex;            // the gain colours
  AssetIdString desaturateScalarTex;  // the scalars
  AssetIdString gainScalarTex;        // the gain scalars
};

// desaturationDefinition_s (aid_misc_common_weather_default_desaturate): the clear sky's tables, then the cloudy (rainy)
// sky's, in the instance's order.
struct desaturationDefinition_s {
  weatherComponentDefinition_s base;
  desaturateDefinition_s clearSky;
  desaturateDefinition_s cloudySky;
};

// fogInstance_s: type 8 (788 bytes).
struct fogInstance_s {
  weatherComponentBaseInstance_s base;
  HourlyTable fogColours;
  HourlyTable fogCloudyColours;
};

// fogDefinition_s (aid_misc_common_weather_default_fog): the fog texture, its row 0 clear, its row 1 cloudy.
struct fogDefinition_s {
  weatherComponentDefinition_s base;
  AssetIdString fogTex;
};

// heatHazeInstance_s: type 9 (112 bytes).
struct heatHazeInstance_s {
  weatherComponentBaseInstance_s base;
  float noiseTileX;
  float noiseTileY;
  float scrollXPerSec;
  float scrollYPerSec;
  float maxAmount;
  float minClearTime;       // hours
  float startTime;          // hours
  float endTime;            // hours
  float amount;
  float scrollX;
  float scrollY;
  float lastCamYaw;
  float lastCamPitch;
  uint32_t active;
  float clearTime;          // days
  mlFloatBlend_s fadeBlend;
};

// heatHazeDefinition_s (aid_misc_common_weather_default_heathaze): the noise tiling and scroll speeds, the strength,
// then the pinata parameters (pinataParams in the beta): the clear time it takes and its hours.
struct heatHazeDefinition_s {
  weatherComponentDefinition_s base;
  float noiseTileX;
  float noiseTileY;
  float scrollXPerSec;
  float scrollYPerSec;
  float maxAmount;
  float minClearTime;  // hours
  float startTime;     // hours
  float endTime;       // hours
};

// horizonCloudInstance: the horizon band, type 12 (804 bytes).
struct horizonCloudInstance {
  weatherComponentBaseInstance_s base;
  Ptr<db::dbTexture_s> texture;
  Ptr<gpu::D3DVertexBuffer> meshVertices;
  HourlyTable ambientColours;
  HourlyTable directionalColours;
  float alpha;
  float targetAlpha;
};

// horizonCloudDefinition_s (aid_misc_common_weather_default_horizoncloud): the band's texture, its mesh (the distance
// and height of the cylinder, the texture's repeats round it) and the lighting texture of its hourly tables.
struct horizonCloudDefinition_s {
  weatherComponentDefinition_s base;
  AssetIdString textureAid;
  float distance;
  float height;
  int32_t tileX;
  AssetIdString lightingAid;
};

// lightningInstance: type 15 (1300 bytes), laid out as the beta's.
struct lightningInstance {
  weatherComponentBaseInstance_s base;
  uint32_t active;                    // the weather is stormy enough
  uint32_t created;                   // a bolt has been built
  float lightningDelay;               // seconds to the next strike
  float showTime;                     // the flash shows while it is above 0
  int32_t noShowFrames;               // frames drawn without the flash
  float alpha;                        // the flash's brightness
  ml::mlVec lightningPos;
  ml::mlVec lightningPoints[100];
  uint8_t branchLengths[12];
  uint8_t branchIndices[12];
  int32_t numBranches;
  int32_t nextBranchIdx;
  Ptr<db::dbTexture_s> texture;
  Ptr<gpu::D3DVertexBuffer> vertexBuffer;
  int32_t numVertsToDraw;
};

// lightningDefinition_s (aid_misc_common_weather_default_lightning): the bolt's texture.
struct lightningDefinition_s {
  weatherComponentDefinition_s base;
  AssetIdString textureAid;
};

// The mist's state (mistInstance_s.state).
enum MistState : uint32_t { kMistOff = 0, kMistFadingIn = 1, kMistOn = 2, kMistFadingOut = 3 };

// mistInstance_s: type 10 (180 bytes). The retail build has three more fields than the beta's (names proposed).
struct mistInstance_s {
  weatherComponentBaseInstance_s base;
  AssetIdString textureAid;
  float startTime;                         // hours
  float endTimeMin;
  float endTimeMax;
  Ptr<fx::effectPinataMist> mistEffect;
  float endTime;
  uint32_t wetNight;                       // it rained in the night, so the morning has mist
  uint32_t state;                          // MistState
  float alpha;
};

// mistDefinition_s (aid_misc_common_weather_default_mist): the texture, then the pinata parameters (pinataParams in
// the beta): the hour the mist starts and the range its end is picked from.
struct mistDefinition_s {
  weatherComponentDefinition_s base;
  AssetIdString textureAid;
  float startTime;  // hours
  float endMin;
  float endMax;
};

// precipitationInstance_s: rain, type 6 (520 bytes).
struct precipitationInstance_s {
  weatherComponentBaseInstance_s base;
  Ptr<db::dbTexture_s> texture;
  int32_t numberOfParticles;
  Ptr<gpu::D3DVertexBuffer> vertices;
  ml::mlVec4 aabbBase;
  ml::mlVec4 aabbScale;
  float fallVelocityMin;
  float fallVelocityMax;
  float dropletWidth;
  float intensity;
  ml::mlVec4 offsetInBox;
  ml::mlVec4 movementLastFrame;
  AssetIdString spotPertAid;
  AssetIdString spotHlAid;
  AssetIdString rippleAid;
  float camSpotFrequency;
  float rippleFrequency;
  float rippleSizeLand;
  float rippleSizeWater;
  float cameraSpotCount;
  float rippleCount;
};

// precipitationDefinition_s: rain (aid_misc_common_weather_default_rain, rain1, rain2).
struct precipitationDefinition_s {
  weatherComponentDefinition_s base;
  AssetIdString textureAssetId;
  int32_t numberOfParticles;
  ml::mlVec boxMinBounds;
  ml::mlVec boxMaxBounds;
  float fallVelocityMin;
  float fallVelocityMax;
  float dropletWidth;
  AssetIdString spotPertAid;
  AssetIdString spotHlAid;
  AssetIdString rippleAid;
  float camSpotFrequency;
  float rippleFrequency;
  float rippleSizeLand;
  float rippleSizeWater;
};

// The CloudData modes.
enum CloudMode : uint32_t { kCloudOff = 0, kCloudFadingIn = 1, kCloudFadingOut = 2, kCloudOn = 3 };

// CloudData: one cloud sprite of a singleCloudsInstance (44 bytes apart).
struct CloudData {
  int32_t textureIdx;
  float yaw;
  float pitch;
  float scale;
  float alpha;
  uint32_t mode;                  // CloudMode
  float targetPitch;
  float speed;
  float maxSpeed;
  float moveDelay;
  uint32_t reachedTargetPitch;
};

// A cloud sprite set's texture and normal map.
struct CloudTextures {
  Ptr<db::dbTexture_s> texture;
  Ptr<db::dbTexture_s> normal;
};

// singleCloudsInstance: the cloud sprites, type 14 (856 bytes). The two counts after numClouds are the beta's.
struct singleCloudsInstance {
  weatherComponentBaseInstance_s base;
  CloudTextures textures[3];
  int32_t numTextures;
  Ptr<gpu::D3DVertexBuffer> meshVertices;
  HourlyTable ambientColours;
  HourlyTable directionalColours;
  int32_t numClouds;
  int32_t lastWantedClouds;
  int32_t numDisabled;
  Ptr<CloudData> cloudData;             // numClouds of them
  uint8_t unknown_344[20];
};

// A texture pair of singleCloudsDefinition_s: two asset id strings.
struct singleCloudTextures {
  AssetIdString textureAid;
  AssetIdString normalMapAid;
};

// singleCloudsDefinition_s (aid_misc_common_weather_default_singleclouds): the lighting texture of the hourly tables,
// the most clouds and up to three texture pairs (a pair counts when its texture aid is set).
struct singleCloudsDefinition_s {
  weatherComponentDefinition_s base;
  AssetIdString lightingAid;
  int32_t maxClouds;
  singleCloudTextures textures[3];
};

// skyGlowInstance_s: type 1 (60 bytes).
struct skyGlowInstance_s {
  weatherComponentBaseInstance_s base;
  Ptr<db::dbTexture_s> texture;
  Ptr<gpu::D3DVertexBuffer> vertices;
  float direction;
  float fadeInTime;               // in days
  float fadeFullTime;             // in days
  float fadeOutTime;              // in days
  mlFloatColour_s colour;
};

// skyGlowDefinition_s: a glow on the horizon (aid_misc_common_weather_default_sunriseglow, sunsetglow, moonriseglow):
// the texture, where it stands and its size, the fade times in hours and the colour.
struct skyGlowDefinition_s {
  weatherComponentDefinition_s base;
  AssetIdString textureAssetId;
  float direction;     // degrees
  float width;
  float baseY;
  float height;
  float distance;
  float fadeInTime;    // hours
  float fadeFullTime;  // hours
  float fadeOutTime;   // hours
  mlFloatColour_s colour;
};

// skyRampInstance_s: the sky, type 0 (1180 bytes).
struct skyRampInstance_s {
  weatherComponentBaseInstance_s base;
  Ptr<db::dbTexture_s> texture;
  Ptr<gpu::D3DVertexBuffer> vertices;
  HourlyTable rampColours;
  HourlyTable highColours;
  HourlyTable lowColours;
};

// skyRampDefinition_s (aid_misc_common_weather_default_skyramp): the ramp texture, which also gives the tables, and the
// sky's mesh.
struct skyRampDefinition_s {
  weatherComponentDefinition_s base;
  AssetIdString textureAssetId;
  float width;
  float height;
  float distance;
  uint8_t align;  // a bool
};

// starsInstance_s: type 2 (44 bytes).
struct starsInstance_s {
  weatherComponentBaseInstance_s base;
  int32_t numberOfStars;
  Ptr<gpu::D3DVertexBuffer> vertices;
  float onAM;                     // in days
  float offAM;
  float offPM;
  float onPM;
};

// starsDefinition_s (aid_misc_common_weather_default_stars): how many stars, the plane they are scattered on, the range
// of their colours and the four fade hours.
struct starsDefinition_s {
  weatherComponentDefinition_s base;
  int32_t numberOfStars;
  float planeRadius;
  float planeMinHeight;
  float planeMaxHeight;
  uint8_t planeBend;  // a bool
  mlFloatColour_s minRGBA;
  mlFloatColour_s maxRGBA;
  float onAM;         // hours
  float offAM;
  float offPM;
  float onPM;
};

// A celestial body's key: where it is at a time of day (weatherCelestialFindKeys, 822A4390).
// Made from a definition's sunKeyTimeDefinition_s (its time turned from hours into days).
struct sunKey_s {
  float time;                     // in days
  float azimuth;                  // degrees
  float elevation;                // degrees
  float size;
  float glowScale;
};

// sunInstance_s: the sun and the moon, types 3 and 4 (2552 bytes). The moon cycles through its phases (one texture row
// each) a phase every daysPerPhase noons; an instance draws only in its own phase.
struct sunInstance_s {
  weatherComponentBaseInstance_s base;
  int32_t numPhases;
  int32_t enabledPhase;           // the phase this instance draws in
  int32_t daysPerPhase;
  Ptr<db::dbTexture_s> texture;
  HourlyTable colours[6];         // three texture assets, two rows each
  sunKey_s keys[4];
  float lastTime;                 // the time of day at the last tick
  int32_t phase;
  int32_t dayCounter;
  float azimuth;                  // degrees
  float elevation;                // degrees
  float size;
  mlFloatColour_s colour[2];      // the first two tables now
  ml::mlVec direction;
  mlFloatColour_s colourB[4];     // the other four tables now
};

// sunKeyTimeDefinition_s: a key of a celestial body's definition, where it is at an hour.
struct sunKeyTimeDefinition_s {
  float time;       // hours
  float direction;  // degrees, the key's azimuth
  float elevation;  // degrees
  float scale;
  float glowScale;
};

// sunDefinition_s: the sun and the moon's phases (aid_misc_common_weather_default_sun, moonphase1 to 8): the phases, then
// the phase this definition draws (the beta's sunPhaseDefinition_s, its one phase): the texture, the three colour
// textures (each two hourly tables) and four keys.
struct sunDefinition_s {
  weatherComponentDefinition_s base;
  int32_t numberOfPhases;
  int32_t phaseNumber;                  // one based
  int32_t dailyCyclesPerPhase;
  AssetIdString textureAssetId;
  AssetIdString shadingTextureAssetId;
  AssetIdString lightingTextureAssetId;
  AssetIdString rainLightingTextureAssetId;
  sunKeyTimeDefinition_s keytime[4];
};

// snowInstance_s: snow, type 16 (132 bytes). Laid out like the rain without its splashes; names proposed.
struct snowInstance_s {
  weatherComponentBaseInstance_s base;
  Ptr<db::dbTexture_s> texture;
  float intensity;
  int32_t numberOfParticles;
  Ptr<gpu::D3DVertexBuffer> vertices;
  ml::mlVec4 aabbBase;
  ml::mlVec4 aabbScale;
  ml::mlVec4 offsetInBox;
  ml::mlVec4 movementLastFrame;
  float fallVelocity;
  float settings[6];              // the definition's other flake settings
  uint32_t frameCounter;
};

// snowDefinition_s (aid_misc_common_weather_default_snow, the retail build's, not in the beta): the rain's definition up
// to its first fall speed, then the flake settings weatherSnowLoad copies to the instance as they are.
struct snowDefinition_s {
  weatherComponentDefinition_s base;
  AssetIdString textureAssetId;
  int32_t numberOfParticles;
  ml::mlVec boxMinBounds;
  ml::mlVec boxMaxBounds;
  float fallVelocity;
  float settings[6];
};

// The post process' heat haze constants (g_dofParam0 + 32), as meHeatHazeTick hands them over.
struct weatherPostHeatHaze_s {
  float amount;
  float noiseTileX;
  float noiseTileY;
  float scrollX;
  float scrollY;
};

static_assert(sizeof(HourlyTable) == 384 && sizeof(AssetIdString) == 128 && sizeof(CloudData) == 44 && sizeof(sunKey_s) == 20);

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(weatherSfxUnit_s) == 84 && offsetof(weatherSfxUnit_s, runTimeVolumeScale) == 60 && offsetof(weatherSfxUnit_s, rpc.value) == 80);
static_assert(sizeof(weatherComponentFunctions_s) == 0x20 && sizeof(weatherComponentBaseInstance_s) == 0x14);
static_assert(sizeof(weatherObject_s) == 1356 && offsetof(weatherObject_s, precipitationLevel) == 44 && offsetof(weatherObject_s, windVector) == 236);
static_assert(offsetof(weatherObject_s, dailyTimeFrac) == 256 && offsetof(weatherObject_s, componentListSize) == 272 && offsetof(weatherObject_s, componentList) == 340);
static_assert(offsetof(weatherObject_s, gustXWavelength) == 408 && offsetof(weatherObject_s, isBeingReflectedXZ) == 440 && offsetof(weatherObject_s, reflectionY) == 464);
static_assert(offsetof(weatherObject_s, viewMtx) == 488 && offsetof(weatherObject_s, projectionMtx) == 872 && offsetof(weatherObject_s, rainSfxUnit) == 1264 && offsetof(weatherObject_s, isMistOverrideActive) == 1348);
static_assert(sizeof(overcastCloudInstance) == 800);
static_assert(sizeof(cloudTexturedInstance) == 0x1C && sizeof(desaturationInstance_s) == 2324 && sizeof(fogInstance_s) == 788 && sizeof(heatHazeInstance_s) == 112);
static_assert(sizeof(horizonCloudInstance) == 804 && sizeof(lightningInstance) == 1300 && sizeof(mistInstance_s) == 180 && sizeof(precipitationInstance_s) == 520);
static_assert(sizeof(singleCloudsInstance) == 856 && offsetof(singleCloudsInstance, lastWantedClouds) == 824 && offsetof(singleCloudsInstance, cloudData) == 832);
static_assert(sizeof(skyGlowInstance_s) == 60 && sizeof(skyRampInstance_s) == 1180 && sizeof(starsInstance_s) == 44 && sizeof(snowInstance_s) == 132);
static_assert(sizeof(sunInstance_s) == 2552 && offsetof(sunInstance_s, keys) == 2340 && offsetof(sunInstance_s, colour) == 2444 && offsetof(sunInstance_s, direction) == 2476);
#endif

}  // namespace detip::native::weather
