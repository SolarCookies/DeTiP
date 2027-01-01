#include "game/modding/ui/stage/stage_view.h"

#include <algorithm>
#include <cmath>

#include "game/cam/cam.h"
#include "game/cam/cam_types.h"
#include "game/gl/gl_model.h"
#include "game/light/light_types.h"
#include "game/ml/ml_mtx_ida.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/render/render_device.h"
#include "game/scenegraph/scenegraph.h"
#include "game/scenegraph/scenegraph_types.h"
#include "ml/ml_d3dx.h"

namespace detip::native::light {

// The light workspace. (As in light.h, whose forward declarations clash beside this file's headers.)
lightMainWorkspace_s* lightMainGetWorkspace();

}  // namespace detip::native::light

namespace detip::native::modding::ui {

namespace {

// What lights a pinata in the journal (ui_xui_class_pinata_avatarviewer_ida.cpp): the ambient and the directional colour.
constexpr float kAmbient = 0.5f;
constexpr float kDirectional = 0.4f;
constexpr float kWideFovScale = 1.25f;
constexpr int32_t kFurLayerJump = 16;  // the journal's

ml::mlVec4 Grey(float value) { return {value, value, value, 1.0f}; }

ml::mlMtx44 Projection(float degrees, float aspect, const fabric::ui::StageCamera& camera) {
  ml::mlMtx44 columns, rows;
  ml::mlMtxPerspective(&columns, degrees, aspect, camera.near_plane, camera.far_plane);
  d3dx::D3DXMatrixTranspose(&rows, &columns);
  return rows;
}

// The world seen from the camera, which looks along its own negative z.
ml::mlMtx44 ViewOf(const fabric::ui::StageCamera& camera) {
  const fabric::ui::Vec3 axes[3] = {camera.right, camera.up, camera.back};
  ml::mlMtx44 view{};
  for (int i = 0; i < 3; ++i) {
    view.m[0][i] = axes[i].x;
    view.m[1][i] = axes[i].y;
    view.m[2][i] = axes[i].z;
    view.m[3][i] = -fabric::ui::Dot(axes[i], camera.eye);
  }
  view.m[3][3] = 1.0f;
  return view;
}

}  // namespace

ml::mlVec ToGame(const fabric::ui::Vec3& place) { return {place.x, place.y, place.z}; }
fabric::ui::Vec3 FromGame(const ml::mlVec& place) { return {place.x, place.y, place.z}; }

fabric::ui::Vec3 Moved(const ml::mlMtx44& by, const fabric::ui::Vec3& place) {
  const auto along = [&](int axis) { return place.x * by.m[0][axis] + place.y * by.m[1][axis] + place.z * by.m[2][axis] + by.m[3][axis]; };
  return {along(0), along(1), along(2)};
}

fabric::ui::Vec3 PlaceOf(const ml::mlMtx44& matrix) { return {matrix.m[3][0], matrix.m[3][1], matrix.m[3][2]}; }

float LengthOf(const ml::mlMtx44& matrix, int axis) { return std::hypot(matrix.m[axis][0], matrix.m[axis][1], matrix.m[axis][2]); }

std::array<fabric::ui::Vec3, 3> AxesOf(const ml::mlMtx44& matrix) {
  std::array<fabric::ui::Vec3, 3> axes;
  for (int axis = 0; axis < 3; ++axis) {
    const float length = LengthOf(matrix, axis);
    axes[static_cast<size_t>(axis)] = fabric::ui::Vec3{matrix.m[axis][0], matrix.m[axis][1], matrix.m[axis][2]} * (length > 0.0f ? 1.0f / length : 1.0f);
  }
  return axes;
}

StageView::StageView(const fabric::ui::StageLook& look_in, uint32_t width_in, uint32_t height_in) : look(look_in), camera(look_in), width(width_in), height(height_in), aspect(static_cast<float>(width_in) / static_cast<float>(std::max(height_in, 1u))) {
  view = ViewOf(camera);
  projection = Projection(fabric::ui::StageCamera::kFieldOfView, aspect, camera);
  wide_projection = Projection(fabric::ui::StageCamera::kFieldOfView * kWideFovScale, aspect, camera);
  light_direction = ToGame(fabric::ui::DirectionOf(look.light_yaw, look.light_pitch) * -1.0f);
  light_colour = Grey(kDirectional * look.light);
  ambient = Grey(kAmbient);
}

StageView StageView::From(const fabric::ui::Vec3& place, float scale) const {
  fabric::ui::StageLook from = look;
  from.target = (look.target - place) * (1.0f / scale);
  from.distance = look.distance / scale;
  return StageView(from, width, height);
}

render::View StageView::Pass() const {
  render::View pass;
  pass.view = view;
  pass.projection = projection;
  pass.position = ToGame(camera.eye);
  pass.viewport = {0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height)};
  return pass;
}

struct BorrowedGame::Kept {
  uint32_t seed = *ml::mlRndGetGlobalPtr();
  gpu::D3DDevice* device = gl::glModelGetTargetDevice();
  scenegraph::scenegraphDrawStaticWorkspace_s draw = *scenegraph::scenegraphDrawGetWorkspace();
  cam::camMainWorkspace_s camera = *cam::camMainGetWorkspace();
  light::lightMainWorkspace_s light = *light::lightMainGetWorkspace();
  cam::camVirt_s viewed{};  // the stage's camera while it is lent
};

BorrowedGame::BorrowedGame(const StageView* view) : kept_(std::make_unique<Kept>()) {
  gl::glModelSetTargetDevice(render::renderGetDevice());
  scenegraph::scenegraphDrawStaticWorkspace_s& draw = *scenegraph::scenegraphDrawGetWorkspace();
  draw.drawMode = 0;
  draw.cullMode = 0;
  draw.isFurEnabled = 1;
  draw.furLayerJump = kFurLayerJump;
  if (view == nullptr) {
    return;
  }
  kept_->viewed.pos = ToGame(view->camera.eye);
  kept_->viewed.nearDist = view->camera.near_plane;
  kept_->viewed.farDist = view->camera.far_plane;
  cam::camMainWorkspace_s& camera = *cam::camMainGetWorkspace();
  camera.viewMtx = view->view;
  camera.projMtx = view->projection;
  camera.dirVec = ToGame(view->camera.back * -1.0f);
  camera.virtCam = &kept_->viewed;
  camera.fovY = fabric::ui::StageCamera::kFieldOfView;
  camera.viewport = camera.outputViewport = {0, 0, static_cast<int32_t>(view->width), static_cast<int32_t>(view->height)};
  // Planes nothing is ever outside of: the picture's edge cuts what it does not show.
  for (ml::mlVec4& plane : camera.clipFrustum.planes) {
    plane = {0.0f, 0.0f, 0.0f, 1.0f};
  }
  camera.isOrthoCamera = 0;
  camera.viewIsDirty = camera.projIsDirty = camera.D3DViewportIsDirty = camera.outputViewportIsDirty = 0;
  light::lightMainWorkspace_s& light = *light::lightMainGetWorkspace();
  light.ambientCol = light.modelAmbientCol = view->ambient;
  light.dirLightDir = view->light_direction;
  light.dirLightCol = view->light_colour;
}

BorrowedGame::~BorrowedGame() {
  *light::lightMainGetWorkspace() = kept_->light;
  *cam::camMainGetWorkspace() = kept_->camera;
  *scenegraph::scenegraphDrawGetWorkspace() = kept_->draw;
  gl::glModelSetTargetDevice(kept_->device);
  *ml::mlRndGetGlobalPtr() = kept_->seed;
}

}  // namespace detip::native::modding::ui
