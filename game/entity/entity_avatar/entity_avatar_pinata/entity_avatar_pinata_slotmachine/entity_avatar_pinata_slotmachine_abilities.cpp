// entity_avatar_pinata_slotmachine_abilities, native: the slot machine's interface abilities (set from the table that
// fits the selection), its modes (idle, the reel moves and the spin, each with its animation) and its confirmations.

#include <cstdint>

#include "core/native.h"
#include "game/anim/anim_types.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_slotmachine/entity_avatar_pinata_slotmachine_support.h"
#include "game/obj/obj.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_types.h"

namespace detip::native::entity {

using namespace slotmachine;

namespace {

constexpr uint32_t kMsgActionQuery = 296;
constexpr uint32_t kActionGroupMenu = 3;
constexpr uint32_t kAbilityBack = 25;
constexpr uint32_t kAbilityExit = 82;
constexpr uint32_t kQueryHoldAbilities = 61;
constexpr uint32_t kQueryCheckout = 10;
constexpr uint32_t kNoQuestion = 65;

// The tables' offsets from 0x820E7FD0 (80 bytes a table): one per item type from +80, the special ones below.
constexpr int32_t kTableStep = 80;
constexpr int32_t kTableConfirm = -400;
constexpr int32_t kTableGiftSlot7 = -320;
constexpr int32_t kTableKind2 = -1520;
constexpr int32_t kTableKind30 = -1440;
constexpr int32_t kTableAccessoryClass = 2 * kTableStep;
constexpr int32_t kTableAccessoryPositions = -240;
constexpr int32_t kTableCrateItem = -1760;
constexpr int32_t kTableCrateClass = -640;
constexpr int32_t kTableCrateSlot = -1600;
constexpr int32_t kTableCrateOther = -1680;
constexpr int32_t kTableClassesBackItem = -160;
constexpr int32_t kTableClassesBackClass = -80;
constexpr int32_t kTableItemNoBack = 0;
constexpr int32_t kTableAccessoryNotLoaded = -1360;
constexpr int32_t kTableAccessoryColours = -480;
constexpr int32_t kTableAccessoryKept = -800;
constexpr int32_t kTableAccessoryNoColour = -1280;
constexpr int32_t kTableAccessoryNoSwap = -960;
constexpr int32_t kTableAccessorySwap = -1120;
constexpr uint32_t kGiftSlotHunter = 7;

constexpr float kFadeTime = 0.2f;                              // 0x820C92DC
constexpr float kTweenTime = 0.5f;                             // 0x820CC70C
constexpr float kInfluence = -10.0f;                           // g_animMixerStreamDefaultInfluence, 0x82BF7BFC (read only)
constexpr uint32_t kBlendMode = 33;
constexpr uint32_t kTerminateMode = 64;
constexpr uint32_t kReelStream = 2;
constexpr uint32_t kAidTextSize = 176;  // the original's frame room for the reel animation's name

// The reel moves: the hit or arm pull animation (by the display type's shortest name) and the animation of the move.
constexpr const char* kAnimHitFormat = "aid_anim_pinata_avatar_slotmachine_hit_%s";          // 0x8212E65C
constexpr const char* kAnimArmPullFormat = "aid_anim_pinata_avatar_slotmachine_armpull_%s";  // 0x8212E69C
constexpr const char* kAnimNudgeDown = "nudgedown";                                          // 0x8212E688
constexpr const char* kAnimNudgeUp = "nudgeup";                                              // 0x8212E694
constexpr const char* kAnimSpinReels = "spinreels";                                          // 0x8212E6CC

// The owner's notices of a mode left and entered.
constexpr uint32_t kQueryLeftShuntUp = 5;
constexpr uint32_t kQueryLeftShuntDown = 7;
constexpr uint32_t kQueryLeftSpin = 2;
constexpr uint32_t kQueryShuntUp = 4;
constexpr uint32_t kQueryShuntDown = 6;
constexpr uint32_t kQuerySpin = 1;

const entityAvatarPinataSlotMachineAbilityTable_s* Table(int32_t offset) {
  return entityAvatarPinataSlotMachineGetAbilityTable(offset);
}

// The table of an item type: one per type from +80.
const entityAvatarPinataSlotMachineAbilityTable_s* TypeTable(int32_t base, int32_t type) {
  return Table(base + type * kTableStep);
}

void UpdateAbilities(avatarInst_s* machine, uint32_t enable, const entityAvatarPinataSlotMachineAbilityTable_s* table) {
  entityAvatarPinataSlotMachine_meUpdateSlotMachineAbilities(machine, enable, table);
}

// Whether the accessory model of the item has a colour displacement of any of the fourteen colours other than the
// first (the original's test that its colours can be picked).
bool AccessoryHasColours(avatarInst_s* machine, const Item* item) {
  Inst* part = SlotMachineOf(machine);
  model::modelInst_s* const model = support::supportPinataAccessoryCreateModelFromDbModel(static_cast<db::dbModel_s*>(part->accessoryData.get()), item->tag, part->accessoryColour);
  bool found = false;
  const uint32_t count = gl::glModelGetColourDisplacementCount(model);
  const char* firstName = kColourNames[0];
  for (uint32_t i = 0; i < count && !found; ++i) {
    const char* entry = gl::glModelGetColourDisplacementName(model, i);
    uint32_t colour = 0;
    for (; colour < kAccessoryColours; ++colour) {
      if (gl::glStringCompareI(entry, kColourNames[colour]) == 0) {
        break;
      }
    }
    if (colour < kAccessoryColours && gl::glStringCompareI(entry, firstName) != 0) {
      found = true;
    }
  }
  gl::glModelKill(model);
  return found;
}

// The table of an accessory item (kind 4, type 0): the first colours, or a later colour whose accessory is loaded but
// has no colours, depend on whether the selection goes back (notifyBack) and on the owner's queries 41 and 42.
void AccessoryTable(avatarInst_s* machine, uint32_t enable, Item* item) {
  constexpr uint32_t kQueryCanColour = 41;
  constexpr uint32_t kQueryCanSwapColour = 42;
  Inst* part = SlotMachineOf(machine);
  const int32_t early = item->label < kAccessoryColoursLocked ? 1 : 0;
  if (early == 0) {
    if (entityAvatarPinataSlotMachineHasLoadedAccessory(machine, item) == 0) {
      UpdateAbilities(machine, enable, Table(kTableAccessoryNotLoaded));
      return;
    }
    if (AccessoryHasColours(machine, item)) {
      UpdateAbilities(machine, enable, Table(kTableAccessoryColours));
      return;
    }
  }
  if (part->notifyBack != 0) {
    UpdateAbilities(machine, enable, TypeTable(kTableAccessoryKept, early));
    return;
  }
  Item* first = entityAvatarPinataSlotMachineGetSelectedItem(machine);
  entityAvatarPinataSlotMachineCallBack callBack = part->callBack;
  if (callBack == nullptr || callBack(machine, kQueryCanColour, first, part->owner) == 0) {
    UpdateAbilities(machine, enable, TypeTable(kTableAccessoryNoColour, early));
    return;
  }
  Item* second = entityAvatarPinataSlotMachineGetSelectedItem(machine);
  entityAvatarPinataSlotMachineCallBack again = part->callBack;
  if (again == nullptr || again(machine, kQueryCanSwapColour, second, part->owner) == 0) {
    UpdateAbilities(machine, enable, TypeTable(kTableAccessoryNoSwap, early));
    return;
  }
  UpdateAbilities(machine, enable, TypeTable(kTableAccessorySwap, early));
}

// The parameters of a reel move's animation (avatarAnimSetAnim's).
anim::animMixerStreamParams_s ReelAnimParams() {
  anim::animMixerStreamParams_s params{};
  params.playMode = 1u;
  params.terminateMode = kTerminateMode;
  params.duration = 0.0f;
  params.dataPtr = nullptr;
  params.startCycle = 0.0f;
  params.anim = nullptr;
  params.fadeTime = kFadeTime;
  params.events = nullptr;
  params.influence = kInfluence;
  params.blendMode = kBlendMode;
  params.tweenTime = kTweenTime;
  return params;
}

// The machine's anim mixer's first controller paused once more or once less (`step`), the mixer marked changed.
void TouchMixer(avatarInst_s* machine, uint8_t step) {
  anim::animMixer_s* mixer = machine->_anim.mixer;
  if (mixer == nullptr) {
    return;
  }
  anim::animCtrl_s* ctrl = mixer->streamUnits[0].anCtrl;
  if (ctrl != nullptr) {
    ctrl->paused = static_cast<uint8_t>(ctrl->paused + step);
  }
  mixer->dirty = 1u;
  mixer->blendThresholdIsDirty = 1u;
}

// A reel move: the hit or arm pull animation of the display type (the format with its shortest name), then the move's
// animation from the table, the owner told, the abilities off and (for the nudges) the reel cursor scrolled.
void PlayReelMove(avatarInst_s* machine, const char* format, const char* name, uint32_t id, bool scroll) {
  Inst* part = SlotMachineOf(machine);
  anim::animMixerStreamParams_s params = ReelAnimParams();
  const char* tagName = support::supportPinataTagGetResourceName(part->displayType);
  char text[kAidTextSize];
  asset::assetIdPrintf(text, format, tagName);
  uint8_t aid[avatar::kAidSize];
  asset::statsCommonGetStatsAidFromTag(text, aid);
  avatar::avatarAnimSetAnim(machine, kReelStream, &params, aid);
  if (machine->_anim.table != nullptr) {
    const anim::animTableEntry_s* entry = avatar::avatarAnimTableGetAnimTableEntry(machine, name, nullptr);
    if (entry != nullptr) {
      avatar::avatarAnimTableSetAnimFromExternTableEntry(machine, machine->_anim.table, entry);
    }
  }
  Query(machine, id, nullptr, 0u);
  _entityAvatarPinataSlotMachineSetSlotMachineAbilities(machine, 0u);
  if (scroll) {
    ScrollCursor(machine);
  }
}

}  // namespace

// _entityAvatarPinataSlotMachineSetSlotMachineAbilities(machine, enable): the machine's abilities set from the table
// that fits: the confirmation's while confirming, else by the selected item's kind and type (gift slot 7's own for kind
// 0, accessories by their colour and loading, crates and classes by their labels, the back items while going back).
// Nothing without a selection.
void _entityAvatarPinataSlotMachineSetSlotMachineAbilities(avatarInst_s* machine, uint32_t enable) {
  Inst* part = SlotMachineOf(machine);
  if (part->confirming != 0) {
    UpdateAbilities(machine, enable, Table(kTableConfirm));
    return;
  }
  Item* item = entityAvatarPinataSlotMachineGetSelectedItem(machine);
  if (item == nullptr) {
    return;
  }
  const int32_t type = item->type;
  switch (item->kind) {
    case 0:
      if (GiftSlot() == kGiftSlotHunter) {
        UpdateAbilities(machine, enable, Table(kTableGiftSlot7));
        return;
      }
      UpdateAbilities(machine, enable, TypeTable(kTableStep, type));
      return;
    case 2:
      UpdateAbilities(machine, enable, Table(kTableKind2));
      return;
    case 30:
      UpdateAbilities(machine, enable, Table(kTableKind30));
      return;
    case kKindAccessory:
      switch (type) {
        case 0:
          AccessoryTable(machine, enable, item);
          return;
        case 1: {
          const int32_t label = item->label;
          if (label == 0) {
            UpdateAbilities(machine, enable, Table(kTableAccessoryClass));
            return;
          }
          UpdateAbilities(machine, enable, label == 1 ? Table(kTableAccessoryPositions) : nullptr);
          return;
        }
        case 5:
        case 11:
        case 12:
          UpdateAbilities(machine, enable, TypeTable(kTableStep, type));
          return;
        default:
          UpdateAbilities(machine, enable, nullptr);
          return;
      }
    case kKindCrate:
      switch (type) {
        case 0:
          UpdateAbilities(machine, enable, Table(kTableCrateItem));
          return;
        case 1:
          if (item->label == 1) {
            UpdateAbilities(machine, enable, Table(kTableCrateClass));
            return;
          }
          UpdateAbilities(machine, enable, Table(item->tag == kTagCrateSlot ? kTableCrateSlot : kTableCrateOther));
          return;
        case 13:
          UpdateAbilities(machine, enable, Table(kTableCrateClass + kTableStep));
          return;
        default:
          UpdateAbilities(machine, enable, nullptr);
          return;
      }
    default:
      break;
  }
  if (part->classesBack != 0) {
    if (type == 0) {
      UpdateAbilities(machine, enable, Table(kTableClassesBackItem));
      return;
    }
    if (type == 1) {
      UpdateAbilities(machine, enable, Table(kTableClassesBackClass));
      return;
    }
  } else if (part->canGoBack == 0 && item->type == 0) {
    UpdateAbilities(machine, enable, Table(kTableItemNoBack));
    return;
  }
  UpdateAbilities(machine, enable, TypeTable(kTableStep, item->type));
}
DETIP_NATIVE(sub_82363860, _entityAvatarPinataSlotMachineSetSlotMachineAbilities);

// entityAvatarPinataSlotMachine_meUpdateSlotMachineAbilities(machine, enable, table): the machine's five interface
// abilities set from a table: each row's action asked for, the ability enabled when the machine is and the row's check
// (with the selected item) agrees, and the action changed when it differs; the reel cursor enabled to match, and the
// back and exit abilities by the machine's own state. When the owner holds the abilities (query 61) the request is kept
// for later instead. A null table (some item types) reads zeros, as the guest reads its rows from address 0.
void entityAvatarPinataSlotMachine_meUpdateSlotMachineAbilities(avatarInst_s* machine, uint32_t enable, const entityAvatarPinataSlotMachineAbilityTable_s* table) {
  static const entityAvatarPinataSlotMachineAbilityTable_s kNoTable{};
  Inst* part = SlotMachineOf(machine);
  entityAvatarPinataSlotMachineCallBack callBack = part->callBack;
  if (callBack != nullptr) {
    const int32_t held = callBack(machine, kQueryHoldAbilities, nullptr, part->owner);
    if (held != 0) {
      part->abilityTable = table;
      part->heldEnable = enable;
      part->abilitiesHeld = 1u;
      return;
    }
  }
  part->abilitiesHeld = 0u;
  const entityAvatarPinataSlotMachineAbilityTable_s* rows = table != nullptr ? table : &kNoTable;
  // The action the query fills (the original's frame slot, which it does not clear first).
  support::supportPinataActionExec_s action{};
  uint32_t last = part->enabled != 0 ? enable : 0u;
  for (const entityAvatarPinataSlotMachineAbility_s& row : rows->abilities) {
    support::supportPinataMsgActionQuery_s query{};
    obj::objMsgInit(&query.head, kMsgActionQuery);
    query.slot = row.slot;
    query.group = kActionGroupMenu;
    query.action = &action.action;
    query.answer = 0;
    avatar_support::AsObj(machine)->func->message(avatar_support::AsObj(machine), &query.head);
    uint32_t on = 0;
    if (part->enabled != 0) {
      on = enable;
      entityAvatarPinataSlotMachineCheck check = row.enabled;
      if (enable != 0 && check != nullptr) {
        Item* item = entityAvatarPinataSlotMachineGetSelectedItem(machine);
        on = check(machine, item, static_cast<uint32_t>(row.action));
        last = on;
      }
    }
    support::supportPinataMsg_Send_AbilityModify(machine, static_cast<uint32_t>(row.action), on);
    if (row.action != static_cast<int32_t>(action.action)) {
      action.action = static_cast<uint32_t>(row.action);
      action.unknown_0C = 1u;
      support::supportPinataMsg_Send_ActionModify(machine, kActionGroupMenu, row.slot, &action.action);
    }
  }
  void* cursor = part->cursor;
  if (cursor != nullptr) {
    XuiControlSetEnable(ui::uiXuiObjectGetHandle(cursor), last);
  }
  part->abilityTable = table;
  support::supportPinataMsg_Send_AbilityModify(machine, kAbilityBack, part->enabled);
  support::supportPinataMsg_Send_AbilityModify(machine, kAbilityExit, part->enabled);
}
DETIP_NATIVE(sub_82363F00, entityAvatarPinataSlotMachine_meUpdateSlotMachineAbilities);

// entityAvatarPinataSlotMachine_meSetSlotMachineMode(machine, mode): the machine leaves its mode (idle unpauses its
// mixer; a reel move or spin tells the owner the selection, queries 5, 7 and 2, the moves after redrawing the icons)
// and enters the new one: idle pauses the mixer, rewinds the animation and turns the abilities on; the reel moves (2
// and 3) and the spin (4) play their hit and reel animations, tell the owner (4, 6, 1) and turn the abilities off.
void entityAvatarPinataSlotMachine_meSetSlotMachineMode(avatarInst_s* machine, uint32_t mode) {
  Inst* part = SlotMachineOf(machine);
  const int32_t old = part->mode;
  if (old == kSlotMachineModeIdle) {
    TouchMixer(machine, 0xFF);
  } else if (old == kSlotMachineModeShuntUp || old == kSlotMachineModeShuntDown || old == kSlotMachineModeSpin) {
    if (old != kSlotMachineModeSpin) {
      entityAvatarPinataSlotMachine_meSelectionChangedHandler(machine, 1u);
    }
    entityAvatarPinataSlotMachineCallBack callBack = part->callBack;
    if (callBack != nullptr) {
      void* owner = part->owner;
      Item* item = entityAvatarPinataSlotMachineGetSelectedItem(machine);
      const uint32_t id = old == kSlotMachineModeShuntUp ? kQueryLeftShuntUp : old == kSlotMachineModeShuntDown ? kQueryLeftShuntDown : kQueryLeftSpin;
      callBack(machine, id, item, owner);
    }
  }
  part->mode = static_cast<int32_t>(mode);
  switch (static_cast<int32_t>(mode)) {
    case kSlotMachineModeIdle: {
      TouchMixer(machine, 1);
      anim::animMixer_s* mixer = machine->_anim.mixer;
      if (mixer != nullptr) {
        avatar::animMixerSetStreamCycle(mixer, 0u, 0.0f);
      }
      _entityAvatarPinataSlotMachineSetSlotMachineAbilities(machine, 1u);
      return;
    }
    case kSlotMachineModeShuntUp:
      PlayReelMove(machine, kAnimHitFormat, kAnimNudgeDown, kQueryShuntUp, true);
      return;
    case kSlotMachineModeShuntDown:
      PlayReelMove(machine, kAnimHitFormat, kAnimNudgeUp, kQueryShuntDown, true);
      return;
    case kSlotMachineModeSpin:
      PlayReelMove(machine, kAnimArmPullFormat, kAnimSpinReels, kQuerySpin, false);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_82364098, entityAvatarPinataSlotMachine_meSetSlotMachineMode);

// entityAvatarPinataSlotMachine_meAskUserToConfirm(machine, question, yes, no): the owner told (through its callback)
// which item is to be confirmed, the confirmation's answers kept, and the machine's abilities set for it.
void entityAvatarPinataSlotMachine_meAskUserToConfirm(avatarInst_s* machine, uint32_t question, uint32_t yes, uint32_t no) {
  Inst* part = SlotMachineOf(machine);
  entityAvatarPinataSlotMachineCallBack callBack = part->callBack;
  if (callBack != nullptr) {
    void* owner = part->owner;
    Item* item = entityAvatarPinataSlotMachineGetSelectedItem(machine);
    callBack(machine, question, item, owner);
  }
  part->confirmA = yes;
  part->confirmB = no;
  part->confirming = 1u;
  _entityAvatarPinataSlotMachineSetSlotMachineAbilities(machine, 1u);
}
DETIP_NATIVE(sub_82362FD0, entityAvatarPinataSlotMachine_meAskUserToConfirm);

// entityAvatarPinataSlotMachine_meConfirmedCheckout(machine): the owner told the checkout is confirmed (query 10) and,
// for a confirmation below 65, of the confirmation itself; the confirmation cleared and (unless on a client) the
// machine's abilities set again.
void entityAvatarPinataSlotMachine_meConfirmedCheckout(avatarInst_s* machine) {
  Inst* part = SlotMachineOf(machine);
  entityAvatarPinataSlotMachineCallBack callBack = part->callBack;
  if (callBack != nullptr) {
    void* owner = part->owner;
    Item* item = entityAvatarPinataSlotMachineGetSelectedItem(machine);
    callBack(machine, kQueryCheckout, item, owner);
    const uint32_t confirm = part->confirmA;
    if (static_cast<int32_t>(confirm) < static_cast<int32_t>(kNoQuestion)) {
      void* ownerNow = part->owner;
      Item* itemNow = entityAvatarPinataSlotMachineGetSelectedItem(machine);
      entityAvatarPinataSlotMachineCallBack callBackNow = part->callBack;
      callBackNow(machine, confirm, itemNow, ownerNow);
    }
  }
  part->confirmA = kNoQuestion;
  part->confirming = 0u;
  part->confirmB = kNoQuestion;
  if (!IsClient()) {
    _entityAvatarPinataSlotMachineSetSlotMachineAbilities(machine, 1u);
  }
}
DETIP_NATIVE(sub_823685F8, entityAvatarPinataSlotMachine_meConfirmedCheckout);

}  // namespace detip::native::entity
