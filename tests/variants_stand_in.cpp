// What the game does for a palette's graph, for variants_check, which has no game: one pinata, known by a number, in a scene
// that shows nothing else. There is no renderer, so a changed look is kept and never made.

#include "tests/variants_stand_in.h"

#include "game/app/app_access.h"
#include "game/app/app_scene.h"
#include "game/avatar/avatar.h"
#include "game/modding/modding_handles.h"
#include "game/modding/variants/variant_look_maker.h"
#include "game/modding/variants/variant_looks.h"
#include "game/modding/variants/variant_standins.h"
#include "game/modding/variants/variant_wearers.h"
#include "game/render/render_device.h"

namespace {

constexpr uint64_t kPinata = 1;

// Only its address is used.
alignas(detip::native::avatar::avatarInst_s) std::byte gPinata[sizeof(detip::native::avatar::avatarInst_s)];

detip::native::avatar::avatarInst_s* Pinata() {
  return reinterpret_cast<detip::native::avatar::avatarInst_s*>(gPinata);
}

const detip::native::modding::variants::Requirement* gWorn = nullptr;

detip::native::fabric::TypeDef& AvatarType() {
  static detip::native::fabric::Namespace tip("tip");
  return tip.Type("Avatar");
}

}  // namespace

namespace detip::native::app {

appScene_s* appSceneGetActiveScene() {
  return nullptr;
}

ds::dsLinkedListNode_s* appSceneGetFirstAvatarNode(const appScene_s*) {
  return nullptr;
}

}  // namespace detip::native::app

namespace detip::native::avatar {

avatarInst_s* avatarInstFromListNode(ds::dsLinkedListNode_s*) {
  return nullptr;
}

}  // namespace detip::native::avatar

namespace detip::native::render {

Renderer* renderDeviceRenderer() {
  return nullptr;
}

}  // namespace detip::native::render

namespace detip::native::modding {

uint64_t HandleOf(const avatar::avatarInst_s*) {
  return kPinata;
}

avatar::avatarInst_s* AvatarOfHandle(uint64_t handle) {
  return handle == kPinata ? Pinata() : nullptr;
}

fabric::Object ObjectOf(const avatar::avatarInst_s* inst) {
  return {.handle = HandleOf(inst), .type = &AvatarType()};
}

void DeclareHandles() {
  AvatarType().Alive([](uint64_t handle) { return handle == kPinata; });
}

}  // namespace detip::native::modding

namespace detip::native::modding::variants {

void StandInWears(const Requirement* requirement) {
  gWorn = requirement;
}

fabric::Object StandInPinata() {
  return ObjectOf(Pinata());
}

const Requirement* VariantWornBy(const avatar::avatarInst_s*) {
  return gWorn;
}

std::vector<avatar::avatarInst_s*> VariantWearers() {
  return gWorn != nullptr ? std::vector<avatar::avatarInst_s*>{Pinata()} : std::vector<avatar::avatarInst_s*>();
}

const Requirement* RequirementShownBy(const avatar::avatarInst_s*) {
  return gWorn;
}

std::shared_ptr<const MadeLook> LookOf(const Requirement&) {
  return nullptr;
}

std::optional<StandIn> StandInOf(const avatar::avatarInst_s*) {
  return std::nullopt;
}

struct ChangingLook::Pictures {};

ChangingLook::ChangingLook(render::Renderer&, std::shared_ptr<const MadeLook> of, const std::string&) : of_(std::move(of)) {}

std::shared_ptr<const render::models::PatternLook> ChangingLook::In(const std::map<uint8_t, uint32_t>&, std::optional<float>, std::optional<float>) {
  return nullptr;
}

void ChangingLook::RefreshPictures() {}

}  // namespace detip::native::modding::variants
