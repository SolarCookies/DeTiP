#pragma once

// action_inst, native: the actions of an actor as a save keeps them (stage 1 game/action/action_inst.cpp): an action
// (its command, trigger and two flags), the actions of the pad buttons, the interface's list per context, and the
// abilities, a canDo flag per action command.
//
// The pinata juice holds its abilities as a table of words and its interface as a table of bytes (pinatajuice_types.h,
// abilities and actions), host order words both; the two top level serialisers take those tables as the juice's
// serialiser hands them over.
//
// The action assets (type action) are given as these records by the action loader (assets/loaders/action.cpp,
// docs/native_install.md 10.4, Action): an abilities asset as an actionAbilities_s, a list asset as an actionList_s,
// an interface asset as an actionInterfaceAids_s.

#include <cstdint>

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::action {

// The structure type ids the serialisers save these under.
inline constexpr uint32_t kTypeIdActionInst = 49001;            // actionInst_s
inline constexpr uint32_t kTypeIdActionList = 49003;            // actionList_s
inline constexpr uint32_t kTypeIdActionAbilitiesEntry = 49005;  // actionAbilitiesEntry_s

// The pad buttons of an action list, the contexts of an interface and the action commands of the abilities.
inline constexpr uint32_t kActionButtons = 16;
inline constexpr uint32_t kActionContexts = 23;
inline constexpr uint32_t kActionCommands = 220;

// actionInst_s: one action (16 bytes).
struct actionInst_s {
  int32_t command;    // the action command
  int32_t trigger;    // how the button triggers it
  uint32_t enabled;
  uint32_t modified;
};

// actionList_s: the action of each pad button, A, B, X, Y, Start, Back, the pad's four directions, the shoulders, the
// triggers and the thumb sticks, in that order (256 bytes).
struct actionList_s {
  actionInst_s actions[kActionButtons];
};

// actionInterface_s: the action list of each context the player can be in (5888 bytes).
struct actionInterface_s {
  actionList_s lists[kActionContexts];
};

// actionAbilitiesEntry_s: whether the actor can do one action command (4 bytes).
struct actionAbilitiesEntry_s {
  uint32_t canDo;
};

// actionAbilities_s: an entry per action command, in the order of the commands (880 bytes).
struct actionAbilities_s {
  actionAbilitiesEntry_s entries[kActionCommands];
};

// actionTrigger_e: how a button triggers its action.
inline constexpr uint32_t kActionTriggers = 4;
inline constexpr const char* kActionTriggerNames[kActionTriggers] = {"Pressed", "Held", "Released", "Pressed_Or_Held"};

// The names of the buttons, contexts and commands, in their tables' orders: the registered structures' names the
// serialisers save them under, and the action assets' json (the commands spelt as the game spells them).
// The pad buttons of an action list, in the order of actionList_s.actions.
inline constexpr const char* kActionButtonNames[kActionButtons] = {
    "A", "B", "X", "Y", "Start", "Back", "DPad_Up", "DPad_Down", "DPad_Left", "DPad_Right", "Shoulder_Left",
    "Shoulder_Right", "Trigger_Left", "Trigger_Right", "Thumb_Left", "Thumb_Right",
};

// The contexts of an interface, in the order of actionInterface_s.lists.
inline constexpr const char* kActionContextNames[kActionContexts] = {
    "Buy", "Crate", "PickedUp", "Selected", "Sell", "Stores", "Directed", "Talk", "HeadCam", "MindMeld", "ShopBuy",
    "ShopSell", "StartGame", "PostOffice", "Doctor", "Tinker", "Accessory", "CrateUnpack", "Camera", "StorePack",
    "Vision", "CouchSocial", "CouchSocialSubGarden",
};

// The action commands, in the order of actionAbilities_s.entries. The spellings are the game's.
inline constexpr const char* kActionCommandNames[kActionCommands] = {
    "None", "Menu", "Information", "Select_By_Inner", "Select_By_Outer", "Select_By_Spade", "Hit_By_Spade", "Buy",
    "Buy_And_Plant", "Sell", "Pickup", "Move", "Place", "Place_And_Plant", "Rotate", "Drop", "Discard", "Direct",
    "Scare", "Talk", "Stop_Waiting", "Give", "Plant", "Water", "Open", "Close", "Enter", "Pour_Short_Start",
    "Pour_Short_Stop", "Pour_Long_Start", "Pour_Long_Stop", "Hit", "Tap", "Dig_Seed", "Dig_Pond", "Fill_Seed",
    "Fill_Pond", "Target_Start", "Target_Stop", "Spade_Whack_Pinata", "Spade_Whack_Pinata_Injured",
    "Spade_Poke_Pinata", "Spade_Poke_Pinata_Injured", "Spade_Whack_Cocoon", "Spade_Smash_Egg",
    "Spade_Squish_Vegetable", "Spade_Squish_Vegetable_Weed", "Spade_Tap_Vegetable", "Spade_Tap_Vegetable_Weed",
    "Spade_Hack_Flower", "Spade_Hack_Flower_Weed", "Spade_Tap_Flower", "Spade_Tap_Flower_Weed",
    "Spade_Chop_Tree_Or_Bush", "Spade_Tap_Tree_Or_Bush", "Spade_Squish_Fruit", "Spade_Tap_Fruit", "Spade_Tap_Sweet",
    "Spade_Smash_Produce", "Spade_Whack_Character", "Spade_Whack_Character_Injured", "Spade_Poke_Character",
    "Spade_Poke_Character_Injured", "Spade_Wallop_Dastardos", "Spade_Smash_Object", "Spade_Tap_Object",
    "Spade_Whack_HardSoil", "Spade_Relax", "Spade_Whack_Junk", "Spade_Tap_Junk", "Spade_Scythe_LongGrass",
    "Spade_Mark_Area", "Area_Mark_Corner", "Area_Undo_Corner", "Area_Marking_Done", "Area_Flatten", "Area_Pond",
    "Area_Fill_Pond", "Area_Back_To_Marking", "Cycle", "Select", "Back", "Exit", "Accept", "Cancel", "Skip_Item",
    "Choose_Left", "Choose_Right", "View", "View_Intro", "View_Target", "Go_To_Target", "Clear", "Go_To_Post_Office",
    "Sell_Shortcut", "Automatic_Mode", "Select_With_Mind_Control", "Save_Garden", "Load_Garden", "Shop_Exit_Shop",
    "Shop_Place_Item", "Shop_Plant_Item", "Shop_Bait_Item", "Shop_Checkout", "Shop_Undo", "Shop_Pay_For_Item",
    "Shop_Return_To_Items", "Shop_Return_To_Buying", "Shop_Return_To_Selling", "Shop_Cancel_Shopping",
    "Shop_Mark_Item", "Shop_UnMark_Item", "Shop_Sell_All_Items", "Stop_Talking", "Fast_Forward_Text", "Rename", "Tag",
    "Encyclopaedia", "Yes", "No", "Packet_Suck_Start", "Packet_Suck_Stop", "Crate_Add", "Crate_Buy",
    "Crate_ViewReceived", "Crate_Deliver", "Crate_ReturnToSender", "Crate_Forward", "Crate_Pack", "Crate_PackUndo",
    "Crate_Unpack", "Crate_Send", "Crate_SetMessage", "Crate_AddMoney", "Crate_Options", "Crate_Exit", "Crate_Mark",
    "Crate_UnMark", "Previous_Entry", "Message_New", "Message_Recieved", "Invite_New", "Invite_Recieved",
    "Guest_Boot", "Guest_Mute", "Guest_List", "Guest_Rep", "Guest_SetTools", "Leaderboard_ShowTimes",
    "Leaderboard_ShowValues", "Inn_Hire", "Inn_BuyGossip", "Doctor_CallOut", "Doctor_Heal", "Doctor_CancelHeal",
    "Tinker_Tinker", "Tinker_CancelTinker", "Tinker_TinkerBronze", "Tinker_TinkerSilver", "Tinker_TinkerGold",
    "Challenge_Info", "Accessory_BackToTypes", "Accessory_Buy", "Accessory_Sell", "Accessory_Swap", "Gift",
    "Accessory_Colour", "Accessory_BackToItems", "Competition_Start", "Packet_Shrink", "Packet_Restore", "Turn_On",
    "Turn_Off", "Signpost_Follow", "Trap_Bait", "Trap_Place_And_Bait", "Trap_Trigger", "Trap_Break", "Trap_Send",
    "TrickStick_Poke", "TrickStick_Learn", "TrickStick_Trick1", "TrickStick_Trick2", "Store_Pack", "Store_Unpack",
    "Store_Mark", "Store_Finish_Packing", "Store_Unmark", "Totem_Activate", "BouncerBoard_Activate",
    "CouchCursor_Tinker", "CouchCursor_Heal", "Camera_TakePhoto", "Camera_MyPhotos", "ButtonMenu_Enabled",
    "PhotoAlbum_ViewPhoto", "PhotoAlbum_BackToAlbum", "PhotoAlbum_DeletePhoto", "PhotoAlbum_UploadPhoto",
    "PhotoAlbum_UseCamera", "HowTo_Open", "PhotosSlideshow_UseCamera", "PhotosSlideshow_DeletePhoto",
    "PhotosSlideshow_UploadPhoto", "PhotosSlideshow_CapturePinata", "PhotosSlideshow_ResurrectPinata",
    "ViewGamerCard", "CouchHotSwap_WateringCan", "CouchHotSwap_Packet", "CouchHotSwap_Spade",
    "PhotosUploadVisionCardMenu_Share", "CouchHotSwap_BaitBag", "Spare3", "Spare4", "Spare5", "Spare6", "Spare7",
    "Spare8", "Spare9", "Spare10",
};

// actionInterfaceAids_s: an interface asset (aid_action_pinata_interface_*, the stats' action groups): the action list
// asset of each context, in the order of the contexts, zero for none (184 bytes). The pinata juice opens each list and
// copies it into its actionInterface_s.
inline constexpr uint32_t kActionAidBytes = 8;
struct actionInterfaceAids_s {
  uint8_t lists[kActionContexts][kActionAidBytes];
};

static_assert(sizeof(actionInst_s) == 16 && sizeof(actionList_s) == 256 && sizeof(actionInterface_s) == 5888);
static_assert(sizeof(actionAbilitiesEntry_s) == 4 && sizeof(actionAbilities_s) == 880 && sizeof(actionInterfaceAids_s) == 184);

int32_t actionAbilitiesEntry_Serialise(serialise::serialiseStream_s* stream, actionAbilitiesEntry_s* entry);
int32_t actionInst_Serialise(serialise::serialiseStream_s* stream, actionInst_s* inst);
int32_t actionList_Serialise(serialise::serialiseStream_s* stream, actionList_s* list);

// The juice's tables as its serialiser hands them over: abilities a word per command (an actionAbilities_s), actions
// the bytes of an actionInterface_s.
int32_t actionAbilities_Serialise(serialise::serialiseStream_s* stream, uint32_t* abilities);
int32_t actionInterface_Serialise(serialise::serialiseStream_s* stream, uint8_t* actions);

}  // namespace detip::native::action
