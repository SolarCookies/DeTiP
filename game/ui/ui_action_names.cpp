// ui_action_names, native: the constant name tables the button menu builds its texts' names from (guest data, read from
// the IDB): the tag name of each action id (0x82BDAAA8, a pointer an id) and the name of each action group, the juice's
// modes (0x82BDAE18), and the splash screens' text tags (0x82BA11E8). The number at a row's end is its first index.

#include <cstdint>
#include <iterator>

namespace detip::native::ui {

namespace {

constexpr const char* kActionTagNames[] = {
    "None", "Menu", "Information", "Select_By_Inner", "Select_By_Outer", "Select_By_Spade", "Hit_By_Spade", "Buy", "Buy_And_Plant", "Sell", "Pickup", "Move",  // 0
    "Place", "Place_And_Plant", "Rotate", "Drop", "Discard", "Direct", "Scare", "Talk", "Stop_Waiting", "Give", "Plant", "Water",  // 12
    "Open", "Close", "Enter", "Pour_Short_Start", "Pour_Short_Stop", "Pour_Long_Start", "Pour_Long_Stop", "Hit", "Tap", "Dig_Seed", "Dig_Pond", "Fill_Seed",  // 24
    "Fill_Pond", "Target_Start", "Target_Stop", "Spade_Whack_Pinata", "Spade_Whack_Pinata_Injured", "Spade_Poke_Pinata", "Spade_Poke_Pinata_Injured", "Spade_Whack_Cocoon", "Spade_Smash_Egg", "Spade_Squish_Vegetable", "Spade_Squish_Vegetable_Weed", "Spade_Tap_Vegetable",  // 36
    "Spade_Tap_Vegetable_Weed", "Spade_Hack_Flower", "Spade_Hack_Flower_Weed", "Spade_Tap_Flower", "Spade_Tap_Flower_Weed", "Spade_Chop_Tree_Or_Bush", "Spade_Tap_Tree_Or_Bush", "Spade_Squish_Fruit", "Spade_Tap_Fruit", "Spade_Tap_Sweet", "Spade_Smash_Produce", "Spade_Whack_Character",  // 48
    "Spade_Whack_Character_Injured", "Spade_Poke_Character", "Spade_Poke_Character_Injured", "Spade_Wallop_Dastardos", "Spade_Smash_Object", "Spade_Tap_Object", "Spade_Whack_HardSoil", "Spade_Relax", "Spade_Whack_Junk", "Spade_Tap_Junk", "Spade_Scythe_LongGrass", "Spade_Mark_Area",  // 60
    "Area_Mark_Corner", "Area_Undo_Corner", "Area_Marking_Done", "Area_Flatten", "Area_Pond", "Area_Fill_Pond", "Area_Back_To_Marking", "Cycle", "Select", "Back", "Exit", "Accept",  // 72
    "Cancel", "Skip_Item", "Choose_Left", "Choose_Right", "View", "View_Intro", "View_Target", "Go_To_Target", "Clear", "Go_To_Post_Office", "Sell_Shortcut", "Automatic_Mode",  // 84
    "Select_With_Mind_Control", "Save_Garden", "Load_Garden", "Shop_Exit_Shop", "Shop_Place_Item", "Shop_Plant_Item", "Shop_Bait_Item", "Shop_Checkout", "Shop_Undo", "Shop_Pay_For_Item", "Shop_Return_To_Items", "Shop_Return_To_Buying",  // 96
    "Shop_Return_To_Selling", "Shop_Cancel_Shopping", "Shop_Mark_Item", "Shop_UnMark_Item", "Shop_Sell_All_Items", "Stop_Talking", "Fast_Forward_Text", "Rename", "Tag", "Encyclopaedia", "Yes", "No",  // 108
    "Packet_Suck_Start", "Packet_Suck_Stop", "Crate_Add", "Crate_Buy", "Crate_ViewReceived", "Crate_Deliver", "Crate_ReturnToSender", "Crate_Forward", "Crate_Pack", "Crate_PackUndo", "Crate_Unpack", "Crate_Send",  // 120
    "Crate_SetMessage", "Crate_AddMoney", "Crate_Options", "Crate_Exit", "Crate_Mark", "Crate_UnMark", "Previous_Entry", "Message_New", "Message_Recieved", "Invite_New", "Invite_Recieved", "Guest_Boot",  // 132
    "Guest_Mute", "Guest_List", "Guest_Rep", "Guest_SetTools", "Leaderboard_ShowTimes", "Leaderboard_ShowValues", "Inn_Hire", "Inn_BuyGossip", "Doctor_CallOut", "Doctor_Heal", "Doctor_CancelHeal", "Tinker_Tinker",  // 144
    "Tinker_CancelTinker", "Tinker_TinkerBronze", "Tinker_TinkerSilver", "Tinker_TinkerGold", "Challenge_Info", "Accessory_BackToTypes", "Accessory_Buy", "Accessory_Sell", "Accessory_Swap", "Gift", "Accessory_Colour", "Accessory_BackToItems",  // 156
    "Competition_Start", "Packet_Shrink", "Packet_Restore", "Turn_On", "Turn_Off", "Signpost_Follow", "Trap_Bait", "Trap_Place_And_Bait", "Trap_Trigger", "Trap_Break", "Trap_Send", "TrickStick_Poke",  // 168
    "TrickStick_Learn", "TrickStick_Trick1", "TrickStick_Trick2", "Store_Pack", "Store_Unpack", "Store_Mark", "Store_Finish_Packing", "Store_Unmark", "Totem_Activate", "BouncerBoard_Activate", "CouchCursor_Tinker", "CouchCursor_Heal",  // 180
    "Camera_TakePhoto", "Camera_MyPhotos", "ButtonMenu_Enabled", "PhotoAlbum_ViewPhoto", "PhotoAlbum_BackToAlbum", "PhotoAlbum_DeletePhoto", "PhotoAlbum_UploadPhoto", "PhotoAlbum_UseCamera", "HowTo_Open", "PhotosSlideshow_UseCamera", "PhotosSlideshow_DeletePhoto", "PhotosSlideshow_UploadPhoto",  // 192
    "PhotosSlideshow_CapturePinata", "PhotosSlideshow_ResurrectPinata", "ViewGamerCard", "CouchHotSwap_WateringCan", "CouchHotSwap_Packet", "CouchHotSwap_Spade", "PhotosUploadVisionCardMenu_Share", "CouchHotSwap_BaitBag", "Spare3", "Spare4", "Spare5", "Spare6",  // 204
    "Spare7", "Spare8", "Spare9", "Spare10",  // 216
};

constexpr const char* kActionModeNames[] = {
    "Buy", "Crate", "PickedUp", "Selected", "Sell", "Stores", "Directed", "Talk", "HeadCam", "MindMeld", "ShopBuy", "ShopSell",  // 0
    "StartGame", "PostOffice", "Doctor", "Tinker", "Accessory", "CrateUnpack", "Camera", "StorePack", "Vision", "CouchSocial", "CouchSocialSubGarden",  // 12
};

constexpr const char* kSplashTextTags[] = {"Min", "Arctic", "Desert", "JustForFun", "Live", "Vision", "Competitions", "Max"};

// A name by its index, the first for one past the table (the original reads on past it).
template <size_t Count>
const char* Name(const char* const (&names)[Count], uint32_t index) {
  return names[index < Count ? index : 0];
}

}  // namespace

const char* uiActionGetTagName(uint32_t action) {
  return Name(kActionTagNames, action);
}

const char* uiActionGetModeName(uint32_t mode) {
  return Name(kActionModeNames, mode);
}

const char* uiSplashScreenGetTextTag(uint32_t index) {
  return Name(kSplashTextTags, index);
}

}  // namespace detip::native::ui
