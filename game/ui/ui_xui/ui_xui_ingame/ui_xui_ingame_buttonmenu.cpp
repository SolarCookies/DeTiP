// ui_xui_ingame_buttonmenu, native: ButtonMenu (scene 125), the button prompts panel of the garden: two panels (156
// bytes each, at +640 and +796), the player's and the couch player's, each showing the actions of an avatar (through
// the commands text of its class) or of a focused scene in five slot buttons, with their art, their fades, the holds
// and the couch panel's slide. The retail link order also files three of the cursor's cookie cutter steps here (at the
// end of the file).

#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>

#include "core/big_endian.h"
#include "core/native.h"
#include "game/app/app_access.h"
#include "game/app/app_frame_rate.h"
#include "game/app/app_scene.h"
#include "game/asset/asset.h"
#include "game/cursor/cursor.h"
#include "game/cursor/cursor_cookiecutter_types.h"
#include "game/cursor/cursor_tool/cursor_tool_bag.h"
#include "game/ds/ds_list.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_cursor/entity_avatar_pinata_cursor.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_seed/entity_avatar_pinata_seed.h"
#include "game/garden/garden.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/loc/loc.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/modding/avatars/interact.h"
#include "game/modding/worlds/mod_worlds.h"
#include "game/obj/obj.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/player/player.h"
#include "game/scene/scene_access.h"
#include "game/scene/scene_pinata.h"
#include "game/stats/stats_types.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_msg.h"
#include "game/ui/ui_system.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_controls.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_support.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_buttonmenu.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_buttonmenu/ui_xui_ingame_buttonmenu_proxy.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_buttonmenu_cursor.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_buttonmenu_pending.h"
#include "game/ui/ui_xui/ui_xui_system.h"
#include "math/math_trig.h"
#include "ml/ml_constants.h"
#include "ml/ml_fpu.h"

namespace detip::native::ui {

namespace {

using ml::fpu::MulAdd;
using ml::fpu::NegMulSub;

constexpr uint32_t kSceneId = 125;

// The class statics GetObjectFromHandle looks up (0x83D1FA8C and its base 0x83D1FA88).
uiXuiClassStatics_s gButtonMenuClass;

// The action each of the five slots shows of an action group (0x820D3204): actions 0, 1, 2, 3 and 5.
constexpr uint32_t kSlotActions[kButtonMenuSlots] = {0, 1, 2, 3, 5};

// The slot keys (VK_PAD_A, B, X, Y and BACK), the key a button without art answers to, and the couch actions' keys
// (VK_PAD_DPAD_LEFT, RIGHT and UP).
constexpr uint32_t kSlotKeys[kButtonMenuSlots] = {22528, 22529, 22530, 22531, 22549};
constexpr uint32_t kKeyNone = 22608;
constexpr uint32_t kKeyJoin = 22546;
constexpr uint32_t kKeyLeave = 22547;
constexpr uint32_t kKeySwap = 22544;
constexpr uint32_t kKeyStart = 22545;     // VK_PAD_DPAD_DOWN: asks for the player activity
constexpr uint32_t kKeyFirst = 22528;     // VK_PAD_A
constexpr uint32_t kKeyLast = 55;         // the last key past VK_PAD_A a button maps

// The actions and messages the menu knows.
constexpr uint32_t kNoAction = 220;
constexpr uint32_t kActionShowPage = 194;
constexpr uint32_t kActionUseTool = 14;
constexpr uint32_t kActionPickUp = 12;
constexpr uint32_t kActionCouchFirst = 207;
constexpr uint32_t kMsgQueryActionEnabled = 292;
constexpr uint32_t kMsgActionChanged = 293;
constexpr uint32_t kMsgScenePress = 294;
constexpr uint32_t kMsgSceneExecute = 295;
constexpr uint32_t kMsgActionRefresh = 297;
constexpr uint32_t kMsgActionCancelled = 298;
constexpr uint32_t kMsgShowAvatar = 301;
constexpr uint32_t kMsgCursorBag = 303;
constexpr uint32_t kMsgCursorJournal = 304;
constexpr uint32_t kMsgAvatarGone = 160;
constexpr uint32_t kMsgFinderChanged = 661;
constexpr uint32_t kSessionDefault = 101;

// The tag classes and modes the panels' texts depend on.
constexpr int32_t kClassHome = 11;
constexpr int32_t kClassHeld = 10;
constexpr int32_t kClassProp = 27;
constexpr int32_t kClassSeed = 28;
constexpr int32_t kClassGardenTile = 29;
constexpr int32_t kTagClassCouchPlayer = 32;
constexpr int32_t kClassSignpost = 40;
constexpr int32_t kClassStore = 41;
constexpr int32_t kNoClass = 46;
constexpr int32_t kTagAny = 173;
constexpr uint32_t kModeStoreSelected = 2;
constexpr uint32_t kModeVisit = 3;
constexpr uint32_t kModeHeld = 10;
constexpr uint32_t kModePacking = 19;
constexpr uint32_t kModeClassOnly = 20;
constexpr uint32_t kModeHomeOwn = 21;
constexpr uint32_t kModeHomeOther = 22;
constexpr int32_t kTagWishingWell = 798;
constexpr int32_t kTagTagEditor = 906;
constexpr int32_t kTagHowToLink = 917;
constexpr int32_t kTagSignpostFirst = 2167;
constexpr int32_t kTagSignpostLast = 2169;
constexpr int32_t kAnyState = 29;
constexpr int32_t kStartMode = 3;
constexpr uint8_t kNoPanelUser = 66;
constexpr uint32_t kAnyUser = 255;
constexpr uint32_t kTextSize = 256;

// The guide's player stats asked before the couch actions and the hot swap tools they pick.
constexpr uint32_t kStatHotSwaps[] = {4767, 4768, 4766};
constexpr uint32_t kHotSwapTools[] = {1, 3, 2};

// The scenes that move with the menu: the couch social menu (136) and the button prompt overlay (126).
constexpr uint32_t kFollowScenes[] = {136, 126};

// The couch panel's slide: an x offset of 1004 out of the way, 502 halfway, eased by 1 - 2t over half a second.
constexpr float kSlideOut = 1004.0f;     // 0x8216197C
constexpr float kSlideHalf = 502.0f;     // 0x82161980
constexpr float kSlideRate = 2.0f;       // 0x820E6F80
constexpr float kSlideHalfTime = 0.5f;   // 0x820CC70C
constexpr uint32_t kPropValColour = 6;   // XUI_PROPVAL color

// The players' session keys (0x83DC1F70, nine bytes): the first is the box's own player's.
constexpr uint32_t kPlayerKeyCount = 9;

// A slot art's default text colour (0x820E8FF8: 0xFFFFFFFF, every channel full).
constexpr uint8_t kDefaultTextColourChannel = 0xFF;

// The held action of each panel (0x83D1FA60, 20 bytes each).
uiButtonMenuHeldAction_s gHeldActions[kButtonMenuPanels];

// The messages the menu builds and reads. An action's message to a scene (294 pressed, 295 executed, 298 cancelled):
// the action, the hold (or the user; as wide as the trigger pointer support::supportPinataMsgAction_s has there), the
// result and the user byte.
struct ButtonMenuActionMsg_s {
  obj::objMsg_s head;
  Ptr<uiButtonMenuAction_s> action;  // +4
  uint64_t hold;                     // +8
  uint32_t result;                   // +12
  uint8_t user;                      // +16
  uint8_t unknown_11[3];
  uint32_t secondPlayer;             // the receivers' last word, 0
};

// 292: an avatar asked whether an action is enabled.
struct ButtonMenuQueryMsg_s {
  obj::objMsg_s head;
  uint32_t action;   // +4
  uint32_t answer;   // +8
  uint32_t cleared;  // +12
  uint32_t couch;    // +16
  Ptr<player::playerInst_s> player;  // +20
};

// 160 and 293: an avatar (and 293's action id). 297 is read as its sender lays it out
// (support::supportPinataMsgActionModify_s): the avatar, and the reply naming the action in the avatar's table.
struct ButtonMenuAvatarMsg_s {
  obj::objMsg_s head;
  Ptr<avatar::avatarInst_s> avatar;  // +4
  uint32_t action;                   // +8 293's action id
};

// 301 (supportPinataMsgCursorHasNewTarget_s): an avatar to show in a mode, forced or not, for a scene state, on the
// couch panel or not.
struct ButtonMenuShowMsg_s {
  obj::objMsg_s head;
  uint32_t mode;                     // +4
  Ptr<avatar::avatarInst_s> avatar;  // +8
  Ptr<avatar::avatarInst_s> previous;  // +12 the one before
  uint32_t forced;                   // +16
  int32_t state;                     // +20
  uint32_t couch;                    // +24
};

uiXuiHandleManager_s* HandleManager(const uiButtonMenu_s* self) {
  return self->scene.scene.system->handleManager;
}

uiButtonMenuPanel_s* CouchPanel(uiButtonMenu_s* self) {
  return &self->panels[1];
}

bool IsCouch(uiButtonMenu_s* self, const uiButtonMenuPanel_s* panel) {
  return panel == CouchPanel(self);
}

// The scene the scene stack's unit of a scene holds in its id (the inlined walk of g_appSceneWorkspace's units from
// +144); kAnyState when none holds it.
int32_t SceneStateOf(const app::appScene_s* scene) {
  const app::appSceneWorkspace_s* workspace = app::appSceneGetWorkspace();
  for (const app::appSceneUnit_s& unit : workspace->scenes) {
    if (unit.scene.get() == scene) {
      return unit.id;
    }
  }
  return kAnyState;
}

// The game scene's fallback (the drawn unit's scene, g_appSceneWorkspace +3172), null for none.
app::appScene_s* FallbackScene() {
  const app::appSceneUnit_s* unit = app::appSceneGetWorkspace()->reallyActiveScene;
  return unit != nullptr ? unit->scene.get() : nullptr;
}

// A scene's cursor of its pinata workspace's cursor block (slot 0 the player's, +20; slot 1 the couch player's, +24).
// The original adds 2280 to the pinata workspace's address and tests the sum; natively a scene without a pinata
// workspace has none.
cursor::cursorInst_s* SceneCursor(const app::appScene_s* scene, uint32_t slot) {
  if (scene == nullptr) {
    return nullptr;
  }
  scene::scenePinata_s* pinata = app::appSceneGetPinata(scene);
  return pinata != nullptr ? scene::scenePinataGetUiGameCursor(pinata, slot) : nullptr;
}

// The panel's cursor: the couch player's or the player's, of the avatar's scene (else the game scene's fallback), else
// of the scene in state 1.
cursor::cursorInst_s* PanelCursor(const avatar::avatarInst_s* avatar, bool couch) {
  const uint32_t slot = couch ? 1u : 0u;
  app::appScene_s* scene = avatar->scene;
  if (scene == nullptr) {
    scene = FallbackScene();
  }
  cursor::cursorInst_s* cursor = SceneCursor(scene, slot);
  if (cursor != nullptr) {
    return cursor;
  }
  return SceneCursor(app::appSceneGetSceneInState(1), slot);
}

// The player the hot swap checks ask: the tutorial player when there is one, else the local player.
player::playerInst_s* HotSwapPlayer() {
  const player::playerInstWorkspace_s* workspace = player::playerGetWorkspace();
  return workspace->tutorialPlayer != nullptr ? workspace->tutorialPlayer.get() : workspace->localPlayer.get();
}

// Whether the cursor's session key is the first player's (the inlined scan of the nine keys at 0x83DC1F70).
bool IsFirstPlayerKey(const cursor::cursorInst_s* cursor) {
  for (uint32_t index = 0; index < kPlayerKeyCount; ++index) {
    if (player::playerMainGetKeys()[index] == cursor->sessionKey) {
      return index == 0;
    }
  }
  return false;
}

// A scene instance's game message handler (vtable +104).
void SendToScene(uiXuiScene_s* instance, obj::objMsg_s* msg) {
  instance->vtable->gameMessageHandler(instance, msg);
}

// An avatar's message handler (its object functions' message, vtable +12).
void SendToAvatar(avatar::avatarInst_s* avatar, obj::objMsg_s* msg) {
  avatar->objectInstance.func->message(&avatar->objectInstance, msg);
}

// The panel's scene object (the handle manager's element of the panel's scene id, as XuiClass_Scene_Pinata).
uiXuiScenePinata_s* PanelSceneObject(uiButtonMenu_s* self, uint32_t scene) {
  const uint32_t handle = uiXuiHandleManagerGetObj(HandleManager(self), scene);
  return static_cast<uiXuiScenePinata_s*>(entity::scenecontrol::XuiClass_Scene_Pinata__GetObjectFromHandle(handle));
}

// An action held for a panel (0x83D1FA60, the couch panel's 20 bytes on).
uiButtonMenuHeldAction_s* HeldActionOf(uiButtonMenu_s* self, const uiButtonMenuPanel_s* panel) {
  return &gHeldActions[IsCouch(self, panel) ? 1 : 0];
}

// The art closed (its data's unit) and forgotten.
void CloseArt(Ptr<const void>& art) {
  asset::assetManCloseUnitX(asset::meFindUnitByData(art));
  art = nullptr;
}

// The entry of the menu's scene id in the guide's list of alerts showing the guide text (the pinata ui system's +48),
// null for none.
uint32_t* FindGuideScene(uint32_t sceneId) {
  ds::dsList2_s& guide = uiSystemPinataGetState()->guideAlerts;
  for (uint8_t* entry = guide.base; entry < guide.top.get(); entry += sizeof(uint32_t)) {
    uint32_t* id = reinterpret_cast<uint32_t*>(entry);
    if (*id == sceneId) {
      return id;
    }
  }
  return nullptr;
}

// The name of a class, "Unknown" for none.
const char* ClassName(int32_t tagClass) {
  return tagClass == kNoClass ? "Unknown" : support::supportPinataTagClassName(tagClass);
}

// The text asset name of the commands of an avatar's class (or tag) and mode, or one of the named texts.
void PrintCommandsAid(char* aid, int32_t tagClass, int32_t tag, uint32_t mode) {
  const auto byClass = [&](int32_t classify, const char* name, const char* modeName) {
    asset::assetIdPrintf(aid, "aid_loctext_pinata_text_commands_%s_%s_%s", support::supportPinataTagClassifyGetClassObjType(classify), name, modeName);
  };
  const auto byTag = [&](int32_t classify) {
    byClass(classify, support::supportPinataTagName(tag), uiActionGetModeName(mode));
  };
  if (mode - 2 <= 18) {
    if (mode == kModeStoreSelected) {
      if (tagClass == kClassStore) {
        asset::assetIdPrintf(aid, "aid_loctext_pinata_text_commands_avatar_zzstore_main_selected");
        return;
      }
    } else if (mode == kModeVisit) {
      if (tagClass == kClassProp) {
        const char* named = tag == kTagWishingWell ? "aid_loctext_pinata_text_commands_avatar_prop_wishingwell" : tag == kTagTagEditor ? "aid_loctext_pinata_text_commands_avatar_prop_tageditorpostselected" : tag == kTagHowToLink ? "aid_loctext_pinata_text_commands_avatar_prop_howtolinkselected" : nullptr;
        if (named != nullptr) {
          asset::assetIdPrintf(aid, named);
          return;
        }
      } else if (tagClass == kClassSignpost) {
        if (tag >= kTagSignpostFirst && tag <= kTagSignpostLast) {
          byTag(kClassSignpost);
        } else if (const modding::worlds::ModWorld* const world = modding::worlds::ModWorldOfSign(tag)) {
          asset::assetIdPrintf(aid, "%s", world->commands.c_str());
        } else {
          asset::assetIdPrintf(aid, "aid_loctext_pinata_text_commands_avatar_zzsignpost_frontend");
        }
        return;
      } else if (tagClass == kClassStore) {
        byTag(tagClass);
        return;
      }
    } else if (mode == kModePacking) {
      asset::assetIdPrintf(aid, "aid_loctext_pinata_text_commands_avatar_zzstore_packing");
      return;
    } else if (mode == kModeClassOnly) {
      byClass(tagClass, ClassName(tagClass), uiActionGetModeName(5));
      return;
    }
  }
  byClass(tagClass, ClassName(tagClass), uiActionGetModeName(mode));
}

// The kind of the tool an avatar's action 14 uses: its juice's (+120) stats' (+48) food word (statsCommon_s, +704 on
// the console). Retail quirk: without an avatar, stats or common block the kind is read at a guest address near 0;
// natively it reads as 0.
int32_t AvatarToolKind(const avatar::avatarInst_s* avatar) {
  if (avatar == nullptr) {
    return 0;
  }
  const auto* juice = static_cast<const pinatajuice::pinatajuiceInst_s*>(avatar->_teamData.get());
  if (juice == nullptr || juice->statsUnit == nullptr) {
    return 0;
  }
  const stats::statsCommon_s* common = juice->statsUnit->common;
  if (common == nullptr) {
    return 0;
  }
  return common->food;
}

// The couch panel's say on an enabled action id (its first jump table, on id - 1): 1, 26 and 134 never; 2 only on an
// avatar panel's avatar without a tag class or with tag 173; any other keeps enabled.
uint32_t CouchPanelEnable(const uiButtonMenuPanel_s* panel, uint32_t id, uint32_t enabled) {
  if (id - 1 > 133) {
    return enabled;
  }
  if (id == 1 || id == 26 || id == 134) {
    return 0;
  }
  if (id != 2) {
    return enabled;
  }
  if (panel->kind != kButtonMenuPanelAvatar) {
    return 0;
  }
  const avatar::avatarInst_s* avatar = panel->avatar;
  if (avatar == nullptr) {
    return 0;
  }
  return avatar->_pinata.tagClass == 0 || avatar->_pinata.tag == kTagAny ? 1u : 0u;
}

// The couch panel's controls of slots 0 to 2 (right, left and up), each enabled unless it is the action's own.
void EnableCouchControl(const uiButtonMenuPanel_s* panel, uint32_t slot, uint32_t id) {
  if (slot < 1) {
    entity::XuiControlSetEnable(panel->dpadRight, id - 208 != 0 ? 1u : 0u);
  } else if (slot == 1) {
    entity::XuiControlSetEnable(panel->dpadLeft, id - 207 != 0 ? 1u : 0u);
  } else if (slot < 3) {
    entity::XuiControlSetEnable(panel->dpadUp, id == 209 || id == 211 ? 0u : 1u);
  }
}

// The couch panel's control of a slot (0 right, 1 left, 2 up).
uiXuiHandle CouchControl(const uiButtonMenuPanel_s* panel, uint32_t slot) {
  return slot < 1 ? panel->dpadRight : slot == 1 ? panel->dpadLeft : panel->dpadUp;
}

// A slot's art put on its button: the press key, the visual's textures (button, flash, leaf) and its text's colour.
void ShowSlotArt(uiXuiButton_s* button, const uiButtonMenuArt_s* art, uint32_t key) {
  uiXuiHandle child = 0;
  uint32_t propertyId = 0;
  uiXuiPropValue_s value = {};
  XuiClass_Button_c__SetPressKey(button, key);
  const uiXuiHandle* handle = &button->impl.handle;
  if (uiXuiControlGetVisual(*handle, &child) < 0) {
    CXuiControl__AttachVisual(handle);
    uiXuiControlGetVisual(*handle, &child);
  }
  const uiXuiHandle visual = child;
  uiXuiSystemControlSetTexture_Obj(*handle, art->button);
  uiXuiElementGetChildById(visual, u"flash", &child);
  uiXuiSystemImageElementSetTexture(child, art->flash);
  uiXuiElementGetChildById(visual, u"leaf", &child);
  uiXuiSystemImageElementSetTexture(child, art->leaf);
  uiXuiElementGetChildById(visual, u"text", &child);
  const uiXuiHandle text = child;
  uiXuiObjectGetPropertyId(text, u"TextColor", &propertyId);
  uiXuiObjectGetProperty(text, propertyId, 0, &value);
  const uint32_t red = art->colour[0];
  const uint32_t green = art->colour[1];
  const uint32_t blue = art->colour[2];
  const uint32_t alpha = art->colour[3];
  uiXuiPropValueClear(&value);
  value.type = kPropValColour;
  value.value = (alpha << 24) | (red << 16) | (green << 8) | blue;
  uiXuiObjectSetProperty(text, propertyId, 0, &value);
  uiXuiPropValueClear(&value);
}

// The panel's slot whose button shows the action id (its action's first word), -1 for none.
int32_t SlotShowingAction(const uiButtonMenuPanel_s* panel, uint32_t id) {
  for (uint32_t slot = 0; slot < kButtonMenuSlots; ++slot) {
    const uiXuiButton_s* button = panel->slots[slot].button;
    if (button == nullptr) {
      continue;
    }
    const uiButtonMenuAction_s* action = uiXuiButtonGetAction(button);
    if (action != nullptr && id == action->action) {
      return static_cast<int32_t>(slot);
    }
  }
  return -1;
}

// A slot's held action copied (unless it is the held block itself).
void HoldAction(uiButtonMenuHeldAction_s* held, const uiButtonMenuAction_s* action) {
  if (&held->action != action) {
    std::memcpy(&held->action, action, sizeof(uiButtonMenuAction_s));
  }
}

// ButtonMenu's table (vtbl_ButtonMenu 0x821507B0): the pinata scene's with the menu's slots and SetPosition (+0x9C).
// The hold slots (+0x40, +0x44) take a control's (control, key, user), stored cast as the scene's base does.
const uiButtonMenuFuncs_s* ButtonMenuFuncs() {
  return ClassTable<uiButtonMenuFuncs_s>([](uiButtonMenuFuncs_s& table) {
    table.scene = *XuiClass_Scene_PinataGetFuncs();
    table.scene.canHandleButton = +[](uiXuiScene_s* scene, uiXuiHandle control, uint32_t key, uint32_t user) { return ButtonMenu___MeCanHandleButton(SceneAs<uiButtonMenu_s>(scene), control, key, user); };
    table.scene.onInit = +[](uiXuiScene_s* scene, void* init) { return ButtonMenu__OnInit(SceneAs<uiButtonMenu_s>(scene), init); };
    table.scene.onDestroy = +[](uiXuiScene_s* scene) { ButtonMenu__OnDestroy(SceneAs<uiButtonMenu_s>(scene)); };
    table.scene.onTick = +[](uiXuiScene_s* scene, float seconds) { ButtonMenu__OnTick(SceneAs<uiButtonMenu_s>(scene), seconds); };
    table.scene.onClosed = +[](uiXuiScene_s* scene) { ButtonMenu__OnCloseHide(SceneAs<uiButtonMenu_s>(scene)); };
    const uiXuiSceneButtonFunc holdStart = +[](uiXuiScene_s* scene, uiXuiHandle control, uint32_t key, uint32_t user) { return ButtonMenu__OnHoldStart(SceneAs<uiButtonMenu_s>(scene), control, key, user); };
    const uiXuiSceneButtonFunc holdEnd = +[](uiXuiScene_s* scene, uiXuiHandle control, uint32_t key, uint32_t user) { return ButtonMenu__OnHoldEnd(SceneAs<uiButtonMenu_s>(scene), control, key, user); };
    table.scene.slot40 = reinterpret_cast<uiXuiSceneAnswerFunc>(reinterpret_cast<void (*)()>(holdStart));
    table.scene.slot44 = reinterpret_cast<uiXuiSceneAnswerFunc>(reinterpret_cast<void (*)()>(holdEnd));
    table.scene.onNotifyPress = +[](uiXuiScene_s* scene, uiXuiHandle control, uint32_t key, uint32_t user) { return ButtonMenu__OnPress(SceneAs<uiButtonMenu_s>(scene), control, key, user); };
    table.scene.onNotifyKeyCancel = +[](uiXuiScene_s* scene, uiXuiHandle control, uint32_t key, uint32_t user) { return ButtonMenu__OnPressRepeat(SceneAs<uiButtonMenu_s>(scene), control, key, user); };
    table.scene.onNotifyKeyUp = +[](uiXuiScene_s* scene, uiXuiHandle control, uint32_t key, uint32_t user) { return ButtonMenu__OnPressing(SceneAs<uiButtonMenu_s>(scene), control, key, user); };
    table.scene.gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { ButtonMenu__GameMessageHandler(SceneAs<uiButtonMenu_s>(scene), msg); };
    table.scene.getEmptyText = +[](uiXuiScene_s* scene) { return ButtonMenu__MeGetButtonText(SceneAs<uiButtonMenu_s>(scene)); };
    table.scene.slot90 = +[](uiXuiScene_s* scene) { ButtonMenu__meRestartCouchPulse(SceneAs<uiButtonMenu_s>(scene)); };
    table.scene.slot94 = +[](uiXuiScene_s* scene) { ButtonMenu___MeHideButtonPrompts(SceneAs<uiButtonMenu_s>(scene)); };
    table.setPosition = ButtonMenu__SetPosition;
  });
}

const uiButtonMenuFuncs_s* FuncsOf(const uiButtonMenu_s* self) {
  return reinterpret_cast<const uiButtonMenuFuncs_s*>(self->scene.scene.vtable.get());
}

}  // namespace

// ButtonMenu::GetObjectFromHandle(handle): the button menu object of the XUI handle, the class looked up on the first
// call.
uiButtonMenu_s* ButtonMenu__GetObjectFromHandle(uiXuiHandle handle) {
  return static_cast<uiButtonMenu_s*>(ObjectOfClass(handle, gButtonMenuClass, u"ButtonMenu", u"XuiScene"));
}
DETIP_NATIVE(sub_822C57D0, ButtonMenu__GetObjectFromHandle);

// The focus manager's callback (unnamed in IDA)(from, to, proxy): the proxy's focus change with its arguments turned
// around.
void ButtonMenu__NotifyFocusChange(uint32_t from, uint32_t to, void* proxy) {
  XuiButtonMenuProxy__NotifyFocusChange(static_cast<XuiButtonMenuProxy_s*>(proxy), from, to);
}
DETIP_NATIVE(sub_825E4C78, ButtonMenu__NotifyFocusChange);

// ButtonMenu::CreateInstance(handle, out): a new button menu made by its constructor. kXuiOk, or kXuiOutOfMemory.
int32_t ButtonMenu__CreateInstance(uiXuiHandle object, void** out) {
  uiButtonMenu_s* block = AllocInstance<uiButtonMenu_s>(out);
  if (block == nullptr) {
    return kXuiOutOfMemory;
  }
  uiButtonMenu_s* menu = ButtonMenu__ButtonMenu(block);
  if (menu == nullptr) {
    return kXuiOutOfMemory;
  }
  menu->scene.scene.handle = object;
  *out = menu;
  return kXuiOk;
}
DETIP_NATIVE(sub_825E4C90, ButtonMenu__CreateInstance);

// ButtonMenu::ButtonMenu(this): the pinata scene 125 and the menu's fields cleared, both panels showing nothing (no
// scene, two buttons). Returns this.
uiButtonMenu_s* ButtonMenu__ButtonMenu(uiButtonMenu_s* self) {
  XuiClass_Scene_Pinata__XuiClass_Scene_Pinata(&self->scene, static_cast<int32_t>(kSceneId));
  self->scene.scene.vtable = &ButtonMenuFuncs()->scene;
  for (uiButtonMenuPanel_s& panel : self->panels) {
    for (uiXuiHandle& button : panel.buttons) {
      button = 0;
    }
    panel.dpadLeft = 0;
    panel.dpadRight = 0;
    panel.dpadUp = 0;
    panel.leftThumb = 0;
    panel.rightThumb = 0;
  }
  self->slideTime = 0.0f;
  self->proxy = nullptr;
  self->slideKind = 0;
  self->panels[0].locked = 0;
  self->panels[0].kind = kButtonMenuPanelNone;
  self->panels[0].avatar = nullptr;
  self->panels[0].commands = nullptr;
  self->panels[0].scene = 0xFFFFFFFFu;
  self->panels[0].sceneCommands = nullptr;
  self->panels[0].frozen = 0;
  self->panels[1].locked = 0;
  self->panels[1].kind = kButtonMenuPanelNone;
  self->panels[1].avatar = nullptr;
  self->panels[1].commands = nullptr;
  self->panels[1].scene = 0xFFFFFFFFu;
  self->panels[1].sceneCommands = nullptr;
  self->panels[1].frozen = 0;
  return self;
}
DETIP_NATIVE(sub_825E4D00, ButtonMenu__ButtonMenu);

// ButtonMenu::OnCloseHide(this): both panels' avatars forgotten, their commands texts closed and their scenes let go.
void ButtonMenu__OnCloseHide(uiButtonMenu_s* self) {
  for (uiButtonMenuPanel_s& panel : self->panels) {
    const void* commands = panel.commands;
    panel.avatar = nullptr;
    if (commands != nullptr) {
      CloseArt(panel.commands);
    }
    panel.scene = 0xFFFFFFFFu;
    panel.sceneCommands = nullptr;
  }
}
DETIP_NATIVE(sub_825E57A0, ButtonMenu__OnCloseHide);

// A button's art opened from its params record (unnamed in IDA)(this, out, record): the three textures of the record's
// aids and its four colour bytes.
void ButtonMenu__OpenButtonArt([[maybe_unused]] uiButtonMenu_s* self, uiButtonMenuArt_s* out, const uiButtonMenuArtRecord_s* record) {
  out->button = asset::assetManOpen_821D1CD0(record->buttonAid);
  out->leaf = asset::assetManOpen_821D1CD0(record->leafAid);
  out->flash = asset::assetManOpen_821D1CD0(record->flashAid);
  for (uint32_t index = 0; index < 4; ++index) {
    out->colour[index] = record->colour[index];
  }
}
DETIP_NATIVE(sub_825E5C58, ButtonMenu__OpenButtonArt);

// A panel's buttons refreshed (unnamed in IDA)(this, scene, scenePanel, changed): the scene's action command text taken
// again when the scene's actions changed, then the five slots refreshed.
void ButtonMenu__RefreshPanel(uiButtonMenu_s* self, [[maybe_unused]] uint32_t scene, uint32_t scenePanel, uint32_t changed) {
  uiButtonMenuPanel_s* panel = &self->panels[scenePanel != 0 ? 1 : 0];
  if (changed != 0) {
    panel->sceneCommands = XuiClass_Scene_Pinata__GetActionCommandLoctext(PanelSceneObject(self, panel->scene));
  }
  for (uint32_t slot = 0; slot < kButtonMenuSlots; ++slot) {
    ButtonMenu___MeRefreshState(self, panel, slot);
  }
}
DETIP_NATIVE(sub_825E65F0, ButtonMenu__RefreshPanel);

// ButtonMenu::_MeUpdateGameSceneness(this, panel): the menu counts as busy (the descriptor's word the scenes share with
// it) when the player panel is an avatar's or shows no scene; for a scene's it takes the scene's.
void ButtonMenu___MeUpdateGameSceneness(uiButtonMenu_s* self, uiButtonMenuPanel_s* panel) {
  if (panel == CouchPanel(self)) {
    return;
  }
  const int32_t kind = panel->kind;
  if (kind != kButtonMenuPanelAvatar) {
    if (kind != kButtonMenuPanelScene) {
      return;
    }
    if (static_cast<int32_t>(panel->scene) != -1) {
      const uiXuiScene_s* instance = XuiSystem_c__GetInstance(HandleManager(self), panel->scene);
      self->scene.scene.desc.busy = instance->desc.busy;
      return;
    }
  }
  self->scene.scene.desc.busy = 1;
}
DETIP_NATIVE(sub_825E6728, ButtonMenu___MeUpdateGameSceneness);

// ButtonMenu::_MeGetSceneActionEnabled(this, scene, action): whether the scene enables the action, 0 when it keeps no
// abilities.
uint32_t ButtonMenu___MeGetSceneActionEnabled(uiButtonMenu_s* self, uint32_t scene, uint32_t action) {
  const uiXuiScenePinata_s* object = PanelSceneObject(self, scene);
  const uint32_t* abilities = object->abilities;
  if (abilities == nullptr) {
    return 0;
  }
  return abilities[action];
}
DETIP_NATIVE(sub_825E6840, ButtonMenu___MeGetSceneActionEnabled);

// ButtonMenu::OnPress(this, control, key, user), and the repeat, hold start and hold end handlers: the input handled
// with the hold kind (0, 1 at the start, 2 at the end) and the repeat flag.
uint32_t ButtonMenu__OnPress(uiButtonMenu_s* self, uiXuiHandle control, uint32_t key, uint32_t user) {
  return ButtonMenu___MeHandleInput(self, control, key, user, 0, 0);
}
DETIP_NATIVE(sub_825E7588, ButtonMenu__OnPress);

uint32_t ButtonMenu__OnPressRepeat(uiButtonMenu_s* self, uiXuiHandle control, uint32_t key, uint32_t user) {
  return ButtonMenu___MeHandleInput(self, control, key, user, 0, 1);
}
DETIP_NATIVE(sub_825E7598, ButtonMenu__OnPressRepeat);

uint32_t ButtonMenu__OnHoldStart(uiButtonMenu_s* self, uiXuiHandle control, uint32_t key, uint32_t user) {
  return ButtonMenu___MeHandleInput(self, control, key, user, 1, 0);
}
DETIP_NATIVE(sub_825E75A8, ButtonMenu__OnHoldStart);

uint32_t ButtonMenu__OnHoldEnd(uiButtonMenu_s* self, uiXuiHandle control, uint32_t key, uint32_t user) {
  return ButtonMenu___MeHandleInput(self, control, key, user, 2, 0);
}
DETIP_NATIVE(sub_825E75B8, ButtonMenu__OnHoldEnd);

// ButtonMenu::_MeUpdateInterfaceForScene(this, panel): the panel shows the actions of its scene in its five slots
// (with the scene's command texts), or empty slots for a scene without actions. Whether the scene has actions.
uint32_t ButtonMenu___MeUpdateInterfaceForScene(uiButtonMenu_s* self, uiButtonMenuPanel_s* panel) {
  uiXuiScenePinata_s* scene = PanelSceneObject(self, panel->scene);
  uint8_t* actions = scene->actions;
  if (actions != nullptr) {
    panel->sceneCommands = XuiClass_Scene_Pinata__GetActionCommandLoctext(scene);
    for (uint32_t slot = 0; slot < kButtonMenuSlots; ++slot) {
      ButtonMenu___MeUpdateAction(self, panel, slot, reinterpret_cast<uiButtonMenuAction_s*>(actions) + kSlotActions[slot]);
    }
  } else {
    for (uint32_t slot = 0; slot < kButtonMenuSlots; ++slot) {
      ButtonMenu___MeUpdateAction(self, panel, slot, nullptr);
    }
  }
  return actions != nullptr ? 1u : 0u;
}
DETIP_NATIVE(sub_825E6668, ButtonMenu___MeUpdateInterfaceForScene);

// ButtonMenu::_MeCancelAction(this, panel, action, user): an avatar's action is cancelled through its avatar (not as a
// client; whether it was the couch panel's passed on), a scene's by sending its scene message 298.
void ButtonMenu___MeCancelAction(uiButtonMenu_s* self, uiButtonMenuPanel_s* panel, uiButtonMenuAction_s* action, uint32_t user) {
  const int32_t kind = panel->kind;
  if (kind == kButtonMenuPanelAvatar) {
    avatar::avatarInst_s* target = panel->avatar;
    if (target != nullptr && !modding::avatars::IsPrompt(action) && live::liveSessionInstIsClient(kSessionDefault) == 0) {
      // The message's +8 (its "trigger" in support_pinata_msg.h) carries the user word.
      support::supportPinataMsg_Send_ActionCancelled(target, action, reinterpret_cast<avatar::avatarInst_s*>(static_cast<uintptr_t>(user)), 0, IsCouch(self, panel) ? 1u : 0u);
    }
    return;
  }
  if (kind != kButtonMenuPanelScene) {
    return;
  }
  ButtonMenuActionMsg_s msg = {};
  obj::objMsgInit(&msg.head, kMsgActionCancelled);
  msg.action = action;
  action->unknown_0C = 0;
  msg.result = 0;
  msg.hold = user;
  SendToScene(XuiSystem_c__GetInstance(HandleManager(self), panel->scene), &msg.head);
}
DETIP_NATIVE(sub_825E7EA0, ButtonMenu___MeCancelAction);

// The couch social menu's pulse restarted (name proposed: ButtonMenu_meRestartCouchPulse)(this): while the button with
// the guide's focus shows, its press effect element is found once and, when there, its time restarts from the pinata
// ui system's.
void ButtonMenu__meRestartCouchPulse(uiButtonMenu_s* self) {
  uiXuiButton_s* button = self->focusButton;
  if (button == nullptr || self->focusSent == 0) {
    return;
  }
  uiXuiHandle visual = 0;
  if (uiXuiHandleIsValid(button->effect) == 0 && uiXuiControlGetVisual(button->impl.handle, &visual) >= 0) {
    uiXuiElementGetChildById(visual, u"pulse_flash", &button->effect);
  }
  if (uiXuiHandleIsValid(button->effect) != 0) {
    button->effectTime = uiSystemPinataGetState()->guideParam2;
  }
}
DETIP_NATIVE(sub_825E8430, ButtonMenu__meRestartCouchPulse);

// ButtonMenu::_MeGetAvatarActionEnabled(avatar, action, couch): the avatar asked (message 292, from the player the ui
// talks to) whether the action is enabled; its answer.
uint32_t ButtonMenu___MeGetAvatarActionEnabled(avatar::avatarInst_s* avatar, uint32_t action, uint32_t couch) {
  if (modding::avatars::IsPromptId(action)) {  // native only: a mod's avatar's prompt
    return 1;
  }
  player::playerInst_s* player = player::playerInstGetCurrentPlayer();
  ButtonMenuQueryMsg_s msg = {};
  obj::objMsgInit(&msg.head, kMsgQueryActionEnabled);
  msg.action = action;
  msg.couch = couch;
  msg.cleared = 0;
  msg.player = player;
  SendToAvatar(avatar, &msg.head);
  return msg.answer;
}
DETIP_NATIVE(sub_825E67B0, ButtonMenu___MeGetAvatarActionEnabled);

// ButtonMenu::_MeUpdateButtonText(menu, panel, button, out, size): the text of the button's action (220, none, when it
// has no action) from the panel's command texts; an avatar panel without them builds its interface first.
void ButtonMenu___MeUpdateButtonText(uiButtonMenu_s* menu, void* field, void* button, char16_t* text, uint32_t size) {
  uiButtonMenuPanel_s* panel = static_cast<uiButtonMenuPanel_s*>(field);
  const uiButtonMenuAction_s* action = uiXuiButtonGetAction(static_cast<uiXuiButton_s*>(button));
  if (modding::avatars::IsPrompt(action)) {  // native only: a mod's avatar's prompt
    modding::avatars::PromptText(action, text, size);
    return;
  }
  const uint32_t actionId = action != nullptr ? action->action : kNoAction;
  const uint32_t kind = static_cast<uint32_t>(panel->kind);
  const void* texts;
  if (kind < 1) {
    if (panel->commands == nullptr) {
      ButtonMenu___MeUpdateInterfaceForAvatar(menu, panel, panel->mode, panel->avatar);
    }
    texts = panel->commands;
  } else if (kind == 1) {
    texts = panel->sceneCommands;
  } else {
    return;
  }
  if (texts == nullptr) {
    return;
  }
  char tag[kTextSize];
  loc::meMangleTagName("commands", uiActionGetTagName(actionId), tag, kTextSize);
  loc::meGetStringFromTagInOpenAsset(static_cast<const loc::locText_s*>(texts), tag, text, size, 0);
}
DETIP_NATIVE(sub_825E68A8, ButtonMenu___MeUpdateButtonText);

// ButtonMenu::_MeUpdateAction(menu, panel, slot, action): the slot's button shows action. The action the button held (a
// held key state) is kept for the couch player's own avatar, or cancelled; then the slot is refreshed.
void ButtonMenu___MeUpdateAction(uiButtonMenu_s* self, uiButtonMenuPanel_s* panel, uint32_t slot, uiButtonMenuAction_s* action) {
  uiXuiButton_s* button = panel->slots[slot].button;
  if (button == nullptr) {
    return;
  }
  const uint32_t keyIndex = button->pressKey - kKeyFirst;
  if (keyIndex <= kKeyLast) {
    const int32_t state = XuiClass_Button_c___MeMapKeyCodeToStateIndex(keyIndex);
    if (state != -1 && button->states[state].mode == kXuiButtonHeld) {
      const avatar::avatarInst_s* avatar = panel->avatar;
      if (panel->kind == kButtonMenuPanelAvatar && avatar != nullptr && static_cast<int32_t>(avatar->_pinata.tagClass) == kTagClassCouchPlayer) {
        HoldAction(HeldActionOf(self, panel), action);
      } else {
        uiButtonMenuAction_s* previous = uiXuiButtonGetAction(button);
        if (previous != nullptr) {
          ButtonMenu___MeCancelAction(self, panel, previous, 2);
        }
      }
    }
  }
  uiXuiButtonSetAction(button, action);
  if (button == self->focusButton.get()) {
    self->focusSent = 0;
  }
  ButtonMenu___MeRefreshState(self, panel, slot);
}
DETIP_NATIVE(sub_825E6960, ButtonMenu___MeUpdateAction);

// ButtonMenu::_MeIsPageEnabled(menu, panel): whether the panel's page shows: the game lets the button menu show (the
// couch panel asks whether it should), and the panel's scene or avatar enables action 194.
uint32_t ButtonMenu___MeIsPageEnabled(uiButtonMenu_s* self, uiButtonMenuPanel_s* panel) {
  const uint32_t kind = static_cast<uint32_t>(panel->kind);
  const bool couch = IsCouch(self, panel);
  uint32_t enabled;
  if (kind == 1) {
    if ((couch ? uiGameShouldShowButtonMenu() : uiGameCanShowButtonMenu()) == 0) {
      return 0;
    }
    enabled = ButtonMenu___MeGetSceneActionEnabled(self, panel->scene, kActionShowPage);
  } else if (kind < 1) {
    if ((couch ? uiGameShouldShowButtonMenu() : uiGameCanShowButtonMenu()) == 0) {
      return 0;
    }
    avatar::avatarInst_s* avatar = panel->avatar;
    if (avatar == nullptr) {
      return 0;
    }
    enabled = ButtonMenu___MeGetAvatarActionEnabled(avatar, kActionShowPage, couch ? 1u : 0u);
  } else {
    return 0;
  }
  return enabled != 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_825E8340, ButtonMenu___MeIsPageEnabled);

// ButtonMenu::_MeGetButtonStuff(menu, panel, control, outButton, outSlot, outAction, outShows): the button of the panel
// whose handle is control (the fifth slot only with a button), its slot, its action and its slot's shows word; none (slot
// -1) when the page is off. Each output may be null.
void ButtonMenu___MeGetButtonStuff(uiButtonMenu_s* self, uiButtonMenuPanel_s* panel, uiXuiHandle control, uiXuiButton_s** outButton, uint32_t* outSlot, uiButtonMenuAction_s** outAction, int32_t** outShows) {
  uiXuiButton_s* button = nullptr;
  uint32_t slot = 0xFFFFFFFFu;
  int32_t* shows = nullptr;
  uiButtonMenuAction_s* action = nullptr;
  if (ButtonMenu___MeIsPageEnabled(self, panel) != 0) {
    bool found = false;
    for (uint32_t index = 0; index < 4 && !found; ++index) {
      if (control == panel->buttons[index]) {
        button = panel->slots[index].button;
        slot = index;
        found = true;
      }
    }
    if (!found && control == panel->buttons[4] && panel->slots[4].button != nullptr) {
      button = panel->slots[4].button;
      slot = 4;
      found = true;
    }
    if (found) {
      shows = &panel->slots[slot].shows;
      // Retail quirk: a slot without a button reads its action at address 592; natively it has none.
      action = button != nullptr ? uiXuiButtonGetAction(button) : nullptr;
    }
  }
  if (outButton != nullptr) {
    *outButton = button;
  }
  if (outSlot != nullptr) {
    *outSlot = slot;
  }
  if (outShows != nullptr) {
    *outShows = shows;
  }
  if (outAction != nullptr) {
    *outAction = action;
  }
}
DETIP_NATIVE(sub_825E75C8, ButtonMenu___MeGetButtonStuff);

// ButtonMenu::_MeCanHandleButton(menu, control, key, user): whether the menu takes the control's input from user: the
// control is enabled and the couch panel is not sliding, a panel owns the control (or the control is shown), a scene
// panel's scene takes the user, and the menu is active (or wants input) while not in a transition, for its own user.
uint32_t ButtonMenu___MeCanHandleButton(uiButtonMenu_s* self, uiXuiHandle control, [[maybe_unused]] uint32_t key, uint32_t user) {
  if (XuiControlIsEnabled_8262EAD0(control) == 0) {
    return 0;
  }
  if (self->slideTime != 0.0f) {
    return 0;
  }
  const uint32_t shown = XuiElementIsShown_825E8740(control);
  uint32_t owns[kButtonMenuPanels] = {shown, shown};
  for (uint32_t index = 0; index < kButtonMenuPanels; ++index) {
    uiButtonMenuPanel_s* panel = &self->panels[index];
    if (owns[index] != 0) {
      ButtonMenu___MeIsPageEnabled(self, panel);  // its answer unused
    } else {
      const uiXuiHandle controls[kButtonMenuSlots] = {panel->dpadLeft, panel->dpadRight, panel->dpadUp, panel->leftThumb, panel->rightThumb};
      bool match = false;
      for (uint32_t each = 0; each < kButtonMenuSlots && !match; ++each) {
        match = control == controls[each];
      }
      if (!match) {
        continue;
      }
      owns[index] = 1;
    }
    if (panel->kind == kButtonMenuPanelScene) {
      const uiXuiScene_s* instance = XuiSystem_c__GetInstance(HandleManager(self), panel->scene);
      const uint32_t sceneUser = instance->user;
      if (sceneUser != 255 && user != sceneUser) {
        owns[index] = 0;
      }
    }
  }
  if (owns[0] == 0 && owns[1] == 0) {
    return 0;
  }
  if (self->scene.scene.active == 0 && self->scene.scene.wantsInput == 0) {
    return 0;
  }
  if (self->scene.scene.state != 0) {
    return 0;
  }
  const uint32_t menuUser = self->scene.scene.user;
  if (menuUser == 255) {
    return 1;
  }
  return user != menuUser ? 0u : 1u;
}
DETIP_NATIVE(sub_825E76E0, ButtonMenu___MeCanHandleButton);

// ButtonMenu::_MeRefreshState(menu, panel, slot): the slot's button brought up to date: enabled when the page shows and
// its action is on (and its scene or avatar enables it; the couch panel blocks some), held for a held action, its art
// (by its key, or the couch action's own) and text colour set when they change, the couch panel's controls enabled to
// match. A button whose enable changed restarts its fade and plays its key frames; a disabled one loses its text.
void ButtonMenu___MeRefreshState(uiButtonMenu_s* self, uiButtonMenuPanel_s* panel, uint32_t slot) {
  uiButtonMenuSlot_s& record = panel->slots[slot];
  uiXuiButton_s* button = record.button;
  if (button == nullptr) {
    return;
  }
  uint32_t enabled = ButtonMenu___MeIsPageEnabled(self, panel);
  uint32_t held = 0;
  uint32_t changed = 0;
  const bool couchPanel = IsCouch(self, panel);
  if (enabled != 0) {
    uiButtonMenuAction_s* action = uiXuiButtonGetAction(button);
    const uint32_t id = action != nullptr ? action->action : 0;
    if (action == nullptr || id == 0) {
      enabled = 0;
    } else {
      enabled = action->unknown_08;
      if (enabled != 0) {
        const uint32_t kind = static_cast<uint32_t>(panel->kind);
        if (kind == 1) {
          enabled = ButtonMenu___MeGetSceneActionEnabled(self, panel->scene, id);
        } else if (kind < 1) {
          avatar::avatarInst_s* avatar = panel->avatar;
          enabled = avatar == nullptr ? 0u : ButtonMenu___MeGetAvatarActionEnabled(avatar, id, couchPanel ? 1u : 0u);
        }
        if (enabled != 0 && couchPanel) {
          enabled = CouchPanelEnable(panel, id, enabled);
        }
      }
      if (static_cast<int32_t>(id) == static_cast<int32_t>(kActionUseTool)) {
        const int32_t toolKind = AvatarToolKind(panel->avatar);
        action->unknown_0C = 1;
        if (toolKind == 2) {
          action->unknown_04 = 1;
        } else if (toolKind == 3) {
          action->unknown_04 = 3;
        } else {
          action->unknown_04 = 0;
        }
      }
      const int32_t holdKind = static_cast<int32_t>(action->unknown_04);
      if (holdKind == 1 || holdKind == 3) {
        held = 1;
      }
      if (enabled != 0) {
        const uiButtonMenuArt_s* art = nullptr;
        uint32_t key = kKeyNone;
        bool bySlot = true;
        if (couchPanel && id - kActionCouchFirst <= 4) {
          const uint32_t couchAction = id - kActionCouchFirst;
          bySlot = couchAction == 3;
          if (couchAction == 0 || couchAction == 4) {
            art = &self->art[kButtonMenuArtJoin];
            key = kKeyJoin;
          } else if (couchAction == 1) {
            art = &self->art[kButtonMenuArtLeave];
            key = kKeyLeave;
          } else if (couchAction == 2) {
            art = &self->art[kButtonMenuArtSwap];
            key = kKeySwap;
          }
        }
        if (bySlot && slot <= 4) {
          art = &self->art[slot];
          key = kSlotKeys[slot];
        }
        if (couchPanel) {
          EnableCouchControl(panel, slot, id);
        }
        if (art != record.artShown.get()) {
          record.artShown = art;
          ShowSlotArt(button, art, key);
        }
      } else if (couchPanel && slot < 3) {
        entity::XuiControlSetEnable(CouchControl(panel, slot), 1);
      }
    }
  }
  button->holdable = held;
  if (XuiControlIsEnabled_8262EAD0(button->impl.handle) != enabled) {
    entity::XuiControlSetEnable(button->impl.handle, enabled);
    changed = 1;
    record.fade = self->fadeTime - record.fade;
  }
  if (enabled != 0) {
    record.shows = 1;
  } else {
    uiSetText(button->impl.handle, u"");
    record.shows = 0;
    if (changed == 0) {
      return;
    }
  }
  uiXuiButton_s* shown = record.button;
  XuiClass_Button_c___MePlayKeyframedAnim(shown, 0, 1, 1);
  shown->hasHold = 1;
}
DETIP_NATIVE(sub_825E6A88, ButtonMenu___MeRefreshState);

// ButtonMenu::_MeUpdateInterfaceForAvatar(menu, panel, mode, avatar): the panel set to the avatar's actions in mode: its
// old commands text closed, the cursor's picked up object noted (a seed over a garden tile says whether it can be
// planted, a held object over a tile takes the tile's place), a home in the couch player's own garden scene shown as
// such, the commands text of the avatar's class opened and the five slots given the mode's actions (none without an
// avatar or actions). Whether the avatar has actions in the mode.
uint32_t ButtonMenu___MeUpdateInterfaceForAvatar(uiButtonMenu_s* self, uiButtonMenuPanel_s* panel, uint32_t mode, avatar::avatarInst_s* avatar) {
  char aid[128];
  const bool couch = IsCouch(self, panel);
  const void* oldCommands = panel->commands;
  panel->mode = mode;
  panel->avatar = avatar;
  avatar::avatarInst_s* picked = nullptr;
  uiButtonMenuAction_s* actions = nullptr;
  if (oldCommands != nullptr) {
    CloseArt(panel->commands);
  }
  panel->kind = kButtonMenuPanelAvatar;
  ButtonMenu___MeUpdateGameSceneness(self, panel);
  if (panel->avatar != nullptr) {
    cursor::cursorInst_s* cursor = PanelCursor(panel->avatar, couch);
    if (cursor != nullptr) {
      picked = cursor::cursorMarkerGetPickedUp(cursor->marker);
    }
    if (mode == kModeHeld && picked != nullptr && static_cast<int32_t>(avatar->_pinata.tagClass) == kClassGardenTile) {
      panel->avatar = picked;
    }
    if (couch && panel->mode == kModeVisit && static_cast<int32_t>(panel->avatar->_pinata.tagClass) == kClassHome) {
      const app::appScene_s* ownScene = self->scene.scene.system->scene;
      uint32_t homeMode = kModeHomeOther;
      if (ownScene != nullptr) {
        homeMode = SceneStateOf(ownScene) == 1 ? kModeHomeOwn : kModeHomeOther;
      }
      panel->mode = homeMode;
    }
    const avatar::avatarInst_s* shown = panel->avatar;
    actions = reinterpret_cast<uiButtonMenuAction_s*>(static_cast<pinatajuice::pinatajuiceInst_s*>(shown->_teamData.get())->actions.get()) + panel->mode * 16;
  }
  if (actions == nullptr) {
    for (uint32_t slot = 0; slot < kButtonMenuSlots; ++slot) {
      ButtonMenu___MeUpdateAction(self, panel, slot, nullptr);
    }
    return 0;
  }
  if (picked != nullptr && static_cast<int32_t>(picked->_pinata.tagClass) == kClassSeed) {
    if (avatar != nullptr && static_cast<int32_t>(avatar->_pinata.tagClass) == kClassGardenTile) {
      const uint32_t plantable = entity::entityAvatarPinataSeedCanBePlanted(picked, picked->scene);
      actions->unknown_0C = 1;
      actions->unknown_08 = plantable != 0 ? 1u : 0u;
    } else if (mode == kModeHeld) {
      actions->unknown_0C = 1;
      actions->unknown_08 = 1;
    }
  }
  const avatar::avatarInst_s* shown = panel->avatar;
  PrintCommandsAid(aid, static_cast<int32_t>(shown->_pinata.tagClass), shown->_pinata.tag, panel->mode);
  panel->commands = asset::assetManOpen(aid);
  for (uint32_t slot = 0; slot < kButtonMenuSlots; ++slot) {
    ButtonMenu___MeUpdateAction(self, panel, slot, actions + kSlotActions[slot]);
  }
  return 1;
}
DETIP_NATIVE(sub_825E60B8, ButtonMenu___MeUpdateInterfaceForAvatar);

// ButtonMenu::OnDestroy(this): both panels' texts closed, the story action list freed, the menu's guide text request
// taken out of the pinata ui system (and the guide refreshed), the focus proxy unhooked and freed, and the slot arts'
// textures closed (their text colours back to the default).
void ButtonMenu__OnDestroy(uiButtonMenu_s* self) {
  for (uiButtonMenuPanel_s& panel : self->panels) {
    if (panel.commands != nullptr) {
      CloseArt(panel.commands);
    }
  }
  ds::dsList2_s* list = self->storyActions;
  if (list->base != nullptr && !ds::IsUnownedBase(list->base) && ds::meKeepSpareList(list) == 0) {
    gl::glMemFree(list->base);
  }
  list->base = nullptr;
  list->top = nullptr;
  list->max = nullptr;
  list->listSize = 0;
  list->blockSize = 0;
  list->allocSize = 0;
  gl::glMemFree(list);
  uiXuiButton_s* focus = self->focusButton;
  self->storyActions = nullptr;
  if (focus != nullptr) {
    uint32_t* entry = FindGuideScene(self->scene.scene.id);
    if (entry != nullptr) {
      // dsList2RemoveBlock, inlined by the original.
      ds::dsList2RemoveBlock(&uiSystemPinataGetState()->guideAlerts, entry);
      uiSystemPinataRefreshGuideText();
    }
    self->focusButton = nullptr;
    self->focusSent = 0;
  }
  XuiButtonMenuProxy_s* proxy = self->proxy;
  if (proxy != nullptr) {
    uiXuiFocusManager_s* hooks = proxy->system->focusManager;
    hooks->focusChangeCallback = nullptr;
    hooks->focusChangeContext = nullptr;
    gl::glMemFree(proxy);
  }
  self->proxy = nullptr;
  for (uiButtonMenuArt_s& art : self->art) {
    CloseArt(art.button);
    CloseArt(art.leaf);
    CloseArt(art.flash);
    for (uint8_t& channel : art.colour) {
      channel = kDefaultTextColourChannel;
    }
  }
}
DETIP_NATIVE(sub_825E5458, ButtonMenu__OnDestroy);

// ButtonMenu::OnTick(this, seconds): each button's text refreshed when asked; the player's buttons flash for the action
// the story wants (or stop flashing); the focused, shown and enabled button noted; each button's fade run down (an
// enabled one fading in, a disabled one fading out and hidden at 0). The button with the guide focus is reported to the
// pinata ui system when it changes; the menu's slide restarts when the game's say on showing it changes; then the couch
// panel slides.
void ButtonMenu__OnTick(uiButtonMenu_s* self, float seconds) {
  modding::avatars::TickPrompts(self);  // native only: the prompts of a mod's avatar
  uiXuiButton_s* focused = nullptr;
  const uint32_t storyActs = support::supportPinataScriptCanStoryAct();
  for (uint32_t index = 0; index < kButtonMenuPanels; ++index) {
    uiButtonMenuPanel_s* panel = &self->panels[index];
    uint32_t storyAction = kNoAction;
    if (storyActs != 0) {
      const ds::dsList2_s* held = self->storyActions;
      if (held->top != held->base && index != 1) {
        storyAction = *reinterpret_cast<const uint32_t*>(held->base.get());
      }
    }
    for (uint32_t slot = 0; slot < kButtonMenuSlots; ++slot) {
      uiButtonMenuSlot_s& record = panel->slots[slot];
      uiXuiButton_s* button = record.button;
      if (button == nullptr) {
        continue;
      }
      if (record.shows != 0) {
        char16_t* text = uiTextBuffer();
        ButtonMenu___MeUpdateButtonText(self, panel, button, text, kUiTextBufferSize);
        uiSetText(button->impl.handle, text);
        record.shows = 0;
      }
      const uiButtonMenuAction_s* action = uiXuiButtonGetAction(button);
      if (index == 0) {
        const uiXuiHandle flash = button->flash;
        if (uiXuiHandleIsValid(flash) != 0 && entity::scenecontrol::mateminigame::XuiElementIsShown(flash) != 0) {
          if (action == nullptr || static_cast<int32_t>(action->action) != static_cast<int32_t>(storyAction)) {
            XuiClass_Button_c__Flash(button, 0);
          }
        } else if (static_cast<int32_t>(storyAction) < static_cast<int32_t>(kNoAction) && XuiControlIsEnabled_8262EAD0(button->impl.handle) != 0 && action != nullptr && static_cast<int32_t>(action->action) == static_cast<int32_t>(storyAction)) {
          XuiClass_Button_c__Flash(button, 1);
        }
        const uiXuiHandle flashNow = button->flash;
        if (uiXuiHandleIsValid(flashNow) != 0 && entity::scenecontrol::mateminigame::XuiElementIsShown(flashNow) != 0 && XuiControlIsEnabled_8262EAD0(button->impl.handle) != 0) {
          focused = button;
        }
      }
      const float fade = record.fade;
      if (!(fade > 0.0f)) {
        continue;
      }
      const float left = fade - seconds;
      record.fade = left;
      if (left < 0.0f) {
        record.fade = 0.0f;
      }
      const uiXuiHandle* handle = &button->impl.handle;
      const uint32_t enabled = XuiControlIsEnabled_8262EAD0(*handle);
      const float now = record.fade;
      const float full = self->fadeTime;
      uint32_t show = 1;
      if (enabled != 0) {
        XuiElementSetOpacity(handle, 1.0f - now / full);
      } else {
        XuiElementSetOpacity(handle, now / full);
        if (record.fade == 0.0f) {
          show = 0;
        }
      }
      XuiElementSetShow(*handle, show);
    }
  }
  if (self->focusButton.get() != focused || self->focusSent == 0) {
    uint32_t* entry = FindGuideScene(self->scene.scene.id);
    ds::dsList2_s* guide = &uiSystemPinataGetState()->guideAlerts;
    if (entry != nullptr) {
      ds::dsList2RemoveBlock(guide, entry);
      uiSystemPinataRefreshGuideText();
    }
    if (focused != nullptr) {
      const uint32_t sceneId = self->scene.scene.id;
      ds::dsList2InsertAndSetBlock(guide, &sceneId);
      uiSystemPinataGetState()->guideRefresh = 1;
    }
    self->focusButton = focused;
    self->focusSent = 1;
  }
  uint32_t slideKind = 0;
  if (uiGameShouldShowButtonMenu() != 0) {
    slideKind = uiGameCanShowButtonMenu() != 0 ? 2u : 1u;
  }
  if (slideKind != self->slideKind) {
    const float slide = self->slideTime;
    self->slideKind = slideKind;
    self->slideTime = slide == 0.0f ? kSlideHalfTime : kSlideHalfTime - slide;
    for (uint32_t slot = 0; slot < kButtonMenuSlots; ++slot) {
      ButtonMenu___MeRefreshState(self, &self->panels[0], slot);
    }
    for (uint32_t slot = 0; slot < kButtonMenuSlots; ++slot) {
      ButtonMenu___MeRefreshState(self, &self->panels[1], slot);
    }
  }
  ButtonMenu___MeUpdateCouchSocialPosition(self, seconds);
}
DETIP_NATIVE(sub_825E57F8, ButtonMenu__OnTick);

// ButtonMenu::GameMessageHandler(this, msg): an action of a shown avatar changed (293: that slot updated, the held
// object's too; 194 refreshes every slot), a shown avatar gone (160), a held action to refresh (297), an avatar to show
// (301, the couch panel's when +24 is set: shown in the right scene state, its interface built unless the panel waits),
// and the avatar finder changed (661: both panels rebuilt).
void ButtonMenu__GameMessageHandler(uiButtonMenu_s* self, obj::objMsg_s* msg) {
  const uint32_t id = msg->id;
  if (id == kMsgActionChanged) {
    const auto* changed = reinterpret_cast<const ButtonMenuAvatarMsg_s*>(msg);
    if (static_cast<int32_t>(changed->action) == static_cast<int32_t>(kActionShowPage)) {
      for (uiButtonMenuPanel_s& panel : self->panels) {
        for (uint32_t slot = 0; slot < kButtonMenuSlots; ++slot) {
          ButtonMenu___MeRefreshState(self, &panel, slot);
        }
      }
      return;
    }
    for (uiButtonMenuPanel_s& panel : self->panels) {
      if (panel.kind != kButtonMenuPanelAvatar) {
        continue;
      }
      avatar::avatarInst_s* avatar = changed->avatar;
      bool match = avatar == panel.avatar.get();
      if (!match && changed->action == kActionPickUp && static_cast<int32_t>(avatar->_pinata.tagClass) == kClassHeld) {
        auto* juice = static_cast<pinatajuice::pinatajuiceInst_s*>(avatar->_teamData.get());
        match = juice->pickup.pickedUpBy.id.id != 0 && pinatajuice::pinatajuiceGetPickedUp(juice) == panel.avatar.get();
      }
      if (!match) {
        continue;
      }
      const int32_t slot = SlotShowingAction(&panel, changed->action);
      if (slot >= 0) {
        ButtonMenu___MeUpdateAction(self, &panel, static_cast<uint32_t>(slot), uiXuiButtonGetAction(panel.slots[slot].button));
      }
      return;
    }
    return;
  }
  if (id == kMsgAvatarGone) {
    const auto* gone = reinterpret_cast<const ButtonMenuAvatarMsg_s*>(msg);
    for (uiButtonMenuPanel_s& panel : self->panels) {
      if (panel.avatar.get() != gone->avatar.get()) {
        continue;
      }
      if (panel.kind == kButtonMenuPanelAvatar) {
        ButtonMenu___MeUpdateInterfaceForAvatar(self, &panel, panel.mode, nullptr);
      } else {
        panel.avatar = nullptr;
      }
    }
    return;
  }
  if (id == kMsgActionRefresh) {
    const auto* refresh = reinterpret_cast<const support::supportPinataMsgActionModify_s*>(msg);
    for (uiButtonMenuPanel_s& panel : self->panels) {
      if (panel.kind != kButtonMenuPanelAvatar || refresh->target.get() != panel.avatar.get()) {
        continue;
      }
      const auto* action = reinterpret_cast<const uiButtonMenuAction_s*>(refresh->changed.get());
      for (uint32_t slot = 0; slot < kButtonMenuSlots; ++slot) {
        uiXuiButton_s* button = panel.slots[slot].button;
        if (button != nullptr && action == uiXuiButtonGetAction(button)) {
          ButtonMenu___MeUpdateAction(self, &panel, slot, uiXuiButtonGetAction(button));
          return;
        }
      }
      return;
    }
    return;
  }
  if (id == kMsgShowAvatar) {
    const auto* show = reinterpret_cast<const ButtonMenuShowMsg_s*>(msg);
    uiButtonMenuPanel_s* panel = &self->panels[show->couch != 0 ? 1 : 0];
    if (panel->frozen != 0) {
      return;
    }
    const app::appScene_s* ownScene = self->scene.scene.system->scene;
    int32_t state = kAnyState;
    if (ownScene != nullptr) {
      state = SceneStateOf(ownScene);
    }
    const int32_t wanted = show->state;
    if (state != wanted && wanted != kAnyState) {
      return;
    }
    const bool waits = panel->locked != 0 && show->forced == 0;
    const int32_t kind = panel->kind;
    if (!waits && (kind == kButtonMenuPanelAvatar || kind == kButtonMenuPanelNone)) {
      ButtonMenu___MeUpdateInterfaceForAvatar(self, panel, show->mode, show->avatar);
    } else {
      const void* commands = panel->commands;
      panel->avatar = show->avatar;
      panel->mode = show->mode;
      if (commands != nullptr) {
        CloseArt(panel->commands);
      }
    }
    if (self->scene.scene.state == 5) {
      self->scene.scene.vtable->show(&self->scene.scene);
    }
    return;
  }
  if (id == kMsgFinderChanged) {
    for (uiButtonMenuPanel_s& panel : self->panels) {
      const int32_t kind = panel.kind;
      if (kind == kButtonMenuPanelAvatar) {
        ButtonMenu___MeUpdateInterfaceForAvatar(self, &panel, panel.mode, panel.avatar);
      } else if (kind == kButtonMenuPanelScene) {
        ButtonMenu___MeUpdateInterfaceForScene(self, &panel);
      }
    }
  }
}
DETIP_NATIVE(sub_825E5CD0, ButtonMenu__GameMessageHandler);

// ButtonMenu::OnPressing(this, control, key, user): a press on one of the panels' buttons: the page's action taken (the
// player's flash and story action ended), kept as the held action and sent: to the avatar (ActionPreExecute) or to the
// scene (294). The couch controls ask whether the cursor may act, the bag and journal buttons whether the player may,
// and the start key the player's activity. Whether the press was taken.
uint32_t ButtonMenu__OnPressing(uiButtonMenu_s* self, uiXuiHandle control, uint32_t key, uint32_t user) {
  uiButtonMenuPanel_s* panel = nullptr;
  uiXuiButton_s* button = nullptr;
  uiButtonMenuAction_s* action = nullptr;
  uint32_t couch = 0;
  bool found = false;
  for (uint32_t index = 0; index < kButtonMenuPanels && !found; ++index) {
    panel = &self->panels[index];
    couch = IsCouch(self, panel) ? 1u : 0u;
    const uint32_t enabled = ButtonMenu___MeIsPageEnabled(self, panel);
    for (uint32_t slot = 0; slot < kButtonMenuSlots && !found; ++slot) {
      if (control == panel->buttons[slot]) {
        if (enabled != 0) {
          button = panel->slots[slot].button;
          action = uiXuiButtonGetAction(button);
        }
        found = true;
      }
    }
    if (found) {
      break;
    }
    if (control == panel->dpadUp || control == panel->dpadLeft || control == panel->dpadRight) {
      return uiGameCanDoCursorAction(couch);
    }
    if (control == panel->leftThumb) {
      cursor::cursorInst_s* cursor;
      if (couch == 0) {
        cursor = SceneCursor(garden::gardenMainGetTopMostGardenScene(), 0);
      } else if (couch == 1) {
        cursor = SceneCursor(garden::gardenMainGetTopMostGardenScene(), 1);
      } else {
        return 0;
      }
      if (cursor == nullptr) {
        return 0;
      }
      if (uiGameCanDoButtonMenuAction(couch) != 0) {
        return 1;
      }
      if (IsFirstPlayerKey(cursor)) {
        return 0;
      }
      const app::appScene_s* fallback = FallbackScene();
      return garden::gardenMainGetTopMostGardenScene() == fallback ? 1u : 0u;
    }
    if (control == panel->rightThumb) {
      if (couch != 0) {
        return 0;
      }
      // The original passes the page's enable, which the function does not take.
      return uiGameCanDoButtonMenuPress() != 0 ? 1u : 0u;
    }
    if (couch == 0 && key == kKeyStart) {
      return support::supportPinataMsg_Send_QueryPlayerActivity() == 1 ? 1u : 0u;
    }
  }
  if (action == nullptr) {
    return 1;
  }
  if (couch == 0) {
    const uiXuiHandle flash = button->flash;
    if (uiXuiHandleIsValid(flash) != 0 && entity::scenecontrol::mateminigame::XuiElementIsShown(flash) != 0) {
      XuiClass_Button_c__Flash(button, 0);
      ds::dsList2_s* list = self->storyActions;
      uint32_t* first = reinterpret_cast<uint32_t*>(list->base.get());
      if (first[1] == 0) {
        ds::dsList2RemoveBlock(list, first);
      }
    }
  }
  const uint32_t pressedCouch = IsCouch(self, panel) ? 1u : 0u;
  uiButtonMenuHeldAction_s* held = &gHeldActions[pressedCouch];
  HoldAction(held, action);
  held->button = button;
  const int32_t kind = panel->kind;
  panel->locked = 1;
  if (modding::avatars::IsPrompt(action)) {  // native only: it's acted on as the press ends
    panel->locked = 0;
    return 1;
  }
  if (kind == kButtonMenuPanelAvatar) {
    support::supportPinataMsg_Send_ActionPreExecute(panel->avatar, action, 0, user & 0xFF, pressedCouch);
    panel->locked = 0;
    return 1;
  }
  if (kind == kButtonMenuPanelScene) {
    ButtonMenuActionMsg_s msg = {};
    obj::objMsgInit(&msg.head, kMsgScenePress);
    msg.action = action;
    msg.result = 0;
    SendToScene(XuiSystem_c__GetInstance(HandleManager(self), panel->scene), &msg.head);
  }
  panel->locked = 0;
  return 1;
}
DETIP_NATIVE(sub_825E71B0, ButtonMenu__OnPressing);

// ButtonMenu::_MeHandleInput(this, control, key, user, hold, repeat): a button of either page pressed (a hidden menu's
// presses count as repeats). Without an action, the couch controls hot swap the cursor's tool (after the guide's stat),
// the bag button sends the cursor its bag (303) and the journal button its journal (304). An action whose hold matches
// the press is executed (on the avatar, or as message 295 on the scene, which may change the slot's action) when it is
// still the held one and its button is enabled and shown, else cancelled. Whether the press was used.
uint32_t ButtonMenu___MeHandleInput(uiButtonMenu_s* self, uiXuiHandle control, [[maybe_unused]] uint32_t key, uint32_t user, uint32_t hold, uint32_t repeat) {
  if (entity::scenecontrol::mateminigame::XuiElementIsShown(self->scene.scene.handle) == 0) {
    repeat = 1;
  }
  uint32_t outSlot = 0xFFFFFFFFu;
  uiXuiButton_s* outButton = nullptr;
  int32_t* outShows = nullptr;
  uiButtonMenuAction_s* action = nullptr;
  uiButtonMenuPanel_s* panel = nullptr;
  uint32_t couch = 0;
  for (uint32_t index = 0; index < kButtonMenuPanels && action == nullptr; ++index) {
    panel = &self->panels[index];
    couch = IsCouch(self, panel) ? 1u : 0u;
    ButtonMenu___MeGetButtonStuff(self, panel, control, &outButton, &outSlot, &action, &outShows);
    if (action != nullptr || repeat != 0 || hold != 0) {
      continue;
    }
    if (uiGameCanDoCursorAction(couch) != 0) {
      const uiXuiHandle controls[] = {panel->dpadLeft, panel->dpadRight, panel->dpadUp};
      for (uint32_t each = 0; each < 3; ++each) {
        if (control != controls[each]) {
          continue;
        }
        if (player::playerGetWorkspace()->tutorialFlag == 0 || support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatHotSwaps[each], HotSwapPlayer()) != 0) {
          support::supportPinataMsg_Send_CursorHotSwapTool(FallbackScene(), kHotSwapTools[each], couch);
          return 1;
        }
        break;
      }
    }
    if (control == panel->leftThumb) {
      cursor::cursorMain_s* workspace = cursor::cursorMainGetWorkspace(garden::gardenMainGetTopMostGardenScene());
      cursor::cursorInst_s* cursor = nullptr;
      bool known = true;
      if (couch == 0) {
        cursor = workspace->main;
      } else if (couch == 1) {
        cursor = workspace->couch;
      } else {
        known = false;
      }
      if (known && cursor != nullptr) {
        bool send = uiGameCanDoButtonMenuAction(couch) != 0;
        if (!send && !IsFirstPlayerKey(cursor)) {
          send = garden::gardenMainGetTopMostGardenScene() == app::appSceneGetDrawnScene();
        }
        if (send) {
          obj::objMsg_s bagMsg = {};
          obj::objMsgInit(&bagMsg, kMsgCursorBag);
          cursor::cursorInst_s* target = SceneCursor(FallbackScene(), couch != 0 ? 1u : 0u);
          if (target != nullptr) {
            target->base.objInstance.func->message(&target->base.objInstance, &bagMsg);
          }
          return 1;
        }
      }
    }
    if (control == panel->rightThumb && couch == 0 && uiGameCanDoButtonMenuPress() != 0) {
      obj::objMsg_s journalMsg = {};
      obj::objMsgInit(&journalMsg, kMsgCursorJournal);
      cursor::cursorInst_s* target = SceneCursor(FallbackScene(), 0);
      if (target != nullptr) {
        target->base.objInstance.func->message(&target->base.objInstance, &journalMsg);
      }
      return 1;
    }
  }
  if (action == nullptr) {
    return 0;
  }
  const uint32_t holdKind = action->unknown_04;
  bool matches;
  if (holdKind < 1) {
    matches = hold == 0;
  } else if (holdKind == 1) {
    matches = static_cast<int32_t>(hold) == 1 || static_cast<int32_t>(hold) == 2;
  } else {
    matches = holdKind == 3;
  }
  if (!matches) {
    return 0;
  }
  const uint32_t pressedCouch = IsCouch(self, panel) ? 1u : 0u;
  const uiButtonMenuHeldAction_s* held = &gHeldActions[pressedCouch];
  if (action->action != held->action.action || static_cast<int32_t>(action->unknown_08) != static_cast<int32_t>(held->action.unknown_08) || static_cast<int32_t>(holdKind) != static_cast<int32_t>(held->action.unknown_04)) {
    return 1;
  }
  uiXuiButton_s* button = outButton;
  if (repeat != 0 || XuiControlIsEnabled_8262EAD0(button->impl.handle) == 0 || entity::scenecontrol::mateminigame::XuiElementIsShown(button->impl.handle) == 0) {
    ButtonMenu___MeCancelAction(self, panel, action, hold);
    return 1;
  }
  const int32_t kind = panel->kind;
  uint32_t result = 0;
  if (modding::avatars::IsPrompt(action)) {  // native only: a mod's avatar's prompt
    modding::avatars::PressPrompt(action);
    return 1;
  }
  panel->locked = 1;
  if (kind == kButtonMenuPanelAvatar) {
    // The message's +8 (the "trigger" of support_pinata_msg.h) carries the hold word.
    result = support::meSendActionExecuteMessageWithTrigger(panel->avatar, action, reinterpret_cast<avatar::avatarInst_s*>(static_cast<uintptr_t>(hold)), 0, user & 0xFF, pressedCouch);
  } else if (kind == kButtonMenuPanelScene) {
    ButtonMenuActionMsg_s executeMsg = {};
    obj::objMsgInit(&executeMsg.head, kMsgSceneExecute);
    action->unknown_0C = 0;
    executeMsg.action = action;
    executeMsg.hold = hold;
    executeMsg.result = 0;
    executeMsg.user = static_cast<uint8_t>(user);
    SendToScene(XuiSystem_c__GetInstance(HandleManager(self), panel->scene), &executeMsg.head);
    uiButtonMenuAction_s* now = nullptr;
    ButtonMenu___MeGetButtonStuff(self, panel, control, nullptr, nullptr, &now, nullptr);
    if (now != action) {
      action = now;
      result = 0;
    } else {
      result = executeMsg.result;
    }
  }
  panel->locked = 0;
  if (result == 0 || action->unknown_0C == 0 || uiXuiButtonGetAction(button) != action) {
    return 1;
  }
  ButtonMenu___MeUpdateAction(self, panel, outSlot, action);
  return 1;
}
DETIP_NATIVE(sub_825E7860, ButtonMenu___MeHandleInput);

// ButtonMenu::OnInit(this, init): unless already set up, the menu's params (the fade time and the art of each key and
// couch action), its home position, its story action list and focus proxy, and per panel its ten controls and the five
// slot buttons (hidden, disabled, faded in), in mode 3 for the ui's local user (the couch panel for any). Returns 1.
uint32_t ButtonMenu__OnInit(uiButtonMenu_s* self, [[maybe_unused]] void* init) {
  // The table's +0x7C answers whether the scene is set up already (the original also passes the init block).
  if (self->scene.scene.vtable->slot7C(&self->scene.scene) != 0) {
    return 1;
  }
  const auto* params = static_cast<const uiButtonMenuParams_s*>(XuiClass_Scene_Pinata__MeGetDefaultResource(&self->scene, self->scene.scene.sceneId, "aid_misc_pinata_ui_params_cached_"));
  self->fadeTime = params->fadeTime;
  for (uint32_t block = 0; block < kButtonMenuArts; ++block) {
    ButtonMenu__OpenButtonArt(self, &self->art[block], &params->art[block]);
  }
  uiXuiElementGetPosition(self->scene.scene.handle, &self->home);
  auto* list = static_cast<ds::dsList2_s*>(gl::glMemAlloc(sizeof(ds::dsList2_s)));
  ds::dsList2ConstructX(list, 8, 10, 0);
  self->storyActions = list;
  self->focusSent = 1;
  self->focusButton = nullptr;
  auto* proxy = static_cast<XuiButtonMenuProxy_s*>(gl::glMemAlloc(sizeof(XuiButtonMenuProxy_s)));
  if (proxy != nullptr) {
    uiXuiSystem_s* system = self->scene.scene.system;
    proxy->system = system;
    proxy->menu = self->scene.scene.id;
    uiXuiFocusManager_s* hooks = system->focusManager;
    hooks->focusChangeCallback = ButtonMenu__NotifyFocusChange;
    hooks->focusChangeContext = proxy;
  }
  self->proxy = proxy;
  for (uint32_t index = 0; index < kButtonMenuPanels; ++index) {
    uiButtonMenuPanel_s* panel = &self->panels[index];
    const bool couch = IsCouch(self, panel);
    struct ControlName {
      const char16_t* player;
      const char16_t* couch;
      uiXuiHandle* field;
    };
    const ControlName controls[] = {
        {u"buttonA", u"buttonAcs", &panel->buttons[0]},
        {u"buttonB", u"buttonBcs", &panel->buttons[1]},
        {u"buttonX", u"buttonXcs", &panel->buttons[2]},
        {u"buttonY", u"buttonYcs", &panel->buttons[3]},
        {u"buttonBack", u"buttonBackcs", &panel->buttons[4]},
        {u"buttonDpadUp", u"buttonDpadUpcs", &panel->dpadUp},
        {u"buttonDpadLeft", u"buttonDpadLeftcs", &panel->dpadLeft},
        {u"buttonDpadRight", u"buttonDpadRightcs", &panel->dpadRight},
        {u"buttonLeftThumbStick", u"buttonLeftThumbStickcs", &panel->leftThumb},
        {u"buttonRightThumbStick", u"buttonRightThumbStickcs", &panel->rightThumb},
    };
    for (const ControlName& control : controls) {
      uiXuiElementGetChildById(self->scene.scene.handle, couch ? control.couch : control.player, control.field);
    }
    for (uint32_t slot = 0; slot < kButtonMenuSlots; ++slot) {
      uiButtonMenuSlot_s& record = panel->slots[slot];
      record.shows = 0;
      const uiXuiHandle handle = panel->buttons[slot];
      XuiClass_Button_c___MeEnsureXuiClass_Button_c();
      void* object = nullptr;
      uiXuiObjectFromHandle(handle, &object);
      auto* button = static_cast<uiXuiButton_s*>(object);
      record.fade = 0.0f;
      record.artShown = nullptr;
      record.button = button;
      // The original reads the handle through the button without a check; natively a missing button has handle 0.
      const uiXuiHandle buttonHandle = button != nullptr ? button->impl.handle : 0;
      XuiElementSetShow(buttonHandle, 0);
      entity::XuiControlSetEnable(buttonHandle, 0);
    }
    panel->mode = kStartMode;
    panel->user = kNoPanelUser;
    const uint32_t user = couch ? kAnyUser : uiSystemInstGetUserIndex();
    ButtonMenu___MeSetPanelPlayerAndState(self, panel, user & 0xFF);
  }
  return 1;
}
DETIP_NATIVE(sub_825E4DF0, ButtonMenu__OnInit);

// ButtonMenu::_MeSetPanelPlayerAndState(menu, panel, user): a panel handed to another user: each of its ten controls that
// is a button takes the user (+600) and a state refresh (+604), then its five slots are refreshed.
void ButtonMenu___MeSetPanelPlayerAndState(uiButtonMenu_s* menu, uiButtonMenuPanel_s* panel, uint32_t user) {
  const uint32_t newUser = user & 0xFF;
  if (newUser != panel->user) {
    panel->user = static_cast<uint8_t>(user);
    const uiXuiHandle controls[] = {panel->buttons[0], panel->buttons[1], panel->buttons[2], panel->buttons[3], panel->buttons[4], panel->dpadUp, panel->dpadLeft, panel->dpadRight, panel->leftThumb, panel->rightThumb};
    for (const uiXuiHandle handle : controls) {
      if (handle == 0) {
        continue;
      }
      XuiClass_Button_c___MeEnsureXuiClass_Button_c();
      void* object = nullptr;
      uiXuiObjectFromHandle(handle, &object);
      auto* button = static_cast<uiXuiButton_s*>(object);
      if (button != nullptr) {
        button->user = newUser;
        button->userKnown = 1;
      }
    }
  }
  for (uint32_t slot = 0; slot < kButtonMenuSlots; ++slot) {
    ButtonMenu___MeRefreshState(menu, panel, slot);
  }
}
DETIP_NATIVE(sub_825E7F68, ButtonMenu___MeSetPanelPlayerAndState);

// ButtonMenu::_MeUpdateCouchSocialPosition(menu, seconds): while the couch panel slides, its time runs down and the
// menu's x eases from where it is toward its target (home, or 1004 or 502 to the left) by 1 - 2t.
void ButtonMenu___MeUpdateCouchSocialPosition(uiButtonMenu_s* self, float seconds) {
  const float time = self->slideTime;
  if (!(time > 0.0f)) {
    return;
  }
  const float left = time - seconds;
  self->slideTime = left;
  if (left < 0.0f) {
    self->slideTime = 0.0f;
  }
  ml::mlVec position = {};
  uiXuiElementGetPosition(self->scene.scene.handle, &position);
  const uint32_t kind = self->slideKind;
  float target = 0.0f;
  if (kind < 1) {
    target = self->home.x;
  } else if (kind == 1) {
    target = self->home.x - kSlideOut;
  } else if (kind < 3) {
    target = self->home.x - kSlideHalf;
  }
  const float x = position.x;
  const float step = target - x;
  // Frame rate fix: the original closes the whole of 1 - 2t of the gap every frame, so above 30 fps the panel jumped.
  const float ease = frame_rate::ShareOver(1.0f - self->slideTime * kSlideRate, seconds);
  position.x = x + ease * step;
  FuncsOf(self)->setPosition(self, &position);
}
DETIP_NATIVE(sub_825E81A0, ButtonMenu___MeUpdateCouchSocialPosition);

// The menu's home position (+604), which the credits set inline before moving the menu there.
ml::mlVec* ButtonMenuGetHome(uiButtonMenu_s* self) {
  return &self->home;
}

// ButtonMenu::SetPosition(menu, position): the menu moved, and with it the couch social menu and the button prompt
// overlay when they are open. The menu's own result.
int32_t ButtonMenu__SetPosition(uiButtonMenu_s* self, const ml::mlVec* position) {
  uiXuiElementSetPosition(self->scene.scene.handle, position);
  for (const uint32_t sceneId : kFollowScenes) {
    uiXuiSystem_s* system = self->scene.scene.system;
    const uiXuiHandleList_s* list = system->handleManager->lists[sceneId];
    if (list == nullptr) {
      continue;
    }
    const ds::dsList_s* scenes = list->list;
    uint32_t handle = 0xFFFFFFFFu;
    if (scenes != nullptr && scenes->listSize != 0) {
      handle = reinterpret_cast<const uiXuiHandleNode_s*>(scenes->base.get())->handle;
    }
    if (static_cast<int32_t>(handle) == -1) {
      continue;
    }
    const uiXuiScene_s* instance = XuiSystem_c__GetInstance(system->handleManager, handle);
    uiXuiElementSetPosition(instance->handle, position);
  }
  return kXuiOk;
}
DETIP_NATIVE(sub_825E8280, ButtonMenu__SetPosition);

// ButtonMenu::_MeHideButtonPrompts(menu): every button of both panels has its press effect faded out (when its element
// is live) and its effect time forgotten (a quiet NaN).
void ButtonMenu___MeHideButtonPrompts(uiButtonMenu_s* self) {
  for (uiButtonMenuPanel_s& panel : self->panels) {
    for (uiButtonMenuSlot_s& slot : panel.slots) {
      uiXuiButton_s* button = slot.button;
      // Retail quirk: a slot without a button reads and writes through address 612; natively it is skipped.
      if (button == nullptr) {
        continue;
      }
      if (uiXuiHandleIsValid(button->effect) != 0) {
        XuiElementSetOpacity(&button->effect, 0.0f);
      }
      button->effectTime = std::bit_cast<float>(0x7FC00000u);
    }
  }
}
DETIP_NATIVE(sub_825E84D0, ButtonMenu___MeHideButtonPrompts);

// The fields other modules read and write inline.
void* uiButtonMenuGetCurrentButton(const uiButtonMenu_s* menu) {
  return menu->focusButton;
}

int32_t uiButtonMenuGetShown(const uiButtonMenu_s* menu) {
  return menu->focusSent;
}

int32_t uiButtonMenuButtonIsSet(const void* button) {
  // Retail quirk: a button without an action reads its id at address 0; natively that reads as not set.
  const uiButtonMenuAction_s* action = uiXuiButtonGetAction(static_cast<const uiXuiButton_s*>(button));
  return action != nullptr ? static_cast<int32_t>(action->action) : 0;
}

void* uiButtonMenuGetPadButton(const uiButtonMenu_s* menu, uint32_t pad) {
  return menu->panels[0].slots[pad].button;
}

uint32_t uiButtonMenuGetPadColour(const uiButtonMenu_s* menu, uint32_t pad) {
  const uint8_t* colour = menu->art[pad].colour;
  return (static_cast<uint32_t>(colour[0]) << 24) | (static_cast<uint32_t>(colour[1]) << 16) | (static_cast<uint32_t>(colour[2]) << 8) | colour[3];
}

void* uiButtonMenuGetTextField(uiButtonMenu_s* menu) {
  return &menu->panels[0];
}

uint32_t uiButtonMenuProxyGetHandle(const XuiButtonMenuProxy_s* proxy) {
  return proxy->menu;
}

uiXuiSystem_s* uiButtonMenuProxyGetXuiSystem(const XuiButtonMenuProxy_s* proxy) {
  return proxy->system;
}

uiButtonMenuPanel_s* uiButtonMenuGetPanel(uiButtonMenu_s* menu, uint32_t couch) {
  return &menu->panels[couch != 0 ? 1 : 0];
}

uint32_t uiButtonMenuPanelGetGroup(const uiButtonMenuPanel_s* panel) {
  return panel->mode;
}

void uiButtonMenuSetIgnoresCursor(uiButtonMenu_s* menu, uint32_t ignores) {
  menu->panels[0].frozen = ignores;
}

}  // namespace detip::native::ui

// The retail link order also files three steps of the cursor's cookie cutter here: the colours of its wedges, a wedge
// lit, and its cells spawned round a point.
namespace detip::native::cursor {

namespace {

using ml::fpu::MulAdd;

constexpr uint32_t kWedges = 8;
constexpr uint32_t kHalfColours = kCursorCookieCutterHalfColours;
constexpr int32_t kRegionOwnColours = 3;
constexpr uint32_t kCalloutWedgesFull = 82;
constexpr int32_t kWedgeAvatarCalls = 1;  // a wedge avatar whose mode is 1 runs its player's callout
constexpr float kWedgeCount = 8.0f;                           // 0x82152408

// The appearance the wedges are coloured from (92 bytes the caller keeps): two halves of ten colours (red, green, blue
// and alpha bytes) and a word, then the outline colour.
struct CookieCutterAppearanceHalf {
  uint8_t colours[10][4];
  uint32_t unknown_28;
};
struct CookieCutterAppearance {
  CookieCutterAppearanceHalf halves[2];
  uint32_t outline;  // +88
};
static_assert(sizeof(CookieCutterAppearanceHalf) == 44 && sizeof(CookieCutterAppearance) == 92);

// The cursor's perimeter appearance asset ("aid_misc_pinata_cursor_marker_appearance_cursorperimeter", read raw by the
// original at +0 and +44; a native loader fills it): the first colour of each half, packed RGBA.
struct CookieCutterPerimeterArt {
  uint32_t halves[2][kHalfColours];
};

// The cutter's cell colours (the shape asset's tables at the cursor's +3836): a half's colour by index; the outline
// is the word after both tables (+88).
uint32_t CutterColour(const cursorInst_s* cursor, uint32_t index) {
  return static_cast<const cursor::cursorAppearanceAsset_s*>(cursor->cutterShapeData.get())->Word(index);
}

uint32_t CutterOutline(const cursorInst_s* cursor) {
  return static_cast<const cursor::cursorAppearanceAsset_s*>(cursor->cutterShapeData.get())->ring;
}

// A cell value range of the cutter's params (the three pairs after the cell count, +264 to +284, unnamed in
// cursorCookieCutterParams_s): its low end and its high end.
float ParamsRange(const cursorCookieCutterParams_s* params, uint32_t offset) {
  float value = 0.0f;
  std::memcpy(&value, params->unknown_108 + offset, sizeof(value));
  return value;
}

// A value between the range's ends, by a random share.
float RandomInRange(const cursorCookieCutterParams_s* params, uint32_t offset) {
  const float from = ParamsRange(params, offset);
  const float range = ParamsRange(params, offset + 4) - from;
  return from + range * ml::RandomUnit();
}

}  // namespace

// cursorCookieCutterFillAppearance(cursor, out): the colours of the eight wedges (both halves): a lit wedge takes the
// cursor's perimeter art (outside region 3) or the cutter's own colour, an unlit one the params' blend colour; the
// outline from the cutter's colours. The original answers 1.
void cursorCookieCutterFillAppearance(cursorInst_s* cursor, cursorCookieCutterAppearance_s* appearance) {
  auto* out = reinterpret_cast<CookieCutterAppearance*>(appearance);
  const CookieCutterPerimeterArt* art = nullptr;
  if (garden::gardenRegionGetClosestRegionId(app::appSceneGetGarden(cursor->base.scene), &cursor->position) != kRegionOwnColours) {
    art = static_cast<const CookieCutterPerimeterArt*>(asset::assetManOpen("aid_misc_pinata_cursor_marker_appearance_cursorperimeter"));
  }
  const uint32_t unlit = CookieCutterParamsOf(cursor)->blendColour;
  for (uint32_t wedge = 0; wedge < kWedges; ++wedge) {
    for (uint32_t half = 0; half < 2; ++half) {
      uint32_t colour = unlit;
      if (static_cast<int32_t>(wedge) < cursor->cutterState) {
        colour = art != nullptr ? art->halves[half][0] : CutterColour(cursor, half * kHalfColours + wedge);
      }
      StoreBig32(out->halves[half].colours[wedge], colour);
    }
  }
  out->halves[0].unknown_28 = 0;
  out->halves[1].unknown_28 = 0;
  out->outline = CutterOutline(cursor);
  if (art != nullptr) {
    asset::assetManCloseUnitX(asset::meFindUnitByData(art));
  }
}
DETIP_NATIVE(sub_822C5010, cursorCookieCutterFillAppearance);

// cursorCookieCutterStepState(cursor, step): one more wedge lit (up to eight; step 0 puts them all out) and both wedge
// avatars recoloured. Lighting the eighth runs each wedge avatar's callout 82 and ticks the bag tool's targets.
void cursorCookieCutterStepState(cursorInst_s* cursor, uint32_t a) {
  CookieCutterAppearance appearance = {};
  bool full = false;
  if (a != 0) {
    const int32_t lit = cursor->cutterState;
    if (lit >= static_cast<int32_t>(kWedges)) {
      return;
    }
    cursor->cutterState = lit + 1;
    full = lit + 1 == static_cast<int32_t>(kWedges);
  } else {
    cursor->cutterState = 0;
  }
  cursorCookieCutterFillAppearance(cursor, reinterpret_cast<cursorCookieCutterAppearance_s*>(&appearance));
  cursorMarker_s* marker = cursor->marker;
  const uint32_t carrying = cursorMarkerGetKind(marker) == kCursorMarkerKindFull ? 1u : 0u;
  entity::entityAvatarPinataCursorSetWedgeColours(cursorMarkerGetWedge(marker, 0), reinterpret_cast<const cursorCookieCutterAppearance_s*>(&appearance.halves[0]), carrying);
  entity::entityAvatarPinataCursorSetWedgeColours(cursorMarkerGetWedge(marker, 1), reinterpret_cast<const cursorCookieCutterAppearance_s*>(&appearance.halves[1]), cursorMarkerGetKind(marker) == kCursorMarkerKindFull ? 1u : 0u);
  if (!full) {
    return;
  }
  cursorMarker_s* fullMarker = cursor->marker;
  for (uint32_t wedge = 0; wedge < 2; ++wedge) {
    avatar::avatarInst_s* avatar = cursorMarkerGetWedge(fullMarker, wedge);
    entity::entityAvatarPinataCursorInst_s* part = entity::CursorAvatarOf(avatar);
    if (part->mode == kWedgeAvatarCalls) {
      cursorInstRunCallout(part->player, avatar, kCalloutWedgesFull, nullptr);
    }
  }
  cursorToolBagTickTargets(cursor->target);
}
DETIP_NATIVE(sub_822C5388, cursorCookieCutterStepState);

// cursorCookieCutterSpawnCells(cursor, pos, radius): unless all eight wedges are lit, the cutter's cells spawned evenly
// round pos at radius (a wedge lit first when cells were out), each with random values from the params' ranges and a
// colour of its wedge (a random one once the wedges are nearly all lit), from one of the two colour tables at random.
void cursorCookieCutterSpawnCells(cursorInst_s* cursor, const ml::mlVec* pos, float radius) {
  if (cursor->cutterState == static_cast<int32_t>(kWedges)) {
    return;
  }
  const cursorCookieCutterParams_s* params = CookieCutterParamsOf(cursor);
  if (cursor->cutterCellsLeft > 0) {
    cursorCookieCutterStepState(cursor, 1);
  }
  const int32_t count = params->cellCount;
  cursor->cutterCellsLeft = count;
  if (count <= 0) {
    return;
  }
  auto* cells = static_cast<cursorCookieCutterCell_s*>(cursor->cutterCells.get());
  for (int32_t index = 0; index < cursor->cutterCellsLeft; ++index) {
    cursorCookieCutterCell_s& cell = cells[index];
    cell.kind = kCursorCookieCutterCellRising;
    const float low = params->risingTime.offset;
    const float range = params->risingTime.end - low;
    const float size = params->risingTime.least + range * ml::RandomUnit() + low;
    cell.time = size;
    cell.left = size;
    const float slot = static_cast<float>(index);
    const float angle = (ml::kTwoPi / static_cast<float>(cursor->cutterCellsLeft)) * slot;
    cell.yaw = angle;
    cell.start = {};
    const float sine = math::mathSin(angle);
    const float cosine = math::mathCos(angle);
    const float offsetZ = cell.start.z + cosine * radius;
    cell.start.x += sine * radius;
    cell.start.z = offsetZ;
    const float x = pos->x + cell.start.x;
    cell.start = {x, pos->y + cell.start.y, pos->z + offsetZ};
    cell.pos = {x, cell.start.y, cell.start.z};
    cell.reach = RandomInRange(params, 16);
    float value = RandomInRange(params, 8);
    std::memcpy(cell.unknown_24, &value, sizeof(value));
    cell.lift = RandomInRange(params, 0);
    const int32_t lit = cursor->cutterState;
    int32_t colourIndex = lit;
    if (lit + 1 >= static_cast<int32_t>(kWedges)) {
      colourIndex = static_cast<int32_t>(ml::RandomUnit() * kWedgeCount);
    }
    uint32_t* seed = ml::mlRndGetGlobalPtr();
    const uint32_t next = *seed * ml::rnd::kMultiplier + ml::rnd::kIncrement;
    *seed = next;
    const uint32_t entry = static_cast<int32_t>(next) > 0 ? static_cast<uint32_t>(colourIndex) : static_cast<uint32_t>(colourIndex) + kHalfColours;
    StoreBig32(cell.unknown_34, CutterColour(cursor, entry));
  }
}
DETIP_NATIVE(sub_822C5478, cursorCookieCutterSpawnCells);

}  // namespace detip::native::cursor
