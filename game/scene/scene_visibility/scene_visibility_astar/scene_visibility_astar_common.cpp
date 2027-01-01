// scene_visibility_astar_common, native: what the visibility checks share: whether two nodes of the graph connect and
// whether a node lets the check through. The linker put the scene transitions' texture fade here too (it has no file
// of its own): the fade's texture opened and closed, its state changes, its tick and its draw over the whole screen.

#include "game/asset/asset.h"
#include "game/astar/astar.h"
#include "game/astar/astar_support.h"
#include "game/cam/cam.h"
#include "game/db/db_types.h"
#include "game/scene/scene_misc.h"
#include "game/scene/scene_misc_pending.h"
#include "game/scene/scene_types.h"
#include "ml/ml_fpu.h"
#include "ml/ml_scalar.h"
#include "core/native.h"

namespace detip::native::scene {

namespace {

namespace fpu = ml::fpu;

// drawCommonSetZMode's mode that compares depth without writing it.
constexpr uint32_t kZModeTestNoWrite = 2;

// The internal draw flag held while a transition is not idle.
constexpr uint32_t kDrawFlagTransition = 8;

// aStarNodeData_s.connectionMask of a node every node connects to.
constexpr uint8_t kNodeConnectsToAll = 255;

// The aStarNodeData_s bits _sceneVisibilityAStarCommonTestNode reads: the solid count in the flags (mask 0x78), see
// through (0x4); in flags2 camera solid (0x1) and the not player see through bits (0xF0).
constexpr uint16_t kNodeSolidMask = 0x78;
constexpr uint16_t kNodeSeeThrough = 0x4;
constexpr uint8_t kNodeCameraSolid = 0x1;
constexpr uint8_t kNodeNotPlayerSeeThroughMask = 0xF0;

// The region flag of the regions that block visibility.
constexpr uint32_t kRegionBlocksVisibility = 4;

// The transition's colour given to its texture fade.
void CopyColour(sceneTransition_s* transition) {
  const uint8_t g = transition->colour[1];
  const uint8_t b = transition->colour[2];
  const uint8_t a = transition->colour[3];
  transition->textureColour[0] = transition->colour[0];
  transition->textureColour[1] = g;
  transition->textureColour[2] = b;
  transition->textureColour[3] = a;
}

// The holds a transition keeps while it is not idle (pausing, the no controller test and the internal draw flag),
// taken (step 1) or given back (step -1).
void HoldWhileActive(int32_t step) {
  int32_t* const pause = app::appMainGetPauseDisable();
  int32_t* const controller = app::appMainGetNoControllerTestDisable();
  uint32_t* const flags = render::drawGetFlagsInternalSet();
  const int32_t controllerCount = *controller;
  *pause += step;
  *controller = controllerCount + step;
  const uint32_t drawFlags = *flags;
  *flags = step > 0 ? drawFlags | kDrawFlagTransition : drawFlags & ~kDrawFlagTransition;
}

// A texture's size in pixels as the original converts it (extsw, fcfid, frsp).
float TextureSize(uint16_t size) {
  return static_cast<float>(static_cast<int32_t>(size));
}

// The colour the texture fade draws in, as the guest's word (red in the top byte).
uint32_t ColourWord(const uint8_t colour[4]) {
  return (static_cast<uint32_t>(colour[0]) << 24) | (static_cast<uint32_t>(colour[1]) << 16) | (static_cast<uint32_t>(colour[2]) << 8) | colour[3];
}

}  // namespace

// sceneTransitionGetTypes(): the scene transition types, cleared until appMainInit sets their functions.
sceneTransitionType_s* sceneTransitionGetTypes() {
  static sceneTransitionType_s types[kSceneTransitionTypeCount] = {};
  return types;
}

// sceneTransitionRegisterType(transition): the texture fade has no texture yet (IDA has it with the rex_ prefix).
void sceneTransitionRegisterType(sceneTransition_s* transition) {
  transition->texture = nullptr;
}
DETIP_NATIVE(sub_8226F588, sceneTransitionRegisterType);

// sceneTransitionTextureKill(transition): the fade's texture closed and its unit discarded.
void sceneTransitionTextureKill(sceneTransition_s* transition) {
  asset::assetManCloseData(transition->texture.get());
  asset::meDiscardUnit(asset::meFindUnitByData(transition->texture.get()));
  transition->texture = nullptr;
}
DETIP_NATIVE(sub_8226F990, sceneTransitionTextureKill);

// sceneTransitionTextureStartFadeOut(transition): the fade takes the transition's colour and opens its texture by the
// name the transition points to (+8, as the original: assetManOpen by text).
void sceneTransitionTextureStartFadeOut(sceneTransition_s* transition) {
  CopyColour(transition);
  transition->texture = static_cast<db::dbTexture_s*>(asset::assetManOpen(transition->textureName.get()));
  transition->textureTime = 0.0f;
}
DETIP_NATIVE(sub_8226F9D8, sceneTransitionTextureStartFadeOut);

// sceneTransitionTextureStartFadeIn(transition): the fade takes the transition's colour and opens its texture again.
void sceneTransitionTextureStartFadeIn(sceneTransition_s* transition) {
  CopyColour(transition);
  if (transition->texture != nullptr) {
    asset::assetManCloseData(transition->texture.get());
  }
  transition->texture = static_cast<db::dbTexture_s*>(asset::assetManOpen(transition->textureName.get()));
}
DETIP_NATIVE(sub_8226FA38, sceneTransitionTextureStartFadeIn);

// sceneTransitionSetMode(transition, mode): the transition's state. Leaving idle takes the holds on pausing, the
// controller test and the internal draw flag, coming back to idle gives them back; leaving a fade out or a fade in
// clears the scene stack's flag of that fade ticking.
void sceneTransitionSetMode(sceneTransition_s* transition, int32_t mode) {
  const int32_t state = transition->mode;
  if (state == mode) {
    return;
  }
  if (state == kSceneTransitionIdle) {
    HoldWhileActive(1);
  } else if (state == kSceneTransitionFadeOut) {
    *app::appSceneWorkspaceGetTickTransitionOut() = 0;
  } else if (state == kSceneTransitionFadeIn) {
    *app::appSceneWorkspaceGetTickTransitionIn() = 0;
  }
  transition->mode = mode;
  if (mode != kSceneTransitionIdle) {
    return;
  }
  HoldWhileActive(-1);
}
DETIP_NATIVE(sub_8226FAA8, sceneTransitionSetMode);

// sceneTransitionTextureTick(transition): the fade's time counted down by the frame's tick while above zero; a fade out
// that ran out moves to the hold state (the original inlines sceneTransitionSetMode for it), a fade in that ran below
// zero goes idle. Returns the state.
int32_t sceneTransitionTextureTick(sceneTransition_s* transition) {
  const float time = transition->time;
  if (!(time <= 0.0f)) {
    transition->time = time - app::appGetDeltaTick();
  }
  const int32_t state = transition->mode;
  if (state == kSceneTransitionFadeOut) {
    if (transition->time > 0.0f) {
      return transition->mode;
    }
    sceneTransitionSetMode(transition, kSceneTransitionHold);
  } else if (state == kSceneTransitionFadeIn && transition->time < 0.0f) {
    sceneTransitionSetMode(transition, kSceneTransitionIdle);
  }
  return transition->mode;
}
DETIP_NATIVE(sub_8226F598, sceneTransitionTextureTick);

// sceneTransitionTextureDraw(transition): the fade's texture drawn over the whole screen in its colour: its frame mapped
// from the fade's time (counting up while fading out or while a stretched fade fades in, down while another fade fades
// in, the last frame while holding), its UVs scaled so the texture covers the screen (a fade in counting down flips
// it). An idle transition draws frame 0 with UVs the original never sets (whatever its stack held: a retail quirk);
// natively they are zero.
void sceneTransitionTextureDraw(sceneTransition_s* transition) {
  const int32_t state = transition->mode;
  const cam::camMainWorkspace_s* const camera = cam::camMainGetWorkspace();
  const float screenHeight = static_cast<float>(camera->viewport.h);
  const float screenWidth = static_cast<float>(camera->viewport.w);
  ml::mlVec2 size{screenWidth * 0.5f - 1.0f, screenHeight * 0.5f - 1.0f};
  ml::mlVec2 scale = {0.0f, 0.0f};

  uint8_t frame = 0;
  if (state == kSceneTransitionFadeOut || state == kSceneTransitionFadeIn) {
    const db::dbTexture_s* texture = transition->texture;
    const float duration = transition->duration;
    const float time = transition->time;
    const float frames = static_cast<float>(db::dbTextureGetFrameCount(texture));
    const bool countingUp = state == kSceneTransitionFadeOut || transition->stretch != 0;
    const float mapped = countingUp ? ml::mlMap(time, 0.0f, duration, frames - 1.0f, 0.0f) : ml::mlMap(time, 0.0f, duration, 0.0f, frames);
    frame = static_cast<uint8_t>(fpu::ConvertToInt64TowardZero(static_cast<double>(mapped)));
    const db::dbTexture_s* drawn = transition->texture;
    const float textureHeight = TextureSize(drawn->height);
    const float textureWidth = TextureSize(drawn->width);
    if (countingUp) {
      scale = {screenWidth / textureWidth, screenHeight / textureHeight};
    } else {
      const float scaleY = -1.0f / textureHeight * screenHeight;
      scale = {-(screenWidth / textureWidth), scaleY};
    }
  } else if (state == kSceneTransitionHold) {
    const db::dbTexture_s* texture = transition->texture;
    const float textureHeight = TextureSize(texture->height);
    const float textureWidth = TextureSize(texture->width);
    frame = static_cast<uint8_t>(db::dbTextureGetFrameCount(texture) + 255);
    scale = {screenWidth / textureWidth, screenHeight / textureHeight};
  }

  const uint32_t colour = ColourWord(transition->textureColour);
  db::dbTexture_s* const texture = transition->texture;
  cam::meOrthoCameraEnable(render::renderGetDevice());
  render::drawCommonResetStateNoBlock(render::renderGetDevice());
  render::drawCommonSetAlphaTest();
  render::drawCommonSetZMode(render::renderGetDevice(), kZModeTestNoWrite);
  render::drawCommonSetScreenQuadState();
  render::meDraw2dCommonWithUVs(texture, &size, &scale, colour, frame);
  render::drawColourTriBegin();
}
DETIP_NATIVE(sub_8226F6A8, sceneTransitionTextureDraw);

// _sceneVisibilityAStarCommonTestNode(scene, data, node, nodePrev, flags, region, owner, surfaceTable): whether the
// check passes the node: not camera solid (kVisibilityCheckCamera); not solid (kVisibilityCheckSolid), and then its
// surface not free in surfaceTable, else see through and (kVisibilityCheckPlayerSeeThrough) not blocking the player's
// view; and (kVisibilityCheckRegions) in no region that blocks visibility other than region, among those without an id
// or with owner's. nodePrev is not read.
int32_t _sceneVisibilityAStarCommonTestNode(app::appScene_s* scene, const astar::aStarData_s* data, int32_t node, [[maybe_unused]] int32_t nodePrev, uint32_t flags, const sceneRegion_s* region, uint32_t owner, const astar::aStarSurfaceTable_s* surfaceTable) {
  if ((flags & kVisibilityCheckCamera) != 0 && (astar::Node(data, node)->flags2 & kNodeCameraSolid) != 0) {
    return 0;
  }
  const astar::aStarNodeData_s* nodeData = nullptr;
  if ((flags & kVisibilityCheckSolid) != 0) {
    nodeData = astar::Node(data, node);
    if ((nodeData->flags & kNodeSolidMask) != 0) {
      return 0;
    }
    if (surfaceTable != nullptr) {
      uint32_t surface = nodeData->overrideSurface;
      if (surface == 0) {
        surface = nodeData->surface;
      }
      if (surfaceTable->costs[surface] == 0.0f) {
        return 0;
      }
    }
  } else {
    if ((flags & kVisibilityCheckPlayerSeeThrough) != 0 && (astar::Node(data, node)->flags2 & kNodeNotPlayerSeeThroughMask) != 0) {
      return 0;
    }
    nodeData = astar::Node(data, node);
    if ((nodeData->flags & kNodeSeeThrough) == 0) {
      return 0;
    }
  }
  if ((flags & kVisibilityCheckRegions) == 0) {
    return 1;
  }
  const ml::mlVec position = nodeData->position;
  const sceneRegion_s* found = sceneRegionGetRegionFlagsWithIgnoreOption(&scene->region, &position, kRegionBlocksVisibility, 0, owner);
  return found == nullptr || found == region ? 1 : 0;
}
DETIP_NATIVE(sub_8226FC38, _sceneVisibilityAStarCommonTestNode);

// _sceneVisibilityAStarCommonTestNodeConnection(data, node, nodePrev): whether nodePrev is a successor of node (any is,
// for a node every node connects to), asking with connectivity, solid and occupied nodes allowed.
int32_t _sceneVisibilityAStarCommonTestNodeConnection(const astar::aStarData_s* data, int32_t node, int32_t nodePrev) {
  if (astar::Node(data, node)->connectionMask == kNodeConnectsToAll) {
    return 1;
  }
  astar::aStarDataGetNodeSuccessorContextIn_s context;
  context.data = data;
  context.node = node;
  int32_t direction = 0;
  context.extraCostSolid = 0;
  context.excludeDiagonalsAcrossSolid = 0;
  context.freeSpaceRadius = 0.0f;
  context.surfacesAffectedBy = 0xFFFFFFFFu;
  context.surfaceTable = nullptr;
  context.queryInfo = nullptr;
  context.requiresFreeSpaceTest = 0;
  context.isSurfaceTransitionCostEnabled = 0;
  context.checkConnectivity = 1;
  context.allowSolid = 1;
  context.allowOccupied = 1;
  float cost = 0.0f;
  int32_t successor = 0;
  while (astar::aStarDataPPGetNodeSuccessor(&context, &cost, &successor, &direction) != nullptr) {
    if (successor == nodePrev) {
      return 1;
    }
  }
  return 0;
}
DETIP_NATIVE(sub_8226FB48, _sceneVisibilityAStarCommonTestNodeConnection);

}  // namespace detip::native::scene
