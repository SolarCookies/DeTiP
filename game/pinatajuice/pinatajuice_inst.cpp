// pinatajuice_inst, native: a pinata's juice, the data every pinata thing carries (its owner, scale, properties, value
// and opponent): its construction and destruction, tick and rotation tick, its setters and getters, the scene insert,
// diggable surface and flag bookkeeping, its colour, carrying, memories and relationships, the rotation axis helpers,
// the scale codes, the model version, the float icon choice, the renaming and the serialisers.
//
// The juice's message handler is in pinatajuice_message_handler.cpp.

#include <algorithm>
#include <array>
#include <bit>
#include <cstring>

#include "game/action/action_inst.h"
#include "game/actor/actor_body.h"
#include "game/actor/actor_support.h"
#include "game/asset/asset.h"
#include "game/diggablesurface/diggablesurface.h"
#include "game/ds/ds_list.h"
#include "game/ds/ds_list2.h"
#include "game/ds/ds_serialise.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/ml/ml_angle.h"
#include "game/ml/ml_serialise.h"
#include "game/modding/variants/variant_traits.h"
#include "game/pinatajuice/pinatajuice_support.h"
#include "game/serialise/serialise.h"
#include "game/stats/stats.h"
#include "game/tags/tags.h"
#include "game/tags/tags_save.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_info/ui_xui_ingame_avatar_info_screen.h"
#include "ml/ml_constants.h"
#include "ml/ml_fpu.h"
#include "core/native.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::pinatajuice {

namespace {

namespace fpu = ml::fpu;

// The owners (pinatajuice_Owner_e) the juice tests: 11 to 13 fade a pinata that is no actor; 0, 12 and 15 affect the
// diggable surface on insert; 1, 3 and 11 add no tag to the garden budget; 5 inherits its species' memories.
constexpr int32_t kOwnerFadeFirst = 11;
constexpr int32_t kOwnerFadeLast = 13;
constexpr int32_t kOwnerNoBudgetA = 1;
constexpr int32_t kOwnerNoBudgetB = 3;
constexpr int32_t kOwnerNoBudgetC = 11;
constexpr int32_t kOwnerInheritsMemories = 5;

constexpr uint32_t kDirtyScale = 0x100;       // the avatar's net sync dirty flag of its scale
constexpr int32_t kDefIdGardenPinata = 22;    // objDefId_e of a garden pinata
constexpr uint32_t kCalloutNotDirected = 69;  // the callout a pinata the player does not direct gets on insert
constexpr int32_t kDirectedByPlayer = 1;
constexpr uint32_t kPropertyUnknown1 = 1;     // property 1, cleared at construction
constexpr uint32_t kPropertyPickedUp = 2;     // cleared when the pinata is put down
constexpr uint32_t kLocalUserGroup = 101;     // the key objIdIsLocal is asked with for the last director

// The relation adds (0x82BBBE34, by type): only a baby has one.
constexpr pinatajuiceRelationAddedFunc kRelationshipAdded[kRelationTypeCount] = {nullptr, meBabyAdded, nullptr, nullptr};

constexpr char kModelVersionTag[] = "default";  // 0x82115BCC, the 7 letters before a model's version number
constexpr uint32_t kModelVersionTagLength = 7;
constexpr char kFlagIconRef[] = "cloudIcon";        // 0x8213B7CC
constexpr char kJuiceCommonParamsRef[] = "juicecommonparams";  // 0x8213B7B8

constexpr float kOwnedAlpha = std::bit_cast<float>(0x3ECCCCCDu);          // 0.4, 0x820C9F6C
constexpr float kByteScale = 255.0f;                                      // 0x82161110
constexpr float kOneOver255 = std::bit_cast<float>(0x3B808081u);          // 0x82161114
constexpr double kTwoPi = std::bit_cast<double>(0x401921FB60000000ull);   // 0x821612B0
constexpr double kAlmostHalf = std::bit_cast<double>(0x3FDFFFFFF543388Full);  // 0x821611A0
constexpr float kRadToDeg = std::bit_cast<float>(0x42652EE0u);            // 0x821614C4
constexpr float kAxisStart = 45.0f;                                       // 0x820E74E4
constexpr float kAxisOne = 135.0f;                                        // 0x821616F0
constexpr float kAxisTwo = 225.0f;                                        // 0x821616EC
constexpr float kAxisThree = 315.0f;                                      // 0x821616E8
constexpr float kFlagHeight = 50.0f;                                      // 0x820E74EC
constexpr float kFlagRadiusScale = 2.5f;                                  // 0x820E75DC
constexpr float kSettleTolerance = std::bit_cast<float>(0x3A83126Fu);     // 0.001, 0x8204A4A0
constexpr float kStepTolerance = std::bit_cast<float>(0x3E99999Au);       // 0.3, 0x8210AA10
constexpr float kNoRate = -1.0f;                                          // 0x820F5ABC: the float icons' default rate and size

// The rotate flags and the ability the rotation gives back when it settles.
constexpr uint32_t kRotateBackwards = 1;
constexpr uint32_t kRotateSettle = 4;
constexpr uint32_t kAbilityRotate = 14;
constexpr int32_t kAxisCount = 4;

// The stats tables the juice copies: the ability table (its word at +776 set to say it came from the stats) and an
// action list per context.
constexpr uint32_t kAbilitiesSize = sizeof(action::actionAbilities_s);
constexpr uint32_t kAbilitiesFromStats = 776 / sizeof(uint32_t);
constexpr uint32_t kActionGroupSize = sizeof(action::actionList_s);
constexpr uint32_t kActionGroupCount = action::kActionContexts;
constexpr uint32_t kActionsSize = kActionGroupSize * kActionGroupCount;

// The tag classes with a requirements memory, and the tags (398 and 399) whose speech phrases come from their stats.
constexpr int32_t kClassMemory = 0;
constexpr int32_t kClassSpeaker = 2;
constexpr int32_t kTagFirstSpeaker = 398;
constexpr int32_t kTagLastSpeaker = 399;

// The float icons the properties ask for: 39 while fleeing or carried by no cursor, then the first property of the
// table, then the just for fun requirement icon (7 in the main garden, 8 elsewhere).
constexpr int32_t kNoIcon = -1;
constexpr int32_t kCarriedIcon = 39;
constexpr int32_t kRequirementIcon = 7;
constexpr int32_t kRequirementIconElsewhere = 8;
constexpr uint32_t kPropertyFlee = 0x4;
constexpr uint32_t kPropertyCarried = 0x8;
constexpr uint32_t kLocatorFloatIcons = 26;

// The float icon of each property, in the order the original tests them after the two carry properties.
struct PropertyIcon {
  uint32_t property;
  int32_t icon;
};
constexpr PropertyIcon kPropertyIcons[] = {
    {0x200000, 31}, {0x40000, 38}, {0x10, 17}, {0x20, 28}, {0x40, 29}, {0x80, 30}, {0x400, 27}, {0x20000, 23}, {0x8000, 20}, {0x10000, 21},
    {0x4000, 22}, {0x2000, 19}, {0x1000, 18}, {0x800, 17}, {0x80000, 25}, {0x100000, 26}, {0x400000, 6}, {0x8000000, 9},
};

// The renaming: the message telling the player (291), the player stats it sets and reads, the newborn species, and the
// happy meter event a naming gives.
constexpr uint32_t kMsgRenamed = 291;
constexpr uint32_t kStatNamingNewborn = 9184;
constexpr uint32_t kStatNamedResident = 9109;
constexpr uint32_t kStatNamedOther = 9110;
constexpr int32_t kTagNewbornSpecies = 65;
constexpr uint32_t kHappyEventNamed = 35;
constexpr uint32_t kHappyNamed = 32000;
constexpr uint32_t kHappyNamedNewborn = 13;

// The message telling the player of a new name (291).
struct RenamedMsg {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> avatar;
  Ptr<char16_t> name;
};

// The session key a new juice starts with.
constexpr uint8_t kSessionKeyUnset = 0xFE;

// The stats data of the avatar's juice, null when it has none.
const stats::statsCommon_s* AvatarStats(const avatar::avatarInst_s* avatar) {
  const pinatajuiceInst_s* juice = avatar::avatarInstGetJuice(avatar);
  return juice != nullptr ? JuiceStats(juice) : nullptr;
}

// Whether the owner adds no tag to the garden budget.
bool IsBudgetFree(int32_t owner) {
  return owner == kOwnerNoBudgetA || owner == kOwnerNoBudgetB || owner == kOwnerNoBudgetC;
}

// A dsList_s with room for one block, its header and the block in one allocation.
ds::dsList_s* NewSingleBlockList(uint32_t blockSize) {
  ds::dsList_s* list = static_cast<ds::dsList_s*>(gl::glMemAlloc(static_cast<uint32_t>(ds::kListHeaderSize) + blockSize));
  uint8_t* const first = reinterpret_cast<uint8_t*>(list) + ds::kListHeaderSize;
  list->blockSize = static_cast<uint16_t>(blockSize);
  list->allocSize = 1;
  list->base = first;
  list->listSize = 0;
  list->top = first;
  list->max = first + blockSize;
  return list;
}

// A requirements memory unit: a word pointing at a list of one 36 byte memory.
requirements::requirementsMemoryUnit_s* NewMemoryUnit() {
  requirements::requirementsMemoryUnit_s* unit = static_cast<requirements::requirementsMemoryUnit_s*>(gl::glMemAlloc(sizeof(requirements::requirementsMemoryUnit_s)));
  unit->memory = NewSingleBlockList(sizeof(requirements::requirementsMemory_s));
  return unit;
}

// A buffer the juice owns freed and its pointer cleared.
template <typename T>
void FreeOwned(Ptr<T>& buffer) {
  if (buffer != nullptr) {
    gl::glMemFree(buffer.get());
    buffer = nullptr;
  }
}

// The cursor of a scene's ui game workspace in slot (0 the shown display's, 1 the other), null without a scene.
cursor::cursorInst_s* SceneCursor(const app::appScene_s* scene, uint32_t slot) {
  if (scene == nullptr) {
    return nullptr;
  }
  return scene::scenePinataGetUiGameCursor(app::appSceneGetPinata(scene), slot);
}

// The avatar the scene's cursor in slot shows, null for none.
const avatar::avatarInst_s* SceneCursorAvatar(const app::appScene_s* scene, uint32_t slot) {
  const cursor::cursorInst_s* cursor = SceneCursor(scene, slot);
  return cursor != nullptr ? cursor::cursorInstGetDisplayAvatar(cursor) : nullptr;
}

// The juice's tag, class and owner from the create params, its scales, times and flags, a random global id, the tag
// and class told to the avatar (and the age, unless restoring), no opponent, the model version from the avatar's
// model, and tame unless its shortest name says it is a pest.
void ConstructIdentity(pinatajuiceInst_s* juice, const pinatajuiceCreateParams_s* params, avatar::avatarInst_s* avatar, uint32_t restoring) {
  juice->avatar = avatar;
  const int32_t tag = params->tag;
  juice->tag = tag;
  juice->tagClass = support::supportPinataTagClassify(tag);
  juice->gameScale = 1.0f;
  juice->creationPlayedTime = params->creationPlayedTime;
  juice->age = params->age;
  const int32_t owner = params->owner;
  juice->health = 1.0f;
  juice->owner = owner;
  juice->props = 0;
  juice->isAffectingDiggableSurface = 0;
  juice->isAffectingAStar = 0;
  juice->dontAffectAStarUponInsert = 0;
  juice->renamedByUser = 0;
  juice->interactionPossible = 1;
  juice->tagBeforeTransmute = 1;
  juice->isSubjectOfSpecialAbility = 0;
  juice->nameColour = 0xFFFFFFFFu;
  xnet::XNetRandom(juice->globalId, sizeof(juice->globalId));
  avatar::avatarInstSetTag(avatar, juice->tag);
  avatar::avatarInstSetType(avatar, static_cast<uint32_t>(juice->tagClass));
  if (restoring == 0) {
    avatar::avatarInstSetAge(avatar, juice->age);
  }
  ClearGameId(&juice->opponentId);
  juice->modelVersionId = pinatajuiceSetModelVersion(avatar::avatarModelGetDbModelAid(avatar));
  const int32_t classified = juice->tag;
  uint32_t tame = 1;
  if (support::supportPinataTagClassify(classified) == 0) {
    if (tags::IsSour(classified)) {
      tame = 0;
    }
  }
  juice->tame = tame;
}

// No tint (full alpha and scale, a blend of 1/255), the axis closest to the avatar's yaw, and the rotation rates of the
// common params.
void ConstructColourAndRotation(pinatajuiceInst_s* juice, const pinatajuiceCommonParams_s* common) {
  juice->colour.alpha = 1.0f;
  juice->colour.persistentAlphaScalar = 1.0f;
  juice->colour.useOpaqueDithering = 0;
  juice->colour.persistentRGB = 0;
  juice->colour.blend = kOneOver255;
  juice->colour.rgb = kNoColour;
  juice->rotate.axis = meGetAxisClosestToCurrentAngle(juice);
  juice->rotate.flags = 0;
  juice->rotate.rotRate = common->rotRate;
  juice->pickup.oldDeflectMask = kNoDeflectMask;
  juice->rotate.autoRotRate = common->autoRotRate;
  juice->pickup.hitResolverDisabled = 0;
}

// Nothing carried or carrying (property 1 cleared too, and no drop or select on landing), then the carrier and the
// avatar being picked up of the create params, when it names them.
void ConstructCarrying(pinatajuiceInst_s* juice, const pinatajuiceCreateParams_s* params) {
  pinatajuiceClearPickedUp(juice);
  juice->pickup.pickingUp.avatar = nullptr;
  ClearGameId(&juice->pickup.pickingUp.id);
  const uint32_t properties = juice->props & ~kPropertyUnknown1;
  juice->dropOnLanding = 0;
  juice->selectOnLanding = 0;
  juice->props = properties;
  avatar::avatarInst_s* carrier = params->pickedUpBy;
  if (carrier != nullptr) {
    pinatajuiceSetPickedUpByAvatar(juice, carrier);
  }
  avatar::avatarInst_s* picking = params->pickingUp;
  if (picking != nullptr) {
    juice->pickup.pickingUp.avatar = picking;
    CopyGameId(&juice->pickup.pickingUp.id, avatar::avatarInstGetGameId(picking));
  }
}

// The ability table and the action lists copied in from the action assets the stats name (the abilities asset, then
// from the interface asset the list asset of each context that has one), and the basic value. aid is the asset id
// buffer the construction shares.
void LoadAbilitiesAndActions(pinatajuiceInst_s* juice, const stats::statsCommon_s* data, uint8_t* aid) {
  std::memcpy(aid, stats::statsCommonGetAbilitiesAid(data), kAidSize);
  juice->abilities = static_cast<uint32_t*>(gl::glMemAlloc(kAbilitiesSize));
  const auto* abilities = static_cast<const action::actionAbilities_s*>(asset::assetManOpen_821D1CD0(aid));
  *reinterpret_cast<action::actionAbilities_s*>(juice->abilities.get()) = *abilities;
  asset::assetManCloseData(abilities);
  juice->abilities[kAbilitiesFromStats] = 1;
  std::memcpy(aid, stats::statsCommonGetActionGroupsAid(data), kAidSize);
  uint8_t* actions = static_cast<uint8_t*>(gl::glMemAlloc(kActionsSize));
  juice->actions = actions;
  gl::glMemClear1(actions, 0, kActionsSize);
  auto* const contexts = reinterpret_cast<action::actionList_s*>(actions);
  const auto* lists = static_cast<const action::actionInterfaceAids_s*>(asset::assetManOpen_821D1CD0(aid));
  for (uint32_t context = 0; context < kActionGroupCount; ++context) {
    const uint8_t* listAid = lists->lists[context];
    if (!IsAidSet(listAid)) {
      continue;
    }
    const auto* list = static_cast<const action::actionList_s*>(asset::assetManOpen_821D1CD0(listAid));
    contexts[context] = *list;
    asset::assetManCloseData(list);
  }
  asset::assetManCloseData(lists);
  juice->basicValue = stats::statsCommonGetBasicValue(data);
}

// The stats opened, the requirements of an actor, and from the stats data the reaction tag group, the abilities, the
// actions and the basic value (all cleared without stats).
void ConstructStats(pinatajuiceInst_s* juice, const avatar::avatarInst_s* avatar) {
  juice->pickup.offset = 0.0f;
  juice->statsUnit = stats::meLoadStats(juice->tag);
  if (IsActorKind(avatar)) {
    juice->requirementsUnit = requirements::requirementsManagerOpen(juice->tag);
  } else {
    juice->requirementsUnit = nullptr;
  }
  const stats::statsManagerUnit_s* unit = juice->statsUnit;
  if (unit == nullptr) {
    juice->reactionUnit = nullptr;
    juice->abilities = nullptr;
    juice->actions = nullptr;
    juice->basicValue = 0;
    return;
  }
  const stats::statsCommon_s* data = unit->common;
  uint8_t aid[kAidSize];
  if (stats::statsCommonGetReactionAssetId(data, aid) != 0) {
    juice->reactionUnit = support::supportPinataTagGroupOpenAssetEx(aid, 1);
  }
  LoadAbilitiesAndActions(juice, data, aid);
}

// For a pinata of this box, every value multiplier back to 1 and every value bonus back to 0, each change told and the
// relations synced. A NaN multiplier is set to 1 too.
void ResetValue(pinatajuiceInst_s* juice) {
  for (uint32_t index = 0; index < kValueMultiplierCount; ++index) {
    if (!IsLocal(juice->avatar)) {
      continue;
    }
    float& multiplier = juice->extraValueBreakdown.multiply[index];
    if (multiplier == 1.0f) {
      continue;
    }
    multiplier = 1.0f;
    support::supportPinataMsg_Send_ValueChanged(juice->avatar);
    pinatajuice_meSyncDirtyRelations(juice);
  }
  for (uint32_t index = 0; index < kValueBonusCount; ++index) {
    int32_t& bonus = juice->extraValueBreakdown.add[index];
    if (!IsLocal(juice->avatar) || bonus == 0) {
      continue;
    }
    bonus = 0;
    support::supportPinataMsg_Send_ValueChanged(juice->avatar);
    pinatajuice_meSyncDirtyRelations(juice);
  }
}

// A new pinata (not restoring): the game scale of the create params, the avatar's matrix built, and its tag added to
// the garden budget when the active scene has a garden and the owner adds to it.
void PlaceNew(pinatajuiceInst_s* juice, const pinatajuiceCreateParams_s* params) {
  pinatajuiceSetGameScale(juice, static_cast<double>(params->gameScale));
  avatar::avatarMtxBuild(juice->avatar);
  const app::appScene_s* scene = app::appSceneGetSceneInState(1);
  if (scene == nullptr || scene::scenePinataGetGardenMain(app::appSceneGetPinata(scene)) == nullptr) {
    return;
  }
  if (IsBudgetFree(juice->owner)) {
    return;
  }
  garden::gardenBudgetAddTag(juice->tag, juice->tagClass);
}

// A new pinata of owner 5 takes the memories of the first free resident slot of its species in the scene's visitor
// generator (one holding a memory that no pinata took yet) and claims the slot with its game id.
void InheritMemories(pinatajuiceInst_s* juice, const app::appScene_s* scene, requirements::requirementsMemoryUnit_s* memory) {
  const generator2::generator2Generator_s* generator = scene::scenePinataGetGenerator(app::appSceneGetPinata(scene));
  if (generator == nullptr) {
    return;
  }
  const int32_t tag = juice->tag;
  generator2::generator2ActiveList_s* activeList = generator->activeList;
  if (support::supportPinataTagClassify(tag) != 0) {
    return;
  }
  generator2::generator2ActivationData_s* record = &activeList->activeData[tags::SpeciesOf(tag)];
  if (record->isUsable == 0) {
    return;
  }
  for (generator2::generator2ActivationResidentData_s& slot : record->residentReqData) {
    if (slot.memory == nullptr || slot.usedByUniqueId != 0) {
      continue;
    }
    requirements::requirementsMemoryCopyMemories(slot.memory, memory, nullptr);
    slot.usedByUniqueId = avatar::avatarInstGetGameId(juice->avatar)->id;
    return;
  }
}

// The requirements memory of an animal (class 0, which inherits memories when new and of owner 5) or of class 2 (whose
// tags 398 and 399 set up their speech phrases from the stats' pattern); other classes have none.
void ConstructMemory(pinatajuiceInst_s* juice, const app::appScene_s* scene, uint32_t restoring) {
  const int32_t tagClass = juice->tagClass;
  if (tagClass == kClassMemory) {
    requirements::requirementsMemoryUnit_s* memory = NewMemoryUnit();
    juice->memoryRequirements = memory;
    if (restoring == 0 && juice->owner == kOwnerInheritsMemories) {
      InheritMemories(juice, scene, memory);
    }
    return;
  }
  if (tagClass != kClassSpeaker) {
    return;
  }
  requirements::requirementsMemoryUnit_s* memory = NewMemoryUnit();
  const int32_t tag = juice->tag;
  juice->memoryRequirements = memory;
  if (tag < kTagFirstSpeaker || tag > kTagLastSpeaker) {
    return;
  }
  stats::statsManagerUnit_s* unit = stats::meLoadStats(tag);
  char pattern[kAidTextSize];
  libcmt::strncpy_s(pattern, kAidTextSize, stats::statsCommonGetSpeechPattern(unit != nullptr ? unit->common.get() : nullptr), kAidTextSize - 1);
  support::supportPinataSpeechphraseListInit(tag, pattern);
  // Retail quirk: without a unit the original lowers the word at guest address 8; natively there is nothing to lower.
  if (unit != nullptr) {
    StatsClose(unit);
  }
}

// The display's defaults: nothing shown, the -1 fields unset.
void ResetDisplay(pinatajuiceDisplay_s* display) {
  display->shown = 0;
  display->showMeter = 0;
  display->unknown_10 = -1;
  display->nameIndex = -1;
  display->unknown_24 = -1;
  display->unknown_08 = 0;
  display->meterMin = 0;
  display->meterMax = 0;
  display->maxListItems = 0;
  display->showList = 0;
  display->unknown_28 = -1;
}

// The rest: the display, the runtime from the stats, no name or label, the relation lists, the creator, the
// interaction control keyed to the avatar, the expression params, and the status, notify and flag fields cleared.
void ConstructRest(pinatajuiceInst_s* juice, const pinatajuiceCreateParams_s* params, const avatar::avatarInst_s* avatar, uint32_t restoring) {
  const stats::statsManagerUnit_s* unit = juice->statsUnit;
  ResetDisplay(&juice->display);
  if (unit != nullptr) {
    meSetupHasFlags(juice, &juice->runtime);
    meSetupAnimDistances(juice, &juice->runtime);
  }
  juice->originalOwnersLabelData = nullptr;
  juice->labelTexOverride = nullptr;
  juice->labelIsPlayerLabel = 0;
  juice->userDefinedName = nullptr;
  juice->juiceRelations.units = NewSingleBlockList(sizeof(pinatajuiceRelationsUnit_s));
  juice->juiceRelations.saveUnits = NewSingleBlockList(sizeof(pinatajuiceRelationsSaveUnit_s));
  juice->creator = params->creator;
  const uint8_t key = avatar::avatarInstGetGameId(avatar)->key;
  for (pinatajuiceInteractionEntry_s& entry : juice->interactionCtrl.entries) {
    entry.key = key;
    entry.value = 0;
  }
  juice->speechevents.expression = pinatajuiceExpressionGetParams(juice->tagClass, juice->tag);
  juice->speechevents.statusLocked = 0;
  juice->speechevents.unknown_1C[0] = 0;
  juice->speechevents.unknown_1C[1] = 0;
  juice->sessionKey = kSessionKeyUnset;
  juice->objToNotifyOnSceneInsert = nullptr;
  juice->isFlagged = 0;
  juice->flaggedIcon = nullptr;
  if (restoring == 0) {
    juice->highestReportedStatus = 0;
  }
}

// The just for fun requirement icon: 7 in the main garden, 8 in another scene, for a juice of class 0 in a scene whose
// species has just for fun requirements and whose avatar (of type 0 or 2) has a body that is not hidden. kNoIcon
// otherwise, and while the tutorial is frozen.
int32_t RequirementIcon(const pinatajuiceInst_s* juice) {
  if (player::playerInstGetJustForFunFlag() == 0 || ui::uiTutorialGetFrozen() != 0) {
    return kNoIcon;
  }
  app::appScene_s* scene = avatar::avatarInstGetScene(juice->avatar);
  if (scene == nullptr || juice->tagClass != 0) {
    return kNoIcon;
  }
  requirements::requirementsManagerUnit_s* unit = requirements::requirementsManagerOpen(juice->tag);
  if (unit == nullptr) {
    return kNoIcon;
  }
  const requirements::reqAnimal_Structure_s* justForFun = unit->justForFun5;
  RequirementsClose(unit);
  if (justForFun == nullptr) {
    return kNoIcon;
  }
  const avatar::avatarInst_s* avatar = juice->avatar;
  const uint32_t kind = avatar::avatarInstGetType(avatar);
  if (kind != 0 && kind != 2) {
    return kNoIcon;
  }
  const entity::entityBodyPinataInst_s* body = avatar::avatarInstGetBody(avatar);
  if (body == nullptr || entity::entityBodyGetHidden(body) != 0) {
    return kNoIcon;
  }
  return support::supportSceneIsThisTheMainGardenScene(scene) == 0 ? kRequirementIconElsewhere : kRequirementIcon;
}

// The float icon for the juice's properties, kNoIcon for none.
int32_t FloatIconFor(const pinatajuiceInst_s* juice, uint32_t properties) {
  if ((properties & kPropertyFlee) != 0) {
    return kCarriedIcon;
  }
  if ((properties & kPropertyCarried) != 0) {
    return cursor::cursorMainGetCursorCarryingAvatar(juice->avatar) == nullptr ? kCarriedIcon : kNoIcon;
  }
  for (const PropertyIcon& entry : kPropertyIcons) {
    if ((properties & entry.property) != 0) {
      return entry.icon;
    }
  }
  return RequirementIcon(juice);
}

}  // namespace

// pinatajuiceCountsInGardenBudget(juice) (native only, pinatajuice.h).
bool pinatajuiceCountsInGardenBudget(const pinatajuiceInst_s* juice) {
  return !IsBudgetFree(juice->owner);
}

// pinatajuiceGetPickingUp(juice): the avatar the juice's pinata is picking up, looked up by its game id the first time.
avatar::avatarInst_s* pinatajuiceGetPickingUp(pinatajuiceInst_s* juice) {
  pinatajuiceCarrier_s& picking = juice->pickup.pickingUp;
  if (picking.avatar == nullptr && picking.id.id != 0) {
    picking.avatar = game::gameIdFindOwner(&picking.id, 1, 1);
  }
  return picking.avatar;
}
DETIP_NATIVE(sub_82519EA8, pinatajuiceGetPickingUp);

// pinatajuiceSetOwner(juice, owner): the owner set; owners 11 to 13 fade a pinata that is no actor to 0.4, any other
// owner shows it whole.
void pinatajuiceSetOwner(pinatajuiceInst_s* juice, int32_t owner) {
  juice->owner = owner;
  if (owner >= kOwnerFadeFirst && owner <= kOwnerFadeLast && !IsActorKind(juice->avatar)) {
    juice->colour.persistentAlphaScalar = kOwnedAlpha;
    return;
  }
  juice->colour.persistentAlphaScalar = 1.0f;
}
DETIP_NATIVE(sub_82519F00, pinatajuiceSetOwner);

// pinatajuiceSetGameScale(juice, gameScale): the game scale kept, and the avatar's scale (times the stats' scale unless
// the stats fix it) set, its scale marked dirty and its matrix invalid, when it changed. The scale arrives as a double
// and is compared as one.
void pinatajuiceSetGameScale(pinatajuiceInst_s* juice, double gameScale) {
  const stats::statsCommon_s* params = JuiceStats(juice);
  juice->gameScale = static_cast<float>(gameScale);
  double scale = gameScale;
  if (params != nullptr && stats::statsCommonGetFixedScale(params) == 0) {
    scale = static_cast<double>(static_cast<float>(static_cast<double>(stats::statsCommonGetScale(params)) * scale));
  }
  avatar::avatarInst_s* avatar = juice->avatar;
  ml::mlVec* avatarScale = avatar::avatarInstGetScale(avatar);
  if (static_cast<double>(avatarScale->x) == scale && static_cast<double>(avatarScale->y) == scale && static_cast<double>(avatarScale->z) == scale) {
    return;
  }
  uint32_t* const dirty = avatar::avatarInstGetNetSyncDirtyFlags(avatar);
  *dirty |= kDirtyScale;
  avatarScale->z = static_cast<float>(scale);
  *avatar::avatarInstGetMtxIsValid(avatar) = 0;
  avatarScale->y = static_cast<float>(scale);
  avatarScale->x = static_cast<float>(scale);
}
DETIP_NATIVE(sub_82519F68, pinatajuiceSetGameScale);

// pinatajuiceSetProperties(juice, props): properties added; a host sends the change for a pinata in a scene, unless a
// local only property is among them.
void pinatajuiceSetProperties(pinatajuiceInst_s* juice, uint32_t props) {
  const uint32_t old = juice->props;
  const uint32_t properties = old | props;
  if (properties == old) {
    return;
  }
  juice->props = properties;
  if (live::liveSessionInstIsHosting(0) == 0) {
    return;
  }
  avatar::avatarInst_s* avatar = juice->avatar;
  if (avatar::avatarInstGetScene(avatar) == nullptr || (props & kPropertiesLocalOnly) != 0) {
    return;
  }
  pinatajuiceNetSyncSendProperty(avatar, properties);
}
DETIP_NATIVE(sub_82519FF0, pinatajuiceSetProperties);

// pinatajuiceClearProperties(juice, props): properties taken away; a host sends the change, unless a local only
// property is among them.
void pinatajuiceClearProperties(pinatajuiceInst_s* juice, uint32_t props) {
  const uint32_t old = juice->props;
  const uint32_t properties = old & ~props;
  if (properties == old) {
    return;
  }
  juice->props = properties;
  if (live::liveSessionInstIsHosting(0) == 0 || (props & kPropertiesLocalOnly) != 0) {
    return;
  }
  pinatajuiceNetSyncSendProperty(juice->avatar, properties);
}
DETIP_NATIVE(sub_8251A060, pinatajuiceClearProperties);

// pinatajuiceSetBasicValue(juice, basicValue): for a pinata of this box, its basic value (clamped to -63..65472) set,
// the change told and the relations synced.
void pinatajuiceSetBasicValue(pinatajuiceInst_s* juice, int32_t basicValue) {
  int32_t value = basicValue;
  if (value < -63) {
    value = -63;
  } else if (value > 65472) {
    value = 65472;
  }
  avatar::avatarInst_s* avatar = juice->avatar;
  if (!IsLocal(avatar) || juice->basicValue == value) {
    return;
  }
  juice->basicValue = value;
  support::supportPinataMsg_Send_ValueChanged(avatar);
  pinatajuice_meSyncDirtyRelations(juice);
}
DETIP_NATIVE(sub_8251A150, pinatajuiceSetBasicValue);

// pinatajuiceSetValueBonus(juice, type, value) (IDA calls it pinatajuiceGetValueBonus): for a pinata of this box, a
// value bonus set (a negative one stored as 0), the change told and the relations synced.
void pinatajuiceSetValueBonus(pinatajuiceInst_s* juice, uint32_t type, int32_t value) {
  if (!IsLocal(juice->avatar)) {
    return;
  }
  int32_t& bonus = juice->extraValueBreakdown.add[type];
  if (bonus == value) {
    return;
  }
  bonus = value;
  if (value < 0) {
    bonus = 0;
  }
  support::supportPinataMsg_Send_ValueChanged(juice->avatar);
  pinatajuice_meSyncDirtyRelations(juice);
}
DETIP_NATIVE(sub_8251A2F8, pinatajuiceSetValueBonus);

// pinatajuiceSetValueMultiplier(juice, type, value) (IDA calls it pinatajuiceSetValueBonus): for a pinata of this box,
// a value multiplier set, the change told and the relations synced. The value arrives as a double and is compared as
// one.
void pinatajuiceSetValueMultiplier(pinatajuiceInst_s* juice, uint32_t type, double value) {
  avatar::avatarInst_s* avatar = juice->avatar;
  if (!IsLocal(avatar)) {
    return;
  }
  float& multiplier = juice->extraValueBreakdown.multiply[type];
  if (static_cast<double>(multiplier) == value) {
    return;
  }
  multiplier = static_cast<float>(value);
  support::supportPinataMsg_Send_ValueChanged(avatar);
  pinatajuice_meSyncDirtyRelations(juice);
}
DETIP_NATIVE(sub_8251A378, pinatajuiceSetValueMultiplier);

// pinatajuice_meSyncDirtyRelations(juice) (name proposed; IDA calls it pinatajuiceSetValueMultiplier): a garden pinata
// (def id 22, in a scene that is no sub garden) whose first property byte has bit 0 sends its extra values and clears
// its dirty relations bit.
void pinatajuice_meSyncDirtyRelations(pinatajuiceInst_s* juice) {
  avatar::avatarInst_s* avatar = juice->avatar;
  if (avatar::avatarInstGetScene(avatar) == nullptr || obj::objInstIsDerivedFrom(AsObjInst(avatar), kDefIdGardenPinata) == 0) {
    return;
  }
  // The original tests the low bit of the properties' first byte in guest order, bit 24 of the word.
  if (support::supportSceneIsThisASubGardenScene(avatar::avatarInstGetScene(avatar)) != 0 || (juice->props & kPropertyDirtyRelations) == 0) {
    return;
  }
  pinatajuiceNetSyncSendExtraValues(juice);
  const uint32_t flags = juice->props;
  const uint32_t cleared = flags & ~kPropertyDirtyRelations;
  if (cleared != flags) {
    juice->props = cleared;
  }
}
DETIP_NATIVE(sub_8251A3E8, pinatajuice_meSyncDirtyRelations);

// pinatajuiceSetOpponent(juice, opponent): the opponent's game id copied in, or cleared without one.
void pinatajuiceSetOpponent(pinatajuiceInst_s* juice, const avatar::avatarInst_s* opponent) {
  if (opponent == nullptr) {
    ClearGameId(&juice->opponentId);
    return;
  }
  CopyGameId(&juice->opponentId, avatar::avatarInstGetGameId(opponent));
}
DETIP_NATIVE(sub_8251A470, pinatajuiceSetOpponent);

// pinatajuiceInstOnSceneInsert(juice): the juice's insert function called with whether the pinata shows (on the A*
// graph, not kept off it, and its stats do not keep it hidden); a wild, egg or fertiliser pinata that is in place starts
// affecting the diggable surface, and a pinata the player does not direct gets callout 69.
void pinatajuiceInstOnSceneInsert(pinatajuiceInst_s* juice) {
  const pinatajuiceOnInsertFunc onInsert = juice->onInsert;
  if (onInsert != nullptr) {
    avatar::avatarInst_s* avatar = juice->avatar;
    const stats::statsCommon_s* stats = AvatarStats(avatar);
    const bool visible = juice->dontAffectAStarUponInsert == 0 && juice->isAffectingAStar != 0 && (stats == nullptr || stats::statsCommonGetStaysHidden(stats) == 0);
    onInsert(avatar, visible ? 1u : 0u);
  }
  const int32_t owner = juice->owner;
  if ((owner == 0 || owner == 12 || owner == 15) && juice->isAffectingDiggableSurface == 0 && juice->dontAffectAStarUponInsert == 0) {
    pinatajuiceAffectDiggableSurface(juice, juice->avatar, 1);
  }
  if (juice->tagBeforeTransmute != kDirectedByPlayer) {
    avatar::avatarInst_s* avatar = juice->avatar;
    avatar::avatarCalloutExec(avatar::avatarInstGetCallouts(avatar), kCalloutNotDirected, nullptr, nullptr, avatar, avatar);
  }
}
DETIP_NATIVE(sub_825199D8, pinatajuiceInstOnSceneInsert);

// pinatajuiceAffectDiggableSurface(juice, avatar, affect): whether the pinata affects the diggable surface changed: the
// surface's monitor told, when the avatar's garden scene has one.
void pinatajuiceAffectDiggableSurface(pinatajuiceInst_s* juice, avatar::avatarInst_s* avatar, uint32_t affect) {
  if (juice->isAffectingDiggableSurface == affect) {
    return;
  }
  const pinatajuiceInst_s* avatarJuice = avatar::avatarInstGetJuice(avatar);
  if (avatarJuice == nullptr || avatarJuice->garden == nullptr) {
    return;
  }
  diggablesurface::diggablesurfaceInst_s* surface = SceneSurface(JuiceScene(avatarJuice));
  if (surface != nullptr) {
    diggablesurface::diggableSurfaceMonitorAvatar(surface, avatar, affect);
  }
  juice->isAffectingDiggableSurface = affect;
}
DETIP_NATIVE(sub_8251A0C0, pinatajuiceAffectDiggableSurface);

// pinatajuiceGetValue(juice) (name proposed): the pinata's value: its basic value times the nine multipliers, plus the
// six bonuses, toward zero.
int32_t pinatajuiceGetValue(const pinatajuiceInst_s* juice) {
  const pinatajuiceValueExtra_s& extra = juice->extraValueBreakdown;
  float product = extra.multiply[0] * static_cast<float>(juice->basicValue);
  for (uint32_t index = 1; index < kValueMultiplierCount; ++index) {
    product *= extra.multiply[index];
  }
  if (const float price = modding::variants::VariantPriceOf(juice); price != 1.0f) {  // native only: a mod's variant
    product *= price;
  }
  float value = static_cast<float>(extra.add[0]) + product;
  for (uint32_t bonus = 1; bonus < kValueBonusCount; ++bonus) {
    value += static_cast<float>(extra.add[bonus]);
  }
  return fpu::ConvertToInt32TowardZero(static_cast<double>(value));
}
DETIP_NATIVE(sub_8251A1E0, pinatajuiceGetValue);

// pinatajuiceColourApply(juice): the juice's colour on its avatar: the blend (as a byte) in the three tint bytes and the
// colour with its alpha scaled, or no tint at a blend of zero; the avatar tinted when dithering is forced or the
// persistent alpha is above zero. The colour word goes into the draw colour's bytes as the guest's stw leaves them (until
// 2026-12-19 the host word's bytes went in, so red and alpha, green and blue changed places: a white tint fading out
// showed as cyan, its alpha in the red byte).
void pinatajuiceColourApply(pinatajuiceInst_s* juice) {
  const uint32_t colour = juice->colour.rgb;
  avatar::avatarInst_s* avatar = juice->avatar;
  const float scale = juice->colour.alpha;
  const float alpha = juice->colour.persistentAlphaScalar;
  const uint8_t brightness = static_cast<uint8_t>(fpu::ConvertToInt64TowardZero(static_cast<double>(juice->colour.blend * kByteScale)));
  const float scaledAlpha = scale * static_cast<float>(static_cast<int32_t>(colour & 0xFFu)) * alpha;
  const uint8_t newAlpha = static_cast<uint8_t>(fpu::ConvertToInt64TowardZero(static_cast<double>(scaledAlpha)));
  uint8_t* const tint = avatar::avatarInstGetDrawTint(avatar);
  if (brightness != 0) {
    tint[0] = brightness;
    tint[1] = brightness;
    tint[2] = brightness;
    *avatar::avatarInstGetDrawColour(avatar) = ml::mlColourFromWord((colour & 0xFFFFFF00u) | newAlpha);
  } else {
    tint[0] = 0;
    tint[1] = 0;
    tint[2] = 0;
    *avatar::avatarInstGetDrawColour(avatar) = ml::mlColourFromWord(kNoColour);
  }
  uint32_t tinted = 1;
  if (juice->colour.useOpaqueDithering == 0) {
    tinted = juice->colour.persistentAlphaScalar > 0.0f ? 1u : 0u;
  }
  *avatar::avatarInstGetDrawTinted(juice->avatar) = tinted;
}
DETIP_NATIVE(sub_8251A4E8, pinatajuiceColourApply);

// pinatajuiceSetPickedUpByAvatar(juice, picker): the picker and its game id kept, the avatar's deflect mask saved and
// cleared, and an actor's hit resolver disabled (its body's disable count raised).
void pinatajuiceSetPickedUpByAvatar(pinatajuiceInst_s* juice, avatar::avatarInst_s* picker) {
  juice->pickup.pickedUpBy.avatar = picker;
  CopyGameId(&juice->pickup.pickedUpBy.id, avatar::avatarInstGetGameId(picker));
  uint32_t* const deflect = avatar::avatarInstGetDeflectMask(juice->avatar);
  const uint32_t saved = *deflect;
  *deflect = 0;
  juice->pickup.oldDeflectMask = saved;
  const avatar::avatarInst_s* owner = juice->avatar;
  if (IsActorKind(owner)) {
    uint32_t* const disabled = entity::entityBodyGetHitResolverDisableCount(avatar::avatarInstGetBody(owner));
    ++*disabled;
    juice->pickup.hitResolverDisabled = 1;
  }
}
DETIP_NATIVE(sub_8251A5B8, pinatajuiceSetPickedUpByAvatar);

// pinatajuiceClearPickedUp(juice): no carrier any more (its game id cleared), property 2 cleared, the avatar's deflect
// mask given back (unless none was saved) and the hit resolver enabled again when it was disabled.
void pinatajuiceClearPickedUp(pinatajuiceInst_s* juice) {
  juice->pickup.pickedUpBy.avatar = nullptr;
  ClearGameId(&juice->pickup.pickedUpBy.id);
  const uint32_t saved = juice->pickup.oldDeflectMask;
  juice->props &= ~kPropertyPickedUp;
  if (saved != kNoDeflectMask) {
    *avatar::avatarInstGetDeflectMask(juice->avatar) = saved;
  }
  const avatar::avatarInst_s* avatar = juice->avatar;
  if (IsActorKind(avatar) && juice->pickup.hitResolverDisabled != 0) {
    actor::actorBodyHitEnableHitResolver(actor::ActorOf(avatar)->body);
    juice->pickup.hitResolverDisabled = 0;
  }
}
DETIP_NATIVE(sub_8251A690, pinatajuiceClearPickedUp);

// pinatajuiceAddMemory(juice, event, avatar, a): a memory of the event with the avatar added: its tag, value (0 or
// more), size class (its stats' low half word at +668), logical size, scale class (1 when the avatar's juice health is
// half or more, else 2) and variant type.
void pinatajuiceAddMemory(pinatajuiceInst_s* juice, uint32_t event, avatar::avatarInst_s* avatar, uint32_t a) {
  const int32_t tag = avatar::avatarInstGetTag(avatar);
  int32_t value = support::supportPinataMsg_Send_CalculateValue(avatar, 0, 0);
  value = std::max(value, 0);
  const uint32_t size = stats::statsCommonGetSizeClass(AvatarStats(avatar)) & 0xFFFFu;
  const uint32_t logicalSize = support::supportPinataMsg_Send_GetLogicalSize(avatar);
  const uint32_t scaleClass = !(avatar::avatarInstGetJuice(avatar)->health < 0.5f) ? 1u : 2u;
  const uint32_t kind = support::supportPinataAnimalGetVariantType(avatar);
  requirements::requirementsMemoryAdd(juice->memoryRequirements, static_cast<int32_t>(event), tag, value, static_cast<int32_t>(size), static_cast<int32_t>(logicalSize), static_cast<int32_t>(scaleClass), static_cast<int32_t>(kind), 1u, a);
}
DETIP_NATIVE(sub_8251A740, pinatajuiceAddMemory);

// pinatajuiceGetActorFromRelationship(juice, a, index): the relative of the juice's index-th parent relation, null when
// there are not that many. A negative index gives the first block's relative, whatever it holds.
avatar::avatarInst_s* pinatajuiceGetActorFromRelationship(const pinatajuiceInst_s* juice, [[maybe_unused]] uint32_t a, int32_t index) {
  const ds::dsList_s* list = juice->juiceRelations.units;
  const uint8_t* block = list->base;
  if (index >= 0) {
    const uint8_t* top = list->top;
    while (true) {
      if (block >= top) {
        return nullptr;
      }
      index -= reinterpret_cast<const pinatajuiceRelationsUnit_s*>(block)->type == kRelationParent ? 1 : 0;
      if (index < 0) {
        break;
      }
      block += sizeof(pinatajuiceRelationsUnit_s);
    }
  }
  return block != nullptr ? reinterpret_cast<const pinatajuiceRelationsUnit_s*>(block)->relative.get() : nullptr;
}
DETIP_NATIVE(sub_8251A818, pinatajuiceGetActorFromRelationship);

// pinatajuiceAddRelationship(juice, type, owner, relative): the relation added to the juice's list and its type's added
// function called with the relative and then the owner.
void pinatajuiceAddRelationship(pinatajuiceInst_s* juice, uint32_t type, avatar::avatarInst_s* owner, avatar::avatarInst_s* relative) {
  pinatajuiceRelationsUnit_s* unit = static_cast<pinatajuiceRelationsUnit_s*>(ds::dsListInsert(&juice->juiceRelations.units));
  unit->type = type;
  unit->relative = relative;
  unit->owner = owner;
  const pinatajuiceRelationAddedFunc added = type < kRelationTypeCount ? kRelationshipAdded[type] : nullptr;
  if (added != nullptr) {
    added(juice, unit, relative, owner);
  }
}
DETIP_NATIVE(sub_8251A878, pinatajuiceAddRelationship);

// meGetFixedUpAxisAngle(juice, current): the juice's axis as an angle in [0, 2pi) (quarter turns wrapped); a half turn
// is taken as minus pi when the current angle is negative.
float meGetFixedUpAxisAngle(const pinatajuiceInst_s* juice, float current) {
  const float turns = static_cast<float>(juice->rotate.axis) * ml::kHalfPi * ml::kInverseTwoPi;
  const float whole = static_cast<float>(fpu::ConvertToInt64(static_cast<double>(turns)));
  const float angle = static_cast<float>((static_cast<double>(turns) - static_cast<double>(whole)) * kTwoPi);
  if (angle == ml::kPi && current < 0.0f) {
    return -angle;
  }
  return angle;
}
DETIP_NATIVE(sub_8251AA98, meGetFixedUpAxisAngle);

// meGetAxisClosestToCurrentAngle(juice): the quarter turn (0 to 3) closest to the avatar's yaw, by the yaw in degrees
// wrapped to [0, 360): below 45 and from 315 up is 0.
int32_t meGetAxisClosestToCurrentAngle(const pinatajuiceInst_s* juice) {
  ml::mlRot_s rotation;
  avatar::avatarRotGetPYR(juice->avatar, &rotation);
  const float turns = rotation.y * ml::kInverseTwoPi;
  const double floor = static_cast<double>(static_cast<float>(fpu::ConvertToInt64(static_cast<double>(turns) - kAlmostHalf)));
  const float wrapped = static_cast<float>((static_cast<double>(turns) - floor) * kTwoPi);
  const float degrees = wrapped * kRadToDeg;
  if (degrees < kAxisStart) {
    return 0;
  }
  if (degrees < kAxisOne) {
    return 1;
  }
  if (degrees < kAxisTwo) {
    return 2;
  }
  if (degrees < kAxisThree) {
    return 3;
  }
  return 0;
}
DETIP_NATIVE(sub_8251AD40, meGetAxisClosestToCurrentAngle);

// pinatajuiceGetLastDirectedByIsLocal(juice): whether the box that last directed the pinata is this one.
uint32_t pinatajuiceGetLastDirectedByIsLocal(const pinatajuiceInst_s* juice) {
  const uint32_t key = juice->lastDirectedBy;
  if (static_cast<int8_t>(obj::objIdIsLocal(key, kLocalUserGroup)) == -1) {
    return 1;
  }
  return live::liveSessionInstIsUserLocal(0, key);
}
DETIP_NATIVE(sub_8251AE28, pinatajuiceGetLastDirectedByIsLocal);

// pinatajuiceSetIsFlagged(juice, flagged): the pinata added to the flagged list (with the flag icon opened and shown on
// the scene's diggable surface) or taken out of it (the icon closed and hidden). Without a surface the original writes
// the shown flag to guest address 0x10BB80; natively that write is skipped.
void pinatajuiceSetIsFlagged(pinatajuiceInst_s* juice, uint32_t flagged) {
  if (juice->isFlagged == flagged) {
    return;
  }
  juice->isFlagged = flagged;
  diggablesurface::diggablesurfaceInst_s* surface = SceneSurface(JuiceScene(juice));
  ds::dsList2_s* list = support::supportPinataGetFlaggedList();
  if (flagged != 0) {
    const Ptr<avatar::avatarInst_s> block = juice->avatar;
    ds::dsList2InsertAndSetBlock(list, &block);
    *support::supportPinataGetFlaggedChanged() = 1;
    if (juice->flaggedIcon != nullptr) {
      return;
    }
    uint8_t aid[kAidSize];
    game::gameAssetRefGetAid(kFlagIconRef, aid);
    juice->flaggedIcon = static_cast<db::dbTexture_s*>(asset::assetManOpen_821D1CD0(aid));
    if (surface != nullptr) {
      surface->projectedTextureEnable = 1;
    }
    return;
  }
  const avatar::avatarInst_s* avatar = juice->avatar;
  uint8_t* const top = list->top;
  for (uint8_t* entry = list->base; entry < top; entry += sizeof(Ptr<avatar::avatarInst_s>)) {
    if (*reinterpret_cast<Ptr<avatar::avatarInst_s>*>(entry) == avatar) {
      ds::dsList2RemoveBlock(list, entry);
      *support::supportPinataGetFlaggedChanged() = 1;
      break;
    }
  }
  const db::dbTexture_s* icon = juice->flaggedIcon;
  if (icon == nullptr) {
    return;
  }
  asset::assetManCloseData(icon);
  juice->flaggedIcon = nullptr;
  if (surface != nullptr) {
    surface->projectedTextureEnable = 0;
  }
}
DETIP_NATIVE(sub_8251B310, pinatajuiceSetIsFlagged);

// meTickFlagged(juice): for a pinata whose matrix is valid, the diggable surface's flag marker updated: the interaction
// position raised to 50, the position on the ground, the facing, the radius times 2.5 and the flag icon. Without a
// surface the original writes them near guest address 0x10BB54; natively they are skipped.
void meTickFlagged(pinatajuiceInst_s* juice) {
  avatar::avatarInst_s* avatar = juice->avatar;
  if (*avatar::avatarInstGetMtxIsValid(avatar) == 0) {
    return;
  }
  diggablesurface::diggablesurfaceInst_s* surface = SceneSurface(JuiceScene(juice));
  float radius;
  ml::mlVec direction;
  ml::mlVec pos;
  support::supportPinataAvatarGetInteractPosAndRadius(avatar, &pos, &radius, 1);
  avatar::avatarRotGetDirectionVectorXZ(juice->avatar, &direction);
  if (surface == nullptr) {
    return;
  }
  diggablesurface::diggablesurfaceFlagMarker_s* marker = diggablesurface::diggablesurfaceGetFlagMarker(surface);
  const float x = pos.x;
  const float z = pos.z;
  marker->pos = {x, kFlagHeight, z};
  const float scaledRadius = radius * kFlagRadiusScale;
  marker->groundPos = {x, 0.0f, z};
  marker->direction = direction;
  marker->radius = scaledRadius;
  marker->icon = juice->flaggedIcon;
}
DETIP_NATIVE(sub_8251B448, meTickFlagged);

// pinatajuiceScaleToCode(scale) (name proposed): a game scale as its net code: 0, 0.25, 0.5 and 0.75 are 0 to 3, any
// other scale 4.
uint32_t pinatajuiceScaleToCode(float scale) {
  if (scale == 0.0f) {
    return 0;
  }
  if (scale == 0.25f) {
    return 1;
  }
  if (scale == 0.5f) {
    return 2;
  }
  return scale == 0.75f ? 3u : 4u;
}
DETIP_NATIVE(sub_8251B568, pinatajuiceScaleToCode);

// pinatajuiceScaleFromCode(code) (name proposed): the game scale of a net code: 0 to 3 are 0, 0.25, 0.5 and 0.75, any
// other code 1.
float pinatajuiceScaleFromCode(uint32_t code) {
  switch (code) {
    case 0:
      return 0.0f;
    case 1:
      return 0.25f;
    case 2:
      return 0.5f;
    case 3:
      return 0.75f;
    default:
      return 1.0f;
  }
}
DETIP_NATIVE(sub_8251B5D0, pinatajuiceScaleFromCode);

// pinatajuiceSetModelVersion(name): the version number of a model name: the number after the last "default" (its 7
// letters matched without case and skipped), 0 without one or with nothing after it.
int32_t pinatajuiceSetModelVersion(const char* name) {
  const char* found = gl::glStringSearchForLastString(name, kModelVersionTag);
  if (found != nullptr) {
    bool same = true;
    for (uint32_t i = 0; i < kModelVersionTagLength; ++i) {
      const uint32_t a = static_cast<uint8_t>(found[i]) & 0xDFu;
      const uint32_t b = static_cast<uint8_t>(kModelVersionTag[i]) & 0xDFu;
      if (a != b) {
        same = false;
        break;
      }
      if (a == 0) {
        break;
      }
    }
    if (same) {
      found += kModelVersionTagLength;
    }
  }
  if (found == nullptr || *found == 0) {
    return 0;
  }
  return libcmt::atol(found);
}
DETIP_NATIVE(sub_82587310, pinatajuiceSetModelVersion);

// pinatajuiceInstConstruct(juice, scene, params, avatar, restoring): the juice set up from its create params for the
// avatar: identity, colour and rotation from the common params, carrying, stats tables, a reset value, the scale and
// garden budget of a new pinata, the float icons, the requirements memory and the rest. restoring (nonzero when the
// pinata comes back rather than being made) keeps the avatar's age, the scale, the inherited memories and the highest
// status as they are.
void pinatajuiceInstConstruct(pinatajuiceInst_s* juice, const app::appScene_s* scene, const pinatajuiceCreateParams_s* params, avatar::avatarInst_s* avatar, uint32_t restoring) {
  uint8_t commonAid[kAidSize];
  game::gameAssetRefGetAid(kJuiceCommonParamsRef, commonAid);
  const pinatajuiceCommonParams_s* common = static_cast<const pinatajuiceCommonParams_s*>(asset::assetManOpen_821D1CD0(commonAid));
  ConstructIdentity(juice, params, avatar, restoring);
  ConstructColourAndRotation(juice, common);
  ConstructCarrying(juice, params);
  ConstructStats(juice, avatar);
  ResetValue(juice);
  if (restoring == 0) {
    PlaceNew(juice, params);
  }
  pinatajuiceFloatIconsConstruct(juice, &juice->floaticons);
  ConstructMemory(juice, scene, restoring);
  ConstructRest(juice, params, avatar, restoring);
  asset::assetManCloseData(common);
}
DETIP_NATIVE(sub_82519118, pinatajuiceInstConstruct);

// pinatajuiceInstDestruct(juice): everything the juice holds let go: its float icons, its hold on the diggable surface,
// its references and buffers, its label, the XUI scenes of its avatar, its flag, its garden budget and its speech list.
void pinatajuiceInstDestruct(pinatajuiceInst_s* juice) {
  pinatajuiceFloatIconsDestruct(&juice->floaticons);
  if (juice->isAffectingDiggableSurface != 0) {
    pinatajuiceAffectDiggableSurface(juice, juice->avatar, 0);
  }
  if (juice->statsUnit != nullptr) {
    StatsClose(juice->statsUnit);
    juice->statsUnit = nullptr;
  }
  requirements::requirementsMemoryUnit_s* memory = juice->memoryRequirements;
  if (memory != nullptr) {
    gl::glMemFree(memory->memory.get());
    gl::glMemFree(memory);  // Retail quirk: the juice's pointer to it is not cleared
  }
  if (juice->requirementsUnit != nullptr) {
    RequirementsClose(juice->requirementsUnit);
    juice->requirementsUnit = nullptr;
  }
  if (juice->reactionUnit != nullptr) {
    uint32_t* const uses = support::supportPinataTagGroupGetUses(juice->reactionUnit);
    --*uses;
    juice->reactionUnit = nullptr;
  }
  FreeOwned(juice->abilities);
  FreeOwned(juice->actions);
  ds::dsList_s* relations = juice->juiceRelations.units;
  if (relations != nullptr) {
    gl::glMemFree(relations);
  }
  juice->juiceRelations.units = nullptr;
  FreeOwned(juice->juiceRelations.saveUnits);
  FreeOwned(juice->userDefinedName);
  support::supportPinataLabelClearTextureOverrides(juice);
  FreeOwned(juice->originalOwnersLabelData);
  const pinatajuiceExpressionParams_s* expression = juice->speechevents.expression;
  juice->labelIsPlayerLabel = 0;
  if (expression != nullptr) {
    asset::assetManCloseData(expression);
    juice->speechevents.expression = nullptr;
  }
  ui::uiDestroyScenesOfAvatar(juice->avatar);
  if (juice->isFlagged != 0) {
    pinatajuiceSetIsFlagged(juice, 0);
  }
  if (garden::gardenMainGetGarden() != nullptr && !IsBudgetFree(juice->owner)) {
    garden::gardenBudgetRemoveTag(juice->tag, juice->tagClass);
  }
  const int32_t tag = juice->tag;
  juice->garden = nullptr;
  if (tag >= kTagFirstSpeaker && tag <= kTagLastSpeaker) {
    support::supportPinataSpeechphraseListRelease(tag);
  }
}
DETIP_NATIVE(sub_82519AE0, pinatajuiceInstDestruct);

// pinatajuiceTeamDataDestruct(avatar): the avatar's juice destroyed.
void pinatajuiceTeamDataDestruct(avatar::avatarInst_s* avatar) {
  pinatajuiceInstDestruct(avatar::avatarInstGetJuice(avatar));
}
DETIP_NATIVE(sub_825199D0, pinatajuiceTeamDataDestruct);

// pinatajuice_meTickRotate(juice): while the juice turns (rotate flags set), the avatar's yaw moved towards its axis:
// stepping a quarter turn each time it nears one, or settling on it (flag 4), after which the rotate ability is given
// back and the axis taken from where it stopped. The avatar is then placed with its interaction offset.
void pinatajuice_meTickRotate(pinatajuiceInst_s* juice) {
  const uint32_t flags = juice->rotate.flags;
  if (flags == 0) {
    return;
  }
  const bool settling = (flags & kRotateSettle) != 0;
  ml::mlRot_s rotation;
  avatar::avatarRotGetPYR(juice->avatar, &rotation);
  const float yaw = ml::angle::ModPI(rotation.y);
  float target = meGetFixedUpAxisAngle(juice, yaw);
  const bool settled = !(yaw < target - kSettleTolerance) && !(yaw > target + kSettleTolerance);
  if (settled) {
    if (settling) {
      support::supportPinataMsg_Send_AbilityModify(juice->avatar, kAbilityRotate, 1);
      juice->rotate.flags = 0;
      juice->rotate.axis = meGetAxisClosestToCurrentAngle(juice);
    }
  } else {
    float rate;
    float scale;
    if (settling) {
      rate = juice->rotate.autoRotRate;
      scale = ml::kPi;
    } else {
      if (!(yaw < target - kStepTolerance) && !(yaw > target + kStepTolerance)) {
        int32_t axis = juice->rotate.axis;
        if ((juice->rotate.flags & kRotateBackwards) != 0) {
          axis -= 1;
          if (axis < 0) {
            axis = kAxisCount - 1;
          }
        } else {
          axis += 1;
          if (axis >= kAxisCount) {
            axis = 0;
          }
        }
        juice->rotate.axis = axis;
        target = meGetFixedUpAxisAngle(juice, yaw);
      }
      rate = juice->rotate.rotRate;
      scale = ml::kHalfPi;
    }
    avatar::avatarInst_s* avatar = juice->avatar;
    const float turned = ml::mlAngleMoveTowards(yaw, target, rate * scale, avatar::avatarInstGetTimerSecs(avatar));
    rotation.y = ml::angle::ModPI(turned);
    avatar::avatarRotSetPYR(avatar, &rotation);
    avatar::avatarMtxBuild(juice->avatar);
  }
  avatar::avatarInst_s* avatar = juice->avatar;
  ml::mlVec offset;
  float radius;
  if (support::supportPinataAvatarGetInteractOffsetAndRadius(avatar, &offset, &radius, 0) == 0) {
    return;
  }
  ml::mlVec pos;
  avatar::avatarPosGet(avatar, &pos);
  pos += offset;
  support::supportPinataAvatarSetPosAndApplyInteractOffset(avatar, &pos);
}
DETIP_NATIVE(sub_8251AB18, pinatajuice_meTickRotate);

// pinatajuiceGetFloatIconsAlpha(juice, properties, icon): the float icon the juice's properties ask for written to icon
// (-1 for none); returns whether there is one.
uint32_t pinatajuiceGetFloatIconsAlpha(const pinatajuiceInst_s* juice, uint32_t properties, int32_t* icon) {
  *icon = kNoIcon;
  const int32_t wanted = FloatIconFor(juice, properties);
  if (wanted != kNoIcon) {
    *icon = wanted;
  }
  return *icon != kNoIcon ? 1u : 0u;
}
DETIP_NATIVE(sub_8251B040, pinatajuiceGetFloatIconsAlpha);

// pinatajuiceInstTick(juice): the float icons ticked (a higher icon the properties ask for taken first) and drawn over
// the avatar's float icon locator (or where the icons float) when its scene is the drawn one and no cutscene hides it;
// then the rotation, the relations still waiting for their game ids, the speech events and the flag ticked.
void pinatajuiceInstTick(pinatajuiceInst_s* juice) {
  pinatajuiceFloatIcons_s* icons = &juice->floaticons;
  const float step = avatar::avatarInstGetTimerSecs(juice->avatar);
  int32_t icon;
  if (pinatajuiceGetFloatIconsAlpha(juice, juice->props, &icon) != 0) {
    icons->highestPriority = std::max(icons->highestPriority, icon);
  }
  pinatajuiceFloatIconsTick(icons, step, kNoRate);
  if (app::appSceneGetIsTheDrawnScene(app::appSceneWorkspaceGetCurrentScene()) != 0) {
    if (app::appGetAllocatedCutscenes() == 0 || support::supportPinataCutsceneAvatarShouldBeHidden(juice->avatar) == 0) {
      avatar::avatarInst_s* avatar = juice->avatar;
      const uint32_t kind = avatar::avatarInstGetType(avatar);
      const db::dbLocatorUnit_s* locator = (kind != 0 && kind != 2) ? avatar::avatarModelLocatorGetFirst(avatar, kLocatorFloatIcons) : nullptr;
      ml::mlVec pos;
      if (locator != nullptr) {
        avatar::avatarModelLocatorGetPosition(avatar, locator, &pos);
      } else {
        pinatajuiceFloatIconsGetPos(icons, avatar, &pos);
      }
      pinatajuiceFloatIconsDraw(icons, &pos, kNoRate);
    }
  }
  pinatajuice_meTickRotate(juice);
  pinatajuiceRelationsResolveGameIdRelationsData(juice, &juice->juiceRelations);
  pinatajuiceSpeechEventsTick(juice);
  if (juice->isFlagged != 0) {
    meTickFlagged(juice);
  }
}
DETIP_NATIVE(sub_82519CE0, pinatajuiceInstTick);

// pinatajuiceSetUserDefinedName(juice, name): the juice's name (at most 23 characters, odd brackets made spaces) set;
// a name some cursor's info display shows is shown again, and the player is told (message 291). Natively the name's
// block is made cleared: the save writes all of it, the characters past the name too, which would otherwise be what the
// heap last held there and differ from run to run (a recording's checkpoints compare saves byte for byte,
// docs/native_replay.md).
void pinatajuiceSetUserDefinedName(pinatajuiceInst_s* juice, const char16_t* name) {
  if (juice->userDefinedName == nullptr) {
    juice->userDefinedName = static_cast<char16_t*>(gl::glMemAllocCleared(kUserDefinedNameChars * sizeof(char16_t)));
  }
  libcmt::wcsncpy_s(juice->userDefinedName, kUserDefinedNameChars, name, kUserDefinedNameChars - 1);
  gl::glStringUnicodeReplaceFunnyBracketsWithSpaces(juice->userDefinedName, kUserDefinedNameChars);
  if (juice->display.nameIndex != -1) {
    avatar::avatarInst_s* avatar = juice->avatar;
    const app::appScene_s* scene = avatar::avatarInstGetScene(avatar);
    int32_t slot = -1;
    if (SceneCursorAvatar(scene, 0) == avatar) {
      slot = 0;
    } else if (SceneCursorAvatar(scene, 1) == avatar) {
      slot = 1;
    }
    if (slot != -1) {
      cursor::cursorInst_s* cursor = SceneCursor(garden::gardenMainGetTopMostGardenScene(), static_cast<uint32_t>(slot));
      ui::uiGameAvatarCloseDisplay(cursor, avatar, 0);
      ui::uiGameAvatarShowDisplay(cursor, juice->avatar);
    }
  }
  char16_t* userName = juice->userDefinedName;
  avatar::avatarInst_s* avatar = juice->avatar;
  player::playerInst_s* player = player::playerInstGetCurrentPlayer();
  if (player == nullptr) {
    return;
  }
  RenamedMsg msg;
  obj::objMsgInit(&msg.header, kMsgRenamed);
  msg.avatar = avatar;
  msg.name = userName;
  player::playerInstSendMessage(player, &msg);
}
DETIP_NATIVE(sub_8251A8E0, pinatajuiceSetUserDefinedName);

// pinatajuiceRenameAvatar(actor, name): a new, different name given to the actor's pinata (0 when the name is empty or
// unchanged). Off a client, a resident's first naming cheers it, and naming a newborn (species 65 while player stat
// 9184 is set) fills its happy meter; the naming stats are set. The open avatar info screen shows the new name.
uint32_t pinatajuiceRenameAvatar(avatar::avatarInst_s* actor, const char16_t* name) {
  if (xapi::lstrlenW(name) == 0) {
    return 0;
  }
  pinatajuiceInst_s* juice = avatar::avatarInstGetJuice(actor);
  const char16_t* current = juice->userDefinedName;
  if (current != nullptr && xapi::lstrlenW(current) != 0 && libcmt::wcscoll(name, current) == 0) {
    return 0;
  }
  pinatajuiceSetUserDefinedName(juice, name);
  if (live::liveSessionInstIsClient(0) == 0) {
    if (avatar::avatarInstGetType(actor) == 0) {
      const bool newborn = support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatNamingNewborn, player::playerInstGetCurrentPlayer()) != 0 && avatar::avatarInstGetTag(actor) == kTagNewbornSpecies;
      if (juice->renamedByUser == 0 || newborn) {
        entity::entityBodyPinataInst_s* body = avatar::avatarInstGetBody(actor);
        support::supportPinataMsg_Send_SetCheered(actor, ui::uiGetRenameCheer(), nullptr);
        entity::entityHappyMeter_s* meter = entity::entityBodyGetHappyMeter(body);
        uint32_t amount = kHappyNamed;
        if (newborn) {
          entity::entityHappyMeterClearEvents(meter);
          entity::meRecalcHappyMeterValue(actor, meter);
          support::supportPinataMsg_Send_SetClearPlayerStat(kStatNamingNewborn, 0);
          amount = kHappyNamedNewborn;
        }
        entity::entityBodyPinataAddHappyMeterEvent(body, meter, kHappyEventNamed, amount);
        if (newborn) {
          *entity::entityBodyGetNamedAsNewborn(body) = 1;
        }
        juice->renamedByUser = 1;
        support::supportPinataMsg_Send_SetClearPlayerStat(kStatNamedResident, 1);
      }
    }
    if (avatar::avatarInstGetType(actor) == 2) {
      support::supportPinataMsg_Send_SetClearPlayerStat(kStatNamedOther, 1);
    }
  }
  ui::uiAvatarInfo_s* info = ui::uiGameGetOpenAvatarInfo();
  if (info != nullptr && info->avatar == actor) {
    ui::AvatarInfo___MeShowName(info);
  }
  return 1;
}
DETIP_NATIVE(sub_8251AE80, pinatajuiceRenameAvatar);

// The serialisers of the juice and its parts.

namespace {

// The node types the juice's parts are written under (the guest passes the negative ones as words; a node keeps their
// low 16 bits).
constexpr uint32_t kNodeColour = 1016;                                     // mlColour_s
constexpr uint32_t kNodeFloatIcons = static_cast<uint32_t>(-28535);        // pinatajuiceFloatIcons_s
constexpr uint32_t kNodeColourBlock = static_cast<uint32_t>(-28534);       // pinatajuiceColour_s
constexpr uint32_t kNodeImpacts = static_cast<uint32_t>(-28533);           // pinatajuiceImpacts_s
constexpr uint32_t kNodeRelations = static_cast<uint32_t>(-28531);         // pinatajuiceRelations_s
constexpr uint32_t kNodeRotate = static_cast<uint32_t>(-28529);            // pinatajuiceRotate_s
constexpr uint32_t kNodeUserDefinedName = static_cast<uint32_t>(-28528);   // pinatajuiceUserDefinedName_s
constexpr uint32_t kNodeValueExtra = static_cast<uint32_t>(-28527);        // pinatajuiceValueExtra_s
constexpr uint32_t kNodeAbilities = static_cast<uint32_t>(-16530);         // actionAbilities_s
constexpr uint32_t kNodeActions = static_cast<uint32_t>(-16532);           // actionInterface_s
constexpr uint32_t kNodeMemory = static_cast<uint32_t>(-19482);            // requirementsMemoryUnit_s
constexpr uint32_t kNodeLabelData = static_cast<uint32_t>(-19452);         // supportPinataLabelRawData_s
constexpr uint32_t kNodeGroup = 19;                                        // a sub structure
constexpr uint32_t kNodeGameId = 6001;                                     // gameIdComplete_s
constexpr uint32_t kNodeGlobalId = 6002;                                   // gameGlobalId_s
constexpr uint32_t kNodeDrinkUnit = 39006;                                 // scenePinataFoodSource_s

// The size the juice gives its own structure: the original's 8 (the tag and class), not the juice's.
constexpr uint32_t kJuiceSerialiseSize = 8;

// The bytes of the juice's tables, saved as blocks of words: a word per ability, and 23 action groups of 16 actions
// of four words.
constexpr uint32_t kAbilitiesBytes = 880;
constexpr uint32_t kActionGroupBytes = 256;
constexpr uint32_t kActionBytes = 16;
constexpr uint32_t kActionsBytes = kActionGroupBytes * 23;

// The bytes a read makes for the name (kUserDefinedNameChars wide characters) and for the owner's label data.
constexpr uint32_t kUserDefinedNameBytes = kUserDefinedNameChars * 2;
constexpr uint32_t kLabelDataBytes = 10;

// The food source type of a drink.
constexpr int32_t kFoodSourceDrink = 9;

// A member structure of nodeType between a begin and an end, `body` in between (run only when the begin succeeds). A
// failed begin or end clears the member's size bytes on a read and fails the stream.
template <typename Body>
void SerialiseMember(serialise::serialiseStream_s* stream, void* member, uint32_t size, const char* name, uint32_t nodeType, uint32_t registerPointer, Body body) {
  using namespace serialise;
  if (serialiseStreamRW_BeginStructureX(stream, member, name, nodeType, registerPointer) != 0) {
    body();
    if (serialiseStreamRW_EndStructureX2(stream) != 0) {
      return;
    }
  }
  serialiseStreamRW_Failed(stream, member, size);
}

// The same with the end not checked (the sub structure macro): only a failed begin fails the member.
template <typename Body>
void SerialiseSubStructure(serialise::serialiseStream_s* stream, void* member, uint32_t size, const char* name, uint32_t nodeType, uint32_t registerPointer, Body body) {
  using namespace serialise;
  if (serialiseStreamRW_BeginStructureX(stream, member, name, nodeType, registerPointer) != 0) {
    body();
    serialiseStreamRW_EndStructureX2(stream);
    return;
  }
  serialiseStreamRW_Failed(stream, member, size);
}

// A table the juice points to, as a registered structure through its own serialiser, whose end is not checked; a
// read that cannot begin it clears the pointer.
template <typename T>
void SerialisePointedStructure(serialise::serialiseStream_s* stream, Ptr<T>* field, const char* name, uint32_t nodeType, int32_t (*serialise)(serialise::serialiseStream_s*, T*)) {
  using namespace serialise;
  if (serialiseStreamRW_BeginStructureX(stream, field->get(), name, nodeType, 1) != 0) {
    serialise(stream, field->get());
    serialiseStreamRW_EndStructureX2(stream);
    return;
  }
  if (stream->streamType == kStreamRead) {
    *field = nullptr;
  }
}

// A table of words the juice points to, saved as one block in the guest's byte order; when the stream does not take
// it so, as a structure through its own serialiser.
// A juice without stats has no tables: the guest then saves the bytes at guest address 0 and reads into them; natively
// a cleared scratch table stands in for them.
template <typename T>
void SerialiseTable(serialise::serialiseStream_s* stream, Ptr<T>* field, const char* name, uint32_t bytes, uint32_t nodeType, int32_t (*serialise)(serialise::serialiseStream_s*, T*)) {
  using namespace serialise;
  std::array<uint32_t, kActionsBytes / 4> scratch{};
  uint32_t* const words = field->get() != nullptr ? reinterpret_cast<uint32_t*>(field->get()) : scratch.data();
  RWBlockArray(stream, words, bytes / 4, name);
  if (stream->success != 0) {
    return;
  }
  SerialisePointedStructure(stream, field, name, nodeType, serialise);
}

// After the tables: the third action of group 3, when it is action 190 or 191, becomes action 1 with its last word
// set. The original's null tests are of addresses past the table, which are never null; without a table its reads of
// the guest's low memory find no such action, and natively there is nothing to read.
void FixUpActions(pinatajuiceInst_s* juice) {
  if (juice->actions == nullptr) {
    return;
  }
  uint32_t* const action = reinterpret_cast<uint32_t*>(juice->actions + 3 * kActionGroupBytes + 2 * kActionBytes);
  const int32_t id = static_cast<int32_t>(action[0]);
  if (id < 190 || id > 191) {
    return;
  }
  action[0] = 1;
  action[3] = 1;
}

// A structure the juice owns, which a read makes again: a read stream (or its stub) finds the structure's node and,
// when there is one, makes the structure (`make()`), reads it in and points the field at it; any other stream writes
// the structure the field points to, if there is one, as a registered structure.
template <typename T, typename Make>
void SerialiseOwnedStructure(serialise::serialiseStream_s* stream, Ptr<T>* field, const char* name, uint32_t nodeType, int32_t (*serialise)(serialise::serialiseStream_s*, T*), Make make) {
  using namespace serialise;
  const uint32_t type = stream->streamType;
  if (type == kStreamRead || type == kStreamReadStub) {
    serialiseTreeNode_s* const node = serialiseStreamReadFindStructureNodeX(stream, nodeType, name, 1);
    if (node == nullptr) {
      return;
    }
    T* const structure = make();
    serialiseStreamReadBeginStructureX2(stream, node, structure, name, nodeType);
    *field = structure;
    serialise(stream, structure);
    serialiseStreamRW_EndStructureX2(stream);
    return;
  }
  T* const structure = field->get();
  if (structure == nullptr) {
    return;
  }
  serialiseStreamWriteBeginStructureX(stream, structure, name, nodeType, 1);
  serialise(stream, structure);
  serialiseStreamRW_EndStructureX2(stream);
}

// One drink source of the list: a read stream that finds its node makes a new drink source in the avatar's scene and
// reads it into the block; any other stream writes the one the block points to, when there is one.
void SerialiseDrinkUnit(serialise::serialiseStream_s* stream, pinatajuiceInst_s* juice, Ptr<scene::scenePinataFoodSource_s>* item) {
  using namespace serialise;
  constexpr const char* kNameDrinkUnit = "drinkUnit";
  scene::scenePinataFoodSource_s* source = nullptr;
  if (serialiseStreamRW_IsReadStream(stream) != 0) {
    serialiseTreeNode_s* const node = serialiseStreamReadFindStructureNodeX(stream, kNodeDrinkUnit, kNameDrinkUnit, 1);
    if (node == nullptr) {
      return;
    }
    const app::appScene_s* const scene = avatar::avatarInstGetScene(juice->avatar);
    source = scene::scenePinataFoodSourceInsertBlankX(scene::scenePinataGetFoodSources(app::appSceneGetPinata(scene)), kFoodSourceDrink);
    serialiseStreamReadBeginStructureX2(stream, node, source, kNameDrinkUnit, kNodeDrinkUnit);
    *item = source;
  } else {
    source = item->get();
    if (source == nullptr) {
      return;
    }
    serialiseStreamWriteBeginStructureX(stream, source, kNameDrinkUnit, kNodeDrinkUnit, 1);
  }
  scene::scenePinataFoodSource_Serialise(stream, source);
  serialiseStreamRW_EndStructureX2(stream);
}

void SerialiseDrinkSources(serialise::serialiseStream_s* stream, pinatajuiceInst_s* juice) {
  using Item = Ptr<scene::scenePinataFoodSource_s>;
  for (uint8_t* block = ds::dsListSerialiseInitX(stream, &juice->drinkSourceList, static_cast<int32_t>(sizeof(Item)), "drinkSourceList", 0); block != nullptr; block = ds::dsListSerialiseLoopX(stream, juice->drinkSourceList, block)) {
    SerialiseDrinkUnit(stream, juice, reinterpret_cast<Item*>(block));
  }
}

// Before a write: whether the pinata was carried (a picked up game id) and whether the scene's first cursor's marker
// held it, kept as the drop and select it gets on landing after a load. The marker's carrier is found as
// pinatajuiceGetPickedUp finds it, which the original inlines.
void NoteSaveDependencies(pinatajuiceInst_s* juice) {
  juice->dropOnLanding = 0;
  juice->selectOnLanding = 0;
  if (juice->pickup.pickedUpBy.id.id != 0) {
    juice->dropOnLanding = 1;
  }
  const avatar::avatarInst_s* held = nullptr;
  const cursor::cursorInst_s* const cursor = SceneCursor(avatar::avatarInstGetScene(juice->avatar), 0);
  if (cursor != nullptr) {
    held = pinatajuiceGetPickedUp(avatar::avatarInstGetJuice(cursor::cursorInstGetMarkerAvatar(cursor)));
  }
  if (held == juice->avatar) {
    juice->selectOnLanding = 1;
  }
}

bool IsWriteStream(const serialise::serialiseStream_s* stream) {
  const uint32_t type = stream->streamType;
  return type == serialise::kStreamWrite || type == serialise::kStreamWriteStub;
}

// The fields from the garden to the game scale.
void SerialiseBasics(serialise::serialiseStream_s* stream, pinatajuiceInst_s* juice) {
  using namespace serialise;
  RWPointer(stream, &juice->garden, "garden");
  RWFloat(stream, &juice->creationPlayedTime, "creationPlayedTime");
  RWFloat(stream, &juice->age, "age");
  RWInt(stream, &juice->breedingReqPts, "breedingReqPts");
  RWBool(stream, &juice->tame, "tame");
  RWIntLeaveSuccess(stream, &juice->owner, "owner");
  RWInt(stream, &juice->modelVersionId, "modelVersionId");
  RWTagLeaveSuccess(stream, &juice->tagBeforeTransmute, "tagBeforeTransmute");
  RWBool(stream, &juice->isSubjectOfSpecialAbility, "isSubjectOfSpecialAbility");
  RWFloat(stream, &juice->health, "health");
  RWFloat(stream, &juice->gameScale, "gameScale");
}

// The float icons, properties, impacts, colour and rotation, the ability and action tables, the creator, the relations
// and the value.
void SerialiseParts(serialise::serialiseStream_s* stream, pinatajuiceInst_s* juice) {
  using namespace serialise;
  RWStructure(stream, &juice->floaticons, "floaticons", kNodeFloatIcons, 1, pinatajuiceFloatIcons_Serialise);
  RWInt(stream, &juice->props, "props");
  RWStructure(stream, &juice->impacts, "impacts", kNodeImpacts, 1, pinatajuiceImpacts_Serialise);
  RWStructure(stream, &juice->projectileImpacts, "projectileImpacts", kNodeImpacts, 1, pinatajuiceImpacts_Serialise);
  RWStructure(stream, &juice->colour, "colour", kNodeColourBlock, 1, pinatajuiceColour_Serialise);
  RWStructure(stream, &juice->rotate, "rotate", kNodeRotate, 1, pinatajuiceRotate_Serialise);
  SerialiseTable(stream, &juice->abilities, "abilities", kAbilitiesBytes, kNodeAbilities, action::actionAbilities_Serialise);
  SerialiseTable(stream, &juice->actions, "actions", kActionsBytes, kNodeActions, action::actionInterface_Serialise);
  FixUpActions(juice);
  RWPointer(stream, &juice->creator, "creator");
  RWStructure(stream, &juice->juiceRelations, "juiceRelations", kNodeRelations, 1, pinatajuiceRelations_Serialise);
  RWInt(stream, &juice->basicValue, "basicValue");
  RWStructure(stream, &juice->extraValueBreakdown, "extraValueBreakdown", kNodeValueExtra, 1, pinatajuiceValueExtra_Serialise);
  SerialisePointedStructure(stream, &juice->memoryRequirements, "memoryRequirements", kNodeMemory, requirements::requirementsMemoryUnit_Serialise);
}

// The A* and diggable surface flags and the display group.
void SerialisePlacingAndDisplay(serialise::serialiseStream_s* stream, pinatajuiceInst_s* juice) {
  using namespace serialise;
  RWBool(stream, &juice->isAffectingAStar, "isAffectingAStar");
  RWBool(stream, &juice->dontAffectAStarUponInsert, "dontAffectAStarUponInsert");
  RWBool(stream, &juice->isAffectingDiggableSurface, "isAffectingDiggableSurface");
  pinatajuiceDisplay_s* const display = &juice->display;
  SerialiseSubStructure(stream, display, sizeof(pinatajuiceDisplay_s), "display", kNodeGroup, 0, [&] {
    serialiseStreamSetStructureSizeIfUnset(stream, sizeof(pinatajuiceDisplay_s));
    RWBool(stream, &display->shown, "showName");
    RWBool(stream, &display->showMeter, "showMeter");
    RWInt(stream, &display->meterMin, "meterMin");
    RWInt(stream, &display->meterMax, "meterMax");
    RWBool(stream, &display->showList, "showList");
    RWInt(stream, &display->maxListItems, "maxListItems");
  });
}

// The name and its colour, the label and the original owner's label data, the interaction flag, the last director and
// the opponent.
void SerialiseNameAndLabel(serialise::serialiseStream_s* stream, pinatajuiceInst_s* juice) {
  using namespace serialise;
  SerialiseOwnedStructure(stream, &juice->userDefinedName, "userDefinedName", kNodeUserDefinedName, pinatajuiceUserDefinedName_Serialise, [] { return static_cast<char16_t*>(gl::glMemAllocCleared(kUserDefinedNameBytes)); });
  RWBool(stream, &juice->renamedByUser, "renamedByUser");
  RWInt(stream, &juice->nameColour, "userDefinedNameColour");
  RWBool(stream, &juice->labelIsPlayerLabel, "labelIsPlayerLabel");
  SerialiseOwnedStructure(stream, &juice->originalOwnersLabelData, "originalOwnersLabelData", kNodeLabelData, support::supportPinataLabelRawData_Serialise, [] { return static_cast<support::supportPinataLabelRawData_s*>(gl::glMemAlloc(kLabelDataBytes)); });
  RWBool(stream, &juice->interactionPossible, "interactionPossible");
  RWByte(stream, &juice->lastDirectedBy, "lastDirectedBy");
  // The juice keeps the id as its own 6 byte record (game::gameIdComplete_s); the serialiser takes the object module's.
  RWStructure(stream, reinterpret_cast<obj::gameIdComplete_s*>(&juice->opponentId), "opponentId", kNodeGameId, 1, game::gameIdComplete_Serialise);
}

// The save dependencies (worked out before a write and cleared after it), the highest reported status and the global
// id as a 16 byte block.
void SerialiseSaveState(serialise::serialiseStream_s* stream, pinatajuiceInst_s* juice) {
  using namespace serialise;
  if (IsWriteStream(stream)) {
    NoteSaveDependencies(juice);
  }
  SerialiseSubStructure(stream, &juice->dropOnLanding, sizeof(juice->dropOnLanding) + sizeof(juice->selectOnLanding), "_saveDependencies", kNodeGroup, 0, [&] {
    serialiseStreamSetStructureSizeIfUnset(stream, sizeof(juice->dropOnLanding) + sizeof(juice->selectOnLanding));
    RWBool(stream, &juice->dropOnLanding, "wasPickedUpBeforeSave");
    RWBool(stream, &juice->selectOnLanding, "wasCursorSelectedBeforeSave");
  });
  if (IsWriteStream(stream)) {
    juice->dropOnLanding = 0;
    juice->selectOnLanding = 0;
  }
  RWIntLeaveSuccess(stream, &juice->highestReportedStatus, "highestReportedStatus");
  SerialiseMember(stream, juice->globalId, sizeof(juice->globalId), "globalId", kNodeGlobalId, 1, [&] {
    serialiseStreamSetStructureSizeIfUnset(stream, sizeof(juice->globalId));
    RWBlock(stream, juice->globalId, sizeof(juice->globalId), "uniqueId");
  });
}

}  // namespace

// pinatajuiceUserDefinedName_Serialise(stream, name): the name as a 48 byte block, its wide characters big endian as
// the guest's memory held them. Returns 1.
int32_t pinatajuiceUserDefinedName_Serialise(serialise::serialiseStream_s* stream, char16_t* name) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, kUserDefinedNameBytes);
  RWBlockArray(stream, name, kUserDefinedNameChars, "text");
  return 1;
}
DETIP_NATIVE(sub_8251BA80, pinatajuiceUserDefinedName_Serialise);

// pinatajuiceImpacts_Serialise(stream, impacts): the impact timer and the successive hits. Returns 1.
int32_t pinatajuiceImpacts_Serialise(serialise::serialiseStream_s* stream, pinatajuiceImpacts_s* impacts) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(pinatajuiceImpacts_s));
  RWFloat(stream, &impacts->timer, "timer");
  RWInt(stream, &impacts->successiveHits, "successiveHits");
  return 1;
}
DETIP_NATIVE(sub_8251B878, pinatajuiceImpacts_Serialise);

// pinatajuiceValueExtra_Serialise(stream, extra): six values added and nine multipliers, each in a serialising loop.
// Returns 1.
int32_t pinatajuiceValueExtra_Serialise(serialise::serialiseStream_s* stream, pinatajuiceValueExtra_s* extra) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(pinatajuiceValueExtra_s));
  stream->isSerialisingLoop = 1;
  for (uint32_t index = 0; index < kValueBonusCount; ++index) {
    RWInt(stream, &extra->add[index], "add");
  }
  stream->isSerialisingLoop = 1;
  for (uint32_t index = 0; index < kValueMultiplierCount; ++index) {
    RWFloat(stream, &extra->multiply[index], "multiply");
  }
  stream->isSerialisingLoop = 0;
  return 1;
}
DETIP_NATIVE(sub_8251B968, pinatajuiceValueExtra_Serialise);

// pinatajuiceRotate_Serialise(stream, rotate): the axis (its result not kept), the flags and the two rotation rates.
// Returns 1.
int32_t pinatajuiceRotate_Serialise(serialise::serialiseStream_s* stream, pinatajuiceRotate_s* rotate) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(pinatajuiceRotate_s));
  RWIntLeaveSuccess(stream, &rotate->axis, "axis");
  RWInt(stream, &rotate->flags, "flags");
  RWFloat(stream, &rotate->rotRate, "rotRate");
  RWFloat(stream, &rotate->autoRotRate, "autoRotRate");
  return 1;
}
DETIP_NATIVE(sub_8251BAD0, pinatajuiceRotate_Serialise);

// pinatajuiceColour_Serialise(stream, colour): the colour as an mlColour structure (registered at the colour's own
// address), the alpha, its persistent scalar, the blend, and the dithering and persistent colour flags. Returns 1.
// The guest's rgb word is its bytes r, g, b, a in memory; natively the word holds them from its high byte down, so the
// mlColour is a copy taken apart from the word and put back after a read.
int32_t pinatajuiceColour_Serialise(serialise::serialiseStream_s* stream, pinatajuiceColour_s* colour) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(pinatajuiceColour_s));
  SerialiseMember(stream, &colour->rgb, sizeof(colour->rgb), "rgb", kNodeColour, 1, [&] {
    const uint32_t rgb = colour->rgb;
    ml::mlColour_s bytes{static_cast<uint8_t>(rgb >> 24), static_cast<uint8_t>(rgb >> 16), static_cast<uint8_t>(rgb >> 8), static_cast<uint8_t>(rgb)};
    ml::mlColour_Serialise(stream, &bytes);
    colour->rgb = (static_cast<uint32_t>(bytes.r) << 24) | (static_cast<uint32_t>(bytes.g) << 16) | (static_cast<uint32_t>(bytes.b) << 8) | bytes.a;
  });
  RWFloat(stream, &colour->alpha, "alpha");
  RWFloat(stream, &colour->persistentAlphaScalar, "persistentAlphaScalar");
  RWFloat(stream, &colour->blend, "blend");
  RWBool(stream, &colour->useOpaqueDithering, "useOpaqueDithering");
  RWBool(stream, &colour->persistentRGB, "persistentRGB");
  return 1;
}
DETIP_NATIVE(sub_8251B640, pinatajuiceColour_Serialise);

// pinatajuiceInst_Serialise(stream, juice): every saved field of the juice in the original's order: its basics, parts
// and tables, value and memory, placing and display, name and label, opponent, drink sources and save state. A read
// makes the name, label data and drink sources it finds. Returns 1.
int32_t pinatajuiceInst_Serialise(serialise::serialiseStream_s* stream, pinatajuiceInst_s* juice) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, kJuiceSerialiseSize);
  SerialiseBasics(stream, juice);
  SerialiseParts(stream, juice);
  SerialisePlacingAndDisplay(stream, juice);
  SerialiseNameAndLabel(stream, juice);
  SerialiseDrinkSources(stream, juice);
  SerialiseSaveState(stream, juice);
  return 1;
}
DETIP_NATIVE(sub_8251BC50, pinatajuiceInst_Serialise);

}  // namespace detip::native::pinatajuice
