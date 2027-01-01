// scene_script2_music, native: the level script's music opcodes, and its setup opcodes (sceneScript2SetupExecute, the
// beta's scene_script2_setup inlined into this file by the retail build). A script starts and stops tunes and ambience
// beds on the scene's streams (scene_stream.cpp), the same stacks the garden's ambient tune controller plays on.
//
// The beta's names of the music opcodes: dbScript_Music_StartTune (0x3A), StopTune (0x3B), PlayWalkAbouts (0x45),
// PlayByTag (0x55), StartAmbientTune (0x57) and an empty 0x8D.

#include <bit>
#include <cstring>

#include "game/asset/asset.h"
#include "game/asset/asset_aid.h"
#include "game/draw/draw_types.h"
#include "game/ds/ds_list.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/light/light.h"
#include "game/obj/obj.h"
#include "game/scene/scene_astar.h"
#include "game/scene/scene_main.h"
#include "game/scene/scene_misc_pending.h"
#include "game/scene/scene_sfx.h"
#include "game/scene/scene_sfx_pending.h"
#include "game/scene/scene_types.h"
#include "game/script/script_types.h"
#include "game/weather/weather.h"
#include "ml/ml_constants.h"
#include "ml/ml_rotate.h"
#include "core/native.h"

namespace detip::native::scene {

namespace {

// The music handler's op that does nothing (the others are script_types.h's).
constexpr uint32_t kMusicNothing8D = 0x8D;

// The pinata scene script's commands (scene_pinata_script2.cpp) come first: 0xB8 to 0xC3.
constexpr uint32_t kPinataCommandFirst = script::kScriptOpPinataFirst;
constexpr uint32_t kPinataCommandCount = script::kScriptOpPinataLast - script::kScriptOpPinataFirst + 1;

// The opcode results of the script runner: 2 handled, 3 not one of this module's; 0xAE gives 0.
constexpr uint32_t kHandled = 2;
constexpr uint32_t kNotMine = 3;
constexpr uint32_t kAddAssetResult = 0;

constexpr float kByteToUnit = std::bit_cast<float>(0x3B808081u);        // 0x82161114, 1 / 255

// The default background parameters: aid_objparams_pinata_background.
constexpr const char* kBackgroundParamsFormat = "aid_objparams_%s_background";  // 0x82122D08
constexpr const char* kPinataName = "pinata";                                     // 0x82113384
constexpr uint32_t kAidTextSize = 128;

// The flag a model asks for when the sky dome's model is made.
constexpr uint32_t kSkyDomeModelFlags = 1;

// The units of the app's scene stack.
constexpr uint32_t kAppSceneUnits = 5;

// The walk about tunes (beta sceneMusicPlayWalkAbouts): an object spawned once per scene from the parameters a tag
// names. Retail keeps the tag at 0x82C4EA4C, which is zero in the image and written by nothing, so the object is never
// made; only the flag (0x82C4EA40) is raised. sceneMainKillExitScene clears the flag.
constexpr char kAidPrefix[] = "aid_";
int32_t g_walkAboutsStarted = 0;
const char g_walkAboutsTag[kAidTextSize] = {};

// A byte colour channel as the original turns it into a float: 0 to 1.
float Channel(uint8_t value) {
  return static_cast<float>(value) * kByteToUnit;
}

// The scene light's colours (byte triples) and its direction: (0, 0, 1) turned by rot.
void SetSceneLight(app::appScene_s* scene, const script::scriptRgb_s& ambient, const script::scriptRgb_s& modelAmbient, const script::scriptRgb_s& directional, const ml::mlRot_s* rot) {
  ml::mlVec up{0.0f, 0.0f, 1.0f};
  const float ambientR = Channel(ambient.r);
  const float ambientG = Channel(ambient.g);
  const float ambientB = Channel(ambient.b);
  const float modelR = Channel(modelAmbient.r);
  const float modelG = Channel(modelAmbient.g);
  const float modelB = Channel(modelAmbient.b);
  const float directionalR = Channel(directional.r);
  const float directionalG = Channel(directional.g);
  const float directionalB = Channel(directional.b);
  ml::mlVec direction;
  ml::mlVecRotateByRot(&direction, rot, &up);
  sceneLightWorkspace_s* light = &scene->light;
  light->ambient.colour = {ambientR, ambientG, ambientB, 1.0f};
  light->modelAmbient.colour = {modelR, modelG, modelB, 1.0f};
  light->directional.colour = {directionalR, directionalG, directionalB, 1.0f};
  light->directional.dir = direction;
}

// A scene controller's parameters: added to the scene's list before it runs, else made at once.
void LoadSceneController(app::appScene_s* scene, const uint8_t* paramsAid, int32_t live) {
  if (live == 0) {
    sceneMainLoadSceneController(scene, paramsAid);
    return;
  }
  obj::objParams_s* params = obj::objParamsAssetOpenDuplicate(paramsAid);
  if (params == nullptr) {
    return;
  }
  obj::objFactoryNewInstX(params);
  gl::glMemFree(params);
}

// The post processing parameters of a script's op in the order sceneSetPostParams takes them.
draw::postParams_s PostParamsOf(const script::scriptOpSetPostParams_s& op) {
  draw::postParams_s params;
  params.mode = op.autoExposure;
  params.a[0] = op.key;
  params.a[1] = op.exposureBase;
  params.a[2] = op.exposureScale;
  params.a[3] = op.adaptationRate;
  params.a[4] = op.luminancePower;
  params.b = op.bloom;
  params.c = op.bloomLevel;
  params.d[0] = op.blurRadius;
  params.d[1] = op.bloomStrength;
  params.e = op.curve;
  params.f[0] = op.unknown48;
  for (uint32_t i = 0; i < script::kScriptPostCurveWeights; ++i) {
    params.f[i + 1] = op.curveWeights[i];
  }
  return params;
}

}  // namespace

// sceneScript2MusicExecute(script, scene): the script's current opcode run when it is a music one. StartTune pushes the
// tune on the tune stack (muting the tunes below and, when asked, the ambience); StopTune pops the top tune when there
// is one; StartAmbientTune plays the bed and pushes it on the ambience stack without muting anything (the beta's
// sceneStreamStackPushAmbient inlined, as unbounded); PlayWalkAbouts spawns the walk about tunes once; PlayByTag and
// 0x8D do nothing in retail.
uint32_t sceneScript2MusicExecute(script::scriptListEntry_s* script, app::appScene_s* scene) {
  const script::scriptOp_s* const op = script->op;
  sceneStreamWorkspace_s* streams = &scene->stream;
  switch (op->opcode) {
    case script::kScriptOpStartTune: {
      uint32_t cue = op->startTune.audioCue;  // the stream calls take the cue's token by pointer and only read it
      sceneStreamStackPushTune(streams, &cue, op->startTune.volume, op->startTune.muteAmbient);
      return kHandled;
    }
    case script::kScriptOpStopTune:
      if (streams->tuneStack.count != 0) {
        mePopRefAtHeadOfStack(streams, &streams->tuneStack);
      }
      return kHandled;
    case script::kScriptOpPlayWalkAbouts:
      if (g_walkAboutsStarted != 0) {
        return kHandled;
      }
      if (std::memcmp(g_walkAboutsTag, kAidPrefix, sizeof(kAidPrefix) - 1) == 0) {
        alignas(8) uint8_t aid[kSceneScript2AidSize];
        asset::statsCommonGetStatsAidFromTag(g_walkAboutsTag, aid);
        obj::objParams_s* params = obj::objParamsAssetOpenDuplicate(aid);
        obj::objFactoryNewInstX(params);
        gl::glMemFree(params);
      }
      g_walkAboutsStarted = 1;
      return kHandled;
    case script::kScriptOpStartAmbientTune: {
      uint32_t cue = op->startAmbientTune.audioCue;
      const int32_t ref = sceneStream_meStartStream(streams, &cue, op->startAmbientTune.volume);
      if (ref != kSceneStreamNoRef) {
        sceneStream_s* stream = &streams->streams[ref];
        stream->mutedAmbient = 0;
        stream->mutedTunes = 0;
        sceneStreamStack_s* ambience = &streams->ambientStack;
        const int32_t count = ambience->count;
        ambience->refs[count] = ref;
        ambience->count = count + 1;
      }
      return kHandled;
    }
    case script::kScriptOpPlayByTag:
    case kMusicNothing8D:
      return kHandled;
    default:
      return kNotMine;
  }
}
DETIP_NATIVE(sub_8226B7D0, sceneScript2MusicExecute);

// sceneScript2SetupExecute(script, scene, live): the script's current opcode run when it is a setup one: the pinata
// commands first, then the background, scene controllers, packages, light, sky dome, fog, weather, markers and post
// processing the scene is made of. live is 0 while the scene is still being set up. Retail quirks: 0x8F works out a
// rotation about the y axis and drops it; 0xAE returns 0, not 2.
uint32_t sceneScript2SetupExecute(script::scriptListEntry_s* script, app::appScene_s* scene, int32_t live) {
  const script::scriptOp_s* const op = script->op;
  const uint32_t command = op->opcode - kPinataCommandFirst;
  if (command <= kPinataCommandCount - 1) {
    const uint32_t result = scenePinataScript2Execute(op, scene, command);  // the original passes the entry, whose first word points at the op
    if (static_cast<int32_t>(result) != 3) {
      return result;
    }
  }
  switch (op->opcode) {
    case script::kScriptOpSetBackground: {
      sceneMainLoadBackgroundWorkspace_s* background = &scene->loadbackground;
      asset::CopyAid(background->modelAid, op->setBackground.backgroundModelAid);
      uint64_t paramsAid;
      std::memcpy(&paramsAid, background->paramsAid, sizeof(paramsAid));
      std::memset(background->animAid, 0, sizeof(background->animAid));
      std::memset(background->animEventsAid, 0, sizeof(background->animEventsAid));
      if (paramsAid == 0) {
        char text[kAidTextSize];
        asset::assetIdPrintf(text, kBackgroundParamsFormat, kPinataName);
        asset::statsCommonGetStatsAidFromTag(text, background->paramsAid);
      }
      sceneAStarGetPreProcess()->loadForEveryScene = static_cast<uint32_t>(op->setBackground.requireAStar);
      return kHandled;
    }
    case script::kScriptOpCreateSceneController:
      LoadSceneController(scene, op->createSceneController.paramsAid, live);
      return kHandled;
    case script::kScriptOpCreateSceneControllerWithParams:
      LoadSceneController(scene, op->createSceneControllerWithParams.paramsAid, live);
      return kHandled;
    case script::kScriptOpPreloadStats: {
      if (asset::assetDbPackageManagerGetPackageListEnd() == asset::assetDbPackageManagerGetPackageListBegin()) {
        return kHandled;
      }
      sceneMainLoadWorkspace_s* load = &scene->load;
      asset::CopyAid(load->bundleAids[load->numBundles], op->preloadStats.statsAid);
      ++load->numBundles;
      return kHandled;
    }
    case script::kScriptOpSetFlags:
      scene->flags.flags = op->setFlags.flags;
      return kHandled;
    case script::kScriptOpSetLight: {
      const script::scriptOpSetLight_s* const lightOp = &op->setLight;
      SetSceneLight(scene, lightOp->ambientLightColour, lightOp->ambientLightColour, lightOp->directionalLightColour, &lightOp->directionalLightPYR);
      return kHandled;
    }
    case script::kScriptOpSetLight2: {
      const script::scriptOpSetLight2_s* const lightOp = &op->setLight2;
      SetSceneLight(scene, lightOp->ambientLightColour, lightOp->modelAmbientLightColour, lightOp->directionalLightColour, &lightOp->directionalLightPYR);
      return kHandled;
    }
    case script::kScriptOpSetSkyDome: {
      sceneSkyDomeWorkspace_s* sky = &scene->skydome;
      sceneSkyDomeReset(sky);
      sceneSkyDomeLayer_s* layer = &sky->layers[0];
      model::modelInst_s* model = layer->draw;
      if (model != nullptr) {
        gl::glModelKill(model);
      }
      layer->draw = gl::glModelMake(op->setSkyDome.skyDomeModelAid, kSkyDomeModelFlags);
      layer->rotating = 0;
      layer->drawScale = 1.0f;
      return kHandled;
    }
    case script::kScriptOpShadowLightDirection: {
      ml::mlVec axis{0.0f, 1.0f, 0.0f};
      const float angle = op->shadowLightDirection.angleDeg * ml::kDegreesToRadians;
      ml::mlMtx44 rotation;
      d3dx::D3DXMatrixRotationAxis(&rotation, &axis, angle);
      return kHandled;
    }
    case script::kScriptOpSetBackgroundParams:
      asset::CopyAid(scene->loadbackground.paramsAid, op->setBackgroundParams.backgroundParamsAid);
      return kHandled;
    case script::kScriptOpSetMarkerAsset:
      if (asset::assetDbExists(op->setMarkerAsset.markerAid) != 0) {
        sceneMainLoadMarkersFromSceneAid(&scene->marker, op->setMarkerAsset.markerAid);
      }
      return kHandled;
    case script::kScriptOpAddWeatherComponent: {
      const void* definition = asset::assetManOpen_821D1CD0(op->addWeatherComponent.weatherComponentAid);
      if (definition == nullptr) {
        return kHandled;
      }
      weather::weatherNewComponent(&scene->weather, static_cast<const weather::weatherComponentDefinition_s*>(definition));
      asset::assetManCloseUnitX(asset::meFindUnitByData(definition));
      return kHandled;
    }
    case script::kScriptOpExecuteScriptAsset: {
      // The sub script's record (its ops, the End op last) put on the scene's scripts, to run before the next op.
      const script::scriptOp_s* const data = static_cast<const script::scriptOp_s*>(asset::assetManOpen_821D1CD0(op->executeScriptAsset.scriptAid));
      script::scriptListEntry_s* entry = static_cast<script::scriptListEntry_s*>(ds::dsListInsert(&scene->scriptList));
      entry->op = data;
      entry->script = data;
      return kAddAssetResult;
    }
    case script::kScriptOpSetFog: {
      const script::scriptOpSetFog_s* const fogOp = &op->setFog;
      const float r = Channel(fogOp->fogColour.r);
      const float b = Channel(fogOp->fogColour.b);
      const float g = Channel(fogOp->fogColour.g);
      ml::mlVec4* colour = light::lightMainGetFogColour();
      *colour = {r, g, b, 0.0f};
      *light::lightMainGetFogOpacity() = fogOp->fogOpacity;
      return kHandled;
    }
    case script::kScriptOpSetFogNearFar:
      *light::lightMainGetFogNearDist() = op->setFogNearFar.fogNearDist;
      *light::lightMainGetFogFarDist() = op->setFogNearFar.fogFarDist;
      return kHandled;
    case script::kScriptOpSetDepthOfField: {
      const script::scriptOpSetDepthOfField_s* const dof = &op->setDepthOfField;
      scene->dof.params[0] = dof->nearBoundDistance;
      scene->dof.params[2] = dof->nearFocusDistance;
      scene->dof.params[1] = dof->farBoundDistance;
      scene->dof.params[3] = dof->farFocusDistance;
      return kHandled;
    }
    case script::kScriptOpSetCubeFog:
      scene->light.enableCubeFog = static_cast<uint32_t>(op->setCubeFog.enabled);
      return kHandled;
    case script::kScriptOpSetAppSceneId: {
      const int32_t type = op->setAppSceneId.id;
      for (uint32_t unit = 0; unit < kAppSceneUnits; ++unit) {
        if (app::appSceneWorkspaceGetUnitScene(unit) == scene) {
          app::appSceneWorkspaceSetUnitType(unit, type);
          break;
        }
      }
      return kHandled;
    }
    case script::kScriptOpSetDesaturation: {
      const script::scriptOpSetDesaturation_s* const tintOp = &op->setDesaturation;
      const float r = Channel(tintOp->rgb.r);
      const float b = Channel(tintOp->rgb.b);
      const float g = Channel(tintOp->rgb.g);
      post::postSetDarknessTint(r, g, b, tintOp->desaturateScalar, tintOp->gainScalar, 0);
      return kHandled;
    }
    case script::kScriptOpSetPostParams: {
      const draw::postParams_s params = PostParamsOf(op->setPostParams);
      draw::sceneSetPostParams(&params, reinterpret_cast<draw::postParamsCopy_s*>(scene->postParams));
      return kHandled;
    }
    case 0x05:
    case 0x0C:
    case 0x4C:
    case 0x61:
    case 0x64:
    case 0x8A:
    case 0xA1:
    case 0xA2:
    case 0xA4:
    case 0xA5:
    case 0xAC:
    case 0xAD:
    case script::kScriptOpDependsOn:
      return kHandled;
    default:
      return kNotMine;
  }
}
DETIP_NATIVE(sub_8226BA78, sceneScript2SetupExecute);

// Whether the walk about tunes were started this scene (native only, unmarked).
int32_t* sceneScript2GetMusicPlaying() {
  return &g_walkAboutsStarted;
}

}  // namespace detip::native::scene
