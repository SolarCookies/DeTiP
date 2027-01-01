// entity_scenecontrol_pinata_slotmachine, native: the slot machine shop controller. The shops of the garden (the
// general store, the post office, the doctor, the inn, the builder, the pet shop, the tinker, the hunter and
// Langston) are one controller: Lottie the shopkeeper behind a slot machine whose reels page through the shop's items,
// a speech bubble for her lines, the pet shop's accessoriser, the crate menus and the hunter's services.
//
// Lottie's six phrases per speech are found once per shop in the phrase list of her tag
// (entitySceneControlPinataSlotMachine_meCreateSpeechPhraseIndexLookupTable) and kept in the controller's own lookup
// (0x83A58990 on the guest), a native allocation made on first use.

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <initializer_list>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/app/app_scene_types.h"
#include "game/asset/asset.h"
#include "game/budget/budget.h"
#include "game/cam/cam.h"
#include "game/db/db.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_common.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_hunter_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_slotmachine.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_slotmachine_pending.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_support.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/pinataactor/pinataactor_accessory.h"
#include "game/pinataactor/pinataactor_types.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/stats/stats.h"
#include "game/tags/home_sites.h"
#include "game/ui/ui_game/ui_game_shop.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_shop/ui_xui_ingame_shop_accessoriser.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_shop/ui_xui_ingame_shop_messagebox_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_speechbubble.h"

namespace detip::native::entity::scenecontrol {

namespace {

using Inst = entitySceneControlPinataSlotMachineInst_s;
using Params = entitySceneControlPinataSlotMachineParams_s;
using Item = entitySceneControlPinataSlotMachineItem_s;

// The file's own functions that are used before their definitions.
void meSpeechBubbleHide(Inst* inst);
const char16_t* meGetItemName(int32_t tag);
void meUnselectItem(Inst* inst, const Item* item);
void meSelectItem(Inst* inst, const Item* item);
void meUpdateSlotMachineFaciaForSelectedItem(Inst* inst);
float meGetSaleRate(int32_t tag, int32_t other);
void meLeaveSlotMachine(Inst* inst);
void meSpawnSlotMachine(Inst* inst);
int32_t entitySceneControlPinataSlotMachine_meFirstTimeAction(Inst* inst, uint32_t action, void* data);
pinataactor::pinataactorSpeechPhrase_s* entitySceneControlPinataSlotMachine_meGetAssistantSpeech(Inst* inst, uint32_t speech, uint32_t* outFirst, uint32_t* outSecond);
int32_t entitySceneControlPinataSlotMachine_meGetItemPriceFromTag(Inst* inst, int32_t tag, int32_t buying, int32_t withLottery);
void entitySceneControlPinataSlotMachine_meCreateSpeechBubble(Inst* inst);

// What the builder's item of a building site shows and costs: the home it becomes, the store's site the main store.
int32_t HomeOfItem(int32_t site) {
  constexpr int32_t kSiteStore = 1479;
  constexpr int32_t kMainStore = 2221;
  return site == kSiteStore ? kMainStore : tags::HomeOfSite(site);
}

// The item and accessory values the shop tests.
constexpr uint32_t kAccessoryPosCount = 14;  // a position from here on is a colour
constexpr int32_t kNoAccessory = 1;
constexpr int32_t kNoFirstTimeAction = 65;
constexpr uint32_t kTagClassNone = 46;
constexpr uint32_t kTextBufferSize = 2048;   // g_uiTextBuffer's wide characters, and the narrow buffer's bytes

// The wide texts the shop prints with.
constexpr const char16_t* kWideString = u"%s";                // 0x8212D438
constexpr const char16_t* kEmptyText = u"";                   // 0x82119F44
constexpr const char16_t* kMissingSpeechText = u"Missing speech text";                    // 0x82158420
constexpr const char16_t* kMissingShopkeeperText = u"Missing shopkeeper speech text";     // 0x8213293C
constexpr const char16_t* kSilentText = u"This shouldn't be shown";                      // 0x82132900

// The names of the first time speeches (0x82BD4348, 8 names) and the shopkeepers' species (0x82BD4368, 11 names).
constexpr const char* kFirstTimeSpeechNames[] = {"MIN", "PetShop_BuyingAnimal", "PetShop_AccessorisingAnimal", "PetShop_SwappingAccessories", "PetShop_GiftingAccessories", "firstbuyingfromplayer", "Builder_FirstHouseBlockBought", "Shop_Fertiliser"};
constexpr const char* kSpeciesSpeechNames[] = {"NULL", "store", "post", "doctor", "inn", "builder", "petshop", "tinker", "hunter", "langston", "NULL"};

// The shop kinds' names in the "slotmachine" loc text (0x82BD4394).
constexpr const char* kShopTypeNames[] = {"GeneralStore", "PostOffice", "Doctor", "Inn", "Builder", "PetShop", "Tinker", "Hunter", "Langston", "MAX_SHOP", "ArcticSubgarden", "DesertSubgarden"};

// A printf format per speech (0x82BD43D0, 51 formats).
constexpr const char* kSpeechNames[kSlotMachineSpeeches] = {
    "firstgreeting", "morninggreeting%i", "afternoongreeting%i", "eveninggreeting%i", "farewell%i", "sellingtoplayer%i", "soldtoplayer%i", "notsoldtoplayer%i",
    "notavailable%i", "nospace%i", "outofspace", "buyingfromplayer%i", "boughtfromplayer%i", "notboughtfromplayer%i", "delivercrate%i", "deliveredcrate%i",
    "notdeliveredcrate%i", "returncrateconfirm%i", "forwardcrateconfirm%i", "giftcrateconfirm%i", "giftcratesent%i", "cantbuycrate%i", "cantdelivercrate%i", "buygossip%i",
    "gossipempty%i", "cantaffordgossip%i", "doctorcanafford%i", "doctorcantafford%i", "collectinganimal%i", "animalnotcollected%i", "confirmreleaseanimal", "playerhasnomoneyleft%i",
    "selltoplayermaxeditems%i", "selltoplayerconfirm%i", "buyfromplayermaxeditems%i", "buyfromplayerconfirm%i", "selectanimal%i", "buyaccessoryconfirm%i", "sellaccessoryconfirm%i", "swapaccessoryconfirm%i",
    "noaccessories%i", "selltoplayermaxeditems%i", "recentlyfired%i", "cantaffordhelper%i", "cantaffordswap%i", "cantfetch%i", "cantcollect%i", "cantfetchdragon%i",
    "noitems%i", "nomorelamps%i", "freetrap"};

// The accessory colours' names (0x82BA6670) and the accessory positions' loc text names (0x82BA6304).
constexpr const char* kColourNames[] = {"Default", "Red", "Orange", "Yellow", "Brown", "Pink", "Purple", "Green", "LGreen", "Blue", "LBlue", "Violet", "Black", "White"};
constexpr const char* kAccessoryPosNames[] = {"Head", "Eyes", "Ears", "Nose", "Mouth", "Neck", "Arms", "Hands", "Body_Front", "Body_Back", "Legs", "Feet", "FightMedal"};

// The obstacle removals' names (type 12, 0x820D36DC), the surprise crates' names (type 13, 0x820D392C) and their
// prices (0x820D5ED0), by the item's position.
constexpr const char* kTypeNames[] = {"MIN", "KnockDownBrickWall", "TinkerRailings", "DestroyPlants", "MAX"};
constexpr const char* kCrateNames[] = {"None", "SurpriseCrate_Money", "SurpriseCrate_Sweets", "SurpriseCrate_Weeds", "MAX"};
constexpr int32_t kTypePrices[] = {0, 5000, 6100, 8400, 0};

// The speech phrase lookup (0x83A58990), made cleared on first use.
entitySceneControlPinataSlotMachineSpeechPhrases_s* SpeechPhrases() {
  static entitySceneControlPinataSlotMachineSpeechPhrases_s* table = static_cast<entitySceneControlPinataSlotMachineSpeechPhrases_s*>(AllocateCleared(sizeof(entitySceneControlPinataSlotMachineSpeechPhrases_s) * kSlotMachineSpeeches));
  return table;
}

// The shop's speech bubble (a SpeechBubble scene, 70) and message box (a ShopMessageBox scene, 37) as the ui's own
// types, whose fields the original reads inline; the shop keeps both as plain scenes, their first part.
ui::SpeechBubble_s* SpeechBubbleOf(ui::uiXuiScene_s* scene) {
  return reinterpret_cast<ui::SpeechBubble_s*>(scene);
}

ui::uiShopMessageBox_s* MessageBoxOf(ui::uiXuiScene_s* scene) {
  return reinterpret_cast<ui::uiShopMessageBox_s*>(scene);
}

// The accessory shop (a ShopAccessoriser scene, 36) the shop keeps as its own type, and its scene base (null without
// one).
ui::uiShopAccessoriser_s* AccessoriserOf(ui::uiXuiScene_s* scene) {
  return reinterpret_cast<ui::uiShopAccessoriser_s*>(scene);
}

ui::uiXuiScene_s* AccessoryShopScene(const Inst* inst) {
  ui::uiShopAccessoriser_s* const shop = inst->accessoryShop;
  return shop != nullptr ? &shop->scene.scene : nullptr;
}

// The speech bubble's text control (its +472) under the name the control's functions take it by: the speech bubble
// scene declares it XuiClass_SpeechBubble_s, the same object.
ui::uiXuiSpeechBubble_s* SpeechBubbleControl(ui::uiXuiScene_s* scene) {
  return reinterpret_cast<ui::uiXuiSpeechBubble_s*>(SpeechBubbleOf(scene)->control.get());
}

// The object of a scene's handle in the xui system (the guest's inlined XuiObjectFromHandle after its class lookup).
ui::uiXuiScene_s* SceneObject(ui::uiXuiSystem_s* system, uint32_t handle, const char16_t* className) {
  const uint32_t object = ui::uiXuiHandleManagerGetObj(ui::uiXuiSystemGetHandleManager(system), handle);
  return reinterpret_cast<ui::uiXuiScene_s*>(ui::uiXuiObjectFromHandleOfClass(object, className, u"XuiScene"));
}

// The class table.
SceneControlClassTable& ClassTable() {
  static SceneControlClassTable table = MakeClassTable();
  return table;
}

// A pinata actor's own part (guest +0xAA0), as pinataactor_support.h finds it; that header's pending declarations
// clash with the avatar ones this file uses.
pinataactor::pinataactorInst_s* PinataActorOf(avatar::avatarInst_s* actor) {
  return reinterpret_cast<pinataactor::pinataactorInst_s*>(reinterpret_cast<uint8_t*>(actor) + PartOffset<pinataactor::pinataactorInst_s>(actor::ActorInstanceSize()));
}

// An avatar's accessory list (+0x1128, a dsList_s of pinataactorAccessory_s), null when it has none.
ds::dsList_s* AccessoryList(avatar::avatarInst_s* avatar) {
  return PinataActorOf(avatar)->accessoryWorkspace.list;
}

// The first accessory of a list whose tag (or position) is `value`, null when none is (or there is no list).
const pinataactor::pinataactorAccessory_s* FindAccessoryByTag(const ds::dsList_s* list, int32_t tag) {
  if (list == nullptr) {
    return nullptr;
  }
  for (const uint8_t* block = list->base; block < list->top.get(); block += list->blockSize) {
    const auto* accessory = reinterpret_cast<const pinataactor::pinataactorAccessory_s*>(block);
    if (accessory->tag == tag) {
      return accessory;
    }
  }
  return nullptr;
}

const pinataactor::pinataactorAccessory_s* FindAccessoryByPos(const ds::dsList_s* list, int32_t pos) {
  if (list == nullptr) {
    return nullptr;
  }
  for (const uint8_t* block = list->base; block < list->top.get(); block += list->blockSize) {
    const auto* accessory = reinterpret_cast<const pinataactor::pinataactorAccessory_s*>(block);
    if (accessory->accessoryPos == pos) {
      return accessory;
    }
  }
  return nullptr;
}

// The tag of the accessory at a position in an avatar's accessory list, 1 when none is there.
int32_t AccessoryTagAt(const ds::dsList_s* accessories, uint32_t pos) {
  if (accessories == nullptr) {
    return kNoAccessory;
  }
  for (const uint8_t* entry = accessories->base; entry < accessories->top.get(); entry += accessories->blockSize) {
    const auto* accessory = reinterpret_cast<const pinataactor::pinataactorAccessory_s*>(entry);
    if (static_cast<uint32_t>(accessory->accessoryPos) == pos) {
      return accessory->tag;
    }
  }
  return kNoAccessory;
}

// The garden's cursor: the shown cursor of the ui game block of the scene's pinata workspace, null without a scene.
cursor::cursorInst_s* GardenCursor(const app::appScene_s* scene) {
  if (scene == nullptr) {
    return nullptr;
  }
  return scene::scenePinataGetUiGameCursor(app::appSceneGetPinata(scene), 0);
}

// The cursor's tool put away and the cursor back in mode 0, when it holds one.
void PutCursorToolAway(cursor::cursorInst_s* cursor) {
  Ptr<cursor::cursorTool_s>* const slot = cursor::cursorInstGetToolSlot(cursor);
  if (slot->get() != nullptr) {
    cursor::cursorToolKill(slot, 0);
    cursor::cursor_meSetCursorMode(cursor, 0, 0);
  }
}

// The phrase list of a Lottie tag: tags 1830 to 1839 share one, 398 and 399 another. Retail quirk: other tags read
// the list through guest address 0; natively they have none.
asset::assetIdArray_s* PhraseListOf(int32_t tag) {
  if (tag > 1839) {
    return nullptr;
  }
  if (tag >= 1830) {
    return support::supportPinataSpeechphraseListGetShopkeeperList();
  }
  return tag >= 398 && tag <= 399 ? support::supportPinataSpeechphraseListGetHelperList() : nullptr;
}

// The aid of a phrase list's entry.
const char* PhraseAid(const asset::assetIdArray_s* list, int32_t index) {
  return reinterpret_cast<const char*>(list->aidList.base.get()) + static_cast<ptrdiff_t>(list->aidList.blockSize) * index;
}

// A spoken phrase's "shopspeech" text: its loc text's aid and its name in that table.
const char16_t* PhraseText(const pinataactor::pinataactorSpeechPhrase_s* phrase) {
  return ui::uiLocTextGetText(phrase->data->text.c_str(), "shopspeech", phrase->data->shopTextName.c_str());
}

// The inlined appSceneGetThreadId: the type of the app scene unit holding the scene, 29 when none does.
constexpr uint32_t kSceneUnits = 5;
constexpr uint32_t kNoThread = 29;

uint32_t AppSceneThreadId(const app::appScene_s* scene) {
  if (scene == nullptr) {
    return kNoThread;
  }
  for (uint32_t unit = 0; unit < kSceneUnits; ++unit) {
    if (app::appSceneWorkspaceGetUnitScene(unit) == scene) {
      return static_cast<uint32_t>(app::appSceneWorkspaceGetUnitType(unit));
    }
  }
  return kNoThread;
}

// The thread of the topmost garden scene.
uint32_t TopGardenThreadId() {
  return AppSceneThreadId(garden::gardenMainGetTopMostGardenScene());
}

// The inlined playerCreditsGetBalance: unlimited for the tutorial's player in just for fun mode, else its credits.
constexpr uint32_t kUnlimitedCredits = 999999999;

uint32_t PlayerBalance(const player::playerInst_s* player) {
  if (player::playerInstGetJustForFunFlag() != 0 && player::playerInstGetTutorialPlayer() == player) {
    return kUnlimitedCredits;
  }
  return player::playerInstGetCredits(player);
}

}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// The class and the small steps
// ---------------------------------------------------------------------------------------------------------------------

namespace {

// meGetSize(sizeInfo): the instance and parameter sizes (2128 and 576 bytes on the guest).
void meGetSize(obj::objSizeInfo_s* sizeInfo) {
  SetClassSizes<Inst, Params>(sizeInfo);
}
DETIP_NATIVE(sub_824007D0, meGetSize);

// meInstTick(inst): the slot machine's own tick.
void meInstTick(Inst* inst) {
  entitySceneControlPinataSlotMachine_meTickPad(inst);
}
DETIP_NATIVE(sub_82401058, meInstTick);

// meInstPreTilingDraw(inst): the scene's pre tiling draw.
void meInstPreTilingDraw(Inst* inst) {
  scene::scenePinataLightingDirectionalShadowingPreTilingPass(inst->base.scene);
}
DETIP_NATIVE(sub_82401060, meInstPreTilingDraw);

}  // namespace

// meSetDoneCallback(scene, mode): the shop's scene draws in mode 1.
void meSetDoneCallback([[maybe_unused]] app::appScene_s* scene, uint32_t* mode) {
  *mode = 1;
}
DETIP_NATIVE(sub_82401068, meSetDoneCallback);

namespace {

// meGiveFocusToSlotMachine(inst): the ui told (message 301) to give the focus to the slot machine.
void meGiveFocusToSlotMachine(Inst* inst) {
  constexpr uint32_t kMsgUiFocus = 301;
  ui::uiMsgGiveFocus_s msg{};
  obj::objMsgInit(&msg.header, kMsgUiFocus);
  avatar::avatarInst_s* const machine = inst->machine;
  msg.previous = nullptr;
  msg.kind = 3;
  msg.unknown_10 = 0;
  msg.unknown_14 = 29;
  msg.unknown_18 = 0;
  msg.object = machine;
  ui::uiSystemMessageHandler(&msg);
}
DETIP_NATIVE(sub_82402740, meGiveFocusToSlotMachine);

// meSlotMachineCallBack(machine, action, data, owner): a slot machine action, unless it is the first time one (which
// explains it instead, 0).
int32_t meSlotMachineCallBack([[maybe_unused]] avatar::avatarInst_s* machine, uint32_t action, void* data, void* owner) {
  Inst* const inst = static_cast<Inst*>(owner);
  if (entitySceneControlPinataSlotMachine_meFirstTimeAction(inst, action, data) != 0) {
    return 0;
  }
  return entitySceneControlPinataSlotMachine_meProcessAction(inst, action, static_cast<Item*>(data), 0);
}
DETIP_NATIVE(sub_824027A8, meSlotMachineCallBack);

// meGetSwapPrice(inst, item): what swapping the accessory shop's own item for the item costs: the item's buying price
// less the shop item's selling price.
int32_t meGetSwapPrice(Inst* inst, const Item* item) {
  const int32_t price = entitySceneControlPinataSlotMachine_meGetItemPriceFromTag(inst, item->tag, 1, 0);
  const int32_t refund = entitySceneControlPinataSlotMachine_meGetItemPriceFromTag(inst, inst->accessoryShop->soldTag, 0, 0);
  return static_cast<int32_t>(static_cast<uint32_t>(price) - static_cast<uint32_t>(refund));
}
DETIP_NATIVE(sub_82405C78, meGetSwapPrice);

}  // namespace

// entitySceneControlPinataSlotMachine_meSpeechBubbleSetAssistantSpeech(inst, speech): the assistant's phrase for a
// speech and its two words shown in the speech bubble.
void entitySceneControlPinataSlotMachine_meSpeechBubbleSetAssistantSpeech(Inst* inst, uint32_t speech) {
  uint32_t first = 0;
  uint32_t second = 0;
  pinataactor::pinataactorSpeechPhrase_s* const phrase = entitySceneControlPinataSlotMachine_meGetAssistantSpeech(inst, speech, &first, &second);
  entitySceneControlPinataSlotMachine_meSpeechBubbleSetSpeechPhrase(inst, phrase, first, second);
}
DETIP_NATIVE(sub_824060E0, entitySceneControlPinataSlotMachine_meSpeechBubbleSetAssistantSpeech);

namespace {

// meReturnToTheGarden(inst, how): the garden's shopping ends and the shop bell rings.
void meReturnToTheGarden(Inst* inst, uint32_t how) {
  garden::gardenShopExitShopping(SceneGarden(inst->gardenScene), nullptr, how, 0);
  app::appScene_s* const scene = inst->base.scene;
  const uint32_t cue = audio::audioCueIdGetToken("XACT_CUE_MISC_SHOPBELL");
  scene::sceneSfxOneShotHash(scene, &cue, nullptr, nullptr, 1.0f);
}
DETIP_NATIVE(sub_824064B8, meReturnToTheGarden);

// meFinishBuyingAccessory(inst, price): the player pays, one accessory more bought, the accessory shop takes the
// purchase and the dressed avatar's accessories are listed again.
void meFinishBuyingAccessory(Inst* inst, int32_t price) {
  player::playerCreditsDebit(inst->player, price);
  ++inst->accessoriesBought;
  ui::uiShopAccessoriser_s* const shop = inst->accessoryShop;
  if (shop != nullptr) {
    ui::ShopAccessoriser__BuyAccessory(shop, 0);
  }
  entity::entityAvatarPinataSlotMachineListAccessories(inst->machine, inst->dressed->_pinata.tag);
}
DETIP_NATIVE(sub_82406C70, meFinishBuyingAccessory);

// meGetLocString(id): a slot machine text ("slotmachine" of the slotmachineLoctext asset).
const char16_t* meGetLocString(const char* id) {
  char aid[kSlotMachineTextSize];
  game::gameAssetRefGetAidString("slotmachineLoctext", aid);
  return ui::uiLocTextGetText(aid, "slotmachine", id);
}
DETIP_NATIVE(sub_82407158, meGetLocString);

// meBailIfAvatarRemovedOrSmashed(inst, avatar): an avatar that leaves is forgotten; when it was the one being dressed,
// the bubble's ability 84 is switched off in mode 3, else the machine's selection is cleared and it navigates back.
// The machine may have been forgotten just before: the original then writes at guest address 0x1760, which natively
// is skipped.
void meBailIfAvatarRemovedOrSmashed(Inst* inst, const avatar::avatarInst_s* avatar) {
  if (avatar == inst->machine.get()) {
    inst->machine = nullptr;
  }
  if (avatar == inst->lottie.get()) {
    inst->lottie = nullptr;
  }
  if (avatar != inst->dressed.get()) {
    return;
  }
  const int32_t mode = inst->mode;
  inst->dressed = nullptr;
  if (mode == 3) {
    ui::uiXuiScene_s* const bubble = inst->bubble;
    if (bubble != nullptr) {
      ui::XuiClass_Scene_Pinata__ModifyAbility(reinterpret_cast<ui::uiXuiScenePinata_s*>(bubble), 84, 0);  // the bubble is a pinata scene
    }
    return;
  }
  avatar::avatarInst_s* const machine = inst->machine;
  if (machine != nullptr) {
    *entity::entityAvatarPinataSlotMachineGetConfirming(machine) = 0;
  }
  entity::entityAvatarPinataSlotMachineNavigateBack(machine);
}
DETIP_NATIVE(sub_824073A0, meBailIfAvatarRemovedOrSmashed);

}  // namespace

// entitySceneControlPinataSlotMachine_meSpeechbubbleSetFirstTimeSpeech(inst, speech): the first time phrase of a
// speech for Lottie's species ("aid_misc_pinata_speechphrase_<species>_<speech>", the speech's name after its first
// underscore, at most 31 characters) shown in the speech bubble; speeches 5 to 7 wait for the player.
void entitySceneControlPinataSlotMachine_meSpeechbubbleSetFirstTimeSpeech(Inst* inst, uint32_t speech) {
  char name[32];
  char aid[kSlotMachineTextSize];
  const char* const fullName = kFirstTimeSpeechNames[speech];
  const char* const underscore = std::strchr(fullName, '_');
  const char* const shortName = underscore != nullptr ? underscore + 1 : kFirstTimeSpeechNames[speech];
  CopyName(name, shortName);
  avatar::avatarInst_s* const lottie = inst->lottie;
  const uint32_t tagClass = lottie->_pinata.tagClass;
  const int32_t firstTag = tagClass != kTagClassNone ? support::supportPinataTagClassFirstTag(static_cast<int32_t>(tagClass)) : 1;
  asset::assetIdPrintf(aid, "aid_misc_pinata_speechphrase_%hs_%hs", kSpeciesSpeechNames[static_cast<uint32_t>(lottie->_pinata.tag - firstTag)], name);
  pinataactor::pinataactorSpeechPhrase_s* const phrase = pinataactor::pinataactorSpeechPhraseInit(aid);
  const int32_t index = static_cast<int32_t>(speech);
  entitySceneControlPinataSlotMachine_meSpeechBubbleSetSpeechPhrase(inst, phrase, 1, (index >= 5 && index <= 7) ? 1 : 0);
}
DETIP_NATIVE(sub_824041A8, entitySceneControlPinataSlotMachine_meSpeechbubbleSetFirstTimeSpeech);

namespace {

// meSetAccessoryFaciaNames(inst): the slot machine's two name lines for the selected item: an accessory's name and its
// colour ("AccessoryColour_<colour>" of the loc text), else the item's class name and its own name.
void meSetAccessoryFaciaNames(Inst* inst) {
  char16_t* const buffer = ui::uiGetTextBuffer();
  const Item* const item = inst->item;
  const int32_t tag = item->tag;
  const bool accessory = item->pos < kAccessoryPosCount;
  const char16_t* text = accessory ? meGetItemName(tag) : support::supportPinataTagClassifyGetLocName(support::supportPinataTagClassify(tag));
  gl::glStringUnicodePrintf(buffer, kTextBufferSize, kWideString, text);
  ui::XuiTextElementSetText(entity::entityAvatarPinataSlotMachineGetTopLineText(inst->machine), buffer);
  if (accessory) {
    char* const narrow = ui::uiGetNarrowTextBuffer();
    libcmt::sprintf_s(narrow, kTextBufferSize, "AccessoryColour_%s", kColourNames[inst->item->pos]);
    text = meGetLocString(narrow);
  } else {
    text = meGetItemName(tag);
  }
  gl::glStringUnicodePrintf(buffer, kTextBufferSize, kWideString, text);
  ui::XuiTextElementSetText(entity::entityAvatarPinataSlotMachineGetBottomLineText(inst->machine), buffer);
}
DETIP_NATIVE(sub_82404C70, meSetAccessoryFaciaNames);

// meSpawnLottie(inst): Lottie created at her place in the scene, with the shop's prop playing her animations beside
// her (her animation mode 2 while she greets). When she has no greeting she calls instead (a species 384 Lottie), or
// her mode goes back; when she has one the prop greets too.
void meSpawnLottie(Inst* inst) {
  ml::mlRot_s rotation{0.0f, inst->lottieTurn, 0.0f};
  const float scale = inst->lottieScale;
  avatar::avatarInst_s* const lottie = spawn::spawn_supportPinataCreateGeneralEx(inst->base.scene, &inst->lottiePos, &rotation, inst->lottieTag, 0u, 3, scale, 0.0f);
  inst->lottie = lottie;
  if (lottie == nullptr) {
    return;
  }
  avatar::avatarInst_s* const prop = inst->prop;
  int32_t* const mode = entity::entityAvatarPinataShopKeeperGetMode(lottie);
  const int32_t previous = *mode;
  *mode = 2;
  *entity::entityAvatarPinataShopKeeperGetPartner(lottie) = prop;
  if (avatar::avatarAnimTableSetAnimSafe(lottie, "greeting", nullptr) != 0) {
    avatar::avatarInst_s* const mirror = *entity::entityAvatarPinataShopKeeperGetPartner(lottie);
    if (mirror != nullptr) {
      avatar::avatarAnimTableSetAnimSafe(mirror, "greeting", nullptr);
    }
    return;
  }
  if (lottie->_pinata.tag == 384 && avatar::avatarAnimTableSetAnimSafe(lottie, "call", nullptr) != 0) {
    return;
  }
  *mode = previous;
}
DETIP_NATIVE(sub_82404D70, meSpawnLottie);

// meNextSpeechPhraseIndex(speech): the next of a speech's 6 phrases: a random one, moved on by one (6 wraps to 0) when
// it is the last one or in the same third.
int32_t meNextSpeechPhraseIndex(uint32_t speech) {
  constexpr float kPhraseCount = 6.0f;  // 0x821319B0
  entitySceneControlPinataSlotMachineSpeechPhrases_s& entry = SpeechPhrases()[speech];
  const float unit = actor::RandomUnit();
  const uint32_t last = static_cast<uint32_t>(entry.last);
  uint32_t pick = static_cast<uint32_t>(static_cast<int32_t>(unit * kPhraseCount));
  if (pick == last || pick % 3 == last % 3) {
    ++pick;
    if (pick == 6) {
      pick = 0;
    }
  }
  entry.last = static_cast<int32_t>(pick);
  return entry.phrases[pick];
}
DETIP_NATIVE(sub_824050C0, meNextSpeechPhraseIndex);

}  // namespace

// entitySceneControlPinataSlotMachine_meSpeechBubbleSetHelperText(inst, item): the item becomes the selected one (the
// last one unselected first) and the machine's facia shows it; in mode 17 the assistant explains a type 8 item
// (speech 48), and the bubble hides without an item.
void entitySceneControlPinataSlotMachine_meSpeechBubbleSetHelperText(Inst* inst, Item* item) {
  constexpr int32_t kModeBrowse = 17;
  Item* const previous = inst->item;
  if (previous != nullptr) {
    meUnselectItem(inst, previous);
  }
  inst->item = item;
  if (item != nullptr) {
    meSelectItem(inst, item);
  }
  meUpdateSlotMachineFaciaForSelectedItem(inst);
  if (inst->mode != kModeBrowse) {
    return;
  }
  const Item* const selected = inst->item;
  if (selected == nullptr) {
    meSpeechBubbleHide(inst);
  } else if (selected->type == 8) {
    entitySceneControlPinataSlotMachine_meSpeechBubbleSetAssistantSpeech(inst, 48);
  }
}
DETIP_NATIVE(sub_824051C8, entitySceneControlPinataSlotMachine_meSpeechBubbleSetHelperText);

// entitySceneControlPinataSlotMachine_meGetItemPrice(inst, item): what an item costs: 0 for none or a tag 32 item; the
// hunter's fee times the sale rate while the hunter is out; a type 13 item's price from its table; else the price of
// its tag (a kind 19 item's tag less 951, tag 1479 as 2221).
int32_t entitySceneControlPinataSlotMachine_meGetItemPrice(Inst* inst, const Item* item) {
  if (item == nullptr) {
    return 0;
  }
  const int32_t tag = item->tag;
  if (tag == 32) {
    return 0;
  }
  if (inst->hunterOut != 0) {
    const int32_t cost = ui::uiGameShopHunterGetCost(inst->hunterService, item->tag);
    const float fee = static_cast<float>(cost);
    const float rate = meGetSaleRate(item->tag, inst->lottieTag);
    return static_cast<int32_t>(rate * fee);
  }
  if (item->type == 13) {
    return kTypePrices[item->pos];
  }
  int32_t priceTag = tag;
  if (item->kind == 19) {
    priceTag = HomeOfItem(tag);
  }
  return entitySceneControlPinataSlotMachine_meGetItemPriceFromTag(inst, priceTag, 1, inst->sale);
}
DETIP_NATIVE(sub_82405268, entitySceneControlPinataSlotMachine_meGetItemPrice);

namespace {

// meGetSaleRate(tag, other): the price factor of a tag: the offer's rate when a special offer is on for every tag
// (offer tag 1), for this tag, or for the other tag; times the class rate when the tag is of the class on offer.
float meGetSaleRate(int32_t tag, int32_t other) {
  float rate = 1.0f;
  const int32_t offer = *ui::uiGameShopGetOfferTag();
  if (offer == 1 || tag == offer || (other == offer && other != 1)) {
    rate = *ui::uiGameShopGetOfferRate();
  }
  const int32_t offerClass = *ui::uiGameShopGetOfferClass();
  if (offerClass != static_cast<int32_t>(kTagClassNone) && support::supportPinataTagClassify(tag) == offerClass) {
    rate *= *ui::uiGameShopGetOfferClassRate();
  }
  return rate;
}
DETIP_NATIVE(sub_824071A8, meGetSaleRate);

}  // namespace

// entitySceneControlPinataSlotMachine_meSpeechBubbleCanFinishCallBack(inst): whether the speech bubble may close: not
// while its phrase (else the one before) still speaks (the bubble is then asked to finish), nor while the machine has
// a selection with no first time action held back.
int32_t entitySceneControlPinataSlotMachine_meSpeechBubbleCanFinishCallBack(Inst* inst) {
  ui::SpeechBubble_s* const bubble = SpeechBubbleOf(inst->bubble);
  pinataactor::pinataactorSpeechPhrase_s* phrase = bubble->oldPhrase;
  if (phrase == nullptr) {
    phrase = bubble->phrase;
  }
  if (phrase != nullptr && pinataactor::pinataactorSpeechPhraseIsAudioActive(phrase) != 0) {
    bubble->speechDone = 1;
    return 0;
  }
  if (*entity::entityAvatarPinataSlotMachineGetConfirming(inst->machine) != 0 && inst->pendingAction == kNoFirstTimeAction) {
    return 0;
  }
  return 1;
}
DETIP_NATIVE(sub_82405A78, entitySceneControlPinataSlotMachine_meSpeechBubbleCanFinishCallBack);

// entitySceneControlPinataSlotMachine_meIsWearingAccessory(inst, item): whether the avatar being dressed wears the
// item: an accessory of the item's colour, or for a position from 14 on the accessory at all.
int32_t entitySceneControlPinataSlotMachine_meIsWearingAccessory(Inst* inst, const Item* item) {
  avatar::avatarInst_s* const avatar = inst->dressed;
  if (avatar == nullptr) {
    return 0;
  }
  const uint32_t pos = item->pos;
  if (pos >= kAccessoryPosCount) {
    return pinataactor::pinataactorAccessoryHasAccessory(avatar, item->tag);
  }
  const pinataactor::pinataactorAccessory_s* const accessory = FindAccessoryByTag(AccessoryList(avatar), item->tag);
  if (accessory == nullptr) {
    return 0;
  }
  return static_cast<uint32_t>(accessory->colour) == pos ? 1 : 0;
}
DETIP_NATIVE(sub_82405B10, entitySceneControlPinataSlotMachine_meIsWearingAccessory);

// entitySceneControlPinataSlotMachine_meIsAccessoryPosOccupied(inst, item): whether the avatar being dressed wears
// something where the item would go: for a type 5 item an accessory at its position other than tag 1, else another
// accessory in the item's place.
int32_t entitySceneControlPinataSlotMachine_meIsAccessoryPosOccupied(Inst* inst, const Item* item) {
  avatar::avatarInst_s* const avatar = inst->dressed;
  if (avatar == nullptr) {
    return 0;
  }
  if (item->type != 5) {
    return pinataactor::pinataactorAccessoryGetAccessoryInSamePos(avatar, item->tag, 0) != 1 ? 1 : 0;
  }
  const pinataactor::pinataactorAccessory_s* const accessory = FindAccessoryByPos(AccessoryList(avatar), static_cast<int32_t>(item->pos));
  const int32_t tag = accessory != nullptr ? accessory->tag : 1;
  return tag != 1 ? 1 : 0;
}
DETIP_NATIVE(sub_82405B90, entitySceneControlPinataSlotMachine_meIsAccessoryPosOccupied);

namespace {

// A scene of the slot machine closing (state 3 to 5) is closed through its virtual +116.
void CloseIfOpen(ui::uiXuiScene_s* scene) {
  const int32_t state = ui::uiXuiSceneGetState(scene);
  if (state >= 3 && state <= 5) {
    ui::uiXuiSceneCloseVirtual(scene);
  }
}

// A scene of the slot machine still showing (state below 3, unsigned) is hidden through its virtual +120.
void HideIfShowing(ui::uiXuiScene_s* scene) {
  if (static_cast<uint32_t>(ui::uiXuiSceneGetState(scene)) < 3) {
    ui::uiXuiSceneHideVirtual(scene);
  }
}

// meSpeechBubbleHide(inst): the speech bubble goes away: when it is only stopped and still up, its speech stops and
// its timer ends; else a bubble still up hides, and the accessory shop and the message box close when closing.
void meSpeechBubbleHide(Inst* inst) {
  ui::uiXuiScene_s* const bubble = inst->bubble;
  if (inst->bubbleStopped != 0) {
    if (static_cast<uint32_t>(ui::uiXuiSceneGetState(bubble)) < 3) {
      ui::XuiClass_SpeechBubble_s* const control = SpeechBubbleOf(bubble)->control;
      *ui::XuiClass_SpeechBubbleGetState(control) = 3;
      *ui::XuiClass_SpeechBubbleGetScrollPos(control) = 0.0f;
      ui::SpeechBubble___MeStopActiveSpeech(SpeechBubbleOf(bubble));
    }
    return;
  }
  if (bubble != nullptr && static_cast<uint32_t>(ui::uiXuiSceneGetState(bubble)) < 3) {
    ui::uiXuiSceneHideVirtual(bubble);
  }
  for (ui::uiXuiScene_s* const scene : {AccessoryShopScene(inst), inst->messageBox.get()}) {
    if (scene != nullptr) {
      CloseIfOpen(scene);
    }
  }
}
DETIP_NATIVE(sub_82406130, meSpeechBubbleHide);

// meGetItemName(tag): an object's name; tag 1492 is named so only once the current player has its stat 42, else it is
// the slot machine's "Mystery_House" text printed into the ui text buffer (as its own format).
const char16_t* meGetItemName(int32_t tag) {
  constexpr int32_t kTagMystery = 1492;
  if (tag != kTagMystery) {
    return pinataobj::pinataobjGetLocName(tag);
  }
  if (support::supportPinataMsg_Send_QueryAutoPlayerStat(1, 42, player::playerInstGetCurrentPlayer()) != 0) {
    return pinataobj::pinataobjGetLocName(kTagMystery);
  }
  const char16_t* const text = meGetLocString("Mystery_House");
  char16_t* const buffer = ui::uiGetTextBuffer();
  gl::glStringUnicodePrintf(buffer, kTextBufferSize, text);
  return buffer;
}
DETIP_NATIVE(sub_82406228, meGetItemName);

// meLeaveSlotMachine(inst): the garden's cursor is let go once (kept in the garden, its tool put away), the shop border
// goes to sub state 3 with the ambient tune's event 7, and the garden's cursor is counted as returned unless it
// already was.
void meLeaveSlotMachine(Inst* inst) {
  if (inst->cursorReleased == 0) {
    cursor::cursorInst_s* const cursor = GardenCursor(inst->gardenScene);
    cursor::cursorInstClampToGarden(cursor, 1);
    PutCursorToolAway(cursor);
    inst->cursorReleased = 1;
  }
  garden::gardenMain_s* const garden = SceneGarden(inst->gardenScene);
  garden::gardenShopBorder_s* const border = garden::gardenShopGetShopBorder(garden);
  if (border != nullptr) {
    ui::ShopBorder___MeSetSubstate(reinterpret_cast<ui::uiShopBorder_s*>(border), 3);  // the garden's shop border is a ShopBorder
    entity::scenecontrol::entitySceneControlPinataAmbientTuneSetEvent(7);
  }
  cursor::cursorInst_s* const cursor = GardenCursor(garden::gardenMainGetScene(garden));
  uint32_t* const returned = cursor::cursorInstGetShopReturned(cursor);
  if (*returned == 0) {
    uint32_t* const count = cursor::cursorInstGetShopReturnCount(cursor);
    const uint32_t returns = *count;
    *returned = 1;
    *count = returns + 1;
  }
}
DETIP_NATIVE(sub_82406530, meLeaveSlotMachine);

}  // namespace

// entityScenecontrolPinataSlotmachineNotifyAnimalCollected(inst, collected): the hunter is back: the cursor's tool is
// put away; a collected animal is paid for (the hunter's fee), the hunter forgets it and the machine goes to mode 29,
// else to mode 30.
void entityScenecontrolPinataSlotmachineNotifyAnimalCollected(Inst* inst, int32_t collected) {
  PutCursorToolAway(GardenCursor(inst->gardenScene));
  if (collected == 0) {
    entitySceneControlPinataSlotMachine_meSetMode(inst, 30);
    return;
  }
  int32_t animal = 0;
  uint32_t hunter = 0;
  ui::uiGameShopHunterGetFetchedAnimal(&animal, &hunter);
  const int32_t cost = ui::uiGameShopHunterGetCost(hunter, animal);
  player::playerCreditsDebit(inst->player, cost);
  ui::uiGameShopHunterClearFetchedAnimal();
  entitySceneControlPinataSlotMachine_meSetMode(inst, 29);
}
DETIP_NATIVE(sub_82406910, entityScenecontrolPinataSlotmachineNotifyAnimalCollected);

// meGetDisplayBoxSpeechForShortcutted(inst, speech, which): with an instance, its assistant's phrase for the speech;
// without one the next phrase of the speech from the shopkeepers' phrase list for which 0 and 2. Retail quirk: any
// other `which` reads its list through guest address 0; natively it has none.
pinataactor::pinataactorSpeechPhrase_s* meGetDisplayBoxSpeechForShortcutted(Inst* inst, uint32_t speech, int32_t which) {
  if (inst != nullptr) {
    return entitySceneControlPinataSlotMachine_meGetAssistantSpeech(inst, speech, nullptr, nullptr);
  }
  const bool known = which == 0 || which == 2;
  const int32_t index = meNextSpeechPhraseIndex(speech);
  const asset::assetIdArray_s* const list = known ? support::supportPinataSpeechphraseListGetShopkeeperList() : nullptr;
  return pinataactor::pinataactorSpeechPhraseInit(PhraseAid(list, index));
}
DETIP_NATIVE(sub_824069D0, meGetDisplayBoxSpeechForShortcutted);

namespace {

// meUnselectItem(inst, item): the accessory tried on comes off the shop's avatar as its item is unselected: for an
// accessory page (type 0) the item's own one (kind 4), for type 11 whatever was tried on.
void meUnselectItem(Inst* inst, const Item* item) {
  const int32_t type = inst->item->type;
  int32_t tag = 0;
  if (type == 0) {
    if (item->kind != 4) {
      return;
    }
    tag = item->tag;
    if (inst->triedOn != tag) {
      return;
    }
  } else if (type == 11) {
    if (inst->accessoryShop == nullptr) {
      return;
    }
    tag = inst->triedOn;
    if (tag == kNoAccessory) {
      return;
    }
  } else {
    return;
  }
  support::supportPinataMsg_Send_RemoveAccessory(ui::uiAccessoryAvatarViewerGetAvatar(inst->accessoryShop->viewer), tag);
  inst->triedOn = kNoAccessory;
  inst->triedOnPos = kAccessoryPosCount;
}
DETIP_NATIVE(sub_82406CD8, meUnselectItem);

// meSelectItem(inst, item): what selecting an item shows. For a type 11 selection the accessoriser's avatar tries on
// the shop's own accessory; for a type 0 selection, an accessory (kind 4) the machine has loaded is tried on at its
// position (0 for a colour), and a crate (kind 10) shows its text in the message box, which hides for a blank text.
void meSelectItem(Inst* inst, const Item* item) {
  const Item* const selected = inst->item;
  const int32_t type = selected->type;
  if (type != 0) {
    if (type != 11) {
      return;
    }
    ui::uiShopAccessoriser_s* const shop = inst->accessoryShop;
    if (shop == nullptr) {
      return;
    }
    inst->triedOnPos = static_cast<uint32_t>(shop->soldPos);
    const int32_t tag = shop->soldTag;
    const uint32_t pos = inst->triedOnPos;
    inst->triedOn = tag;
    ui::AccessoryAvatarViewer__AddAccessory(inst->accessoryShop->viewer, tag, pos);
    return;
  }
  const int32_t kind = item->kind;
  if (kind == 4) {
    if (inst->accessoryShop == nullptr) {
      return;
    }
    uint32_t pos = item->pos;
    if (pos >= kAccessoryPosCount) {
      pos = 0;
    }
    inst->triedOnPos = pos;
    if (entity::entityAvatarPinataSlotMachineHasLoadedAccessory(inst->machine, reinterpret_cast<const entity::entityAvatarPinataSlotMachineItem_s*>(item)) != 0) {
      ui::AccessoryAvatarViewer__AddAccessory(inst->accessoryShop->viewer, item->tag, inst->triedOnPos);
      inst->triedOn = item->tag;
    }
    return;
  }
  if (kind != 10) {
    return;
  }
  ui::uiXuiScene_s* const box = inst->messageBox;
  if (box == nullptr) {
    return;
  }
  const char16_t* const text = support::supportPinataCrateGetText(support::supportPinataCrateTableGetCrate(static_cast<int32_t>(selected->pos)));
  if (gl::glStringUnicodeIsAllWhitespace(text) != 0) {
    MessageBoxOf(box)->wanted = 0;
    HideIfShowing(box);
    return;
  }
  ui::XuiClass_SpeechBubble__SetSpeechText(MessageBoxOf(box)->bubble, text);
  MessageBoxOf(box)->wanted = 1;
  CloseIfOpen(box);
  ui::uiXuiScene_s* const speech = inst->bubble;
  if (speech != nullptr) {
    HideIfShowing(speech);
  }
}
DETIP_NATIVE(sub_82406DA0, meSelectItem);

// meCrateSendMenuFinishedCallback(inst, xuid, name): the friend chosen to send the crate to (none: the menu is gone,
// -1, and 1 is returned): its xuid and name are kept and the machine asks to confirm (questions 28 to 30). Returns 0.
// The friends menu calls it as it calls the gift's, so it takes the gift's arguments too.
int32_t meCrateSendMenuFinishedCallback(void* owner, uint64_t xuid, const char16_t* name, [[maybe_unused]] const char16_t* message, [[maybe_unused]] uint32_t value) {
  Inst* const inst = static_cast<Inst*>(owner);
  if (xuid == 0) {
    inst->crateMenu = 0xFFFFFFFFu;
    return 1;
  }
  inst->crateXuid = xuid;
  libcmt::wcsncpy_s(inst->crateName, kSlotMachineCrateNameSize, name, kSlotMachineCrateNameSize - 1);
  entity::entityAvatarPinataSlotMachine_meAskUserToConfirm(inst->machine, 28, 29, 30);
  return 0;
}
DETIP_NATIVE(sub_82406F50, meCrateSendMenuFinishedCallback);

// meCrateGiftMenuFinishedCallback(inst, xuid, name, message, value): as the send menu's, for a gift: the message and
// the gift's value are kept too and the questions are 32 to 34.
int32_t meCrateGiftMenuFinishedCallback(void* owner, uint64_t xuid, const char16_t* name, const char16_t* message, uint32_t value) {
  Inst* const inst = static_cast<Inst*>(owner);
  if (xuid == 0) {
    inst->crateMenu = 0xFFFFFFFFu;
    return 1;
  }
  inst->crateXuid = xuid;
  inst->crateValue = value;
  libcmt::wcsncpy_s(inst->crateName, kSlotMachineCrateNameSize, name, kSlotMachineCrateNameSize - 1);
  libcmt::wcsncpy_s(inst->crateMessage, kSlotMachineCrateMessageSize, message, kSlotMachineCrateMessageSize - 1);
  entity::entityAvatarPinataSlotMachine_meAskUserToConfirm(inst->machine, 32, 33, 34);
  return 0;
}
DETIP_NATIVE(sub_82406FD0, meCrateGiftMenuFinishedCallback);

}  // namespace

// entitySceneControlPinataSlotMachine_meShowCrateSendMenu(inst, gift): the friends menu (scene 78) opens to send the
// selected crate or a gift: its callback when a friend is chosen, the instance, gift, and whether the crate holds
// something flagged 4 or 32. The chosen friend is cleared first; the menu's handle is kept.
void entitySceneControlPinataSlotMachine_meShowCrateSendMenu(Inst* inst, int32_t gift) {
  constexpr uint32_t kSceneFriends = 78;
  ui::uiFriendsMenuData_s data{};
  data.gift = static_cast<uint32_t>(gift);
  data.owner = inst;
  data.unknown_00 = 0;
  data.hasContents = 0;
  inst->crateXuid = 0;
  inst->crateMessage[0] = 0;
  ui::uiFriendsMenuFinishedFunc callback = meCrateGiftMenuFinishedCallback;
  if (gift == 0) {
    const Item* const item = reinterpret_cast<const Item*>(entity::entityAvatarPinataSlotMachineGetSelectedItem(inst->machine));
    const support::supportPinataCrate_s* const crate = support::supportPinataCrateTableGetCrate(static_cast<int32_t>(item->pos));
    if (support::supportPinataCrateGetContents(crate) != 0) {
      const uint32_t flags = support::supportPinataCrateGetFlags(crate);
      if ((flags & 4) != 0 || (flags & 32) != 0) {
        data.hasContents = 1;
      }
    }
    callback = meCrateSendMenuFinishedCallback;
  }
  data.finished = callback;
  inst->crateMenu = ui::uiXuiSystemOpenScene(ui::uiSystemInstGetXuiSystem(), kSceneFriends, &data, ui::uiSystemInstGetUserIndex(), inst, 0, 0xFFFFFFFFu, 0, 0, 0, 0);
}
DETIP_NATIVE(sub_82407060, entitySceneControlPinataSlotMachine_meShowCrateSendMenu);

// entitySceneControlPinataSlotMachine_meCallOutHelper(inst): the garden cursor opens its call out tool for the shop:
// shop 2 calls the hunter (tag 1832, its image, tool level 6), shop 6 the selected crate (tool level 7, sized 32, 64 or
// 128 by crate type); any other shop opens level 60 bare. Retail quirk: a crate type from 3 on leaves the image size
// as the original's frame had it; natively it is 0.
void entitySceneControlPinataSlotMachine_meCallOutHelper(Inst* inst) {
  constexpr int32_t kTagHunter = 1832;
  constexpr int32_t kTagCrate = 1837;
  uint8_t image[obj::kAidSize] = {};
  uint32_t look[3];
  cursor::cursorToolParams_s params{};
  look[1] = 0;
  look[0] = 2048;
  look[2] = 0;
  uint32_t level = 60;
  cursor::cursorInst_s* const cursor = GardenCursor(inst->gardenScene);
  player::playerInst_s* const player = inst->player;
  params.price = -1;
  params.owner = inst;
  params.count = 50;
  params.player = player;
  const int32_t shop = inst->shop;
  if (shop == 2) {
    params.kind = 14;
    look[0] = 0x404800;
    ui::uiGameGetImageFromTag(kTagHunter, image);
    params.extra = 0;
    params.image = image;
    params.imageSize = 16;
    params.look = look;
    level = 6;
    params.tag = kTagHunter;
  } else if (shop == 6) {
    look[0] = 0x8800;
    const uint32_t crate = inst->item->pos;
    params.kind = 15;
    asset::statsCommonGetStatsAidFromTag(ui::uiGameShopTinkerGetTicketStatsName(crate), image);
    params.image = image;
    if (crate < 3) {
      params.imageSize = crate == 0 ? 32u : crate == 1 ? 64u : 128u;
    }
    params.extra = crate;
    params.look = look;
    params.tag = kTagCrate;
    level = 7;
  }
  cursor::cursorMarkerResetPlacedCount(cursor::cursorInstGetMarker(cursor));
  cursor::cursorInstOpenToolEx(cursor, 0, level, 1, &params, static_cast<uint32_t>(sizeof(params)));
}
DETIP_NATIVE(sub_82407228, entitySceneControlPinataSlotMachine_meCallOutHelper);

// ---------------------------------------------------------------------------------------------------------------------
// Modes
// ---------------------------------------------------------------------------------------------------------------------

namespace {

constexpr uint32_t kStatShopUnlocked = 4619;  // + the shop kind
constexpr int32_t kTagLottie = 384;

// The machine's abilities switched to `on` when they are not already.
void SetMachineAbilities(Inst* inst, uint32_t on) {
  avatar::avatarInst_s* const machine = inst->machine;
  uint32_t* const abilities = entity::entityAvatarPinataSlotMachineGetAbilities(machine);
  if (*abilities != on) {
    *abilities = on;
    entity::_entityAvatarPinataSlotMachineSetSlotMachineAbilities(machine, on);
  }
}

void Say(Inst* inst, uint32_t speech) {
  entitySceneControlPinataSlotMachine_meSpeechBubbleSetAssistantSpeech(inst, speech);
}

// Lottie plays `anim` in animation mode `mode`, mirrored by the avatar beside her; failing that Lottie herself (tag
// 384) may play `fallback` instead (null for none), else her mode goes back.
void LottieAnim(Inst* inst, int32_t mode, const char* anim, const char* fallback) {
  avatar::avatarInst_s* const lottie = inst->lottie;
  int32_t* const animMode = entity::entityAvatarPinataShopKeeperGetMode(lottie);
  const int32_t previous = *animMode;
  *animMode = mode;
  if (avatar::avatarAnimTableSetAnimSafe(lottie, anim, nullptr) != 0) {
    avatar::avatarInst_s* const mirror = *entity::entityAvatarPinataShopKeeperGetPartner(lottie);
    if (mirror != nullptr) {
      avatar::avatarAnimTableSetAnimSafe(mirror, anim, nullptr);
    }
    return;
  }
  if (fallback != nullptr && lottie->_pinata.tag == kTagLottie && avatar::avatarAnimTableSetAnimSafe(lottie, fallback, nullptr) != 0) {
    return;
  }
  *animMode = previous;
}

// Mode 26, accessorising: the accessoriser scene (36) opened for the animal dressed, its object found, its counter
// updated, nothing bought yet and the machine's abilities on.
void OpenAccessoriser(Inst* inst) {
  constexpr uint32_t kSceneAccessoriser = 36;
  ui::uiShopAccessoriserInit_s data{};
  data.object = inst->dressed;
  ui::uiXuiSystem_s* const system = ui::uiSystemInstGetXuiSystem();
  const uint32_t handle = ui::uiXuiSystemOpenScene(system, kSceneAccessoriser, &data, ui::uiSystemInstGetUserIndex(), inst, 0, 0xFFFFFFFFu, 0, 0, 0, 0);
  ui::uiShopAccessoriser_s* const accessoriser = AccessoriserOf(SceneObject(system, handle, u"ShopAccessoriser"));
  inst->accessoryShop = accessoriser;
  ui::ShopAccessoriser__MeUpdateCounter(accessoriser, inst->dressed);
  inst->accessoriesBought = 0;
  SetMachineAbilities(inst, 1);
}

}  // namespace

// entitySceneControlPinataSlotMachine_meSetMode(inst, mode): leaving mode 1 sets the shop's unlocked player stat;
// leaving the accessoriser (26) closes it, and leaving for the shop (17) after buying accessories has Lottie remark on
// it (speech 5 or 6 by a third of a random draw). Then the new mode: its machine abilities, Lottie's animation and
// her line, the music faded back (modes 3 and 4), leaving (6, 10, 14, 19, 23 and 28), the item states, the
// accessoriser (25 lists, 26 opens) and the selection handlers.
void entitySceneControlPinataSlotMachine_meSetMode(Inst* inst, int32_t mode) {
  bool speak = true;
  const int32_t previous = inst->mode;
  if (previous == 1) {
    support::supportPinataMsg_Send_CheekilySetPlayerStat(static_cast<uint32_t>(inst->shop) + kStatShopUnlocked, 1);
  } else if (previous == 26 && mode != 3) {
    ui::XuiClass_Scene__Close(AccessoryShopScene(inst));
    inst->accessoryShop = nullptr;
    inst->dressed = nullptr;
    if (mode == 17 && inst->accessoriesBought > 0) {
      const float draw = actor::RandomUnit() * 3.0f;
      Say(inst, static_cast<int32_t>(draw) != 0 ? 5u : 6u);
      speak = false;
    }
    inst->accessoriesBought = 0;
    inst->triedOn = kNoAccessory;
    inst->triedOnPos = kAccessoryPosCount;
  }
  inst->mode = mode;
  switch (mode) {
    case 3:
    case 4: {
      inst->pendingAction = kNoFirstTimeAction;
      *entity::entityAvatarPinataSlotMachineGetConfirming(inst->machine) = 0;
      SetMachineAbilities(inst, 0);
      LottieAnim(inst, 3, "farewell", "point");
      if (IsAid(inst->firstPhrase)) {
        pinataactor::pinataactorSpeechPhrase_s* const phrase = pinataactor::pinataactorSpeechPhraseInit(inst->firstPhrase);
        entitySceneControlPinataSlotMachine_meSpeechBubbleSetSpeechPhrase(inst, phrase, 1, static_cast<uint32_t>(inst->fetched));
      } else {
        Say(inst, 4);
      }
      scene::sceneStreamWorkspace_s* const streams = app::appSceneGetStreams(inst->base.scene);
      scene::sceneStreamStackFadeToVolume(streams, scene::sceneStreamGetTopTuneRef(streams), 0.0f, 3.0f);
      break;
    }
    case 5:
      SetMachineAbilities(inst, 0);
      LottieAnim(inst, 5, "shifty", nullptr);
      Say(inst, 11);
      break;
    case 6:
    case 10:
    case 14:
    case 19:
    case 23:
    case 28:
      meLeaveSlotMachine(inst);
      break;
    case 7:
      SetMachineAbilities(inst, 1);
      Say(inst, 13);
      break;
    case 8:
      SetMachineAbilities(inst, 1);
      LottieAnim(inst, 4, "chuffed", "dance");
      Say(inst, 12);
      break;
    case 9:
      SetMachineAbilities(inst, 0);
      Say(inst, 5);
      break;
    case 11:
    case 24:
      SetMachineAbilities(inst, 1);
      Say(inst, 7);
      break;
    case 12: {
      SetMachineAbilities(inst, 1);
      LottieAnim(inst, 4, "chuffed", "dance");
      const Item* const selected = inst->item;
      if (selected != nullptr && selected->tag == 757) {
        entity::entityAvatarPinataSlotMachineUpdateItemStates(inst->machine);
        entity::entityAvatarPinataSlotMachine_meSelectionChangedHandler(inst->machine, 1);
      }
      Say(inst, 6);
      break;
    }
    case 13:
      SetMachineAbilities(inst, 0);
      Say(inst, 14);
      break;
    case 15:
      entity::entityAvatarPinataSlotMachine_meDisplayReceivedCrates(inst->machine);
      SetMachineAbilities(inst, 1);
      Say(inst, 15);
      break;
    case 16:
      SetMachineAbilities(inst, 1);
      Say(inst, 16);
      break;
    case 17: {
      SetMachineAbilities(inst, 1);
      if (!speak || inst->mode != 17) {
        break;
      }
      const Item* const selected = inst->item;
      if (selected == nullptr) {
        meSpeechBubbleHide(inst);
      } else if (selected->type == 8) {
        Say(inst, 48);
      }
      break;
    }
    case 18:
      SetMachineAbilities(inst, 0);
      Say(inst, 11);
      break;
    case 20:
      SetMachineAbilities(inst, 1);
      Say(inst, 13);
      break;
    case 21:
      SetMachineAbilities(inst, 1);
      Say(inst, 12);
      break;
    case 22:
      SetMachineAbilities(inst, 0);
      Say(inst, 36);
      break;
    case 25:
      if (entity::entityAvatarPinataSlotMachineListAccessories(inst->machine, inst->dressed->_pinata.tag) == 0) {
        Say(inst, 40);
        inst->dressed = nullptr;
      }
      break;
    case 26:
      OpenAccessoriser(inst);
      break;
    case 27:
      SetMachineAbilities(inst, 0);
      Say(inst, 28);
      break;
    case 29:
      SetMachineAbilities(inst, 1);
      entity::entityAvatarPinataSlotMachine_meSelectionChangedHandler(inst->machine, 1);
      break;
    case 30:
      SetMachineAbilities(inst, 1);
      Say(inst, 29);
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_82401B40, entitySceneControlPinataSlotMachine_meSetMode);

// ---------------------------------------------------------------------------------------------------------------------
// The facia
// ---------------------------------------------------------------------------------------------------------------------

namespace {

void SetTopLine(Inst* inst, const char16_t* text) {
  ui::XuiTextElementSetText(entity::entityAvatarPinataSlotMachineGetTopLineText(inst->machine), text);
}

void SetBottomLine(Inst* inst, const char16_t* text) {
  ui::XuiTextElementSetText(entity::entityAvatarPinataSlotMachineGetBottomLineText(inst->machine), text);
}

void SetPrice(Inst* inst, int32_t price) {
  entity::entityAvatarPinataSlotMachineSetItemPrice(inst->machine, price);
}

// No price on the facia: its price element hidden.
void HidePrice(Inst* inst) {
  ui::XuiElementSetShow(entity::entityAvatarPinataSlotMachineGetPriceHandle(inst->machine), 0);
}

// A wide string printed into the ui text buffer: `format` with one argument, or a format with none.
const char16_t* PrintText(const char16_t* format, const char16_t* text) {
  char16_t* const buffer = ui::uiGetTextBuffer();
  gl::glStringUnicodePrintf(buffer, kTextBufferSize, format, text);
  return buffer;
}

const char16_t* PrintFormat(const char16_t* format) {
  char16_t* const buffer = ui::uiGetTextBuffer();
  gl::glStringUnicodePrintf(buffer, kTextBufferSize, format);
  return buffer;
}

// A facia of a title only: its loc text on top, an empty bottom line and no price.
void TitleOnly(Inst* inst, const char* title) {
  SetTopLine(inst, meGetLocString(title));
  SetBottomLine(inst, kEmptyText);
  HidePrice(inst);
}

// An item's class name on top, the selected item's own name below, and its price.
void ClassAndName(Inst* inst, int32_t tag) {
  SetTopLine(inst, PrintText(kWideString, support::supportPinataTagClassifyGetLocName(support::supportPinataTagClassify(tag))));
  SetBottomLine(inst, PrintText(kWideString, meGetItemName(inst->item->tag)));
  SetPrice(inst, entitySceneControlPinataSlotMachine_meGetItemPrice(inst, inst->item));
}

// A type 0 item (a pinata class page): an accessory (kind 4: wearing it is a sale, an occupied position costs a swap),
// a crate (kind 10), a house's animal (kind 19), a home (kind 30, no price), or any other item by its class.
void PinataItemFacia(Inst* inst, const Item* item) {
  switch (item->kind) {
    case 4: {
      meSetAccessoryFaciaNames(inst);
      int32_t price;
      if (entitySceneControlPinataSlotMachine_meIsAccessoryPosOccupied(inst, item) == 0) {
        price = entitySceneControlPinataSlotMachine_meGetItemPriceFromTag(inst, item->tag, 1, inst->sale);
      } else if (entitySceneControlPinataSlotMachine_meIsWearingAccessory(inst, item) != 0) {
        price = entitySceneControlPinataSlotMachine_meGetItemPriceFromTag(inst, item->tag, 0, 0);
      } else {
        price = meGetSwapPrice(inst, item);
      }
      SetPrice(inst, price);
      break;
    }
    case 10: {
      const support::supportPinataCrate_s* const crate = support::supportPinataCrateTableGetCrate(static_cast<int32_t>(item->pos));
      SetTopLine(inst, meGetLocString("Received_Crates"));
      SetBottomLine(inst, support::supportPinataCrateGetName(crate));
      SetPrice(inst, 0);
      break;
    }
    case 19: {
      const int32_t tag = item->tag;
      const int32_t houseTag = HomeOfItem(tag);
      SetTopLine(inst, PrintText(kWideString, support::supportPinataTagClassifyGetLocName(support::supportPinataTagClassify(houseTag))));
      SetBottomLine(inst, PrintText(kWideString, meGetItemName(houseTag)));
      SetPrice(inst, entitySceneControlPinataSlotMachine_meGetItemPrice(inst, inst->item));
      break;
    }
    case 30:
      SetTopLine(inst, PrintText(kWideString, meGetItemName(item->tag)));
      SetBottomLine(inst, kEmptyText);
      HidePrice(inst);
      break;
    default:
      ClassAndName(inst, item->tag);
      break;
  }
}

// A type 1 item (a building page): the accessory and crate buy or gift pages (a lottery ticket costs its price), the
// house page (a house or not), or the page of its kind's class. The top line is printed with the loc text as its own
// format.
void BuildingFacia(Inst* inst, const Item* item) {
  const int32_t kind = item->kind;
  int32_t price = 0;
  switch (kind) {
    case 4: {
      const uint32_t which = item->pos;
      if (which < 1) {
        PrintFormat(meGetLocString("Buy_Accessory"));
      } else if (which == 1) {
        PrintFormat(meGetLocString("Gift_Accessory"));
      }
      break;
    }
    case 10: {
      const int32_t tag = item->tag;
      if (tag == 172) {
        PrintFormat(meGetLocString("Received_Crates"));
      } else if (item->pos == 1) {
        PrintFormat(meGetLocString("Gift_Crate"));
      } else {
        PrintFormat(support::supportPinataTagClassifyGetLocName(kind));
        if (tag == 171) {
          price = entitySceneControlPinataSlotMachine_meGetItemPriceFromTag(inst, 171, 1, 0);
        }
      }
      break;
    }
    case 19:
      PrintFormat(meGetLocString(item->pos == 0 ? "Pinata_House" : "Special_Building"));
      break;
    default:
      PrintText(kWideString, support::supportPinataTagClassifyGetLocName(kind));
      break;
  }
  SetTopLine(inst, ui::uiGetTextBuffer());
  SetBottomLine(inst, kEmptyText);
  if (price != 0) {
    SetPrice(inst, price);
  } else {
    HidePrice(inst);
  }
}

// meUpdateSlotMachineFaciaForSelectedItem(inst): the machine's facia (its two text lines and its price) for the
// selected item by its type: "Wait_for_it" with none, the pinata and building pages, the guests, the tickets, the
// accessory types, the services and the hunter's animal, the worn accessories, the obstacle removals and the surprise
// crates, each with its title, its name and its price or none.
void meUpdateSlotMachineFaciaForSelectedItem(Inst* inst) {
  const Item* const item = inst->item;
  if (item == nullptr) {
    TitleOnly(inst, "Wait_for_it");
    return;
  }
  switch (static_cast<uint32_t>(item->type)) {
    case 0:
      PinataItemFacia(inst, item);
      break;
    case 1:
      BuildingFacia(inst, item);
      break;
    case 2:
      TitleOnly(inst, "Guests");
      break;
    case 3: {
      const char16_t* const guest = live::liveSessionGroupUserGetTag(0, item->pos & 0xFFu);
      SetTopLine(inst, meGetLocString("Current_Guest_List"));
      SetBottomLine(inst, guest);
      HidePrice(inst);
      break;
    }
    case 4: {
      const uint32_t ticket = item->pos;
      SetTopLine(inst, meGetLocString("Tinker_Tickets"));
      SetBottomLine(inst, ui::uiLocTextGetText(ui::uiGameShopTinkerGetTicketLocAid(ticket), "ticket", ui::uiGameShopTinkerGetTicketName(ticket)));
      HidePrice(inst);
      break;
    }
    case 5: {
      const uint32_t position = item->pos;
      SetTopLine(inst, meGetLocString("Accessory_Type"));
      uint8_t aid[obj::kAidSize];
      game::gameAssetRefGetAid("accessoriesPosLoctext", aid);
      SetBottomLine(inst, ui::uiLocTextGetTextById(aid, "position", kAccessoryPosNames[position]));
      HidePrice(inst);
      break;
    }
    case 6: {
      const uint32_t service = item->pos;
      SetTopLine(inst, meGetLocString("Hunter_Services"));
      SetBottomLine(inst, ui::uiLocTextGetText(ui::uiGameShopHunterGetServiceLocAid(service), "service", ui::uiGameShopHunterGetServiceName(service)));
      HidePrice(inst);
      break;
    }
    case 7: {
      SetTopLine(inst, meGetLocString("Collect_Animal"));
      if (ui::uiGameShopHunterHasFetchedAnimal() == 0) {
        SetBottomLine(inst, meGetLocString("No_fetched_animal"));
        HidePrice(inst);
        break;
      }
      int32_t animal = 0;
      uint32_t service = 0;
      ui::uiGameShopHunterGetFetchedAnimal(&animal, &service);
      const int32_t tag = animal;
      SetBottomLine(inst, PrintText(kWideString, pinataobj::pinataobjGetLocName(tag)));
      SetPrice(inst, ui::uiGameShopHunterGetCost(service, tag));
      break;
    }
    case 8:
      TitleOnly(inst, "No_Items");
      break;
    case 9:
      TitleOnly(inst, "Buy");
      break;
    case 10:
      TitleOnly(inst, "Sell");
      break;
    case 11: {
      const int32_t tag = AccessoryTagAt(AccessoryList(inst->dressed), item->pos);
      SetTopLine(inst, meGetLocString("Sell"));
      SetBottomLine(inst, PrintText(kWideString, meGetItemName(tag)));
      SetPrice(inst, entitySceneControlPinataSlotMachine_meGetItemPriceFromTag(inst, tag, 0, 0));
      break;
    }
    case 12:
      SetTopLine(inst, meGetLocString("ObstacleRemoval"));
      SetBottomLine(inst, meGetLocString(kTypeNames[inst->item->pos]));
      SetPrice(inst, ui::uiGameShopObstacleGetPrice(inst->item->pos));
      break;
    case 13:
      SetTopLine(inst, meGetLocString("SurpriseCrates"));
      SetBottomLine(inst, meGetLocString(kCrateNames[inst->item->pos]));
      SetPrice(inst, kTypePrices[inst->item->pos]);
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_82404280, meUpdateSlotMachineFaciaForSelectedItem);

}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// Messages
// ---------------------------------------------------------------------------------------------------------------------

namespace {

// The messages the slot machine handles (the beta's names where it has them).
constexpr uint32_t kMsgKeepCursorTool = 131;
constexpr uint32_t kMsgAvatarRemoved = 160;    // the avatar after the id
constexpr uint32_t kMsgSceneBegin = 163;
constexpr uint32_t kMsgSceneEnd = 167;
constexpr uint32_t kMsgSceneDemoted = app::kMsgSceneDemoted;
constexpr uint32_t kMsgScenePromoted = app::kMsgScenePromoted;
constexpr uint32_t kMsgSceneActive = app::kMsgDemotedSceneOfPromotedScene;  // appSceneMsg_s, the scene active now at +8
constexpr uint32_t kMsgAvatarSmashed = 316;    // the avatar after the id
constexpr uint32_t kMsgHouseBlockBought = 660;  // +12 cleared

// The payloads the handler reads.
struct MsgAvatar_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> avatar;
};
struct MsgHouseBlockBought_s {
  obj::objMsg_s header;
  uint32_t unknown_04[2];
  uint32_t unknown_0C;
};

// The cursor tool classes and levels the shop opens (the beta's cursorToolClass_e and cursorToolLevel_e).
constexpr uint32_t kToolClassCursor = 0;
constexpr uint32_t kToolClassFertiliser = 4;
constexpr uint32_t kToolLevelDefault = 1;
constexpr uint32_t kToolLevelShop = 3;
constexpr uint32_t kToolLevelPostOffice = 5;
constexpr uint32_t kToolLevelAccessory = 8;
constexpr int32_t kFertiliserLevelBase = 1817;  // a fertiliser's level is its tag less this

// The cursor opens a placing tool: its marker's placed counts cleared first (cursorMarkerResetPlacedCount inlined).
void OpenPlacingTool(cursor::cursorInst_s* cursor, uint32_t toolClass, uint32_t level, const void* params, uint32_t size) {
  cursor::cursorMarkerResetPlacedCount(cursor::cursorInstGetMarker(cursor));
  cursor::cursorInstOpenToolEx(cursor, toolClass, level, 1, params, size);
}

// A bought item's tool parameters (kind 10): the item's tag, its price, the paying player and the slot machine.
void SetToolItem(cursor::cursorToolParams_s& params, Inst* inst, const Item* item) {
  params.kind = 10;
  params.tag = item->tag;
  const int32_t price = entitySceneControlPinataSlotMachine_meGetItemPrice(inst, item);
  player::playerInst_s* const player = inst->player;
  params.price = price;
  params.owner = inst;
  params.player = player;
}

// Mode 10's tool for the item bought: a helper's contract (as many as the garden still has room for), a crate to send
// at the post office, a fertiliser, or a shop item (one house, the traps the garden may still have, ten of tags 430 to
// 497, else fifty).
void OpenBoughtItemTool(Inst* inst, app::appScene_s* gardenScene, cursor::cursorToolParams_s& params) {
  constexpr int32_t kKindHelper = 2;
  constexpr int32_t kKindCrate = 10;
  constexpr int32_t kKindFertiliser = 14;
  constexpr int32_t kKindHouse = 19;
  constexpr int32_t kKindTrap = 43;
  cursor::cursorInst_s* const cursor = GardenCursor(gardenScene);
  const Item* const item = inst->item;
  const int32_t kind = item->kind;
  if (kind == kKindHelper) {
    garden::gardenMain_s* const garden = SceneGarden(gardenScene);
    params.kind = 10;
    params.tag = support::supportPinataContractGetContractForHelper(item->tag);
    const int32_t price = entitySceneControlPinataSlotMachine_meGetItemPrice(inst, item);
    player::playerInst_s* const player = inst->player;
    params.price = price;
    params.owner = inst;
    params.player = player;
    if (IsClient()) {
      params.count = 50;
    } else {
      const uint32_t ofType = entity::Space_823DA328(garden, inst->item->tag);
      params.count = ofType;
      if (ofType > entity::Space_823DA2C0(garden)) {
        params.count = entity::Space_823DA2C0(garden);
      }
    }
    OpenPlacingTool(cursor, kToolClassCursor, kToolLevelShop, &params, static_cast<uint32_t>(sizeof(params)));
    return;
  }
  if (kind == kKindCrate) {
    SetToolItem(params, inst, item);
    params.count = 1;
    OpenPlacingTool(cursor, kToolClassCursor, kToolLevelPostOffice, &params, static_cast<uint32_t>(sizeof(params)));
    return;
  }
  if (kind == kKindFertiliser) {
    cursor::cursorToolFertiliserParams_s fertiliser{};
    const int32_t price = entitySceneControlPinataSlotMachine_meGetItemPrice(inst, item);
    player::playerInst_s* const player = inst->player;
    fertiliser.price = price;
    fertiliser.owner = inst;
    fertiliser.unknown_0C = 0;
    fertiliser.player = player;
    const Item* const selected = inst->item;
    OpenPlacingTool(cursor, kToolClassFertiliser, static_cast<uint32_t>(selected->tag - kFertiliserLevelBase), &fertiliser, static_cast<uint32_t>(sizeof(fertiliser)));
    support::supportPinataMsg_Send_JournalEntryUnlock(inst->item->tag);
    support::supportPinataMsg_Send_SetClearPlayerStat(4595, 1);  // how to: fertiliser unlocked
    support::supportPinataMsg_Send_SetClearPlayerStat(4595, 1);
    return;
  }
  SetToolItem(params, inst, item);
  const int32_t selectedKind = inst->item->kind;
  if (selectedKind == kKindHouse) {
    params.count = 1;
  } else if (selectedKind == kKindTrap) {
    params.count = traps::trapsManagerGetNumberOfTrapsThatCanBeCreated(TopGardenThreadId());
  } else {
    const int32_t tag = params.tag;
    params.count = (tag >= 430 && tag <= 497) ? 10u : 50u;
  }
  OpenPlacingTool(cursor, kToolClassCursor, kToolLevelShop, &params, static_cast<uint32_t>(sizeof(params)));
}

// Message 183 with the garden active again: its cursor opens the tool the mode was waiting for. Mode 6 the shop's
// tool, 10 the item bought, 14 a crate to send (its index as the extra), 19 the helper called out, 23 the accessory
// tool, 28 the hunter's animal to place (the cursor back to its default tool first).
void OpenGardenTool(Inst* inst, app::appScene_s* gardenScene) {
  cursor::cursorToolParams_s params{};
  switch (inst->mode) {
    case 6: {
      cursor::cursorInst_s* const cursor = GardenCursor(gardenScene);
      player::playerInst_s* const player = inst->player;
      params.owner = inst;
      params.tag = 1;
      params.price = -1;
      params.kind = 11;
      params.player = player;
      params.count = 50;
      OpenPlacingTool(cursor, kToolClassCursor, kToolLevelShop, &params, static_cast<uint32_t>(sizeof(params)));
      break;
    }
    case 10:
      OpenBoughtItemTool(inst, gardenScene, params);
      break;
    case 14: {
      cursor::cursorInst_s* const cursor = GardenCursor(gardenScene);
      const Item* const item = inst->item;
      player::playerInst_s* const player = inst->player;
      params.kind = 13;
      params.tag = item->tag;
      params.price = 0;
      params.player = player;
      params.owner = inst;
      params.extra = item->pos;
      OpenPlacingTool(cursor, kToolClassCursor, kToolLevelPostOffice, &params, static_cast<uint32_t>(sizeof(params)));
      break;
    }
    case 19:
      entitySceneControlPinataSlotMachine_meCallOutHelper(inst);
      break;
    case 23: {
      cursor::cursorInst_s* const cursor = GardenCursor(gardenScene);
      params.owner = inst;
      params.kind = 16;
      params.player = inst->player;
      OpenPlacingTool(cursor, kToolClassCursor, kToolLevelAccessory, &params, static_cast<uint32_t>(sizeof(params)));
      break;
    }
    case 28: {
      int32_t animal = 0;
      uint32_t service = 0;
      ui::uiGameShopHunterGetFetchedAnimal(&animal, &service);
      cursor::cursorInst_s* const cursor = GardenCursor(gardenScene);
      cursor::cursorInstOpenToolEx(cursor, kToolClassCursor, kToolLevelDefault, 1, nullptr, 0);
      cursor::cursorMarker_s* const marker = cursor::cursorInstGetMarker(cursor);
      const int32_t tag = animal;
      *cursor::cursorMarkerGetHuntedItem(marker) = 1;
      cursor::cursorMarker_meLoadBundlesForPlacingItem(marker, inst, 0, tag, 1, 0xFFFFFFFFu, 5, 1, 1, 0);
      break;
    }
    default:
      break;
  }
}

// The shop's prop (a usable tag) spawned at its place facing its turn, and scaled when its scale is not the prop's
// already (the inlined avatar scale set: the three scales, the matrix marked stale, the scale dirty flag). Retail
// quirk: a failed spawn is scaled through guest address 0; natively the prop has to be there.
void SpawnProp(Inst* inst) {
  ml::mlRot_s rotation{0.0f, inst->propTurn, 0.0f};
  const float spawnScale = inst->propScale;
  avatar::avatarInst_s* const prop = spawn::spawn_supportPinataCreateGeneralEx(inst->base.scene, &inst->propPos, &rotation, inst->propTag, 0u, 3, spawnScale, 0.0f);
  const float scale = inst->propScale;
  inst->prop = prop;
  if (prop->scale.x != scale || prop->scale.y != scale || prop->scale.z != scale) {
    const uint32_t flags = prop->objectInstance._netsync.actualDirtyFlags;
    prop->scale.x = scale;
    prop->scale.y = scale;
    prop->_mtx.isValid = 0;
    prop->scale.z = scale;
    prop->objectInstance._netsync.actualDirtyFlags = flags | avatar::kDirtyScale;
  }
}

// The pet shop (shop 5) opened while the garden cursor holds an avatar that may wear accessories (search flags
// 0x21000), once the player has stat 4646: the avatar is the one dressed and the shop lists its accessories; when that
// opened the accessoriser the speech bubble hides.
void DressHeldAvatar(Inst* inst) {
  constexpr int32_t kShopPet = 5;
  constexpr uint32_t kStatAccessorising = 4646;
  constexpr uint32_t kFlagsWearer = 0x21000;
  constexpr int32_t kModeAccessorise = 26;
  if (inst->shop != kShopPet || inst->gardenScene == nullptr) {
    return;
  }
  if (support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatAccessorising, player::playerInstGetCurrentPlayer()) == 0) {
    return;
  }
  cursor::cursorInst_s* const cursor = GardenCursor(inst->gardenScene);
  if (cursor == nullptr) {
    return;
  }
  avatar::avatarInst_s* const avatar = cursor::cursorInstGetHeldAvatar(cursor);
  if (avatar == nullptr) {
    return;
  }
  scene::scenePinataSearchFlags_s flags{};
  flags.locations = 0;
  flags.ignore = 0;
  flags.attributes = kFlagsWearer;
  if (scene::scenePinataSearchFlagsTestAvatarAgainst(avatar, &flags, 0, player::playerInstGetCurrentPlayer()) == 0) {
    return;
  }
  inst->dressed = avatar;
  entitySceneControlPinataSlotMachine_meSetMode(inst, 25);
  if (inst->mode == kModeAccessorise) {
    ui::uiXuiSceneHideVirtual(inst->bubble);
  }
}

// Message 163: the shop begins. Its prop, Lottie and the slot machine are spawned, Lottie's shopkeeper phrases and
// the speech bubble made, the pet shop may dress the avatar the cursor holds; the shop bell rings, the shop's tune is
// pushed, a shop shortcut (1 or 2) switches to the garden's thread, and the scene's done callback is set.
void BeginShop(Inst* inst) {
  if (support::supportPinataTagIsUsable(inst->propTag) != 0) {
    SpawnProp(inst);
  }
  meSpawnLottie(inst);
  meSpawnSlotMachine(inst);
  support::supportPinataSpeechphraseListInitShopkeeperList(inst->lottieTag);
  entitySceneControlPinataSlotMachine_meCreateSpeechPhraseIndexLookupTable(inst->lottieTag);
  entitySceneControlPinataSlotMachine_meCreateSpeechBubble(inst);
  DressHeldAvatar(inst);
  app::appScene_s* const scene = inst->base.scene;
  const uint32_t cue = audio::audioCueIdGetToken("XACT_CUE_MISC_SHOPBELL");
  scene::sceneSfxOneShotHash(scene, &cue, nullptr, nullptr, 1.0f);
  inst->musicRef = scene::sceneStreamStackPushTune(app::appSceneGetStreams(inst->base.scene), const_cast<uint32_t*>(inst->musicCue.get()), 1.0f, 1);
  int32_t* const shortcut = ui::uiShopBorderGetShortcut();
  if (*shortcut > 0 && *shortcut <= 2) {
    app::appSceneSwitchToThread(TopGardenThreadId());
  }
  app::appScene_s* const doneScene = inst->base.scene;
  *shortcut = 0;
  app::appSceneSetDoneCallback(doneScene, meSetDoneCallback);
}

// Message 167: the shop ends. Its tune is popped, the pad let go (which also forgets message 131), and unless 131
// asked otherwise the cursor of the topmost garden goes back to its default tool once it was let go.
void EndShop(Inst* inst) {
  scene::sceneStreamWorkspace_s* const streams = app::appSceneGetStreams(inst->base.scene);
  if (scene::sceneStreamGetTuneCount(streams) != 0) {
    scene::mePopRefAtHeadOfStack(streams, scene::sceneStreamGetTuneStack(streams));
  }
  pad::padInfo_s* const pad = inst->pad;
  inst->ended = 1;
  if (pad != nullptr) {
    pad::padManagerPop(pad);
    inst->keepCursorTool = 0;
    pad::padInfoRelease(inst->pad);
    inst->pad = nullptr;
  }
  if (inst->keepCursorTool != 0) {
    return;
  }
  cursor::cursorInst_s* const cursor = GardenCursor(garden::gardenMainGetTopMostGardenScene());
  if (cursor != nullptr && inst->cursorReleased != 0) {
    cursor::cursorInstOpenToolEx(cursor, kToolClassCursor, kToolLevelDefault, 1, nullptr, 0);
  }
}

// Message 182: the shop on top. Its pad pushed, the ui's focus given to it, the current can do set held, pausing and
// the no controller test held off, and its camera connected.
void PromoteShop(Inst* inst) {
  pad::padManagerPush(inst->pad, "Slotto McPad");
  meGiveFocusToSlotMachine(inst);
  ui::uiGameCanDoHoldCC();
  int32_t* const pause = app::appMainGetPauseDisable();
  ++*pause;
  int32_t* const noController = app::appMainGetNoControllerTestDisable();
  ++*noController;
  cam::camManConnect(0, &inst->camera);
  cam::camManSetCameraViewX(0, "Slotto McCam");
  inst->active = 1;
}

// Message 181: the shop demoted, undoing message 182.
void DemoteShop(Inst* inst) {
  pad::padManagerPop(inst->pad);
  ui::uiGameCanDoReleaseCC();
  int32_t* const pause = app::appMainGetPauseDisable();
  --*pause;
  int32_t* const noController = app::appMainGetNoControllerTestDisable();
  --*noController;
  cam::camManDisconnect(&inst->camera);
  inst->active = 0;
}

// entitySceneControlPinataSlotMachine_meInstMessage(inst, msg): the shop's messages: its begin and end, the scene
// stack's promotion and demotion, the garden active again (the cursor's tool for the mode), an avatar removed or
// smashed, a house block bought; then the scene controller's handling.
void entitySceneControlPinataSlotMachine_meInstMessage(Inst* inst, obj::objMsg_s* msg) {
  switch (msg->id) {
    case kMsgKeepCursorTool:
      inst->keepCursorTool = 1;
      break;
    case kMsgAvatarRemoved:
    case kMsgAvatarSmashed:
      meBailIfAvatarRemovedOrSmashed(inst, AsMsg<MsgAvatar_s>(msg)->avatar);
      break;
    case kMsgSceneBegin:
      BeginShop(inst);
      break;
    case kMsgSceneEnd:
      EndShop(inst);
      break;
    case kMsgSceneDemoted:
      DemoteShop(inst);
      break;
    case kMsgScenePromoted:
      PromoteShop(inst);
      break;
    case kMsgSceneActive: {
      app::appScene_s* const gardenScene = inst->gardenScene;
      if (AsMsg<app::appSceneMsg_s>(msg)->activeScene.get() == gardenScene) {
        OpenGardenTool(inst, gardenScene);
      }
      break;
    }
    case kMsgHouseBlockBought:
      AsMsg<MsgHouseBlockBought_s>(msg)->unknown_0C = 0;
      break;
    default:
      break;
  }
  scene::_sceneControlObjMessageHandler(&inst->base, msg);
}
DETIP_NATIVE(sub_82401078, entitySceneControlPinataSlotMachine_meInstMessage);

}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// Actions
// ---------------------------------------------------------------------------------------------------------------------

namespace {

constexpr int32_t kTagHunter = 1832;
constexpr int32_t kTagLotteryTicket = 171;
constexpr int32_t kTagDragon = 32;

int32_t CanAfford(Inst* inst, int32_t price) {
  return player::playerCreditsGetCanAfford(inst->player, price);
}

int32_t CanBuyFromShop(int32_t tag) {
  return garden::gardenBudgetGetCanBuyFromShop(tag);
}

int32_t ItemPrice(Inst* inst, const Item* item) {
  return entitySceneControlPinataSlotMachine_meGetItemPrice(inst, item);
}

int32_t PriceFromTag(Inst* inst, int32_t tag, int32_t buying, int32_t sale) {
  return entitySceneControlPinataSlotMachine_meGetItemPriceFromTag(inst, tag, buying, sale);
}

void ShowItem(Inst* inst, Item* item) {
  entitySceneControlPinataSlotMachine_meSpeechBubbleSetHelperText(inst, item);
}

// The avatar the accessoriser's viewer dresses.
avatar::avatarInst_s* ViewerAvatar(Inst* inst) {
  return ui::uiAccessoryAvatarViewerGetAvatar(inst->accessoryShop->viewer);
}

// The accessoriser's own accessory taken off its viewer's avatar, or forgotten when it is the one going.
void TakeOffShopAccessory(Inst* inst, int32_t tag) {
  ui::uiShopAccessoriser_s* const shop = inst->accessoryShop;
  if (tag == shop->soldTag) {
    shop->soldTag = kNoAccessory;
    shop->soldPos = static_cast<int32_t>(kAccessoryPosCount);
  } else {
    support::supportPinataMsg_Send_RemoveAccessory(ui::uiAccessoryAvatarViewerGetAvatar(shop->viewer), tag);
  }
}

// A request sent to the host: the machine and the slot machine wait for its reply.
void AwaitHost(Inst* inst) {
  *entity::entityAvatarPinataSlotMachineGetAwaitingHost(inst->machine) = 1;
  inst->awaitingHost = 1;
}

// The crate menu destroyed when it is still there.
void DestroyCrateMenu(Inst* inst) {
  ui::uiXuiObject_s* const menu = ui::uiXuiSystemGetObj(ui::uiSystemInstGetXuiSystem(), inst->crateMenu);
  if (menu != nullptr) {
    ui::XuiSceneInterruptTransitions(menu);
    ui::XuiDestroyObject(menu);
  }
}

// Action 12's test for a pet shop accessory (kind 4): the avatar dressed has no free slot, so the shop's error sounds
// and its control flashes. False when the test passes.
bool AccessorySlotsFull(Inst* inst) {
  avatar::avatarInst_s* const dressed = inst->dressed;
  if (dressed == nullptr || pinataactor::pinataactorAccessoryHasFreeSlot(dressed) != 0) {
    return false;
  }
  ui::uiShopAccessoriser_s* const shop = inst->accessoryShop;
  if (shop == nullptr) {
    return false;
  }
  char name[128] = "XACT_SOUNDBANK_ALERTS_FERTILISERBAD";
  app::appScene_s* const scene = ui::uiXuiSystemGetIngameScene(ui::uiXuiSceneGetSystem(&shop->scene.scene));
  const uint32_t cue = audio::audioCueIdGetToken(name);
  scene::sceneSfxOneShotHash(scene, &cue, nullptr, nullptr, 1.0f);
  ui::uiXuiControlPlayVisualRangeEx(shop->counter, u"ErrorFlash", nullptr, u"ErrorFlashEnd", 1);
  return true;
}

// Action 12 for a helper (kind 2): the garden has room for one more and for one of this type (else speech 41), the
// player can pay (else 43), and the budget allows it (else 10).
int32_t CanHireHelper(Inst* inst, const Item* item) {
  const int32_t tag = item->tag;
  garden::gardenMain_s* const garden = SceneGarden(inst->gardenScene);
  if (entity::Space_823DA2C0(garden) == 0 || entity::Space_823DA328(garden, tag) == 0) {
    Say(inst, 41);
    return 0;
  }
  if (CanAfford(inst, ItemPrice(inst, item)) == 0) {
    Say(inst, 43);
    return 0;
  }
  if (CanBuyFromShop(tag) == 0) {
    Say(inst, 10);
    return 0;
  }
  return 1;
}

// Action 12 for the hunter (kind 30, tag 1832 only): the player has credits at all (else speech 27) and the budget
// allows it (else 10). Returns the budget's answer.
int32_t CanHireHunter(Inst* inst, const Item* item) {
  if (item->tag != kTagHunter) {
    return 0;
  }
  if (PlayerBalance(inst->player) == 0) {
    Say(inst, 27);
    return 0;
  }
  const int32_t allowed = CanBuyFromShop(kTagHunter);
  if (allowed == 0) {
    Say(inst, 10);
  }
  return allowed;
}

// Action 12 for a trap (kind 43): the garden may have more (else speech 8), the player can pay (else 31) and the
// budget allows it (else 10). Returns the budget's answer.
int32_t CanBuyTrap(Inst* inst, const Item* item) {
  if (traps::trapsManagerGetNumberOfTrapsThatCanBeCreated(TopGardenThreadId()) == 0) {
    Say(inst, 8);
    return 0;
  }
  if (CanAfford(inst, ItemPrice(inst, item)) == 0) {
    Say(inst, 31);
    return 0;
  }
  const int32_t allowed = CanBuyFromShop(item->tag);
  if (allowed == 0) {
    Say(inst, 10);
  }
  return allowed;
}

// Action 12 for any other shop item: it is in stock (else speech 8), the player can pay (else 31), a tag that counts
// towards the garden's limit of toys and props (16 under the Original budget) still fits (else 49), and the budget
// allows it (else 10).
int32_t CanBuyShopItem(Inst* inst, const Item* item) {
  const uint32_t limited = support::supportPinataTag_meCountsTowardsTagLimit(item->tag);
  if (item->inStock == 0) {
    Say(inst, 8);
    return 0;
  }
  if (CanAfford(inst, ItemPrice(inst, item)) == 0) {
    Say(inst, 31);
    return 0;
  }
  if (limited != 0 && !(budget::TagLimitUnits() - garden::gardenBudgetGetLimitedTagCount() > limited)) {
    Say(inst, 49);
    return 0;
  }
  if (CanBuyFromShop(item->tag) == 0) {
    Say(inst, 10);
    return 0;
  }
  return 1;
}

// Action 12: whether the item may be bought. An obstacle removal (type 12) or a surprise crate (type 13) needs only
// the credits (else speech 31); a type 0 item by its kind; any other type may.
int32_t CanBuyItem(Inst* inst, const Item* item) {
  if (item == nullptr) {
    return 0;
  }
  const int32_t type = item->type;
  if (type != 0) {
    int32_t price = 0;
    if (type == 12) {
      price = ui::uiGameShopObstacleGetPrice(item->pos);
    } else if (type == 13) {
      price = kTypePrices[item->pos];
    } else {
      return 1;
    }
    if (CanAfford(inst, price) != 0) {
      return 1;
    }
    Say(inst, 31);
    return 0;
  }
  switch (item->kind) {
    case 2:
      return CanHireHelper(inst, item);
    case 4:
      if (AccessorySlotsFull(inst)) {
        return 0;
      }
      break;
    case 30:
      return CanHireHunter(inst, item);
    case 43:
      return CanBuyTrap(inst, item);
    default:
      break;
  }
  return CanBuyShopItem(inst, item);
}

// Action 46: a coloured accessory bought for the avatar dressed. What was tried on is kept to undo and taken off; the
// host adds it, or a client asks the host (the price kept, both waiting).
void BuyColouredAccessory(Inst* inst, const Item* item) {
  const int32_t triedOn = inst->triedOn;
  const uint32_t triedOnPos = inst->triedOnPos;
  inst->triedOnPos = kAccessoryPosCount;
  inst->triedOn = kNoAccessory;
  inst->undoTag = triedOn;
  inst->undoPos = triedOnPos;
  support::supportPinataMsg_Send_RemoveAccessory(ViewerAvatar(inst), item->tag);
  uint32_t colour = item->pos;
  if (colour >= kAccessoryPosCount) {
    colour = 0;
  }
  const bool client = IsClient();
  const int32_t tag = item->tag;
  if (client) {
    support::supportPinataShopNetSyncPetShopSendBuyAccessoryRequest(inst->dressed, tag, colour);
    inst->requestPrice = ItemPrice(inst, item);
    AwaitHost(inst);
    return;
  }
  ui::ShopAccessoriser__SellAccessory(inst->accessoryShop, tag, colour);
  support::supportPinataMsg_Send_AddColouredAccessory(inst->dressed, item->tag, colour);
  ui::ShopAccessoriser__MeUpdateCounter(inst->accessoryShop, inst->dressed);
  const int32_t price = ItemPrice(inst, item);
  meFinishBuyingAccessory(inst, price);
}

// Action 47: an accessory sold off the avatar dressed (for a type 11 item the one at its position on the viewer's
// avatar). The host takes it off both avatars and pays it back; a client asks the host.
void SellAccessory(Inst* inst, Item* item) {
  constexpr int32_t kTypeWorn = 11;
  const int32_t tag = item->type == kTypeWorn ? AccessoryTagAt(AccessoryList(ViewerAvatar(inst)), item->pos) : item->tag;
  const uint32_t pos = inst->triedOnPos;
  inst->undoTag = tag;
  inst->undoPos = pos;
  if (IsClient()) {
    const int32_t refund = PriceFromTag(inst, tag, 0, 0);
    support::supportPinataShopNetSyncPetShopSendSellAccessoryRequest(inst->dressed, tag, refund);
    inst->requestItem = item;
    AwaitHost(inst);
    return;
  }
  TakeOffShopAccessory(inst, tag);
  support::supportPinataMsg_Send_RemoveAccessory(inst->dressed, tag);
  ui::ShopAccessoriser__MeUpdateCounter(inst->accessoryShop, inst->dressed);
  const int32_t refund = PriceFromTag(inst, tag, 0, 0);
  player::playerCreditsCredit(inst->player, refund);
  entity::entityAvatarPinataSlotMachineInitAccessoryList(inst->machine);
}

// Action 48: the accessoriser's accessory swapped for the item. The host sets the balance less the swap price (not
// below 0), takes the old one off and puts the new one on with its colour; a client asks the host with what the swap
// costs or refunds.
void SwapAccessory(Inst* inst, Item* item) {
  const int32_t swap = meGetSwapPrice(inst, item);
  const uint32_t triedOnPos = inst->triedOnPos;
  inst->undoTag = inst->triedOn;
  inst->undoPos = triedOnPos;
  inst->triedOn = kNoAccessory;
  inst->triedOnPos = kAccessoryPosCount;
  inst->swapTag = item->tag;
  const bool client = IsClient();
  support::supportPinataMsg_Send_RemoveAccessory(ViewerAvatar(inst), inst->undoTag);
  if (client) {
    const int32_t old = inst->accessoryShop->soldTag;
    uint32_t refund = 0;
    if (swap > 0) {
      inst->requestPrice = swap;
    } else {
      const uint32_t sign = static_cast<uint32_t>(swap >> 31);
      inst->requestPrice = 0;
      refund = (static_cast<uint32_t>(swap) ^ sign) - sign;
    }
    support::supportPinataShopNetSyncPetShopSendSwapAccessoryRequest(inst->dressed, old, item->tag, refund);
    inst->requestItem = item;
    inst->swapOldTag = old;
    AwaitHost(inst);
    return;
  }
  player::playerInst_s* const player = inst->player;
  int32_t balance = static_cast<int32_t>(PlayerBalance(player) - static_cast<uint32_t>(swap));
  balance = std::max(balance, 0);
  player::playerCreditsSetBalance(player, balance);
  const int32_t old = inst->accessoryShop->soldTag;
  support::supportPinataMsg_Send_RemoveAccessory(inst->dressed, old);
  TakeOffShopAccessory(inst, old);
  uint32_t colour = 0;
  if (item->pos < kAccessoryPosCount) {
    colour = item->pos;
  }
  support::supportPinataMsg_Send_AddColouredAccessory(inst->dressed, item->tag, colour);
  ui::ShopAccessoriser__SellAccessory(inst->accessoryShop, item->tag, colour);
  ui::uiShopAccessoriser_s* const shop = inst->accessoryShop;
  if (shop != nullptr) {
    ui::ShopAccessoriser__BuyAccessory(shop, 0);
  }
  avatar::avatarInst_s* const dressed = inst->dressed;
  entity::entityAvatarPinataSlotMachineListAccessories(inst->machine, dressed->_pinata.tag);
}

// Action 49: trying on given up: the item unselected, the accessoriser's own accessory back on its viewer, its buy
// page closed, and the accessories listed again (for no avatar, tag 1's).
void CancelAccessory(Inst* inst, const Item* item) {
  meUnselectItem(inst, item);
  ui::uiShopAccessoriser_s* const shop = inst->accessoryShop;
  if (shop != nullptr) {
    const int32_t tag = shop->soldTag;
    if (tag != kNoAccessory) {
      ui::AccessoryAvatarViewer__AddAccessory(shop->viewer, tag, static_cast<uint32_t>(shop->soldPos));
      shop->soldTag = kNoAccessory;
      shop->soldPos = static_cast<int32_t>(kAccessoryPosCount);
    }
    ui::ShopAccessoriser__BuyAccessory(inst->accessoryShop, 0);
  }
  avatar::avatarInst_s* const dressed = inst->dressed;
  entity::entityAvatarPinataSlotMachineListAccessories(inst->machine, dressed != nullptr ? dressed->_pinata.tag : kNoAccessory);
}

// Action 51: the accessoriser's viewer takes off what its avatar wears at the item's position (kept as the shop's
// own, its colour in the shop's position word) and the shop's buy page opens.
void TryOnShopPosition(Inst* inst, const Item* item) {
  ui::uiShopAccessoriser_s* const shop = inst->accessoryShop;
  if (shop == nullptr) {
    return;
  }
  avatar::avatarInst_s* const viewerAvatar = ui::uiAccessoryAvatarViewerGetAvatar(shop->viewer);
  const int32_t tag = pinataactor::pinataactorAccessoryGetAccessoryInPos(&PinataActorOf(viewerAvatar)->accessoryWorkspace, static_cast<int32_t>(item->pos), &shop->soldPos);
  shop->soldTag = tag;
  if (tag != kNoAccessory) {
    support::supportPinataMsg_Send_RemoveAccessory(ui::uiAccessoryAvatarViewerGetAvatar(shop->viewer), tag);
  }
  ui::ShopAccessoriser__BuyAccessory(inst->accessoryShop, 1);
}

// Action 64: an obstacle removal bought: paid, its player stat set on the host, the totem piece sent, the shop's
// budget entry cleared, and Lottie says the removal's phrase (mode 3).
void BuyObstacleRemoval(Inst* inst, const Item* item) {
  const uint32_t removal = item->pos;
  player::playerCreditsDebit(inst->player, ui::uiGameShopObstacleGetPrice(removal));
  if (!IsClient()) {
    support::supportPinataMsg_Send_SetClearPlayerStat(ui::uiGameShopObstacleGetStat(removal), 1);
  }
  support::supportPinataShopNetSync_meSendTotemPiece(item->pos, inst->shop);
  garden::gardenMain_s* const garden = garden::gardenMainGetGarden();
  *garden::gardenMainGetShopBudgetEntry(garden, inst->shop) = -1;
  CopyName(inst->firstPhrase, ui::uiGameShopObstacleGetPhrase(removal));
  entitySceneControlPinataSlotMachine_meSetMode(inst, 3);
}

// Action 54: whether the hunter's animal may be collected: one was fetched (else speech 46), the player can pay the
// hunter's fee (else 31), and the budget allows it (else 9). Returns the budget's answer.
int32_t CanCollectAnimal(Inst* inst) {
  if (ui::uiGameShopHunterHasFetchedAnimal() == 0) {
    Say(inst, 46);
    return 0;
  }
  int32_t animal = 0;
  uint32_t service = 0;
  ui::uiGameShopHunterGetFetchedAnimal(&animal, &service);
  const int32_t tag = animal;
  const int32_t cost = ui::uiGameShopHunterGetCost(service, tag);
  if (CanAfford(inst, cost) == 0) {
    Say(inst, 31);
    return 0;
  }
  const int32_t allowed = CanBuyFromShop(tag);
  if (allowed == 0) {
    Say(inst, 9);
  }
  return allowed;
}

// Action 57: whether the hunter may fetch a dragon: the garden's closest pinata of tag 32 (from the origin, no range,
// cleared search flags) can be fetched (else speech 47), and the budget allows it (else 9). Returns the budget's
// answer.
int32_t CanFetchDragon(Inst* inst) {
  garden::gardenMain_s* const garden = garden::gardenMainGetGarden();
  const ml::mlVec origin{0.0f, 0.0f, 0.0f};  // mlVecConstOrigin, 0x820EB760
  const scene::scenePinataSearchFlags_s flags{};  // 0x820DA08C
  avatar::avatarInst_s* const dragon = scene::scenePinataSearchFindClosestPinataTag(garden::gardenMainGetScene(garden), nullptr, &origin, kTagDragon, 0, nullptr, &flags, 0, 0.0f);
  const int32_t fetchable = dragon != nullptr ? support::supportPinataMsg_Send_CanHunterFetchDragon(dragon) : 0;
  if (fetchable == 0) {
    Say(inst, 47);
    return 0;
  }
  const int32_t allowed = CanBuyFromShop(kTagDragon);
  if (allowed == 0) {
    Say(inst, 9);
    return 0;
  }
  return allowed;
}

// Action 29: a received crate accepted: the crate log updated, the digital object forwarded to the friend chosen, the
// crate menu destroyed and forgotten, and the received crates shown again.
void AcceptCrate(Inst* inst, const Item* item) {
  support::supportPinataCrateUpdateLog(inst->crateName, 0);
  game::gameDigitalObjectsForward(item->pos, inst->crateXuid);
  DestroyCrateMenu(inst);
  avatar::avatarInst_s* const machine = inst->machine;
  inst->crateXuid = 0;
  inst->crateMenu = 0xFFFFFFFFu;
  inst->crateMessage[0] = 0;
  entity::entityAvatarPinataSlotMachine_meDisplayReceivedCrates(machine);
}

// Actions 30 and 34: the crate menu closed (its virtual +116) and the friend chosen forgotten.
void CloseCrateMenu(Inst* inst) {
  ui::uiXuiScene_s* const menu = static_cast<ui::uiXuiScene_s*>(ui::uiXuiSystemGetInstance(ui::uiSystemInstGetXuiSystem(), inst->crateMenu));
  ui::uiXuiSceneCloseVirtual(menu);
  inst->crateXuid = 0;
  inst->crateMessage[0] = 0;
}

// Action 31: the friends menu (scene 78) opened to give a gift crate, as meShowCrateSendMenu does for a gift.
void OpenGiftMenu(Inst* inst) {
  constexpr uint32_t kSceneFriends = 78;
  ui::uiFriendsMenuData_s data{};
  data.owner = inst;
  inst->crateXuid = 0;
  inst->crateMessage[0] = 0;
  data.unknown_00 = 0;
  data.hasContents = 0;
  data.finished = meCrateGiftMenuFinishedCallback;
  data.gift = 1;
  inst->crateMenu = ui::uiXuiSystemOpenScene(ui::uiSystemInstGetXuiSystem(), kSceneFriends, &data, ui::uiSystemInstGetUserIndex(), inst, 0, 0xFFFFFFFFu, 0, 0, 0, 0);
}

// Action 33: the crate sent to the friend chosen (with the name and message kept, the gift's value): a surprise crate
// (type 13) as tag 1 with its index, any other as its own tag with its colour (0 past 14). The menu is destroyed and
// forgotten, the crate paid for, the machine navigates back twice and Lottie says 20.
void SendCrate(Inst* inst, const Item* item) {
  constexpr int32_t kTypeSurpriseCrate = 13;
  constexpr uint32_t kKindCrateGift = 172;
  const uint32_t pos = item->pos;
  const bool surprise = item->type == kTypeSurpriseCrate;
  const int32_t tag = surprise ? 1 : item->tag;
  const uint32_t colour = surprise ? 0u : (pos > kAccessoryPosCount ? 0u : pos);
  const uint32_t index = surprise ? pos : 0u;
  support::supportPinataCrateSendInstantly(inst->gardenScene, 0, 0, 1, kKindCrateGift, 1, 0, tag, colour, 1, inst->crateMessage, inst->crateXuid, inst->crateName, inst->crateValue, index, 0, 0);
  DestroyCrateMenu(inst);
  inst->crateXuid = 0;
  inst->crateMessage[0] = 0;
  inst->crateMenu = 0xFFFFFFFFu;
  inst->crateName[0] = 0;
  const int32_t price = ItemPrice(inst, item);
  player::playerCreditsDebit(inst->player, price);
  entity::entityAvatarPinataSlotMachineNavigateBack(inst->machine);
  entity::entityAvatarPinataSlotMachineNavigateBack(inst->machine);
  Say(inst, 20);
}

// Action 37: the shop message box (scene 37) created once and its object kept.
void CreateMessageBox(Inst* inst) {
  constexpr uint32_t kSceneMessageBox = 37;
  if (inst->messageBox != nullptr) {
    return;
  }
  uint32_t created = 0;
  ui::uiXuiSceneCreateInit_s init{};
  init.owner = reinterpret_cast<obj::objInst_s*>(inst);
  init.data = nullptr;
  init.rendersToTexture = 0;
  init.parent = 0xFFFFFFFFu;
  ui::uiXuiSystem_s* const system = ui::uiSystemInstGetXuiSystem();
  init.user = static_cast<uint8_t>(ui::uiSystemInstGetUserIndex());
  const uint32_t handle = ui::uiXuiSystemCreateScene(system, kSceneMessageBox, &created, &init, 0, 0);
  inst->messageBox = SceneObject(system, handle, u"ShopMessageBox");
}

}  // namespace

// entitySceneControlPinataSlotMachine_meProcessAction(inst, action, item, confirmed): what the slot machine's ui asks
// for: an item shown, Lottie's animations and lines, the mode changes, whether an item may be bought and buying it,
// the pet shop's accessories, the crates sent and received, the hunter's services and the obstacle removals. Returns
// whether the action goes ahead (1 for most), 0 while a request waits for the host.
int32_t entitySceneControlPinataSlotMachine_meProcessAction(Inst* inst, uint32_t action, Item* item, int32_t confirmed) {
  if (inst->awaitingHost != 0) {
    return 0;
  }
  const bool yes = confirmed != 0;
  switch (action) {
    case 0:
    case 5:
    case 7:
      ShowItem(inst, item);
      return 1;
    case 1:
      LottieAnim(inst, 8, "slotmachinepull", nullptr);
      if (inst->mode == 25) {
        entitySceneControlPinataSlotMachine_meSetMode(inst, 26);
      }
      SetMachineAbilities(inst, 0);
      ShowItem(inst, item);
      return 1;
    case 2:
      SetMachineAbilities(inst, 1);
      ShowItem(inst, item);
      return 1;
    case 3: {
      if (inst->mode != 17) {
        entitySceneControlPinataSlotMachine_meSetMode(inst, 17);
      }
      ui::uiXuiScene_s* const box = inst->messageBox;
      if (box != nullptr) {
        ui::XuiClass_Scene__Close(box);
        inst->messageBox = nullptr;
      }
      return 1;
    }
    case 4:
      LottieAnim(inst, 6, "slotmachinehit", nullptr);
      return 1;
    case 6:
      LottieAnim(inst, 7, "slotmachinehit", nullptr);
      return 1;
    case 8:
    case 9:
      ui::uiSystemPinataPlayShortDownSfx(inst->base.scene);
      ShowItem(inst, item);
      return 1;
    case 10:
      meSpeechBubbleHide(inst);
      return 1;
    case 11:
      if (item->confirmed != 0) {
        entitySceneControlPinataSlotMachine_meSetMode(inst, 12);
      } else if (yes) {
        SetMachineAbilities(inst, 0);
        entitySceneControlPinataSlotMachine_meSetMode(inst, 10);
      } else {
        entitySceneControlPinataSlotMachine_meSetMode(inst, 9);
      }
      return 1;
    case 12:
      return CanBuyItem(inst, item);
    case 13: {
      const int32_t any = PlayerBalance(inst->player) != 0 ? 1 : 0;
      if (any == 0) {
        Say(inst, 31);
      }
      return any;
    }
    case 14: {
      const int32_t price = ItemPrice(inst, item);
      player::playerCreditsDebit(inst->player, price);
      return 1;
    }
    case 15:
      if (support::supportPinataCrateIsCrateInGarden(kTagLotteryTicket, TopGardenThreadId()) != 0) {
        Say(inst, 21);
        return 0;
      }
      if (CanBuyFromShop(kTagLotteryTicket) == 0) {
        Say(inst, 10);
        return 0;
      }
      return 1;
    case 16:
      if (support::meIsAnyCrateInGarden(TopGardenThreadId()) != 0) {
        Say(inst, 22);
        return 0;
      }
      if (CanBuyFromShop(kTagLotteryTicket) == 0) {
        Say(inst, 10);
      }
      return 1;
    case 18:
      if (yes) {
        SetMachineAbilities(inst, 0);
        entitySceneControlPinataSlotMachine_meSetMode(inst, 6);
      } else {
        entitySceneControlPinataSlotMachine_meSetMode(inst, 5);
      }
      return 1;
    case 24:
      entitySceneControlPinataSlotMachine_meSetMode(inst, 13);
      return 1;
    case 25:
      Say(inst, 17);
      return 1;
    case 26: {
      avatar::avatarInst_s* const machine = inst->machine;
      const Item* const selected = reinterpret_cast<const Item*>(entity::entityAvatarPinataSlotMachineGetSelectedItem(machine));
      game::gameDigitalObjectsReturnToSender(selected->pos);
      entity::entityAvatarPinataSlotMachine_meDisplayReceivedCrates(machine);
      return 1;
    }
    case 27:
      entitySceneControlPinataSlotMachine_meShowCrateSendMenu(inst, 0);
      return 1;
    case 28:
      Say(inst, 18);
      return 1;
    case 29:
      AcceptCrate(inst, item);
      return 1;
    case 30:
    case 34:
      CloseCrateMenu(inst);
      return 1;
    case 31:
      OpenGiftMenu(inst);
      return 1;
    case 32:
      Say(inst, 19);
      return 1;
    case 33:
      SendCrate(inst, item);
      return 1;
    case 35:
      inst->sale = 1;
      return 1;
    case 36:
      inst->sale = 0;
      return 1;
    case 37:
      CreateMessageBox(inst);
      return 1;
    case 39:
      entitySceneControlPinataSlotMachine_meSetMode(inst, 18);
      return 1;
    case 40:
      entitySceneControlPinataSlotMachine_meSetMode(inst, 22);
      return 1;
    case 41:
      return entitySceneControlPinataSlotMachine_meIsAccessoryPosOccupied(inst, item);
    case 42:
      return entitySceneControlPinataSlotMachine_meIsWearingAccessory(inst, item);
    case 43:
      Say(inst, 37);
      return 1;
    case 44:
      Say(inst, 38);
      return 1;
    case 45:
      Say(inst, 39);
      return 1;
    case 46:
      BuyColouredAccessory(inst, item);
      return 1;
    case 47:
      SellAccessory(inst, item);
      return 1;
    case 48:
      SwapAccessory(inst, item);
      return 1;
    case 49:
      CancelAccessory(inst, item);
      return 1;
    case 50: {
      const int32_t buy = PriceFromTag(inst, item->tag, 1, 0);
      const int32_t sell = PriceFromTag(inst, inst->accessoryShop->soldTag, 0, 0);
      int32_t cost = static_cast<int32_t>(static_cast<uint32_t>(buy) - static_cast<uint32_t>(sell));
      cost = std::max(cost, 0);
      const int32_t affordable = CanAfford(inst, cost);
      if (affordable == 0) {
        Say(inst, 44);
      }
      return affordable;
    }
    case 51:
      TryOnShopPosition(inst, item);
      return 1;
    case 52: {
      inst->hunterOut = 1;
      inst->hunterService = item->pos;
      return 1;
    }
    case 53: {
      constexpr uint32_t kSpeechFirstVisit = 6;
      inst->fetched = 1;
      inst->fetchedTag = item->tag;
      const int32_t index = meNextSpeechPhraseIndex(kSpeechFirstVisit);
      const char* const phrase = support::supportPinataSpeechphraseListGetPhrase(inst->lottieTag, index);
      CopyName(inst->firstPhrase, phrase);
      entitySceneControlPinataSlotMachine_meSetMode(inst, 3);
      return 1;
    }
    case 54:
      return CanCollectAnimal(inst);
    case 55:
      return ui::uiGameShopHunterHasFetchedAnimal();
    case 56: {
      const int32_t none = ui::uiGameShopHunterHasFetchedAnimal() == 0 ? 1 : 0;
      if (none == 0) {
        Say(inst, 45);
      }
      return none;
    }
    case 57:
      return CanFetchDragon(inst);
    case 58:
      entitySceneControlPinataSlotMachine_meSetMode(inst, 27);
      return 1;
    case 59:
      Say(inst, 30);
      return 1;
    case 60:
      ui::uiGameShopHunterClearFetchedAnimal();
      return 1;
    case 61:
      return static_cast<int32_t>(inst->bubbleStopped);
    case 62:
      entitySceneControlPinataSlotMachine_meSetMode(inst, 4);
      return 1;
    case 63:
      entitySceneControlPinataSlotMachine_meSetMode(inst, 3);
      return 1;
    case 64:
      BuyObstacleRemoval(inst, item);
      return 1;
    default:
      return 1;
  }
}
DETIP_NATIVE(sub_824027F8, entitySceneControlPinataSlotMachine_meProcessAction);

// ---------------------------------------------------------------------------------------------------------------------
// Construction and the rest
// ---------------------------------------------------------------------------------------------------------------------

namespace {

constexpr uint32_t kStatFirstTimeSpeechBase = 4644;  // + the first time speech: the player stat that it was heard
constexpr int32_t kShopTypeMarket = 8;
constexpr int32_t kSceneDessertDesert = 34;  // the market is in Dessert Desert
constexpr uint32_t kStatMarketOpen = 9190;
constexpr uint32_t kStatMarketVisited = 9191;
constexpr uint32_t kStatFreeLottery = 9222;
constexpr int32_t kTagLottery = 563;
constexpr int32_t kTagLottieDefault = 1830;

// Whether the top garden is Dessert Desert, the market's (scene type 34), and the player has it open but not yet visited it.
bool MarketFirstVisit() {
  const app::appScene_s* const scene = garden::gardenMainGetTopMostGardenScene();
  if (scene == nullptr) {
    return false;
  }
  uint32_t unit = 0;
  while (unit < kSceneUnits && app::appSceneWorkspaceGetUnitScene(unit) != scene) {
    ++unit;
  }
  if (unit == kSceneUnits || app::appSceneWorkspaceGetUnitType(unit) != kSceneDessertDesert) {
    return false;
  }
  if (support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatMarketOpen, player::playerInstGetCurrentPlayer()) == 0) {
    return false;
  }
  return support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatMarketVisited, player::playerInstGetCurrentPlayer()) == 0;
}

// The assistant's speech for the time of day: 1 before the shop opens, 3 after it closes, 2 between, in the original's
// order of comparisons with the garden's clock (seconds of the day).
uint32_t OpeningHoursSpeech(float time, float opens, float closes, float day) {
  bool early;
  if (opens < 0.0f) {
    early = !(time < 0.0f) || time < opens;
  } else {
    early = !(time < 0.0f) && time < opens;
  }
  if (early) {
    return 1;
  }
  if (closes > day) {
    if (!(time < closes)) {
      return 3;
    }
  } else if (time < closes) {
    return 2;
  }
  return !(time < day) ? 2u : 3u;
}

// A dressed animal's accessory reply finished: the accessoriser forgets the tag it showed (back to none, position 14)
// or its avatar takes it off.
void ForgetShownAccessory(Inst* inst, int32_t tag) {
  ui::uiShopAccessoriser_s* const shop = inst->accessoryShop;
  if (tag == shop->soldTag) {
    shop->soldTag = kNoAccessory;
    shop->soldPos = static_cast<int32_t>(kAccessoryPosCount);
  } else {
    support::supportPinataMsg_Send_RemoveAccessory(ui::uiAccessoryAvatarViewerGetAvatar(shop->viewer), tag);
  }
}

// A scene of the slot machine (the accessoriser or the message box) refreshed through its virtual +120 while it shows.
void RefreshOpenScene(ui::uiXuiScene_s* scene) {
  if (scene != nullptr && static_cast<uint32_t>(ui::uiXuiSceneGetState(scene)) < 3) {
    ui::uiXuiSceneHideVirtual(scene);
  }
}

// The message the hunter's fetched animal is announced with (objMsg 620): the animal's tag and the service.
struct MsgAnimalFetched_s {
  obj::objMsg_s header;
  int32_t animal;
  uint32_t service;
};

// entitySceneControlPinataSlotMachine_meInstConstruct(inst, params): the slot machine shop opened: its speech asset,
// the garden and its cursor's tool, the player, the opening hours, its pad (pushed as "Slotto McPad") and camera
// ("Slotto McCam", connected and viewed through), the shop's items and pricing, the machine's place, the prop and
// Lottie (her journal entry unlocked), the shop's state, the shop list cleared, the visit counted and the holds taken,
// the credits and its music. Then the first mode by how the shop was entered. Always 1. Retail quirk: with no garden
// scene the shop's items and rates are read from guest address 0 on; natively a garden has to be there.
int32_t entitySceneControlPinataSlotMachine_meInstConstruct(Inst* inst, const Params* params, [[maybe_unused]] int32_t fromStream) {
  constexpr uint32_t kPadKind = 4;
  constexpr uint32_t kCameraKind = 9;
  constexpr uint32_t kAmbientShopOpen = 6;
  CopyName(inst->speechAid, params->speechAid);
  inst->gardenScene = garden::gardenMainGetTopMostGardenScene();
  entity::scenecontrol::entitySceneControlPinataAmbientTuneSetEvent(kAmbientShopOpen);
  cursor::cursorInst_s* const cursor = GardenCursor(inst->gardenScene);
  const cursor::cursorTool_s* const tool = cursor::cursorInstGetToolSlot(cursor)->get();
  inst->cursorToolKind = tool != nullptr ? cursor::cursorToolGetKind(tool) : 8u;
  const cursor::cursorTool_s* const heldTool = cursor::cursorInstGetToolSlot(cursor)->get();
  inst->cursorToolExtra = heldTool != nullptr ? cursor::cursorToolGetExtra(heldTool) : 0u;
  inst->cursorReleased = 0;
  inst->player = player::playerInstGetCurrentPlayer();
  inst->closing = 0;
  inst->keepCursorTool = 0;
  inst->firstPhrase[0] = 0;
  inst->opens = params->opens;
  inst->closes = params->closes;
  inst->padWait = 0.0f;
  pad::padInfoInit(&inst->pad, kPadKind, 0);
  pad::padInfoSetUser(inst->pad, ui::uiSystemInstGetUserIndex());
  pad::padManagerPush(inst->pad, "Slotto McPad");
  cam::camVirtInit(&inst->camera, "Slotto McCam", kCameraKind);
  for (uint32_t i = 0; i < kSlotMachineCameraSettings; ++i) {
    inst->cameraSettings[i] = params->cameraSettings[i];
  }
  inst->camera.pos.x = inst->cameraSettings[0];
  inst->camera.pos.y = inst->cameraSettings[1];
  inst->camera.pos.z = inst->cameraSettings[2];
  inst->camera.rot.p = inst->cameraSettings[3];
  inst->camera.rot.y = inst->cameraSettings[4];
  inst->camera.rot.r = 0.0f;
  cam::camManConnect(0, &inst->camera);
  cam::camManSetCameraViewX(0, "Slotto McCam");
  const int32_t kind = params->shop;
  inst->shop = kind;
  const app::appScene_s* const scene = garden::gardenMainGetTopMostGardenScene();
  garden::gardenMain_s* const garden = scene != nullptr ? SceneGarden(scene) : nullptr;
  garden::gardenShopItems_s* const items = garden::gardenMainGetShopItems(garden, kind);
  // The garden's accessor hands the shop out by its item list, the shop's first field.
  ui::meUpdateItems(reinterpret_cast<garden::gardenShopUnit_s*>(items), kind);
  inst->items = items;
  inst->item = nullptr;
  inst->shopRate = garden::gardenMainGetShopRate(garden, kind);
  inst->machineFlags = garden::gardenMainGetShopFlags(garden, kind);
  inst->sellRate = garden::gardenMainGetShopSellRate(garden, kind);
  inst->machinePos = params->machinePos;
  inst->machineTurn = params->machineTurn;
  inst->machine = nullptr;
  inst->machineScale = params->machineScale;
  inst->machineSwitch = params->machineSwitch;
  inst->machineColour = params->machineColour;
  inst->machineTag = params->machineTag;
  const int32_t propTag = params->propTag;
  if (support::supportPinataTagIsUsable(propTag) != 0) {
    inst->propPos = params->propPos;
    inst->propTurn = params->propTurn;
    inst->propTag = propTag;
    inst->propScale = params->propScale;
  } else {
    inst->propPos = {};
    inst->propTag = 1;
    inst->propTurn = 0.0f;
    inst->propScale = 0.0f;
  }
  inst->prop = nullptr;
  inst->lottiePos = params->lottiePos;
  inst->lottieTurn = params->lottieTurn;
  inst->lottie = nullptr;
  inst->lottieScale = params->lottieScale;
  const int32_t lottieTag = params->lottieTag;
  inst->lottieTag = lottieTag;
  inst->unknown_220[0] = 0;
  support::supportPinataMsg_Send_JournalEntryUnlock(lottieTag);
  inst->bubble = nullptr;
  inst->crateMenu = 0xFFFFFFFFu;
  inst->bubbleStopped = 0;
  inst->accessoriesBought = 0;
  inst->triedOn = kNoAccessory;
  inst->fetched = 0;
  inst->bubbleOpened = 0;
  inst->hunterOut = 0;
  inst->dressed = nullptr;
  inst->accessoryShop = nullptr;
  inst->triedOnPos = kAccessoryPosCount;
  inst->awaitingHost = 0;
  inst->crateXuid = 0;
  inst->crateMessage[0] = 0;
  inst->sale = 0;
  inst->messageBox = nullptr;
  inst->hunterService = 2;
  inst->fetchedTag = 0;
  inst->pendingAction = kNoFirstTimeAction;
  inst->pendingData = nullptr;
  ds::dsList2_s* const list = cursor::cursorMarkerShopGetList(inst->shop);
  list->listSize = 0;
  list->top = list->base.get();
  ui::uiGameCanDoHoldCC();
  int32_t* const pause = app::appMainGetPauseDisable();
  int32_t* const noController = app::appMainGetNoControllerTestDisable();
  ++*pause;
  ++*noController;
  ui::uiGameShowCredits(0);
  inst->musicList = static_cast<const db::dbAudioCueList_s*>(asset::assetManOpen(params->musicAid));
  const uint32_t* const cue = db::dbAudioCueListGetRandomCueFromList(inst->musicList);
  const int32_t entry = *ui::uiShopBorderGetShortcut();
  inst->musicCue = cue;
  inst->mode = 0;
  inst->musicRef = -1;
  inst->active = 1;
  inst->ended = 0;
  if (entry == 0) {
    const bool unlocked = support::supportPinataMsg_Send_QueryPlayerStatForPlayer(static_cast<uint32_t>(inst->shop) + kStatShopUnlocked, player::playerInstGetCurrentPlayer()) != 0;
    entitySceneControlPinataSlotMachine_meSetMode(inst, unlocked ? 2 : 1);
    *cursor::cursorMarkerGetShopShortcut(cursor::cursorInstGetMarker(cursor)) = 0;
  } else if (entry == 1) {
    inst->mode = 19;
    *cursor::cursorMarkerGetShopShortcut(cursor::cursorInstGetMarker(cursor)) = 1;
  } else if (entry == 2) {
    inst->mode = 6;
    *cursor::cursorMarkerGetShopShortcut(cursor::cursorInstGetMarker(cursor)) = 1;
  }
  return 1;
}
DETIP_NATIVE(sub_82400888, entitySceneControlPinataSlotMachine_meInstConstruct);

// entitySceneControlPinataSlotMachine_meInstDestruct(inst): the shop closed: the garden cursor's marker forgets the
// shop and recoils and its default tool reopens, the phrase list is released, the machine, the prop and Lottie
// removed, the camera and pad let go; leaving the hunter's shop (7) with a fetched animal tells the hunter controller
// this box's key and the garden's controllers and the ui the animal fetched (620), unless it was a dragon (32). The
// service is left (unless closing), the holds dropped, the credits closed, the music unit closed and the ambient tune
// and the special offer reset.
void entitySceneControlPinataSlotMachine_meInstDestruct(Inst* inst) {
  constexpr uint32_t kMsgAnimalFetched = 620;
  constexpr int32_t kShopTypeHunter = 7;
  constexpr uint32_t kAmbientShopClosed = 7;
  cursor::cursorInst_s* const cursor = GardenCursor(garden::gardenMainGetTopMostGardenScene());
  if (cursor != nullptr) {
    cursor::cursorMarkerSetShopOwner(cursor::cursorInstGetMarker(cursor), nullptr);
    cursor::cursorMarkerRecoil(cursor::cursorInstGetMarker(cursor), 1, 1);
    cursor::cursorInstOpenToolEx(cursor, 0, 1, 1, nullptr, 0);
  }
  inst->gardenScene = nullptr;
  support::supportPinataSpeechphraseListRelease(inst->lottieTag);
  RemoveAvatar(inst->machine);
  avatar::avatarInst_s* const prop = inst->prop;
  inst->machine = nullptr;
  if (prop != nullptr) {
    RemoveAvatar(prop);
    inst->prop = nullptr;
  }
  RemoveAvatar(inst->lottie);
  inst->lottie = nullptr;
  inst->bubble = nullptr;
  inst->bubbleStopped = 0;
  cam::camManDisconnect(&inst->camera);
  if (inst->pad != nullptr) {
    pad::padManagerPop(inst->pad);
    inst->keepCursorTool = 0;
    pad::padInfoRelease(inst->pad);
    inst->pad = nullptr;
  }
  uint32_t how = 0;
  if (inst->shop == kShopTypeHunter && inst->fetched != 0) {
    if (inst->fetchedTag == kTagDragon) {
      how = 2;
    } else {
      const uint32_t key = LocalSessionKey();
      auto* const hunter = reinterpret_cast<entitySceneControlPinataHunterInst_s*>(support::supportPinataSceneGetHunterController());
      hunter->sentByPlayer = static_cast<uint8_t>(key);
      const uint32_t service = inst->hunterService;
      how = 1;
      const int32_t animal = inst->fetchedTag;
      const app::appScene_s* const gardenScene = garden::gardenMainGetScene(garden::gardenMainGetGarden());
      MsgAnimalFetched_s msg{};
      obj::objMsgInit(&msg.header, kMsgAnimalFetched);
      msg.animal = animal;
      msg.service = service;
      for (ds::dsLinkedListNode_s* link = app::appSceneGetControllers(gardenScene)->sentinel.nextPtr; link != nullptr;) {
        auto* const object = reinterpret_cast<scene::sceneControlObjInst_s*>(reinterpret_cast<uint8_t*>(link) - offsetof(scene::sceneControlObjInst_s, listNode));
        link = link->nextPtr;
        SendMsg(&object->objInstance, &msg.header);
      }
      ui::uiSystemMessageHandler(&msg);
    }
  }
  if (inst->closing == 0) {
    support::supportPinataServiceLeavingShop(inst->shop, LocalSessionKey(), how);
  }
  if (inst->active != 0) {
    ui::uiGameCanDoReleaseCC();
    int32_t* const pause = app::appMainGetPauseDisable();
    int32_t* const noController = app::appMainGetNoControllerTestDisable();
    --*pause;
    --*noController;
  }
  ui::uiGameCloseCredits();
  asset::assetManCloseData(inst->musicList);
  inst->musicList = nullptr;
  inst->musicCue = nullptr;
  entity::scenecontrol::entitySceneControlPinataAmbientTuneSetEvent(kAmbientShopClosed);
  *ui::uiGameShopGetOfferTag() = 0;
  *ui::uiGameShopGetOfferClass() = static_cast<int32_t>(kTagClassNone);
  *ui::uiGameShopGetOfferRate() = 1.0f;
  *ui::uiGameShopGetOfferClassRate() = 1.0f;
}
DETIP_NATIVE(sub_82400D70, entitySceneControlPinataSlotMachine_meInstDestruct);

// meSpawnSlotMachine(inst): the slot machine created at its place, told its owner and callback (meSlotMachineCallBack)
// and Lottie's tag, its abilities as the shop wants them (on while active), set up for the shop's items and kind, its
// model's switches and colour, its sale percentage and shop name shown, and Lottie's icon on its face; then it takes
// the focus.
void meSpawnSlotMachine(Inst* inst) {
  constexpr float kPercent = 100.0f;  // 0x8215C72C
  ml::mlRot_s rotation{0.0f, inst->machineTurn, 0.0f};
  avatar::avatarInst_s* const machine = spawn::spawn_supportPinataCreateGeneralEx(inst->base.scene, &inst->machinePos, &rotation, inst->machineTag, 0u, 3, inst->machineScale, 0.0f);
  inst->machine = machine;
  entity::entityAvatarPinataSlotMachineSetCallBack(machine, meSlotMachineCallBack, inst);
  entity::entityAvatarPinataSlotMachineSetShopkeeperTag(inst->machine, inst->lottieTag);
  SetMachineAbilities(inst, inst->active != 0 ? 1u : 0u);
  uint32_t first = 0;
  uint32_t second = 1;
  uint32_t third = 1;
  switch (inst->shop) {
    case 0:
      first = 1;
      break;
    case 2:
    case 3:
      second = 0;
      break;
    case 6:
    case 7:
    case 8:
      second = 0;
      third = 0;
      break;
    default:
      break;
  }
  // The shop's item list is a dsList2_s; the original leaves the scene in r8, which the machine never reads.
  entity::entityAvatarPinataSlotMachineSetItems(inst->machine, reinterpret_cast<ds::dsList2_s*>(inst->items.get()), first, second, third, 0u);
  model::modelInst_s* const model = inst->machine->_model.draw;
  if (model != nullptr) {
    uint8_t* const states = gl::glModelGetSwitchStates(model);
    *states = static_cast<uint8_t>((*states & ~0xCu) | (inst->machineSwitch << 2));
  }
  model::modelInst_s* const colourModel = inst->machine->_model.draw;
  if (colourModel != nullptr) {
    gl::glModelSetColourDisplacementInBaseTargetFormat(colourModel, 0, inst->machineColour & 0xFF, 1.0f);
  }
  model::modelInst_s* const flagModel = inst->machine->_model.draw;
  if (flagModel != nullptr) {
    uint8_t* const states = gl::glModelGetSwitchStates(flagModel);
    *states = static_cast<uint8_t>((*states & 0xFCu) | inst->machineFlags);
  }
  const float sale = (1.0f - inst->shopRate) * kPercent;
  ui::uiXuiHandle* const saleText = entity::entityAvatarPinataSlotMachineGetSaleText(inst->machine);
  char16_t* const buffer = ui::uiGetTextBuffer();
  gl::glStringUnicodePrintf(buffer, kTextBufferSize, u"%.0f%%", static_cast<double>(sale));
  ui::XuiTextElementSetText(saleText, buffer);
  const char* const shopName = kShopTypeNames[inst->shop];
  char textAid[kSlotMachineTextSize];
  game::gameAssetRefGetAidString("slotmachineLoctext", textAid);
  const char16_t* const text = ui::uiLocTextGetText(textAid, "slotmachine", shopName);
  ui::XuiTextElementSetText(entity::entityAvatarPinataSlotMachineGetShopNameText(inst->machine), text);
  stats::statsManagerUnit_s* const stats = stats::meLoadStats(inst->lottieTag);
  uint8_t iconAid[obj::kAidSize];
  stats::statsCommonGetIconAid(stats != nullptr ? stats->common.get() : nullptr, iconAid);
  avatar::avatarInst_s* const iconMachine = inst->machine;
  void* const texture = asset::assetManOpen_821D1CD0(iconAid);
  entity::entityAvatarPinataSlotMachineSetIconTexture(iconMachine, texture);
  gl::glModelTexOverrideReplaceTexture(entity::entityAvatarPinataSlotMachineGetIconOverride(iconMachine), texture, 0);
  --stats->refCount;
  meGiveFocusToSlotMachine(inst);
}
DETIP_NATIVE(sub_82402498, meSpawnSlotMachine);

// entitySceneControlPinataSlotMachine_meFirstTimeAction(inst, action, data): the first time the player does an action
// that has a first time speech (2 dressing an animal, 11 entering shop 5 or picking a kind 14 item, 18, 35, 45), the
// speech is said instead (its player stat set), the action kept to do afterwards and the machine held. Nonzero when
// it was said.
int32_t entitySceneControlPinataSlotMachine_meFirstTimeAction(Inst* inst, uint32_t action, void* data) {
  constexpr int32_t kModeDressing = 26;
  constexpr uint32_t kJuiceShowsAccessories = 0x800000;
  if (inst->pendingAction != kNoFirstTimeAction) {
    return 0;
  }
  uint32_t speech = 0;
  switch (action) {
    case 2: {
      if (inst->mode != kModeDressing) {
        return 0;
      }
      speech = 2;
      avatar::avatarInst_s* const dressed = inst->dressed;
      if (dressed != nullptr && (static_cast<const pinatajuice::pinatajuiceInst_s*>(dressed->_teamData.get())->props & kJuiceShowsAccessories) != 0) {
        meBailIfAvatarRemovedOrSmashed(inst, dressed);
      }
      break;
    }
    case 11:
      if (inst->shop == 5) {
        speech = 1;
      } else {
        const Item* const item = inst->item;
        if (item == nullptr || item->kind != 14) {
          return 0;
        }
        speech = 7;
      }
      break;
    case 18:
      speech = 5;
      break;
    case 35:
      speech = 4;
      break;
    case 45:
      speech = 3;
      break;
    default:
      return 0;
  }
  const uint32_t stat = speech + kStatFirstTimeSpeechBase;
  if (support::supportPinataMsg_Send_QueryPlayerStatForPlayer(stat, player::playerInstGetCurrentPlayer()) != 0) {
    return 0;
  }
  support::supportPinataMsg_Send_SetClearPlayerStat(stat, 1);
  inst->pendingAction = static_cast<int32_t>(action);
  inst->pendingData = data;
  entitySceneControlPinataSlotMachine_meSpeechbubbleSetFirstTimeSpeech(inst, speech);
  SetMachineAbilities(inst, 0);
  return 1;
}
DETIP_NATIVE(sub_82403F90, entitySceneControlPinataSlotMachine_meFirstTimeAction);

// entitySceneControlPinataSlotMachine_meGetAssistantSpeech(inst, speech, outFirst, outSecond): the next phrase of a
// speech from Lottie's phrase list; speeches 4, 5, 11, 14, 28 and 36 report 1 and 1 (else 0 and 0). The default
// Lottie (1830) says speech 5 as 16 and 11 as 15 one time in three. Retail quirk: a tag with no phrase list reads its
// list through guest address 0; natively it has to have one.
pinataactor::pinataactorSpeechPhrase_s* entitySceneControlPinataSlotMachine_meGetAssistantSpeech(Inst* inst, uint32_t speech, uint32_t* outFirst, uint32_t* outSecond) {
  uint32_t first = 0;
  uint32_t second = 0;
  switch (speech) {
    case 4:
    case 5:
    case 11:
    case 14:
    case 28:
    case 36:
      second = 1;
      first = 1;
      break;
    default:
      break;
  }
  if (outFirst != nullptr) {
    *outFirst = first;
  }
  if (outSecond != nullptr) {
    *outSecond = second;
  }
  uint32_t said = speech;
  if (inst->lottieTag == kTagLottieDefault && (speech == 5 || speech == 11)) {
    const float unit = actor::RandomUnit();
    if (static_cast<int32_t>(unit * 3.0f) == 0) {
      said = speech == 5 ? 16u : 15u;
    }
  }
  const int32_t index = meNextSpeechPhraseIndex(said);
  return pinataactor::pinataactorSpeechPhraseInit(PhraseAid(PhraseListOf(inst->lottieTag), index));
}
DETIP_NATIVE(sub_82404E50, entitySceneControlPinataSlotMachine_meGetAssistantSpeech);

// entitySceneControlPinataSlotMachine_meGetItemPriceFromTag(inst, tag, buying, withLottery): a tag's price: the
// stats' price times the buying (or the shop's selling) rate, the shop's rate and the sale rate, plus the lottery
// ticket's when asked; at least 1, rounded. Free (0) for a class 43 item at the market on the first visit and for the
// lottery ticket (563) when it is free.
int32_t entitySceneControlPinataSlotMachine_meGetItemPriceFromTag(Inst* inst, int32_t tag, int32_t buying, int32_t withLottery) {
  constexpr int32_t kClassMarketItem = 43;
  const int32_t tagClass = support::supportPinataTagClassify(tag);
  if (tagClass == kClassMarketItem && inst->shop == kShopTypeMarket && MarketFirstVisit()) {
    return 0;
  }
  if (tag == kTagLottery && support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatFreeLottery, player::playerInstGetCurrentPlayer()) != 0) {
    return 0;
  }
  stats::statsManagerUnit_s* const stats = stats::meLoadStats(tag);
  const stats::statsCommon_s* const data = stats != nullptr ? stats->common.get() : nullptr;
  const float basePrice = static_cast<float>(stats::statsCommonGetShopPrice(data));
  const float rate = buying != 0 ? stats::statsCommonGetShopBuyRate(data) : inst->sellRate;
  const float rated = rate * basePrice;
  const float saleRate = meGetSaleRate(tag, inst->lottieTag);
  float price = saleRate * (inst->shopRate * rated);
  if (withLottery != 0) {
    const int32_t lottery = entitySceneControlPinataSlotMachine_meGetItemPriceFromTag(inst, kTagLotteryTicket, buying, 0);
    price += static_cast<float>(lottery);
  }
  if (!(price > 0.0f)) {
    price = 1.0f;
  }
  --stats->refCount;
  return static_cast<int32_t>(price + 0.5f);
}
DETIP_NATIVE(sub_82405368, entitySceneControlPinataSlotMachine_meGetItemPriceFromTag);

// entitySceneControlPinataSlotMachine_meSpeechBubbleFinishedCallBack and _meSpeechBubbleCanFinishCallBack as the ui's
// callback types: the text control's (done, may finish) and the scene's (closed), which the original both points at
// meSpeechBubbleFinishedCallBack.
void FinishedCallBack(void* owner, int32_t reason) {
  entitySceneControlPinataSlotMachine_meSpeechBubbleFinishedCallBack(static_cast<Inst*>(owner), reason);
}

void ClosedCallBack(void* owner, uint32_t result) {
  entitySceneControlPinataSlotMachine_meSpeechBubbleFinishedCallBack(static_cast<Inst*>(owner), static_cast<int32_t>(result));
}

int32_t CanFinishCallBack(void* owner) {
  return entitySceneControlPinataSlotMachine_meSpeechBubbleCanFinishCallBack(static_cast<Inst*>(owner));
}

// entitySceneControlPinataSlotMachine_meCreateSpeechBubble(inst): the speech bubble scene (70) opened with Lottie's
// greeting: the bubble's settings from the shop's speech asset (its first 16 bytes, a raw asset record), its callbacks
// (finished, can finish, closed), the greeting for the mode (the market's first visit, the opening hours, none in modes
// 6 and 19, which create the scene without opening it), then placed at the screen's bottom right corner with its four
// transition properties set. Its init block is the speech bubble scene's own (SpeechBubbleInit_s); the shop fills its
// words at the guest offsets +0x08 to +0x18 (the text control's), +0x20 to +0x40 and +0x50 to +0x70. The bounds,
// position and properties are the scene's element's (its handle at +4), not its handle manager id (+0x178).
void entitySceneControlPinataSlotMachine_meCreateSpeechBubble(Inst* inst) {
  constexpr uint32_t kSceneSpeechBubble = 70;
  constexpr uint32_t kSpeechMarketWelcome = 50;
  constexpr float kSecondsPerDay = 86400.0f;  // 0x821611B0
  constexpr float kScreenWidth = 1280.0f;     // 0x82161B58
  constexpr float kScreenHeight = 720.0f;     // 0x821614C0
  constexpr uint32_t kSpeechSettingsSize = 16;
  ui::uiXuiSystem_s* const system = ui::uiSystemInstGetXuiSystem();
  ui::SpeechBubbleInit_s bubble{};
  bubble.control.finishedOwner = inst;
  bubble.control.canFinishOwner = inst;
  bubble.finishedContext = inst;
  bubble.followTalker = 1;
  bubble.control.finished = FinishedCallBack;
  bubble.pointAtTalker = 1;
  bubble.timelineFrame = -1;
  bubble.control.canFinish = CanFinishCallBack;
  bubble.finished = ClosedCallBack;
  const void* const speechAsset = asset::assetManOpen(inst->speechAid);
  std::memcpy(bubble.params, speechAsset, kSpeechSettingsSize);
  bubble.hasParams = 1;
  asset::assetManCloseData(speechAsset);
  bool speaks = true;
  uint32_t stopped = 0;
  pinataactor::pinataactorSpeechPhrase_s* phrase = nullptr;
  bool chosen = false;
  if (inst->shop == kShopTypeMarket && MarketFirstVisit()) {
    const int32_t mode = inst->mode;
    if (mode > 0 && mode <= 2) {
      phrase = entitySceneControlPinataSlotMachine_meGetAssistantSpeech(inst, kSpeechMarketWelcome, &stopped, nullptr);
      chosen = phrase != nullptr;
    }
  }
  if (!chosen) {
    switch (static_cast<uint32_t>(inst->mode)) {
      case 1:
        phrase = entitySceneControlPinataSlotMachine_meGetAssistantSpeech(inst, 0, &stopped, nullptr);
        break;
      case 2:
      case 25:
      case 26: {
        const float opens = inst->opens * kSecondsPerDay;
        const float time = garden::gardenMainGetTimeSecs(SceneGarden(inst->gardenScene));
        const float closes = inst->closes * kSecondsPerDay;
        phrase = entitySceneControlPinataSlotMachine_meGetAssistantSpeech(inst, OpeningHoursSpeech(time, opens, closes, kSecondsPerDay), &stopped, nullptr);
        break;
      }
      case 6:
      case 19:
        speaks = false;
        bubble.control.text = kSilentText;
        break;
      default:
        break;
    }
  }
  if (speaks && bubble.control.text == nullptr) {
    const char16_t* const text = PhraseText(phrase);
    bubble.control.text = text != nullptr ? text : kMissingShopkeeperText;
  }
  bubble.phrase = phrase;
  bubble.handleStopTalking = 1;
  bubble.canGetFocus = stopped;
  inst->bubbleStopped = stopped;
  bubble.talker = inst->lottie;
  uint32_t handle = 0;
  if (speaks) {
    handle = ui::uiXuiSystemOpenScene(system, kSceneSpeechBubble, &bubble, ui::uiSystemInstGetUserIndex(), inst, 0, 0xFFFFFFFFu, 0, 0, 0, 0);
    inst->bubbleOpened = 1;
  } else {
    ui::uiXuiSceneCreateInit_s init{};
    init.parent = 0xFFFFFFFFu;
    init.user = static_cast<uint8_t>(ui::uiSystemInstGetUserIndex());
    init.rendersToTexture = 0;
    init.owner = reinterpret_cast<obj::objInst_s*>(inst);
    init.data = &bubble;
    uint32_t created = 0;
    handle = ui::uiXuiSystemCreateScene(system, kSceneSpeechBubble, &created, &init, 0, 0);
  }
  const uint32_t object = ui::uiXuiHandleManagerGetObj(ui::uiXuiSystemGetHandleManager(system), handle);
  inst->bubble = reinterpret_cast<ui::uiXuiScene_s*>(mateminigame::SpeechBubble__GetObjectFromHandle(object));
  ui::uiXuiScene_s* const speechBubble = inst->bubble;
  float width = 0.0f;
  float height = 0.0f;
  ui::XuiElementGetBounds(speechBubble->handle, &width, &height);
  const float boundsWidth = width;
  const float boundsHeight = height;
  ml::mlVec position;
  ui::uiXuiScene_s* const placed = inst->bubble;
  position.x = kScreenWidth - boundsWidth;
  position.y = kScreenHeight - boundsHeight;
  position.z = 0.0f;
  ui::uiXuiElementSetPosition(placed->handle, &position);
  ui::uiXuiScene_s* const scene = inst->bubble;
  ui::XuiClass_Scene___MeSetProperty(scene, scene->handle, u"TransTo", u"trans_to_speechbubble1");
  ui::XuiClass_Scene___MeSetProperty(scene, scene->handle, u"TransBackTo", u"trans_to_speechbubble1");
  ui::XuiClass_Scene___MeSetProperty(scene, scene->handle, u"TransFrom", u"trans_from_speechbubble1");
  ui::XuiClass_Scene___MeSetProperty(scene, scene->handle, u"TransBackFrom", u"trans_from_speechbubble1");
}
DETIP_NATIVE(sub_82405598, entitySceneControlPinataSlotMachine_meCreateSpeechBubble);

}  // namespace

// entitySceneControlPinataSlotMachine_meSpeechBubbleFinishedCallBack(inst, reason): the speech bubble closed (not
// while closing or ended): hidden; a skip (2) forgets a fetched animal; a first time speech's action is done now
// (unless skipped) and the machine unheld; otherwise the mode the speech led to follows, a skip going to the item list
// (17, dressing again with an animal). The machine is then told the speech ended (61) and, unless its callback took
// it, moves on.
void entitySceneControlPinataSlotMachine_meSpeechBubbleFinishedCallBack(Inst* inst, int32_t reason) {
  constexpr int32_t kReasonSkipped = 2;
  constexpr uint32_t kMachineEventSpeechDone = 61;
  constexpr int32_t kModeItems = 17;
  constexpr int32_t kModeDressing = 26;
  if (inst->closing != 0 || inst->ended != 0) {
    return;
  }
  inst->bubbleStopped = 0;
  meSpeechBubbleHide(inst);
  const bool skipped = reason == kReasonSkipped;
  if (skipped) {
    inst->fetched = 0;
    inst->fetchedTag = 0;
  }
  if (inst->pendingAction < kNoFirstTimeAction) {
    SetMachineAbilities(inst, 1);
    if (!skipped) {
      entitySceneControlPinataSlotMachine_meProcessAction(inst, static_cast<uint32_t>(inst->pendingAction), static_cast<Item*>(inst->pendingData.get()), 1);
    }
    inst->pendingData = nullptr;
    inst->pendingAction = kNoFirstTimeAction;
  } else if (skipped) {
    entitySceneControlPinataSlotMachine_meSetMode(inst, kModeItems);
    if (inst->dressed != nullptr) {
      inst->mode = kModeDressing;
    }
  } else {
    int32_t next = 0;
    switch (static_cast<uint32_t>(inst->mode)) {
      case 1:
      case 2:
      case 7:
      case 8:
      case 11:
      case 12:
      case 15:
      case 16:
      case 24:
      case 29:
        next = kModeItems;
        break;
      case 3:
      case 4:
        meReturnToTheGarden(inst, inst->mode == 3 ? 1u : 0u);
        SpeechBubbleOf(inst->bubble)->finished = nullptr;
        break;
      case 5:
        next = 6;
        break;
      case 9:
        next = 10;
        break;
      case 13:
        next = 14;
        break;
      case 18:
        next = 19;
        break;
      case 22:
        next = 23;
        break;
      case 27:
        next = 28;
        break;
      default:
        break;
    }
    if (next != 0) {
      entitySceneControlPinataSlotMachine_meSetMode(inst, next);
    }
  }
  avatar::avatarInst_s* const machine = inst->machine;
  if (entity::entityAvatarPinataSlotMachineGetAbilitiesHeld(machine) == 0) {
    return;
  }
  const entity::entityAvatarPinataSlotMachineCallBack callBack = entity::entityAvatarPinataSlotMachineGetCallBack(machine);
  if (callBack == nullptr) {
    return;
  }
  if (callBack(machine, kMachineEventSpeechDone, nullptr, entity::entityAvatarPinataSlotMachineGetCallBackOwner(machine)) == 0) {
    entity::entityAvatarPinataSlotMachine_meUpdateSlotMachineAbilities(machine, entity::entityAvatarPinataSlotMachineGetHeldEnable(machine), entity::entityAvatarPinataSlotMachineGetHeldAbilityTable(machine));
  }
}
DETIP_NATIVE(sub_82405CD8, entitySceneControlPinataSlotMachine_meSpeechBubbleFinishedCallBack);

// entitySceneControlPinataSlotMachine_meSpeechBubbleSetSpeechPhrase(inst, phrase, waitForStick, holdAbility): the
// speech bubble says a phrase: the stick prompt shown and kept, the bubble's ability 84 set, the phrase before last
// released and the new one's "shopspeech" text shown; the bubble navigated to the first time, or shown again; the
// accessoriser and the message box refreshed.
void entitySceneControlPinataSlotMachine_meSpeechBubbleSetSpeechPhrase(Inst* inst, pinataactor::pinataactorSpeechPhrase_s* phrase, uint32_t waitForStick, uint32_t holdAbility) {
  constexpr uint32_t kAbilitySpeech = 84;
  ui::SpeechBubble_s* const bubble = SpeechBubbleOf(inst->bubble);
  bubble->base.scene.takesFocus = waitForStick;
  ui::SpeechBubble__SetLeftStickVisual(bubble, waitForStick);
  inst->bubbleStopped = waitForStick;
  ui::XuiClass_Scene_Pinata__ModifyAbility(&bubble->base, kAbilitySpeech, holdAbility);
  if (bubble->oldPhrase != nullptr) {
    pinataactor::pinataactorSpeechPhraseRelease(bubble->oldPhrase);
    bubble->oldPhrase = nullptr;
  }
  if (bubble->phrase != nullptr) {
    bubble->oldPhrase = bubble->phrase;
  }
  bubble->phrase = phrase;
  const char16_t* const text = PhraseText(phrase);
  ui::XuiClass_SpeechBubble__SetSpeechText(SpeechBubbleControl(inst->bubble), text != nullptr ? text : kMissingSpeechText);
  bubble->waitingToSpeak = 1;
  if (inst->bubbleOpened == 0) {
    ui::uiXuiSystem_s* const system = ui::uiSystemInstGetXuiSystem();
    ui::uiXuiSceneNavigateFirst(ui::uiXuiSystemGetRoot(system), inst->bubble->handle, ui::uiSystemInstGetUserIndex() & 0xFF);
    inst->bubbleOpened = 1;
  } else {
    ui::uiXuiScene_s* const scene = inst->bubble;
    const uint32_t state = static_cast<uint32_t>(ui::uiXuiSceneGetState(scene));
    if (state >= 3 && state <= 5) {
      ui::uiXuiSceneCloseVirtual(scene);
    } else if (state <= 2 && waitForStick != 0) {
      if (scene->id != ui::uiXuiSystemGetTopSceneHandle(ui::uiSystemInstGetXuiSystem())) {
        ui::XuiClass_Scene__OnOpenShow(scene);
      }
    }
  }
  RefreshOpenScene(AccessoryShopScene(inst));
  RefreshOpenScene(inst->messageBox);
}
DETIP_NATIVE(sub_82405F00, entitySceneControlPinataSlotMachine_meSpeechBubbleSetSpeechPhrase);

// entitySceneControlPinataSlotMachine_meTickPad(inst): the slot machine's pad while it can be played: after a quarter
// second's pause the left stick or the pad's direction buttons move the selection (left and right) or shunt the reels
// down (down) or up (up: when the machine is idle, asks nothing and the selection is below the first row, the row
// moves up one and the reels shunt).
void entitySceneControlPinataSlotMachine_meTickPad(Inst* inst) {
  constexpr float kRepeatSeconds = 0.25f;  // 0x8212F904
  constexpr uint32_t kPadRight = 8;
  constexpr uint32_t kPadLeft = 4;
  constexpr uint32_t kPadUp = 1;
  constexpr uint32_t kPadDown = 2;
  constexpr int32_t kMachineModeIdle = 1;         // the machine's kSlotMachineModeIdle
  constexpr uint32_t kMachineModeShuntDown = 3;   // kSlotMachineModeShuntDown
  avatar::avatarInst_s* const machine = inst->machine;
  if (*entity::entityAvatarPinataSlotMachineGetAbilities(machine) == 0) {
    inst->padWait = 0.0f;
    return;
  }
  const float wait = inst->padWait;
  if (wait > 0.0f) {
    inst->padWait = wait - SceneStep(inst->base.scene);
    return;
  }
  pad::padInfo_s* const pad = inst->pad;
  if (pad::padManagerIsActive(pad) == 0) {
    return;
  }
  const float* const sticks = pad::padInfoGetCurrentFrameSticks(pad);
  const float x = sticks[0];
  const float y = sticks[1];
  if (x > 0.0f || (pad::padInfoGetCurrentFrameButtons(pad) & kPadRight) != 0) {
    entity::entityAvatarPinataSlotMachineNavigateNext(machine, 1);
  } else if (x < 0.0f || (pad::padInfoGetCurrentFrameButtons(pad) & kPadLeft) != 0) {
    entity::entityAvatarPinataSlotMachineNavigateNext(machine, 0);
  } else if (y > 0.0f || (pad::padInfoGetCurrentFrameButtons(pad) & kPadUp) != 0) {
    uint32_t* const row = entity::entityAvatarPinataSlotMachineGetRow(machine);
    if (entity::entityAvatarPinataSlotMachineGetMode(machine) == kMachineModeIdle && *entity::entityAvatarPinataSlotMachineGetConfirming(machine) == 0 && *row * 4 + entity::entityAvatarPinataSlotMachineGetColumn(machine) >= 4) {
      --*row;
      entity::entityAvatarPinataSlotMachine_meSetSlotMachineMode(machine, kMachineModeShuntDown);
    }
  } else if (y < 0.0f || (pad::padInfoGetCurrentFrameButtons(pad) & kPadDown) != 0) {
    entity::entityAvatarPinataSlotMachineShuntReels(machine, 1);
  } else {
    return;
  }
  inst->padWait = kRepeatSeconds;
}
DETIP_NATIVE(sub_824062E0, entitySceneControlPinataSlotMachine_meTickPad);

// entitySceneControlPinataSlotMachine_meCreateSpeechPhraseIndexLookupTable(tag): for each of the 51 speeches the
// indices of its six phrases ("aid_misc_pinata_speechphrase_<species>_<speech name>") in Lottie's phrase list: the
// speech names numbered by phrase, or by phrase modulo 3 where the species has three, and speeches 0, 10 and 30 a
// single name. The last phrase picked starts at -1.
void entitySceneControlPinataSlotMachine_meCreateSpeechPhraseIndexLookupTable(int32_t tag) {
  char name[32];
  char aid[kSlotMachineTextSize];
  const uint32_t unsignedTag = static_cast<uint32_t>(tag);
  const uint32_t species = tag > 1836 ? unsignedTag - 1830 : unsignedTag - 1829;
  entitySceneControlPinataSlotMachineSpeechPhrases_s* const table = SpeechPhrases();
  for (uint32_t speech = 0; speech < kSlotMachineSpeeches; ++speech) {
    entitySceneControlPinataSlotMachineSpeechPhrases_s& entry = table[speech];
    for (uint32_t phrase = 0; phrase < kSlotMachineSpeechPhrases; ++phrase) {
      name[0] = 0;
      const char* const format = kSpeechNames[speech];
      bool single = false;
      bool byThirds = true;
      switch (speech) {
        case 0:
        case 10:
        case 30:
          single = true;
          break;
        case 1:
        case 2:
        case 3:
        case 4:
          byThirds = tag == 1832 || tag == 1837;
          break;
        case 5:
          byThirds = unsignedTag - 1831 <= 7 && (unsignedTag - 1831 <= 1 || unsignedTag - 1831 >= 6);
          break;
        case 6: {
          const uint32_t index = unsignedTag - 1831;
          byThirds = index <= 8 && (index == 0 || index == 1 || index == 4 || index == 6 || index == 8);
          break;
        }
        case 11:
        case 12:
          byThirds = tag != kTagLottieDefault;
          break;
        case 28:
        case 33:
          byThirds = tag != 1838;
          break;
        default:
          break;
      }
      if (single) {
        CopyName(name, format);
      } else {
        libcmt::sprintf_s(name, sizeof(name), format, byThirds ? phrase % 3 : phrase);
      }
      asset::assetIdPrintf(aid, "aid_misc_pinata_speechphrase_%hs_%hs", kSpeciesSpeechNames[species], name);
      entry.phrases[phrase] = asset::assetIdArraySearchI(PhraseListOf(tag), aid);
    }
    entry.last = -1;
  }
}
DETIP_NATIVE(sub_82406628, entitySceneControlPinataSlotMachine_meCreateSpeechPhraseIndexLookupTable);

// entitySceneControlPinataSlotMachineHandleAccessoryReply(inst, kind, done, available): the host's reply to an
// accessory request (while one waits): when it failed the assistant says so (speech 10) unless still available, and
// the accessory tried on comes back; done, a bought one (0) is paid for and counted, a sold one (1) taken off the
// animal, a swap (2) paid for with the old accessory taken off; the machine is playable again. The guest's
// pinataactorAccessoryRemove takes a third argument (1 here) the native version has no use for.
void entitySceneControlPinataSlotMachineHandleAccessoryReply(Inst* inst, uint32_t kind, int32_t done, int32_t available) {
  constexpr uint32_t kSpeechAccessoryFailed = 10;
  if (inst->awaitingHost == 0) {
    return;
  }
  *entity::entityAvatarPinataSlotMachineGetAwaitingHost(inst->machine) = 0;
  inst->awaitingHost = 0;
  if (done == 0) {
    if (available == 0) {
      entitySceneControlPinataSlotMachine_meSpeechBubbleSetAssistantSpeech(inst, kSpeechAccessoryFailed);
      inst->triedOn = inst->undoTag;
      inst->triedOnPos = inst->undoPos;
      return;
    }
  } else if (kind == 0) {
    ui::ShopAccessoriser__SellAccessory(inst->accessoryShop, inst->undoTag, inst->undoPos);
    ui::ShopAccessoriser__MeUpdateCounter(inst->accessoryShop, inst->dressed);
    meFinishBuyingAccessory(inst, inst->requestPrice);
  } else if (kind == 1) {
    pinataactor::pinataactorAccessoryRemove(inst->dressed, inst->undoTag);
    ForgetShownAccessory(inst, inst->undoTag);
    ui::ShopAccessoriser__MeUpdateCounter(inst->accessoryShop, inst->dressed);
    entity::entityAvatarPinataSlotMachineInitAccessoryList(inst->machine);
  } else if (kind == 2) {
    const int32_t price = inst->requestPrice;
    if (price > 0) {
      player::playerCreditsDebit(player::playerInstGetCurrentPlayer(), price);
    }
    ForgetShownAccessory(inst, inst->swapOldTag);
    ui::ShopAccessoriser__SellAccessory(inst->accessoryShop, inst->swapTag, 0);
    ui::uiShopAccessoriser_s* const shop = inst->accessoryShop;
    if (shop != nullptr) {
      ui::ShopAccessoriser__BuyAccessory(shop, 0);
    }
    entity::entityAvatarPinataSlotMachineListAccessories(inst->machine, inst->dressed->_pinata.tag);
  }
  entity::_entityAvatarPinataSlotMachineSetSlotMachineAbilities(inst->machine, 1);
}
DETIP_NATIVE(sub_82406A98, entitySceneControlPinataSlotMachineHandleAccessoryReply);

// entitySceneControlPinataSlotMachineClassFuncGet(): the class table, filled on the first call: the scene controller's
// functions, then the class's own (its size, constructor, destructor and messages, its tick, an empty draw and the
// scene's pre tiling pass at +0xB4).
obj::objFunc_s* entitySceneControlPinataSlotMachineClassFuncGet() {
  return SceneControlClassFuncGet(ClassTable(), [](scene::sceneControlObjFunc_s& funcs) {
    funcs.__objFunc.getSize = meGetSize;
    funcs.__objFunc.constructor = ConstructSlot<entitySceneControlPinataSlotMachine_meInstConstruct>;
    funcs.__objFunc.destructor = DestructSlot<entitySceneControlPinataSlotMachine_meInstDestruct>;
    funcs.__objFunc.message = MessageSlot<entitySceneControlPinataSlotMachine_meInstMessage>;
    funcs.tick = TickSlot<meInstTick>;
    funcs.draw = NullDraw;
    funcs.unknown_B4 = TickSlot<meInstPreTilingDraw>;
  });
}
DETIP_NATIVE(sub_824007E8, entitySceneControlPinataSlotMachineClassFuncGet);

// The slot machine's getter handed to the class table (native only). The class saves nothing of its own.
void entitySceneControlPinataSlotMachineInstall() {
  obj::objDefSetClassFuncGet(kDefIdPinataSlotMachine, entitySceneControlPinataSlotMachineClassFuncGet);
}

}  // namespace detip::native::entity::scenecontrol
