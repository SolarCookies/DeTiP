// ui_xui_class_pinata_gamertag, native: XuiClassPinataGamerTag, a player's gamer tag plate: name, label, rank, tool and
// the list button of the player's slot.

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/player/player.h"
#include "game/support/support_pinata_label.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_views.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_views_pending.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kTutorialRank = 9999;   // the rank the tutorial player shows in the just for fun mode
constexpr uint32_t kLiveSession = 101;     // the session the gamer tags show
constexpr int32_t kSceneLobby = 106;       // the scene whose tags hide their rank
constexpr uint32_t kListButtons = 4;
constexpr uint32_t kNoState = 0xFFFFFFFFu;

// The list buttons of the background, one per user.
constexpr const char16_t* kListButtonNames[kListButtons] = {u"ListButton", u"ListButton1", u"ListButton2", u"ListButton3"};

// The tag's visual, attached first when the control has none yet.
uiXuiHandle TagVisual(uiXuiGamerTag_s* self) {
  uiXuiHandle visual = 0;
  if (uiXuiControlGetVisual(self->impl.handle, &visual) < 0) {
    CXuiControl__AttachVisual(&self->impl.handle);
    uiXuiControlGetVisual(self->impl.handle, &visual);
  }
  return visual;
}

// Whether the class `xuiClass` is `wanted` or derives from it.
bool ClassIs(const uiXuiClass_s* xuiClass, const uiXuiClass_s* wanted) {
  for (const uiXuiClass_s* current = xuiClass;; current = uiXuiClassGetBase(current)) {
    if (current == wanted) {
      return true;
    }
    if (current == nullptr) {
      return false;
    }
  }
}

}  // namespace

// XuiClassPinataGamerTag::DispatchMessageMap(this, msg): XM_INIT; S_OK for the rest.
int32_t XuiClassPinataGamerTag__DispatchMessageMap(void* instance, uiXuiMessage_s* msg) {
  uiXuiGamerTag_s* self = static_cast<uiXuiGamerTag_s*>(instance);
  if (msg->id == kXmInit) {
    return XuiClassPinataGamerTag___MeOnInit(self, msg->data.get(), &msg->handled);
  }
  return kXuiOk;
}
DETIP_NATIVE(sub_825BC5F8, XuiClassPinataGamerTag__DispatchMessageMap);

// XuiClassPinataGamerTag::vector_deleting_dtor(this, flags): freed when bit 0 of flags is set. Returns this.
void* XuiClassPinataGamerTag__vector_deleting_dtor(void* instance, uint32_t flags) {
  uiXuiGamerTag_s* self = static_cast<uiXuiGamerTag_s*>(instance);
  self->impl.vtable = &XuiClassPinataGamerTagGetFuncs()->impl;
  if ((flags & 1) != 0) {
    gl::glMemFree(self);
  }
  return self;
}
DETIP_NATIVE(sub_825BC618, XuiClassPinataGamerTag__vector_deleting_dtor);

// The list buttons of the tag (name proposed: XuiClassPinataGamerTag::_MeShowListButton)(this): of the background's
// four list buttons only the one of the tag's user is shown.
void XuiClassPinataGamerTag___MeShowListButton(uiXuiGamerTag_s* self) {
  uiXuiHandle background = 0;
  uiXuiHandle buttons[kListButtons] = {};
  const uiXuiHandle visual = TagVisual(self);
  uiXuiElementGetChildById(visual, u"background", &background);
  for (uint32_t index = 0; index < kListButtons; ++index) {
    uiXuiElementGetChildById(background, kListButtonNames[index], &buttons[index]);
  }
  for (int32_t index = 0; index < static_cast<int32_t>(kListButtons); ++index) {
    const int32_t user = self->user;
    XuiElementSetShow(buttons[index], user == index ? 1u : 0u);
  }
}
DETIP_NATIVE(sub_825BC9F8, XuiClassPinataGamerTag___MeShowListButton);

// XuiClassPinataGamerTag::SetShowTool(this, show): the player name element shown or hidden (always hidden while the
// rank is hidden). The original hands back what the show left in r3; the native show answers nothing.
void XuiClassPinataGamerTag__SetShowTool(uiXuiGamerTag_s* self, uint32_t show) {
  uiXuiHandle name = 0;
  const uiXuiHandle visual = TagVisual(self);
  uiXuiElementGetChildById(visual, u"playerName", &name);
  XuiElementSetShow(name, self->hideRank == 0 ? show : 0u);
}
DETIP_NATIVE(sub_825BCAF0, XuiClassPinataGamerTag__SetShowTool);

// XuiClassPinataGamerTag::SetRank(this): the rank of the tag's player as its text (9999 for the tutorial player in
// the just for fun mode), or the rank text hidden when the tag hides it.
void XuiClassPinataGamerTag__SetRank(uiXuiGamerTag_s* self) {
  player::playerInst_s* player = player::playerInstGetFromKey(static_cast<uint8_t>(self->user));
  if (player == nullptr) {
    return;
  }
  uint32_t rank;
  if (player::playerInstGetJustForFunFlag() != 0 && player::playerInstGetTutorialPlayer() == player) {
    rank = kTutorialRank;
  } else {
    rank = player->level;
  }
  if (self->hideRank != 0) {
    XuiElementSetShow(self->rankText, 0);
    return;
  }
  char16_t* buffer = uiTextBuffer();
  gl::glStringUnicodePrintf(buffer, kUiTextBufferSize, u"%u", rank);
  XuiTextElementSetText(&self->rankText, buffer);
}
DETIP_NATIVE(sub_825BCCA8, XuiClassPinataGamerTag__SetRank);

// XuiClassPinataGamerTag's tool icon (name proposed: XuiClassPinataGamerTag_meSetToolState)(this, state, force): on a
// change (or when forced) the visual's "none" (0), "limited" (1) and "tool" (2) elements show the state, all hidden
// while the rank is hidden. The state is kept.
void XuiClassPinataGamerTag_meSetToolState(uiXuiGamerTag_s* self, uint32_t state, uint32_t force) {
  if (state == self->toolState && force == 0) {
    return;
  }
  uiXuiHandle tool = 0;
  uiXuiHandle limited = 0;
  uiXuiHandle none = 0;
  const uiXuiHandle visual = TagVisual(self);
  uiXuiElementGetChildById(visual, u"tool", &tool);
  uiXuiElementGetChildById(visual, u"limited", &limited);
  uiXuiElementGetChildById(visual, u"none", &none);
  const auto shows = [&](uint32_t element) { return self->hideRank == 0 && state == element ? 1u : 0u; };
  XuiElementSetShow(none, shows(0));
  XuiElementSetShow(limited, shows(1));
  XuiElementSetShow(tool, shows(2));
  self->toolState = state;
}
DETIP_NATIVE(sub_825BCB70, XuiClassPinataGamerTag_meSetToolState);

// XuiClassPinataGamerTag::_MeOnInit(this, data, handled): the visual attached, the tool state forced to none, the
// rank shown and the plate's children found; the rank is hidden when the plate's scene is the lobby (scene 106). S_OK.
int32_t XuiClassPinataGamerTag___MeOnInit(uiXuiGamerTag_s* self, [[maybe_unused]] void* data, [[maybe_unused]] uint32_t* handled) {
  uiXuiHandle visual = 0;
  CXuiControl__AttachVisual(&self->impl.handle);
  uiXuiControlGetVisual(self->impl.handle, &visual);
  XuiClassPinataGamerTag_meSetToolState(self, kNoState, 1);
  uiXuiElementGetChildById(visual, u"rank", &self->rankText);
  XuiElementSetShow(self->rankText, 1);
  uiXuiElementGetChildById(visual, u"microphone", &self->microphone);
  uiXuiElementGetChildById(visual, u"soundwaves", &self->soundwaves);
  uiXuiElementGetChildById(visual, u"muted", &self->muted);
  uiXuiElementGetChildById(visual, u"privatechat", &self->privateChat);
  uiXuiElementGetChildById(visual, u"couch", &self->couch);
  uiXuiElementGetChildById(visual, u"rank_slide", &self->rankSlide);
  uiXuiHandle handle = 0;
  uiXuiElementGetParent(self->impl.handle, &handle);
  XuiClass_Scene___MeEnsureXuiClass_Scene();
  // XuiClass_Scene::GetObjectFromHandle, inlined: up the parents until one is a scene. Retail quirk: with no scene
  // among them the walk never ends.
  const uiXuiClass_s* sceneClass = uiXuiSceneClass();
  for (;;) {
    const uiXuiClass_s* handleClass = uiXuiHandleIsValid(handle) != 0 ? uiXuiGetObjectClass(handle) : nullptr;
    if (ClassIs(handleClass, sceneClass)) {
      break;
    }
    const uiXuiHandle child = handle;
    handle = 0;
    if (child == 0) {
      continue;
    }
    const uiXuiClass_s* elementClass = uiXuiElementClass();
    if (elementClass == nullptr) {
      continue;
    }
    const uiXuiHandle element = uiXuiDynamicCast(child, elementClass);
    if (element == 0) {
      continue;
    }
    void* elementObject = nullptr;
    if (uiXuiObjectFromHandle(element, &elementObject) < 0) {
      continue;
    }
    if (elementObject == nullptr) {
      continue;
    }
    uiXuiHandle parent = 0;
    uiXuiElementGetParent(element, &parent);
    if (parent != 0) {
      handle = uiXuiGetOuter(parent);
    }
  }
  uiXuiScene_s* scene = XuiClass_Scene__GetObjectFromHandle(handle);
  self->hideRank = scene->sceneId == kSceneLobby ? 1u : 0u;
  return kXuiOk;
}
DETIP_NATIVE(sub_825BC668, XuiClassPinataGamerTag___MeOnInit);

// XuiClassPinataGamerTag::DisplayGamerTag(this, user, keepName, session, label): the plate switched to another user:
// the player's label texture (the one given, else its own, or the session player's in a multiplayer game) as the image;
// unless the name is kept, the name from the live session's group (empty when unset), the rank, and the rank slide shown
// unless the rank is hidden. The couch icon is hidden and the user's list button shown.
void XuiClassPinataGamerTag__DisplayGamerTag(uiXuiGamerTag_s* self, uint32_t user, uint32_t keepName, uint32_t session, support::supportPinataLabel_s* label) {
  uiXuiHandle name = 0;
  if (static_cast<int8_t>(user) == self->user) {
    return;
  }
  self->user = static_cast<int8_t>(user);
  support::supportPinataLabel_s* texture = label;
  if (texture == nullptr) {
    const bool multiplayer = live::liveSessionInstIsMultiplayerGame(session) != 0;
    texture = support::supportPinataLabelGetPlayersLabelTexture(multiplayer ? user : 0xFFFFFFFFu);
  }
  if (texture != nullptr) {
    char16_t* buffer = uiTextBuffer();
    uiXuiTextureUrlWrite(buffer, kUiTextBufferSize, &texture->texture);
    CXuiModule__XuiControlSetImagePath(self->impl.handle, buffer);
  }
  if (keepName == 0) {
    const uiXuiHandle visual = TagVisual(self);
    uiXuiElementGetChildById(visual, u"playerName", &name);
    const char16_t* text = nullptr;
    if (live::liveSessionGroupUserIsSet(kLiveSession, user) != 0) {
      text = live::liveSessionGroupUserGetTag(kLiveSession, user);
    }
    XuiTextElementSetText(&name, text != nullptr ? text : u"");
    XuiClassPinataGamerTag__SetRank(self);
    XuiElementSetShow(self->rankSlide, self->hideRank == 0 ? 1u : 0u);
  }
  XuiElementSetShow(self->couch, 0);
  XuiClassPinataGamerTag___MeShowListButton(self);
}
DETIP_NATIVE(sub_825BC8A0, XuiClassPinataGamerTag__DisplayGamerTag);

const uiXuiElementFuncs_s* XuiClassPinataGamerTagGetFuncs() {
  static const uiXuiElementFuncs_s* const table = [] {
    uiXuiElementFuncs_s* funcs = New<uiXuiElementFuncs_s>();
    funcs->impl.objectProc = CXuiElementImplBase__ObjectProc;
    funcs->impl.dispatchMessageMap = XuiClassPinataGamerTag__DispatchMessageMap;
    funcs->deletingDestructor = XuiClassPinataGamerTag__vector_deleting_dtor;
    return funcs;
  }();
  return table;
}

}  // namespace detip::native::ui
