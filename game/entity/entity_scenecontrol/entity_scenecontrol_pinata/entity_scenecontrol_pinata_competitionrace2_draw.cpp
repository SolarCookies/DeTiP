// entity_scenecontrol_pinata_competitionrace2_draw, native: the race's own draw (docs/native_competitions.md). The
// console's race set its device up by hand and drew the track: in the scene's opaque pass the ground on a grid of
// eight cells, once for every eight cells of the track the camera keeps, then its grass shells layer by layer; in the
// pass after the opaque models the water below the track. Natively each draw is a record of the renderer's race work
// (render/race/race_work.h) with the shader pair, textures and constant registers the original set; the grid's
// buffers and the surface's two textures are made once, when the race sets its surface up (meSetupDirectXStuff).
//
// After the ground's shells, when the scene's first background has a garden setup (unit 10 of its model), the
// original drew that setup's perimeter meshes, their long grass patches and their grass shells; the perimeter meshes
// and their shells at the lap the hud shows (and the neighbour lap when the racers' span reaches it). Natively the
// setup's meshes go into the renderer's buffers at the race's first draw and are let go with the race
// (competitionRace2ReleaseSetupMeshes).

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <map>
#include <memory>
#include <vector>

#include "core/native.h"
#include "game/cam/cam.h"
#include "game/cam/cam_types.h"
#include "game/app/app_access.h"
#include "game/avatar/avatar_types.h"
#include "game/cutscene/cutscene.h"
#include "game/db/db.h"
#include "game/db/db_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_competition_pending.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_competitionrace2.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_competitionrace2_types.h"
#include "game/light/light.h"
#include "game/light/light_types.h"
#include "game/render/render_device.h"
#include "game/render/render_device_draw.h"
#include "game/scene/scene_control.h"
#include "game/scene/scene_types.h"
#include "ml/ml_d3dx.h"
#include "render/models/model_buffers.h"
#include "render/race/race_work.h"
#include "render/render_quality.h"
#include "render/renderer.h"

namespace detip::native::entity::scenecontrol {

namespace {

namespace race = render::race;
using Race = entitySceneControlPinataCompetitionRace2Inst_s;
using race::RaceDraw;
using race::RaceKind;
using render::TextureRef;

// The draw's passes (the scene's drawScene parameter): the opaque pass, then the one after the opaque models.
constexpr uint32_t kPassOpaque = 1;
constexpr uint32_t kPassAfterOpaque = 2;

// The grid (meSetupDirectXStuff): 57 rows of 7 x rows + 1 vertices, eight cells along with seven rows a cell, seven
// columns a lane; drawn as quads, 56 x 7 x rows of them.
constexpr uint32_t kGridRows = 57;
constexpr uint32_t kRowsPerCell = 7;
constexpr uint32_t kCellsPerChunk = 8;
constexpr uint32_t kTexelsPerCell = 5;  // the surface textures' texels a cell, each way
constexpr int32_t kFirstChunkAtStart = -64;  // where the ground starts while the window's back is at cell 0

// The fetch slots the original bound.
constexpr uint32_t kFetchBank = 16;
constexpr uint32_t kFetchLayout = 15;
constexpr uint32_t kFetchShadow = 14;

// The track's textures by their place in the race's slots (+0x154 on).
enum TrackTexture : uint32_t {
  kTexGround = 0, kTexNormal = 1, kTexOcclusion = 2, kTexParallax = 3, kTexDepthRamp = 4, kTexGrass = 5, kTexShellFur = 6, kTexLaneA = 7, kTexLaneB = 9, kTexStripes = 11, kTexFins = 12, kTexWaterBump0 = 13, kTexWaterBump1 = 14,
};

// The ground's and the shells' constants the original wrote by hand.
constexpr float kShadowAmbient = 0.4f;      // PS c254.x: what light a shadowed point keeps
constexpr float kShadowBias = 0.005f;       // taken from the depth row's w
constexpr float kAlphaReference = 2.0f / 255.0f;
constexpr int32_t kShellLayers = 12;        // layers 1 to 11 are drawn
constexpr float kShellStep = 0.08f;
constexpr float kShellCurve = 0.0044444446f * 0.00060000003f;
constexpr float kShellShade = 0.06666667f;
constexpr float kWaterHeight = -25.0f;      // the water quad's y (0x82BF7C00)
constexpr int32_t kGardenSetupUnit = 10;    // the background model's garden setup (meGetUnit)
constexpr int32_t kPerimeterShellLayers = 12;  // layers 0 to 11 on the perimeter meshes
constexpr float kPerimeterShellSway = 0.06f;   // VS c6.y of the perimeter's shells (not read)
constexpr uint32_t kLongGrassCopies = 4;    // a patch's vertices, once for each fin corner
constexpr float kLongGrassCopyEpsilon = 0.00001f;  // VS c247.w (flt_821613DC), the copy's floor taken just above
constexpr float kWaterScroll[4] = {0.0056f, 0.0096f, -0.00176f, -0.002f};
constexpr float kWaterParams[4] = {0.75f, 10.0f, 0.25f, 0.0f};  // PS c247

void Set4(float out[4], float x, float y, float z, float w) {
  out[0] = x;
  out[1] = y;
  out[2] = z;
  out[3] = w;
}

// The constant rows the game writes for a matrix (its transpose: register i is column i), from register `first`.
void StoreRows(float (*out)[4], const ml::mlMtx44& m) {
  for (int r = 0; r < 4; ++r) {
    for (int c = 0; c < 4; ++c) {
      out[r][c] = m.m[c][r];
    }
  }
}

// The matrix as the original's transposed copy holds it, into registers as they are (already transposed).
void StoreAsIs(float (*out)[4], const ml::mlMtx44& m) {
  for (int r = 0; r < 4; ++r) {
    for (int c = 0; c < 4; ++c) {
      out[r][c] = m.m[r][c];
    }
  }
}

TextureRef Ref(const db::dbTexture_s* texture, const render::Sampling& sampling, uint32_t frame = 0) {
  if (texture == nullptr) {
    return {};
  }
  const uint32_t frames = texture->numFrames > 1 ? texture->numFrames : 1;
  return TextureRef{texture->renderTexture, static_cast<uint16_t>(frame % frames), sampling};
}

const db::dbTexture_s* Track(const Race* race, TrackTexture index) { return race->textures[index].get(); }

// The scene's tone curve (PS b132, which the race never writes: the models' value, the first word of the scene's post
// settings, as the render manager's capture takes it).
uint32_t ToneMapFlag(const Race* race) {
  uint32_t on = 0;
  if (race->base.scene != nullptr) {
    std::memcpy(&on, race->base.scene->postParams, sizeof(on));
  }
  return on != 0 ? race::kFlagToneMap : 0;
}

// The world rows of a piece of the track `cell` cells along (D3DXMatrixTranslation(0, 0, cell x mapScale x 2)), and its
// world view projection with the main camera's (drawCommonSetVertexShaderTransformMtxLastFrameMtxs).
void StoreWorld(race::RaceConstants& c, const Race* race, int32_t cell) {
  ml::mlMtx44 world;
  d3dx::D3DXMatrixTranslation(&world, 0.0f, 0.0f, static_cast<float>(cell) * race->mapScale * 2.0f);
  const cam::camMainWorkspace_s* const camera = cam::camMainGetWorkspace();
  ml::mlMtx44 transform;
  d3dx::D3DXMatrixMultiply(&transform, &world, &camera->viewMtx);
  d3dx::D3DXMatrixMultiply(&transform, &transform, &camera->projMtx);
  StoreRows(&c.vs[0], transform);
  StoreRows(&c.vs[12], world);
}

// The light and camera every draw of the opaque pass shares, and the shadow: PS c248 to c255 and VS c8 to c11.
struct Scene {
  ml::mlVec camera;
  ml::mlMtx44 shadowUv;     // transposed, as the registers hold it
  ml::mlMtx44 shadowDepth;  // transposed: its row 2 the depth row
};

// The shadow's matrices of the frame before once the race has them (the original's +0xA0 and +0xE0), and this frame's
// kept for the next.
Scene SceneOf(Race* race) {
  Scene scene{};
  cam::camMainGetPos(&scene.camera);
  const uint32_t buffer = light::lightShadowGetShadowCasterListIndex();
  ml::mlMtx44 uv;
  light::lightShadowShadowBufferGetUVTransformMatrix(&uv, buffer);
  d3dx::D3DXMatrixTranspose(&uv, &uv);
  const light::lightShadowShadowBuffer_s& shadow = light::lightShadowGetShadowBuffers()->buffers[buffer];
  ml::mlMtx44 depth;
  d3dx::D3DXMatrixMultiply(&depth, &shadow.view, &shadow.projection);
  d3dx::D3DXMatrixTranspose(&depth, &depth);
  if (race->lastShadowValid != 0) {
    scene.shadowUv = race->lastShadowUv;
    scene.shadowDepth = race->lastShadowViewProj;
  } else {
    scene.shadowUv = uv;
    scene.shadowDepth = depth;
    race->lastShadowValid = 1;
  }
  race->lastShadowUv = uv;
  race->lastShadowViewProj = depth;
  return scene;
}

RaceDraw BaseDraw(RaceKind kind, const Race* race, const Scene& scene) {
  RaceDraw draw;
  draw.kind = kind;
  draw.depth = race::RaceDepth::kTestWrite;  // the scene's Z mode, which the race leaves as it is
  draw.mesh.vertices = race->groundVertices;
  draw.mesh.indices = race->groundIndices;
  draw.mesh.index_count = (kGridRows - 1) * kRowsPerCell * race->tuning.rows * 6;
  race::RaceConstants& c = draw.constants;
  const light::lightMainWorkspace_s* const light = light::lightMainGetWorkspace();
  const competitionRace2Tuning_s& t = race->tuning;
  StoreAsIs(&c.vs[8], scene.shadowUv);
  Set4(c.ps_high[1], scene.camera.x, scene.camera.y, scene.camera.z, 0.0f);
  Set4(c.ps_high[2], light->dirLightCol.x, light->dirLightCol.y, light->dirLightCol.z, light->dirLightCol.w);
  Set4(c.ps_high[3], light->dirLightDir.x, light->dirLightDir.y, light->dirLightDir.z, 0.0f);
  const float inverseCell = 1.0f / t.groundCell;
  Set4(c.ps_high[4], t.groundScale[0] * inverseCell, t.groundScale[1] * inverseCell, t.groundScale[2] * inverseCell, 0.0f);
  Set4(c.ps_high[5], t.groundCell, t.groundParam, t.groundCell * 0.5f, inverseCell);
  Set4(c.ps_high[6], t.groundColour[0], t.groundColour[1], t.groundColour[2], t.groundColour[3]);
  Set4(c.ps_high[7], kShadowAmbient, 0.0f, 0.0f, 0.0f);
  const float* row = scene.shadowDepth.m[2];
  Set4(c.ps_high[8], row[0], row[1], row[2], row[3] - kShadowBias);
  draw.ambient[0] = light->ambientCol.x;
  draw.ambient[1] = light->ambientCol.y;
  draw.ambient[2] = light->ambientCol.z;
  draw.textures[kFetchShadow] = render::TargetRef(render::Target::kSunShadow0, render::kShadowMap);
  draw.textures[kFetchLayout] = TextureRef{race->layoutTexture, 0, render::kLinearWrap};
  draw.textures[kFetchBank] = TextureRef{race->bankTexture, 0, render::kLinearWrap};
  return draw;
}

// The ground (VS 0x82BF2624 / PS 0x82BF3F00): for every eight cells from the window's back, both faces.
void AddGround(race::RaceWork& work, const Race* race, const Scene& scene) {
  RaceDraw base = BaseDraw(RaceKind::kGround, race, scene);
  race::RaceConstants& c = base.constants;
  const competitionRace2Tuning_s& t = race->tuning;
  Set4(c.vs[5], static_cast<float>(t.rows) * static_cast<float>(kRowsPerCell), static_cast<float>((kGridRows - 1)), 0.0f, 0.0f);
  Set4(c.vs[6], t.walk.scale, 0.0f, 0.0f, 0.0f);
  base.textures[0] = Ref(Track(race, kTexGround), render::kLinearWrap);
  base.textures[1] = Ref(Track(race, kTexDepthRamp), render::kLinearWrap);
  base.textures[2] = Ref(Track(race, kTexGrass), render::kLinearWrap);
  base.textures[3] = Ref(Track(race, kTexNormal), render::kLinearWrap);
  base.textures[5] = Ref(Track(race, kTexParallax), render::kLinearWrap);
  base.textures[6] = Ref(Track(race, kTexOcclusion), render::kLinearWrap);
  base.textures[11] = Ref(Track(race, kTexLaneA), render::kLinearWrap);
  base.textures[12] = Ref(Track(race, kTexLaneB), render::kLinearWrap);
  base.textures[13] = Ref(Track(race, kTexStripes), render::kLinearWrap);
  int32_t cell = race->windowBack != 0 ? race->windowBack : kFirstChunkAtStart;
  for (; cell < race->windowFront; cell += kCellsPerChunk) {
    RaceDraw draw = base;
    StoreWorld(draw.constants, race, cell);
    Set4(draw.constants.vs[4], static_cast<float>(cell) / static_cast<float>(t.cellsPerLap), 0.0f, t.groundUv[0], t.groundUv[1]);
    work.draws.push_back(draw);
  }
}

// The grass shells (VS 0x82BF23E4 / PS 0x82BF4030): layers 1 to 11 over the ground, each for every eight cells from
// the window's back, alpha blended and tested above 2 / 255, back faces culled (drawn both ways natively).
void AddShells(race::RaceWork& work, const Race* race, const Scene& scene) {
  RaceDraw base = BaseDraw(RaceKind::kShell, race, scene);
  base.blend = race::RaceBlend::kAlpha;
  race::RaceConstants& c = base.constants;
  const competitionRace2Tuning_s& t = race->tuning;
  const light::lightMainWorkspace_s* const light = light::lightMainGetWorkspace();
  Set4(c.ps[1], light->ambientCol.x, light->ambientCol.y, light->ambientCol.z, light->ambientCol.w);
  Set4(c.ps[2], light->dirLightDir.x, light->dirLightDir.y, light->dirLightDir.z, 0.0f);
  Set4(c.ps[3], light->dirLightCol.x, light->dirLightCol.y, light->dirLightCol.z, light->dirLightCol.w);
  Set4(c.vs[5], light->dirLightDir.x, light->dirLightDir.y, light->dirLightDir.z, 0.0f);
  Set4(c.vs[6], static_cast<float>(t.rows) * static_cast<float>(kRowsPerCell), static_cast<float>((kGridRows - 1)), 0.0f, 0.0f);
  c.flags[0] |= race::kFlagAlphaTest | ToneMapFlag(race);
  c.alpha_reference[0] = kAlphaReference;
  base.textures[1] = Ref(Track(race, kTexGrass), render::kLinearWrap);
  base.textures[6] = Ref(Track(race, kTexOcclusion), render::kLinearWrap);
  for (int32_t layer = 1; layer < kShellLayers; ++layer) {
    if (!render::quality::GrassLayerDrawn(layer)) {
      continue;
    }
    RaceDraw shell = base;
    const float l = static_cast<float>(layer);
    Set4(shell.constants.vs[7], 0.0f, static_cast<float>(layer + 1) * kShellStep, l * l * kShellCurve, l * kShellShade);
    std::copy(std::begin(shell.constants.vs[7]), std::end(shell.constants.vs[7]), shell.constants.ps[0]);
    shell.textures[0] = Ref(Track(race, kTexShellFur), render::kLinearWrap, static_cast<uint32_t>(layer));
    for (int32_t cell = race->windowBack; cell < race->windowFront; cell += kCellsPerChunk) {
      RaceDraw draw = shell;
      StoreWorld(draw.constants, race, cell);
      Set4(draw.constants.vs[4], static_cast<float>(cell) / static_cast<float>(t.cellsPerLap), 0.0f, t.groundUv[0], t.groundUv[1]);
      work.draws.push_back(draw);
    }
  }
}

// The background's garden setup meshes in the renderer's buffers: each perimeter mesh's triangles its colour draws (a
// vertex with a grass amount of 1 or more killed by its vertex shader, a triangle all of whose vertices it kills left
// out) and its shells draw (a vertex without grass killed), and each long grass patch's four copies of its vertices
// with its quads as triangles.
struct SetupMesh {
  race::RaceMesh colour;
  race::RaceMesh shells;
};

struct SetupPatch {
  race::RaceMesh mesh;
  int32_t vertices = 0;  // in one copy
};

struct SetupMeshes {
  const db::dbGardenSetup_s* setup = nullptr;
  std::vector<SetupMesh> perimeter;
  std::vector<SetupPatch> patches;
};

std::map<const Race*, SetupMeshes>& SetupCache() {
  static auto* const cache = new std::map<const Race*, SetupMeshes>();
  return *cache;
}

template <typename T>
std::vector<uint8_t> BytesOf(const T* values, size_t count) {
  const auto* first = reinterpret_cast<const uint8_t*>(values);
  return std::vector<uint8_t>(first, first + count * sizeof(T));
}

race::RaceMesh Upload(render::Renderer* renderer, std::vector<uint8_t> vertices, const std::vector<uint32_t>& indices, const char* name) {
  if (indices.empty()) {
    return {};
  }
  race::RaceMesh mesh;
  mesh.vertices = renderer->buffers().Create(std::move(vertices), render::models::BufferUse::kVertex, name);
  mesh.indices = renderer->buffers().Create(BytesOf(indices.data(), indices.size()), render::models::BufferUse::kIndex, name);
  mesh.index_count = static_cast<uint32_t>(indices.size());
  return mesh;
}

// A perimeter mesh's triangles that keep a vertex the test does not kill.
template <typename Kills>
std::vector<uint32_t> TrianglesKept(const db::dbGardenMesh_s& mesh, Kills&& kills) {
  const auto* vertices = static_cast<const db::dbGardenPerimeterVertex_s*>(mesh.vertices.get());
  const auto count = static_cast<uint32_t>(mesh.numVertices);
  const uint32_t* indices = mesh.indices.get();
  std::vector<uint32_t> list;
  for (int32_t i = 0; i + 3 <= mesh.numIndices; i += 3) {
    const uint32_t* t = indices + i;
    if (std::max({t[0], t[1], t[2]}) >= count) {
      continue;
    }
    if (!kills(vertices[t[0]]) || !kills(vertices[t[1]]) || !kills(vertices[t[2]])) {
      list.insert(list.end(), {t[0], t[1], t[2]});
    }
  }
  return list;
}

// The garden setup of the scene's first background (unit 10 of its model), null without one.
const db::dbGardenSetup_s* SetupOf(const Race* race) {
  const avatar::avatarInst_s* const background = race->base.scene != nullptr ? app::appSceneGetFirstBackground(race->base.scene) : nullptr;
  const db::dbModel_s* const model = background != nullptr ? background->_model.model.get() : nullptr;
  return model != nullptr ? static_cast<const db::dbGardenSetup_s*>(db::meGetUnit(model, kGardenSetupUnit)) : nullptr;
}

// The race's garden setup meshes, made at its first draw with a setup; null without one.
const SetupMeshes* MeshesOf(const Race* race) {
  const db::dbGardenSetup_s* const setup = SetupOf(race);
  render::Renderer* const renderer = render::renderDeviceRenderer();
  if (setup == nullptr || renderer == nullptr) {
    return nullptr;
  }
  SetupMeshes& made = SetupCache()[race];
  if (made.setup == setup) {
    return &made;
  }
  competitionRace2ReleaseSetupMeshes(race);
  SetupMeshes& fresh = SetupCache()[race];
  fresh.setup = setup;
  for (int32_t i = 0; setup->perimeterMeshes != nullptr && i < setup->perimeterCount; ++i) {
    const db::dbGardenMesh_s& mesh = setup->perimeterMeshes.get()[i];
    SetupMesh out;
    if (mesh.vertices != nullptr && mesh.indices != nullptr && mesh.numVertices > 0) {
      const auto* vertices = static_cast<const db::dbGardenPerimeterVertex_s*>(mesh.vertices.get());
      const std::vector<uint8_t> bytes = BytesOf(vertices, static_cast<size_t>(mesh.numVertices));
      out.colour = Upload(renderer, bytes, TrianglesKept(mesh, [](const db::dbGardenPerimeterVertex_s& v) { return 1.0f - v.texCoord1 <= 0.0f; }), "race perimeter mesh");
      out.shells = Upload(renderer, bytes, TrianglesKept(mesh, [](const db::dbGardenPerimeterVertex_s& v) { return v.texCoord1 == 0.0f; }), "race perimeter shells");
    }
    fresh.perimeter.push_back(out);
  }
  for (int32_t i = 0; setup->patchMeshes != nullptr && i < setup->patchCount; ++i) {
    const db::dbGardenMesh_s& mesh = setup->patchMeshes.get()[i];
    SetupPatch out;
    if (mesh.vertices != nullptr && mesh.indices != nullptr && mesh.numVertices > 0) {
      const auto* first = static_cast<const db::dbGardenLongGrassVertex_s*>(mesh.vertices.get());
      const size_t count = static_cast<size_t>(mesh.numVertices);
      std::vector<uint8_t> vertices;
      for (uint32_t copy = 0; copy < kLongGrassCopies; ++copy) {
        const std::vector<uint8_t> bytes = BytesOf(first, count);
        vertices.insert(vertices.end(), bytes.begin(), bytes.end());
      }
      // The quads (4 x (count / 4) indices) as two triangles each.
      std::vector<uint32_t> list;
      const uint32_t* indices = mesh.indices.get();
      for (int32_t q = 0; q + 4 <= mesh.numIndices; q += 4) {
        const uint32_t* quad = indices + q;
        if (std::max({quad[0], quad[1], quad[2], quad[3]}) < count * kLongGrassCopies) {
          list.insert(list.end(), {quad[0], quad[1], quad[2], quad[0], quad[2], quad[3]});
        }
      }
      out.mesh = Upload(renderer, std::move(vertices), list, "race long grass patch");
      out.vertices = mesh.numVertices;
    }
    fresh.patches.push_back(out);
  }
  return &fresh;
}

// The light the perimeter's draws share: PS c0 the camera, c1 the ambient, c2 the sun's direction, c3 its colour, VS
// c20 the sun's direction; VS c0 to c3 the main camera's view and projection, c8 to c11 the shadow map's uv transform
// the ground set; PS c254 and c255 the shadow's ambient share and depth row. The alpha test the shells left on.
RaceDraw SetupDraw(RaceKind kind, const Race* race, const Scene& scene) {
  RaceDraw draw;
  draw.kind = kind;
  draw.depth = race::RaceDepth::kTestWrite;
  race::RaceConstants& c = draw.constants;
  const light::lightMainWorkspace_s* const light = light::lightMainGetWorkspace();
  const cam::camMainWorkspace_s* const camera = cam::camMainGetWorkspace();
  ml::mlMtx44 transform;
  d3dx::D3DXMatrixMultiply(&transform, &camera->viewMtx, &camera->projMtx);
  StoreRows(&c.vs[0], transform);
  StoreAsIs(&c.vs[8], scene.shadowUv);
  Set4(c.ps[0], scene.camera.x, scene.camera.y, scene.camera.z, 0.0f);
  Set4(c.ps[1], light->ambientCol.x, light->ambientCol.y, light->ambientCol.z, light->ambientCol.w);
  Set4(c.ps[2], light->dirLightDir.x, light->dirLightDir.y, light->dirLightDir.z, 0.0f);
  Set4(c.ps[3], light->dirLightCol.x, light->dirLightCol.y, light->dirLightCol.z, light->dirLightCol.w);
  Set4(c.vs_c20, light->dirLightDir.x, light->dirLightDir.y, light->dirLightDir.z, 0.0f);
  Set4(c.ps_high[7], kShadowAmbient, 0.0f, 0.0f, 0.0f);
  const float* row = scene.shadowDepth.m[2];
  Set4(c.ps_high[8], row[0], row[1], row[2], row[3] - kShadowBias);
  c.flags[0] |= race::kFlagAlphaTest | ToneMapFlag(race);
  c.alpha_reference[0] = kAlphaReference;
  return draw;
}

// The background's perimeter meshes (VS 0x82BF23D4 / PS 0x82BF3F80) at the lap the hud shows, again at the neighbour
// lap when the hud's window reaches it (VS c12.x), with the ground's textures as the race left them bound.
void AddPerimeter(race::RaceWork& work, const Race* race, const Scene& scene, const SetupMeshes& meshes, const float window[2], bool neighbour) {
  RaceDraw base = SetupDraw(RaceKind::kPerimeter, race, scene);
  base.textures[0] = Ref(Track(race, kTexGround), render::kLinearWrap);
  base.textures[1] = Ref(Track(race, kTexGrass), render::kLinearWrap);
  base.textures[2] = Ref(Track(race, kTexGrass), render::kLinearWrap);
  base.textures[3] = Ref(Track(race, kTexNormal), render::kLinearWrap);
  base.textures[5] = Ref(Track(race, kTexParallax), render::kLinearWrap);
  base.textures[6] = Ref(Track(race, kTexOcclusion), render::kLinearWrap);
  base.textures[11] = Ref(Track(race, kTexLaneA), render::kLinearWrap);
  base.textures[kFetchShadow] = render::TargetRef(render::Target::kSunShadow0, render::kShadowMap);
  for (const SetupMesh& mesh : meshes.perimeter) {
    if (mesh.colour.index_count == 0) {
      continue;
    }
    RaceDraw draw = base;
    draw.mesh = mesh.colour;
    draw.constants.vs[12][0] = window[0];
    work.draws.push_back(draw);
    if (neighbour) {
      draw.constants.vs[12][0] = window[1];
      work.draws.push_back(draw);
    }
  }
}

// The long grass patches (VS 0x82BF2404 / PS 0x82BF3FC0), alpha tested, unblended. VS c6.x is what the ground's
// shells left there. The original skipped a patch outside the main camera's frustum (meIsBoxInMainCameraFrustum);
// every patch is drawn here, which draws the same picture.
void AddFins(race::RaceWork& work, const Race* race, const Scene& scene, const SetupMeshes& meshes) {
  RaceDraw base = SetupDraw(RaceKind::kFins, race, scene);
  Set4(base.constants.vs[6], static_cast<float>(race->tuning.rows) * static_cast<float>(kRowsPerCell), static_cast<float>(kGridRows - 1), 0.0f, 0.0f);
  base.textures[0] = Ref(Track(race, kTexFins), render::kLinearWrap);
  base.textures[1] = Ref(Track(race, kTexGrass), render::kLinearWrap);
  for (const SetupPatch& patch : meshes.patches) {
    if (patch.mesh.index_count == 0) {
      continue;
    }
    RaceDraw draw = base;
    draw.mesh = patch.mesh;
    const float n = static_cast<float>(patch.vertices);
    Set4(draw.constants.vs_c247, 0.0f, 1.0f / n, n, kLongGrassCopyEpsilon);
    work.draws.push_back(draw);
  }
}

// The perimeter meshes' grass shells (VS 0x82BF23F4 / PS 0x82BF4020 for layer 0, PS 0x82BF4000 above), layer by
// layer, each mesh at the hud's lap and its neighbour as the colour is, alpha blended and tested above 2 / 255.
void AddPerimeterShells(race::RaceWork& work, const Race* race, const Scene& scene, const SetupMeshes& meshes, const float window[2], bool neighbour) {
  for (int32_t layer = 0; layer < kPerimeterShellLayers; ++layer) {
    if (!render::quality::GrassLayerDrawn(layer)) {
      continue;
    }
    RaceDraw base = SetupDraw(layer == 0 ? RaceKind::kPerimeterShellBase : RaceKind::kPerimeterShell, race, scene);
    base.blend = race::RaceBlend::kAlpha;
    race::RaceConstants& c = base.constants;
    const light::lightMainWorkspace_s* const light = light::lightMainGetWorkspace();
    const float l = static_cast<float>(layer);
    Set4(c.vs[4], 0.0f, static_cast<float>(layer + 1) * kShellStep, l * l * kShellCurve, l * kShellShade);
    std::copy(std::begin(c.vs[4]), std::end(c.vs[4]), c.ps[0]);
    Set4(c.vs[5], light->dirLightDir.x, light->dirLightDir.y, light->dirLightDir.z, 0.0f);
    Set4(c.vs[6], 0.0f, kPerimeterShellSway, scene.camera.z, 0.0f);
    base.textures[0] = Ref(Track(race, kTexShellFur), render::kLinearWrap, static_cast<uint32_t>(layer));
    base.textures[1] = Ref(Track(race, kTexGrass), render::kLinearWrap);
    base.textures[4] = Ref(Track(race, kTexGround), render::kLinearWrap);
    for (const SetupMesh& mesh : meshes.perimeter) {
      if (mesh.shells.index_count == 0) {
        continue;
      }
      RaceDraw draw = base;
      draw.mesh = mesh.shells;
      draw.constants.vs[12][0] = window[0];
      work.draws.push_back(draw);
      if (neighbour) {
        draw.constants.vs[12][0] = window[1];
        work.draws.push_back(draw);
      }
    }
  }
}

// The water (VS 0x82BF2414 / PS 0x82BF3F10): one quad under the track's width and the window's length, its two bump
// maps scrolled by the scene's clock, alpha blended over the scene.
void AddWater(race::RaceWork& work, const Race* race) {
  RaceDraw draw;
  draw.kind = RaceKind::kWater;
  draw.blend = race::RaceBlend::kAlpha;
  draw.depth = race::RaceDepth::kTestWrite;
  race::RaceConstants& c = draw.constants;
  const light::lightMainWorkspace_s* const light = light::lightMainGetWorkspace();
  const int32_t back = race->windowBack;
  const int32_t span = race->windowFront - back;
  if (span == 0) {
    return;
  }
  const float time = race->base.scene != nullptr ? race->base.scene->timer.elapsedSecs : 0.0f;
  for (int i = 0; i < 4; ++i) {
    c.vs[8][i] = std::fmod(time * kWaterScroll[i], 1.0f);
  }
  const int32_t base = back / span * span;
  Set4(c.vs[9], static_cast<float>(base) * race->mapScale * 2.0f, 1.0f / (race->mapScale * static_cast<float>(span) * 2.0f), static_cast<float>(back) * race->mapScale * 2.0f, 0.0f);
  ml::mlMtx44 world;
  d3dx::D3DXMatrixTranslation(&world, 0.0f, 0.0f, static_cast<float>(back) * race->mapScale * 2.0f);
  const cam::camMainWorkspace_s* const camera = cam::camMainGetWorkspace();
  ml::mlMtx44 transform;
  d3dx::D3DXMatrixMultiply(&transform, &world, &camera->viewMtx);
  d3dx::D3DXMatrixMultiply(&transform, &transform, &camera->projMtx);
  StoreRows(&c.vs[0], transform);
  Set4(c.quad, static_cast<float>(race->tuning.rows) * race->scale * 2.0f, kWaterHeight, race->scale * static_cast<float>(span) * 2.0f, 0.0f);
  ml::mlVec position;
  cam::camMainGetPos(&position);
  Set4(c.ps_high[0], kWaterParams[0], kWaterParams[1], kWaterParams[2], kWaterParams[3]);
  Set4(c.ps_high[1], position.x, position.y, position.z, 0.0f);
  Set4(c.ps_high[2], light->dirLightCol.x, light->dirLightCol.y, light->dirLightCol.z, light->dirLightCol.w);
  Set4(c.ps_high[3], light->dirLightDir.x, light->dirLightDir.y, light->dirLightDir.z, 0.0f);
  draw.textures[0] = Ref(Track(race, kTexWaterBump0), render::kLinearWrap);
  draw.textures[1] = Ref(Track(race, kTexWaterBump1), render::kLinearWrap);
  work.draws.push_back(draw);
}

}  // namespace

// meSetupDirectXStuff(race): the ground grid and the surface's two textures. The grid is 57 rows of 7 x rows + 1
// vertices, x = column / 7 x scale x 2 and z = row / 7 x mapScale x 2 at y 0, its uv (column / (7 x rows), row / (7 x
// cellsPerLap)), drawn as quads (here two triangles each). The textures have 5 x 5 texels a cell of the surface grid
// (5 x rows wide, 5 x cellsPerLap high): the layout's alpha set where the cell is of kind 1, red kind 3 and green kind 2;
// the bank's alpha where the cell is of kind 0 (no track).
void meSetupDirectXStuff(Race* race) {
  render::Renderer* const renderer = render::renderDeviceRenderer();
  if (renderer == nullptr) {
    return;
  }
  const uint32_t rows = race->tuning.rows;
  const uint32_t cells = race->tuning.cellsPerLap;
  const uint32_t columns = kRowsPerCell * rows + 1;
  std::vector<race::GridVertex> vertices;
  vertices.reserve(size_t{kGridRows} * columns);
  for (uint32_t row = 0; row < kGridRows; ++row) {
    const float along = static_cast<float>(row) * (1.0f / 7.0f);
    for (uint32_t column = 0; column < columns; ++column) {
      race::GridVertex v{};
      v.position[0] = static_cast<float>(column) * (1.0f / 7.0f) * race->scale * 2.0f;
      v.position[1] = 0.0f;
      v.position[2] = race->mapScale * along * 2.0f;
      v.uv[0] = static_cast<float>(column) / static_cast<float>(kRowsPerCell * rows);
      v.uv[1] = static_cast<float>(row) / static_cast<float>(kRowsPerCell * cells);
      vertices.push_back(v);
    }
  }
  std::vector<uint32_t> indices;
  indices.reserve(size_t{kGridRows - 1} * (columns - 1) * 6);
  for (uint32_t row = 0; row + 1 < kGridRows; ++row) {
    for (uint32_t column = 0; column + 1 < columns; ++column) {
      const uint32_t a = columns * row + column;
      const uint32_t b = columns * (row + 1) + column;
      indices.insert(indices.end(), {a, b, b + 1, a, b + 1, a + 1});
    }
  }
  const auto bytes = [](const auto& list) {
    const auto* first = reinterpret_cast<const uint8_t*>(list.data());
    return std::vector<uint8_t>(first, first + list.size() * sizeof(list[0]));
  };
  race->groundVertices = renderer->buffers().Create(bytes(vertices), render::models::BufferUse::kVertex, "race ground grid");
  race->groundIndices = renderer->buffers().Create(bytes(indices), render::models::BufferUse::kIndex, "race ground grid indices");

  const uint32_t width = kTexelsPerCell * rows;
  const uint32_t height = kTexelsPerCell * cells;
  std::vector<uint8_t> layout(size_t{width} * height * 4);
  std::vector<uint8_t> bank(size_t{width} * height * 4);
  for (uint32_t y = 0; y < height; ++y) {
    for (uint32_t x = 0; x < width; ++x) {
      const uint32_t kind = race->surfaceGrid.get()[x / kTexelsPerCell].get()[y / kTexelsPerCell];
      uint8_t* const l = &layout[(size_t{y} * width + x) * 4];
      l[0] = kind == 3 ? 255 : 0;
      l[1] = kind == 2 ? 255 : 0;
      l[2] = 0;
      l[3] = kind == 1 ? 255 : 0;
      uint8_t* const b = &bank[(size_t{y} * width + x) * 4];
      b[3] = kind == 0 ? 255 : 0;
    }
  }
  race->layoutTexture = renderer->CreateRenderTexture({width, height, false});
  race->bankTexture = renderer->CreateRenderTexture({width, height, false});
  renderer->WriteRenderTexture(race->layoutTexture, std::move(layout));
  renderer->WriteRenderTexture(race->bankTexture, std::move(bank));
}
DETIP_NATIVE(sub_823B6BF8, meSetupDirectXStuff);

// Native: the race's garden setup meshes (MeshesOf) let go, when the race ends or its background's setup changed.
void competitionRace2ReleaseSetupMeshes(const Race* race) {
  const auto found = SetupCache().find(race);
  if (found == SetupCache().end()) {
    return;
  }
  const auto release = [](const race::RaceMesh& mesh) {
    if (mesh.vertices) {
      render::Release(mesh.vertices);
    }
    if (mesh.indices) {
      render::Release(mesh.indices);
    }
  };
  for (const SetupMesh& mesh : found->second.perimeter) {
    release(mesh.colour);
    release(mesh.shells);
  }
  for (const SetupPatch& patch : found->second.patches) {
    release(patch.mesh);
  }
  SetupCache().erase(found);
}

// entitySceneControlPinataCompetitionRace2_meInstDraw(race, passes): nothing while the camera keeps no cells. In the
// opaque pass the ground and its grass shells; in the pass after the opaque models the water. Then the podium's
// cutscene, and the scene's effects of stage 3 while the race shows its results (modes 6 and 7).
void entitySceneControlPinataCompetitionRace2_meInstDraw(Race* race, uint32_t passMask) {
  constexpr int32_t kModeResults = 6;
  constexpr int32_t kModeResultsDone = 7;
  constexpr uint32_t kEffectStageResults = 3;
  if (race->windowBack == race->windowFront) {
    return;
  }
  gpu::D3DDevice* const device = render::renderGetDevice();
  if (device != nullptr && race->groundVertices && race->groundIndices) {
    auto work = std::make_shared<race::RaceWork>();
    if ((passMask & kPassOpaque) != 0) {
      const Scene scene = SceneOf(race);
      AddGround(*work, race, scene);
      AddShells(*work, race, scene);
      if (const SetupMeshes* meshes = MeshesOf(race); meshes != nullptr) {
        float window[2] = {0.0f, 0.0f};
        const bool neighbour = competitionRace2GetHudWindow(race, window) != 0;
        AddPerimeter(*work, race, scene, *meshes, window, neighbour);
        AddFins(*work, race, scene, *meshes);
        AddPerimeterShells(*work, race, scene, *meshes, window, neighbour);
      }
    }
    if ((passMask & kPassAfterOpaque) != 0) {
      AddWater(*work, race);
    }
    if (!work->draws.empty()) {
      render::renderDeviceAddWork(device, std::move(work));
    }
  }
  if (race->cutscene) {
    cutscene::cutsceneInstDraw(race->cutscene, 0);
  }
  if ((passMask & kPassAfterOpaque) != 0 && (race->mode == kModeResults || race->mode == kModeResultsDone)) {
    scene::sceneEffectsDrawStage(app::appSceneGetEffectLists(race->base.scene), kEffectStageResults);
  }
}
DETIP_NATIVE(sub_823B1E70, entitySceneControlPinataCompetitionRace2_meInstDraw);

}  // namespace detip::native::entity::scenecontrol
