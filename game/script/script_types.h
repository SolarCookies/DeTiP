#pragma once

// script, native (stage 2): the record of a script asset and of a running script.
//
// A script asset (type script, docs/re/level_scripts.md, docs/native_install.md 10.4) is what a scene runs as it is
// entered and while it lives: the level's set up (its background, controllers, light, fog, weather, markers, garden)
// and the few ops cutscene and actor scripts use. On the console it is a flat run of big endian ops, each its op word
// and that op's operands, its length fixed by the op (the table at 0x82BF75C0), up to op 0 that ends it; the script
// runner (scriptListTick) steps through it by those lengths.
//
// Natively a script is its ops, one scriptOp_s each, in order and in one block, the last one the End op (opcode 0), so
// the data assetManOpen gives is the first op and the runner steps one record at a time. An op is its opcode and a
// union of its operands as named fields: the beta PDB's dbScript_<Op>_Structure_s members (retail drops their sizeOf
// word and keeps each asset as its 8 byte aid), named here where the beta has no structure (proposed names say so).
// The script loader (assets/loaders/script.cpp) fills them by name from content/script/<name>.json; nothing
// reads a script by guest offset.

#include <cstdint>
#include <string_view>

#include "core/native_ptr.h"
#include "ml/ml_types.h"

namespace detip::native::script {

// The bytes of an asset id as native modules keep it, and of the tag and flag names some ops hold.
inline constexpr uint32_t kScriptAidBytes = 8;
inline constexpr uint32_t kScriptNameSize = 64;

// The number of op words the console's op size table covers (0x00 to 0xC3); an op past it is none.
inline constexpr uint32_t kScriptOpCount = 0xC4;

// The ops that read operands or do something, by their retail number. The setup handler (sceneScript2SetupExecute)
// also takes 0x05, 0x0C, 0x4C, 0x61, 0x64, 0x8A, 0xA1, 0xA2, 0xA4, 0xA5, 0xAC and 0xAD and does nothing with them; the
// misc handler 0x4E, 0x67, 0x73 and 0xA7; meExecuteScriptOpcode 0x0D; sceneScript2MiscGetOpcodeResult 0x49 and 0x4A;
// the music handler 0x8D. An op no handler takes is stepped over.
enum scriptOpcode_e : uint32_t {
  kScriptOpEnd = 0x00,
  kScriptOpSetBackground = 0x01,
  kScriptOpCreateSceneController = 0x02,
  kScriptOpPreloadStats = 0x03,
  kScriptOpSetFlags = 0x04,
  kScriptOpActorsFreeze = 0x12,
  kScriptOpStartTune = 0x3A,
  kScriptOpStopTune = 0x3B,
  kScriptOpPlayWalkAbouts = 0x45,
  kScriptOpSetLight = 0x4B,
  kScriptOpSwapObject = 0x4D,
  kScriptOpSetSkyDome = 0x52,
  kScriptOpPlayByTag = 0x55,
  kScriptOpStartAmbientTune = 0x57,
  kScriptOpAvatarActivate = 0x5D,
  kScriptOpRemoveObject = 0x60,
  kScriptOpMoveCameraToPoint = 0x62,
  kScriptOpDisableTriggerWalkToDestRegion = 0x6E,
  kScriptOpAvatarExplode = 0x71,
  kScriptOpTellControllers = 0x74,
  kScriptOpShadowLightDirection = 0x8F,
  kScriptOpActorsRemoveFromScene = 0x90,
  kScriptOpBackgroundSetSwitch = 0x98,
  kScriptOpSetGameFlag = 0x9E,
  kScriptOpActorsSetSwitch = 0x9F,
  kScriptOpCreateSceneControllerWithParams = 0xA8,
  kScriptOpSetBackgroundParams = 0xA9,
  kScriptOpSetMarkerAsset = 0xAA,
  kScriptOpAddWeatherComponent = 0xAB,
  kScriptOpExecuteScriptAsset = 0xAE,
  kScriptOpSetFog = 0xAF,
  kScriptOpSetFogNearFar = 0xB0,
  kScriptOpSetDepthOfField = 0xB1,
  kScriptOpSetLight2 = 0xB2,
  kScriptOpSetCubeFog = 0xB3,
  kScriptOpSetAppSceneId = 0xB4,
  kScriptOpSetDesaturation = 0xB5,
  kScriptOpDependsOn = 0xB6,
  kScriptOpSetPostParams = 0xB7,
  kScriptOpPinataSetGardenSize = 0xB8,
  kScriptOpPinataSetHaveDiggableSurface = 0xB9,
  kScriptOpPinataSetDefaultGardenDesc = 0xBA,
  kScriptOpPinataSetTimeSpline = 0xBB,
  kScriptOpPinataUIMasterScene = 0xBC,
  kScriptOpPinataUnlockStuff = 0xBD,
  kScriptOpPinataSetGardenWidthFromProfile = 0xBE,
  kScriptOpPinataSetHaveTables = 0xBF,
  kScriptOpPinataRunTutorialOnSceneBegin = 0xC0,
  kScriptOpPinataSetGrowthAnims = 0xC1,
  kScriptOpPinataRunPinataScript = 0xC2,
  kScriptOpPinataSetTimeOfDay = 0xC3,
};

// The pinata scene script's ops (scenePinataScript2Execute), the setup handler offers them first.
inline constexpr uint32_t kScriptOpPinataFirst = kScriptOpPinataSetGardenSize;
inline constexpr uint32_t kScriptOpPinataLast = kScriptOpPinataSetTimeOfDay;

// The name of each op the json gives by name (the beta's dbScript_<Op> names; proposed where marked). Any other op is
// written "Op_<two hex digits>" ("Op_05"), operands none.
struct scriptOpName_s {
  uint32_t opcode;
  std::string_view name;
};

inline constexpr scriptOpName_s kScriptOpNames[] = {
    {kScriptOpEnd, "End"},
    {kScriptOpSetBackground, "Setup_SetBackground"},
    {kScriptOpCreateSceneController, "Setup_CreateSceneController"},
    {kScriptOpPreloadStats, "Setup_PreloadStats"},  // proposed
    {kScriptOpSetFlags, "Setup_SetFlags"},
    {kScriptOpActorsFreeze, "Actors_Freeze"},
    {kScriptOpStartTune, "Music_StartTune"},
    {kScriptOpStopTune, "Music_StopTune"},
    {kScriptOpPlayWalkAbouts, "Music_PlayWalkAbouts"},
    {kScriptOpSetLight, "Set_Light_Parameters"},
    {kScriptOpSwapObject, "Misc_SwapObject"},
    {kScriptOpSetSkyDome, "Setup_SetSkyDome"},
    {kScriptOpPlayByTag, "Music_PlayByTag"},
    {kScriptOpStartAmbientTune, "Music_StartAmbientTune"},
    {kScriptOpAvatarActivate, "Avatar_Activate"},
    {kScriptOpRemoveObject, "Misc_RemoveObject"},
    {kScriptOpMoveCameraToPoint, "Misc_MoveCameraToPoint"},
    {kScriptOpDisableTriggerWalkToDestRegion, "Misc_DisableTriggerWalkToDestRegion"},
    {kScriptOpAvatarExplode, "Avatar_Explode"},
    {kScriptOpTellControllers, "Misc_TellControllers"},  // proposed
    {kScriptOpShadowLightDirection, "Set_Shadow_DefaultLightDirection"},
    {kScriptOpActorsRemoveFromScene, "Actors_RemoveFromScene"},
    {kScriptOpBackgroundSetSwitch, "Background_SetSwitch"},
    {kScriptOpSetGameFlag, "Misc_SetGameFlag"},
    {kScriptOpActorsSetSwitch, "Actors_SetSwitch"},
    {kScriptOpCreateSceneControllerWithParams, "Setup_CreateSceneControllerWithParams"},
    {kScriptOpSetBackgroundParams, "Setup_SetBackgroundParams"},
    {kScriptOpSetMarkerAsset, "Setup_SetMarkerAsset"},
    {kScriptOpAddWeatherComponent, "Setup_AddWeatherComponent"},
    {kScriptOpExecuteScriptAsset, "Execute_ScriptAsset"},
    {kScriptOpSetFog, "Set_Fog_Parameters"},
    {kScriptOpSetFogNearFar, "Set_FogNearFar_Parameters"},
    {kScriptOpSetDepthOfField, "Set_DepthOfField"},
    {kScriptOpSetLight2, "Set_Light2_Parameters"},
    {kScriptOpSetCubeFog, "Set_CubeFog_Parameters"},
    {kScriptOpSetAppSceneId, "Setup_SetAppSceneId"},
    {kScriptOpSetDesaturation, "Set_Desaturation"},
    {kScriptOpDependsOn, "Setup_DependsOn"},          // proposed, retail only
    {kScriptOpSetPostParams, "Set_PostParameters"},   // proposed, retail only
    {kScriptOpPinataSetGardenSize, "Setup_PinataSetGardenSize"},
    {kScriptOpPinataSetHaveDiggableSurface, "Setup_PinataSetHaveDiggableSurface"},
    {kScriptOpPinataSetDefaultGardenDesc, "Setup_PinataSetDefaultGardenDesc"},
    {kScriptOpPinataSetTimeSpline, "Setup_PinataSetTimeSpline"},
    {kScriptOpPinataUIMasterScene, "Setup_PinataUIMasterScene"},
    {kScriptOpPinataUnlockStuff, "Setup_PinataUnlockStuff"},
    {kScriptOpPinataSetGardenWidthFromProfile, "Setup_PinataSetGardenWidthFromProfile"},
    {kScriptOpPinataSetHaveTables, "Setup_PinataSetHaveTables"},
    {kScriptOpPinataRunTutorialOnSceneBegin, "Setup_PinataRunTutorialOnSceneBegin"},  // proposed, retail only
    {kScriptOpPinataSetGrowthAnims, "Setup_PinataSetGrowthAnims"},                    // proposed, retail only
    {kScriptOpPinataRunPinataScript, "Setup_PinataRunPinataScript"},
    {kScriptOpPinataSetTimeOfDay, "Setup_PinataSetTimeOfDay"},  // proposed, retail only
};

// ---------------------------------------------------------------------------------------------------------------------
// The operands of each op (the beta's member names; the console's offset of each in its op after the //)
// ---------------------------------------------------------------------------------------------------------------------

// A colour as three bytes, red first (mlColour_s without its unused fourth byte, zero in every asset).
struct scriptRgb_s {
  uint8_t r, g, b;
};

// 0x01: the level's background model and whether the A* data is kept for every scene.
struct scriptOpSetBackground_s {
  uint8_t backgroundModelAid[kScriptAidBytes];  // +8
  uint8_t aStarDataAid[kScriptAidBytes];        // +16, zero in every asset, read by nothing in retail
  int32_t requireAStar;                         // +24, the A* preprocessing's loadForEveryScene
};

// 0x02: a scene controller made from its parameters.
struct scriptOpCreateSceneController_s {
  uint8_t paramsAid[kScriptAidBytes];  // +8
};

// 0x03 (proposed): a stats asset the level places objects of, added to the scene's bundles while packages are in use.
struct scriptOpPreloadStats_s {
  uint8_t statsAid[kScriptAidBytes];  // +8
};

// 0x04: the scene's flags.
struct scriptOpSetFlags_s {
  uint32_t flags;  // +8
};

// 0x12: every scene action enabled (nonzero) or disabled.
struct scriptOpActorsFreeze_s {
  int32_t actors;  // +4
};

// 0x3A: a tune pushed on the scene's tune stack.
struct scriptOpStartTune_s {
  uint32_t audioCue;    // +4, the cue's token
  float volume;         // +8
  int32_t muteAmbient;  // +12
};

// 0x57: an ambience bed started and pushed on the ambience stack.
struct scriptOpStartAmbientTune_s {
  uint32_t audioCue;  // +4, the cue's token
  float volume;       // +8
};

// 0x4B: the scene's light (its model ambient the ambient colour).
struct scriptOpSetLight_s {
  scriptRgb_s ambientLightColour;      // +4
  scriptRgb_s directionalLightColour;  // +8
  ml::mlRot_s directionalLightPYR;     // +12, radians
};

// 0xB2: the scene's light with its own model ambient colour.
struct scriptOpSetLight2_s {
  scriptRgb_s ambientLightColour;       // +4
  scriptRgb_s modelAmbientLightColour;  // +8
  scriptRgb_s directionalLightColour;   // +12
  ml::mlRot_s directionalLightPYR;      // +16, radians
};

// 0x4D: the avatar of a marker made again from other parameters, its yaw turned.
struct scriptOpSwapObject_s {
  int32_t markerId;                    // +4
  uint8_t paramsAid[kScriptAidBytes];  // +8
  float yawAdd;                        // +16, degrees
};

// 0x52: the sky dome's model.
struct scriptOpSetSkyDome_s {
  uint8_t skyDomeModelAid[kScriptAidBytes];  // +8
};

// 0x5D: message 1 sent to every object of a tag.
struct scriptOpAvatarActivate_s {
  char tag[kScriptNameSize];  // +4
};

// 0x60 and 0x71: the avatar of a marker removed, or sent message 25.
struct scriptOpUniqueId_s {
  int32_t uniqueId;  // +4, the marker's unique id (its low 16 bits)
};

// 0x62: the scene's type 11 markers searched for a value (nothing comes of it in retail).
struct scriptOpMoveCameraToPoint_s {
  int32_t id;  // +4
};

// 0x6E: flag 8 taken off the scene's regions of an id.
struct scriptOpDisableTriggerWalkToDestRegion_s {
  int32_t regionId;  // +4
};

// 0x8F: the shadows' light direction (worked out and dropped in retail).
struct scriptOpShadowLightDirection_s {
  float angleDeg;  // +4
};

// 0x90: the avatars of a tag removed from the scene.
struct scriptOpActorsRemoveFromScene_s {
  char character[kScriptNameSize];  // +4, the tag's name
};

// 0x98: a model switch set on the scene's backgrounds.
struct scriptOpBackgroundSetSwitch_s {
  int32_t switchId;     // +4
  int32_t switchValue;  // +8
};

// 0x9E: a script flag set or cleared, its previous state recorded when reset is nonzero.
struct scriptOpSetGameFlag_s {
  char flag[kScriptNameSize];  // +4, the flag's name
  int32_t set;                 // +68
  int32_t reset;               // +72
};

// 0x9F: a model switch set on the avatars of a tag.
struct scriptOpActorsSetSwitch_s {
  char character[kScriptNameSize];  // +4, the tag's name
  int32_t switchId;                 // +68
  int32_t switchValue;              // +72
};

// 0xA8: a scene controller of a class made with other parameters (the game reads paramsAid).
struct scriptOpCreateSceneControllerWithParams_s {
  uint8_t controllerAid[kScriptAidBytes];  // +8
  uint8_t paramsAid[kScriptAidBytes];      // +16
};

// 0xA9: the background's parameters.
struct scriptOpSetBackgroundParams_s {
  uint8_t backgroundParamsAid[kScriptAidBytes];  // +8
};

// 0xAA: the scene's markers.
struct scriptOpSetMarkerAsset_s {
  uint8_t markerAid[kScriptAidBytes];  // +8
};

// 0xAB: a weather component added to the scene's weather.
struct scriptOpAddWeatherComponent_s {
  uint8_t weatherComponentAid[kScriptAidBytes];  // +8
};

// 0xAE: a script run before the next op.
struct scriptOpExecuteScriptAsset_s {
  uint8_t scriptAid[kScriptAidBytes];  // +8
};

// 0xAF: the fog's colour and opacity.
struct scriptOpSetFog_s {
  scriptRgb_s fogColour;  // +4
  float fogOpacity;       // +8
};

// 0xB0: the fog's near and far distances.
struct scriptOpSetFogNearFar_s {
  float fogNearDist;  // +4
  float fogFarDist;   // +8
};

// 0xB1: the scene's depth of field.
struct scriptOpSetDepthOfField_s {
  float nearBoundDistance;  // +4
  float farBoundDistance;   // +8
  float nearFocusDistance;  // +12
  float farFocusDistance;   // +16
};

// 0xB3: whether the scene's cube fog is on.
struct scriptOpSetCubeFog_s {
  int32_t enabled;  // +4
};

// 0xB4: the scene's app unit type (1 for a garden).
struct scriptOpSetAppSceneId_s {
  int32_t id;  // +4
};

// 0xB5: the darkness tint.
struct scriptOpSetDesaturation_s {
  float desaturateScalar;  // +4
  float gainScalar;        // +8
  scriptRgb_s rgb;         // +12
};

// 0xB6 (proposed, retail only): an asset the level needs (an XUI package or cache, a cutscene, markers), for the
// package loader; the script runner does nothing with it.
struct scriptOpDependsOn_s {
  uint8_t dependencyAid[kScriptAidBytes];  // +8
};

// 0xB7 (proposed names, retail only): the scene's post processing, as sceneSetPostParams (0x82206CE8) takes it in
// draw::postParams_s (its members after each name).
inline constexpr uint32_t kScriptPostCurveWeights = 9;
struct scriptOpSetPostParams_s {
  uint32_t autoExposure;                         // +4 mode
  float key;                                     // +8 a[0]
  float exposureBase;                            // +12 a[1]
  float exposureScale;                           // +16 a[2]
  float adaptationRate;                          // +20 a[3]
  float luminancePower;                          // +24 a[4]
  uint32_t bloom;                                // +28 b
  uint32_t bloomLevel;                           // +32 c
  float blurRadius;                              // +36 d[0]
  float bloomStrength;                           // +40 d[1]
  uint32_t curve;                                // +44 e
  float unknown48;                               // +48 f[0]
  float curveWeights[kScriptPostCurveWeights];   // +52 f[1] to f[9]
};

// 0xB8: the garden's size, its width from a garden width asset. depth is retail's own.
struct scriptOpPinataSetGardenSize_s {
  int32_t maxWidthOfGarden;              // +4
  uint8_t gardenWidth[kScriptAidBytes];  // +8
  int32_t widthOfPerimeter;              // +16
  int32_t depth;                         // +20
};

// 0xB9, 0xBD and 0xBF: one value.
struct scriptOpPinataSetHaveDiggableSurface_s {
  int32_t haveDiggableSurface;  // +4
};
struct scriptOpPinataUnlockStuff_s {
  int32_t unlockBasicsOnly;  // +4
};
struct scriptOpPinataSetHaveTables_s {
  int32_t haveTables;  // +4
};

// 0xBA (nothing in retail), 0xBB, 0xBC and 0xC2: one asset.
struct scriptOpPinataSetDefaultGardenDesc_s {
  uint8_t descAid[kScriptAidBytes];  // +8
};
struct scriptOpPinataSetTimeSpline_s {
  uint8_t timeSplineAid[kScriptAidBytes];  // +8
};
struct scriptOpPinataScript_s {
  uint8_t scriptAid[kScriptAidBytes];  // +8 (0xBC the UI master scene's script, 0xC2 a pinata script)
};

// 0xBE: the garden's width from the profile, else one of two garden width assets. secondWidth is retail's own.
struct scriptOpPinataSetGardenWidthFromProfile_s {
  uint8_t fallbackWidth[kScriptAidBytes];  // +8
  uint8_t secondWidth[kScriptAidBytes];    // +16
};

// 0xC3 (retail only): the garden's time of day as it starts.
struct scriptOpPinataSetTimeOfDay_s {
  int32_t hours;    // +4
  int32_t minutes;  // +8
  int32_t seconds;  // +12
};

// ---------------------------------------------------------------------------------------------------------------------
// The record
// ---------------------------------------------------------------------------------------------------------------------

// An op of a script: its opcode and its operands (the member of its op; ops without operands have none).
struct scriptOp_s {
  uint32_t opcode;
  union {
    scriptOpSetBackground_s setBackground;
    scriptOpCreateSceneController_s createSceneController;
    scriptOpPreloadStats_s preloadStats;
    scriptOpSetFlags_s setFlags;
    scriptOpActorsFreeze_s actorsFreeze;
    scriptOpStartTune_s startTune;
    scriptOpStartAmbientTune_s startAmbientTune;
    scriptOpSetLight_s setLight;
    scriptOpSetLight2_s setLight2;
    scriptOpSwapObject_s swapObject;
    scriptOpSetSkyDome_s setSkyDome;
    scriptOpAvatarActivate_s avatarActivate;
    scriptOpUniqueId_s removeObject;
    scriptOpUniqueId_s avatarExplode;
    scriptOpMoveCameraToPoint_s moveCameraToPoint;
    scriptOpDisableTriggerWalkToDestRegion_s disableTriggerWalkToDestRegion;
    scriptOpShadowLightDirection_s shadowLightDirection;
    scriptOpActorsRemoveFromScene_s actorsRemoveFromScene;
    scriptOpBackgroundSetSwitch_s backgroundSetSwitch;
    scriptOpSetGameFlag_s setGameFlag;
    scriptOpActorsSetSwitch_s actorsSetSwitch;
    scriptOpCreateSceneControllerWithParams_s createSceneControllerWithParams;
    scriptOpSetBackgroundParams_s setBackgroundParams;
    scriptOpSetMarkerAsset_s setMarkerAsset;
    scriptOpAddWeatherComponent_s addWeatherComponent;
    scriptOpExecuteScriptAsset_s executeScriptAsset;
    scriptOpSetFog_s setFog;
    scriptOpSetFogNearFar_s setFogNearFar;
    scriptOpSetDepthOfField_s setDepthOfField;
    scriptOpSetCubeFog_s setCubeFog;
    scriptOpSetAppSceneId_s setAppSceneId;
    scriptOpSetDesaturation_s setDesaturation;
    scriptOpDependsOn_s dependsOn;
    scriptOpSetPostParams_s setPostParams;
    scriptOpPinataSetGardenSize_s pinataSetGardenSize;
    scriptOpPinataSetHaveDiggableSurface_s pinataSetHaveDiggableSurface;
    scriptOpPinataSetDefaultGardenDesc_s pinataSetDefaultGardenDesc;
    scriptOpPinataSetTimeSpline_s pinataSetTimeSpline;
    scriptOpPinataScript_s pinataUIMasterScene;
    scriptOpPinataUnlockStuff_s pinataUnlockStuff;
    scriptOpPinataSetGardenWidthFromProfile_s pinataSetGardenWidthFromProfile;
    scriptOpPinataSetHaveTables_s pinataSetHaveTables;
    scriptOpPinataScript_s pinataRunPinataScript;
    scriptOpPinataSetTimeOfDay_s pinataSetTimeOfDay;
  };
};

// A running script of a scene's script list (8 bytes on the guest, so in 32 bit pointer mode too): the op it is at and
// the script itself (its first op, the asset's data, closed when the script ends).
struct scriptListEntry_s {
  Ptr<const scriptOp_s> op;
  Ptr<const scriptOp_s> script;
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(scriptListEntry_s) == 8);
#endif

}  // namespace detip::native::script
