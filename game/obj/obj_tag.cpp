// obj_tag, native: object tags, the kinds of object scene scripts and parameters refer to by name.

#include "game/obj/obj.h"
#include "game/obj/obj_pending.h"
#include "core/native.h"

namespace detip::native::obj {

namespace {

// The objTag_e names (Me_tag2String, 0x82BF00A0): objTag_Null, then the kTagCount tags sorted by name.
constexpr const char* kTagNames[kTagCount + 1] = {
    "objTag_Null",
    "objTag_Actor",
    "objTag_Actor_Cameron",
    "objTag_Actor_zzz",
    "objTag_Avatar",
    "objTag_Avatar_Fx_AnimEmitter",
    "objTag_Avatar_Fx_BurnUp",
    "objTag_Avatar_Fx_Explode",
    "objTag_Avatar_Fx_MotionBlur",
    "objTag_Background",
    "objTag_Body",
    "objTag_Body_Camera",
    "objTag_Body_Human",
    "objTag_Body_Player",
    "objTag_Camera",
    "objTag_Collectable",
    "objTag_Destructible",
    "objTag_Frontend",
    "objTag_FxCustom_DustUp",
    "objTag_FxCustom_Electric",
    "objTag_FxCustom_FadeOut",
    "objTag_FxCustom_FadeToColour",
    "objTag_FxCustom_FadeToGrey",
    "objTag_FxCustom_Fire",
    "objTag_FxCustom_MutateHalo",
    "objTag_FxCustom_Outline",
    "objTag_FxCustom_SolidFadeIn",
    "objTag_Mind",
    "objTag_Mind_Cameraman",
    "objTag_Mind_Cinema",
    "objTag_Mind_Human",
    "objTag_Mind_Player",
    "objTag_Misc_AnimDelete",
    "objTag_Misc_AnimatedLight",
    "objTag_Misc_Prop",
    "objTag_Move",
    "objTag_PadHardwareDXDevice",
    "objTag_PadHardwareDXDevice_Generic",
    "objTag_PadHardwareDXDevice_Keyboard",
    "objTag_PadHardwareDXDevice_Mouse",
    "objTag_Pinata_AAAAAA",
    "objTag_Pinata_Actor_AAAAAA",
    "objTag_Pinata_Actor_Animal",
    "objTag_Pinata_Actor_Camera",
    "objTag_Pinata_Actor_Helper",
    "objTag_Pinata_Actor_ZZZZZZ",
    "objTag_Pinata_Avatar_AAAAAA",
    "objTag_Pinata_Avatar_Accessory",
    "objTag_Pinata_Avatar_BifPlant",
    "objTag_Pinata_Avatar_BifTree",
    "objTag_Pinata_Avatar_Bud",
    "objTag_Pinata_Avatar_CameraTarget",
    "objTag_Pinata_Avatar_Contract",
    "objTag_Pinata_Avatar_Crate",
    "objTag_Pinata_Avatar_Cursor",
    "objTag_Pinata_Avatar_Egg",
    "objTag_Pinata_Avatar_Fence",
    "objTag_Pinata_Avatar_Fertiliser",
    "objTag_Pinata_Avatar_FertiliserPile",
    "objTag_Pinata_Avatar_FlowerHead",
    "objTag_Pinata_Avatar_Fruit",
    "objTag_Pinata_Avatar_Home",
    "objTag_Pinata_Avatar_HouseBlock",
    "objTag_Pinata_Avatar_Journal",
    "objTag_Pinata_Avatar_LifeSweet",
    "objTag_Pinata_Avatar_Money",
    "objTag_Pinata_Avatar_Packet",
    "objTag_Pinata_Avatar_Paving",
    "objTag_Pinata_Avatar_Produce",
    "objTag_Pinata_Avatar_Projectile",
    "objTag_Pinata_Avatar_Prop",
    "objTag_Pinata_Avatar_Seed",
    "objTag_Pinata_Avatar_SeedHole",
    "objTag_Pinata_Avatar_ShopKeeper",
    "objTag_Pinata_Avatar_SlotMachine",
    "objTag_Pinata_Avatar_Spade",
    "objTag_Pinata_Avatar_SpadePart",
    "objTag_Pinata_Avatar_Surface",
    "objTag_Pinata_Avatar_Sweet",
    "objTag_Pinata_Avatar_Vegetable",
    "objTag_Pinata_Avatar_WateringCan",
    "objTag_Pinata_Avatar_ZZBag",
    "objTag_Pinata_Avatar_ZZBouncerBoard",
    "objTag_Pinata_Avatar_ZZSignpost",
    "objTag_Pinata_Avatar_ZZStore",
    "objTag_Pinata_Avatar_ZZToy",
    "objTag_Pinata_Avatar_ZZTrap",
    "objTag_Pinata_Avatar_ZZTrickStick",
    "objTag_Pinata_Avatar_ZZZZZZ",
    "objTag_Pinata_Bif_AAAAAA",
    "objTag_Pinata_Bif_Part",
    "objTag_Pinata_Bif_Part_Group",
    "objTag_Pinata_Bif_Part_Group_Branch",
    "objTag_Pinata_Bif_Part_Group_Bud",
    "objTag_Pinata_Bif_Part_Head",
    "objTag_Pinata_Bif_Part_PerchPath",
    "objTag_Pinata_Bif_Part_ProdPoint",
    "objTag_Pinata_Bif_Part_VegBoost",
    "objTag_Pinata_Bif_Part_Vegetable",
    "objTag_Pinata_Bif_ZZZZZZ",
    "objTag_Pinata_Body_Animal",
    "objTag_Pinata_Body_Helper",
    "objTag_Pinata_Competitor_AAAAAA",
    "objTag_Pinata_Competitor_Avatar",
    "objTag_Pinata_Competitor_ZZZZZZ",
    "objTag_Pinata_DigitalObjects_Crate",
    "objTag_Pinata_Imap_CellFormat",
    "objTag_Pinata_Imap_CombineCellFormat",
    "objTag_Pinata_Imap_UpdatePolicy",
    "objTag_Pinata_Imap_UpdatePolicyScratch",
    "objTag_Pinata_Imap_UpdatePolicyScratchAStar",
    "objTag_Pinata_Mind_Animal",
    "objTag_Pinata_Mind_Animal_IMap_CellFormat",
    "objTag_Pinata_Mind_Basic",
    "objTag_Pinata_Racer_AAAAAA",
    "objTag_Pinata_Racer_Avatar",
    "objTag_Pinata_Racer_ZZZZZZ",
    "objTag_Pinata_Scene_CellFormat",
    "objTag_Pinata_Scene_Cursor",
    "objTag_Pinata_Scene_CursorController",
    "objTag_Pinata_Scene_DigitalObjects",
    "objTag_Pinata_Scene_Weather",
    "objTag_Powerup",
    "objTag_Props",
    "objTag_SceneControl",
    "objTag_Spawn",
    "objTag_State",
    "objTag_Strategy",
    "objTag_Strategy_Bot",
    "objTag_Strategy_Director",
    "objTag_Strategy_Human",
    "objTag_Strategy_Player",
    "objTag_Weapon",
};

}  // namespace

// The name of a tag, as the original reads it inline from Me_tag2String.
const char* objTagGetName(uint32_t tag) {
  return kTagNames[tag];
}

// objTagGetShortestName(tag): the tag's name after its last underscore ("objTag_Pinata_Avatar_ZZSignpost" gives
// "ZZSignpost"); without an underscore, the name less its first character.
const char* objTagGetShortestName(uint32_t tag) {
  const char* name = objTagGetName(tag);
  uint32_t last = 0;
  for (uint32_t i = 0; name[i] != 0; ++i) {
    if (name[i] == '_') {
      last = i;
    }
  }
  return name + last + 1;
}
DETIP_NATIVE(sub_82252320, objTagGetShortestName);

// objTagGetFromName(name): the tag called name, by binary search over the sorted names after objTag_Null; 0
// (objTag_Null) for an empty or unknown name.
uint32_t objTagGetFromName(const char* name) {
  if (name[0] == 0) {
    return 0;
  }
  int32_t low = 0;
  int32_t high = kTagCount - 1;
  while (low <= high) {
    const int32_t middle = (low + high) >> 1;
    const int32_t order = gl::glStringCompare(objTagGetName(static_cast<uint32_t>(middle) + 1), name);
    if (order < 0) {
      low = middle + 1;
    } else if (order > 0) {
      high = middle - 1;
    } else {
      return middle == -1 ? 0 : static_cast<uint32_t>(middle + 1);
    }
  }
  return 0;
}
DETIP_NATIVE(sub_82252378, objTagGetFromName);

}  // namespace detip::native::obj
