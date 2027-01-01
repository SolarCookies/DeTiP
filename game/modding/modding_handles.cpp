#include "game/modding/modding_handles.h"

#include "game/avatar/avatar_types.h"
#include "game/game/game.h"

namespace detip::native::modding {

namespace {

// A handle is a game id: its number, the box that made it, its session's index and how often it was saved, which tells an
// object out of a save from one made since with the same number. Then a bit that is set in each, so none is 0.
constexpr uint32_t kKeyShift = 16;
constexpr uint32_t kSessionShift = 24;
constexpr uint32_t kSavesShift = 32;
constexpr uint32_t kHandleShift = 40;

fabric::TypeDef& AvatarType() {
  static fabric::Namespace tip("tip");
  return tip.Type("Avatar");
}

}  // namespace

uint64_t HandleOf(const avatar::avatarInst_s* inst) {
  const obj::gameIdComplete_s& id = inst->objectInstance._id.complete;
  return uint64_t{1} << kHandleShift | uint64_t{id.unknown_03} << kSavesShift | uint64_t{id.save} << kSessionShift | uint64_t{id.key} << kKeyShift | id.id;
}

avatar::avatarInst_s* AvatarOfHandle(uint64_t handle) {
  if (handle >> kHandleShift != 1) {
    return nullptr;
  }
  const obj::gameIdComplete_s id{.id = static_cast<uint16_t>(handle), .key = static_cast<uint8_t>(handle >> kKeyShift), .unknown_03 = static_cast<uint8_t>(handle >> kSavesShift), .save = static_cast<uint8_t>(handle >> kSessionShift)};
  return game::gameIdFindOwner(&id, 0u, 1u);
}

fabric::Object ObjectOf(const avatar::avatarInst_s* inst) {
  return {.handle = HandleOf(inst), .type = &AvatarType()};
}

void DeclareHandles() {
  AvatarType().Alive([](uint64_t handle) { return AvatarOfHandle(handle) != nullptr; });
}

}  // namespace detip::native::modding
