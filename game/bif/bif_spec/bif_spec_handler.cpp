// bif_spec_handler, native: the item handlers of the bif spec parser: the child sections that make a parent for the
// parts inside them, the templates parts take their fields from, and the parts made and connected to their parent.
//
// The items and templates are the bifspecpinata loader's record (dbBifSpecItem_s, bif_types.h), read by the beta PDB's
// names: each handler reads its item's structure, a template is the item's own when it has one (useOwnTemplate).
//
// Where the original reads a stale word of its caller's stack (an anim stream past the owner's last), the native
// versions keep the counter's value instead (NextAnimStream).

#include <cstdint>
#include <cstring>

#include "game/asset/asset.h"
#include "game/bif/bif.h"
#include "game/bif/bif_support.h"
#include "game/ds/ds_list2.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/stats/stats_types.h"
#include "game/support/support_pinata_world_types.h"
#include "core/native.h"

namespace detip::native::bif {

namespace {

constexpr uint32_t kMsgAddPerchPath = 630;
constexpr uint32_t kMsgBranchGetIndex = 396;  // the section parent's answer: the branch's effect count

constexpr char kFruitString[] = "fruit";  // 0x8212B378
constexpr char kEmptyString[] = "";       // 0x820A0E08

// A branch's joint before its item's is set, and the two floats it starts with.
constexpr int16_t kBranchJointDefault = 30;

// The perch path message (630): its two ends.
struct bifMsgPerchPath_s {
  obj::objMsg_s header;
  uint32_t start;
  uint32_t end;
};

// The parameters of a branch and the asset ids they point at, in one arena block: in 32 bit pointer mode a Ptr can
// only point into the arena, and the original keeps the two ids in its frame. emptyAid stands for the guest's zero
// asset id (0x8210A230).
struct BranchSetup {
  bifPartGroupBranchParams_s params;
  uint8_t animAid[kAidSize];
  uint8_t eventAid[kAidSize];
  uint8_t emptyAid[kAidSize];
};

// A part's parameters named: their size (the guest's 208 to 352 bytes, by the class), the class name and the tag.
template <typename Params>
void NameParams(Params* params, int32_t defId, uint32_t tag) {
  params->__bifPart.params.size = static_cast<uint16_t>(sizeof(Params));
  SetParamsNames(&params->__bifPart.params, defId, tag);
}

// The top parent of the spec's stack, null when the stack is empty.
bifSpecParentNode_s* TopParent(const bifSpecInst_s* spec) {
  return reinterpret_cast<bifSpecParentNode_s*>(spec->parents.nextPtr.get());
}

// The part added at the end of the spec's group list group.
void AppendToGroup(bifSpecInst_s* spec, uint32_t group, bifPartInst_s* part) {
  ds::dsLinkedListNode_s* entry = &spec->groupLists[group];
  while (entry->nextPtr) {
    entry = entry->nextPtr;
  }
  ds::dsLinkedListNode_s* node = &part->groupLink;
  entry->nextPtr = node;
  node->prevPtr = entry;
  node->nextPtr = nullptr;
}

// The next stream of the spec's anim counter. Past the last the original reads a stale word of its frame, which it never
// writes; natively the counter's value, left as it is.
uint32_t NextAnimStream(bifSpecInst_s* spec) {
  bifSpecAnimCounter_s* counter = spec->animCounter;
  const uint32_t stream = counter->nextStream;
  if (stream < counter->mixer->numStreams) {
    counter->nextStream = stream + 1;
  }
  return stream;
}

// A float in [min, max) of the thread's random seed, as the plant code inlines it.
float RandomRange(float min, float max) {
  const float range = max - min;
  return min + range * RandomUnit(NextRandomSeed());
}

// The template an item takes its fields from: its own when it has one, else the spec's. Retail quirk: the console's
// bud, vegetable boost and vegetable handlers read their own template 4 bytes past where the data holds it; no retail
// item of those kinds has its own, so the record's (where the data holds it) gives the same parts.
template <typename Template, typename Item>
const Template* SourceOf(const Item* item, const Template* specTemplate) {
  return item->useOwnTemplate != 0 ? &item->ownTemplate : specTemplate;
}

// A head's five anims, as the head part keeps them, from its item's.
bifPartHeadAnims_s HeadAnimsOf(const bifPartHeadStatsHeadAnims_s& anims) {
  const auto pair = [&](bifPartHeadAnim_e which) {
    bifPartHeadAnimPair_s out;
    CopyAid(out.animationAid, anims.names[which].headAnimAid);
    CopyAid(out.animationEventAid, anims.names[which].headAnimEventAid);
    return out;
  };
  return {pair(bifPartHeadAnim_BudOpen), pair(bifPartHeadAnim_FlowerOpen), pair(bifPartHeadAnim_FlowerClose), pair(bifPartHeadAnim_FlowerClosed), pair(bifPartHeadAnim_FlowerWilt)};
}

}  // namespace

// meHandleItemChildSectionBegin(spec, item, done): a child section opens: with a section parent, a new parent on the
// stack (the part and the item's list, from 1); without one, the item's list given to the top parent.
void meHandleItemChildSectionBegin(bifSpecInst_s* spec, const dbBifSpecItem_s* item, support::supportPinataBifJournalData_s* done) {
  if (done != nullptr) {
    return;
  }
  bifPartInst_s* parent = spec->sectionParent;
  const uint32_t list = static_cast<uint32_t>(item->childSectionBegin.childStage);
  if (parent == nullptr) {
    TopParent(spec)->list = list - 1;
    return;
  }
  bifSpecParentNode_s* node = static_cast<bifSpecParentNode_s*>(gl::glMemAlloc(sizeof(bifSpecParentNode_s)));
  node->part = parent;
  node->list = list - 1;
  ds::dsLinkedListNode_s* last = &spec->parents;
  while (last->prevPtr) {
    last = last->prevPtr;
  }
  ds::dsLinkedListNode_s* next = last->nextPtr;
  last->nextPtr = &node->link;
  node->link.prevPtr = last;
  node->link.nextPtr = next;
  if (next != nullptr) {
    next->prevPtr = &node->link;
  }
}
DETIP_NATIVE(sub_822BD268, meHandleItemChildSectionBegin);

// meHandleItemChildSectionEnd(spec, item, done): a child section closes: when the next item opens another section the
// section parent is forgotten, else the top parent is taken off the stack and freed.
void meHandleItemChildSectionEnd(bifSpecInst_s* spec, const dbBifSpecItem_s* item, support::supportPinataBifJournalData_s* done) {
  if (done != nullptr) {
    return;
  }
  if (dbBifSpecItemNext(item)->common.itemEnum == dbBifSpecItem_ChildSectionBegin) {
    spec->sectionParent = nullptr;
    return;
  }
  ds::dsLinkedListNode_s* node = spec->parents.nextPtr;
  ds::dsLinkedListNode_s* previous = node->prevPtr;
  if (previous != nullptr) {
    previous->nextPtr = node->nextPtr;
  }
  ds::dsLinkedListNode_s* next = node->nextPtr;
  if (next != nullptr) {
    next->prevPtr = node->prevPtr;
  }
  node->prevPtr = nullptr;
  node->nextPtr = nullptr;
  gl::glMemFree(node);
}
DETIP_NATIVE(sub_822BD300, meHandleItemChildSectionEnd);

// meHandleItemBranchTemplate(spec, item, done): the branch template.
void meHandleItemBranchTemplate(bifSpecInst_s* spec, const dbBifSpecItem_s* item, support::supportPinataBifJournalData_s* done) {
  if (done == nullptr) {
    spec->branchTemplate = &item->branchTemplate;
  }
}
DETIP_NATIVE(sub_822BD368, meHandleItemBranchTemplate);

// meHandleItemBudTemplate(spec, item, done): the bud template.
void meHandleItemBudTemplate(bifSpecInst_s* spec, const dbBifSpecItem_s* item, support::supportPinataBifJournalData_s* done) {
  if (done == nullptr) {
    spec->budTemplate = &item->budTemplate;
  }
}
DETIP_NATIVE(sub_822BD858, meHandleItemBudTemplate);

// meHandleItemFruitPointTemplate(spec, item, done): the fruit point template.
void meHandleItemFruitPointTemplate(bifSpecInst_s* spec, const dbBifSpecItem_s* item, support::supportPinataBifJournalData_s* done) {
  if (done == nullptr) {
    spec->fruitPointTemplate = &item->fruitPointTemplate;
  }
}
DETIP_NATIVE(sub_822BD9C8, meHandleItemFruitPointTemplate);

// meHandleItemHeadTemplate(spec, item, done): the head template.
void meHandleItemHeadTemplate(bifSpecInst_s* spec, const dbBifSpecItem_s* item, support::supportPinataBifJournalData_s* done) {
  if (done == nullptr) {
    spec->headTemplate = &item->headTemplate;
  }
}
DETIP_NATIVE(sub_822BDBD8, meHandleItemHeadTemplate);

// meHandleItemPerchPath(spec, item, done): the perch path's two ends sent to the owner.
void meHandleItemPerchPath(bifSpecInst_s* spec, const dbBifSpecItem_s* item, support::supportPinataBifJournalData_s* done) {
  if (done != nullptr) {
    return;
  }
  const dbBifSpecItem_PerchPath_Structure_s& path = item->perchPath;
  const uint32_t end = static_cast<uint32_t>(path.destBifID);
  const uint32_t start = static_cast<uint32_t>(path.pathID);
  avatar::avatarInst_s* owner = spec->owner;
  bifMsgPerchPath_s msg;
  MsgInit(&msg, kMsgAddPerchPath);
  msg.start = start;
  msg.end = end;
  SendObjMessage(owner, &msg);
}
DETIP_NATIVE(sub_822BDDD8, meHandleItemPerchPath);

// meHandleItemVegBoostTemplate(spec, item, done): the veg boost template.
void meHandleItemVegBoostTemplate(bifSpecInst_s* spec, const dbBifSpecItem_s* item, support::supportPinataBifJournalData_s* done) {
  if (done == nullptr) {
    spec->vegBoostTemplate = &item->vegBoostTemplate;
  }
}
DETIP_NATIVE(sub_822BDE38, meHandleItemVegBoostTemplate);

// meHandleItemVegetableTemplate(spec, item, done): the vegetable template.
void meHandleItemVegetableTemplate(bifSpecInst_s* spec, const dbBifSpecItem_s* item, support::supportPinataBifJournalData_s* done) {
  if (done == nullptr) {
    spec->vegetableTemplate = &item->vegetableTemplate;
  }
}
DETIP_NATIVE(sub_822BDFD8, meHandleItemVegetableTemplate);

// meHandleItemVegetable(spec, item, done): a vegetable part made and connected: its parameters named and tagged as a
// vegetable, owned by the spec's owner, with the item's locators and switch and the template's tag (the item's own
// when it has one).
void meHandleItemVegetable(bifSpecInst_s* spec, const dbBifSpecItem_s* item, support::supportPinataBifJournalData_s* done) {
  if (done != nullptr) {
    return;
  }
  const dbBifSpecItem_Vegetable_Structure_s* vegetable = &item->vegetable;
  const dbBifSpecItem_VegetableTemplate_Structure_s* source = SourceOf(vegetable, spec->vegetableTemplate.get());
  bifPartVegetableParams_s params{};
  bifPartParamsInit(&params.__bifPart);
  NameParams(&params, kDefIdBifPartVegetable, kTagBifPartVegetable);
  params.__bifPart.growthStage = -1;
  params.__bifPart.owner = spec->owner;
  params.tag = source->typeDb;
  params.modelSwitch = static_cast<uint32_t>(vegetable->switchId);
  params.locatorFrom = vegetable->locatorFrom;
  params.locatorTo = vegetable->locatorTo;
  meCreateAndConnectPart(spec, &params.__bifPart);
}
DETIP_NATIVE(sub_822BDFE8, meHandleItemVegetable);

// meMakeBifAnimParams(spec, out, aid, eventAid, speed, variation, onDemand): the anim params of a part: the name of the
// owner's own model (from its juice's stats), the spec's aid stem and the next stream of its counter on the owner's
// mixer, the aids (the event aid only when there is one), speed, variation and start on demand.
void meMakeBifAnimParams(bifSpecInst_s* spec, bifAnimParams_s* out, const uint8_t* aid, const uint8_t* eventAid, float speed, const ml::mlVec2* variation, uint32_t onDemand) {
  const uint32_t stream = NextAnimStream(spec);
  // The original gives guest address 4 (a null stats' name) when the owner has no juice or its juice no stats.
  const pinatajuice::pinatajuiceInst_s* juice = avatar::avatarInstGetJuice(spec->owner);
  const stats::statsCommon_s* stats = nullptr;
  if (juice != nullptr) {
    const stats::statsManagerUnit_s* unit = juice->statsUnit;
    stats = unit != nullptr ? unit->common.get() : nullptr;
  }
  out->ownerAvatarName = stats != nullptr ? stats->name : nullptr;
  out->animAidStem = spec->animAidStem;
  out->animationAid = aid;
  if (eventAid != nullptr) {
    out->animationEventAid = eventAid;
  }
  anim::animMixer_s* mixer = avatar::avatarInstGetAnimMixer(spec->owner);
  out->animSpeed = speed;
  out->animStreamId = stream;
  out->mixer = mixer;
  out->animCycleDurationVariation = *variation;
  out->startAnimsOnDemand = onDemand;
}
DETIP_NATIVE(sub_822BE0B8, meMakeBifAnimParams);

// meCreateAndConnectPart(spec, params): a part made by the factory and added to the top parent's list, when there is a
// parent. Returns the part.
bifPartInst_s* meCreateAndConnectPart(bifSpecInst_s* spec, bifPartParams_s* params) {
  const bifSpecParentNode_s* node = TopParent(spec);
  if (node != nullptr) {
    bifPartInst_s* parent = node->part;
    if (parent != nullptr) {
      const uint32_t list = node->list;
      bifPartInst_s* part = bifFactoryCreatePart(spec->factory, params);
      PartFuncs(parent)->addChild(parent, part, list & 0xFFFFu);
      return part;
    }
  }
  return bifFactoryCreatePart(spec->factory, params);
}
DETIP_NATIVE(sub_822BE158, meCreateAndConnectPart);

// meHandleItemBud(spec, item, done): a bud group part made and connected (the template's tag and data unless the item
// has its own), becoming the section parent and joining its group list (when its group is not negative). A done item
// sets the journal's group and index (clearing the group when it has none).
void meHandleItemBud(bifSpecInst_s* spec, const dbBifSpecItem_s* item, support::supportPinataBifJournalData_s* done) {
  const dbBifSpecItem_Bud_Structure_s* bud = &item->bud;
  if (done != nullptr) {
    const uint32_t group = static_cast<uint32_t>(bud->requiresCatalyst);
    if (group == 0) {
      spec->journalGroup = 0;
      return;
    }
    spec->journalGroup = group;
    spec->journalIndex = static_cast<uint32_t>(bud->growthStage);
    return;
  }
  const dbBifSpecItem_BudTemplate_Structure_s* source = SourceOf(bud, spec->budTemplate.get());
  bifPartGroupBudParams_s params{};
  bifPartGroupParamsInit(&params.__bifPart);
  NameParams(&params, kDefIdBifPartGroupBud, kTagBifPartGroupBud);
  params.__bifPart.growthStage = bud->growthStage;
  params.__bifPart.owner = spec->owner;
  params.locatorId = bud->locator;
  params.tag = source->avatarTagDb;
  params.awaitsCatalyst = static_cast<uint32_t>(bud->requiresCatalyst);
  params.budData = source->animCycleDurationScale;
  params.catalystMask = bud->catalystMask;
  bifPartInst_s* part = meCreateAndConnectPart(spec, &params.__bifPart);
  spec->sectionParent = part;
  const int32_t group = bud->growthStage;
  if (group >= 0) {
    AppendToGroup(spec, static_cast<uint32_t>(group), part);
  }
}
DETIP_NATIVE(sub_822BD868, meHandleItemBud);

// meHandleItemVegBoost(spec, item, done): a veg boost part made and connected with its anim params (the template's
// unless the item has its own). Retail quirk: for a done item, done is the journal whose list the boost's anim (the
// item's aid, the next anim stream, the journal index) is added to. The original never writes the catalyst mask of
// the parameters (+248), so its boost takes whatever its frame held there; natively the cleared parameters give 0.
void meHandleItemVegBoost(bifSpecInst_s* spec, const dbBifSpecItem_s* item, support::supportPinataBifJournalData_s* done) {
  const dbBifSpecItem_VegBoost_Structure_s* boost = &item->vegBoost;
  if (done != nullptr) {
    bifPartVegBoostJournalEntry_s entry{};
    entry.animStreamId = NextAnimStream(spec);
    entry.journalIndex = spec->journalIndex;
    CopyAid(entry.animationAid, boost->boostAnimAid);
    entry.isVegBoost = 1;
    ds::dsList2InsertAndSetBlock(done->catalysts, &entry);
    return;
  }
  const dbBifSpecItem_VegBoostTemplate_Structure_s* source = SourceOf(boost, spec->vegBoostTemplate.get());
  bifPartVegBoostParams_s params{};
  bifPartParamsInit(&params.__bifPart);
  NameParams(&params, kDefIdBifPartVegBoost, kTagBifPartVegBoost);
  params.__bifPart.growthStage = -1;
  params.matureAnimAid = boost->matureAnimAid;
  params.matureAnimEventAid = boost->matureAnimEventAid;
  params.__bifPart.owner = spec->owner;
  meMakeBifAnimParams(spec, &params.anim, boost->boostAnimAid, boost->boostAnimEventAid, source->animSettings.cycleDurationScale, &source->animSettings.cycleDurationVariation, static_cast<uint32_t>(source->startAnimsOnDemand));
  meCreateAndConnectPart(spec, &params.__bifPart);
}
DETIP_NATIVE(sub_822BDE48, meHandleItemVegBoost);

// meHandleItemHead(spec, item, done): a head part made and connected with its anim params (its bud anim), locators,
// switches and the item's five anims (the template's speed, tags and times unless the item has its own), joining its
// group list. A done item adds the head to the bif journal (with the next anim stream and its opening anim).
void meHandleItemHead(bifSpecInst_s* spec, const dbBifSpecItem_s* item, support::supportPinataBifJournalData_s* done) {
  const dbBifSpecItem_Head_Structure_s* head = &item->head;
  if (done != nullptr) {
    const uint32_t stream = NextAnimStream(spec);
    support::supportPinataBifJournalAddPartDataToJournalData(done, stream, static_cast<uint32_t>(head->growthStage), head->headAnims.names[bifPartHeadAnim_FlowerOpen].headAnimAid, 1, spec->journalGroup);
    return;
  }
  const dbBifSpecItem_HeadTemplate_Structure_s* source = SourceOf(head, spec->headTemplate.get());
  bifPartHeadParams_s params{};
  bifPartParamsInit(&params.__bifPart);
  NameParams(&params, kDefIdBifPartHead, kTagBifPartHead);
  params.useJointPosition = 0;
  params.headStats = nullptr;
  params.__bifPart.owner = spec->owner;
  params.__bifPart.growthStage = head->growthStage;
  const bifPartHeadStatsHeadAnimAsset_s& budOpen = head->headAnims.names[bifPartHeadAnim_BudOpen];
  meMakeBifAnimParams(spec, &params.anim, budOpen.headAnimAid, budOpen.headAnimEventAid, source->animSettings.cycleDurationScale, &source->animSettings.cycleDurationVariation, static_cast<uint32_t>(source->startAnimsOnDemand));
  params.flowerAid = head->attachedBranchAnimAid;
  params.headStats = &source->headStats;
  params.joint = head->foodSourceJoint;
  params.useJointPosition = static_cast<uint32_t>(head->useLocator);
  params.locatorId = head->foodSourceLocator;
  params.flowerLocator = head->positionalLocator;
  params.seedLocator = head->dirLocator;
  params.modelSwitches = static_cast<uint32_t>(head->switchId);
  params.seedTag = source->seedTypeDb;
  params.flowerTag = source->flowerHeadTypeDb;
  params.anims = HeadAnimsOf(head->headAnims);
  bifPartInst_s* part = meCreateAndConnectPart(spec, &params.__bifPart);
  // The original appends without testing the group.
  AppendToGroup(spec, static_cast<uint32_t>(head->growthStage), part);
}
DETIP_NATIVE(sub_822BDBE8, meHandleItemHead);

// meHandleItemBranch(spec, item, done): a branch group part made and connected with its anim params (the item's own
// branch description unless it has none, then the branch template): a branch whose asset is named "fruit" takes the
// fruit speed, one with a hidden anim plays it first (no events) and its main anim after. The part becomes the section
// parent and joins its group list. A done item adds the branch to the bif journal (with the next anim stream) and sets
// the journal's group and index.
void meHandleItemBranch(bifSpecInst_s* spec, const dbBifSpecItem_s* item, support::supportPinataBifJournalData_s* done) {
  const dbBifSpecItem_Branch_Structure_s* branch = &item->branch;
  if (done != nullptr) {
    const uint32_t stream = NextAnimStream(spec);
    if (branch->growthStage != -1) {
      spec->journalGroup = static_cast<uint32_t>(branch->requiresCatalyst);
      spec->journalIndex = static_cast<uint32_t>(branch->growthStage);
    }
    const uint32_t startsGroup = (branch->requiresCatalyst != 0 || branch->growthStage == -1) ? 1u : 0u;
    support::supportPinataBifJournalAddPartDataToJournalData(done, stream, spec->journalIndex, branch->anim, branch->stopAnimAtEnd == 0 ? 1u : 0u, startsGroup);
    return;
  }
  const dbBifSpecItem_BranchTemplate_Structure_s* source = SourceOf(branch, spec->branchTemplate.get());
  const uint8_t* aid = branch->anim;
  char* nameBuffer = asset::assetDbGetNameBuffer();
  const char* name = asset::assetDbFindByHash(nameBuffer, aid) != 0 ? nameBuffer : kEmptyString;
  const bool isFruit = libcmt::strstr(name, kFruitString) != nullptr;

  BranchSetup* setup = New<BranchSetup>();
  bifPartGroupBranchParams_s& params = setup->params;
  bifPartGroupParamsInit(&params.__bifPart);
  NameParams(&params, kDefIdBifPartGroupBranch, kTagBifPartGroupBranch);
  params.__bifPart.owner = spec->owner;
  params.jointRef = kBranchJointDefault;
  params.unknown_F4 = 0.0f;
  params.unknown_F8 = 1.0f;
  if (AidIsSet(branch->preGrowthAnim)) {
    CopyAid(setup->animAid, branch->preGrowthAnim);
    std::memcpy(setup->eventAid, kEmptyAid, kAidSize);
    params.afterHiddenAid = aid;
  } else {
    CopyAid(setup->animAid, aid);
    CopyAid(setup->eventAid, branch->animEvent);
    params.afterHiddenAid = setup->emptyAid;
  }
  const dbBifSpec_AnimSettings_s& settings = source->animSettings;
  const float speed = isFruit ? settings.fruitBranchCycleDurationScale : settings.cycleDurationScale;
  meMakeBifAnimParams(spec, &params.anim, setup->animAid, setup->eventAid, speed, &settings.cycleDurationVariation, static_cast<uint32_t>(source->startAnimsOnDemand));

  params.jointRef = branch->extremityJoint;
  params.extremityTickInterval = source->extremityTickInterval;
  params.checkDiggableSurfaceHits = static_cast<uint32_t>(branch->checkDiggableSurfaceHits);
  params.unknown_F8 = source->minStuntCycle;

  // The effect count the section parent gives the branch, when the description asks for one.
  bifPartInst_s* parent = source->waterDropFx.useBudLocators != 0 ? spec->sectionParent.get() : nullptr;
  if (parent != nullptr) {
    bifMsgLocator_s msg;
    MsgInit(&msg, kMsgBranchGetIndex);
    SendObjMessage(parent, &msg);
    params.effectCount = msg.locatorId;
  } else {
    params.effectCount = 0;
  }
  CopyAid(params.effectAid, source->waterDropFx.emitterFxAid);
  params.rateDry = source->waterDropFx.emitterRateMin;
  params.rateWet = source->waterDropFx.emitterRateMax;
  params.ownersValue = branch->value;
  params.vertexPathBifUID = branch->vertexPathBifUID;
  params.__bifPart.growthStage = branch->growthStage;
  params.needsCatalyst = static_cast<uint32_t>(branch->requiresCatalyst);
  params.stopWhenGrown = static_cast<uint32_t>(branch->stopAnimAtEnd);
  params.growSpeed = settings.spurtCycleDurationScale;
  params.keepAnimOnClient = static_cast<uint32_t>(branch->keepAnimOnClient);
  params.unknown_F4 = source->stuntingProbability;

  // Whether the parent stack is deeper than the description allows: the parents after the first, plus this one.
  const ds::dsLinkedListNode_s* first = &spec->parents;
  for (const ds::dsLinkedListNode_s* node = spec->parents.prevPtr; node != nullptr; node = node->prevPtr) {
    first = node;
  }
  int32_t depth = 0;
  for (const ds::dsLinkedListNode_s* node = first->nextPtr; node != nullptr; node = node->nextPtr) {
    ++depth;
  }
  params.deeperThanAllowed = depth + 1 > source->stuntingImmunityDepth ? 1u : 0u;

  bifPartInst_s* part = meCreateAndConnectPart(spec, &params.__bifPart);
  Delete(setup);
  spec->sectionParent = part;
  const int32_t group = branch->growthStage;
  if (group >= 0) {
    AppendToGroup(spec, static_cast<uint32_t>(group), part);
  }
}
DETIP_NATIVE(sub_822BD378, meHandleItemBranch);

// meHandleItemFruitPoint(spec, item, done): a fruit point part made and connected (the item's own description unless it
// has none, then the template), with its locator, a random time in each of its two ranges and the description's kind
// and time, joining its group list.
void meHandleItemFruitPoint(bifSpecInst_s* spec, const dbBifSpecItem_s* item, support::supportPinataBifJournalData_s* done) {
  if (done != nullptr) {
    return;
  }
  const dbBifSpecItem_FruitPoint_Structure_s* point = &item->fruitPoint;
  const dbBifSpecItem_FruitPointTemplate_Structure_s* source = SourceOf(point, spec->fruitPointTemplate.get());
  bifPartFruitPointParams_s params{};
  bifPartParamsInit(&params.__bifPart);
  NameParams(&params, kDefIdBifPartProdPoint, kTagBifPartProdPoint);
  params.locatorId = 0;
  params.kind = 1;
  params.immaturityTime = 0.0f;
  params.__bifPart.owner = spec->owner;
  params.timeA = 0.0f;
  params.__bifPart.growthStage = point->growthStage;
  params.timeB = 0.0f;
  params.value = point->value;
  params.immaturityTime = RandomRange(source->immatureDurationVariation.x, source->immatureDurationVariation.y) + source->immatureDuration;
  params.timeB = RandomRange(source->pausedDurationVariation.x, source->pausedDurationVariation.y) + source->pausedDuration;
  params.timeA = source->productionTimeEach;
  params.kind = static_cast<uint32_t>(source->typeDb);
  params.locatorId = point->fruitLocator;
  bifPartInst_s* part = meCreateAndConnectPart(spec, &params.__bifPart);
  const int32_t group = point->growthStage;
  if (group >= 0) {
    AppendToGroup(spec, static_cast<uint32_t>(group), part);
  }
}
DETIP_NATIVE(sub_822BD9D8, meHandleItemFruitPoint);

}  // namespace detip::native::bif
