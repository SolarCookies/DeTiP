#include "fabric/ui/viewport.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <optional>
#include <utility>

#include "fabric/ui/look.h"
#include "fabric/ui/widgets.h"

namespace detip::native::fabric::ui {
namespace {

constexpr float kPi = std::numbers::pi_v<float>;
constexpr float kTurnPerPixel = 0.008f;
constexpr float kSteepest = kPi * 0.495f;    // short of straight up and down, where the camera would flip
constexpr float kZoomPerNotch = 0.88f;
constexpr float kNearest = 0.05f;
constexpr float kFurthest = 500.0f;
// An effect has no box: what it is looked at as.
constexpr Vec3 kEffectLow{-1.5f, -0.5f, -1.5f};
constexpr Vec3 kEffectHigh{1.5f, 2.5f, 1.5f};

constexpr ImU32 kBackground = IM_COL32(38, 40, 44, 255);
constexpr ImU32 kBoneColour = IM_COL32(120, 200, 255, 230);
constexpr ImU32 kVolumeColour = IM_COL32(255, 190, 90, 200);
constexpr ImU32 kNameColour = IM_COL32(235, 235, 235, 230);
constexpr ImU32 kShadowColour = IM_COL32(0, 0, 0, 200);
constexpr std::array<ImU32, 3> kAxisColours = {IM_COL32(240, 90, 80, 255), IM_COL32(120, 220, 90, 255), IM_COL32(90, 140, 255, 255)};
constexpr ImU32 kPickedColour = IM_COL32(255, 210, 60, 255);
constexpr float kAxisLength = 0.03f;  // of the distance to the camera
constexpr float kPickedAxisLength = 0.07f;
constexpr float kPickedDot = 5.0f;
constexpr float kLightDot = 4.0f;
constexpr int kCircleSteps = 24;

ImU32 ColourOf(const Vec3& colour, float alpha) { return ImGui::ColorConvertFloat4ToU32(ImVec4(colour.x, colour.y, colour.z, alpha)); }

}  // namespace

// Lines and words over a picture, by their places in the stage.
class Overlay {
 public:
  Overlay(ImDrawList& draw, const StageCamera& camera, ImVec2 at, ImVec2 size) : draw_(draw), camera_(camera), at_(at), size_(size) {}

  std::optional<ImVec2> At(const Vec3& place) const {
    ImVec2 on;
    if (!camera_.Project(place, size_, &on)) return std::nullopt;
    return ImVec2(at_.x + on.x, at_.y + on.y);
  }

  void Line(const Vec3& from, const Vec3& to, ImU32 colour, float thickness = 1.0f) const {
    const std::optional<ImVec2> a = At(from), b = At(to);
    if (a && b) draw_.AddLine(*a, *b, colour, thickness);
  }

  void Dot(const Vec3& place, ImU32 colour, float radius) const {
    if (const std::optional<ImVec2> on = At(place)) draw_.AddCircleFilled(*on, radius, colour);
  }

  void Name(const Vec3& place, const std::string& name) const {
    const std::optional<ImVec2> on = At(place);
    if (!on || name.empty()) return;
    draw_.AddText(ImVec2(on->x + 7.0f, on->y - 6.0f), kShadowColour, name.c_str());
    draw_.AddText(ImVec2(on->x + 6.0f, on->y - 7.0f), kNameColour, name.c_str());
  }

  // A circle around `centre` in the plane of two directions.
  void Circle(const Vec3& centre, const Vec3& a, const Vec3& b, float radius, ImU32 colour) const {
    Vec3 last = centre + a * radius;
    for (int step = 1; step <= kCircleSteps; ++step) {
      const float angle = 2.0f * kPi * static_cast<float>(step) / kCircleSteps;
      const Vec3 next = centre + a * (std::cos(angle) * radius) + b * (std::sin(angle) * radius);
      Line(last, next, colour);
      last = next;
    }
  }

 private:
  ImDrawList& draw_;
  const StageCamera& camera_;
  ImVec2 at_, size_;
};

namespace {

// The axes of something as they are, as long on the picture wherever it is.
void DrawAxes(const Overlay& over, const StageCamera& camera, const Vec3& place, const std::array<Vec3, 3>& axes, float length = kAxisLength) {
  const float reach = LengthOf(place - camera.eye) * length;
  for (size_t axis = 0; axis < axes.size(); ++axis) over.Line(place, place + axes[axis] * reach, kAxisColours[axis], 2.0f);
}

void DrawVolume(const Overlay& over, const StageCamera& camera, const StageVolume& volume) {
  const Vec3 along = volume.to - volume.from;
  const float length = LengthOf(along);
  if (length <= 0.0f) {
    over.Circle(volume.from, camera.right, camera.up, volume.radius, kVolumeColour);
    over.Circle(volume.from, {1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f}, volume.radius, kVolumeColour);
    return;
  }
  const Vec3 axis = along * (1.0f / length);
  const Vec3 other = std::abs(axis.y) < 0.9f ? Vec3{0.0f, 1.0f, 0.0f} : Vec3{1.0f, 0.0f, 0.0f};
  Vec3 a = Cross(axis, other);
  a = a * (1.0f / LengthOf(a));
  const Vec3 b = Cross(axis, a);
  over.Circle(volume.from, a, b, volume.radius, kVolumeColour);
  over.Circle(volume.to, a, b, volume.radius, kVolumeColour);
  for (const Vec3& side : {a, b, a * -1.0f, b * -1.0f}) over.Line(volume.from + side * volume.radius, volume.to + side * volume.radius, kVolumeColour);
}

// The tools go on in a second row where the window is too narrow for one.
void SameLineIfRoom(float width) {
  ImGui::SameLine();
  if (ImGui::GetContentRegionAvail().x < width) ImGui::NewLine();
}

void ToolCheckbox(const char* label, bool& on) {
  SameLineIfRoom(ImGui::GetFrameHeight() + ImGui::GetStyle().ItemInnerSpacing.x + ImGui::CalcTextSize(label).x);
  ImGui::Checkbox(label, &on);
}

void Turn(float& yaw, float& pitch, ImVec2 moved) {
  yaw = std::remainder(yaw - moved.x * kTurnPerPixel, 2.0f * kPi);
  pitch = std::clamp(pitch + moved.y * kTurnPerPixel, -kSteepest, kSteepest);
}

}  // namespace

bool Viewport::Open(const Program& program) {
  if (!stage_ && program.make_stage) stage_ = program.make_stage();
  return stage_ != nullptr;
}

void Viewport::LookAtAll() {
  const StageModel& model = stage_->model();
  if (model.low == model.high) {
    LookAt(look_, kEffectLow, kEffectHigh, aspect_);
  } else {
    LookAt(look_, model.low, model.high, aspect_);
  }
}

void Viewport::DrawTools() {
  if (!stage_) return;
  const bool is_model = !stage_->model().parts.empty();
  if (ImGui::Button("Look at it all")) LookAtAll();
  ImGui::SetItemTooltip("F over the picture. Drag to turn, the wheel to come nearer, the middle button or Shift to move, the right button to turn the light");
  ToolCheckbox("Floor", look_.floor);
  if (is_model) {
    ToolCheckbox("Bones", marks_.bones);
    if (stage_->clip().name.empty()) ImGui::SetItemTooltip("The bones come with an animation: play one to see them");
    ToolCheckbox("Locators", marks_.locators);
    ToolCheckbox("Volumes", marks_.volumes);
    ToolCheckbox("Names", marks_.names);
  }
  if (std::ranges::contains(stage_->pieces(), StagePiece::Kind::kLight, &StagePiece::kind)) {
    ToolCheckbox("Lights", marks_.lights);
    ImGui::SetItemTooltip("Where the lights on it are and how far they reach. They light nothing in this picture");
  }
  const float slider = ImGui::GetFontSize() * 6.0f;
  SameLineIfRoom(slider + ImGui::GetStyle().ItemInnerSpacing.x + ImGui::CalcTextSize("Light").x);
  ImGui::SetNextItemWidth(slider);
  ImGui::SliderFloat("Light", &look_.light, 0.0f, 3.0f, "%.1f x");
}

void Viewport::Handle(ImVec2 size) {
  const ImGuiIO& io = ImGui::GetIO();
  if (ImGui::IsItemHovered()) {
    if (io.MouseWheel != 0.0f) look_.distance = std::clamp(look_.distance * std::pow(kZoomPerNotch, io.MouseWheel), kNearest, kFurthest);
    if (ImGui::IsKeyPressed(ImGuiKey_F, false) && !io.WantTextInput) LookAtAll();
  }
  // The way the mouse came to where it was pressed is no part of the drag.
  if (!ImGui::IsItemActive() || ImGui::IsItemActivated()) return;
  const bool moves = ImGui::IsMouseDown(ImGuiMouseButton_Middle) || (ImGui::IsMouseDown(ImGuiMouseButton_Left) && io.KeyShift);
  if (moves) {
    const StageCamera camera(look_);
    const float step = camera.StepAtTarget(size.y);
    look_.target = look_.target - camera.right * (io.MouseDelta.x * step) + camera.up * (io.MouseDelta.y * step);
  } else if (ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
    Turn(look_.yaw, look_.pitch, io.MouseDelta);
  } else if (ImGui::IsMouseDown(ImGuiMouseButton_Right)) {
    Turn(look_.light_yaw, look_.light_pitch, ImVec2(-io.MouseDelta.x, -io.MouseDelta.y));
  }
}

void Viewport::Draw(ImVec2 size) {
  const ImVec2 room = ImGui::GetContentRegionAvail();
  size = ImVec2(std::floor(size.x > 0.0f ? size.x : room.x), std::floor(size.y > 0.0f ? size.y : room.y));
  if (size.x < 16.0f || size.y < 16.0f) return;
  aspect_ = size.x / size.y;
  const ImVec2 at = ImGui::GetCursorScreenPos();
  ImGui::InvisibleButton("##viewport", size, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonMiddle | ImGuiButtonFlags_MouseButtonRight);
  // The wheel is the camera's over the picture, not the window's.
  ImGui::SetItemKeyOwner(ImGuiKey_MouseWheelY);
  ImDrawList& draw = *ImGui::GetWindowDrawList();
  const ImVec2 end(at.x + size.x, at.y + size.y);
  draw.AddRectFilled(at, end, kBackground);
  if (!stage_) {
    draw.AddText(ImVec2(at.x + 8.0f, at.y + 8.0f), kNameColour, "There is no renderer to draw this with.");
    return;
  }
  const Stage::State state = stage_->state();
  if (state == Stage::State::kReady && seen_ != state) LookAtAll();
  seen_ = state;
  Handle(size);
  if (!ImGui::IsItemVisible()) return;
  draw.PushClipRect(at, end, true);
  // Asked for even while it is read: that is what goes on reading it.
  const StagePicture picture = stage_->Draw(ImGui::GetIO().DeltaTime, size, look_);
  if (picture.texture != ImTextureID_Invalid) {
    draw.AddImage(picture.texture, at, end, ImVec2(0.0f, 0.0f), picture.used);
    DrawMarks(draw, at, size);
  }
  if (state == Stage::State::kReading) draw.AddText(ImVec2(at.x + 8.0f, at.y + 8.0f), kNameColour, "Reading it...");
  if (state == Stage::State::kFailed) draw.AddText(ImVec2(at.x + 8.0f, at.y + 8.0f), ImGui::GetColorU32(look::kError), stage_->why().c_str());
  draw.PopClipRect();
}

void Viewport::DrawMarks(ImDrawList& draw, ImVec2 at, ImVec2 size) const {
  const StageCamera camera(look_);
  const Overlay over(draw, camera, at, size);
  if (marks_.volumes) {
    for (const StageVolume& volume : stage_->Volumes()) {
      DrawVolume(over, camera, volume);
      if (marks_.names) over.Name(volume.from, volume.name);
    }
  }
  if (marks_.bones) {
    const std::vector<StageBone> bones = stage_->Bones();
    for (const StageBone& bone : bones) {
      if (bone.parent >= 0) over.Line(bones[static_cast<size_t>(bone.parent)].place, bone.place, kBoneColour, 1.5f);
    }
    for (const StageBone& bone : bones) {
      over.Dot(bone.place, kBoneColour, 2.5f);
      if (marks_.names) over.Name(bone.place, bone.name);
    }
  }
  if (marks_.locators) {
    for (const StageLocator& locator : stage_->Locators()) {
      DrawAxes(over, camera, locator.place, locator.axes);
      if (marks_.names) over.Name(locator.place, locator.name);
    }
  }
  if (!picked_.bone.empty()) {
    for (const StageBone& bone : stage_->Bones()) {
      if (bone.name != picked_.bone) continue;
      over.Dot(bone.place, kPickedColour, kPickedDot);
      over.Name(bone.place, bone.name);
    }
  }
  if (picked_.locator >= 0) {
    const std::vector<StageLocator> locators = stage_->Locators();
    if (const size_t which = static_cast<size_t>(picked_.locator); which < locators.size()) {
      over.Dot(locators[which].place, kPickedColour, kPickedDot);
      DrawAxes(over, camera, locators[which].place, locators[which].axes, kPickedAxisLength);
      over.Name(locators[which].place, locators[which].name);
    }
  }
  DrawPieces(over, camera);
}

void Viewport::DrawPieces(const Overlay& over, const StageCamera& camera) const {
  const std::vector<StagePiece>& pieces = stage_->pieces();
  if (pieces.empty()) return;
  const std::vector<StagePlace> places = stage_->Places();
  for (size_t i = 0; i < std::min(pieces.size(), places.size()); ++i) {
    const Vec3& place = places[i].place;
    const bool picked = picked_.piece == static_cast<int>(i);
    if (pieces[i].kind == StagePiece::Kind::kLight && (marks_.lights || picked)) {
      over.Dot(place, ColourOf(pieces[i].colour, 1.0f), kLightDot);
      over.Circle(place, camera.right, camera.up, pieces[i].range, ColourOf(pieces[i].colour, 0.6f));
    }
    if (!picked) continue;
    DrawAxes(over, camera, place, places[i].axes, kPickedAxisLength);
    over.Name(place, pieces[i].name);
  }
}

}  // namespace detip::native::fabric::ui
