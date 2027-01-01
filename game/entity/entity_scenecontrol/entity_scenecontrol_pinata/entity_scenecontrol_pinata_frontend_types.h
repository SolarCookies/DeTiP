#pragma once

// entity_scenecontrol_pinata_frontend, native: the title screen's frontend controller (2592 bytes on the guest, its
// parameters 712): its modes, its XUI scenes and popups, the eight signposts and their neighbours for the cursor's
// navigation, the camera avatar, the profile and the game being set up. Field names are proposed from what stage 1's
// offsets do.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_titlegarden_types.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_control_types.h"
#include "ml/ml_types.h"

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::cursor {

struct cursorInst_s;

}  // namespace detip::native::cursor

namespace detip::native::game {

struct gameNotifyNode_s;

}  // namespace detip::native::game

namespace detip::native::ui {

struct uiXuiSystem_s;

}  // namespace detip::native::ui

namespace detip::native::entity::scenecontrol {

inline constexpr uint32_t kFrontendAidChars = 128;
inline constexpr uint32_t kFrontendSignposts = 8;
inline constexpr uint32_t kFrontendDirections = 4;
inline constexpr uint32_t kFrontendNameChars = 40;  // the keyboard writes 28 of them

// entitySceneControlPinataFrontendParams_s: what the frontend is made from (712 bytes on the guest). The frontend
// keeps a copy of all of it.
struct entitySceneControlPinataFrontendParams_s {
  scene::sceneControlObjParams_s base;          // +0x000
  ml::mlVec cameraPos;                          // +0x0D0 where the camera rests
  float cameraPitch;                            // +0x0DC
  float cameraYaw;                              // +0x0E0
  ml::mlVec signpostCameraPos;                  // +0x0E4 where the camera goes for a chosen signpost
  ml::mlVec shadowFocus;                        // +0x0F0 the shadows' focus point
  float neighbourArcDegrees;                    // +0x0FC the narrow arc's half width
  float neighbourRange;                         // +0x100 how far a neighbour may be
  char textAid[kFrontendAidChars];              // +0x104 the frontend's text asset
  char cameraTag[kFrontendAidChars];            // +0x184 the camera avatar's stats tag (an aid string)
  uint8_t unknown_204[64];                      // +0x204
  char signpostTexture[kFrontendAidChars];      // +0x244 the texture a chosen signpost shows
  uint8_t unknown_2C4[4];                       // +0x2C4
};

// What the game being loaded starts as (the frontend's +1008, which message 669 hands out and 670 sets).
union entitySceneControlPinataFrontendLoadWho_u {
  Ptr<const void> data;  // the save's content (kind 2) or the typed name (kind 0)
  uint32_t user;         // the user (kind 7, a live game)
};

struct entitySceneControlPinataFrontendLoad_s {
  int32_t kind;                                  // +0x00 0 a new garden, 1 no save, 2 a named garden, 7 a live game
  uint32_t online;                               // +0x04 played on Live or System Link
  uint32_t sessionKind;                          // +0x08 the kind of game session set up
  entitySceneControlPinataFrontendLoadWho_u who; // +0x0C
  uint32_t choice;                               // +0x10 the search list's choice
};

// The chosen save (XCONTENT_DATA, 308 bytes): its device, its type, its display name and its file name.
struct entitySceneControlPinataFrontendContent_s {
  uint32_t deviceId;
  uint32_t contentType;
  char16_t displayName[128];
  char fileName[42];
  uint8_t unknown_12E[2];
};

// A signpost's neighbour in one direction of the camera's view (16 bytes).
struct entitySceneControlPinataFrontendNeighbour_s {
  uint32_t found;
  uint32_t index;   // the neighbour's signpost
  float distance;
  uint32_t narrow;  // it lies inside the narrow arc, else only inside the direction's quarter
};

// entitySceneControlPinataFrontendInst_s: the frontend controller.
struct entitySceneControlPinataFrontendInst_s {
  scene::sceneControlObjInst_s base;                         // +0x000
  entitySceneControlPinataFrontendParams_s params;           // +0x0A0 the params copied in
  Ptr<ui::uiXuiSystem_s> xuiSystem;                          // +0x368
  int32_t mode;                                              // +0x36C meSetFrontendMode's
  char textAid[kFrontendAidChars];                           // +0x370 the frontend's text asset
  entitySceneControlPinataFrontendLoad_s load;               // +0x3F0
  uint32_t cameraReady;                                      // +0x404 the camera was made again after a load
  Ptr<avatar::avatarInst_s> cameraAvatar;                    // +0x408
  ml::mlVec cameraPos;                                       // +0x40C
  ml::mlRot_s cameraRot;                                     // +0x418 pitch, yaw and roll
  Ptr<avatar::avatarInst_s> signpost;                        // +0x424 the signpost chosen
  uint32_t pendingEvent;                                     // +0x428 the chosen signpost's event, 30 for none
  int32_t sceneStep;                                         // +0x42C what the just for fun scene opens with
  uint32_t frontendScene;                                    // +0x430 the handle of the frontend's own scene, -1 for none
  uint32_t popup;                                            // +0x434 the handle of the popup shown, -1 for none
  uint32_t subScene;                                         // +0x438 the handle of the scene over it, -1 for none
  uint32_t pip;                                              // +0x43C the pending pip, -1 for none
  uint32_t starMenu;                                         // +0x440 the handle of the star menu scene, -1 for none
  uint32_t nameParent;                                       // +0x444 the scene the options open over while a name is pending
  uint32_t unknown_448;                                      // +0x448
  uint32_t loadSaved;                                        // +0x44C the game being loaded is a saved one
  char16_t keyboardText[kFrontendNameChars];                 // +0x450 the typed name
  entitySceneControlPinataFrontendContent_s saveContent;     // +0x4A0 the chosen save
  uint32_t saveChosen;                                       // +0x5D4
  uint32_t namePending;                                      // +0x5D8 a new name is being typed
  uint32_t keyboardResult[2];                                // +0x5DC
  int32_t unknown_5E4;                                       // +0x5E4 -1
  uint32_t optionsChoice;                                    // +0x5E8
  uint8_t signInState;                                       // +0x5EC how the profile signed in, 2 once handled
  uint8_t unknown_5ED[3];                                    // +0x5ED
  uint32_t optionsOpen;                                      // +0x5F0
  uint32_t searchChoice;                                     // +0x5F4 -1 for none
  uint32_t optionsScene;                                     // +0x5F8
  uint32_t loadingScene;                                     // +0x5FC the handle of the loading scene, -1 for none
  Ptr<cursor::cursorInst_s> cursor;                          // +0x600 the garden's first cursor
  ml::mlVec cursorPos;                                       // +0x604 where the cursor is put
  Ptr<avatar::avatarInst_s> signposts[kFrontendSignposts];   // +0x610
  entitySceneControlPinataFrontendNeighbour_s neighbours[kFrontendSignposts][kFrontendDirections];  // +0x630
  float neighbourArcDegrees;                                 // +0x830
  float neighbourRange;                                      // +0x834
  entitySceneControlPinataLoadUnit_u loadUnit;               // +0x838 the start camera's bundles
  Ptr<game::gameNotifyNode_s> notify;                        // +0xA10 the frontend's notify callback
  float fadeTime;                                            // +0xA14 the signposts' fade, seconds left
  uint32_t fading;                                           // +0xA18
  uint8_t unknown_A1C[4];                                    // +0xA1C
};

// The messages the frontend reads (objMsg_e) and the one it sends its camera.
struct entitySceneControlPinataFrontendMsgSignIn_s {  // 135
  obj::objMsg_s header;
  uint8_t state;
};

struct entitySceneControlPinataFrontendMsgUser_s {  // 139: a user signed in
  obj::objMsg_s header;
  uint32_t user;
  uint32_t handled;
};

struct entitySceneControlPinataFrontendMsgFlag_s {  // 245, 249, 250
  obj::objMsg_s header;
  uint32_t value;
  uint32_t handled;
};

struct entitySceneControlPinataFrontendMsgControllers_s {  // 246: controllers changed
  obj::objMsg_s header;
  uint32_t lost;     // a mask of users
  uint32_t missing;  // a mask of users
  uint32_t handled;
};

struct entitySceneControlPinataFrontendMsgAvatar_s {  // 253: an avatar moved by the game
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> avatar;
};

struct entitySceneControlPinataFrontendMsgGetLoad_s {  // 669: answered with the load block
  obj::objMsg_s header;
  Ptr<entitySceneControlPinataFrontendLoad_s> load;
};

struct entitySceneControlPinataFrontendMsgSetLoad_s {  // 670
  obj::objMsg_s header;
  int32_t kind;
  entitySceneControlPinataFrontendLoadWho_u who;
};

struct entitySceneControlPinataFrontendMsgGoToSignpost_s {  // 241, sent to the camera avatar
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> signpost;
  ml::mlVec pos;
  uint32_t flag;
};

// The callbacks of the frontend's list and option scenes, and the blocks the scenes are made with.
using entitySceneControlPinataFrontendListFunc = void (*)(entitySceneControlPinataFrontendInst_s* inst, uint32_t result, uint32_t choice);
using entitySceneControlPinataFrontendKeyboardFunc = void (*)(entitySceneControlPinataFrontendInst_s* inst, uint32_t result, uint32_t first, uint32_t second);
using entitySceneControlPinataFrontendOptionsFunc = void (*)(entitySceneControlPinataFrontendInst_s* inst, uint32_t choice, uint64_t value);

struct entitySceneControlPinataFrontendSearchBlock_s {  // the search list (112)
  Fn<entitySceneControlPinataFrontendListFunc> callback;
  Ptr<entitySceneControlPinataFrontendInst_s> inst;
};

struct entitySceneControlPinataFrontendOptionsListBlock_s {  // the options list (109)
  uint32_t choice;
  uint32_t unknown_04;
  Fn<entitySceneControlPinataFrontendListFunc> callback;
  Ptr<entitySceneControlPinataFrontendInst_s> inst;
};

struct entitySceneControlPinataFrontendKeyboardBlock_s {  // the name's keyboard list (110)
  Fn<entitySceneControlPinataFrontendKeyboardFunc> callback;
  Ptr<entitySceneControlPinataFrontendInst_s> inst;
};

struct entitySceneControlPinataFrontendOptionsBlock_s {  // the options (111)
  Fn<entitySceneControlPinataFrontendOptionsFunc> callback;
  Ptr<entitySceneControlPinataFrontendInst_s> inst;
  uint32_t sessionKind;
  uint32_t keyboardResult[2];
};

// The data the frontend opens its own scenes with.
struct entitySceneControlPinataFrontendSceneData_s {  // the frontend's scene (90)
  Ptr<entitySceneControlPinataFrontendInst_s> inst;
};

struct entitySceneControlPinataFrontendVideoData_s {  // the safety video scene (140)
  char aid[kFrontendAidChars];
  uint32_t unknown_80;  // 1
  uint32_t unknown_84;  // 1
  Ptr<entitySceneControlPinataFrontendInst_s> inst;
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entitySceneControlPinataFrontendParams_s) == 712 && offsetof(entitySceneControlPinataFrontendParams_s, neighbourArcDegrees) == 252 && offsetof(entitySceneControlPinataFrontendParams_s, textAid) == 260);
static_assert(offsetof(entitySceneControlPinataFrontendParams_s, cameraTag) == 388 && offsetof(entitySceneControlPinataFrontendParams_s, signpostTexture) == 580);
static_assert(sizeof(entitySceneControlPinataFrontendInst_s) == 2592 && offsetof(entitySceneControlPinataFrontendInst_s, xuiSystem) == 872 && offsetof(entitySceneControlPinataFrontendInst_s, load) == 1008);
static_assert(offsetof(entitySceneControlPinataFrontendInst_s, cameraAvatar) == 1032 && offsetof(entitySceneControlPinataFrontendInst_s, signpost) == 1060 && offsetof(entitySceneControlPinataFrontendInst_s, keyboardText) == 1104);
static_assert(offsetof(entitySceneControlPinataFrontendInst_s, saveContent) == 1184 && offsetof(entitySceneControlPinataFrontendInst_s, saveChosen) == 1492 && offsetof(entitySceneControlPinataFrontendInst_s, signInState) == 1516);
static_assert(offsetof(entitySceneControlPinataFrontendInst_s, cursor) == 1536 && offsetof(entitySceneControlPinataFrontendInst_s, signposts) == 1552 && offsetof(entitySceneControlPinataFrontendInst_s, neighbours) == 1584);
static_assert(offsetof(entitySceneControlPinataFrontendInst_s, neighbourArcDegrees) == 2096 && offsetof(entitySceneControlPinataFrontendInst_s, loadUnit) == 2104 && offsetof(entitySceneControlPinataFrontendInst_s, notify) == 2576);
static_assert(sizeof(entitySceneControlPinataFrontendVideoData_s) == 140 && sizeof(entitySceneControlPinataFrontendOptionsBlock_s) == 20);
#endif
static_assert(sizeof(entitySceneControlPinataFrontendContent_s) == 308 && sizeof(entitySceneControlPinataFrontendNeighbour_s) == 16);

}  // namespace detip::native::entity::scenecontrol
