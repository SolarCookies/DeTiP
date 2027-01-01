// ui_xui_ingame_live_coop_hud, native: CoOpHud (scene 26; scene 106 is the competition's disabled one), the co-op hud
// where a second player joins and picks which gamer tag to act for, with the cursor that walks up and down the gamer
// tags; the own player's tag and one per joined session member show their voice, access and flag.

#include <algorithm>
#include <cstdint>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/app/app_scene.h"
#include "game/avatar/avatar.h"
#include "game/cursor/cursor.h"
#include "game/cursor/cursor_tool/cursor_tool_bag.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_cursor/entity_avatar_pinata_cursor.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_spade/entity_avatar_pinata_spade_types.h"
#include "game/garden/garden.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/player/player.h"
#include "game/scene/scene_access.h"
#include "game/scene/scene_pinata.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata_label.h"
#include "game/support/support_pinata_shop.h"
#include "game/ui/ui_system.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_controls.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_views.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_support.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_buttonmenu.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_buttonmenu_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_live/ui_xui_ingame_live_coop/ui_xui_ingame_live_coop_hud.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_live/ui_xui_ingame_live_coop/ui_xui_ingame_live_coop_hud_pending.h"
#include "game/ui/ui_xui/ui_xui_system.h"
#include "ml/ml_fpu.h"

namespace detip::native::pad {

struct padInfo_s;

// The user a pad's class reports (its function at +260 called with the pad), and the pad hardware's rumble workspace
// (0x82C4E5A0): a controller's count of users (+20 + 36 * controller) and the word (+156) that, set, leaves the counts
// alone. (As in cursor_inst_pending.h.)
uint32_t padInfoGetUser(padInfo_s* pad);
uint32_t* padHardwareRumbleGetControllerUsers(uint32_t controller);
uint32_t padHardwareRumbleGetLocked();

}  // namespace detip::native::pad

namespace detip::native::ui {

namespace {

constexpr uint32_t kSceneId = 26;
constexpr int32_t kDisabledSceneId = 106;
constexpr int8_t kNoTagKey = -2;
constexpr uint32_t kOwnTag = 3;           // the gamer tag of the player the ui talks to
constexpr int32_t kNoMessage = -1;

// The cursor's move speed (the float tunable at 0x82BA1248, 550) and the slow down distance a second (561).
float gCursorMoveSpeed = 550.0f;
constexpr float kSlowDown = 561.0f;       // 0x82161C20
constexpr float kDownward = -1.0f;        // 0x820F5ABC
constexpr float kTagMarginX = 12.0f;      // 0x821613F4
constexpr float kTagMarginY = 9.0f;       // 0x82161580

// The abilities and messages the hud handles.
constexpr uint32_t kAbilityPermissions = 147;
constexpr uint32_t kAbilityKick = 143;
constexpr uint32_t kAbilityGamerCard = 146;
constexpr uint32_t kAbilityPurchase = 144;
constexpr uint32_t kAbilityShowPage = 194;
constexpr uint32_t kMsgTagsChangedFirst = 127;
constexpr uint32_t kMsgTagsChangedLast = 128;
constexpr uint32_t kMsgUiAction = 294;
constexpr uint32_t kMsgFocusLost = 660;
constexpr uint32_t kActionClose = 82;
constexpr uint32_t kNoAction = 220;
constexpr uint32_t kSessionCurrent = 101;
constexpr int32_t kToolCamera = 7;

// The ui game's can do counts the hud keeps: the hud open (+60), a join (+136), all open (+244), and the hiding states.
constexpr uint32_t kCountHud = 60;
constexpr uint32_t kCountJoin = 136;
constexpr uint32_t kCountSubGardenUnlock = 80;
constexpr uint32_t kCountAll = 244;
constexpr uint32_t kHidingStates[] = {8, 20, 148, 180, 236, 168};

// The member flags (+12 of a connection).
constexpr uint32_t kMemberPresent = 0x1;
constexpr uint32_t kMemberGuest = 0x2;

// An action message (294) and a focus lost message (660): the action or the scene's word, and the handled word (+12).
struct CoOpHudActionMsg_s {
  obj::objMsg_s head;
  Ptr<const uint32_t> action;  // +4 the action record, its id first
  Ptr<const void> trigger;     // +8 the action's trigger (supportPinataMsgAction_s): the handled word comes after it
  uint32_t handled;            // +12
};
struct CoOpHudFocusMsg_s {
  obj::objMsg_s head;
  int32_t keep;                // +4 nonzero keeps the focus while the hud is active
  uint32_t unknown_08;
  uint32_t handled;            // +12
};

// The player the ui talks to (g1::UiPlayer): the tutorial player while the tutorial or just for fun flag is set and
// there is one, else the local player.
const player::playerInst_s* UiPlayerOf() {
  const player::playerInstWorkspace_s* workspace = player::playerGetWorkspace();
  if ((workspace->tutorialFlag != 0 || workspace->justForFunFlag != 0) && workspace->tutorialPlayer != nullptr) {
    return workspace->tutorialPlayer;
  }
  return workspace->localPlayer;
}

uiXuiGamerTag_s* Tag(const uiCoOpHud_s* hud, uint32_t index) {
  return hud->tags[index];
}

uiXuiHandle TagHandle(const uiXuiGamerTag_s* tag) {
  // Retail quirk: a missing gamer tag's handle is read at address 4; natively it is 0.
  return tag != nullptr ? tag->impl.handle : 0;
}

// The y of a gamer tag: the first tag's y plus index steps.
float TagY(const uiCoOpHud_s* hud, uint32_t index) {
  const float at = static_cast<float>(static_cast<int32_t>(index));
  return hud->tagY + at * hud->tagStep;
}

// A can do count of a set raised, or lowered when above 0.
void Raise(int32_t set, uint32_t offset) {
  *uiGameCanDoGetCount(set, offset) += 1;
}
void Lower(int32_t set, uint32_t offset) {
  int32_t* count = uiGameCanDoGetCount(set, offset);
  if (*count > 0) {
    *count -= 1;
  }
}

// A scene opened or gone: its own count and the shared one of the current state raised or lowered (g1::RaiseOpenCounts
// and LowerOpenCounts).
void LowerOpenCounts(uint32_t offset) {
  const int32_t set = uiGameCanDoGetCurrentSet();
  if (set != 0 && set != 1) {
    return;
  }
  Lower(set, offset);
  Lower(set, kCountAll);
}

// Every gamer tag shows nobody.
void ClearTags(uiCoOpHud_s* self) {
  for (uint32_t index = 0; index < kCoOpHudTags; ++index) {
    uiXuiGamerTag_s* tag = Tag(self, index);
    tag->user = kNoTagKey;
    tag->toolState = 0xFFFFFFFFu;
  }
}

// A joined player's cursor effects back on (unless the cursor holds the camera tool or its tokens were not hidden): both
// wedge avatars' effects restarted, the scene's release ability updated and the marker shown again.
void RestorePlayerFx(cursor::cursorMarker_s* player) {
  const cursor::cursorTool_s* tool = cursor::cursorMarkerGetCursor(player)->tool;
  if ((tool != nullptr && tool->type == kToolCamera) || *cursor::cursorMarkerGetHidden(player) == 0) {
    return;
  }
  for (uint32_t wedge = 0; wedge < 2; ++wedge) {
    avatar::avatarInst_s* avatar = cursor::cursorMarkerGetWedge(player, wedge);
    entity::entityAvatarPinataCursorInst_s* part = entity::CursorAvatarOf(avatar);
    part->texture->shown = 1;
    part->lightOn = 1;
    if (part->target.inst != nullptr) {
      entity::entityAvatarPinataCursor_meStartFx(avatar);
    }
  }
  uiGameCanDoReleaseForScene88(cursor::cursorMarkerGetCursor(player)->base.scene);
  *cursor::cursorMarkerGetHideHeld(player) = 0;
  *cursor::cursorMarkerGetHidden(player) = 0;
}

// The joined player's cursor given back by its last hijack (the inlined cursorInstUnhijack): its talk lock let go, its
// tool's held avatar dropped back into the draw lists and the tool told, the marker's player's effects back, the spade
// parts of its area drawn again, its target's mode restored, the bag ticked in the main garden, and for a local cursor
// the sub garden counters lowered and its controller's unlock counted.
void Unhijack(cursor::cursorInst_s* cursor) {
  if (cursor->locks.hijack != 0) {
    const int32_t holds = cursor->holdCount;
    cursor->locks.hijack = 0;
    cursor->holdCount = holds - 1;
  }
  cursor::cursorTool_s* tool = cursor->tool;
  if (tool != nullptr && tool->held != 0) {
    avatar::avatarInst_s* held = tool->avatar;
    tool->held = 0;
    if (held != nullptr && tool->avatarPlaced != 0) {
      avatar::avatarDrawAddToLists(held, tool->cursor->base.scene);
    }
    tool->funcs.setEnabled(tool, static_cast<uint32_t>(tool->held));
  }
  RestorePlayerFx(cursor->marker);
  const cursor::cursorArea_s& area = cursor->area;
  for (uint32_t index = 0; index < area.count; ++index) {
    avatar::avatarInst_s* spade = area.vertices[index].spade;
    if (spade == nullptr) {
      continue;
    }
    const entity::entityAvatarPinataSpadeParts_s& parts = entity::SpadeOf(spade)->parts;
    for (const entity::entityAvatarPinataSpadePartUnit_s* part : {&parts.head, &parts.handle, &parts.extra}) {
      avatar::avatarInst_s* avatar = part->avatar;
      if (avatar != nullptr && avatar->scene != nullptr) {
        avatar::avatarDrawAddToLists(avatar, avatar->scene);
      }
    }
  }
  if (cursor->busyTargetMode != 0) {
    cursor::cursorTarget_s* target = cursor->target;
    cursor::cursorTargetSetMode(target, target->previousMode);
    cursor->busyTargetMode = 0;
  }
  const app::appSceneUnit_s* mainUnit = app::appSceneGetWorkspace()->activeScene;
  const app::appScene_s* mainScene = mainUnit != nullptr ? mainUnit->scene.get() : nullptr;
  if (cursor->base.scene.get() == mainScene) {
    cursor::cursorToolBagTickTargets(cursor->target);
    avatar::avatarInst_s* display = cursor->target->info.avatar;
    if (display != nullptr) {
      uiGameAvatarShowDisplay(cursor, display);
    }
  }
  const obj::gameIdComplete_s& id = cursor->base.objInstance._id.complete;
  if (static_cast<int8_t>(obj::objIdIsLocal(id.key, id.save)) != -1) {
    return;
  }
  const int32_t sub = support::supportSceneIsThisASubGardenScene(cursor->base.scene);
  if (sub == 0 || uiGameCanDoGetCurrentSet() == 1) {
    Lower(sub, kCountSubGardenUnlock);
    Lower(sub, kCountAll);
  }
  const uint32_t controller = pad::padInfoGetUser(cursor->controls->pad);
  if (pad::padHardwareRumbleGetLocked() == 0) {
    *pad::padHardwareRumbleGetControllerUsers(controller) += 1;
  }
}

// The live session of an index (liveSessionGet inlined: 101 is the current group's).
live::liveSessionInst_s* LiveSession(uint32_t index) {
  if ((index & 0xFF) == kSessionCurrent) {
    return live::liveSessionsGetCurrentGroup();
  }
  return live::liveSessionsGetByKey(index & 0xFF);
}

// The session key of the ui's user (liveUserGroupGetSessionKey, -1 when the user is not signed in).
uint32_t UserSessionKey(uint32_t group) {
  const uint32_t user = uiSystemInstGetUserIndex();
  if (live::liveUserGroupGetMember(user) == 0) {
    return 0xFFFFFFFFu;
  }
  return live::liveUserGroupGetSessionKey(user, group);
}

// The connection of a session member by key, null without members.
const live::liveConnection_s* MemberData(live::liveSessionGroup_s* members, int8_t key) {
  return live::liveSessionGroupGetConnection(members, key);
}

// The muted icon (a handle that may be gone) shown or hidden when it is still there.
void ShowIfValid(uiXuiHandle handle, uint32_t show) {
  if (uiXuiHandleIsValid(handle) != 0) {
    XuiElementSetShow(handle, show);
  }
}

// A gamer tag shows the access of its player (none, limited or the tools) unless it shows it already: its visual
// (attached first when it has none) gives the three icons, each shown for its access unless the tag hides them.
void ShowAccess(uiXuiGamerTag_s* tag, uint32_t access) {
  if (access == tag->toolState) {
    return;
  }
  uiXuiHandle visual = 0;
  uiXuiHandle tool = 0;
  uiXuiHandle limited = 0;
  uiXuiHandle none = 0;
  if (uiXuiControlGetVisual(tag->impl.handle, &visual) < 0) {
    CXuiControl__AttachVisual(&tag->impl.handle);
    uiXuiControlGetVisual(tag->impl.handle, &visual);
  }
  uiXuiElementGetChildById(visual, u"tool", &tool);
  uiXuiElementGetChildById(visual, u"limited", &limited);
  uiXuiElementGetChildById(visual, u"none", &none);
  XuiElementSetShow(none, tag->hideRank != 0 ? 0u : (access == 0 ? 1u : 0u));
  XuiElementSetShow(limited, tag->hideRank != 0 ? 0u : (access == 1 ? 1u : 0u));
  XuiElementSetShow(tool, tag->hideRank != 0 ? 0u : (access == 2 ? 1u : 0u));
  tag->toolState = access;
}

// The gamer tag the list fills next (at the tag count).
uiXuiGamerTag_s* TagAt(const uiCoOpHud_s* self) {
  return Tag(self, static_cast<uint32_t>(self->tagCount));
}

// The own gamer tag (an enabled hud only): shown with the ui user's session key (a new key redoes its label texture and
// list button), the access of the ui's player, its voice icons and its flag.
void UpdateOwnTag(uiCoOpHud_s* self, const player::playerInst_s* player, const live::liveConnection_s* member) {
  XuiElementSetShow(Tag(self, kOwnTag)->impl.handle, 1);
  const uint32_t key = UserSessionKey(0);
  uiXuiGamerTag_s* own = Tag(self, kOwnTag);
  if (static_cast<int8_t>(key) != own->user) {
    own->user = static_cast<int8_t>(key);
    const uint32_t labelKey = live::liveSessionInstIsMultiplayerGame(0) != 0 ? key : 0xFFFFFFFFu;
    support::supportPinataLabel_s* label = support::supportPinataLabelGetPlayersLabelTexture(labelKey);
    if (label != nullptr) {
      // "dbtexture://%X#" of the label's texture (+12).
      uiXuiTextureUrlWrite(uiTextBuffer(), kUiTextBufferSize, &label->texture);
      CXuiModule__XuiControlSetImagePath(own->impl.handle, uiTextBuffer());
    }
    XuiElementSetShow(own->couch, 0);
    XuiClassPinataGamerTag___MeShowListButton(own);
  }
  const player::playerInst_s* uiPlayer = UiPlayerOf();
  const uint32_t access = uiPlayer != nullptr ? uiPlayer->permissions : 0u;
  ShowAccess(Tag(self, kOwnTag), access);
  if (member != nullptr && live::liveConnectionGetOwnMuted(member) != 0) {
    XuiElementSetShow(Tag(self, kOwnTag)->microphone, 0);
    XuiElementSetShow(Tag(self, kOwnTag)->soundwaves, 0);
    const uint32_t show = live::liveConnectionGetOwnMuted(member) != 0 && live::liveConnectionGetOwnHeadset(member) != 0 ? 1u : 0u;
    ShowIfValid(Tag(self, kOwnTag)->privateChat, show);
  } else {
    ShowIfValid(Tag(self, kOwnTag)->privateChat, 0);
    XuiElementSetShow(Tag(self, kOwnTag)->microphone, member != nullptr ? live::liveConnectionGetOwnHeadset(member) : 0u);
    uint32_t talking = 0;
    if (member != nullptr) {
      talking = live::liveConnectionGetOwnVolume(member) > 0.0f && live::liveConnectionGetOwnHeadset(member) != 0 ? 1u : 0u;
    }
    XuiElementSetShow(Tag(self, kOwnTag)->soundwaves, talking);
  }
  XuiElementSetShow(Tag(self, kOwnTag)->couch, player->syncedFlag);
}

// One joined player's gamer tag, the next of the list: shown, given the player's key and access, its voice icons and its
// flag, and the player's session member kept for it.
void ShowPlayerTag(uiCoOpHud_s* self, const player::playerInst_s* player, live::liveSessionGroup_s* members, uint32_t index) {
  int8_t key = static_cast<int8_t>(player->key);
  key = std::max<int8_t>(key, 0);
  const live::liveConnection_s* member = members != nullptr ? MemberData(members, key) : nullptr;
  const uint32_t access = player->permissions;
  if (entity::scenecontrol::mateminigame::XuiElementIsShown(TagAt(self)->impl.handle) == 0) {
    XuiElementSetShow(TagAt(self)->impl.handle, 1);
  }
  if (key != TagAt(self)->user) {
    XuiClassPinataGamerTag__DisplayGamerTag(TagAt(self), static_cast<uint32_t>(static_cast<int32_t>(key)), 0, 0, nullptr);
  }
  ShowAccess(TagAt(self), access);
  if (member != nullptr && live::liveConnectionGetMuted(member) != 0) {
    XuiElementSetShow(TagAt(self)->microphone, 0);
    XuiElementSetShow(TagAt(self)->soundwaves, 0);
    XuiElementSetShow(TagAt(self)->muted, 0);
    const uint32_t show = live::liveConnectionGetMuted(member) != 0 && live::liveConnectionGetHeadset(member) != 0 ? 1u : 0u;
    ShowIfValid(TagAt(self)->privateChat, show);
  } else {
    // Retail quirk: without a member the mute words and the headset word are read through a null pointer; natively
    // they read as 0.
    const uint32_t user = static_cast<uint32_t>(live::liveUserGroupGetDefault());
    const uint32_t mutedByUs = member != nullptr && (live::liveConnectionGetMutedBy(member, user, 0) != 0 || live::liveConnectionGetMutedBy(member, user, 1) != 0) ? 1u : 0u;
    ShowIfValid(TagAt(self)->privateChat, 0);
    XuiElementSetShow(TagAt(self)->microphone, member != nullptr ? live::liveConnectionGetHeadset(member) : 0u);
    const uint32_t talking = member != nullptr ? ((mutedByUs == 0 ? 1u : 0u) & live::liveConnectionGetHeadset(member) & live::liveConnectionGetTalking(member)) : 0u;
    XuiElementSetShow(TagAt(self)->soundwaves, talking);
    XuiElementSetShow(TagAt(self)->muted, (member != nullptr ? live::liveConnectionGetHeadset(member) : 0u) & mutedByUs);
  }
  XuiElementSetShow(TagAt(self)->couch, player->syncedFlag);
  self->tagKeys[self->tagCount] = static_cast<int8_t>(index);
  ++self->tagCount;
}

// Whether the gamer tag list takes the session member `index`: the first one always on a disabled hud; otherwise a
// present member, on an enabled hud only when it is not a guest.
bool TakesMember(const uiCoOpHud_s* self, live::liveSessionGroup_s* members, uint32_t index) {
  if (index == 0 && self->disabled != 0) {
    return true;
  }
  if (members == nullptr) {
    return false;
  }
  const live::liveConnection_s* member = MemberData(members, static_cast<int8_t>(index));
  if (member == nullptr || (live::liveConnectionGetFlags(member) & kMemberPresent) == 0) {
    return false;
  }
  if (self->disabled != 0) {
    return true;
  }
  return (live::liveConnectionGetFlags(MemberData(members, static_cast<int8_t>(index))) & kMemberGuest) == 0;
}

// The cursor's wanted position at the selected gamer tag, z 0.
void SetCursorWantedAtSelection(uiCoOpHud_s* self) {
  const uint32_t selected = static_cast<uint32_t>(self->cursor.index);
  self->cursor.wanted.x = self->tagX;
  self->cursor.wanted.z = 0.0f;
  self->cursor.wanted.y = TagY(self, selected);
}

// The cursor's position at `x` on the first gamer tag's row, z 0.
void CursorToFirstRow(uiCoOpHud_s* self, float x) {
  self->cursor.position = {x, self->tagY + self->tagStep * 0.0f, 0.0f};
}

// The hud handed back to the button menu (the first of the handle manager's button menu list, scene 125): its player
// panel's avatar interface redone without a scene.
void ReturnToButtonMenu(uiCoOpHud_s* self) {
  uiXuiSystem_s* system = self->scene.scene.system;
  const uiXuiHandleList_s* list = system->handleManager->lists[125];
  uint32_t handle = 0xFFFFFFFFu;
  if (list != nullptr) {
    const ds::dsList_s* scenes = list->list;
    if (scenes != nullptr && scenes->listSize > 0) {
      handle = reinterpret_cast<const uiXuiHandleNode_s*>(scenes->base.get())->handle;
    }
  }
  uiButtonMenu_s* menu = ButtonMenu__GetObjectFromHandle(uiXuiHandleManagerGetObj(system->handleManager, handle));
  uiButtonMenuPanel_s* panel = &menu->panels[0];
  panel->scene = 0xFFFFFFFFu;
  panel->sceneCommands = nullptr;
  ButtonMenu___MeUpdateInterfaceForAvatar(menu, panel, panel->mode, panel->avatar);
}

// Whether a ui state that hides the hud is open (any of its counts of the current state set).
bool UiStateHidesHud() {
  const int32_t set = uiGameCanDoGetCurrentSet();
  for (const uint32_t offset : kHidingStates) {
    if (*uiGameCanDoGetCount(set, offset) != 0) {
      return true;
    }
  }
  return false;
}

// The hud's tags and selection for this tick: the hud shown, the own gamer tag, a tag per joined member (the rest
// hidden), the selection put back when tags went, and the active hud's cursor ticked.
void TickTags(uiCoOpHud_s* self, float seconds) {
  const uint32_t group = self->disabled != 0 ? 1u : 0u;
  live::liveSessionInst_s* session = LiveSession(group);
  live::liveSessionGroup_s* members = session != nullptr ? live::liveSessionInstGetMembers(session) : nullptr;
  if (entity::scenecontrol::mateminigame::XuiElementIsShown(self->scene.scene.handle) == 0) {
    XuiElementSetShow(self->scene.scene.handle, 1);
  }
  const uint32_t key = UserSessionKey(group);
  const live::liveConnection_s* ownMember = nullptr;
  if (members != nullptr && static_cast<int8_t>(key) > -1) {
    ownMember = MemberData(members, static_cast<int8_t>(key));
  }
  if (self->disabled == 0) {
    const player::playerInst_s* player = UiPlayerOf();
    if (player != nullptr) {
      UpdateOwnTag(self, player, ownMember);
    }
  }
  const int32_t previousCount = self->tagCount;
  self->tagCount = 0;
  for (uint32_t index = 0; index < kCoOpHudTags; ++index) {
    if (!TakesMember(self, members, index)) {
      continue;
    }
    const player::playerInst_s* player = player::playerInstGetFromKey(index);
    if (player == nullptr) {
      if (index != 0 || self->disabled == 0) {
        continue;
      }
      player = XuiClass_Scene_Pinata__GetCurrentPlayer();
      if (player == nullptr) {
        continue;
      }
    }
    ShowPlayerTag(self, player, members, index);
  }
  for (int32_t count = self->tagCount; count < static_cast<int32_t>(kCoOpHudTags) - (self->disabled == 0 ? 1 : 0); ++count) {
    XuiElementSetShow(Tag(self, static_cast<uint32_t>(count))->impl.handle, 0);
  }
  if (self->disabled != 0) {
    return;
  }
  const int32_t shown = self->tagCount;
  if (previousCount > shown) {
    const int32_t selected = self->cursor.index;
    if (!(selected < shown)) {
      XuiClassPinataGamerTag__SetShowTool(Tag(self, static_cast<uint32_t>(selected)), 0);
      const int32_t last = self->tagCount - 1;
      const float x = self->tagX;
      self->cursor.moving = 1;
      self->cursor.index = last;
      if (last < 0) {
        self->cursor.index = 0;
        CursorToFirstRow(self, x);
        SetCursorWantedAtSelection(self);
        CoOpHud__Deactivate(self);
      } else {
        self->cursor.position.x = x;
        self->cursor.position.z = 0.0f;
        self->cursor.position.y = TagY(self, static_cast<uint32_t>(last));
        SetCursorWantedAtSelection(self);
        XuiClassPinataGamerTag__SetShowTool(Tag(self, static_cast<uint32_t>(self->cursor.index)), 1);
      }
    }
  } else if (shown == 0 && self->scene.scene.takesFocus != 0) {
    const float x = self->tagX;
    self->cursor.index = 0;
    self->cursor.moving = 1;
    CursorToFirstRow(self, x);
    SetCursorWantedAtSelection(self);
    CoOpHud__Deactivate(self);
  }
  if (self->cursor.pressed != 0) {
    CoOpHudCursor__Tick(&self->cursor, seconds);
  }
}

// The end of every tick: an enabled hud that takes the focus deactivates while a player is in a shop; otherwise, when
// the top garden scene's couch cursor owns the scene of the ui system's list at +0x1C8, it deactivates and hands back
// to the button menu.
void FinishTick(uiCoOpHud_s* self) {
  if (self->disabled != 0 || self->scene.scene.takesFocus == 0) {
    return;
  }
  if (support::supportPinataServiceIsAnyPlayerInShop() != 0) {
    CoOpHud__Deactivate(self);
    return;
  }
  app::appScene_s* scene = garden::gardenMainGetTopMostGardenScene();
  if (scene == nullptr) {
    return;
  }
  // The original adds 2280 to the pinata workspace's address and tests the sum; natively a scene without a pinata
  // workspace has no cursors.
  scene::scenePinata_s* pinata = app::appSceneGetPinata(scene);
  if (pinata == nullptr) {
    return;
  }
  cursor::cursorInst_s* couch = scene::scenePinataGetUiGameCursor(pinata, 1);
  if (couch == nullptr || uiGameGetScene456Instance() != &couch->base.objInstance) {
    return;
  }
  CoOpHud__Deactivate(self);
  ReturnToButtonMenu(self);
}

// CoOpHud's table (vtbl_CoOpHud 0x82155D20): the pinata scene's with the hud's init, input lock pop (on destroy), tick,
// press (in the key up slot, given the control only) and message handler.
const uiXuiSceneFuncs_s* CoOpHudFuncs() {
  return ClassTable<uiXuiSceneFuncs_s>([](uiXuiSceneFuncs_s& table) {
    table = *XuiClass_Scene_PinataGetFuncs();
    table.onInit = +[](uiXuiScene_s* scene, void* init) { return CoOpHud__OnInit(SceneAs<uiCoOpHud_s>(scene), init); };
    table.onDestroy = +[](uiXuiScene_s* scene) { CoOpHud__MePopInputLock(SceneAs<uiCoOpHud_s>(scene)); };
    table.onTick = +[](uiXuiScene_s* scene, float seconds) { CoOpHud__OnTick(SceneAs<uiCoOpHud_s>(scene), seconds); };
    table.onNotifyKeyUp = +[](uiXuiScene_s* scene, uiXuiHandle control, uint32_t, uint32_t) { return CoOpHud__OnPress(SceneAs<uiCoOpHud_s>(scene), control); };
    table.gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { CoOpHud__GameMessageHandler(SceneAs<uiCoOpHud_s>(scene), msg); };
  });
}

}  // namespace

// CoOpHud::CreateInstance(handle, out): a new co-op hud (scene 26), its cursor's buttons and icon not found yet.
int32_t CoOpHud__CreateInstance(uiXuiHandle object, void** out) {
  return CreateSceneInstance<uiCoOpHud_s>(object, out, kSceneId, CoOpHudFuncs(), [](uiCoOpHud_s* hud) {
    hud->cursor.buttonUp = 0;
    hud->cursor.buttonDown = 0;
    hud->cursor.icon = 0;
  });
}
DETIP_NATIVE(sub_8261B8D0, CoOpHud__CreateInstance);

// CoOpHud::_MePopInputLock(this) (name proposed): an enabled hud takes its lock off the pads' hud stack.
void CoOpHud__MePopInputLock(uiCoOpHud_s* self) {
  if (self->disabled != 0) {
    return;
  }
  const uint8_t count = static_cast<uint8_t>(uiGamePadHudGetCount() + 255u);
  uiGamePadHudSetCount(count);
  uiGamePadHudSet(count, nullptr);
}
DETIP_NATIVE(sub_8261BB78, CoOpHud__MePopInputLock);

// CoOpHud::OnPress(this, control) (name proposed): a disabled hud takes the press; otherwise the cursor does when it is
// not moving. Whether the press was taken.
uint32_t CoOpHud__OnPress(uiCoOpHud_s* self, uiXuiHandle control) {
  if (self->disabled != 0) {
    return 1;
  }
  if (self->cursor.moving != 0) {
    return 0;
  }
  return CoOpHudCursor__OnPress(&self->cursor, control) != 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_8261CB00, CoOpHud__OnPress);

// CoOpHud::_MeUpdateAbilities(this, on) (name proposed): the hud's four abilities, on only for an enabled hud asked for
// them; two also need the session to allow joining, one a session not of kind 2. Retail quirk: without a session its
// kind is read through a null pointer; natively it reads as 0.
void CoOpHud__MeUpdateAbilities(uiCoOpHud_s* self, uint32_t on) {
  const live::liveSessionInst_s* session = live::liveSessionsGetByKey(0);
  int32_t joinable = 1;
  if (session != nullptr && live::liveSessionInstGetState(session) != 0) {
    joinable = live::liveSessionInstGetIsHost(session);
  }
  const uint32_t enabled = self->disabled == 0 && on != 0 ? 1u : 0u;
  const uint32_t kindTwo = session != nullptr && live::liveSessionInstGetKind(session) == 2 ? 1u : 0u;
  XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilityPermissions, enabled != 0 && joinable != 0 ? 1u : 0u);
  XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilityKick, enabled != 0 && joinable != 0 ? 1u : 0u);
  XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilityGamerCard, enabled != 0 && kindTwo == 0 ? 1u : 0u);
  XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilityPurchase, enabled);
}
DETIP_NATIVE(sub_8261CB60, CoOpHud__MeUpdateAbilities);

// CoOpHud::Activate(this, player) (name proposed): an enabled hud without the focus takes it for the joining player:
// the player's cursor effects stopped and its join counted (once), its cursor hijacked (or held once more), the prompt
// shown, the hud active and counted, the abilities updated and the selected gamer tag shows its tool. Returns 1, or 0
// when the hud can not take the focus.
uint32_t CoOpHud__Activate(uiCoOpHud_s* self, cursor::cursorMarker_s* player) {
  uiXuiScene_s& scene = self->scene.scene;
  if (self->disabled != 0) {
    scene.takesFocus = 0;
    return 0;
  }
  scene.takesFocus = 1;
  if (scene.focusGiven != 0) {
    scene.takesFocus = 0;
    return 0;
  }
  XuiFocusManager__GiveFocusTo(scene.system->focusManager, scene.id);
  self->player = player;
  scene.focusGiven = 1;
  const cursor::cursorTool_s* tool = cursor::cursorMarkerGetCursor(player)->tool;
  if (!(tool != nullptr && tool->type == kToolCamera) && *cursor::cursorMarkerGetHidden(player) != 1) {
    for (uint32_t wedge = 0; wedge < 2; ++wedge) {
      avatar::avatarInst_s* avatar = cursor::cursorMarkerGetWedge(player, wedge);
      entity::CursorAvatarOf(avatar)->texture->shown = 0;
      entity::entityAvatarPinataCursor_meStopFx(avatar);
    }
    const int32_t sub = support::supportSceneIsThisASubGardenScene(cursor::cursorMarkerGetCursor(player)->base.scene);
    if (sub == 0 || uiGameCanDoGetCurrentSet() == 1) {
      Raise(sub, kCountJoin);
      Raise(sub, kCountAll);
    }
    *cursor::cursorMarkerGetHideHeld(player) = 1;
    *cursor::cursorMarkerGetHidden(player) = 1;
  }
  cursor::cursorInst_s* cursor = cursor::cursorMarkerGetCursor(player);
  const uint32_t hijacks = cursor->busyCount;
  if (hijacks == 0) {
    cursor::cursorInstHijack(cursor, 0, 0, 0, 0);
  } else {
    cursor->busyCount = hijacks + 1;
  }
  entity::XuiControlSetEnable(self->cursor.icon, 1);
  XuiElementSetShow(self->cursor.icon, 1);
  self->cursor.pressed = 1;
  const int32_t counted = uiGameCanDoGetCurrentSet();
  if (counted == 0 || counted == 1) {
    Raise(counted, kCountHud);
    Raise(counted, kCountAll);
  }
  CoOpHud__MeUpdateAbilities(self, 0);
  XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilityShowPage, 1);
  const int32_t selected = self->cursor.index;
  if (selected >= 0) {
    XuiClassPinataGamerTag__SetShowTool(Tag(self, static_cast<uint32_t>(selected)), 1);
  }
  return 1;
}
DETIP_NATIVE(sub_8261CC48, CoOpHud__Activate);

// CoOpHudCursor::Init(this, hud) (name proposed): the cursor of the hud on its first gamer tag: its icon found and given
// the alerts cursor texture, its position and wanted position at the tag, its buttons found.
void CoOpHudCursor__Init(uiCoOpHudCursor_s* self, uiCoOpHud_s* hud) {
  char aid[128];
  self->hud = hud;
  self->index = 0;
  self->icon = 0;
  self->texture = nullptr;
  self->position = {};
  self->wanted = {};
  self->spin = 0.0f;
  uiXuiElementGetChildById(self->hud->scene.scene.handle, u"cursor_icon", &self->icon);
  asset::assetIdPrintf(aid, "aid_texture_pinata_ui_alerts_cursor");
  const void* texture = asset::assetManOpen(aid);
  self->texture = texture;
  uiXuiSystemControlSetTexture_Obj(self->icon, texture);
  self->position.x = hud->tagX;
  self->position.z = 0.0f;
  self->position.y = TagY(hud, static_cast<uint32_t>(self->index));
  self->wanted.x = hud->tagX;
  self->wanted.z = 0.0f;
  self->wanted.y = TagY(hud, static_cast<uint32_t>(self->index));
  uiXuiElementSetPosition(self->icon, &self->position);
  uiXuiElementGetChildById(self->hud->scene.scene.handle, u"cursor_button_U", &self->buttonUp);
  uiXuiElementGetChildById(self->hud->scene.scene.handle, u"cursor_button_D", &self->buttonDown);
  self->pressed = 0;
}
DETIP_NATIVE(sub_8261D3C8, CoOpHudCursor__Init);

// CoOpHudCursor::Tick(this, seconds) (name proposed): the icon spins on; the cursor moves toward its wanted y (snapping
// onto it once within this frame's slow down distance) and the hud's abilities follow whether it still moves.
void CoOpHudCursor__Tick(uiCoOpHudCursor_s* self, float seconds) {
  const double step = static_cast<double>(seconds);
  const float spin = static_cast<float>(static_cast<double>(self->spin) + step);
  self->moving = 1;
  self->spin = spin;
  ml::mlQuat rotation = {};
  d3dx::D3DXQuaternionRotationYawPitchRoll(&rotation, 0.0f, 0.0f, spin);
  uiXuiElementSetRotation(self->icon, &rotation);
  const float slowDown = static_cast<float>(step * static_cast<double>(kSlowDown));
  const float speed = gCursorMoveSpeed;
  const float y = self->position.y;
  const float wanted = self->wanted.y;
  const float low = wanted - slowDown;
  const double direction = (wanted - y) >= 0.0f ? 1.0 : static_cast<double>(kDownward);
  const float sign = static_cast<float>(ml::fpu::ConvertToInt32TowardZero(direction));
  const float moved = y + static_cast<float>(static_cast<double>(sign) * step) * speed;
  self->position.y = moved;
  if (!(moved < low)) {
    const float high = slowDown + wanted;
    if (!(moved > high)) {
      self->position.y = wanted;
      self->moving = 0;
    }
  }
  uiXuiElementSetPosition(self->icon, &self->position);
  CoOpHud__MeUpdateAbilities(self->hud, self->moving == 0 ? 1u : 0u);
}
DETIP_NATIVE(sub_8261D508, CoOpHudCursor__Tick);

namespace {

// The cursor moved to another gamer tag: the old tag's tool hidden, the index stepped, the wanted position set at the new
// tag, whose tool shows.
void MoveTo(uiCoOpHudCursor_s* self, const uiCoOpHud_s* hud, int32_t step) {
  XuiClassPinataGamerTag__SetShowTool(Tag(hud, static_cast<uint32_t>(self->index)), 0);
  self->index += step;
  const uiCoOpHud_s* owner = self->hud;
  const float at = static_cast<float>(self->index);
  self->wanted = {owner->tagX, owner->tagY + owner->tagStep * at, 0.0f};
  XuiClassPinataGamerTag__SetShowTool(Tag(self->hud, static_cast<uint32_t>(self->index)), 1);
}

}  // namespace

// CoOpHudCursor::OnPress(this, control) (name proposed): while the hud shows no message, the up and down buttons move the
// cursor a gamer tag (within the tags). Returns 1 for the buttons, 0 otherwise.
uint32_t CoOpHudCursor__OnPress(uiCoOpHudCursor_s* self, uiXuiHandle control) {
  const uiCoOpHud_s* hud = self->hud;
  if (hud->message != kNoMessage) {
    return 0;
  }
  if (control == self->buttonUp) {
    if (self->index > 0) {
      MoveTo(self, hud, -1);
    }
    return 1;
  }
  if (control == self->buttonDown) {
    if (self->index < hud->tagCount - 1) {
      MoveTo(self, hud, 1);
    }
    return 1;
  }
  return 0;
}
DETIP_NATIVE(sub_8261D618, CoOpHudCursor__OnPress);

// CoOpHud::OnInit(this, init): the hud of scene 106 is the disabled one; an enabled hud pushes itself on the pads' hud
// stack. The four gamer tags ("pic1" to "pic4") found and hidden, showing nobody; the cursor's x and the tags' first y
// and step taken from the first two tags' elements (less 12 and 9); the cursor of an enabled hud set up. The init block
// is not read. Returns 1.
uint32_t CoOpHud__OnInit(uiCoOpHud_s* self, [[maybe_unused]] void* init) {
  self->disabled = self->scene.scene.sceneId == kDisabledSceneId ? 1 : 0;
  if (self->disabled == 0) {
    const uint8_t count = uiGamePadHudGetCount();
    uiGamePadHudSet(count, &self->scene.scene);
    uiGamePadHudSetCount(static_cast<uint8_t>(uiGamePadHudGetCount() + 1u));
  }
  for (uint32_t index = 0; index < kCoOpHudTags; ++index) {
    uiXuiHandle found = 0;
    gl::glStringUnicodePrintf(uiTextBuffer(), kUiTextBufferSize, u"pic%u", index + 1u);
    uiXuiElementGetChildById(self->scene.scene.handle, uiTextBuffer(), &found);
    uiXuiGamerTag_s* tag = XuiClassPinataGamerTag___MeEnsureXuiClassPinataGamerTag(found);
    self->tags[index] = tag;
    XuiElementSetShow(TagHandle(tag), 0);
    self->tagKeys[index] = kNoTagKey;
  }
  self->scene.scene.takesFocus = 0;
  self->tagCount = -1;

  // The first tag's element position. Retail quirk: without it the frame's words are read as they are; natively 0.
  ml::mlVec position = {};
  uiXuiClass_s* elementClass = uiXuiElementClass();
  const uiXuiHandle first = TagHandle(Tag(self, 0));
  if (ElementObjectOfClass(first, elementClass) != nullptr) {
    uiXuiElementGetPosition(first, &position);
  }

  // The second tag's element y, or the first one's again.
  const uiXuiHandle second = TagHandle(Tag(self, 1));
  float secondY = position.y;
  if (ElementObjectOfClass(second, elementClass) != nullptr) {
    ml::mlVec secondPosition = {};
    uiXuiElementGetPosition(second, &secondPosition);
    secondY = secondPosition.y;
  }
  self->tagStep = secondY - position.y;
  self->tagX = position.x - kTagMarginX;
  self->tagY = position.y - kTagMarginY;
  if (self->disabled == 0) {
    CoOpHudCursor__Init(&self->cursor, self);
  }
  self->message = kNoMessage;
  self->scene.scene.wantsInput = 1;
  ClearTags(self);
  return 1;
}
DETIP_NATIVE(sub_8261B950, CoOpHud__OnInit);

// CoOpHud::GameMessageHandler(this, msg): the gamer tags changing (127, 128) clear every tag; an enabled hud whose
// cursor is still takes the ui actions: close (82) deactivates it, 147, 143 and 144 show the permissions, kick and
// purchase messages, 146 shows the selected tag's gamer card. Losing the focus (660) while it takes it deactivates it
// (the focus let go), unless the message keeps it while active, which only clears handled. (The original answers what
// its last call left in r3.)
void CoOpHud__GameMessageHandler(uiCoOpHud_s* self, obj::objMsg_s* msg) {
  const uint32_t id = msg->id;
  if (id >= kMsgTagsChangedFirst && id <= kMsgTagsChangedLast) {
    ClearTags(self);
    return;
  }
  if (id == kMsgUiAction) {
    if (self->disabled != 0 || self->cursor.moving != 0) {
      return;
    }
    auto* action = reinterpret_cast<CoOpHudActionMsg_s*>(msg);
    const uint32_t which = action->action != nullptr ? *action->action : kNoAction;
    switch (which) {
      case kActionClose:
        CoOpHud__Deactivate(self);
        break;
      case kAbilityPermissions:
        CoOpHud__MeShowMessage(self, 1);
        break;
      case kAbilityKick:
        CoOpHud__MeShowMessage(self, 0);
        break;
      case kAbilityPurchase:
        CoOpHud__MeShowMessage(self, 2);
        break;
      case kAbilityGamerCard: {
        const uint8_t key = static_cast<uint8_t>(self->tagKeys[self->cursor.index]);
        const uint64_t xuid = live::liveSessionGroupUserGetId(kSessionCurrent, key);
        platform::online::ShowGamerCardUI(static_cast<uint32_t>(live::liveUserGroupGetDefault()), xuid);
        break;
      }
      default:
        return;
    }
    action->handled = 1;
    return;
  }
  if (id == kMsgFocusLost) {
    if (self->disabled != 0 || self->scene.scene.takesFocus == 0) {
      return;
    }
    auto* focus = reinterpret_cast<CoOpHudFocusMsg_s*>(msg);
    if (focus->keep != 0 && self->cursor.pressed != 0) {
      focus->handled = 0;
      return;
    }
    self->scene.scene.childScene = 0xFFFFFFFFu;
    CoOpHud__Deactivate(self);
  }
}
DETIP_NATIVE(sub_8261C7C8, CoOpHud__GameMessageHandler);

// CoOpHud::Deactivate(this): an enabled hud holding the focus lets it go, its open count lowered, the joining player's
// effects back and its cursor's hijack released (fully on the last one), the prompt hidden and the hud inactive; every
// gamer tag's tool hidden. (The original answers what the last tool hide left in r3.)
void CoOpHud__Deactivate(uiCoOpHud_s* self) {
  uiXuiScene_s& scene = self->scene.scene;
  if (self->disabled == 0) {
    if (scene.takesFocus != 0) {
      if (scene.focusGiven != 0) {
        XuiFocusManager___MeRemoveHandle(scene.system->focusManager, scene.id);
        scene.focusGiven = 0;
      }
      LowerOpenCounts(kCountHud);
      RestorePlayerFx(self->player);
      cursor::cursorInst_s* cursor = cursor::cursorMarkerGetCursor(self->player);
      if (cursor->busyCount == 1) {
        Unhijack(cursor);
      }
      --cursor->busyCount;
    }
    scene.takesFocus = 0;
    entity::XuiControlSetEnable(self->cursor.icon, 0);
    XuiElementSetShow(self->cursor.icon, 0);
    self->cursor.pressed = 0;
  }
  for (uint32_t index = 0; index < kCoOpHudTags; ++index) {
    XuiClassPinataGamerTag__SetShowTool(Tag(self, index), 0);
  }
}
DETIP_NATIVE(sub_8261CE20, CoOpHud__Deactivate);

// CoOpHud::OnTick(this, seconds): an enabled hud hides while a ui state that hides it is open. Otherwise the hud shows,
// with the own gamer tag (an enabled hud) and one tag per joined session member, the rest hidden. When tags went, the
// selection steps back onto the last one (or the first, deactivating the hud); the active hud's cursor ticks. Last, an
// enabled hud that takes the focus deactivates while a player is in a shop, or hands the interface back to the button
// menu when the garden's couch cursor owns the ui's scene.
void CoOpHud__OnTick(uiCoOpHud_s* self, float seconds) {
  if (self->disabled == 0 && UiStateHidesHud()) {
    if (entity::scenecontrol::mateminigame::XuiElementIsShown(self->scene.scene.handle) != 0) {
      XuiElementSetShow(self->scene.scene.handle, 0);
    }
  } else {
    TickTags(self, seconds);
  }
  FinishTick(self);
}
DETIP_NATIVE(sub_8261BBB0, CoOpHud__OnTick);

}  // namespace detip::native::ui
