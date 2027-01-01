// TiP/Physics: how an item of the game's falls. The game's own items fall while they are in the mode for it, off a tree or
// thrown, and lie still in every other; one with this component falls by the component's values then, and in the other modes
// too as long as it moves: made in the air, or pushed where it lay.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <map>
#include <stdexcept>

#include "game/avatar/avatar.h"
#include "game/avatar/avatar_pos_ida.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_fruit/entity_avatar_pinata_fruit_types.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"
#include "game/modding/avatars/avatars.h"
#include "game/modding/avatars/component_values.h"
#include "game/modding/avatars/game_objects.h"
#include "game/modding/avatars/item_fall.h"
#include "game/support/support_pinata_avatar.h"

namespace detip::native::modding::avatars {

namespace {

using avatar::avatarInst_s;
using fabric::content::ComponentContext;

// The kinds of thing the game steps the fall of: buds, flower heads, fruit, produce, seeds, sweets and vegetables.
constexpr std::array<uint32_t, 7> kFallingClasses = {7, 16, 17, 25, 28, 35, 36};
constexpr uint32_t kClassFruit = 17;

constexpr uint32_t kFallLanded = 2;
// Below this speed, in units a second, an item that has landed lies still.
constexpr float kSettleSpeed = 3.0f;

struct Item {
  Fall fall;
  std::array<float, 3> push{};
  bool moving = true;
};

// By the object's handle (game_objects.h).
std::map<uint64_t, Item>& Items() {
  static auto* const items = new std::map<uint64_t, Item>();
  return *items;
}

ml::mlVec& VelocityOf(avatarInst_s& object) {
  return entity::avatar_support::PinataAvatarOf(&object)->velocity;
}

void Push(avatarInst_s& object, const std::array<float, 3>& push) {
  VelocityOf(object) = {push[0], push[1], push[2]};
}

// Still on what it grows on, or carried: its place is another's to say.
bool IsHeld(const avatarInst_s& object) {
  if (object._attach != nullptr) {
    return true;
  }
  if (object._pinata.tagClass != kClassFruit) {
    return false;
  }
  const int32_t mode = entity::FruitOf(const_cast<avatarInst_s*>(&object))->mode;
  return mode == entity::kFruitModeGrow || mode == entity::kFruitModePause || mode == entity::kFruitModeRipe;
}

void Read(const ComponentContext& context, Item& item) {
  item.fall.gravity = FloatOf(context.properties, "gravity");
  item.fall.bounce = FloatOf(context.properties, "bounce");
  item.fall.friction = std::max(FloatOf(context.properties, "friction"), 0.0f);
  item.fall.rolls = ValueOf<bool>(context.properties, "rolls");
}

std::array<float, 3> PushOf(const ComponentContext& context) {
  return {FloatOf(context.properties, "push_x"), FloatOf(context.properties, "push_y"), FloatOf(context.properties, "push_z")};
}

}  // namespace

Fall* FallStepped(const avatarInst_s* object) {
  if (Items().empty()) {
    return nullptr;
  }
  const auto found = Items().find(HandleOf(*object));
  if (found == Items().end()) {
    return nullptr;
  }
  found->second.fall.stepped = object->_lifetime.ticks;
  found->second.moving = true;
  return &found->second.fall;
}

void FallAgain(uint64_t handle) {
  if (const auto found = Items().find(handle); found != Items().end()) {
    found->second.moving = true;
  }
}

void AttachPhysics(ComponentContext& context) {
  avatarInst_s* const object = ObjectOfHandle(context.object.handle);
  if (object == nullptr || std::ranges::find(kFallingClasses, object->_pinata.tagClass) == kFallingClasses.end()) {
    throw std::runtime_error("its avatar is nothing the game has fall: use an item that is a bud, flower head, fruit, produce, seed, sweet or vegetable");
  }
  Item& item = Items()[context.object.handle];
  item = {.push = PushOf(context)};
  Read(context, item);
  if (item.push != std::array<float, 3>{}) {
    Push(*object, item.push);
  }
  // The game puts an item on the ground as it enters; one made above it falls from where it was made.
  ml::mlVec position;
  avatar::avatarPosGet(object, &position);
  if (const float made_at = static_cast<float>(context.world.position[1]); made_at > position.y && !IsHeld(*object)) {
    position.y = made_at;
    avatar::avatarPosSet(object, &position);
  }
}

// A step of the fall for the ticks the game itself didn't step it in.
void TickPhysics(ComponentContext& context) {
  const auto found = Items().find(context.object.handle);
  avatarInst_s* const object = ObjectOfHandle(context.object.handle);
  if (found == Items().end() || object == nullptr || !found->second.moving) {
    return;
  }
  // The game steps a tick's fall before or after it counts the tick.
  Fall& fall = found->second.fall;
  if (fall.stepped >= object->_lifetime.ticks - 1 || context.seconds <= 0.0 || IsHeld(*object)) {
    return;
  }
  // Its values come from the component, as for the game's own call (FallStepped).
  const uint32_t result = support::supportPinataAvatarTickFall(object, static_cast<float>(context.seconds), 0.0f, 0, nullptr, nullptr, nullptr, 0.0f, 0.0f, nullptr, 1, 1, 0);
  fall.stepped = kNotStepped;
  const ml::mlVec& velocity = VelocityOf(*object);
  if (result == kFallLanded && std::hypot(velocity.x, velocity.y, velocity.z) < kSettleSpeed) {
    Push(*object, {});
    found->second.moving = false;
  }
}

// It moves again, so another gravity shows; a push that is another than before is given at once.
void ApplyPhysics(ComponentContext& context) {
  const auto found = Items().find(context.object.handle);
  if (found == Items().end()) {
    return;
  }
  Item& item = found->second;
  Read(context, item);
  const std::array<float, 3> push = PushOf(context);
  if (avatarInst_s* const object = ObjectOfHandle(context.object.handle); object != nullptr && push != item.push) {
    Push(*object, push);
  }
  item.push = push;
  item.moving = true;
}

void DetachPhysics(ComponentContext& context) {
  Items().erase(context.object.handle);
}

}  // namespace detip::native::modding::avatars
