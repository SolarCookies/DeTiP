// ui_xui_ingame_competition_hud, native: CompetitionHud (scene 106), the hud of a pinata competition on top of the co-op
// hud: per player slot an A prompt, a second prompt and a review prompt (a button, its visual and a label), and a
// message popup (CompetitionHudMessage, scene 107) with the start labels ("ready", "set", "go").

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "core/native.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/loc/loc.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata_competition.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_views_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_support.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_competition/ui_xui_ingame_competition.h"
#include "game/video/video.h"
#include "ml/ml_scalar.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kKeyA = 22528;     // VK_PAD_A
constexpr uint32_t kKeyY = 22531;     // VK_PAD_Y
constexpr uint32_t kKeyBack = 22549;  // VK_PAD_BACK
constexpr uint32_t kKeyNone = 22608;  // the key a prompt is reset to
constexpr uint32_t kUserNever = 255;  // a button's user when it never enables

constexpr uint32_t kLabelReview = 7;
constexpr uint32_t kLabelCount = 8;

// The labels 1 to 8 (names in the hud's text group).
constexpr const char* kLabels[kLabelCount] = {"readyLabel", "setLabel", "goLabel", "showSelect", "showSkip", "showGamercard", "showReview", "showBack"};
constexpr const char* kTextGroup = "text";

constexpr uint32_t kTextChars = 2048;
constexpr uint32_t kMsgSlotLeft = 710;  // a player slot emptied: its slot after the id
constexpr uint32_t kSceneMessage = 107;
constexpr int32_t kModeRace = 1;

constexpr float kFadeRadius = 0.82f;      // 0x3F51EB85
constexpr float kLapDisplayDrop = 220.0f;
constexpr float kFadeEdge = 0.2f;         // 0x3E4CCCCD

// The gamer tag elements the hud shows and hides (read by offset on the guest): the competition's tag visual draws its
// microphone (+12) as the race prompt, its sound waves (+16) as the second prompt, its private chat icon (+20) as the
// position marker, its couch (+24) as the other box marker and its muted icon (+28) as the review prompt.
using TagElement = uiXuiHandle uiXuiGamerTag_s::*;
constexpr TagElement kTagRacePrompt = &uiXuiGamerTag_s::microphone;
constexpr TagElement kTagSecondPrompt = &uiXuiGamerTag_s::soundwaves;
constexpr TagElement kTagPositionMarker = &uiXuiGamerTag_s::privateChat;
constexpr TagElement kTagOtherBox = &uiXuiGamerTag_s::couch;
constexpr TagElement kTagReviewPrompt = &uiXuiGamerTag_s::muted;

uiXuiClassStatics_s g_hudClass;        // 0x83D1FAAC, 0x83D1FAA8
uiXuiClassStatics_s g_buttonClass;     // 0x83A5506C, 0x82C54BF4
uiXuiClassStatics_s g_gamerTagClass;   // 0x83D1F890, 0x83D1F88C

// The slot emptied message (710).
struct uiObjMsgSlot_s {
  obj::objMsg_s head;
  uint32_t slot;  // +4
};

uiXuiScenePinata_s* SceneOf(uiCompetitionHud_s* self) {
  return &self->coop.scene;
}

// The lobby slot of a competition player slot.
uiCompetitionLobbySlot_s* LobbySlot(uint32_t slot) {
  return CompetitionLobbyGetSlot(support::supportPinataCompetitionGetLobby(), slot);
}

// Whether a competition player slot has a player. (Retail reads through the lobby without testing it.)
bool SlotHasPlayer(uint32_t slot) {
  return CompetitionLobbySlotGetPlayer(LobbySlot(slot)) > -1;
}

// The label's text into the ui text buffer and onto the button, the button enabled and shown or neither.
void ShowPromptLabel(uiCompetitionHud_s* self, uiXuiButton_s* button, uint32_t label, uint32_t enable) {
  char16_t* text = uiTextBuffer();
  CompetitionHud__SetStartMessage(self, label, text, kTextChars);
  uiSetText(uiXuiButtonGetHandle(button), text);
  entity::XuiControlSetEnable(uiXuiButtonGetHandle(button), enable);
  XuiElementSetShow(uiXuiButtonGetHandle(button), enable);
}

// A prompt's button set to `key` with the visual of the key, unless it has it already.
void SetPromptKey(uiCompetitionHud_s* self, uiXuiButton_s* button, uiXuiHandle* visual, uint32_t key) {
  if (key == uiXuiButtonGetPressKey(button)) {
    return;
  }
  XuiClass_Button_c__SetPressKey(button, key);
  const char16_t* look = key == kKeyY ? u"comp_button_y" : key == kKeyBack ? u"comp_button_back" : u"comp_button_a";
  CompetitionHud___MeSetVisual(self, visual, look);
}

// A prompt's button object from its element (the button class ensured), given the reset key, hidden, and set to the
// slot's user.
uiXuiButton_s* InitPromptButton(uiXuiHandle element, uiCompetitionLobbySlot_s* gamer) {
  EnsureClass(g_buttonClass, u"XuiClass_Button_c", u"XuiButton");
  void* object = nullptr;
  uiXuiObjectFromHandle(element, &object);
  auto* button = static_cast<uiXuiButton_s*>(object);
  XuiClass_Button_c__SetPressKey(button, kKeyNone);
  XuiElementSetShow(uiXuiButtonGetHandle(button), 0);
  uiXuiButtonSetUser(button, CompetitionLobbySlotGetUser(gamer));
  return button;
}

// A slot's member connection in the competition session, null when the slot is empty or the member is not in.
// (Retail reads the members of no session at address 176; natively there is no member then.)
const live::liveConnection_s* SlotMember(uint32_t slot) {
  live::liveSessionInst_s* session = live::liveSessionsGetCurrent();
  if (session == nullptr) {
    return nullptr;
  }
  const live::liveConnection_s* member = live::liveSessionGroupGetConnection(live::liveSessionInstGetMembers(session), static_cast<int8_t>(slot));
  if (member == nullptr || (live::liveConnectionGetFlags(member) & 1) == 0) {
    return nullptr;
  }
  return member;
}

// An element shown or hidden when its handle is valid.
void ShowIfValid(uiXuiHandle handle, uint32_t show) {
  if (uiXuiHandleIsValid(handle) != 0) {
    XuiElementSetShow(handle, show);
  }
}

// vtbl_CompetitionHud: the pinata scene's table with the hud's init, tick, press and message handler, and the co-op
// hud's input lock pop and key up.
const uiXuiSceneFuncs_s* CompetitionHudVtable() {
  return ClassTable<uiXuiSceneFuncs_s>([](uiXuiSceneFuncs_s& table) {
    table = *XuiClass_Scene_PinataGetFuncs();
    table.onInit = +[](uiXuiScene_s* scene, void* init) { return CompetitionHud__OnInit(SceneAs<uiCompetitionHud_s>(scene), static_cast<uiCompetitionHudInit_s*>(init)); };
    table.onDestroy = +[](uiXuiScene_s* scene) { CoOpHud__MePopInputLock(SceneAs<uiCoOpHud_s>(scene)); };
    table.onTick = +[](uiXuiScene_s* scene, float seconds) { CompetitionHud__OnTick(SceneAs<uiCompetitionHud_s>(scene), seconds); };
    table.onNotifyPress = +[](uiXuiScene_s* scene, uiXuiHandle control, uint32_t key, uint32_t user) { return CompetitionHud__OnPress(SceneAs<uiCompetitionHud_s>(scene), control, key, user); };
    table.onNotifyKeyUp = +[](uiXuiScene_s* scene, uiXuiHandle control, uint32_t, uint32_t) { return CoOpHud__OnPress(SceneAs<uiCoOpHud_s>(scene), control); };
    table.gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { CompetitionHud__GameMessageHandler(SceneAs<uiCompetitionHud_s>(scene), msg); };
  });
}

}  // namespace

// CompetitionHud::CreateInstance(hObj, out): a new competition hud (scene 106) with no prompts or popup. kXuiOk, or
// kXuiOutOfMemory.
int32_t CompetitionHud__CreateInstance(uiXuiHandle object, void** out) {
  return CreateSceneInstance<uiCompetitionHud_s>(object, out, 106, CompetitionHudVtable(), [](uiCompetitionHud_s* hud) {
    hud->coop.cursor.buttonUp = 0;
    hud->coop.cursor.buttonDown = 0;
    hud->coop.cursor.icon = 0;
    for (uint32_t slot = 0; slot < kCompetitionHudSlots; ++slot) {
      hud->promptVisuals[slot] = 0;
      hud->secondVisuals[slot] = 0;
      hud->reviewVisuals[slot] = 0;
      hud->meters[slot] = 0;
    }
    for (auto& pips : hud->ammo) {
      for (uiXuiHandle& pip : pips) {
        pip = 0;
      }
    }
    hud->lapDisplay = 0;
    hud->lapCurrent = 0;
    hud->lapMax = 0;
  });
}
DETIP_NATIVE(sub_825E9560, CompetitionHud__CreateInstance);

// CompetitionHudMessage::CreateInstance(hObj, out): a plain pinata scene (scene 107) for the message popup.
int32_t CompetitionHudMessage__CreateInstance(uiXuiHandle object, void** out) {
  return CreateSceneInstance<uiXuiScenePinata_s>(object, out, kSceneMessage, XuiClass_Scene_PinataGetFuncs());
}
DETIP_NATIVE(sub_825E9648, CompetitionHudMessage__CreateInstance);

// CompetitionHud::OnInit(this, init): the co-op hud set up, then per player slot its meter (a speedometer with ammo pips
// in a race, else a points meter), its three prompt buttons (reset, hidden, for the slot's user) and its fade circle
// round the meter; the lap display dropped 220 below its place on a 4:3 screen and shown in a race. Returns 1.
uint32_t CompetitionHud__OnInit(uiCompetitionHud_s* self, uiCompetitionHudInit_s* init) {
  uiXuiHandle ammo = 0;
  CoOpHud__OnInit(&self->coop, init);
  self->pressed = init->pressed;
  uiCompetitionLobby_s* lobby = support::supportPinataCompetitionGetLobby();
  self->mode = init->mode;
  self->startLight = 0;
  self->message = nullptr;
  char16_t* text = uiTextBuffer();
  const uiXuiHandle handle = self->coop.scene.scene.handle;
  for (uint32_t number = 1; number <= kCompetitionHudSlots; ++number) {
    const uint32_t slot = number - 1;
    uiXuiHandle* meter = &self->meters[slot];
    gl::glStringUnicodePrintf(text, kTextChars, u"pFactorMeter%i", number);
    uiXuiElementGetChildById(self->coop.scene.scene.handle, text, meter);
    gl::glStringUnicodePrintf(text, kTextChars, u"ammo%i", number);
    uiXuiElementGetChildById(self->coop.scene.scene.handle, text, &ammo);
    const int32_t mode = self->mode;
    if (mode == kModeRace) {
      gl::glStringUnicodePrintf(text, kTextChars, u"comp_race_speedometer%i", number);
      CompetitionHud___MeSetVisual(self, meter, text);
      const uiXuiHandle pips = ammo;
      XuiElementSetShow(pips, 1);
      for (uint32_t pip = 0; pip < kCompetitionHudAmmo; ++pip) {
        gl::glStringUnicodePrintf(text, kTextChars, u"%i", pip);
        uiXuiElementGetChildById(pips, text, &self->ammo[slot][pip]);
        XuiElementSetShow(self->ammo[slot][pip], 0);
      }
    } else if (static_cast<uint32_t>(mode) < static_cast<uint32_t>(kModeRace)) {
      gl::glStringUnicodePrintf(text, kTextChars, u"comp_race_pointsmeter%i", number);
      CompetitionHud___MeSetVisual(self, meter, text);
      XuiElementSetShow(ammo, 0);
    }
    XuiElementSetShow(*meter, 1);
    CXuiSlider__SetValue(meter, 0);
    uiCompetitionLobbySlot_s* gamer = CompetitionLobbyGetSlot(lobby, slot);
    gl::glStringUnicodePrintf(text, kTextChars, u"button%i", number);
    uiXuiElementGetChildById(handle, text, &self->promptVisuals[slot]);
    self->promptButtons[slot] = InitPromptButton(self->promptVisuals[slot], gamer);
    gl::glStringUnicodePrintf(text, kTextChars, u"gamerCardButton%i", number);
    uiXuiElementGetChildById(handle, text, &self->secondVisuals[slot]);
    self->secondButtons[slot] = InitPromptButton(self->secondVisuals[slot], gamer);
    gl::glStringUnicodePrintf(text, kTextChars, u"playerReviewButton%i", number);
    uiXuiElementGetChildById(handle, text, &self->reviewVisuals[slot]);
    self->reviewButtons[slot] = InitPromptButton(self->reviewVisuals[slot], gamer);
    float width = 0.0f;
    float height = 0.0f;
    ml::mlMtx44 transform;
    uiXuiElementGetBounds(*meter, &width, &height);
    CXuiControl__SetText(meter, &transform);
    const float half = std::max(height, width) * 0.5f;
    const float radius = half * kFadeRadius;
    uiCompetitionHudFade_s& fade = self->fades[slot];
    fade.radius = radius;
    const float x = (half - radius) + transform.m[3][0];
    transform.m[3][0] = x;
    const float y = (half - radius) + transform.m[3][1];
    transform.m[3][1] = y;
    fade.x = radius + x;
    fade.y = radius + y;
    fade.opacity = 1.0f;
    fade.unknown_04 = 0;
  }
  uiXuiElementGetChildById(self->coop.scene.scene.handle, u"lapDisplay", &self->lapDisplay);
  if (video::videoMainGetWideScreen() == 0) {
    // The display's position, dropped. Retail quirk: without an element object the position is the stale frame's;
    // natively it is zero.
    ml::mlVec position{};
    if (ElementObjectOfClass(self->lapDisplay, uiXuiElementClass()) != nullptr) {
      uiXuiElementGetPosition(self->lapDisplay, &position);
    }
    position.y += kLapDisplayDrop;
    uiXuiElementSetPosition(self->lapDisplay, &position);
  }
  const uiXuiHandle display = self->lapDisplay;
  if (self->mode == kModeRace) {
    uiXuiElementGetChildById(display, u"lapCurrent", &self->lapCurrent);
    uiXuiElementGetChildById(self->lapDisplay, u"lapMax", &self->lapMax);
    XuiElementSetShow(self->lapDisplay, 1);
  } else {
    XuiElementSetShow(display, 0);
  }
  self->coop.scene.scene.takesFocus = 1;
  return 1;
}
DETIP_NATIVE(sub_825E96C0, CompetitionHud__OnInit);

// CompetitionHud::OnTick(this, seconds): each slot's gamer tag brought up to date with its live session member: a member
// shows its gamer tag and, for a racer, its race prompts (hidden for another box's racer, the position marker when
// placed) or, in a show, its show prompts by the member's state; an empty slot shows its slot label. In a race each
// slot's meter, tag and pips fade back in.
void CompetitionHud__OnTick(uiCompetitionHud_s* self, float seconds) {
  for (uint32_t slot = 0; slot < kCompetitionHudSlots; ++slot) {
    const live::liveConnection_s* member = SlotMember(slot);
    if (member == nullptr) {
      uiXuiGamerTag_s* tag = self->coop.tags[slot];
      if (uiXuiElementIsShown(tag->impl.handle) != 0) {
        continue;
      }
      XuiElementSetShow(self->coop.tags[slot]->impl.handle, 1);
      uiCompetitionLobby_s* lobby = support::supportPinataCompetitionGetLobby();
      uiXuiGamerTag_s* shown = self->coop.tags[slot];
      if (lobby == nullptr) {
        continue;
      }
      shown->user = static_cast<int8_t>(slot);
      const void* texture = CompetitionLobby_meSlotLabelTexture(lobby, static_cast<int32_t>(slot));
      uiXuiSystemControlSetTexture_Obj(shown->impl.handle, texture);
      XuiElementSetShow(shown->*kTagOtherBox, 0);
      XuiClassPinataGamerTag___MeShowListButton(shown);
      continue;
    }
    uint32_t otherBox = 0;
    if (uiXuiElementIsShown(self->coop.tags[slot]->impl.handle) == 0) {
      XuiElementSetShow(self->coop.tags[slot]->impl.handle, 1);
      uiCompetitionLobby_s* lobby = support::supportPinataCompetitionGetLobby();
      support::supportPinataLabel_s* label = nullptr;
      if (lobby != nullptr) {
        label = CompetitionLobbySlotGetGamerTagData(CompetitionLobbyGetSlot(lobby, slot));
      }
      XuiClassPinataGamerTag__DisplayGamerTag(self->coop.tags[slot], slot, 0, 1, label);
    }
    uiXuiGamerTag_s* tag = self->coop.tags[slot];
    const uint32_t flags = live::liveConnectionGetFlags(member);
    if ((flags & 2) != 0) {
      if (live::liveConnectionGetUser(member) != uiSystemInstGetLocalUser()) {
        otherBox = 1;
      }
      if (live::liveConnectionGetRaceFinished(member) != 0) {
        XuiElementSetShow(tag->*kTagRacePrompt, 0);
        XuiElementSetShow(self->coop.tags[slot]->*kTagSecondPrompt, 0);
        const uint32_t show = live::liveConnectionGetRaceFinished(member) != 0 && live::liveConnectionGetRacing(member) != 0 ? 1u : 0u;
        ShowIfValid(self->coop.tags[slot]->*kTagPositionMarker, show);
      } else {
        ShowIfValid(tag->*kTagPositionMarker, 0);
        XuiElementSetShow(self->coop.tags[slot]->*kTagRacePrompt, otherBox != 0 ? 0u : live::liveConnectionGetRacing(member));
        const uint32_t show = otherBox == 0 && live::liveConnectionGetRaceSpeed(member) > 0.0f && live::liveConnectionGetRacing(member) != 0 ? 1u : 0u;
        XuiElementSetShow(self->coop.tags[slot]->*kTagSecondPrompt, show);
      }
    } else if ((live::liveConnectionGetShowFlags(member) & 1) != 0) {
      if (live::liveConnectionGetShowDone(member) != 0) {
        XuiElementSetShow(tag->*kTagRacePrompt, 0);
        XuiElementSetShow(self->coop.tags[slot]->*kTagSecondPrompt, 0);
        XuiElementSetShow(self->coop.tags[slot]->*kTagReviewPrompt, 0);
        const uint32_t show = live::liveConnectionGetShowDone(member) != 0 && live::liveConnectionGetShowActive(member) != 0 ? 1u : 0u;
        ShowIfValid(self->coop.tags[slot]->*kTagPositionMarker, show);
      } else {
        const uint32_t user = static_cast<uint32_t>(live::liveUserGroupGetDefault());
        const uint32_t judged = live::liveConnectionGetShowJudged(member, user) != 0 || live::liveConnectionGetShowReviewed(member, user) != 0 ? 1u : 0u;
        ShowIfValid(tag->*kTagPositionMarker, 0);
        XuiElementSetShow(self->coop.tags[slot]->*kTagRacePrompt, live::liveConnectionGetShowActive(member));
        XuiElementSetShow(self->coop.tags[slot]->*kTagSecondPrompt, (judged == 0 ? 1u : 0u) & live::liveConnectionGetShowMayJudge(member) & live::liveConnectionGetShowActive(member));
        XuiElementSetShow(self->coop.tags[slot]->*kTagReviewPrompt, live::liveConnectionGetShowActive(member) & judged);
      }
    } else {
      XuiElementSetShow(tag->*kTagRacePrompt, 0);
      XuiElementSetShow(self->coop.tags[slot]->*kTagSecondPrompt, 0);
      XuiElementSetShow(self->coop.tags[slot]->*kTagReviewPrompt, 0);
      ShowIfValid(self->coop.tags[slot]->*kTagPositionMarker, 0);
    }
    XuiElementSetShow(self->coop.tags[slot]->*kTagOtherBox, otherBox);
  }
  if (self->mode != kModeRace) {
    return;
  }
  for (uint32_t slot = 0; slot < kCompetitionHudSlots; ++slot) {
    uiCompetitionHudFade_s& fade = self->fades[slot];
    const float opacity = fade.opacity + seconds;
    fade.opacity = opacity;
    if (opacity > 1.0f) {
      fade.opacity = 1.0f;
    }
    uiXuiElementSetOpacity(self->meters[slot], fade.opacity);
    uiXuiElementSetOpacity(self->coop.tags[slot]->impl.handle, fade.opacity);
    if (uiXuiElementIsShown(self->promptVisuals[slot]) != 0) {
      uiXuiElementSetOpacity(self->promptVisuals[slot], fade.opacity);
    }
    for (const uiXuiHandle pip : self->ammo[slot]) {
      uiXuiElementSetOpacity(pip, fade.opacity);
    }
  }
}
DETIP_NATIVE(sub_825E9C48, CompetitionHud__OnTick);

// CompetitionHud::FadeSlotsNearPosition(this, pos, radius): in a race, the slots whose meter circle the circle of pos
// and radius (on screen) overlaps fade toward 0.2 by how deep the overlap is (mlMap), never brighter than they are.
void CompetitionHud__FadeSlotsNearPosition(uiCompetitionHud_s* self, const ml::mlVec* pos, float radius) {
  if (self->mode != kModeRace) {
    return;
  }
  // Native: both points in canvas units, where the meters are (support_core.h, supportCamMapPosToCanvas).
  uint32_t onScreen = 0;
  float centre[2];
  if (support::supportCamMapPosToCanvas(pos, centre, &onScreen, 1) == 0 || onScreen == 0) {
    return;
  }
  ml::mlVec edgeWorld{pos->x, pos->y, pos->z + radius};
  float edge[2];
  support::supportCamMapPosToCanvas(&edgeWorld, edge, &onScreen, 1);
  if (onScreen == 0) {
    return;
  }
  const float x = centre[0];
  const float y = centre[1];
  const float pixelRadius = edge[0] - x;
  for (uiCompetitionHudFade_s& fade : self->fades) {
    const float dx = x - fade.x;
    const float dy = y - fade.y;
    const float reach = fade.radius + pixelRadius;
    const float distance = std::sqrt(dx * dx + dy * dy);
    if (!(distance < reach)) {
      continue;
    }
    const float opacity = ml::mlMap(distance - pixelRadius, 0.0f, distance, kFadeEdge, 1.0f);
    fade.opacity = std::min(fade.opacity, opacity);
  }
}
DETIP_NATIVE(sub_825EA7F0, CompetitionHud__FadeSlotsNearPosition);

// CompetitionHud::GameMessageHandler(this, msg): a slot emptied hides its gamer tag; then the co-op hud's handler runs.
void CompetitionHud__GameMessageHandler(uiCompetitionHud_s* self, obj::objMsg_s* msg) {
  if (msg->id == kMsgSlotLeft) {
    XuiElementSetShow(self->coop.tags[reinterpret_cast<const uiObjMsgSlot_s*>(msg)->slot]->impl.handle, 0);
  }
  CoOpHud__GameMessageHandler(&self->coop, msg);
}
DETIP_NATIVE(sub_825EA110, CompetitionHud__GameMessageHandler);

// CompetitionHud::SetStartMessage(this, label, buffer, size): label 1 to 8's text from the hud's loc text into the
// buffer; any other label empties it.
void CompetitionHud__SetStartMessage(uiCompetitionHud_s* self, uint32_t label, char16_t* buffer, uint32_t size) {
  if (label - 1 > kLabelCount - 1) {
    buffer[0] = 0;
    return;
  }
  const char* name = kLabels[label - 1];
  char aid[128];
  char tag[256];
  XuiClass_Scene_Pinata__GetStaticTextLoctextId(SceneOf(self), aid);
  const auto* asset = static_cast<const loc::locText_s*>(XuiClass_Scene_Pinata__GetStaticTextLoctext(self->coop.scene.scene.desc.package, reinterpret_cast<const uint8_t*>(aid)));
  loc::meMangleTagName(kTextGroup, name, tag, 256);
  loc::meGetStringFromTagInOpenAsset(asset, tag, buffer, size, 0);
}
DETIP_NATIVE(sub_825EA178, CompetitionHud__SetStartMessage);

// CompetitionHud::_MeSetVisual(this, element, visual): the Visual property of the element set to the named visual.
void CompetitionHud___MeSetVisual(uiCompetitionHud_s*, uiXuiHandle* element, const char16_t* visual) {
  uint32_t id = 0;
  uiXuiPropValue_s value{};
  uiXuiObjectGetPropertyId(*element, u"Visual", &id);
  uiXuiPropValueFromString(visual, kXuiPropTypeString, &value);
  uiXuiObjectSetProperty(*element, id, 0, &value);
  uiXuiPropValueClear(&value);
}
DETIP_NATIVE(sub_825EA298, CompetitionHud___MeSetVisual);

// CompetitionHud::SetButtonPrompt(this, button, element, show, key, label): the prompt's key (and its visual) set, its
// label written, and the button enabled and shown when asked and its user is not the never enabling one.
void CompetitionHud__SetButtonPrompt(uiCompetitionHud_s* self, uiXuiButton_s* button, uiXuiHandle* element, uint32_t show, uint32_t key, uint32_t label) {
  const uint32_t enable = show != 0 && uiXuiButtonGetUser(button) != kUserNever ? 1u : 0u;
  SetPromptKey(self, button, element, key);
  ShowPromptLabel(self, button, label, enable);
}
DETIP_NATIVE(sub_825EA318, CompetitionHud__SetButtonPrompt);

// CompetitionHud's A prompt of a slot (name proposed: CompetitionHud_SetSlotPrompt)(this, slot, key, show, label):
// shown only while the slot has a player.
void CompetitionHud_SetSlotPrompt(uiCompetitionHud_s* self, uint32_t slot, uint32_t key, uint32_t show, uint32_t label) {
  const uint32_t visible = show != 0 && SlotHasPlayer(slot) ? 1u : 0u;
  CompetitionHud__SetButtonPrompt(self, self->promptButtons[slot], &self->promptVisuals[slot], visible, key, label);
}
DETIP_NATIVE(sub_825EA3F0, CompetitionHud_SetSlotPrompt);

// CompetitionHud's second and review prompts of a slot (name proposed: CompetitionHud_SetSlotPrompts)(this, slot, key,
// showSecond, showReview, label): each shown only while the slot has a player; the review prompt takes the reset key
// or A.
void CompetitionHud_SetSlotPrompts(uiCompetitionHud_s* self, uint32_t slot, uint32_t key, uint32_t showSecond, uint32_t showReview, uint32_t label) {
  const bool player = SlotHasPlayer(slot);
  CompetitionHud__SetButtonPrompt(self, self->secondButtons[slot], &self->secondVisuals[slot], showSecond != 0 && player ? 1u : 0u, key, label);
  const uint32_t reviewKey = key == kKeyNone ? kKeyNone : kKeyA;
  CompetitionHud__SetButtonPrompt(self, self->reviewButtons[slot], &self->reviewVisuals[slot], showReview != 0 && player ? 1u : 0u, reviewKey, kLabelReview);
}
DETIP_NATIVE(sub_825EA450, CompetitionHud_SetSlotPrompts);

// CompetitionHud::ResetButtonPrompts(this): every slot's three prompts back to the reset key with no label (the review
// prompt's label 7), hidden.
void CompetitionHud__ResetButtonPrompts(uiCompetitionHud_s* self) {
  for (uint32_t slot = 0; slot < kCompetitionHudSlots; ++slot) {
    CompetitionHud__SetButtonPrompt(self, self->promptButtons[slot], &self->promptVisuals[slot], 0, kKeyNone, 0);
    CompetitionHud__SetButtonPrompt(self, self->secondButtons[slot], &self->secondVisuals[slot], 0, kKeyNone, 0);
    CompetitionHud__SetButtonPrompt(self, self->reviewButtons[slot], &self->reviewVisuals[slot], 0, kKeyNone, kLabelReview);
  }
}
DETIP_NATIVE(sub_825EA530, CompetitionHud__ResetButtonPrompts);

// The hud's slot fields the race and the show read and write inline on the guest: a slot's A prompt button (+580) and
// its visual (+596), its meter (+676, the race's speedometer, the show's score), a slot's three lap lights (+692, the
// ammo pips), the mode (+820), the start light (+824), the lap display (+836) and its current and highest lap texts
// (+840, +844).
uiXuiButton_s* CompetitionHudSlotButton(uiCompetitionHud_s* hud, uint32_t slot) {
  return hud->promptButtons[slot];
}

uiXuiHandle* CompetitionHudSlotVisual(uiCompetitionHud_s* hud, uint32_t slot) {
  return &hud->promptVisuals[slot];
}

uiXuiHandle* CompetitionHudSlotMeter(uiCompetitionHud_s* hud, uint32_t slot) {
  return &hud->meters[slot];
}

uiXuiHandle* CompetitionHudLapLight(uiCompetitionHud_s* hud, uint32_t slot, uint32_t light) {
  return &hud->ammo[slot][light];
}

int32_t CompetitionHudGetMode(const uiCompetitionHud_s* hud) {
  return hud->mode;
}

int32_t* CompetitionHudStartLight(uiCompetitionHud_s* hud) {
  return &hud->startLight;
}

uiXuiHandle* CompetitionHudLapsElement(uiCompetitionHud_s* hud) {
  return &hud->lapDisplay;
}

uiXuiHandle* CompetitionHudLapText(uiCompetitionHud_s* hud) {
  return &hud->lapCurrent;
}

uiXuiHandle* CompetitionHudLapsText(uiCompetitionHud_s* hud) {
  return &hud->lapMax;
}

// The hud closed at once through its scene's table (its closeImmediately, +136).
void CompetitionHud_Close(uiCompetitionHud_s* hud, uint32_t fromHandle) {
  uiXuiScene_s* const scene = &SceneOf(hud)->scene;
  scene->vtable->closeImmediately(scene, fromHandle);
}

// CompetitionHud::OnPress(this, control, key, user): a press on one of the prompts of the user's slot is passed to the
// hud's owner. Returns 1 when it was a prompt, else 0.
uint32_t CompetitionHud__OnPress(uiCompetitionHud_s* self, uiXuiHandle control, uint32_t key, uint32_t user) {
  uiCompetitionLobby_s* lobby = support::supportPinataCompetitionGetLobby();
  if (lobby == nullptr) {
    return 0;
  }
  for (uint32_t slot = 0; slot < kCompetitionHudSlots; ++slot) {
    if (CompetitionLobbySlotGetUser(CompetitionLobbyGetSlot(lobby, slot)) != user) {
      continue;
    }
    if (control != self->promptVisuals[slot] && control != self->secondVisuals[slot] && control != self->reviewVisuals[slot]) {
      return 0;
    }
    if (self->pressed != nullptr) {
      self->pressed(self->coop.scene.scene.owner, key, user);
    }
    return 1;
  }
  return 0;
}
DETIP_NATIVE(sub_825EA650, CompetitionHud__OnPress);

// CompetitionHud's message popup (name proposed: CompetitionHud_ShowMessage)(this, label): label 1 to 8 opens the popup
// (scene 107) when it is not up and shows the label's text in it; label 0 closes it. Returns 0 when shown, 1
// otherwise.
uint32_t CompetitionHud_ShowMessage(uiCompetitionHud_s* self, uint32_t label) {
  if (label == 0) {
    uiXuiScenePinata_s* popup = self->message;
    if (popup != nullptr) {
      XuiClass_Scene__Close(&popup->scene);
      self->message = nullptr;
    }
    return 1;
  }
  char16_t* text = uiTextBuffer();
  CompetitionHud__SetStartMessage(self, label, text, kTextChars);
  if (self->message == nullptr) {
    uiXuiSystem_s* system = self->coop.scene.scene.system;
    const uint32_t handle = uiXuiSystemOpenScene(system, kSceneMessage, nullptr, self->coop.scene.scene.user, self->coop.scene.scene.owner, 0, 0xFFFFFFFFu, 0, 0, 0, 0);
    self->message = reinterpret_cast<uiXuiScenePinata_s*>(uiXuiSystemGetInstance(system->handleManager, handle));
  }
  uiSetText(self->message->scene.handle, text);
  return 0;
}
DETIP_NATIVE(sub_825EA720, CompetitionHud_ShowMessage);

// uiXuiIngameCompetitionHudRegisterClasses(): the hud and its message popup registered. Retail quirk: the popup's
// statics are filled with the hud's class again.
void uiXuiIngameCompetitionHudRegisterClasses() {
  const uiXuiClassInfo_s classes[] = {
      {u"CompetitionHud", u"XuiScene", CXuiElementImplBase___ObjectProc, CompetitionHud__CreateInstance, XuiShared_XuiClassDestroyInstance, nullptr, 0},
      {u"CompetitionHudMessage", u"XuiScene", CXuiElementImplBase___ObjectProc, CompetitionHudMessage__CreateInstance, XuiShared_XuiClassDestroyInstance, nullptr, 0},
  };
  for (const uiXuiClassInfo_s& info : classes) {
    uiXuiClass_s* registered = nullptr;
    uiXuiRegisterClass(&info, &registered);
    g_hudClass.own = uiXuiFindClass(u"CompetitionHud");
    g_hudClass.base = uiXuiFindClass(u"XuiScene");
  }
}
DETIP_NATIVE(sub_825EA920, uiXuiIngameCompetitionHudRegisterClasses);

// XuiClassPinataGamerTag::_MeEnsureXuiClassPinataGamerTag(handle): the gamer tag object of a handle.
uiXuiGamerTag_s* XuiClassPinataGamerTag___MeEnsureXuiClassPinataGamerTag(uiXuiHandle handle) {
  return static_cast<uiXuiGamerTag_s*>(ObjectOfClass(handle, g_gamerTagClass, u"XuiClassPinataGamerTag", u"XuiControl"));
}
DETIP_NATIVE(sub_8261B858, XuiClassPinataGamerTag___MeEnsureXuiClassPinataGamerTag);

}  // namespace detip::native::ui
