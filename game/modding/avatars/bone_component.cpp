// TiP/Bone: the place of one of a model's bones as it's animated, which the components on it hang on. Its object
// (mod_avatar.h) hangs on the model as the game hangs what a pinata wears, on a locator, only that the locator is the
// component's own and sits in the bone. Without the bone it sits where the component would without one.

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include "game/anim/anim.h"
#include "game/avatar/avatar.h"
#include "game/db/db.h"
#include "game/db/db_types.h"
#include "game/ds/ds_tree.h"
#include "game/gl/gl_model.h"
#include "game/ml/ml_mtx.h"
#include "game/modding/avatars/avatars.h"
#include "game/modding/avatars/component_values.h"
#include "game/modding/avatars/game_objects.h"
#include "game/modding/avatars/mod_avatar.h"
#include "lib/anim/anim.h"

namespace detip::native::modding::avatars {

namespace {

using avatar::avatarInst_s;
using fabric::content::ComponentContext;
using fabric::content::Transform;

struct Joint {
  uint32_t index = 0;
  ml::mlVec at;  // in the model as it's unposed, which the bone's matrix poses
};

bool SameName(std::string_view a, std::string_view b) {
  return std::ranges::equal(a, b, [](unsigned char x, unsigned char y) { return std::tolower(x) == std::tolower(y); });
}

// The animation an object's model is posed by, whose symbols name the bones; null for none.
const anim::animState_s* AnimationOf(const avatarInst_s& object) {
  const anim::animMixer_s* const mixer = object._anim.mixer;
  if (object._model.draw == nullptr || mixer == nullptr || mixer->streamUnits[0].anCtrl == nullptr) {
    return nullptr;
  }
  return &mixer->streamUnits[0].anCtrl->state.header;
}

// The bone of a name, whatever its case, or of a number ("#12").
std::optional<uint32_t> IndexOf(const anim::animState_s& animation, std::string_view bone) {
  uint32_t index = 0;
  if (bone.starts_with('#')) {
    const char* const end = bone.data() + bone.size();
    const auto read = std::from_chars(bone.data() + 1, end, index);
    return read.ec == std::errc() && read.ptr == end ? std::optional(index) : std::nullopt;
  }
  const char* name = nullptr;
  for (uint32_t i = 0; anim::animGetSymbolByIndexByType(&animation, 0, i, &name, &index) != 0; ++i) {
    if (name != nullptr && SameName(name, bone)) {
      return index;
    }
  }
  return std::nullopt;
}

std::optional<Joint> JointOf(const avatarInst_s& object, std::string_view bone) {
  const anim::animState_s* const animation = AnimationOf(object);
  if (animation == nullptr) {
    return std::nullopt;
  }
  const std::optional<uint32_t> index = IndexOf(*animation, bone);
  skeleton::skeleton* skeleton = nullptr;
  anim::animGetSkeleton(animation, &skeleton);
  if (!index || skeleton == nullptr || skeleton->jointBuffer == nullptr || *index >= skeleton->numJoints) {
    return std::nullopt;
  }
  const float* const at = skeleton->jointBuffer[*index].worldPosition;
  return Joint{.index = *index, .at = {at[0], at[1], at[2]}};
}

struct Socket {
  std::string bone;
  bool turns = true;
  Transform on_bone;    // the component's own place, an offset from the bone
  Transform on_avatar;  // where it is without the bone
};

class BoneWork : public PartWork {
 public:
  explicit BoneWork(Socket socket) : socket_(std::move(socket)) {}

  void Entered(avatarInst_s& object) override {
    in_scene_ = true;
    Hang(object);
  }

  // Another model, or its first animation, may have the bone where the one before hadn't.
  void Tick(avatarInst_s& object, [[maybe_unused]] float seconds) override {
    const avatarInst_s& host = HostOf(object);
    if (host._model.draw != model_ || AnimationOf(host) != animation_) {
      Hang(object);
    } else if (on_bone_ && !socket_.turns) {
      KeepWorldAxes(object);
    }
  }

  void Left([[maybe_unused]] avatarInst_s& object) override { in_scene_ = false; }

  void Set(avatarInst_s& object, Socket socket) {
    socket_ = std::move(socket);
    if (in_scene_) {
      Hang(object);
    }
  }

  // Where the bone is now, turned as the component is; none while it's on none.
  std::optional<Transform> Place(avatarInst_s& object) const {
    if (!in_scene_ || !on_bone_) {
      return std::nullopt;
    }
    avatar::avatarMtxBuild(&object);
    std::array<float, 16> basis;
    static_assert(sizeof(basis) == sizeof(object._attach->basis));
    std::memcpy(basis.data(), &object._attach->basis, sizeof(basis));
    return fabric::content::TransformOf(basis);
  }

 private:
  static avatarInst_s& HostOf(const avatarInst_s& object) { return *avatar::avatarInstFromTickTreeNode(object.tickTreeNode.parentPtr); }

  void Hang(avatarInst_s& object) {
    const avatarInst_s& host = HostOf(object);
    model_ = host._model.draw;
    animation_ = AnimationOf(host);
    const std::optional<Joint> joint = JointOf(host, socket_.bone);
    on_bone_ = joint.has_value();
    avatar::avatarAttach_s& attach = *object._attach;
    if (!on_bone_) {
      attach.mode = avatar::kAttachModeParentBasis;
      avatars::Place(&object, socket_.on_avatar);
      return;
    }
    locator_ = {.id = 0, .joint = static_cast<int16_t>(joint->index), .mtx = {{1.0f, 0.0f, 0.0f, joint->at.x}, {0.0f, 1.0f, 0.0f, joint->at.y}, {0.0f, 0.0f, 1.0f, joint->at.z}}};
    attach.data.parentLocator = &locator_;
    attach.mode = avatar::kAttachModeParentLocator;
    if (!socket_.turns) {
      KeepWorldAxes(object);
    }
    avatars::Place(&object, socket_.on_bone);
  }

  // The locator turned back by as much as its bone is turned in the world. Its matrix is kept as columns.
  void KeepWorldAxes(const avatarInst_s& object) {
    const avatarInst_s& host = HostOf(object);
    db::dbLocatorUnit_s straight = locator_;
    for (int r = 0; r < 3; ++r) {
      for (int c = 0; c < 3; ++c) {
        straight.mtx[r][c] = r == c ? 1.0f : 0.0f;
      }
    }
    ml::mlMtx44 bone;
    db::dbLocatorGetMtx(&straight, &host._mtx.basis, gl::glModelGetPose(host._model.draw), &bone);
    for (int axis = 0; axis < 3; ++axis) {
      const float length = std::hypot(bone.m[axis][0], bone.m[axis][1], bone.m[axis][2]);
      for (int c = 0; c < 3 && length > 0.0f; ++c) {
        locator_.mtx[axis][c] = bone.m[axis][c] / length;
      }
    }
  }

  Socket socket_;
  db::dbLocatorUnit_s locator_{};
  const model::modelInst_s* model_ = nullptr;
  const anim::animState_s* animation_ = nullptr;
  bool in_scene_ = false;
  bool on_bone_ = false;
};

// The model whose bones are meant: the one of the component straight above, when that shows one that's animated, or else the
// avatar's.
avatarInst_s& ModelAbove(const ComponentContext& context, bool* of_component) {
  avatarInst_s* const above = Find(context.above);
  *of_component = above != nullptr && above->_model.draw != nullptr;
  return *of_component ? *above : HostOf(context);
}

Socket SocketOf(const ComponentContext& context, bool of_component) {
  return {.bone = ValueOf<std::string>(context.properties, "bone"), .turns = ValueOf<bool>(context.properties, "turns"), .on_bone = context.own, .on_avatar = of_component ? context.own : context.local};
}

}  // namespace

void AttachBone(ComponentContext& context) {
  bool of_component = false;
  avatarInst_s& on = ModelAbove(context, &of_component);
  Socket socket = SocketOf(context, of_component);
  MakePart(on, {.id = context.id, .at = socket.on_avatar, .work = std::make_unique<BoneWork>(socket)});
}

void ApplyBone(ComponentContext& context) {
  avatarInst_s* const object = Find(context.id);
  if (object == nullptr) {
    return;
  }
  bool of_component = false;
  ModelAbove(context, &of_component);
  static_cast<BoneWork*>(WorkOf(object))->Set(*object, SocketOf(context, of_component));
}

std::optional<Transform> PlaceOfBone(uint32_t id) {
  avatarInst_s* const object = Find(id);
  return object != nullptr ? static_cast<BoneWork*>(WorkOf(object))->Place(*object) : std::nullopt;
}

}  // namespace detip::native::modding::avatars
