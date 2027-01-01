#include "game/modding/avatars/mod_avatar.h"

#include <cstdio>
#include <cstring>
#include <map>
#include <memory>
#include <numbers>
#include <stdexcept>
#include <utility>
#include <vector>

#include "fabric/content/content.h"
#include "game/app/app_scene_types.h"
#include "game/avatar/avatar.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"
#include "game/modding/modding_world.h"
#include "game/obj/obj.h"
#include "game/scene/scene_obj.h"
#include "game/scene/scene_obj_types.h"
#include "game/scene/scene_types.h"

namespace detip::native::modding::avatars {

namespace {

namespace support = entity::avatar_support;

using avatar::avatarInst_s;
using fabric::content::Transform;

constexpr const char* kClassName = "modAvatar";
constexpr const char* kClassIdFormat = "objDefId_%s";

// The shadow the levels' own props have.
constexpr int32_t kShadowOfProps = 2;

// Where the game has an avatar: what of it can be moved.
struct Placement {
  ml::mlVec position;
  ml::mlRot_s rotation;
  ml::mlVec scale;

  bool operator==(const Placement& other) const { return std::memcmp(this, &other, sizeof(*this)) == 0; }
};

// The class's own part of an instance, after the avatar's.
struct ModAvatarInst {
  uint32_t id;                 // ObjectRequest::id
  uint32_t part;               // 1 for a component's object
  Placement placed;            // where the fabric was last told an avatar is, or where a component's object hangs
  Ptr<app::appScene_s> scene;  // the scene it was made for, which it's in only once it has entered it
  PartWork* work;              // its own, for a component's that has any
};

// The class's own part of the params it's made from.
struct ModAvatarParams {
  uint32_t id;
  uint32_t part;
  ml::mlVec scale;
};

struct ModAvatarTag {};

ModAvatarInst* PartOf(avatarInst_s* object) {
  return support::AvatarPartOf<ModAvatarInst>(object);
}

// The objects there, by the fabric's id. One on its way out is out of it already.
std::map<uint32_t, avatarInst_s*>& Objects() {
  static auto* const objects = new std::map<uint32_t, avatarInst_s*>();
  return *objects;
}

void Forget(avatarInst_s* object) {
  const auto found = Objects().find(PartOf(object)->id);
  if (found != Objects().end() && found->second == object) {
    Objects().erase(found);
  }
}

ml::mlVec VecOf(const std::array<double, 3>& values) {
  return {static_cast<float>(values[0]), static_cast<float>(values[1]), static_cast<float>(values[2])};
}

Placement PlacementOf(const Transform& at) {
  constexpr double kRadians = std::numbers::pi / 180.0;
  const auto turned = [](double degrees) { return static_cast<float>(degrees * kRadians); };
  return {.position = VecOf(at.position), .rotation = {turned(at.rotation[0]), turned(at.rotation[1]), turned(at.rotation[2])}, .scale = VecOf(at.scale)};
}

Placement PlacementOf(const avatarInst_s& object) {
  return {.position = object.position, .rotation = object.rotation, .scale = object.scale};
}

Transform TransformOf(const Placement& placed) {
  constexpr double kDegrees = 180.0 / std::numbers::pi;
  return {
      .position = {placed.position.x, placed.position.y, placed.position.z},
      .rotation = {placed.rotation.p * kDegrees, placed.rotation.y * kDegrees, placed.rotation.r * kDegrees},
      .scale = {placed.scale.x, placed.scale.y, placed.scale.z},
  };
}

// The object put at a placement: in the world, or in the space of what it hangs on.
void Put(avatarInst_s* object, const Placement& to) {
  avatar::avatarPosSetLocal(object, &to.position);
  avatar::avatarRotSetPYR(object, &to.rotation);
  avatar::avatarScaleSetVec(object, &to.scale);
  avatar::avatarMtxBuild(object);
  PartOf(object)->placed = PlacementOf(*object);
}

void ClassGetSize(obj::objSizeInfo_s* sizes) {
  sizes->instance = support::AvatarPartOffset<ModAvatarInst>() + static_cast<uint32_t>(sizeof(ModAvatarInst));
  sizes->parameters = support::AvatarParamsPartOffset<ModAvatarParams>() + static_cast<uint32_t>(sizeof(ModAvatarParams));
}

int32_t Construct(avatarInst_s* object, const obj::objParams_s* params, [[maybe_unused]] int32_t fromStream) {
  const ModAvatarParams& own = *support::AvatarParamsPartOf<ModAvatarParams>(params);
  ModAvatarInst* const part = PartOf(object);
  part->id = own.id;
  part->part = own.part;
  part->scene = params->scene;
  part->work = nullptr;
  avatar::avatarScaleSetVec(object, &own.scale);
  avatar::avatarMtxBuild(object);
  part->placed = PlacementOf(*object);
  Objects()[own.id] = object;
  return 1;
}

void Destruct(avatarInst_s* object) {
  Forget(object);
  delete std::exchange(PartOf(object)->work, nullptr);
}

// It has entered its scene. A component's object was hung at its parent's own place (avatarAttachSceneInsert), so it's
// put in its own there; it's only something to see, which nothing hits or is pushed off.
void Entered(avatarInst_s* object) {
  ModAvatarInst* const part = PartOf(object);
  object->_hit.hitMask = 0;
  object->_deflect.surfaceMask = 0;
  if (part->part != 0) {
    Put(object, part->placed);
    if (part->work != nullptr) {
      part->work->Entered(*object);
    }
    return;
  }
  fabric::content::AvatarEntered(part->id);
}

// It leaves its scene, still whole.
void Left(avatarInst_s* object) {
  const ModAvatarInst* const part = PartOf(object);
  Forget(object);
  if (part->part == 0) {
    fabric::content::AvatarLeft(part->id, part->scene->kill.killActive != 0);
  } else if (part->work != nullptr && object->scene != nullptr) {
    part->work->Left(*object);
  }
}

uint32_t Message(avatarInst_s* object, obj::objMsg_s* msg) {
  if (msg->id == scene::kObjMsgSceneEnd) {
    Left(object);
  }
  const uint32_t answer = avatar::_avatarMessageHandler(object, msg);
  if (msg->id == scene::kObjMsgAvatarSceneInsert) {
    Entered(object);
  }
  return answer;
}

// The avatar's own tick; then the fabric is told where the game has moved it, if it has, and that it ticked. A component's
// object stays where it hangs: an animation that walks its model would carry it off.
void Tick(avatarInst_s* object) {
  avatar::_avatarTickInst(object);
  ModAvatarInst* const part = PartOf(object);
  if (part->part != 0) {
    if (!(PlacementOf(*object) == part->placed)) {
      Put(object, Placement(part->placed));
    }
    if (part->work != nullptr) {
      part->work->Tick(*object, object->_timer.secs);
    }
    return;
  }
  if (const Placement now = PlacementOf(*object); !(now == part->placed)) {
    part->placed = now;
    fabric::content::AvatarMoved(part->id, TransformOf(now));
  }
  fabric::content::AvatarTicked(part->id, object->_timer.secs);
}

obj::objFunc_s* ClassFuncGet() {
  auto& table = support::ClassFuncs<ModAvatarTag, avatar::avatarFunc_s>();
  return support::ClassFuncGet(table, [&table] {
    avatar::avatarFunc_s* const funcs = table.funcs;
    avatar::avatarClassFuncInit(funcs);
    obj::objFunc_s& object = funcs->objFunctions;
    object.getSize = ClassGetSize;
    object.constructor = support::ConstructSlot<Construct>;
    object.destructor = support::DestructSlot<Destruct>;
    object.message = support::MessageSlot<Message>;
    funcs->tickX = Tick;
  });
}

// The class's params, the avatar's with its own part after them.
class Params {
 public:
  Params() {
    obj::objSizeInfo_s sizes{};
    ClassGetSize(&sizes);
    room_.resize((sizes.parameters + sizeof(uint64_t) - 1) / sizeof(uint64_t));
    avatar::avatarParamsInit(Avatar());
    obj::objParams_s& object = Avatar()->objParams;
    object.size = static_cast<uint16_t>(sizes.parameters);
    std::snprintf(object.classId, sizeof(object.classId), kClassIdFormat, kClassName);
  }

  avatar::avatarParams_s* Avatar() { return reinterpret_cast<avatar::avatarParams_s*>(room_.data()); }
  ModAvatarParams* Own() { return support::AvatarParamsPartOf<ModAvatarParams>(&Avatar()->objParams); }

 private:
  std::vector<uint64_t> room_;
};

bool IsOfClass(const avatarInst_s& object) {
  return object.objectInstance.func == ClassFuncGet();
}

// The scene an object is in, or is made for: one made as its avatar enters hasn't entered itself.
app::appScene_s* SceneOf(avatarInst_s& object) {
  return object.scene == nullptr && IsOfClass(object) ? PartOf(&object)->scene.get() : object.scene.get();
}

// Hung on another avatar's own space from when it enters the scene, with the other's scale when that's an object of this
// class (mod_avatar.h, Make).
bool Hang(avatarInst_s* object, avatarInst_s* on) {
  avatar::avatarAttach_s* const attach = avatar::meAllocAttachStructure(object);
  if (attach == nullptr) {
    return false;
  }
  attach->wantedMode = avatar::kAttachModeParentBasis;
  attach->wantedParent = on;
  attach->flags = IsOfClass(*on) ? avatar::kAttachFlagKeepScale : 0;
  avatar::avatarMtxBuild(object);
  return true;
}

}  // namespace

void AddClass() {
  obj::objDefAddClass(kClassName, obj::kDefIdAvatar, ClassFuncGet);
}

avatarInst_s* Make(ObjectRequest request, app::appScene_s* scene, std::string* why) {
  const auto refuse = [why](const char* reason) -> avatarInst_s* {
    *why = reason;
    return nullptr;
  };
  if (scene == nullptr) {
    return refuse("the game is in no world");
  }
  static_assert(alignof(avatar::avatarParams_s) <= alignof(uint64_t));
  Params params;
  const Placement placed = PlacementOf(request.at);
  avatar::avatarParams_s* const own = params.Avatar();
  own->objParams.scene = scene;
  own->position = placed.position;
  own->rotation = placed.rotation;
  own->shadowType = request.shadow ? kShadowOfProps : 0;
  std::memcpy(own->modelAid, request.model, sizeof(request.model));
  std::memcpy(own->animAid, request.animation, sizeof(request.animation));
  *params.Own() = {.id = request.id, .part = request.on != nullptr ? 1u : 0u, .scale = placed.scale};
  auto* const object = reinterpret_cast<avatarInst_s*>(obj::objFactoryNewInstX(&own->objParams));
  if (object == nullptr) {
    return refuse("the game couldn't make its object");
  }
  PartOf(object)->work = request.work.release();
  object->createdFromMarker = request.of_level ? 1 : 0;
  if (request.on != nullptr && !Hang(object, request.on)) {
    obj::objFactoryDeleteInst(&object->objectInstance);
    return refuse("the game couldn't hang its object on the avatar");
  }
  return object;
}

avatarInst_s& MakePart(avatarInst_s& on, ObjectRequest request) {
  request.on = &on;
  request.of_level = on.createdFromMarker != 0;
  std::string why;
  avatarInst_s* const object = Make(std::move(request), SceneOf(on), &why);
  if (object == nullptr) {
    throw std::runtime_error(why);
  }
  return *object;
}

bool IsModAvatar(const avatarInst_s& object) {
  return IsOfClass(object);
}

avatarInst_s* Find(uint32_t id) {
  const auto found = Objects().find(id);
  return found != Objects().end() ? found->second : nullptr;
}

PartWork* WorkOf(avatarInst_s* object) {
  return PartOf(object)->work;
}

void Place(avatarInst_s* object, const Transform& at) {
  Put(object, PlacementOf(at));
}

void Remove(avatarInst_s* object) {
  scene::sceneAvatarRemoveInstX(object);
}

void SceneGoes(app::appScene_s* scene) {
  std::vector<avatarInst_s*> waiting;
  for (const auto& [id, object] : Objects()) {
    if (object->scene == nullptr && PartOf(object)->scene == scene) {
      waiting.push_back(object);
    }
  }
  for (avatarInst_s* const object : waiting) {
    Left(object);
    obj::objFactoryDeleteInst(&object->objectInstance);
  }
}

}  // namespace detip::native::modding::avatars
