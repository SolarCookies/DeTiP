#pragma once

// entity_scenecontrol_pinata_competitionmanager, native: the pinata competition manager scene controller's instance (352
// bytes on the guest) and parameters (360), and the blocks its option scenes are made with.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_control_types.h"

namespace detip::native::avatar {

struct avatarInst_s;  // an avatar

}  // namespace detip::native::avatar

namespace detip::native::ui {

struct uiXuiSystem_s;  // the XUI system the ui draws its scenes with

}  // namespace detip::native::ui

namespace detip::native::entity::scenecontrol {

inline constexpr uint32_t kManagerTagSize = 128;

// entitySceneControlPinataCompetitionManagerParams_s: the manager's parameters.
struct entitySceneControlPinataCompetitionManagerParams_s {
  scene::sceneControlObjParams_s base;
  char controllerTag[kManagerTagSize];  // +0xD0 the tag whose stats name the controller it makes
  uint32_t hosting;                     // +0x150
  uint32_t joining;                     // +0x154
  uint32_t invited;                     // +0x158
  Ptr<avatar::avatarInst_s> owner;      // +0x15C the star menu's target avatar: the owner of the manager's option scenes
  uint32_t user;                        // +0x160 -1 for the local user group's
  uint32_t parentScene;                 // +0x164 -1 for none
};

// The manager's params of an objParams_s the pinata factory hands out for a competition (kind 6).
inline entitySceneControlPinataCompetitionManagerParams_s* CompetitionManagerParamsOf(obj::objParams_s* params) {
  return reinterpret_cast<entitySceneControlPinataCompetitionManagerParams_s*>(params);
}

// entitySceneControlPinataCompetitionManagerInst_s: the manager.
struct entitySceneControlPinataCompetitionManagerInst_s {
  scene::sceneControlObjInst_s base;
  uint32_t hosting;                     // +0xA0
  uint32_t joining;                     // +0xA4
  Ptr<avatar::avatarInst_s> owner;      // +0xA8 as the params'
  Ptr<ui::uiXuiSystem_s> xuiSystem;     // +0xAC
  float timer;                          // +0xB0 the wait of mode 6
  uint32_t mode;                        // +0xB4
  uint32_t slots;                       // +0xB8 handed to the create and the join
  uint32_t competition;                 // +0xBC the competition's kind (1 and 2 join)
  uint32_t unknown_C0;                  // +0xC0 -1
  uint32_t options;                     // +0xC4 kept as the competition's kind when under 3
  uint32_t publicSlots;                 // +0xC8 nonzero: no private slots
  char controllerTag[kManagerTagSize];  // +0xCC
  Ptr<obj::objInst_s> controller;       // +0x14C the controller made in mode 8
  uint32_t invited;                     // +0x150
  uint32_t user;                        // +0x154
  uint32_t parentScene;                 // +0x158 -1 for none
  uint8_t unknown_15C[4];
};

// The callbacks of the manager's two option scenes: when the player is done joining (with its two answer words) or
// choosing the competition's options.
using competitionManagerJoinFunc = void (*)(entitySceneControlPinataCompetitionManagerInst_s* inst, uint32_t ok, const uint32_t* result);
using competitionManagerOptionsFunc = void (*)(entitySceneControlPinataCompetitionManagerInst_s* inst, uint32_t ok, uint32_t options);

// The block the compete options scene is made with: its callback, the manager, whether no live session runs and
// whether the manager hosts.
struct competitionManagerJoinBlock_s {
  Fn<competitionManagerJoinFunc> callback;
  Ptr<entitySceneControlPinataCompetitionManagerInst_s> manager;
  uint32_t inactive;
  uint32_t hosting;
};

// The block the competition settings scene is made with: its callback and the manager.
struct competitionManagerOptionsBlock_s {
  Fn<competitionManagerOptionsFunc> callback;
  Ptr<entitySceneControlPinataCompetitionManagerInst_s> manager;
};

// The part of the competition's own controller's parameters (after its sceneControlObjParams_s) the manager fills in
// mode 8: the manager, the owner of its option scenes (the params' avatar) and its options.
struct competitionControllerParams_s {
  Ptr<entitySceneControlPinataCompetitionManagerInst_s> manager;  // +0xD0
  Ptr<avatar::avatarInst_s> owner;                                // +0xD4
  uint32_t options;                                                // +0xD8
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entitySceneControlPinataCompetitionManagerParams_s) == 360 && offsetof(entitySceneControlPinataCompetitionManagerParams_s, hosting) == 336 && offsetof(entitySceneControlPinataCompetitionManagerParams_s, parentScene) == 356);
static_assert(sizeof(entitySceneControlPinataCompetitionManagerInst_s) == 352 && offsetof(entitySceneControlPinataCompetitionManagerInst_s, mode) == 180 && offsetof(entitySceneControlPinataCompetitionManagerInst_s, controllerTag) == 204);
static_assert(offsetof(entitySceneControlPinataCompetitionManagerInst_s, controller) == 332 && offsetof(entitySceneControlPinataCompetitionManagerInst_s, parentScene) == 344);
static_assert(sizeof(competitionManagerJoinBlock_s) == 16 && sizeof(competitionManagerOptionsBlock_s) == 8);
#endif

}  // namespace detip::native::entity::scenecontrol
