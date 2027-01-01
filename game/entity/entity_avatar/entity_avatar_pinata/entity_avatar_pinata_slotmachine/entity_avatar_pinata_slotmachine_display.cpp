// entity_avatar_pinata_slotmachine_display, native: what the slot machine shows: its textures and texture overrides,
// the reel icons (their textures loaded asynchronously and drawn from the list shown), the accessory it loads, the
// price and display scenes, and the xui enable messages the linker placed here.

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/asset/asset_aid.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_slotmachine/entity_avatar_pinata_slotmachine_crateicons.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_slotmachine/entity_avatar_pinata_slotmachine_support.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_mateminigame.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/obj/obj.h"
#include "game/scenegraph/scenegraph.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_label.h"
#include "game/support/support_pinata_msg.h"

namespace detip::native::entity {

using namespace slotmachine;

namespace {

constexpr uint32_t kMsgEnableState = 2003;     // XM_SET_ENABLE
constexpr uint32_t kMsgItemSeen = 683;         // to the ui system with the item's tag
constexpr uint32_t kQueryAccessoryLoaded = 0;
constexpr int32_t kStateLoading = 1;
constexpr int32_t kStateLoaded = 2;
constexpr int32_t kTypeItem = 0;
constexpr int32_t kRowStart = 8;               // the selected row shows third from the top
constexpr uint32_t kNameBufferSize = 2048;     // the shared name buffer's size (the guest's at 0x83E9ECB0)
constexpr uint32_t kAidTextSize = 128;         // an asset name the icons copy (strncpy_s's 128)
constexpr uint32_t kIconRows = 5;
constexpr int32_t kActivityGarden = 13;        // the player activities the display types turn on
constexpr int32_t kActivityGift = 14;

// The texture override names the machine makes.
constexpr const char* kOverrideCursor = "REEL_CURSOR";  // 0x8212E5F8
constexpr const char* kOverrideFace = "FACE_0";         // 0x8212E604
constexpr const char* kOverrideDescription = "TEXT_4";  // 0x8212E618
constexpr const char* kOverridePrice = "TEXT_3";        // 0x8212E620
constexpr const char* kOverrideSection = "TEXT_1";      // 0x8212E628
constexpr const char* kOverrideTitle = "TEXT_0";        // 0x8212E630
constexpr const char* kOverrideSale = "SALE_0";         // 0x8212E638
constexpr const char* kIconLabelNone = "";              // 0x820A0E08
constexpr const char* kIconLabelBack = " _bg";          // 0x8212E610
constexpr const char* kIconColumnLabelBack = "_bg";     // 0x8212E60C
constexpr const char* kIconNameFormat = "Reel%i_%i%s";    // 0x8212E640
constexpr const char* kIconNameFormat0 = "Reel%i_0%i%s";  // 0x8212E64C

// The icon asset names of the special items and the default icon.
constexpr const char* kIconNameDefault = "aid_texture_common_notexturewarning";  // 0x8212E76C
constexpr const char* kIconNamesSpecial[] = {"aid_texture_pinata_ui_surprisecrate1", "aid_texture_pinata_ui_surprisecrate2", "aid_texture_pinata_ui_surprisecrate3"};  // 0x8212E6F4 on

// The icon tables' offsets (from 0x83D1E0A0): the classes' 508 byte records (+128), the class names (+1144, 128 bytes
// each), the accessory colours (+1144 +1664) and the vehicles (+4600 +4, 440 bytes each).
constexpr uint32_t kIconTableRecords = 128;
constexpr uint32_t kIconTableRecordSize = 508;
constexpr uint32_t kIconTableClasses = 1144;
constexpr uint32_t kIconTableColours = 1144 + 1664;
constexpr uint32_t kIconTableVehicles = 4600 + 4;
constexpr uint32_t kIconTableVehicleSize = 440;

// The xui scenes the machine opens and the classes their objects are made of.
struct XuiClassCache {
  ui::uiXuiClass_s* base;
  ui::uiXuiClass_s* own;
};

constexpr const char16_t* kXuiBaseClassName = u"XuiScene";  // 0x82127A3C

// The xui class caches of the original (pairs of words at 0x83D2163C to 0x83D21678), one per scene.
XuiClassCache& ClassCache(uint32_t scene) {
  static XuiClassCache caches[8] = {};
  return caches[scene & 7u];
}

// An override let go: its texture replaced by none, then freed; the field cleared.
void FreeOverride(Ptr<gl::glModelTexOverride_s>* field) {
  gl::glModelTexOverride_s* override = *field;
  gl::glModelTexOverrideReplaceTexture(override, nullptr, 0u);
  gl::glMemFree(override);
  *field = nullptr;
}

// An icon's override undone: its texture cleared, its mapping index found again when unknown, the model's mapping given
// back its own texture, and the override freed.
void ResetIconOverride(gl::glModelTexOverride_s* override) {
  int32_t* const index = gl::glModelTexOverrideGetMappingIndex(override);
  const int32_t was = *index;
  gl::glModelTexOverrideClearTexture(override);
  model::modelInst_s* const model = gl::glModelTexOverrideGetModel(override);
  if (was == -1) {
    *index = scenegraph::scenegraphInstGetTextureMappingIndex(gl::glModelGetScenegraph(model), gl::glModelTexOverrideGetName(override));
  }
  gl::glModelRestoreMappingTexture(model, *index);
  gl::glMemFree(override);
}

// A texture the machine opened closed, and the field cleared.
void CloseTexture(Ptr<void>* field) {
  asset::assetManCloseData(*field);
  *field = nullptr;
}

// The xui object of the scene `id` opened for this machine. Its xui classes are looked up once into the scene's cache.
}  // namespace

namespace slotmachine {

void* OpenSceneElement(avatarInst_s* machine, ui::uiXuiSystem_s* xui, uint32_t id, const char16_t* className) {
  const uint32_t handle = ui::uiXuiSystemOpenScene(xui, id, nullptr, ui::uiSystemInstGetUserIndex(), machine, 0u, 0xFFFFFFFFu, 0u, 0u, 1u, 0u);
  const uint32_t object = ui::uiXuiHandleManagerGetObj(ui::uiXuiSystemGetHandleManager(xui), handle);
  XuiClassCache& cache = ClassCache(id);
  if (cache.own == nullptr) {
    cache.own = ui::uiXuiFindClass(className);
    cache.base = ui::uiXuiFindClass(kXuiBaseClassName);
  }
  void* element = nullptr;
  ui::uiXuiObjectFromHandle(object, &element);
  return element;
}

}  // namespace slotmachine

namespace {

// The display element of scene `id`, kept in `field` and its texture put on its override.
void ShowDisplayElement(avatarInst_s* machine, ui::uiXuiSystem_s* xui, uint32_t id, const char16_t* className, Ptr<void>* field, gl::glModelTexOverride_s* override) {
  void* element = slotmachine::OpenSceneElement(machine, xui, id, className);
  *field = element;
  gl::glModelTexOverrideReplaceTexture(override, ui::uiSlotMachineSceneGetTexture(element), 0u);
}

// The class icon asset id of a kind: the kind's id in the machine (+5552 + kind * 8; kinds 45 and 46 read the house and
// crate slot ids after them, as the original's arithmetic does).
uint8_t* KindAid(Inst* part, int32_t kind) {
  return reinterpret_cast<uint8_t*>(part) + offsetof(Inst, kindAids) + static_cast<intptr_t>(kind) * static_cast<intptr_t>(avatar::kAidSize);
}

// The reels' icons drawn from the shown list: from two rows above the selection, past the end empty.
void RefreshIcons(avatarInst_s* machine, uint32_t count, uint32_t firstIndex) {
  Inst* part = SlotMachineOf(machine);
  uint32_t empty = 0;
  uint32_t index = 0;
  if (firstIndex > static_cast<uint32_t>(kRowStart)) {
    index = firstIndex - static_cast<uint32_t>(kRowStart);
  } else {
    empty = static_cast<uint32_t>(kRowStart) - firstIndex;
  }
  const ds::dsList2_s* list = ShownList(part);
  // Without a list the original reads the item base at guest address 0; natively no item is read then (count is 0).
  Item* item = list != nullptr ? ItemAt(list, index) : nullptr;
  uint8_t aid[avatar::kAidSize];
  int8_t label = -1;
  for (uint32_t slot = 0; slot < kSlotMachineIcons; ++slot) {
    Icon* icon = &part->icons[slot];
    Icon* back = &part->backs[slot];
    if (slot < empty || !(index < count)) {
      CrateIconsShowItem(machine, slot, nullptr);  // native only: the received crate icons
      entityAvatarPinataSlotMachine_meKillIcon(icon);
      gl::glModelTexOverrideReplaceTexture(icon->override, part->textureDefault, 0u);
      continue;
    }
    CrateIconsShowItem(machine, slot, item);  // native only: the received crate icons
    void* texture = nullptr;
    if (item->kind == kKindCrate && item->type == kTypeItem && item->tag == kTagCrateSlot) {
      const uint32_t pass = item->pass;
      texture = pass == 0 ? part->textureSlotC.get() : pass == 2 ? part->textureSlotB.get() : part->textureSlotA.get();
    }
    if (texture == nullptr) {
      texture = item->count == 0 ? part->textureDefault.get() : part->textureFrame.get();
    }
    if (texture != back->backTexture.get()) {
      gl::glModelTexOverrideReplaceTexture(back->override, texture, 1u);
      back->backTexture = texture;
    }
    if (entityAvatarPinataSlotMachine_meGetItemIconAid(machine, item, aid, &label) == 0) {
      entityAvatarPinataSlotMachine_meKillIcon(icon);
    } else {
      const int32_t newLabel = label;
      if (newLabel > -1) {
        if (newLabel != icon->label) {
          entityAvatarPinataSlotMachine_meKillIcon(icon);
          icon->label = static_cast<int8_t>(newLabel);
        }
      } else if (std::memcmp(icon->aid, aid, avatar::kAidSize) != 0) {
        entityAvatarPinataSlotMachine_meKillIcon(icon);
        icon->state = kStateLoading;
        asset::CopyAid(icon->aid, aid);
        icon->label = -1;
        asset::assetManOpenAsync(aid, icon, entityAvatarPinataSlotMachine_meIconAsyncLoadCallback);
      }
    }
    icon->usesClassIcon = item->available == 0 ? 1u : 0u;
    entityAvatarPinataSlotMachine_meSetItemTexture(machine, icon);
    ++index;
    ++item;
  }
}

}  // namespace

// entityAvatarPinataSlotMachine_meInitTextureForItem(icon, model, column, row, label, columnLabel): the icon's override,
// named Reel<row + 1>_0<label> for column 0 and Reel<row + 1>_0<column><columnLabel> otherwise (the original passes its
// sixth argument for the second), and the icon cleared. (The textures' init hands the loop's row as `column` and its
// column as `row`.)
void entityAvatarPinataSlotMachine_meInitTextureForItem(Icon* icon, model::modelInst_s* model, uint32_t column, uint32_t row, const char* label, const char* columnLabel) {
  char name[kNameBufferSize];
  if (column == 0) {
    libcmt::sprintf_s(name, kNameBufferSize, kIconNameFormat, row + 1, 0u, label);
  } else {
    libcmt::sprintf_s(name, kNameBufferSize, kIconNameFormat0, row + 1, column, columnLabel);
  }
  icon->override = gl::glModelTexOverrideAlloc(model, name);
  std::memset(icon->aid, 0, sizeof(icon->aid));
  icon->state = 0;
  icon->texture = nullptr;
  icon->label = -1;
  icon->backTexture = nullptr;
}
DETIP_NATIVE(sub_82363418, entityAvatarPinataSlotMachine_meInitTextureForItem);

// entityAvatarPinataSlotMachine_meKillIcon(icon): a loaded icon's texture closed; the icon's asset and label cleared.
void entityAvatarPinataSlotMachine_meKillIcon(Icon* icon) {
  const int32_t state = icon->state;
  if (state == kStateLoaded) {
    asset::assetManCloseData(icon->texture);
    icon->texture = nullptr;
    std::memset(icon->aid, 0, sizeof(icon->aid));
    icon->state = 0;
  } else if (state == kStateLoading) {
    std::memset(icon->aid, 0, sizeof(icon->aid));
  }
  icon->label = -1;
}
DETIP_NATIVE(sub_82363768, entityAvatarPinataSlotMachine_meKillIcon);

// entityAvatarPinataSlotMachine_meSetItemTexture(machine, icon): the icon's texture: its garden label's, the selected
// class's icon (an item not available), its own, or the machine's default. Natively a received crate the player packed
// shows its own texture badged with what it holds (entity_avatar_pinata_slotmachine_crateicons.h).
void entityAvatarPinataSlotMachine_meSetItemTexture(avatarInst_s* machine, Icon* icon) {
  Inst* part = SlotMachineOf(machine);
  void* texture = nullptr;
  if (icon->label > -1) {
    texture = support::gardenMainGetLabels(static_cast<uint32_t>(static_cast<uint8_t>(icon->label)));
  } else if (icon->usesClassIcon != 0 && part->soldOut != nullptr) {
    texture = ui::uiSlotMachineSceneGetTexture(part->soldOut);
  } else {
    texture = CrateIconsTexture(machine, icon, icon->texture);
    if (texture == nullptr) {
      texture = part->textureDefault;
    }
  }
  gl::glModelTexOverrideReplaceTexture(icon->override, texture, 0u);
}
DETIP_NATIVE(sub_823666D8, entityAvatarPinataSlotMachine_meSetItemTexture);

// entityAvatarPinataSlotMachineHasLoadedAccessory(machine, accessory): whether the accessory loaded is this one (on the
// actor the menu dresses).
uint32_t entityAvatarPinataSlotMachineHasLoadedAccessory(avatarInst_s* machine, const Item* accessory) {
  constexpr uint32_t kModelNameSize = 144;  // the original's frame room for the model's name
  Inst* part = SlotMachineOf(machine);
  if (part->accessoryState != kStateLoaded) {
    return 0;
  }
  char name[kModelNameSize];
  uint8_t aid[avatar::kAidSize];
  support::supportPinataAccessoryGetModelAid(name, accessory->tag, part->accessoryColour);
  asset::statsCommonGetStatsAidFromTag(name, aid);
  return std::memcmp(part->accessoryAid, aid, avatar::kAidSize) == 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_82367090, entityAvatarPinataSlotMachineHasLoadedAccessory);

// entityAvatarPinataSlotMachineSetItemPrice(machine, price): the price shown, and its element shown.
void entityAvatarPinataSlotMachineSetItemPrice(avatarInst_s* machine, int32_t price) {
  static char16_t text[kNameBufferSize];  // the guest's static at 0x83E9F4B0
  Inst* part = SlotMachineOf(machine);
  void* display = part->price;
  gl::glStringUnicodePrintf(text, kNameBufferSize, u"%i", price);  // 0x8214B4CC
  ui::XuiTextElementSetText(ui::uiSlotMachineItemPriceGetText(display), text);
  ui::uiXuiElementSetShow(ui::uiXuiObjectGetHandle(part->price), 1u);
}
DETIP_NATIVE(sub_82367CC0, entityAvatarPinataSlotMachineSetItemPrice);

// entityAvatarPinataSlotMachine_meKillAsyncAccessory(machine): the accessory loading forgotten, a loaded one closed.
// (The original takes a second argument it does not read.)
void entityAvatarPinataSlotMachine_meKillAsyncAccessory(avatarInst_s* machine) {
  Inst* part = SlotMachineOf(machine);
  const int32_t state = part->accessoryState;
  if (state == kStateLoaded) {
    asset::assetManCloseData(part->accessoryData);
    part->accessoryData = nullptr;
    part->accessoryState = 0;
  } else if (state != kStateLoading) {
    return;
  }
  std::memset(part->accessoryAid, 0, sizeof(part->accessoryAid));
}
DETIP_NATIVE(sub_823684D8, entityAvatarPinataSlotMachine_meKillAsyncAccessory);

// meSetCurrentDisplayType(type): the player activities 13 and 14 switched off, then the one of the type on (13 or 14).
void meSetCurrentDisplayType(int32_t type) {
  support::supportPinataMsg_Send_SetPlayerActivity(static_cast<uint32_t>(kActivityGarden), 0u);
  support::supportPinataMsg_Send_SetPlayerActivity(static_cast<uint32_t>(kActivityGift), 0u);
  if (type >= kActivityGarden && type <= kActivityGift) {
    support::supportPinataMsg_Send_SetPlayerActivity(static_cast<uint32_t>(type), 1u);
  }
}
DETIP_NATIVE(sub_823686A0, meSetCurrentDisplayType);

// XuiControlSetEnable(control, enable): the control told to enable or disable itself. Returns XuiSendMessage's answer.
int32_t XuiControlSetEnable(uint32_t control, uint32_t enable) {
  scenecontrol::xuiMessage_s msg{};
  uint32_t data = 0;
  XuiMessageSetEnablestate(&msg, &data, enable);
  return ui::uiXuiSendMessage(control, &msg);
}
DETIP_NATIVE(sub_82368730, XuiControlSetEnable);

// XuiMessageSetEnablestate(msg, data, enable): an enable state message (2003) with its 4 byte data. Returns the message.
scenecontrol::xuiMessage_s* XuiMessageSetEnablestate(scenecontrol::xuiMessage_s* msg, uint32_t* data, uint32_t enable) {
  scenecontrol::mateminigame::XuiMessageInit2003(msg);
  ui::uiXuiMessageExtra4(msg, data, static_cast<uint32_t>(sizeof(*data)));
  *data = enable;
  return msg;
}
DETIP_NATIVE(sub_82368778, XuiMessageSetEnablestate);

// XuiControlSetEnable(control, enable): the same, a second copy of it in the xui code.
int32_t XuiControlSetEnable2(uint32_t control, uint32_t enable) {
  scenecontrol::xuiMessage_s msg{};
  uint32_t data = 0;
  XuiMessageSetEnablestate2(&msg, &data, enable);
  return ui::uiXuiSendMessage(control, &msg);
}
DETIP_NATIVE(sub_825C3F98, XuiControlSetEnable2);

// XuiMessageSetEnablestate(msg, data, enable): the same, a second copy of it in the xui code.
scenecontrol::xuiMessage_s* XuiMessageSetEnablestate2(scenecontrol::xuiMessage_s* msg, uint32_t* data, uint32_t enable) {
  scenecontrol::mateminigame::XuiMessage(msg, kMsgEnableState);
  ui::uiXuiMessageExtra4(msg, data, static_cast<uint32_t>(sizeof(*data)));
  *data = enable;
  return msg;
}
DETIP_NATIVE(sub_825C3FD8, XuiMessageSetEnablestate2);

// entityAvatarPinataSlotMachine_meIconAsyncLoadCallback(icon, aid, data): an icon's texture loaded: kept and shown when
// the menu still runs and the icon still wants it (and has not got it), else closed again (an icon that wants nothing
// any more is marked unloaded).
void entityAvatarPinataSlotMachine_meIconAsyncLoadCallback(void* context, const uint8_t* aid, void* data) {
  auto* icon = static_cast<Icon*>(context);
  if (*entityAvatarPinataSlotMachineGetCurrent() == 0) {
    asset::assetManCloseData(data);
    return;
  }
  if (std::memcmp(aid, icon->aid, avatar::kAidSize) != 0) {
    asset::assetManCloseData(data);
    if (!asset::AidIsSet(icon->aid)) {
      icon->state = 0;
    }
    return;
  }
  if (icon->state == kStateLoaded) {
    asset::assetManCloseData(data);
    return;
  }
  icon->texture = data;
  icon->state = kStateLoaded;
  entityAvatarPinataSlotMachine_meSetItemTexture(icon->machine, icon);
}
DETIP_NATIVE(sub_82368328, entityAvatarPinataSlotMachine_meIconAsyncLoadCallback);

// entityAvatarPinataSlotMachine_meAccessoryAsyncLoadCallback(machine, aid, data): the accessory loaded: kept when the
// menu still runs and the machine still wants it (and has not got it), the abilities set again and the owner told
// (query 0); else closed again (a machine that wants nothing any more is marked unloaded).
void entityAvatarPinataSlotMachine_meAccessoryAsyncLoadCallback(void* context, const uint8_t* aid, void* data) {
  auto* machine = static_cast<avatarInst_s*>(context);
  Inst* part = SlotMachineOf(machine);
  if (*entityAvatarPinataSlotMachineGetCurrent() == 0) {
    asset::assetManCloseData(data);
    return;
  }
  if (std::memcmp(aid, part->accessoryAid, avatar::kAidSize) != 0) {
    asset::assetManCloseData(data);
    if (!asset::AidIsSet(part->accessoryAid)) {
      part->accessoryState = 0;
    }
    return;
  }
  if (part->accessoryState == kStateLoaded) {
    asset::assetManCloseData(data);
    return;
  }
  part->accessoryData = data;
  part->accessoryState = kStateLoaded;
  _entityAvatarPinataSlotMachineSetSlotMachineAbilities(machine, part->enabled);
  NotifySelected(machine, kQueryAccessoryLoaded);
}
DETIP_NATIVE(sub_82368538, entityAvatarPinataSlotMachine_meAccessoryAsyncLoadCallback);

// entityAvatarPinataSlotMachine_meLoadAsyncAccessory(machine, tag): the model of accessory `tag` for the base animal of
// the actor the menu dresses; when it is not the one already loading, the old load is killed, the new one marked and its
// asset id kept, and its asset opened asynchronously (meAccessoryAsyncLoadCallback called back with the machine). The
// original lowers the stats unit's use count at guest address 8 without a unit.
void entityAvatarPinataSlotMachine_meLoadAsyncAccessory(avatarInst_s* machine, int32_t tag) {
  constexpr uint32_t kModelNameSize = 160;  // the original's frame room for the model's name
  Inst* part = SlotMachineOf(machine);
  const int32_t group = support::supportPinataAnimalGetBaseTag(part->accessoryColour);
  stats::statsManagerUnit_s* unit = StatsOpen(tag);
  char modelName[kModelNameSize];
  stats::statsAvatarAccessoryGetModelAid(StatsData<stats::statsAvatarAccessory_s>(unit), group, modelName);
  StatsClose(unit);
  uint8_t statsAid[avatar::kAidSize];
  asset::statsCommonGetStatsAidFromTag(modelName, statsAid);
  if (std::memcmp(statsAid, part->accessoryAid, avatar::kAidSize) == 0) {
    return;
  }
  entityAvatarPinataSlotMachine_meKillAsyncAccessory(machine);
  part->accessoryState = kStateLoading;
  asset::CopyAid(part->accessoryAid, statsAid);
  asset::assetManOpenAsync(statsAid, machine, entityAvatarPinataSlotMachine_meAccessoryAsyncLoadCallback);
}
DETIP_NATIVE(sub_823683E0, entityAvatarPinataSlotMachine_meLoadAsyncAccessory);

// entityAvatarPinataSlotMachine_meInitTexturesAndOverrides(machine, params): the machine's textures opened from the
// params (and gift slot 1's three), its asset ids copied, and its overrides made: the reels', both banks of icons (named
// by row and column) and the five of the display.
void entityAvatarPinataSlotMachine_meInitTexturesAndOverrides(avatarInst_s* machine, const obj::objParams_s* params) {
  constexpr uint32_t kGiftSlotCrates = 1;
  Inst* part = SlotMachineOf(machine);
  const entityAvatarPinataSlotMachineParams_s* own = SlotMachineParamsOf(params);
  part->textureGift = nullptr;
  part->textureDefault = asset::assetManOpen_821D1CD0(own->textureDefault);
  part->textureFrame = asset::assetManOpen_821D1CD0(own->textureFrame);
  part->textureBack = asset::assetManOpen_821D1CD0(own->textureBack);
  if (GiftSlot() == kGiftSlotCrates) {
    part->textureSlotA = asset::assetManOpen_821D1CD0(own->textureSlotA);
    part->textureSlotB = asset::assetManOpen_821D1CD0(own->textureSlotB);
    part->textureSlotC = asset::assetManOpen_821D1CD0(own->textureSlotC);
  } else {
    part->textureSlotA = nullptr;
    part->textureSlotB = nullptr;
    part->textureSlotC = nullptr;
  }
  for (uint32_t i = 0; i < 4; ++i) {
    asset::CopyAid(part->aids[i], own->aids[i]);
  }
  std::memcpy(part->kindAids, own->kindAids, sizeof(part->kindAids));
  asset::CopyAid(part->aidsB[0], own->aidsB[0]);
  asset::CopyAid(part->aidsB[1], own->aidsB[1]);
  model::modelInst_s* model = machine->_model.draw;
  part->cursorOverride = gl::glModelTexOverrideAlloc(model, kOverrideCursor);
  part->faceOverride = gl::glModelTexOverrideAlloc(model, kOverrideFace);
  for (uint32_t row = 0; row < kIconRows; ++row) {
    for (uint32_t column = 0; column < kSlotMachineIconColumns; ++column) {
      Icon* icon = &part->icons[row * kSlotMachineIconColumns + column];
      entityAvatarPinataSlotMachine_meInitTextureForItem(icon, model, row, column, kIconLabelNone, kIconLabelNone);
      icon->machine = machine;
      Icon* back = &part->backs[row * kSlotMachineIconColumns + column];
      entityAvatarPinataSlotMachine_meInitTextureForItem(back, model, row, column, kIconLabelBack, kIconColumnLabelBack);
      back->machine = machine;
    }
  }
  part->descriptionOverride = gl::glModelTexOverrideAlloc(model, kOverrideDescription);
  part->priceOverride = gl::glModelTexOverrideAlloc(model, kOverridePrice);
  part->sectionOverride = gl::glModelTexOverrideAlloc(model, kOverrideSection);
  part->titleOverride = gl::glModelTexOverrideAlloc(model, kOverrideTitle);
  part->saleOverride = gl::glModelTexOverrideAlloc(model, kOverrideSale);
}
DETIP_NATIVE(sub_82363038, entityAvatarPinataSlotMachine_meInitTexturesAndOverrides);

// entityAvatarPinataSlotMachine_meKillTexturesAndOverrides(machine): every override the init made freed (the icons'
// with their mappings put back and the icons killed) and every texture it opened closed.
void entityAvatarPinataSlotMachine_meKillTexturesAndOverrides(avatarInst_s* machine) {
  Inst* part = SlotMachineOf(machine);
  for (Ptr<gl::glModelTexOverride_s>* field : {&part->titleOverride, &part->sectionOverride, &part->saleOverride, &part->priceOverride, &part->descriptionOverride, &part->faceOverride, &part->cursorOverride}) {
    FreeOverride(field);
  }
  for (uint32_t i = 0; i < kSlotMachineIcons; ++i) {
    Icon* icon = &part->icons[i];
    Icon* back = &part->backs[i];
    ResetIconOverride(icon->override);
    icon->override = nullptr;
    entityAvatarPinataSlotMachine_meKillIcon(icon);
    icon->machine = nullptr;
    ResetIconOverride(back->override);
    back->override = nullptr;
    entityAvatarPinataSlotMachine_meKillIcon(back);
    back->backTexture = nullptr;
    back->machine = nullptr;
  }
  CrateIconsRelease(machine);  // native only: the received crate icons' textures
  CloseTexture(&part->textureFrame);
  CloseTexture(&part->textureDefault);
  CloseTexture(&part->textureBack);
  for (Ptr<void>* field : {&part->textureSlotA, &part->textureSlotB, &part->textureSlotC, &part->textureGift}) {
    if (*field != nullptr) {
      CloseTexture(field);
    }
  }
}
DETIP_NATIVE(sub_823634B0, entityAvatarPinataSlotMachine_meKillTexturesAndOverrides);

// entityAvatarPinataSlotMachine_meInitDisplay(machine): the five display scenes (38, 42, 41, 40 and 39) opened for this
// machine's user, each element kept and its texture put on its override.
void entityAvatarPinataSlotMachine_meInitDisplay(avatarInst_s* machine) {
  Inst* part = SlotMachineOf(machine);
  ui::uiXuiSystem_s* xui = ui::uiSystemInstGetXuiSystem();
  ShowDisplayElement(machine, xui, 38u, u"SlotMachineTitle", &part->title, part->titleOverride);       // 0x8212E530
  ShowDisplayElement(machine, xui, 42u, u"SlotMachineItemPrice", &part->price, part->priceOverride);   // 0x8212E5C4
  ShowDisplayElement(machine, xui, 41u, u"SlotMachineItemDesc", &part->description, part->descriptionOverride);  // 0x8212E59C
  ShowDisplayElement(machine, xui, 40u, u"SlotMachineSection", &part->section, part->sectionOverride);  // 0x8212E574
  ShowDisplayElement(machine, xui, 39u, u"SlotMachineSale", &part->sale, part->saleOverride);           // 0x8212E554
}
DETIP_NATIVE(sub_82367990, entityAvatarPinataSlotMachine_meInitDisplay);

// entityAvatarPinataSlotMachine_meSelectionChangedHandler(machine, refreshIcons): a new selection. On the items list an
// item with a count is counted down (with its parent), and a new item seen (not an early colour of an accessory) tells
// the ui system (683) and counts down its position; a later colour accessory starts loading. The reels' cursor scrolls
// to the column; when asked, the visible icons are redrawn.
void entityAvatarPinataSlotMachine_meSelectionChangedHandler(avatarInst_s* machine, uint32_t refreshIcons) {
  struct ItemSeenMsg {
    obj::objMsg_s head;
    int32_t tag;
  };
  Inst* part = SlotMachineOf(machine);
  const ds::dsList2_s* list = ShownList(part);
  const uint32_t count = list != nullptr ? static_cast<uint32_t>(list->listSize) : 0u;
  const int32_t shown = part->list;
  const uint32_t selected = (part->row << 2) + part->column;
  const uint32_t firstIndex = selected - part->column;
  if (shown == 2) {
    Item* item = ItemAt(&part->items, selected);
    const uint32_t itemCount = item->count;
    if (itemCount != 0) {
      Item* parent = item->parent;
      item->count = itemCount - 1u;
      // The original counts down the word at guest address 12 for an item without a parent; natively nothing.
      if (parent != nullptr) {
        --parent->count;
      }
      if (item->type == kTypeItem) {
        const int32_t kind = item->kind;
        if (!(kind == kKindAccessory && static_cast<uint32_t>(item->label) < static_cast<uint32_t>(kAccessoryColoursLocked))) {
          const int32_t label = item->label;
          ItemSeenMsg msg{};
          obj::objMsgInit(&msg.head, kMsgItemSeen);
          msg.tag = item->tag;
          ui::uiSystemMessageHandler(&msg);
          if (item->kind != kKindAccessory) {
            Item* end = EndItem(&part->positions);
            for (Item* position = FirstItem(&part->positions); position < end; ++position) {
              const int32_t positionKind = position->kind;
              if (positionKind != kind || (kind == kKindHouse && label != position->label)) {
                continue;
              }
              --position->count;
              if (positionKind != kKindAccessory) {
                break;
              }
            }
          }
        }
      }
    }
    if (item->kind == kKindAccessory && !(static_cast<uint32_t>(item->label) < static_cast<uint32_t>(kAccessoryColoursLocked))) {
      entityAvatarPinataSlotMachine_meLoadAsyncAccessory(machine, item->tag);
    }
  }
  ScrollCursor(machine);
  if (refreshIcons == 0) {
    return;
  }
  RefreshIcons(machine, count, firstIndex);
}
DETIP_NATIVE(sub_823662A8, entityAvatarPinataSlotMachine_meSelectionChangedHandler);

// entityAvatarPinataSlotMachine_meGetItemIconAid(machine, item, aid, label): the asset id of an item's icon (or the
// garden label it shows instead, -1 for none), by the item's type: the tables of classes, colours, vehicles and crates,
// the machine's own ids, a fetched animal, or the item's tag image. Without either, the default icon's id. 0 for type 8
// (no icon), else 1.
uint32_t entityAvatarPinataSlotMachine_meGetItemIconAid(avatarInst_s* machine, const Item* item, uint8_t* aid, int8_t* label) {
  Inst* part = SlotMachineOf(machine);
  std::memset(aid, 0, avatar::kAidSize);
  const int32_t type = item->type;
  *label = -1;
  bool checkAid = true;
  // The 8 byte id copied from the machine; when it is the same memory the id is not tested.
  const auto copyFrom = [&](const uint8_t* src) {
    if (aid == src) {
      checkAid = false;
      return;
    }
    std::memcpy(aid, src, avatar::kAidSize);
  };
  const auto fromName = [&](const char* name) { asset::statsCommonGetStatsAidFromTag(name, aid); };
  switch (type) {
    case 0: {
      const int32_t colour = item->label;
      if (item->kind == kKindAccessory && static_cast<uint32_t>(colour) < static_cast<uint32_t>(kAccessoryColoursLocked)) {
        fromName(ui::uiGameShopGetIconTableText(kIconTableColours + (static_cast<uint32_t>(colour) << 7)));
      } else {
        ui::uiGameGetImageFromTag(item->tag, aid);
      }
      break;
    }
    case 1: {
      const int32_t kind = item->kind;
      if (kind == kKindAccessory && item->label == 1) {
        copyFrom(part->aids[0]);
      } else if (kind == kKindCrate) {
        if (item->label == 1) {
          copyFrom(part->aids[0]);
        } else if (item->tag == kTagCrateSlot) {
          copyFrom(part->aidsB[1]);
        } else {
          copyFrom(KindAid(part, kind));
        }
      } else if (kind == kKindHouse) {
        copyFrom(item->label == 1 ? part->aidsB[0] : KindAid(part, kind));
      } else {
        const uint8_t* src = KindAid(part, kind);
        if (!asset::AidIsSet(src)) {
          checkAid = false;
        } else {
          copyFrom(src);
        }
      }
      break;
    }
    case 2:
      copyFrom(part->aids[3]);
      break;
    case 3:
      *label = static_cast<int8_t>(item->label);
      checkAid = false;
      break;
    case 4:
      fromName(ui::uiGameShopGetIconTableText(static_cast<uint32_t>(item->label) * kIconTableVehicleSize + kIconTableVehicles));
      break;
    case 5:
      fromName(ui::uiGameShopGetIconTableText(kIconTableClasses + (static_cast<uint32_t>(item->label) << 7)));
      break;
    case 6:
      fromName(ui::uiGameShopGetIconTableText(static_cast<uint32_t>(item->label) * kIconTableRecordSize + kIconTableRecords));
      break;
    case 7: {
      int32_t animal = 0;
      uint32_t service = 0;
      if (ui::uiGameShopHunterGetFetchedAnimal(&animal, &service) != 0) {
        ui::uiGameGetImageFromTag(animal, aid);
      } else {
        fromName(ui::uiGameShopGetIconTableText(0u));
      }
      break;
    }
    case 8:
      return 0;
    case 9:
      copyFrom(part->aids[1]);
      break;
    case 10:
    case 11:
      copyFrom(part->aids[2]);
      break;
    case 12:
      fromName(support::supportPinataObstacleRemovalGetEntry(static_cast<uint32_t>(item->label)).texture);  // an obstacle removal's reel picture
      break;
    case 13: {
      const uint32_t special = static_cast<uint32_t>(item->label);
      if (special < 1 || special > 3) {
        checkAid = false;
        break;
      }
      char buffer[kAidTextSize];
      libcmt::strncpy_s(buffer, kAidTextSize, kIconNamesSpecial[special - 1], kAidTextSize - 1);
      fromName(buffer);
      break;
    }
    default:
      checkAid = false;
      break;
  }
  if (checkAid && asset::AidIsSet(aid)) {
    return 1;
  }
  if (*label > -1) {
    return 1;
  }
  char buffer[kAidTextSize];
  libcmt::strncpy_s(buffer, kAidTextSize, kIconNameDefault, kAidTextSize - 1);
  fromName(buffer);
  return 1;
}
DETIP_NATIVE(sub_82367D18, entityAvatarPinataSlotMachine_meGetItemIconAid);

}  // namespace detip::native::entity
