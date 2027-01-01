// ui_xui_ingame_remotecamera_animal, native: IngameRemoteCameraAnimal (scene 32), the remote view of one animal: the
// garden cursor's camera follows it inside the garden's bounds until the view ends, then (when asked) turns to look the
// way from the animal to the cursor. The back and accept abilities come back 15 seconds in.

#include <bit>
#include <cstdint>

#include "core/native.h"
#include "game/actor/actor_mind_goal_types.h"
#include "game/actor/actor_mind_types.h"
#include "game/actor/actor_support.h"
#include "game/actor/actor_types.h"
#include "game/avatar/avatar_types.h"
#include "game/cursor/cursor.h"
#include "game/cursor/cursor_camera.h"
#include "game/cursor/cursor_camera_types.h"
#include "game/cursor/cursor_types.h"
#include "game/entity/entity_mind/entity_mind_pincam/entity_mind_pincam_goal/entity_mind_pincam_goal_avatarcam.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_support.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_remotecamera.h"
#include "ml/ml_fpu.h"
#include "ml/ml_pitch_yaw.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kSceneAnimal = 32;

constexpr float kAbilityDelaySeconds = 15.0f;                             // 0x82109684
constexpr float kRadiansToDegrees = std::bit_cast<float>(0x42652EE0u);    // 57.29578, 0x821614C4
constexpr double kOneOver360 = std::bit_cast<double>(0x3F66C16C16C16C17ull);  // 0x821612A8
constexpr double kAlmostHalf = std::bit_cast<double>(0x3FDFFFFFF543388Full);  // 0.49999999, 0x821611A0
constexpr double kFullTurn = 360.0;                                      // 0x821612A0

constexpr uint32_t kMsgAvatarReplaced = 159;
constexpr uint32_t kMsgAvatarRemoved = 160;
constexpr uint32_t kAbilityBack = 81;
constexpr uint32_t kAbilityAccept = 82;

// An avatar replaced (159: the old avatar, then the new) or removed (160: the avatar).
struct uiAvatarChangedMsg_s {
  obj::objMsg_s head;
  Ptr<avatar::avatarInst_s> avatar;       // +4
  Ptr<avatar::avatarInst_s> replacement;  // +8
};

uiIngameRemoteCameraAnimal_s* AnimalOf(uiIngameRemoteCamera_s* camera) {
  return reinterpret_cast<uiIngameRemoteCameraAnimal_s*>(camera);
}

// vtbl_IngameRemoteCameraAnimal (0x82157B00): the remote camera's table with the animal view's OnInit and
// GameMessageHandler and its auto view.
const uiIngameRemoteCameraFuncs_s* AnimalTable() {
  return ClassTable<uiIngameRemoteCameraFuncs_s>([](uiIngameRemoteCameraFuncs_s& table) {
    table = *IngameRemoteCameraGetFuncs();
    table.scene.onInit = +[](uiXuiScene_s* scene, void* init) { return IngameRemoteCameraAnimal__OnInit(SceneAs<uiIngameRemoteCameraAnimal_s>(scene), static_cast<const uiIngameRemoteCameraAnimalInit_s*>(init)); };
    table.scene.gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { IngameRemoteCameraAnimal__GameMessageHandler(SceneAs<uiIngameRemoteCameraAnimal_s>(scene), msg); };
    table.initAutoCameraView = +[](uiIngameRemoteCamera_s* camera, uint32_t) { IngameRemoteCameraAnimal__InitAutoCameraView(AnimalOf(camera)); };
    table.destroyAutoCameraView = +[](uiIngameRemoteCamera_s* camera) { IngameRemoteCameraAnimal__DestroyAutoCameraView(AnimalOf(camera)); };
    table.updateAutoCameraView = +[](uiIngameRemoteCamera_s* camera, float seconds) { IngameRemoteCameraAnimal__UpdateAutoCameraView(AnimalOf(camera), seconds); };
  });
}

}  // namespace

// IngameRemoteCameraAnimal::CreateInstance(handle, out): a new animal view (scene 32), not counted. kXuiOk, or
// kXuiOutOfMemory.
int32_t IngameRemoteCameraAnimal__CreateInstance(uiXuiHandle object, void** out) {
  return CreateSceneInstance<uiIngameRemoteCameraAnimal_s>(object, out, kSceneAnimal, &AnimalTable()->scene, [](uiIngameRemoteCameraAnimal_s* view) { view->base.counted = 0; });
}
DETIP_NATIVE(sub_8262EB90, IngameRemoteCameraAnimal__CreateInstance);

// IngameRemoteCameraAnimal::OnInit(this, initData): the animal and the face on exit flag taken, then the remote
// camera's init. Returns 1.
uint32_t IngameRemoteCameraAnimal__OnInit(uiIngameRemoteCameraAnimal_s* self, const uiIngameRemoteCameraAnimalInit_s* initData) {
  self->animal = initData->animal;
  self->faceOnExit = initData->faceOnExit;
  IngameRemoteCamera__OnInit(&self->base, &initData->camera);
  return 1;
}
DETIP_NATIVE(sub_8262EC08, IngameRemoteCameraAnimal__OnInit);

// IngameRemoteCameraAnimal::GameMessageHandler(this, msg): after the remote camera's handling, a replaced animal is
// followed in its new form; a removed one ends the auto view, is forgotten and closes the scene.
void IngameRemoteCameraAnimal__GameMessageHandler(uiIngameRemoteCameraAnimal_s* self, obj::objMsg_s* msg) {
  IngameRemoteCamera__GameMessageHandler(&self->base, msg);
  const auto* changed = reinterpret_cast<const uiAvatarChangedMsg_s*>(msg);
  const uint32_t id = msg->id;
  if (id == kMsgAvatarReplaced) {
    if (self->animal == changed->avatar) {
      self->animal = changed->replacement;
    }
  } else if (id == kMsgAvatarRemoved) {
    if (self->animal == changed->avatar) {
      IngameRemoteCameraFuncsOf(&self->base)->destroyAutoCameraView(&self->base);
      self->animal = nullptr;
      XuiClass_Scene__Close(&self->base.scene.scene);
    }
  }
}
DETIP_NATIVE(sub_8262EC40, IngameRemoteCameraAnimal__GameMessageHandler);

// IngameRemoteCameraAnimal::InitAutoCameraView(this): 15 seconds before the abilities come back, the animal's garden
// kept, its cursor's camera held for the animal views (its lock +3788) and bound to follow the animal inside the
// garden. The original reads through null for a garden without a cursor; natively that skips the hold and the bound.
void IngameRemoteCameraAnimal__InitAutoCameraView(uiIngameRemoteCameraAnimal_s* self) {
  self->abilityDelay = kAbilityDelaySeconds;
  app::appScene_s* garden = self->animal->scene;
  self->base.viewScene = garden;
  cursor::cursorInst_s* held = IngameRemoteCameraGardenCursor(garden);
  if (held == nullptr) {
    return;
  }
  IngameRemoteCameraHoldCursorView(held, &cursor::cursorLocks_s::unknown_3788);
  cursor::cursorInst_s* owner = IngameRemoteCameraCameraCursor(IngameRemoteCameraGardenCursor(self->base.viewScene));
  IngameRemoteCameraBoundCamera(&self->base, owner->camera->avatar, self->animal);
}
DETIP_NATIVE(sub_8262ECE0, IngameRemoteCameraAnimal__InitAutoCameraView);

// IngameRemoteCameraAnimal::DestroyAutoCameraView(this): with an animal and its garden's cursor, the hold given back and
// the cursor's camera reset. With face on exit, the camera turned to the yaw from the animal to the cursor (in degrees,
// wrapped into one turn), the pincam's wanted yaw set, and its first avatar cam goal (kind 2) told it starts afresh.
void IngameRemoteCameraAnimal__DestroyAutoCameraView(uiIngameRemoteCameraAnimal_s* self) {
  if (self->animal == nullptr || self->base.viewScene == nullptr) {
    return;
  }
  cursor::cursorInst_s* cursor = IngameRemoteCameraGardenCursor(self->base.viewScene);
  if (cursor == nullptr) {
    return;
  }
  IngameRemoteCameraReleaseCursorView(cursor, &cursor::cursorLocks_s::unknown_3788);
  cursor::cursorInst_s* again = IngameRemoteCameraGardenCursor(self->base.viewScene);
  if (again != nullptr) {
    cursor::cursorCameraResetDefaultCamera(IngameRemoteCameraCameraCursor(again)->camera, 0, 0);
  }
  if (self->faceOnExit == 0) {
    return;
  }
  const avatar::avatarInst_s* animal = self->animal;
  const ml::mlVec toCamera = cursor->position - animal->position;
  float yaw = 0.0f;
  ml::mlVecGetYaw(&toCamera, &yaw);
  const int32_t couch = cursor->couch;
  const float degrees = yaw * kRadiansToDegrees;
  cursor::cursorCamera_s* camera = couch != 0 ? cursor::cursorInstGetPartnerCursor(cursor)->camera.get() : cursor->camera.get();
  avatar::avatarInst_s* pincam = camera->avatar;
  const double turns = static_cast<double>(degrees) * kOneOver360;
  const double whole = static_cast<double>(static_cast<float>(ml::fpu::ConvertToInt64(turns - kAlmostHalf)));
  const float wanted = static_cast<float>((turns - whole) * kFullTurn);
  camera->yaw = wanted;
  entity::entityMindPincamGoalAvatarCamSetWantedYaw(pincam, wanted);
  actor::actorMindInst_s* mind = actor::ActorOf(camera->avatar.get())->mind;
  for (ds::dsLinkedListNode_s* node = mind->_goal.sentinel.nextPtr; node != nullptr; node = node->nextPtr) {
    auto* goal = reinterpret_cast<actor::actorMindGoal_AvatarCamAttachedToFocalActor_s*>(node);
    if (goal->_goal.id == actor::actorMindGoalId_AvatarCamAttachedToFocalActor) {
      goal->extra.firstTime = 1;
      break;
    }
  }
}
DETIP_NATIVE(sub_8262EDF0, IngameRemoteCameraAnimal__DestroyAutoCameraView);

// IngameRemoteCameraAnimal::UpdateAutoCameraView(this, seconds): until the back ability is back (the scene's ability
// word 81), the delay counts down, and once it is over (not above 0, a NaN too) the back and accept abilities come back.
void IngameRemoteCameraAnimal__UpdateAutoCameraView(uiIngameRemoteCameraAnimal_s* self, float seconds) {
  const uint32_t* abilities = self->base.scene.abilities;
  if (abilities != nullptr && abilities[kAbilityBack] != 0) {
    return;
  }
  self->abilityDelay -= seconds;
  if (self->abilityDelay > 0.0f) {
    return;
  }
  XuiClass_Scene_Pinata__ModifyAbility(&self->base.scene, kAbilityBack, 1);
  XuiClass_Scene_Pinata__ModifyAbility(&self->base.scene, kAbilityAccept, 1);
}
DETIP_NATIVE(sub_8262EFB8, IngameRemoteCameraAnimal__UpdateAutoCameraView);

}  // namespace detip::native::ui
