#pragma once

// entity_scenecontrol_pinata_journal, native: the pinata journal scene controller's structures: its instance (416 bytes
// on the guest, as its serialiser gives it), its parameters (336 bytes), the page parameters it keeps in its history
// (60 bytes) and the messages it answers. Names follow the stage 1 serialisers; where they have none they are proposed
// from what stage 1 does with the field.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/cam/cam_types.h"
#include "game/ds/ds_types.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_control_types.h"
#include "ml/ml_types.h"

namespace detip::native::avatar {

struct avatarInst_s;  // an object in the world (game/avatar)

}  // namespace detip::native::avatar

namespace detip::native::pad {

struct padInfo_s;  // a pad's state (stage 1 game/pad)

}  // namespace detip::native::pad

namespace detip::native::entity::scenecontrol {

// entitySceneControlPinataJournalPage_s: a page of the journal's history (60 bytes on the guest,
// entitySceneControlPinataJournalPage_Serialise), what a page opener fills in and the page's scene parameters are made
// from (entity_scenecontrol_pinata_journal_params.cpp).
struct entitySceneControlPinataJournalPage_s {
  uint32_t id;                                       // +0x00 the page's kind
  Ptr<entitySceneControlPinataJournalPage_s> prev;   // +0x04 the page before it in the history
  int32_t section;                                   // +0x08 its content
  int32_t howTo;                                     // +0x0C a layout, 39 for most pages
  int32_t awards;                                    // +0x10 a layout or sub choice, 4 for most pages
  int32_t tag;                                       // +0x14
  Ptr<avatar::avatarInst_s> avatar;                  // +0x18
  Ptr<void> ui;                                      // +0x1C the ui object the page opens for (not saved)
  int32_t topItem1;                                  // +0x20
  int32_t index1;                                    // +0x24 a list page's scroll
  int32_t topItem2;                                  // +0x28
  int32_t index2;                                    // +0x2C a list page's scroll, or the item of a page of kind 12
  uint32_t use2;                                     // +0x30
  int32_t depth;                                     // +0x34 the pages before it
  uint32_t enable;                                   // +0x38 cleared once a page opens after it; set on the menu
};

// The journal's camera ("cam", 144 bytes): its camVirt, the view it is set to and whether it is connected.
struct entitySceneControlPinataJournalCamera_s {
  cam::camVirt_s virt;  // +0xAC of the instance
  ml::mlVec pos;        // +0x124
  float pitch;          // +0x130
  float yaw;            // +0x134
  uint32_t connected;   // +0x138 (not saved)
};

// The journal's pad ("pad", 8 bytes).
struct entitySceneControlPinataJournalPad_s {
  Ptr<pad::padInfo_s> info;
  float timer;
};

// The journal avatar ("avatar", 36 bytes): its tag, the avatar once spawned and where it goes.
struct entitySceneControlPinataJournalAvatar_s {
  int32_t tag;
  Ptr<avatar::avatarInst_s> inst;
  ml::mlVec pos;
  ml::mlRot_s rot;
  float scale;
};

// The page scenes ("page", 12 bytes of xui handles, -1 for none): the open page, the one waiting for the page turn to
// end and the one to destroy on the next tick.
struct entitySceneControlPinataJournalPageScenes_s {
  uint32_t current;
  uint32_t previous;
  uint32_t toDestroy;
};

// entitySceneControlPinataJournalInst_s: the journal controller.
struct entitySceneControlPinataJournalInst_s {
  scene::sceneControlObjInst_s base;
  int32_t mode;                                     // +0xA0 1 to 5: what the journal avatar is doing ("mode")
  float timer;                                      // +0xA4
  Ptr<void> ui;                                     // +0xA8 the navigation scene's ui object (+480 its open scene)
  entitySceneControlPinataJournalCamera_s cam;      // +0xAC
  entitySceneControlPinataJournalPad_s pad;         // +0x13C
  entitySceneControlPinataJournalAvatar_s avatar;   // +0x144
  entitySceneControlPinataJournalPageScenes_s page; // +0x168
  ds::dsList2_s history;                            // +0x174 of entitySceneControlPinataJournalPage_s, 20 at most
  Ptr<void> backdrop;                               // +0x188 the backdrop's texture (a db::dbTexture_s), kept open
  float backdropTiles;                              // +0x18C how often the backdrop repeats across the screen
  uint8_t photos[obj::kAidSize];                    // +0x190 the photos' asset id
  uint32_t mateCamera;                              // +0x198 the mate dance camera's handle
  uint32_t cutsceneCamera;                          // +0x19C the cutscene camera's handle
};

// entitySceneControlPinataJournalParams_s: what a journal is built from (336 bytes on the guest).
struct entitySceneControlPinataJournalParams_s {
  scene::sceneControlObjParams_s base;
  ml::mlVec camPos;                // +0xD0
  float camPitch;                  // +0xDC
  float camYaw;                    // +0xE0
  int32_t avatarTag;               // +0xE4
  ml::mlVec avatarPos;             // +0xE8
  float avatarScale;               // +0xF4
  ml::mlRot_s avatarRot;           // +0xF8
  uint8_t unknown_104[4];
  uint8_t journalAid[obj::kAidSize];  // +0x108 the backdrop's texture asset
  float time;                      // +0x110 how often the backdrop repeats across the screen
  uint8_t unknown_114[52];
  uint8_t photosAid[obj::kAidSize];   // +0x148
};

// objMsgId_PinataJournal_OpenPage (686, 36 bytes): the page of a kind to turn to and what it shows.
struct entitySceneControlPinataJournalMsgOpenPage_s {
  obj::objMsg_s header;
  uint32_t kind;                     // +0x04
  uint32_t item;                     // +0x08 the menu's item or a list's content
  uint32_t layout12;                 // +0x0C
  uint32_t layout16;                 // +0x10
  Ptr<avatar::avatarInst_s> avatar;  // +0x14 an entry page's avatar
  uint32_t index;                    // +0x18 an entry page's tag, an indexed list's second index
  uint32_t topItem;                  // +0x1C
  uint32_t scroll;                   // +0x20 a scroll, or an entry page's layout
};

// objMsgId_PinataJournal_NavigateBack (689, 16 bytes): back a page, or all the way, and the answer (1: the journal
// closed).
struct entitySceneControlPinataJournalMsgNavigateBack_s {
  obj::objMsg_s header;
  uint32_t all;
  uint32_t sameKind;
  uint32_t closed;
};

// objMsgId_Pinata_UiProposeAlertsBarSwitch (660, 16 bytes): the journal answers no (+12).
struct entitySceneControlPinataJournalMsgProposeSwitch_s {
  obj::objMsg_s header;
  uint8_t unknown_04[8];
  uint32_t allowed;
};

// objMsgId_PinataJournal_ShowIntro (693, 8 bytes): a first sighting of a tag.
struct entitySceneControlPinataJournalMsgShowIntro_s {
  obj::objMsg_s header;
  int32_t tag;
};

// objMsgId_PinataJournal_ShowMateDance (694, 12 bytes): the tag whose mate dance shows and the hybrid flag, as the
// journal entry sends it (JournalOpenVideoMsg_s, ui_xui_ingame_journal_entry.cpp).
struct entitySceneControlPinataJournalMsgShowMateDance_s {
  obj::objMsg_s header;
  int32_t tag;      // +0x04
  uint32_t hybrid;  // +0x08
};

// objMsgId_PinataJournal_BackToGardenAndSelectAvatar (695, 8 bytes).
struct entitySceneControlPinataJournalMsgBackToGarden_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> avatar;
};

// The bytes of a first sighting's cue name and the cutscene's bundle (uiGameGetFirstSightingCutscene).
inline constexpr uint32_t kJournalCueSize = 128;
inline constexpr uint32_t kJournalCutsceneSize = 8;

// objMsgId_PinataJournal_ShowCutscene (696, 144 bytes): a cutscene and its audio cue.
struct entitySceneControlPinataJournalMsgShowCutscene_s {
  obj::objMsg_s header;
  uint8_t unknown_04[4];
  uint8_t cutscene[kJournalCutsceneSize];  // +0x08
  char cue[kJournalCueSize];               // +0x10
};

// objMsgId_UI_XuiSceneDestroying (243, 8 bytes): an xui scene going.
struct entitySceneControlPinataJournalMsgSceneDestroying_s {
  obj::objMsg_s header;
  Ptr<void> scene;
};

// objMsgId_Scene_AvatarRemoved (160, 12 bytes).
struct entitySceneControlPinataJournalMsgAvatarRemoved_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> avatar;
  uint8_t unknown_08[4];
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entitySceneControlPinataJournalPage_s) == 60 && offsetof(entitySceneControlPinataJournalPage_s, avatar) == 0x18 && offsetof(entitySceneControlPinataJournalPage_s, enable) == 0x38);
static_assert(sizeof(entitySceneControlPinataJournalCamera_s) == 144 && sizeof(entitySceneControlPinataJournalAvatar_s) == 36);
static_assert(sizeof(entitySceneControlPinataJournalInst_s) == 416 && offsetof(entitySceneControlPinataJournalInst_s, cam) == 0xAC && offsetof(entitySceneControlPinataJournalInst_s, pad) == 0x13C);
static_assert(offsetof(entitySceneControlPinataJournalInst_s, avatar) == 0x144 && offsetof(entitySceneControlPinataJournalInst_s, page) == 0x168 && offsetof(entitySceneControlPinataJournalInst_s, history) == 0x174);
static_assert(offsetof(entitySceneControlPinataJournalInst_s, backdrop) == 0x188 && offsetof(entitySceneControlPinataJournalInst_s, photos) == 0x190 && offsetof(entitySceneControlPinataJournalInst_s, cutsceneCamera) == 0x19C);
static_assert(sizeof(entitySceneControlPinataJournalParams_s) == 336 && offsetof(entitySceneControlPinataJournalParams_s, avatarTag) == 0xE4 && offsetof(entitySceneControlPinataJournalParams_s, journalAid) == 0x108);
static_assert(offsetof(entitySceneControlPinataJournalParams_s, photosAid) == 0x148);
static_assert(sizeof(entitySceneControlPinataJournalMsgOpenPage_s) == 36 && sizeof(entitySceneControlPinataJournalMsgShowCutscene_s) == 144);
#endif

}  // namespace detip::native::entity::scenecontrol
