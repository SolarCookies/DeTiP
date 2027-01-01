// The action converter (docs/native_install.md 2.4 and 10.4): the action assets (aid_action_pinata_*), what an
// actor or a screen lets the player do, to content/action/<name>.json. Three kinds, by name:
//
//   _abilities_  actionAbilities_s, 880 bytes: a canDo word per action command (220), in the commands' order
//   _list_       actionList_s, 256 bytes: the action of each pad button (16), each {command, trigger, enabled,
//                modified} (actionInst_s)
//   _interface_  the action list asset of each of the 23 contexts (8 byte aids, 184 bytes), zero for none
//
// Each is the only asset of a plain caff: one .data section, big endian words, no relocations. The game reads them as
// the action module's records (game/action/action_inst.h), which the action loader fills by name, so the json names
// every command, button, context and trigger (the game's own spellings, kept here as the game's tables hold them):
//
//   {"asset": "aid_action_pinata_abilities_actoranimal", "aid": "...", "kind": "abilities",
//    "canDo": {"None": 0, "Menu": 1, ...}}
//   {"asset": "aid_action_pinata_list_...", "aid": "...", "kind": "list",
//    "actions": {"A": {"command": "Pickup", "trigger": "Pressed", "enabled": 1, "modified": 0}, ...}}
//   {"asset": "aid_action_pinata_interface_...", "aid": "...", "kind": "interface", "lists": {"Buy": "aid_...", ...}}
//
// A command or trigger past its names is written as its number. Refused: a name of no kind, a size not the kind's.

#include <format>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "install/asset_reader.h"
#include "install/caff.h"
#include "install/converters/converter.h"
#include "install/converters/record_fields.h"

namespace detip::install {

namespace {

using fields::Json;

constexpr uint32_t kVersion = 1;
constexpr std::string_view kTypes[] = {"action"};
constexpr std::string_view kFolder = "action/";

// The game's names (game/action/action_inst.h: kActionButtonNames, kActionContextNames, kActionCommandNames,
// kActionTriggerNames), in their tables' orders.
constexpr std::string_view kButtonNames[] = {
    "A", "B", "X", "Y", "Start", "Back", "DPad_Up", "DPad_Down", "DPad_Left", "DPad_Right", "Shoulder_Left",
    "Shoulder_Right", "Trigger_Left", "Trigger_Right", "Thumb_Left", "Thumb_Right"};
constexpr std::string_view kContextNames[] = {
    "Buy", "Crate", "PickedUp", "Selected", "Sell", "Stores", "Directed", "Talk", "HeadCam", "MindMeld", "ShopBuy",
    "ShopSell", "StartGame", "PostOffice", "Doctor", "Tinker", "Accessory", "CrateUnpack", "Camera", "StorePack",
    "Vision", "CouchSocial", "CouchSocialSubGarden"};
constexpr std::string_view kCommandNames[] = {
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
    "Spare8", "Spare9", "Spare10"};
constexpr std::string_view kTriggerNames[] = {"Pressed", "Held", "Released", "Pressed_Or_Held"};
static_assert(std::size(kButtonNames) == 16 && std::size(kContextNames) == 23 && std::size(kCommandNames) == 220);

constexpr uint32_t kAbilitiesBytes = 4 * std::size(kCommandNames);
constexpr uint32_t kActionBytes = 16;
constexpr uint32_t kListBytes = kActionBytes * std::size(kButtonNames);
constexpr uint32_t kAidBytes = 8;
constexpr uint32_t kInterfaceBytes = kAidBytes * std::size(kContextNames);

std::string ActionFile(const CaffOwner& owner) { return std::string(kFolder) + owner.name + ".json"; }

// The kind of an asset, by its name.
std::string_view KindOf(std::string_view name) {
  if (name.find("_abilities_") != std::string_view::npos) return "abilities";
  if (name.find("_interface_") != std::string_view::npos) return "interface";
  if (name.find("_list_") != std::string_view::npos) return "list";
  return {};
}

// An enum value by its name, or as its number when it is past the names (one retail list, the mind meld's, names
// command 225, past the game's last; the game reads it as it is).
template <size_t N>
Json NameOrNumber(uint32_t value, const std::string_view (&names)[N]) {
  return value < N ? Json(std::string(names[value])) : Json(value);
}

// The asset as json, or why it was refused.
bool Read(const CaffWork& work, std::span<const uint8_t> data, Json& out, std::string* why) {
  const std::string_view kind = KindOf(work.owner.name);
  const uint32_t wanted = kind == "abilities" ? kAbilitiesBytes : kind == "list" ? kListBytes : kind == "interface" ? kInterfaceBytes : 0;
  if (wanted == 0) {
    *why = "its name is of no action kind (_abilities_, _list_ or _interface_)";
    return false;
  }
  if (data.size() != wanted) {
    *why = std::format("a {} asset is {} bytes, this one {}", kind, wanted, data.size());
    return false;
  }
  out["kind"] = std::string(kind);
  if (kind == "abilities") {
    Json canDo = Json::object();
    for (size_t c = 0; c < std::size(kCommandNames); ++c) canDo[std::string(kCommandNames[c])] = LoadBigU32(data.data() + 4 * c);
    out["canDo"] = std::move(canDo);
  } else if (kind == "list") {
    Json actions = Json::object();
    for (size_t b = 0; b < std::size(kButtonNames); ++b) {
      const uint8_t* const p = data.data() + kActionBytes * b;
      const uint32_t command = LoadBigU32(p), trigger = LoadBigU32(p + 4);
      actions[std::string(kButtonNames[b])] = {{"command", NameOrNumber(command, kCommandNames)}, {"trigger", NameOrNumber(trigger, kTriggerNames)}, {"enabled", LoadBigU32(p + 8)}, {"modified", LoadBigU32(p + 12)}};
    }
    out["actions"] = std::move(actions);
  } else {
    Json lists = Json::object();
    for (size_t c = 0; c < std::size(kContextNames); ++c) lists[std::string(kContextNames[c])] = fields::AidJson(fields::LoadBigU64(data.data() + kAidBytes * c), work.aid_names);
    out["lists"] = std::move(lists);
  }
  return true;
}

void Plan(const CaffContents& contents, const CaffOwner& owner, std::vector<PlannedFile>& files) {
  if (owner.type == kTypes[0]) files.push_back({ActionFile(owner), owner.name});
}

void Convert(const CaffWork& work, std::vector<ConvertedFile>& files) {
  ConvertedFile file;
  file.file = ActionFile(work.owner);
  file.asset = work.owner.name;
  if (work.caff.assets.size() != 1) {
    file.problem = std::format("an action caff holds {} assets, not one", work.caff.assets.size());
    files.push_back(std::move(file));
    return;
  }
  const AssetReader reader(work.caff, 0);
  Json body = Json::object();
  std::string why;
  if (!Read(work, reader.data(), body, &why)) {
    file.problem = std::move(why);
    files.push_back(std::move(file));
    return;
  }
  Json document = {{"asset", work.owner.name}, {"aid", work.owner.aid}};
  for (auto& [key, value] : body.items()) document[key] = value;
  const std::string text = document.dump(1) + "\n";
  file.bytes.assign(text.begin(), text.end());
  file.facts = {{"asset", work.owner.name}, {"aid", work.owner.aid}, {"kind", body["kind"]}, {"size", reader.data().size()}};
  files.push_back(std::move(file));
}

std::vector<std::string> Columns() { return {"asset", "aid", "kind", "size"}; }

std::vector<std::string> Row(const nlohmann::json& facts) {
  return {facts.value("asset", ""), facts.value("aid", ""), facts.value("kind", ""), std::to_string(facts.value("size", 0))};
}

// The assets of each kind.
void Summarise(std::span<const OutputRecord* const> outputs, ConverterSummary& summary) {
  if (outputs.empty()) return;
  std::map<std::string, uint64_t> kinds;
  for (const OutputRecord* record : outputs) ++kinds[record->facts.value("kind", "")];
  std::string text;
  for (const auto& [kind, n] : kinds) text += std::format("{}{} {}", text.empty() ? "" : ", ", n, kind);
  summary.lines.push_back(std::format("Actions: {} assets ({})", outputs.size(), text));
}

}  // namespace

extern const Converter kActionConverter;
const Converter kActionConverter{
    .name = "action",
    .option = "actions",
    .version = kVersion,
    .types = kTypes,
    .plan = Plan,
    .convert = Convert,
    .facts_table = {"action.csv", Columns, Row},
    .summarise = Summarise,
};

}  // namespace detip::install
