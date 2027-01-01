// pinatajuice_floaticons, native: the icons that float above a pinata (its 40 icon assets, each with a fade): their
// construction from the icon table, the requirement icons, the tag images, the position above the pinata and their
// release, their tick (the highest priority icon fades in, the others out) and their draw: each visible icon added to
// the 2.5D sprite list with its fade as alpha, and their serialiser.

#include <algorithm>
#include <bit>
#include <cstring>

#include "game/asset/asset.h"
#include "game/pinatajuice/pinatajuice_support.h"
#include "game/requirements/requirements_types.h"
#include "game/serialise/serialise.h"
#include "ml/ml_fpu.h"
#include "core/native.h"

namespace detip::native::pinatajuice {

namespace {

namespace fpu = ml::fpu;

// The icon table (0x82BBC1D0): the asset reference of each icon, and whether the icon is used (+160). Icons 7 and 8 are
// the just for fun requirement icons, 10 pulses, and 15 is raised while 16 shows.
constexpr const char* kIconLabels[kFloatIconCount] = {
    "floaticon_happy", "floaticon_angry", "floaticon_dizzy", "floaticon_sad", "floaticon_sleepy", "floaticon_sick", "floaticon_sweetpest",
    "floaticon_justforfunresreq", "floaticon_justforfunbaitreq", "floaticon_maxcandiosity", "floaticon_randy", "floaticon_randyproblem",
    "floaticon_heartbroken", "floaticon_overjoyedsweet", "floaticon_confused", "floaticon_scared", "floaticon_scaredByAvatar", "floaticon_doctor",
    "floaticon_weeder", "floaticon_waterer", "floaticon_groundskeeper", "floaticon_groundskeepernight", "floaticon_harvester", "floaticon_builder",
    "floaticon_beggar", "floaticon_miner", "floaticon_professor", "floaticon_tinker", "floaticon_tinkerbronze", "floaticon_tinkersilver",
    "floaticon_tinkergold", "floaticon_costolot", "floaticon_hunter", "floaticon_postoffice", "floaticon_langston", "floaticon_inn",
    "floaticon_petshop", "floaticon_cloud", "floaticon_store", "floaticon_crate",
};
constexpr uint32_t kIconUsed[kFloatIconCount] = {
    0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
};
constexpr uint32_t kRequirementIcon = 7;
constexpr uint32_t kBaitRequirementIcon = 8;
constexpr uint32_t kPulsedIcon = 10;
constexpr uint32_t kStackedIcon = 15;

// The block after the icon table (0x82BBC310): the icons' height above the pinata (+4) and how far icon 15 is raised
// (+8).
constexpr float kIconHeight = 2.0f;
constexpr float kStackedRaise = 5.0f;

// The requirements a just for fun requirement icon comes from, and the tag of the icon when no check gives one.
constexpr uint32_t kRequirementResident = 5;
constexpr uint32_t kRequirementBait = 24;
constexpr char kRequirementIconTag[] = "aid_texture_common_notexturewarning";  // 0x8212E76C

constexpr char kGameTimeIcon[] = "icon_gametime";         // 0x8213B3E0
constexpr char kPlayerStateIcon[] = "icon_playerstate";   // 0x8213B3F0
constexpr char kPlayerAwardsIcon[] = "icon_playerawards";  // 0x8213B404

// The requirement checks, by requirement type (0x82BBC350): each may leave the icon's aid.
constexpr uint32_t kReqTypeCount = 44;
constexpr pinatajuiceReqIconFunc kRequirementChecks[kReqTypeCount] = {
    nullptr, pinatajuiceFloatIcons_meGetGameTimeIcon, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
    pinatajuiceFloatIcons_meGetImageFromTagGroupA, pinatajuiceFloatIcons_meGetPlayerStateIcon, pinatajuiceFloatIcons_meGetImageFromTagC, nullptr,
    nullptr, nullptr, pinatajuiceFloatIcons_meGetImageFromTagGroupB, nullptr, pinatajuiceFloatIcons_meGetPlayerAwardsIcon, nullptr,
    nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, pinatajuiceFloatIcons_meGetImageFromTagA, nullptr,
    pinatajuiceFloatIcons_meGetImageFromTagB, nullptr, pinatajuiceFloatIcons_meGetImageFromTagGroupA, nullptr, pinatajuiceFloatIcons_meGetPlayerStateIcon,
    nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
};

constexpr int32_t kNoIcon = -1;
constexpr float kAlphaScale = 255.0f;                                     // 0x82161110
constexpr float kDefaultIconSize = 2.5f;                                  // 0x820E75DC
constexpr float kDefaultIconHeight = std::bit_cast<float>(0x3F99999Au);  // 1.2, 0x821611E8
constexpr float kPulseLow = std::bit_cast<float>(0x3D4CCCCDu);           // 0.05, 0x820CC434
constexpr float kDefaultFadeIn = std::bit_cast<float>(0x3F4CCCCDu);      // 0.8 of the step, 0x8204CCD0
constexpr uint32_t kIconColour = 0xFFFFFFFFu;                             // the sprite colour (0x820E8FF8), its low byte the alpha

// The pulse of icon 10: its fade moved by its speed times the step, bouncing between 0.05 and 1 (the speed turns over
// at each end).
void TickPulse(pinatajuiceFloatIcons_s* icons, float step) {
  float& timer = icons->unitsAlpha[kPulsedIcon];
  const float speed = icons->pulseSpeed;
  const float value = timer + speed * step;
  timer = value;
  float bound = kPulseLow;
  if (!(value < bound)) {
    bound = 1.0f;
    if (!(value > bound)) {
      return;
    }
  }
  timer = bound;
  icons->pulseSpeed = speed * -1.0f;
}

// A fade moved toward 1 (up) or 0 by at most rate; whether it has arrived.
bool FadeIcon(float* timer, float rate, bool up) {
  const float value = *timer;
  const float least = -rate;
  const float gap = up ? 1.0f - value : -value;
  const float moved = std::min(std::max(least, gap), rate);
  const float next = moved + value;
  *timer = next;
  return up ? !(next < 1.0f) : !(next > 0.0f);
}

// The image of a tag group: the tag of the group's current entry when it has one, else tag 1, the group's use count
// dropped afterwards.
uint32_t TagGroupImage(const uint8_t* group, uint8_t* image) {
  support::supportPinataTagGroup_Unit_s* tags = support::supportPinataTagGroupOpenAssetEx(group, 1);
  const int32_t current = support::supportPinataTagGroupGetCurrent(tags);
  int32_t tag = 1;
  if (current < static_cast<int32_t>(support::supportPinataTagGroupGetTagCount(tags))) {
    const uint8_t* entry = support::supportPinataTagGroupGetTags(tags) + support::supportPinataTagGroupGetTagSize(tags) * static_cast<uint32_t>(current);
    std::memcpy(&tag, entry + 4, sizeof(tag));
  }
  const uint32_t result = ui::uiGameGetImageFromTag(tag, image);
  uint32_t* const uses = support::supportPinataTagGroupGetUses(tags);
  --*uses;
  return result;
}

}  // namespace

// pinatajuiceFloatIcons_meGetRequirementIconAid(juice, aid, requirementId) (name proposed): the requirement's checks
// run in turn (each may set the icon's aid); when none answers, the aid of the default requirement icon's tag. The
// requirements manager's use count drops either way.
void pinatajuiceFloatIcons_meGetRequirementIconAid(const pinatajuiceInst_s* juice, uint8_t* aid, uint32_t requirementId) {
  requirements::requirementsManagerUnit_s* manager = requirements::requirementsManagerOpen(juice->tag);
  const requirements::reqAnimal_Structure_s* requirement = requirements::requirementsManagerLookUp(manager, requirementId);
  uint32_t answered = 0;
  if (requirement != nullptr) {
    for (const requirements::reqAnimal_Structure_s* entry = requirement; entry->type != requirements::kEntryEnd; ++entry) {
      const uint32_t type = entry->type;
      const pinatajuiceReqIconFunc check = type < kReqTypeCount ? kRequirementChecks[type] : nullptr;
      if (check != nullptr) {
        answered = check(entry, aid);
      }
    }
  }
  RequirementsClose(manager);
  if (answered == 0) {
    char tag[kAidTextSize];
    libcmt::strncpy_s(tag, kAidTextSize, kRequirementIconTag, kAidTextSize - 1);
    asset::statsCommonGetStatsAidFromTag(tag, aid);
  }
}
DETIP_NATIVE(sub_82518418, pinatajuiceFloatIcons_meGetRequirementIconAid);

// pinatajuiceFloatIcons_meGetGameTimeIcon(requirement, aid): the game time icon's aid. Returns 1.
uint32_t pinatajuiceFloatIcons_meGetGameTimeIcon([[maybe_unused]] const requirements::reqAnimal_Structure_s* requirement, uint8_t* aid) {
  game::gameAssetRefGetAid(kGameTimeIcon, aid);
  return 1;
}
DETIP_NATIVE(sub_825184E0, pinatajuiceFloatIcons_meGetGameTimeIcon);

// pinatajuiceFloatIcons_meGetImageFromTagGroupA(requirement, image) (name proposed): the image of the entry's tag group,
// the check of GardenSurfaceCoverMultipleTagGroup (its surfaceTagGroup) and TargetIsOfTagGroup (its taggroup), which the
// original reads at the same place of both (+24).
uint32_t pinatajuiceFloatIcons_meGetImageFromTagGroupA(const requirements::reqAnimal_Structure_s* requirement, uint8_t* image) {
  const bool surface = requirement->type == requirements::kEntryGardenSurfaceCoverMultipleTagGroup;
  return TagGroupImage(surface ? requirement->gardenSurfaceCoverMultipleTagGroup.surfaceTagGroup : requirement->targetIsOfTagGroup.taggroup, image);
}
DETIP_NATIVE(sub_82518510, pinatajuiceFloatIcons_meGetImageFromTagGroupA);

// pinatajuiceFloatIcons_meGetPlayerStateIcon(requirement, aid): the player state icon's aid. Returns 1.
uint32_t pinatajuiceFloatIcons_meGetPlayerStateIcon([[maybe_unused]] const requirements::reqAnimal_Structure_s* requirement, uint8_t* aid) {
  game::gameAssetRefGetAid(kPlayerStateIcon, aid);
  return 1;
}
DETIP_NATIVE(sub_82518590, pinatajuiceFloatIcons_meGetPlayerStateIcon);

// pinatajuiceFloatIcons_meGetPlayerAwardsIcon(requirement, aid): the player awards icon's aid. Returns 1.
uint32_t pinatajuiceFloatIcons_meGetPlayerAwardsIcon([[maybe_unused]] const requirements::reqAnimal_Structure_s* requirement, uint8_t* aid) {
  game::gameAssetRefGetAid(kPlayerAwardsIcon, aid);
  return 1;
}
DETIP_NATIVE(sub_825185C0, pinatajuiceFloatIcons_meGetPlayerAwardsIcon);

// pinatajuiceFloatIcons_meGetImageFromTagGroupB(requirement, image) (name proposed): the image of the entry's tag group,
// the check of GardenContainsTagGroup (its taggroup).
uint32_t pinatajuiceFloatIcons_meGetImageFromTagGroupB(const requirements::reqAnimal_Structure_s* requirement, uint8_t* image) {
  return TagGroupImage(requirement->gardenContainsTagGroup.taggroup, image);
}
DETIP_NATIVE(sub_825185F0, pinatajuiceFloatIcons_meGetImageFromTagGroupB);

// pinatajuiceFloatIcons_meGetImageFromTagA(requirement, image) (name proposed): the image of the entry's tag, the check
// of GardenSurfaceCoverSingle.
uint32_t pinatajuiceFloatIcons_meGetImageFromTagA(const requirements::reqAnimal_Structure_s* requirement, uint8_t* image) {
  return ui::uiGameGetImageFromTag(requirement->gardenSurfaceCoverSingle.tag, image);
}
DETIP_NATIVE(sub_82518670, pinatajuiceFloatIcons_meGetImageFromTagA);

// pinatajuiceFloatIcons_meGetImageFromTagB(requirement, image) (name proposed): the image of the entry's tag, the check
// of GardenSurfaceCoverMultiple.
uint32_t pinatajuiceFloatIcons_meGetImageFromTagB(const requirements::reqAnimal_Structure_s* requirement, uint8_t* image) {
  return ui::uiGameGetImageFromTag(requirement->gardenSurfaceCoverMultiple.tag, image);
}
DETIP_NATIVE(sub_82518678, pinatajuiceFloatIcons_meGetImageFromTagB);

// pinatajuiceFloatIcons_meGetImageFromTagC(requirement, image) (name proposed): the image of the entry's tag, the check
// of TargetIsOfType.
uint32_t pinatajuiceFloatIcons_meGetImageFromTagC(const requirements::reqAnimal_Structure_s* requirement, uint8_t* image) {
  return ui::uiGameGetImageFromTag(requirement->targetIsOfType.tag, image);
}
DETIP_NATIVE(sub_82518680, pinatajuiceFloatIcons_meGetImageFromTagC);

// pinatajuiceFloatIconsConstruct(juice, icons): the icons cleared and each used icon of the table opened. The
// requirement icons (7 and 8) only open when the requirement icons show: in just for fun mode, for a juice of class 0
// whose requirements are open and have just for fun requirements.
void pinatajuiceFloatIconsConstruct(const pinatajuiceInst_s* juice, pinatajuiceFloatIcons_s* icons) {
  uint8_t aid[kAidSize];
  icons->pulseSpeed = 0.0f;
  icons->highestPriority = kNoIcon;
  icons->prevHighestPriority = kNoIcon;
  icons->fadesHaveCompleted = 0;
  icons->pulseActive = 0;
  if (kIconUsed[kRequirementIcon] != 0) {
    icons->justForFunEnabled = 0;
    if (player::playerInstGetJustForFunFlag() != 0 && juice != nullptr && juice->tagClass == 0) {
      requirements::requirementsManagerUnit_s* manager = requirements::requirementsManagerOpen(juice->tag);
      if (manager != nullptr) {
        const requirements::reqAnimal_Structure_s* set = manager->justForFun5;
        RequirementsClose(manager);
        icons->justForFunEnabled = set != nullptr ? 1u : 0u;
      } else {
        icons->justForFunEnabled = 0;
      }
    }
  }
  for (uint32_t icon = 0; icon < kFloatIconCount; ++icon) {
    icons->units[icon] = nullptr;
    icons->unitsAlpha[icon] = 0.0f;
    if (kIconUsed[icon] == 0) {
      continue;
    }
    if (icon == kRequirementIcon) {
      if (icons->justForFunEnabled == 0) {
        continue;
      }
      pinatajuiceFloatIcons_meGetRequirementIconAid(juice, aid, kRequirementResident);
    } else if (icon == kBaitRequirementIcon) {
      if (icons->justForFunEnabled == 0 || support::supportPinataTag_meIsDefaultName(juice->tag) == 0) {
        continue;
      }
      pinatajuiceFloatIcons_meGetRequirementIconAid(juice, aid, kRequirementBait);
    } else if (game::gameAssetRefGetAid(kIconLabels[icon], aid) == 0) {
      continue;
    }
    icons->units[icon] = static_cast<db::dbTexture_s*>(asset::assetManOpen_821D1CD0(aid));
  }
}
DETIP_NATIVE(sub_82518688, pinatajuiceFloatIconsConstruct);

// pinatajuiceFloatIconsDestruct(icons): every used icon's asset closed.
void pinatajuiceFloatIconsDestruct(pinatajuiceFloatIcons_s* icons) {
  for (uint32_t icon = 0; icon < kFloatIconCount; ++icon) {
    if (kIconUsed[icon] == 0 || icons->units[icon] == nullptr) {
      continue;
    }
    asset::assetManCloseData(icons->units[icon]);
    icons->units[icon] = nullptr;
  }
}
DETIP_NATIVE(sub_82518810, pinatajuiceFloatIconsDestruct);

// pinatajuiceFloatIconsSetIcon(icons, icon, aid) (name proposed): the icon's asset changed to aid: the old one closed
// and the new one opened when the aid is set and exists. Nothing happens when the aid is the icon's already. Retail
// asks the asset manager for the aid of the icon's slot rather than of its asset, which finds no unit and gives a
// cleared aid, so in effect only a cleared aid is taken as the icon's own; that is kept.
void pinatajuiceFloatIconsSetIcon(pinatajuiceFloatIcons_s* icons, uint32_t icon, const uint8_t* aid) {
  Ptr<db::dbTexture_s>* const slot = &icons->units[icon];
  uint8_t current[kAidSize];
  asset::assetManGetAidFromAsset(slot, current);
  if (std::memcmp(current, aid, kAidSize) == 0) {
    return;
  }
  if (*slot != nullptr) {
    asset::assetManCloseData(slot->get());
    *slot = nullptr;
  }
  if (IsAidSet(aid) && asset::assetDbExists(aid) != 0) {
    *slot = static_cast<db::dbTexture_s*>(asset::assetManOpen_821D1CD0(aid));
  }
}
DETIP_NATIVE(sub_82518D60, pinatajuiceFloatIconsSetIcon);

// pinatajuiceFloatIconsGetPos(icons, avatar, pos): where the icons float: the avatar's position (its head joint's x and
// z when the icons sit on the joint) raised by its height (its extent's height times its y scale) times the kind's
// icon height (a pinata's stats, a garden object's stats, else 1.2) plus the table's height.
void pinatajuiceFloatIconsGetPos(const pinatajuiceFloatIcons_s* icons, avatar::avatarInst_s* avatar, ml::mlVec* pos) {
  avatar::avatarPosGet(avatar, pos);
  const float height = avatar::avatarInstGetExtentHeight(avatar) * avatar::avatarInstGetScale(avatar)->y;
  if (icons->isBaseJointOverrideActive != 0) {
    ml::mlVec joint;
    if (avatar::avatarAnimJointGetPositionFromRef(avatar, 0, &joint, 0) != 0) {
      pos->x = joint.x;
      pos->z = joint.z;
    }
  }
  float iconHeight = kDefaultIconHeight;
  const uint32_t kind = avatar::avatarInstGetType(avatar);
  if (kind == 0 || kind == 2) {
    const pinatajuiceInst_s* juice = avatar::avatarInstGetJuice(avatar);
    iconHeight = stats::statsCommonGetFloatIconHeight(juice != nullptr ? JuiceStats(juice) : nullptr);
  } else if (kind == 5 || kind == 6) {
    const stats::statsManagerUnit_s* unit = avatar::avatarInstGetObjectStatsUnit(avatar);
    iconHeight = stats::statsCommonGetObjectFloatIconHeight(unit != nullptr ? unit->common.get() : nullptr);
  }
  pos->y += iconHeight * height + kIconHeight;
}
DETIP_NATIVE(sub_82518DF8, pinatajuiceFloatIconsGetPos);

// pinatajuiceFloatIconsTick(icons, step, rate): once the shown icon changes or a fade is still moving, the icon to show
// fades in (rate times the step, or 0.8 of the step for a rate of -1) and every other fades out (by rate times the
// step, or the step); icon 15 follows icon 16 while that shows, icon 10 pulses, and the icon to show is taken. While
// nothing changes and every fade has settled only the pulse runs. Returns whether the icon to show changed.
uint32_t pinatajuiceFloatIconsTick(pinatajuiceFloatIcons_s* icons, float step, float rate) {
  const bool changed = icons->prevHighestPriority != icons->highestPriority;
  if (!changed && icons->fadesHaveCompleted != 0) {
    icons->highestPriority = kNoIcon;
    if (icons->pulseActive != 0) {
      TickPulse(icons, step);
    }
    return 0;
  }
  icons->fadesHaveCompleted = 0;
  float fadeIn;
  float fadeOut;
  if (rate == -1.0f) {
    fadeOut = step;
    fadeIn = step * kDefaultFadeIn;
  } else {
    fadeIn = step * rate;
    fadeOut = fadeIn;
  }
  int32_t settled = 0;
  for (uint32_t icon = 0; icon < kFloatIconCount; ++icon) {
    const bool shown = icons->highestPriority == static_cast<int32_t>(icon);
    if (FadeIcon(&icons->unitsAlpha[icon], shown ? fadeIn : fadeOut, shown)) {
      ++settled;
    }
  }
  const float follow = icons->unitsAlpha[kStackedIcon + 1];
  if (follow > 0.0f) {
    icons->unitsAlpha[kStackedIcon] = follow;
  }
  if (icons->pulseActive != 0) {
    TickPulse(icons, step);
  }
  if (settled == static_cast<int32_t>(kFloatIconCount)) {
    icons->fadesHaveCompleted = 1;
  }
  const int32_t highest = icons->highestPriority;
  icons->highestPriority = kNoIcon;
  icons->prevHighestPriority = highest;
  return changed ? 1u : 0u;
}
DETIP_NATIVE(sub_82518870, pinatajuiceFloatIconsTick);

// pinatajuiceFloatIconsDraw(icons, pos, size): every used icon whose fade is above 0 added to the 2.5D sprite list at
// pos (its height no lower than -1; icon 15 raised while icon 16 shows), size by size (2.5 when it is -1), with the fade
// times 255 as its alpha. Nothing is drawn while a cutscene is allocated.
void pinatajuiceFloatIconsDraw(const pinatajuiceFloatIcons_s* icons, const ml::mlVec* pos, float size) {
  uint32_t colour = kIconColour;
  if (app::appGetAllocatedCutscenes() != 0) {
    return;
  }
  const float sizeUsed = size == -1.0f ? kDefaultIconSize : size;
  const ml::mlVec2 spriteSize = {sizeUsed, sizeUsed};
  for (uint32_t icon = 0; icon < kFloatIconCount; ++icon) {
    if (kIconUsed[icon] == 0) {
      continue;
    }
    const float timer = icons->unitsAlpha[icon];
    if (!(timer > 0.0f)) {
      continue;
    }
    // The original stores the 64 bit conversion and keeps its low byte as the colour's alpha.
    const float alpha = timer * kAlphaScale;
    colour = (colour & 0xFFFFFF00u) | static_cast<uint8_t>(fpu::ConvertToInt64TowardZero(static_cast<double>(alpha)));
    const bool raised = icon == kStackedIcon && kIconUsed[kStackedIcon] != 0 && icons->unitsAlpha[kStackedIcon + 1] > 0.0f;
    float y = pos->y;
    ml::mlVec spritePos = {pos->x, y, pos->z};
    if (!(y > -1.0f)) {
      y = -1.0f;
      spritePos.y = y;
    }
    if (raised) {
      spritePos.y = kStackedRaise + y;
    }
    draw::draw25dAddSprite(icons->units[icon], &spritePos, &spriteSize, 0.0f, colour);
  }
}
DETIP_NATIVE(sub_82518C00, pinatajuiceFloatIconsDraw);

// pinatajuiceFloatIcons_Serialise(stream, icons): the 40 fade timers in a serialising loop, the highest priority icon
// now and before (their results not kept), and the just for fun and base joint override flags. Returns 1.
int32_t pinatajuiceFloatIcons_Serialise(serialise::serialiseStream_s* stream, pinatajuiceFloatIcons_s* icons) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(pinatajuiceFloatIcons_s));
  stream->isSerialisingLoop = 1;
  for (uint32_t index = 0; index < kFloatIconCount; ++index) {
    RWFloat(stream, &icons->unitsAlpha[index], "unitsAlpha");
  }
  stream->isSerialisingLoop = 0;
  RWIntLeaveSuccess(stream, &icons->highestPriority, "highestPriority");
  RWIntLeaveSuccess(stream, &icons->prevHighestPriority, "prevHighestPriority");
  RWBool(stream, &icons->justForFunEnabled, "justForFunEnabled");
  RWBool(stream, &icons->isBaseJointOverrideActive, "isBaseJointOverrideActive");
  return 1;
}
DETIP_NATIVE(sub_82518F40, pinatajuiceFloatIcons_Serialise);

}  // namespace detip::native::pinatajuice
