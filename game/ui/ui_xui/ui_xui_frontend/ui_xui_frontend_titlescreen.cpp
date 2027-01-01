// ui_xui_frontend_titlescreen, native: TitleScreen, the front end's title screen: it waits for a press of start (the
// attract sequence playing when left idle), takes the pressing user (a guest under the default player name when they
// have no live group), activates the profile and completes once it loaded.

#include <cstdint>

#include "core/native.h"
#include "game/app/app.h"
#include "game/cheats/cheats_cutscenes.h"
#include "game/cursor/cursor.h"
#include "game/debug/debug_load_garden.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/scene/scene_access.h"
#include "game/scene/scene_pinata.h"
#include "game/support/support_pinata_msg.h"
#include "game/ui/ui_game.h"
#include "game/ui/ui_loctext.h"
#include "game/ui/ui_system_types.h"
#include "game/ui/ui_xui/ui_xui_frontend/ui_xui_frontend_support.h"

namespace detip::native::ui {

namespace {

constexpr int32_t kTagFrontend = 127;    // the pinata tag whose use lets the title screen run its attract sequence
constexpr uint32_t kSceneAttract = 140;  // the scene opened when the title screen is left idle
constexpr float kNoIdle = -1.0f;         // 0x820F5ABC: the idle countdown is off
constexpr uint32_t kNoHandle = 0xFFFFFFFFu;
constexpr uint8_t kAnyUser = 0xFF;
constexpr uint32_t kFirstUser = 0;
constexpr uint32_t kGuideBladeSignIn = 8;       // the guide's sign in blade is up
constexpr int32_t kProfileIdle = 0;             // the profile's modes the title screen waits for
constexpr int32_t kProfileLoaded = 14;

// The panes of the sign in blade by the live module's pad (0x82BF1544: 1, 2 and 4; a pad of 3 reads the four bytes
// after the table, the start of "aid_movi...").
constexpr uint32_t kLogonPanes[] = {1, 2, 4, 0x6169645Fu};

constexpr const char16_t* kFormatPress = u"Press %hs";       // 0x8214CB78
constexpr const char* kTextStart = "Start";                  // 0x8212AE0C
constexpr const char* kDefaultPlayerRef = "defaultplayername";  // 0x8214CB8C
constexpr const char* kLocTextGroup = "gardener";            // 0x8214CBA0
constexpr const char* kLocTextName = "name";                 // 0x82116134
constexpr const char16_t* kGardener = u"Gardener";           // 0x8214CBAC, when there is no text

uiXuiScene_s* SceneOf(uiTitleScreen_s* self) {
  return &self->base.scene;
}

// The first cursor of the garden the scene's system shows (the pinata workspace's ui game block), null without one.
cursor::cursorInst_s* GardenCursor(uiTitleScreen_s* self) {
  app::appScene_s* scene = self->base.scene.system->scene;
  if (scene == nullptr) {
    return nullptr;
  }
  // Stage 1 adds 2280 to the pinata workspace's address and tests the sum, which only fails for a workspace at -2280;
  // natively a scene without a pinata workspace has no cursor.
  scene::scenePinata_s* pinata = app::appSceneGetPinata(scene);
  return pinata != nullptr ? scene::scenePinataGetUiGameCursor(pinata, 0) : nullptr;
}

const uiTitleScreenFuncs_s* FuncsOf(uiTitleScreen_s* self) {
  return reinterpret_cast<const uiTitleScreenFuncs_s*>(self->base.scene.vtable.get());
}

}  // namespace

// vtbl_TitleScreen (0x8214CBC0): XuiClass_Scene_Pinata's with the title screen's message map, init, tick, open show,
// press and game message handler, and the shared do nothing completion (+0x9C).
const uiTitleScreenFuncs_s* TitleScreenGetFuncs() {
  static const uiTitleScreenFuncs_s* const table = [] {
    uiTitleScreenFuncs_s* funcs = FrontendNewFuncs<uiTitleScreenFuncs_s>();
    funcs->scene.impl.dispatchMessageMap = TitleScreen__DispatchMessageMap;
    funcs->scene.onInit = +[](uiXuiScene_s* scene, [[maybe_unused]] void* init) { return TitleScreen__OnInit(SceneAs<uiTitleScreen_s>(scene)); };
    funcs->scene.onTick = +[](uiXuiScene_s* scene, float seconds) { TitleScreen__OnTick(SceneAs<uiTitleScreen_s>(scene), seconds); };
    funcs->scene.onOpenStart = +[](uiXuiScene_s* scene) { TitleScreen__OnOpenShow(SceneAs<uiTitleScreen_s>(scene)); };
    funcs->scene.onNotifyPress = +[](uiXuiScene_s* scene, uiXuiHandle object, uint32_t key, uint32_t user) { return TitleScreen__OnPress(SceneAs<uiTitleScreen_s>(scene), object, key, user); };
    funcs->scene.gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { TitleScreen__GameMessageHandler(SceneAs<uiTitleScreen_s>(scene), msg); };
    funcs->onComplete = FrontendSlotZero;
    return funcs;
  }();
  return table;
}

// TitleScreen::CreateInstance(hObj, out): a new title screen; only the title screen's own fields are set (the scene
// part is not constructed, as in stage 1). kXuiOk, or kXuiOutOfMemory.
int32_t TitleScreen__CreateInstance(uiXuiHandle object, void** out) {
  uiTitleScreen_s* scene = AllocInstance<uiTitleScreen_s>(out);
  if (scene == nullptr) {
    return kXuiOutOfMemory;
  }
  scene->base.scene.handle = 0;
  scene->base.scene.vtable = &TitleScreenGetFuncs()->scene;
  scene->button = 0;
  scene->mode = kTitleModeNone;
  scene->idle = AttractSequenceGetParams()->idleTime;
  scene->attractScene = kNoHandle;
  scene->unknown_1E8 = kNoHandle;
  scene->pressed = 0;
  scene->base.scene.handle = object;
  *out = scene;
  return kXuiOk;
}
DETIP_NATIVE(sub_825CD730, TitleScreen__CreateInstance);

// TitleScreen::OnInit(this): the press start button found, its text "Press Start" and its press key start. Returns 1.
uint32_t TitleScreen__OnInit(uiTitleScreen_s* self) {
  self->pressed = 0;
  uiXuiElementGetChildById(SceneOf(self)->handle, u"button_PressStart", &self->button);  // 0x8214C294
  uiXuiButton_s* button = FrontendButtonObject(self->button);
  char16_t* text = uiTextBuffer();
  text[0] = 0;
  gl::glStringUnicodePrintf(text, kUiTextBufferSize, kFormatPress, kTextStart);
  uiSetText(button->impl.handle, text);
  XuiClass_Button_c__SetPressKey(button, kFrontendKeyStart);
  return 1;
}
DETIP_NATIVE(sub_825CD7C8, TitleScreen__OnInit);

// TitleScreen::OnOpenShow(this): no attract sequence, the idle time restarted and mode 1 set, then the scene's open
// show.
void TitleScreen__OnOpenShow(uiTitleScreen_s* self) {
  self->attractScene = kNoHandle;
  self->idle = AttractSequenceGetParams()->idleTime;
  TitleScreen__SetMode(self, kTitleModeWaitPress);
  XuiClass_Scene__OnOpenShow(SceneOf(self));
}
DETIP_NATIVE(sub_825CDB80, TitleScreen__OnOpenShow);

// TitleScreen::GameMessageHandler(this, msg) (name proposed): a press (135) noted, then the pinata scene's handling.
void TitleScreen__GameMessageHandler(uiTitleScreen_s* self, obj::objMsg_s* msg) {
  if (msg->id == kFrontendMsgPress) {
    self->pressed = 1;
  }
  XuiClass_Scene_Pinata__GameMessageHandler(&self->base, msg);
}
DETIP_NATIVE(sub_825CDBD0, TitleScreen__GameMessageHandler);

// TitleScreen::OnPress(this, button, key, user): while waiting for a press (mode 1) the idle countdown restarts; a press
// of the start button takes that user: the garden's cursor goes to them, a user signed in with the +4 word of their
// group set is dropped from it, a user with no group joins as a guest under the default player name, then mode 3.
// Returns 1.
uint32_t TitleScreen__OnPress(uiTitleScreen_s* self, uiXuiHandle button, [[maybe_unused]] uint32_t key, uint32_t user) {
  if (self->mode != kTitleModeWaitPress) {
    return 1;
  }
  const uiXuiHandle pressButton = self->button;
  self->idle = AttractSequenceGetParams()->idleTime;
  if (button != pressButton) {
    return 1;
  }
  self->user = user;
  cursor::cursorInst_s* cursor = GardenCursor(self);
  if (cursor != nullptr) {
    cursor::cursorInstSetController(cursor, user);
  }
  if (live::liveUserGroupIsSignedIn(user) != 0 && live::liveUserGroupGetUserWord4(user) != 0) {
    live::meLiveUserGroupRemoveUser(user);
  }
  uint32_t guestUser = 0;
  if (live::liveUserGroupIsSignedIn(user) == 0) {
    uint8_t aid[8];
    const char16_t* name = kGardener;
    if (game::gameAssetRefGetAid(kDefaultPlayerRef, aid) != 0) {
      name = uiLocTextGetTextById(aid, kLocTextGroup, kLocTextName);
    }
    live::meLiveUserGroupAddUser(self->user, name);
    guestUser = 1;
  }
  self->guestUser = guestUser;
  TitleScreen__SetMode(self, kTitleModeProfile);
  return 1;
}
DETIP_NATIVE(sub_825CD878, TitleScreen__OnPress);

// TitleScreen::OnTick(this, seconds): mode 1 (once the front end tag is usable) counts the idle time down and opens the
// attract sequence when it runs out before a press; mode 2 waits for the guide's sign in blade to close, then takes the
// signed in user (or a guest) to mode 3; mode 3 waits for the profile: loaded goes to mode 4, idle back to mode 1.
void TitleScreen__OnTick(uiTitleScreen_s* self, float seconds) {
  if (cheats::cheatsNoAttractMovie()) {  // native only: the cheat No Title Screen Movie (game/cheats)
    self->idle = kNoIdle;
  }
  const int32_t mode = self->mode;
  if (mode == kTitleModeWaitPress) {
    if (support::supportPinataTagIsUsable(kTagFrontend) == 0) {
      return;
    }
    if (debug::debugLoadGardenTakeTitle()) {  // native only: a garden is to be opened by itself
      TitleScreen__OnPress(self, self->button, kFrontendKeyStart, kFirstUser);
      return;
    }
    const float idle = self->idle;
    if (idle == kNoIdle) {
      return;
    }
    self->idle = idle - seconds;
    if (self->idle > 0.0f || self->pressed != 0) {
      return;
    }
    // The attract sequence's create block: any user, its init data, the scene's owner and the scene to nest in. The init
    // data (the original's frame from +0x70) names no video, so one is picked; the sequence counts as paused (timed up
    // at once) and skippable, and has no front end control (the title screen's pressed word, 0 on this path).
    uiAttractSequenceInit_s data = {};
    data.aid[0] = 0;
    data.paused = 1;
    data.skippable = 1;
    data.control = nullptr;
    uiXuiSceneCreateInit_s init = {};
    init.user = kAnyUser;
    init.data = &data;
    init.owner = self->base.scene.owner;
    init.parent = self->base.scene.id;
    init.rendersToTexture = 0;
    uiXuiHandle created = 0;
    const uint32_t scene = XuiSystem_c__CreateScene(self->base.scene.system, kSceneAttract, &created, &init, 0, 0);
    self->attractScene = scene;
    XuiClass_Scene__NavigateToScene(SceneOf(self), scene);
    self->idle = kNoIdle;
    return;
  }
  if (mode == kTitleModeSignIn) {
    if ((app::appMainGuideGetActiveBlades() & kGuideBladeSignIn) != 0) {
      return;
    }
    self->guestUser = 0;
    if (live::liveUserGroupGetAnySignedIn() == 0) {
      self->guestUser = 1;
      TitleScreen__SetMode(self, kTitleModeProfile);
      return;
    }
    self->user = live::liveUserGroupGetFirstUser();
    cursor::cursorInst_s* cursor = GardenCursor(self);
    if (cursor != nullptr) {
      cursor::cursorInstSetController(cursor, live::liveUserGroupGetFirstUser());
    }
    TitleScreen__SetMode(self, kTitleModeProfile);
    return;
  }
  if (mode == kTitleModeProfile) {
    const int32_t profile = game::gameProfileGetMode();
    if (profile == kProfileLoaded) {
      TitleScreen__SetMode(self, kTitleModeComplete);
    } else if (profile == kProfileIdle) {
      TitleScreen__SetMode(self, kTitleModeWaitPress);
    }
  }
}
DETIP_NATIVE(sub_825CD9A8, TitleScreen__OnTick);

// TitleScreen::SetMode(this, mode): 1 waits for a press (the idle countdown restarted and, before any press, a running
// profile reset), 2 runs the guide's sign in for the live module's pad and keeps the users signed in, 3 makes the
// chosen user the ui's and the first live user (none without a group) and activates the profile (loading the save
// unless the user is a guest, never while the front end tag is not usable), 4 completes (the vtable's +0x9C).
void TitleScreen__SetMode(uiTitleScreen_s* self, int32_t mode) {
  self->mode = mode;
  switch (mode) {
    case kTitleModeWaitPress:
      self->idle = AttractSequenceGetParams()->idleTime;
      if (self->pressed == 0 && game::gameProfileGetMode() != 0) {
        game::meGameProfileSetMode(0);
      }
      break;
    case kTitleModeSignIn:
      app::appMainGuideRunLogon(kLogonPanes[live::liveMainWorkspaceGetPad()]);
      self->signedInMask = live::liveUserGroupGetSignedInMask(0);
      break;
    case kTitleModeProfile: {
      const uint32_t user = self->user;
      const int32_t group = live::liveUserGroupIsSignedIn(user);
      uiSystemGetInst()->user = user;
      live::liveUserGroupSetFirstUser(group == 0 ? kNoHandle : user);
      if (support::supportPinataTagIsUsable(kTagFrontend) == 0) {
        game::gameProfileActivate(1, 0);
      } else {
        game::gameProfileActivate(1, self->guestUser == 0 ? 1u : 0u);
      }
      break;
    }
    case kTitleModeComplete:
      FuncsOf(self)->onComplete(self);
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_825CDBE8, TitleScreen__SetMode);

}  // namespace detip::native::ui
