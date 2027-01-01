// entity_avatar_pinata_bud_bouncerboard, native: the bouncer board, a pinata avatar showing a name tag: its class, its
// construction and end, its tick, its name tag, the XUI scenes its model shows and its messages (stage 1 keeps the first
// five in game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_biftree/entity_avatar_pinata_biftree_tick.cpp
// and the rest in entity_avatar_pinata_bud/entity_avatar_pinata_bud_class.cpp).

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bud/entity_avatar_pinata_bud_bouncerboard.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bud/entity_avatar_pinata_bud_bouncerboard_pending.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_produce_common.h"
#include "game/garden/garden_types.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/obj/obj.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_border_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_builder_types.h"

namespace detip::native::entity {

namespace {

using avatar::avatarInst_s;

constexpr int32_t kDefIdBouncerBoard = 64;
constexpr uint32_t kBoardStat = 4600;  // the player stat a board sets
constexpr uint32_t kSceneSign = 83;
constexpr uint32_t kSceneScroll = 82;
constexpr uint16_t kXuiEventSetText = 73;
constexpr int32_t kActionOpen = 189;
constexpr int32_t kGardenEventUnlock = 7;
constexpr int32_t kGardenEventUnlockJustForFun = 11;
constexpr char16_t kNameTagClassName[] = u"BouncerBoardNameTag";  // 0x8212C9A0
constexpr char16_t kBoardClassName[] = u"BouncerBoard";           // 0x8212C984
constexpr char16_t kSceneClassName[] = u"XuiScene";               // 0x82127A3C

// The messages the board reads (guest offsets in the comments).
struct XuiEventMsg {  // 11: the event at +12, its kind the halfword at +8 of it
  obj::objMsg_s head;
  uint8_t unknown_04[8];
  Ptr<const uint8_t> event;
};

struct BoardAction_s {  // an executed action, its id first
  int32_t id;
};

struct ActionMsg {  // 295: the action at +4, done at +12, its data at +20
  obj::objMsg_s head;
  Ptr<const BoardAction_s> action;
  Ptr<avatar::avatarInst_s> trigger;
  uint32_t done;
  uint8_t unknown_10[4];
  uint32_t data;
};

struct BoardGardenEvent_s {  // a garden event: its kind, the species it unlocks and the avatar it is about (+36)
  int32_t kind;
  int32_t species;
  uint8_t unknown_08[28];
  Ptr<avatarInst_s> avatar;
};

struct GardenEventMsg {  // 482: the event at +4
  obj::objMsg_s head;
  Ptr<const BoardGardenEvent_s> event;
};

uint32_t MessageSlot(obj::objInst_s* inst, obj::objMsg_s* msg) {
  return entityAvatarPinataBouncerBoard_meInstMessage(avatar_support::AsAvatar(inst), msg);
}

int32_t ConstructSlot(obj::objInst_s* inst, const obj::objParams_s* params, int32_t fromStream) {
  return static_cast<int32_t>(entityAvatarPinataBouncerBoard_meInstConstruct(avatar_support::AsAvatar(inst), params, fromStream));
}

// The XUI classes looked up once: BouncerBoardNameTag and XuiScene for the name tags (the words at 0x83D1FA54 and
// 0x83D1FA50), BouncerBoard and XuiScene for the scroll (0x83D1FA4C and 0x83D1FA48).
ui::uiXuiClass_s* g_nameTagClass = nullptr;
ui::uiXuiClass_s* g_nameTagSceneClass = nullptr;
ui::uiXuiClass_s* g_boardClass = nullptr;
ui::uiXuiClass_s* g_boardSceneClass = nullptr;

// The texture an XUI scene of the board draws into (+392, the scene's render texture): the scroll is a BouncerBoard,
// the sign and backplate BouncerBoardNameTag scenes, each a pinata scene first. Retail quirk: before the scenes are
// opened the original reads guest address 392; natively there is no texture then.
void* SceneTexture(const ui::uiBouncerBoard_s* source) {
  if (source == nullptr) {
    return nullptr;
  }
  return reinterpret_cast<const ui::uiXuiScenePinata_s*>(source)->scene.dbTexture.get();
}

// The name label of the board's sign or backplate (a BouncerBoardNameTag scene, its +472).
ui::uiXuiHandle* NameTagLabel(ui::uiBouncerBoard_s* source) {
  return &reinterpret_cast<ui::uiBouncerBoardNameTag_s*>(source)->name;
}

// An XUI scene of the board opened for the local user and its object found.
uint32_t OpenScene(avatarInst_s* board, uint32_t scene) {
  ui::uiXuiSystem_s* xui = ui::uiSystemInstGetXuiSystem();
  const uint32_t handle = ui::uiXuiSystemOpenScene(xui, scene, nullptr, ui::uiSystemInstGetUserIndex(), board, 0, 0xFFFFFFFFu, 0, 0, 1, 0);
  return ui::uiXuiHandleManagerGetObj(ui::uiXuiSystemGetHandleManager(xui), handle);
}

}  // namespace

// BouncerBoardNameTag::GetObjectFromHandle(handle): the XUI object of a name tag's handle; the BouncerBoardNameTag and
// XuiScene classes are looked up on the first call.
ui::uiBouncerBoard_s* BouncerBoardNameTag_GetObjectFromHandle(uint32_t handle) {
  if (g_nameTagClass == nullptr) {
    g_nameTagClass = ui::uiXuiFindClass(kNameTagClassName);
    g_nameTagSceneClass = ui::uiXuiFindClass(kSceneClassName);
  }
  void* object = nullptr;
  ui::uiXuiObjectFromHandle(handle, &object);
  return static_cast<ui::uiBouncerBoard_s*>(object);
}
DETIP_NATIVE(sub_8231B710, BouncerBoardNameTag_GetObjectFromHandle);

// entityAvatarPinataBouncerBoard_meGetSize(sizeInfo): a board's instance and parameter sizes (3808 and 616 bytes on the
// guest; its parameters are the pinata avatar's).
void entityAvatarPinataBouncerBoard_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = avatar_support::EntityInstanceSize<entityAvatarPinataBouncerBoardInst_s>();
  sizeInfo->parameters = avatar_support::PinataAvatarParamsSize();
}
DETIP_NATIVE(sub_8231B788, entityAvatarPinataBouncerBoard_meGetSize);

// entityAvatarPinataBouncerBoardClassFuncGet(): the board's function table, the pinata avatar's with its size,
// constructor, destructor, messages, tick and draw (the pinata avatar's) over it. (IDA:
// rex_class_entityAvatarPinataBouncerBoard_ClassFuncInit; it is the getter.)
obj::objFunc_s* entityAvatarPinataBouncerBoardClassFuncGet() {
  auto& table = avatar_support::ClassFuncs<entityAvatarPinataBouncerBoardInst_s>();
  return avatar_support::ClassFuncGet(table, [&table] {
    pinataavatar::pinataavatarFunc_s* funcs = table.funcs;
    pinataavatar::pinataavatarClassFuncInit(funcs);
    obj::objFunc_s& objFuncs = funcs->avatar.objFunctions;
    objFuncs.getSize = entityAvatarPinataBouncerBoard_meGetSize;
    objFuncs.constructor = ConstructSlot;
    objFuncs.destructor = avatar_support::DestructSlot<entityAvatarPinataBouncerBoard_meInstDestruct>;
    objFuncs.message = MessageSlot;
    funcs->avatar.tickX = entityAvatarPinataBouncerBoard_meInstTick;
    funcs->avatar.draw = pinataavatar::pinataavatarInstDraw;  // j_pinataavatarInstDraw on the guest
  });
}
DETIP_NATIVE(sub_8231B7A0, entityAvatarPinataBouncerBoardClassFuncGet);

// entityAvatarPinataBouncerBoard_meInstConstruct(board, params, fromStream): no textures nor value yet, its timer at
// full speed unless built from a stream; the board's player stat set and its journal entry unlocked. Returns 1.
uint32_t entityAvatarPinataBouncerBoard_meInstConstruct(avatarInst_s* board, [[maybe_unused]] const obj::objParams_s* params, int32_t fromStream) {
  entityAvatarPinataBouncerBoardInst_s* part = BouncerBoardOf(board);
  for (entityAvatarPinataBouncerBoardTexture_s& texture : part->textures) {
    texture.source = nullptr;
    texture.texOverride = nullptr;
  }
  part->value = nullptr;
  if (fromStream == 0) {
    board->_timer.scalar = 1.0f;
  }
  support::supportPinataMsg_Send_SetClearPlayerStat(kBoardStat, 1);
  support::supportPinataMsg_Send_JournalEntryUnlock(board->_pinata.tag);
  return 1;
}
DETIP_NATIVE(sub_8231B838, entityAvatarPinataBouncerBoard_meInstConstruct);

// entityAvatarPinataBouncerBoard_meInstDestruct(board): the three texture overrides emptied and freed.
void entityAvatarPinataBouncerBoard_meInstDestruct(avatarInst_s* board) {
  for (entityAvatarPinataBouncerBoardTexture_s& texture : BouncerBoardOf(board)->textures) {
    gl::glModelTexOverride_s* texOverride = texture.texOverride;
    if (texOverride == nullptr) {
      continue;
    }
    gl::glModelTexOverrideReplaceTexture(texOverride, nullptr, 0);
    gl::glMemFree(texOverride);
    texture.texOverride = nullptr;
  }
}
DETIP_NATIVE(sub_8231B8B0, entityAvatarPinataBouncerBoard_meInstDestruct);

// entityAvatarPinataBouncerBoard_meInstTick(board): each texture override takes its scene's texture (the original does
// not test for an override here) and runs on by the tick's step; then the pinata avatar's tick.
void entityAvatarPinataBouncerBoard_meInstTick(avatarInst_s* board) {
  entityAvatarPinataBouncerBoardInst_s* part = BouncerBoardOf(board);
  for (entityAvatarPinataBouncerBoardTexture_s& texture : part->textures) {
    gl::glModelTexOverrideReplaceTexture(texture.texOverride, SceneTexture(texture.source), 0);
  }
  for (entityAvatarPinataBouncerBoardTexture_s& texture : part->textures) {
    if (texture.texOverride.get() != nullptr) {
      gl::glModelTexOverrideUpdate(texture.texOverride, board->_timer.secs);
    }
  }
  pinataavatar::pinataavatarInstTick(board);
}
DETIP_NATIVE(sub_8231B950, entityAvatarPinataBouncerBoard_meInstTick);

// entityAvatarPinataBouncerBoard_meSetNameTag(board, value) (name proposed): the board flips, its name tag shows the
// text of its sign text scene (none when that is not a text), and the value is kept.
void entityAvatarPinataBouncerBoard_meSetNameTag(avatarInst_s* board, const char16_t* value) {
  entityAvatarPinataBouncerBoardInst_s* part = BouncerBoardOf(board);
  produce::PlayAnim(board, "flip");
  const char16_t* text = nullptr;
  const uint32_t object = *NameTagLabel(part->textures[kBouncerBoardSignText].source);
  const ui::uiXuiClass_s* textClass = ui::uiXuiGetTextClass();
  if (object != 0 && textClass != nullptr) {
    const uint32_t cast = ui::uiXuiDynamicCast(object, textClass);
    if (cast != 0) {
      void* element = nullptr;
      if (ui::uiXuiObjectFromHandle(cast, &element) >= 0 && element != nullptr) {
        text = ui::uiXuiTextGetText(element);
      }
    }
  }
  ui::XuiTextElementSetText(NameTagLabel(part->textures[kBouncerBoardBackplate].source), text);
  part->value = value;
}
DETIP_NATIVE(sub_8231BD38, entityAvatarPinataBouncerBoard_meSetNameTag);

// entityAvatarPinataBouncerBoardOpenScenes(board) (name proposed): the board's three texture overrides of its model
// ("scroll", "signtext1", "text_backplate"), and its three XUI scenes (83 twice, then 82) opened for the local user, each
// one's texture put on its override (the scroll's found through the BouncerBoard and XuiScene classes, looked up once).
void entityAvatarPinataBouncerBoardOpenScenes(avatarInst_s* board) {
  entityAvatarPinataBouncerBoardInst_s* part = BouncerBoardOf(board);
  entityAvatarPinataBouncerBoardTexture_s& scroll = part->textures[kBouncerBoardScroll];
  entityAvatarPinataBouncerBoardTexture_s& sign = part->textures[kBouncerBoardSignText];
  entityAvatarPinataBouncerBoardTexture_s& backplate = part->textures[kBouncerBoardBackplate];
  model::modelInst_s* model = board->_model.draw;
  scroll.texOverride = gl::glModelTexOverrideAlloc(model, "scroll");
  sign.texOverride = gl::glModelTexOverrideAlloc(model, "signtext1");
  backplate.texOverride = gl::glModelTexOverrideAlloc(model, "text_backplate");
  sign.source = BouncerBoardNameTag_GetObjectFromHandle(OpenScene(board, kSceneSign));
  gl::glModelTexOverrideReplaceTexture(sign.texOverride, SceneTexture(sign.source), 0);
  backplate.source = BouncerBoardNameTag_GetObjectFromHandle(OpenScene(board, kSceneSign));
  gl::glModelTexOverrideReplaceTexture(backplate.texOverride, SceneTexture(backplate.source), 0);
  const uint32_t scrollHandle = OpenScene(board, kSceneScroll);
  if (g_boardClass == nullptr) {
    g_boardClass = ui::uiXuiFindClass(kBoardClassName);
    g_boardSceneClass = ui::uiXuiFindClass(kSceneClassName);
  }
  void* object = nullptr;
  ui::uiXuiObjectFromHandle(scrollHandle, &object);
  scroll.source = static_cast<ui::uiBouncerBoard_s*>(object);
  gl::glModelTexOverrideReplaceTexture(scroll.texOverride, SceneTexture(scroll.source), 0);
}
DETIP_NATIVE(sub_8231BB80, entityAvatarPinataBouncerBoardOpenScenes);

// entityAvatarPinataBouncerBoard_meInstMessage(board, msg): put in a scene (163) or shown (173) the garden's budget is
// told (0 or 1) and the scenes opened; an XUI event 11 of kind 73 sets the sign's text to the board's value; action 189
// executed (295) goes to its scroll scene and is marked done; a garden event (482) of kind 7 unlocks its species unless
// just for fun is on, of kind 11 while it is on (unless the garden's species table has it already). Then the pinata
// avatar's handler, whose answer it returns.
uint32_t entityAvatarPinataBouncerBoard_meInstMessage(avatarInst_s* board, obj::objMsg_s* msg) {
  entityAvatarPinataBouncerBoardInst_s* part = BouncerBoardOf(board);
  // The garden of the board's own juice (+2428), as the original reads it: the team data does not point at the juice
  // yet while the avatar part is made from a save (the model set message, 37).
  garden::gardenMain_s* const garden = avatar_support::PinataAvatarOf(board)->juice.garden;
  switch (msg->id) {
    case 11: {
      const uint8_t* event = reinterpret_cast<const XuiEventMsg*>(msg)->event;
      uint16_t kind;
      std::memcpy(&kind, event + 8, sizeof(kind));
      if (kind == kXuiEventSetText) {
        ui::XuiTextElementSetText(NameTagLabel(part->textures[kBouncerBoardSignText].source), part->value);
      }
      break;
    }
    case 163:
    case 173:
      garden::gardenBudgetSetAvatar(garden, board);  // the original also leaves whether it was message 173 in r5
      entityAvatarPinataBouncerBoardOpenScenes(board);
      break;
    case 295: {
      auto* action = reinterpret_cast<ActionMsg*>(msg);
      if (action->action.get() != nullptr && action->action->id == kActionOpen) {
        ui::BouncerBoard_meOpen(part->textures[kBouncerBoardScroll].source, action->data);
        action->done = 1;
      }
      break;
    }
    case 482: {
      const BoardGardenEvent_s* event = reinterpret_cast<const GardenEventMsg*>(msg)->event;
      if (event->kind == kGardenEventUnlock) {
        if (player::playerInstGetJustForFunFlag() == 0) {
          garden::gardenBudgetUnlockSpecies(garden, event->species, 0);
        }
      } else if (event->kind == kGardenEventUnlockJustForFun && player::playerInstGetJustForFunFlag() != 0) {
        const int32_t species = event->avatar->_pinata.tag;
        if (garden->bouncerBoard.board == nullptr || garden::gardenMainGetSpeciesUnlocked(garden, species) == 0) {
          garden::gardenBudgetUnlockSpecies(garden, species, 0);
        }
      }
      break;
    }
    default:
      break;
  }
  return pinataavatar::_pinataavatarMessageHandler(board, msg);
}
DETIP_NATIVE(sub_8231B9F8, entityAvatarPinataBouncerBoard_meInstMessage);

// The board's class getter put on the native object factory (native only).
void entityAvatarPinataBouncerBoardInstall() {
  obj::objDefSetClassFuncGet(kDefIdBouncerBoard, entityAvatarPinataBouncerBoardClassFuncGet);
}

}  // namespace detip::native::entity
