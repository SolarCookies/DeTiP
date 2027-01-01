// entity_avatar_pinata_slotmachine_class, native: the slot machine's class: its sizes and function table, its
// construction and destruction, its tick and its messages (the menu's ability actions among them).

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/anim/anim.h"
#include "game/anim/anim_types.h"
#include "game/avatar/avatar.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_slotmachine/entity_avatar_pinata_slotmachine_support.h"
#include "game/obj/obj.h"
#include "game/support/support_pinata_msg_types.h"

namespace detip::native::entity {

using namespace slotmachine;

namespace {

constexpr int32_t kDefIdSlotMachine = 51;  // objDefId_e of the class

constexpr uint32_t kMsgAnimEvent = 11;
constexpr uint32_t kMsgAvatarRemoved = 160;     // +4 the avatar
constexpr uint32_t kMsgBegin = 163;
constexpr uint32_t kMsgAbilityAction = 295;     // +4 the action, +12 set when handled
constexpr uint16_t kAnimEventReelsStopped = 55;
constexpr uint32_t kActionNone = 220;
constexpr uint32_t kSceneReels = 44;
constexpr uint32_t kSceneSoldOut = 45;
constexpr uint32_t kListStep = 12;              // the lists grow by twelve items
constexpr int32_t kDisplayTypeDefault = 1;
constexpr int32_t kPositionDefault = 13;
constexpr int32_t kActivityOff = 18;            // a display type that turns both activities off

// The slot machine's animation (its anim table's "sale", 0x8212E5F0) and the parameters it starts with.
constexpr const char* kAnimName = "sale";
constexpr uint32_t kSaleStream = 1;
constexpr uint32_t kMixerStreams = 3;

// The machine whose menu runs (g_entityAvatarPinataSlotMachineCurrent, 0x83DBDA80): 1 while a machine is made, 0 once it
// is destroyed. Native only: the guest's static.
int32_t gCurrent = 0;

void Tick(avatarInst_s* machine) {
  entityAvatarPinataSlotMachine_meInstTick(machine);
}

// The two xui scenes of the machine opened as it begins: the reels' cursor (enabled as the abilities are, its texture
// on the reel cursor's override) and the selected class's sold out icon.
void OpenReelScenes(avatarInst_s* machine) {
  Inst* part = SlotMachineOf(machine);
  ui::uiXuiSystem_s* xui = ui::uiSystemInstGetXuiSystem();
  void* reels = OpenSceneElement(machine, xui, kSceneReels, u"SlotMachineCursor");  // 0x8212E4E4
  part->cursor = reels;
  XuiControlSetEnable(ui::uiXuiObjectGetHandle(reels), part->enabled);
  gl::glModelTexOverrideReplaceTexture(part->cursorOverride, ui::uiSlotMachineSceneGetTexture(part->cursor), 0u);
  part->soldOut = OpenSceneElement(machine, xui, kSceneSoldOut, u"SlotMachineSoldOut");  // 0x8212E508
}

// The confirmation of a purchase kind (46, 47 or 48) started and checked out at once.
void ConfirmNow(avatarInst_s* machine, uint32_t kind) {
  Inst* part = SlotMachineOf(machine);
  part->confirmA = kind;
  part->confirmB = kQueryNone;
  part->confirming = 1u;
  entityAvatarPinataSlotMachine_meConfirmedCheckout(machine);
}

// Action 165: on the positions list, gift slot 1 shows the players; otherwise the accessories are listed from the start
// (the owner told with query 35). On the items list the owner is told (query 31).
void ShowPlayersOrAccessories(avatarInst_s* machine) {
  constexpr uint32_t kGiftSlotCrates = 1;
  Inst* part = SlotMachineOf(machine);
  const int32_t list = part->list;
  if (list == 1) {
    if (GiftSlot() == kGiftSlotCrates) {
      entityAvatarPinataSlotMachine_meDisplayPlayers(machine);
      return;
    }
    part->notifyBack = 1u;
    part->savedPosition = -1;
    part->savedItem = -1;
    part->savedItemOffset = 0;
    if (entityAvatarPinataSlotMachineListAccessories(machine, 1) != 0) {
      Query(machine, 35u, nullptr, 0u);
    }
  } else if (list == 2) {
    NotifySelected(machine, 31u);
  }
}

// The ability action of a message: the owner told or asked (by its query ids), the selection chosen, the menu moved
// back, a purchase confirmed or cancelled. Returns false for an action the machine does not handle.
bool DoAbilityAction(avatarInst_s* machine, uint32_t action) {
  Inst* part = SlotMachineOf(machine);
  switch (action) {
    case 2:
      NotifySelected(machine, 17u);
      return true;
    case 3:
    case 4:
    case 7:
    case 123:
    case 150:
      entityAvatarPinataSlotMachineSelectItem(machine);
      return true;
    case 9:
      Query(machine, 18u, nullptr, 0u);
      return true;
    case 10:
      NotifySelected(machine, 53u);
      return true;
    case 16:
      entityAvatarPinataSlotMachine_meAskUserToConfirm(machine, 59u, 60u, kQueryNone);
      return true;
    case 25:
      Query(machine, 62u, nullptr, 0u);
      return true;
    case 80:
      NotifySelected(machine, 46u);
      _entityAvatarPinataSlotMachineSetSlotMachineAbilities(machine, 1u);
      return true;
    case 81:
    case 84:
      entityAvatarPinataSlotMachineNavigateBack(machine);
      return true;
    case 82:
      Query(machine, 63u, nullptr, 0u);
      return true;
    case 83:
      Query(machine, 58u, nullptr, 0u);
      _entityAvatarPinataSlotMachineSetSlotMachineAbilities(machine, 1u);
      return true;
    case 118:
      entityAvatarPinataSlotMachine_meConfirmedCheckout(machine);
      return true;
    case 119: {
      if (part->callBack != nullptr) {
        NotifySelected(machine, 10u);
        const int32_t pending = static_cast<int32_t>(part->confirmB);
        if (pending < static_cast<int32_t>(kQueryNone)) {
          void* owner = part->owner;
          Item* item = entityAvatarPinataSlotMachineGetSelectedItem(machine);
          entityAvatarPinataSlotMachineCallBack callBack = part->callBack;
          callBack(machine, static_cast<uint32_t>(pending), item, owner);
        }
      }
      part->confirming = 0u;
      part->confirmA = kQueryNone;
      part->confirmB = kQueryNone;
      _entityAvatarPinataSlotMachineSetSlotMachineAbilities(machine, 1u);
      return true;
    }
    case 124:
      entityAvatarPinataSlotMachine_meDisplayReceivedCrates(machine);
      Query(machine, 23u, nullptr, 0u);
      return true;
    case 125:
      NotifySelected(machine, 24u);
      return true;
    case 126:
      entityAvatarPinataSlotMachine_meAskUserToConfirm(machine, 25u, 26u, kQueryNone);
      return true;
    case 127:
      NotifySelected(machine, 27u);
      return true;
    case 139:
    case 140:
    case 141:
    case 142:
      Query(machine, action - 120u, nullptr, 0u);
      return true;
    case 151:
      NotifySelected(machine, 38u);
      return true;
    case 152:
    case 155:
      NotifySelected(machine, 39u);
      return true;
    case 161:
      NotifySelected(machine, 49u);
      return true;
    case 166:
      entityAvatarPinataSlotMachine_meInitAccessoryColourList(machine);
      return true;
    case 167:
      entityAvatarPinataSlotMachineInitAccessoryList(machine);
      return true;
    default:
      return false;
  }
}

}  // namespace

// The machine whose menu runs (native only: the guest's g_entityAvatarPinataSlotMachineCurrent, 0x83DBDA80).
int32_t* entityAvatarPinataSlotMachineGetCurrent() {
  return &gCurrent;
}

// entityAvatarPinataSlotMachine_meGetSize(sizeInfo): a machine's instance and parameter sizes (6072 and 1080 bytes on
// the guest).
void entityAvatarPinataSlotMachine_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = avatar_support::EntityInstanceSize<Inst>();
  sizeInfo->parameters = avatar_support::EntityParamsSize<entityAvatarPinataSlotMachineParams_s>();
}
DETIP_NATIVE(sub_82362128, entityAvatarPinataSlotMachine_meGetSize);

// entityAvatarPinataSlotMachineClassFuncGet(): the slot machine's function table, the pinata avatar's with the
// machine's own functions over it, filled on the first call (the init is inlined).
obj::objFunc_s* entityAvatarPinataSlotMachineClassFuncGet() {
  auto& table = avatar_support::ClassFuncs<Inst>();
  return avatar_support::ClassFuncGet(table, [&table] {
    pinataavatar::pinataavatarFunc_s* funcs = table.funcs;
    pinataavatar::pinataavatarClassFuncInit(funcs);
    obj::objFunc_s& objFuncs = funcs->avatar.objFunctions;
    objFuncs.getSize = entityAvatarPinataSlotMachine_meGetSize;
    objFuncs.constructor = avatar_support::ConstructSlot<entityAvatarPinataSlotMachine_meInstConstruct>;
    objFuncs.destructor = avatar_support::DestructSlot<entityAvatarPinataSlotMachine_meInstDestruct>;
    objFuncs.message = avatar_support::MessageSlot<entityAvatarPinataSlotMachine_meInstMessage>;
    funcs->avatar.tickX = Tick;
    funcs->avatar.draw = pinataavatar::pinataavatarInstDraw;  // j_pinataavatarInstDraw on the guest
  });
}
DETIP_NATIVE(sub_82362140, entityAvatarPinataSlotMachineClassFuncGet);

// entityAvatarPinataSlotMachine_meInstConstruct(machine, params, loading): the menu's state cleared (no selection, no
// confirmation, nothing loaded), it becomes the menu's machine, its three item lists made (twelve items at a time), its
// anim mixer made again with the slot machine's animation, its textures and display set up, and the idle mode.
// Returns 1.
uint32_t entityAvatarPinataSlotMachine_meInstConstruct(avatarInst_s* machine, const obj::objParams_s* params, [[maybe_unused]] int32_t loading) {
  Inst* part = SlotMachineOf(machine);
  part->enabled = 1u;
  part->displayType = kDisplayTypeDefault;
  part->accessoryColour = 1;
  part->source = nullptr;
  part->callBack = nullptr;
  part->position = kPositionDefault;
  part->row = 0xFFFFFFFFu;
  part->column = 0xFFFFFFFFu;
  part->list = 3;
  part->owner = nullptr;
  part->cursor = nullptr;
  part->savedPosition = -1;
  part->notifyBack = 0u;
  part->savedItem = -1;
  part->savedItemOffset = 0;
  std::memset(part->accessoryAid, 0, sizeof(part->accessoryAid));
  part->accessoryData = nullptr;
  part->accessoryState = 0;
  part->confirming = 0u;
  part->confirmA = kQueryNone;
  part->confirmB = kQueryNone;
  part->abilityTable = nullptr;
  part->busy = 0u;
  part->abilitiesHeld = 0u;
  gCurrent = 1;
  ds::dsList2ConstructX(&part->classes, static_cast<int32_t>(sizeof(Item)), kListStep, 0);
  ds::dsList2ConstructX(&part->positions, static_cast<int32_t>(sizeof(Item)), kListStep, 0);
  part->classIndex = 0xFFFFFFFFu;
  ds::dsList2ConstructX(&part->items, static_cast<int32_t>(sizeof(Item)), kListStep, 0);
  anim::animMixer_s* mixer = machine->_anim.mixer;
  if (mixer != nullptr) {
    anim::animMixerFree(mixer);
    machine->_anim.mixer = nullptr;
  }
  avatar::avatarAnimAllocMixer(machine, kMixerStreams);
  anim::animMixerStreamParams_s anim{};
  anim.playMode = 0u;
  std::memset(anim.eventTableAid, 0, sizeof(anim.eventTableAid));
  anim.dataPtr = nullptr;
  anim.anim = nullptr;
  anim.terminateMode = 64u;
  anim.events = nullptr;
  anim.blendMode = 33u;
  anim.duration = 0.0f;                 // 0x8215C724
  anim.startCycle = 0.0f;
  anim.fadeTime = 0.2f;                 // 0x820C92DC
  anim.influence = -10.0f;              // g_animMixerStreamDefaultInfluence, 0x82BF7BFC (read only)
  anim.tweenTime = 0.5f;                // 0x820CC70C
  const anim::animTableEntry_s* entry = avatar::avatarAnimTableGetAnimTableEntry(machine, kAnimName, nullptr);
  avatar::avatarAnimSetAnim(machine, kSaleStream, &anim, entry != nullptr ? entry->animName : nullptr);
  entityAvatarPinataSlotMachine_meInitTexturesAndOverrides(machine, params);
  entityAvatarPinataSlotMachine_meInitDisplay(machine);
  entityAvatarPinataSlotMachine_meSetSlotMachineMode(machine, kSlotMachineModeIdle);
  return 1;
}
DETIP_NATIVE(sub_823621D8, entityAvatarPinataSlotMachine_meInstConstruct);

// entityAvatarPinataSlotMachine_meInstDestruct(machine): its accessory let go, its three lists emptied and freed, its
// textures released, the menu's machine forgotten, and the gift display type's activities switched off.
void entityAvatarPinataSlotMachine_meInstDestruct(avatarInst_s* machine) {
  Inst* part = SlotMachineOf(machine);
  entityAvatarPinataSlotMachine_meKillAsyncAccessory(machine);
  for (ds::dsList2_s* list : {&part->classes, &part->positions, &part->items}) {
    EmptyList(list);
    if (list == &part->items) {
      part->unknown_17B0 = 0u;
    }
    ds::dsList2Destruct(list);
  }
  entityAvatarPinataSlotMachine_meKillTexturesAndOverrides(machine);
  gCurrent = 0;
  if (part->displayType == kDisplayGift) {
    meSetCurrentDisplayType(kActivityOff);
  }
}
DETIP_NATIVE(sub_82362390, entityAvatarPinataSlotMachine_meInstDestruct);

// entityAvatarPinataSlotMachine_meInstTick(machine): a spinning machine (modes 2 to 4) goes idle when its animation
// ends; its overrides and its 20 icons move on to the avatar's step time; then the pinata avatar's tick.
void entityAvatarPinataSlotMachine_meInstTick(avatarInst_s* machine) {
  Inst* part = SlotMachineOf(machine);
  const int32_t mode = part->mode;
  if (mode >= kSlotMachineModeShuntUp && mode <= kSlotMachineModeSpin && avatar::avatarAnimIsStreamAtEnd(machine, 0u) != 0) {
    entityAvatarPinataSlotMachine_meSetSlotMachineMode(machine, kSlotMachineModeIdle);
  }
  const float time = machine->_timer.secs;
  for (gl::glModelTexOverride_s* override : {part->titleOverride.get(), part->sectionOverride.get(), part->saleOverride.get(), part->priceOverride.get(), part->descriptionOverride.get(), part->faceOverride.get(), part->cursorOverride.get()}) {
    gl::glModelTexOverrideUpdate(override, time);
  }
  for (Icon& icon : part->icons) {
    gl::glModelTexOverrideUpdate(icon.override, time);
  }
  pinataavatar::pinataavatarInstTick(machine);
}
DETIP_NATIVE(sub_82362430, entityAvatarPinataSlotMachine_meInstTick);

// entityAvatarPinataSlotMachine_meInstMessage(machine, msg): the machine's messages: its scenes opened as it begins and
// forgotten when it is removed, the icons redrawn when the reels stop, and the ability actions of the menu (unless the
// machine is busy, and when the ability table's check for the action agrees), each marked handled. Everything then goes
// to the pinata avatar's handler, whose answer is returned (while busy, the machine as the original leaves it in r3,
// its guest address word).
uint32_t entityAvatarPinataSlotMachine_meInstMessage(avatarInst_s* machine, obj::objMsg_s* msg) {
  struct AvatarMsg {
    obj::objMsg_s head;
    Ptr<avatarInst_s> avatar;
  };
  Inst* part = SlotMachineOf(machine);
  switch (msg->id) {
    case kMsgAvatarRemoved:
      if (reinterpret_cast<const AvatarMsg*>(msg)->avatar.get() == machine) {
        part->cursor = nullptr;
        part->soldOut = nullptr;
      }
      return pinataavatar::_pinataavatarMessageHandler(machine, msg);
    case kMsgAnimEvent:
      if (reinterpret_cast<const support::supportPinataMsgAnimationEvent_s*>(msg)->event->eventId == kAnimEventReelsStopped) {
        entityAvatarPinataSlotMachine_meSelectionChangedHandler(machine, 1u);
      }
      return pinataavatar::_pinataavatarMessageHandler(machine, msg);
    case kMsgBegin:
      OpenReelScenes(machine);
      entityAvatarPinataSlotMachine_meSelectionChangedHandler(machine, 1u);
      return pinataavatar::_pinataavatarMessageHandler(machine, msg);
    case kMsgAbilityAction:
      break;
    default:
      return pinataavatar::_pinataavatarMessageHandler(machine, msg);
  }
  auto* abilityMsg = reinterpret_cast<support::supportPinataMsgAction_s*>(msg);
  const support::supportPinataActionExec_s* exec = abilityMsg->action;
  const uint32_t action = exec != nullptr ? exec->action : kActionNone;
  if (part->busy != 0) {
    abilityMsg->answer = 1u;
    return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(machine));
  }
  // A machine without a table reads its rows from guest address 0 on the guest (zeros); natively no row is read.
  const entityAvatarPinataSlotMachineAbilityTable_s* table = part->abilityTable;
  if (table != nullptr) {
    for (const entityAvatarPinataSlotMachineAbility_s& entry : table->abilities) {
      if (entry.action != static_cast<int32_t>(action)) {
        continue;
      }
      entityAvatarPinataSlotMachineCheck check = entry.allowed;
      if (check != nullptr) {
        Item* item = entityAvatarPinataSlotMachineGetSelectedItem(machine);
        if (check(machine, item, action) == 0) {
          abilityMsg->answer = 1u;
          return pinataavatar::_pinataavatarMessageHandler(machine, msg);
        }
      }
      break;
    }
  }
  switch (action) {
    case 162:
    case 163:
    case 164:
      ConfirmNow(machine, action - 116u);
      break;
    case 165:
      ShowPlayersOrAccessories(machine);
      break;
    default:
      if (!DoAbilityAction(machine, action)) {
        return pinataavatar::_pinataavatarMessageHandler(machine, msg);
      }
      break;
  }
  abilityMsg->answer = 1u;
  return pinataavatar::_pinataavatarMessageHandler(machine, msg);
}
DETIP_NATIVE(sub_823624F8, entityAvatarPinataSlotMachine_meInstMessage);

// The slot machine's class getter put on the native object factory (native only: the guest's class table has it from
// the start). Runs once before the first machine is made.
void entityAvatarPinataSlotMachineInstall() {
  obj::objDefSetClassFuncGet(kDefIdSlotMachine, entityAvatarPinataSlotMachineClassFuncGet);
}

}  // namespace detip::native::entity
