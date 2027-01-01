// entity_avatar_pinata_biftree_inst, native: a tree instance: its construction and destruction, its modes, its
// serialiser, its net pack tables, where it may be planted, its abilities, being hit, growing old, dropping seeds, its
// scale by kind and stage, and the two fields of a tree a bud reads.

#include <algorithm>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/anim/anim.h"
#include "game/asset/asset.h"
#include "game/bif/bif.h"
#include "game/db/db_types.h"
#include "game/diggablesurface/diggablesurface.h"
#include "game/ds/ds_list2.h"
#include "game/ds/ds_serialise.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bifplant/entity_avatar_pinata_bifplant_support.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_biftree/entity_avatar_pinata_biftree.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_biftree/entity_avatar_pinata_biftree_pending.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/scene/scene_region_types.h"
#include "game/scene/scene_types.h"
#include "game/scenegraph/scenegraph_types.h"
#include "game/serialise/serialise.h"
#include "game/stats/stats.h"
#include "game/support/support_avatar/support_avatar.h"

namespace detip::native::entity {

using namespace bifplant;

namespace {

constexpr float kFadeTime = 5.0f;       // 0x820E6E90
constexpr float kAnimStep = 0.01f;      // 0x820E62A4
constexpr float kSeedTime = 3.0f;       // 0x8212B3DC
constexpr float kMinRootRadius = 10.0f; // 0x8210A9F4

// The explosion a tree goes up in (supportAvatarExplodeInit: no pause, one second's fade, 0.7 of life, full effect
// scale, speeds 0.2 to 0.3).
constexpr float kExplodeFade = 1.0f;    // 0x8215C734
constexpr float kExplodeLife = 0.7f;    // 0x8204E438
constexpr float kExplodeScale = 1.0f;   // 0x8215C734
constexpr float kExplodeMinSpeed = 0.2f;  // 0x820C92DC
constexpr float kExplodeMaxSpeed = 0.3f;  // 0x8210AA10

constexpr uint32_t kOccupancyFlags = 1031;   // the pinata avatar's lastCallout word, and the cylinder's volume mask
constexpr uint32_t kVolumeMaskRoots = 1024;  // the volume the tree's roots take
constexpr uint32_t kMsgLeafy = 393;          // sent to the bif part when the tree starts growing
constexpr uint32_t kMsgStunted = 374;
constexpr uint32_t kMsgHasFruit = 412;
constexpr int32_t kCalloutGrowing = 144;
constexpr int32_t kCalloutExplode = 21;
constexpr int32_t kSeedMode = 4;
constexpr uint8_t kExplodedFlagsKept = 0x3F;
constexpr char kAngryMorphName[] = "MORPH_TARGET_ANGY";  // 0x8212C8BC

// The scales of trees of kinds 3 to 7, a float per growth stage (0x82BD8ED8 on, the tables one after another).
constexpr float kTreeScales[] = {
    0.4f, 0.7f, 1.0f,                         // kind 3 (0x82BD8ED8)
    0.4f, 0.65f, 0.85f, 1.0f,                 // kind 4 (0x82BD8EE4)
    0.4f, 0.6f, 0.75f, 0.9f, 1.0f,            // kind 5 (0x82BD8EF4)
    0.3f, 0.5f, 0.7f, 0.8f, 0.9f, 1.0f,       // kind 6 (0x82BD8F08)
    0.3f, 0.55f, 0.75f, 0.85f, 0.9f, 0.95f, 1.0f,  // kind 7 (0x82BD8F20)
};
constexpr uint32_t kTreeScalesStart[] = {0, 3, 7, 12, 18};  // kinds 3 to 7

// A tree's tag and the tag of its seed (0x82BD8F70, 14 pairs); a tag is looked up at tag - 1013 first.
struct SeedTag {
  int32_t tree;
  int32_t seed;
};

constexpr SeedTag kSeedTags[] = {
    {1013, 478}, {1014, 479}, {1015, 480}, {1016, 481}, {1017, 482}, {1018, 483}, {1019, 484},
    {1020, 485}, {1022, 487}, {1023, 488}, {1025, 491}, {1026, 492}, {1027, 493}, {1032, 490},
};
constexpr int32_t kSeedTagsFirst = 1013;

// The node types and names entityAvatarPinataBifTreeInst_Serialise saves under.
constexpr uint32_t kNodeListNode = 1003;
constexpr uint32_t kNodePerchPathLink = 0xFFFFB3D3u;  // -19501 as the original passes it
constexpr uint32_t kNodeWatermeter = 0xFFFF80F0u;     // -32528
constexpr uint32_t kNodeLifespan = 0xFFFF80ECu;       // -32532
constexpr uint32_t kNodeColourDisp = 0xFFFF80EAu;     // -32534
constexpr uint32_t kNodeVolume = 0xFFFF80EFu;         // -32529
constexpr uint32_t kNodeExplode = 9058;
constexpr uint32_t kNodeGrowthStage = 0xFFFF80F6u;    // -32522

// The tree's bif part manager, as the object and as the avatar the support messages take.
obj::objInst_s* Manager(entityAvatarPinataBifTreeInst_s* tree) {
  return tree->collaboration.get() != nullptr ? &tree->collaboration->inst : nullptr;
}

avatar::avatarInst_s* ManagerAvatar(entityAvatarPinataBifTreeInst_s* tree) {
  return avatar_support::AsAvatar(Manager(tree));
}

// The tree's first waiting catalyst (the node after its list's head), null for none.
// (The next one is bifplant::NextCatalyst.)
entityAvatarPinataBifPlantCatalyst_s* FirstCatalyst(entityAvatarPinataBifTreeInst_s* tree) {
  return reinterpret_cast<entityAvatarPinataBifPlantCatalyst_s*>(ListHead(&tree->catalystsWaitingToBeAddedList)->nextPtr.get());
}

// The channel of the model's blend shape named `name`: the scene graph's blend shape groups counted through in order.
// -1 for none.
int32_t FindModelChannel(model::modelInst_s* model, const char* name) {
  if (model == nullptr) {
    return -1;
  }
  const scenegraph::dbScenegraph_s* set = gl::glModelGetDbModel(model)->runtime->scenegraph;
  const int32_t groups = set->blendShapeListSize;
  if (groups <= 0) {
    return -1;
  }
  int32_t channel = 0;
  for (int32_t group = 0; group < groups; ++group) {
    const scenegraph::dbBlendShapeUnit_s& unit = set->blendShapeList[group];
    const Ptr<char>* names = unit.targetNames;
    for (int32_t i = 0; i < unit.numTargets; ++i) {
      if (gl::glStringCompare(names[i], name) == 0) {
        return channel;
      }
      ++channel;
    }
  }
  return -1;
}

// The model's scale set to `scale` on all three axes when it differs (the matrix made invalid and the model scale
// marked dirty), then the matrices rebuilt.
void SetUniformScale(avatar::avatarInst_s* inst, float scale) {
  ml::mlVec& modelScale = inst->_model.scale;
  if (!(scale == modelScale.x && scale == modelScale.y && scale == modelScale.z)) {
    modelScale = {scale, scale, scale};
    inst->_mtx.isValid = 0;
    inst->objectInstance._netsync.actualDirtyFlags |= avatar::kDirtyModelScale;
  }
  avatar::avatarMtxBuild(inst);
}

// The lifespan's mode set to `mode` (out of the excluded surface mode its excluded surface time goes back to the
// spec's); with `zeroLife` also its time until old age cleared. A lifespan already in `mode` is left alone.
void SetLifespanMode(entityAvatarPinataBifTreeInst_s* tree, int32_t mode, bool zeroLife) {
  bif::bifLifespan_s* lifespan = &tree->lifespan;
  if (lifespan->mode == mode) {
    return;
  }
  if (lifespan->mode == bif::kLifespanExcludedSurface) {
    lifespan->excludedSurfaceTime = lifespan->spec->excludedSurfaceTime;
  }
  if (zeroLife) {
    lifespan->timeUntilOldAge = 0.0f;
  }
  lifespan->mode = mode;
}

// A message of `id` with no fields sent to the tree's bif part.
void SendToBifPart(entityAvatarPinataBifTreeInst_s* tree, uint32_t id) {
  obj::objMsg_s msg{};
  obj::objMsgInit(&msg, id);
  SendMsg(Manager(tree), &msg);
}

// The juice's impact slot: the tree's impact (the original's function takes the avatar alone and returns 1).
void OnImpactSlot(avatar::avatarInst_s* avatar, avatar::avatarInst_s* other, const ml::mlVec* pos, const ml::mlVec* dir, uint32_t b, uint32_t c, uint32_t d) {
  entityAvatarPinataBifTree_meOnImpact(avatar);
}

void CalloutExec(avatar::avatarInst_s* inst, int32_t id) {
  avatar::avatarCalloutExec(&inst->_callout, id, nullptr, nullptr, inst, inst);
}

// Modes 5 and 6, wilting: the colour display to `reason`, the lifespan old with no life left, the bif part wilts, the
// tree unhappy and fully mature, its value worked out; the host sends the mode.
void EnterWilting(avatar::avatarInst_s* inst, uint32_t reason) {
  entityAvatarPinataBifTreeInst_s* tree = BifTreeOf(inst);
  if (tree->shouldStartTimer == 0) {
    return;
  }
  plant::SetColourTarget(&tree->colourDisp, reason);
  SetLifespanMode(tree, bif::kLifespanOld, true);
  support::supportPinataMsg_Send_Wilt(ManagerAvatar(tree), 0.0f);
  tree->isHappy = 0;
  tree->maturity = 8;
  inst->_pinata.isMature = 1;
  pinataavatar::pinataavatarInstSetMature(inst, 1u);
  meCalculateTreeValue(inst);
  if (IsHosting()) {
    entityAvatarPinataBifTreeNetSyncSendMode(inst);
  }
}

// Mode 3, grown: the colour display shows the water warning, the lifespan is mature, the cylinder is set, the tree is
// mature and happy; unless the happy meter events are frozen or the tree grew by a cheat the player's tree stats count
// it; the bag display refreshes and the host sends the tree's id.
void EnterGrown(avatar::avatarInst_s* inst) {
  entityAvatarPinataBifTreeInst_s* tree = BifTreeOf(inst);
  if (tree->shouldStartTimer == 0) {
    return;
  }
  if (tree->wasWarningAboutWater != 0) {
    plant::SetColourTarget(&tree->colourDisp, 3u);
  }
  bif::bifLifespanSetMode(&tree->lifespan, bif::kLifespanMature);
  if (tree->volume == 0) {
    avatar::avatarExtentUpdateAnimatedCylinderFromVolumeMask(inst, kOccupancyFlags);
    tree->volume = 1;
  }
  tree->maturity = 4;
  inst->_pinata.isMature = 1;
  pinataavatar::pinataavatarInstSetMature(inst, 1u);
  meCalculateTreeValue(inst);
  tree->isHappy = 1;
  if (support::supportPinataGetHappyMeterEventsFrozen() == 0 && (tree->cheatFlags & kBifTreeCheatGrown) == 0) {
    support::supportPinataAvatarLogPlayerEvent(inst, 3u);
    support::supportPinataMsg_Send_IncDecAutoPlayerStat(17u, inst->_pinata.tag, 1);
    // The original also passes 1, which the message does not take.
    support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(9243u);
  }
  support::supportPinataMsg_Send_CursorRefreshBagDisplay();
  if (IsHosting()) {
    entityAvatarPinataBifTreeNetSyncSendIdOnly(inst);
  }
}

// Mode 12, exploding: the explosion set up, the tree back to its growth stage's scale, the explode callout, the tree out
// of the A star map and unavailable.
void EnterExploding(avatar::avatarInst_s* inst) {
  entityAvatarPinataBifTreeInst_s* tree = BifTreeOf(inst);
  support::supportAvatarExplodeInit(&tree->explodeData, inst->scene, inst, 0u, kExplodeFade, kExplodeLife, kExplodeScale, kExplodeMinSpeed, kExplodeMaxSpeed);
  SetUniformScale(inst, meGetTreeScale(tree->numGrowthStages, tree->curGrowthStage));
  CalloutExec(inst, kCalloutExplode);
  pinataobj::pinataobjAffectAStar(inst, 0u);
  support::supportPinataAvatarSetupAvailability(inst, 0u);
}

// Mode 13: every controller of the anim mixer that is not paused is paused once more, the mixer marked changed for
// each stream that is. (The original counts in float against the u16 count, exact for every count.)
void EnterRestartAnims(avatar::avatarInst_s* inst) {
  anim::animMixer_s* mixer = inst->_anim.mixer;
  const int32_t count = static_cast<int32_t>(mixer->numStreams);
  for (int32_t i = 0; i < count; ++i) {
    anim::animCtrl_s* ctrl = mixer->streamUnits.get()[i].anCtrl;
    if (ctrl != nullptr && ctrl->paused != 0) {
      continue;
    }
    if (ctrl != nullptr) {
      ctrl->paused = static_cast<uint8_t>(ctrl->paused + 1);
    }
    mixer->dirty = 1;
    mixer->blendThresholdIsDirty = 1;
  }
}

// Mode 14, gone: the host drops the seed of the tree's kind (the tag table looked up at tag - 1013 first, then
// searched); then the tree is unavailable.
void EnterGone(avatar::avatarInst_s* inst) {
  if (!IsClient()) {
    const int32_t tag = inst->_pinata.tag;
    constexpr int32_t kCount = static_cast<int32_t>(sizeof(kSeedTags) / sizeof(kSeedTags[0]));
    // Retail quirk: the first guess reads wherever tag - 1013 points, inside the table or not; natively a guess
    // outside it misses.
    int32_t at = tag - kSeedTagsFirst;
    bool found = at >= 0 && at < kCount && kSeedTags[at].tree == tag;
    for (int32_t i = 0; !found && i < kCount; ++i) {
      if (kSeedTags[i].tree == tag) {
        at = i;
        found = true;
      }
    }
    if (found) {
      entityAvatarPinataBifTree_meDropSeed(inst, kSeedTags[at].seed);
    }
  }
  support::supportPinataAvatarSetupAvailability(inst, 0u);
}

}  // namespace

// _entityAvatarPinataBifTreeInstConstruct(inst, params, fromStream): the juice's handlers, the anim poses reset, the
// perch path list made; a new tree (not built from a stream) gets its starting fields, name, growth spurt height, anim
// mixer, bif parts, explosion data and value; every tree its water meter, colour display, lifespan, the model channel
// it fades and its anim built at once. Returns 1.
uint32_t _entityAvatarPinataBifTreeInstConstruct(avatar::avatarInst_s* inst, const obj::objParams_s* params, int32_t fromStream) {
  entityAvatarPinataBifTreeInst_s* tree = BifTreeOf(inst);
  const StatsTree* stats = BifTreeStats(inst);
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(inst);
  model::modelInst_s* model = inst->_model.draw;
  if (juice != nullptr) {
    juice->onImpact = OnImpactSlot;
    pinatajuice::pinatajuiceInstSetOnSetXZ(juice, _entityAvatarPinataBifTreeInstSetXZ);
    pinatajuice::pinatajuiceInstSetAdjustOccupancy(juice, entityAvatarPinataBifTree_meAffectAStar);
  }
  for (uint32_t buffer = 0; buffer < 2; ++buffer) {
    anim::animPose_s* pose = gl::glModelGetPoseOverride(model, buffer);
    anim::animPoseReset(pose != nullptr ? pose : gl::glModelGetPoseStandard(model, buffer));
  }
  ds::dsList2ConstructX(&tree->perchPathLinks, static_cast<int32_t>(sizeof(perchPathLink_s)), 0, 0);
  tree->perchPathLinks.allocSize = 4;
  if (fromStream == 0) {
    tree->waitForWaterTimer = 0.0f;
    tree->mode = kBifTreeModeNone;
    tree->projectileHitDelayTimer = 0.0f;
    tree->wantedMode = kBifTreeModeYoung;
    tree->prevMode = kBifTreeModeNone;
    tree->requiredTicks = 2;
    tree->isBeingWatered = 0;
    tree->wasWarningAboutWater = 0;
    tree->isPermanentlyHappy = 0;
    tree->numCatalystsAdded = 0;
    tree->maturity = 2;
    inst->_pinata.isMature = 0;
    pinataavatar::pinataavatarInstSetMature(inst, 0u);
    tree->value = 0;
    tree->numFruitProduced = 0;
    tree->receivedBoostFertiliser = 0;
    tree->pathObjectTimer = stats->pathObjectUpdateDelay;
    tree->shouldStartTimer = 1;
    tree->stuntedAlertTimer = 0.0f;
    tree->stuntedAlertHandle = 0xFFFFFFFFu;
    tree->catalystsWaitingToBeAddedList.prevPtr = nullptr;
    tree->catalystsWaitingToBeAddedList.nextPtr = nullptr;
    tree->happyTimer = 0.0f;
    tree->happyHandle = 0xFFFFFFFFu;
    libcmt::strncpy_s(tree->name, kBifTreeNameSize, BifTreeParamsOf(params)->name, kBifTreeNameSize - 1);
    const float height = stats->autoGrowthHeight * inst->_model.scale.z;
    tree->growthSpurtHeightMax = height;
    tree->isPastGrowthSpurt = height > 0.0f ? 0u : 1u;
    uint8_t aid[avatar::kAidSize];
    stats::statsAvatarBifTreeGetSpecAid(stats, aid);
    const uint32_t anims = support::supportPinataBifSpecGetNumAnims(aid) & 0xFFFFu;
    if (inst->_anim.mixer.get() != nullptr) {
      anim::animMixerFree(inst->_anim.mixer);
      inst->_anim.mixer = nullptr;
    }
    avatar::avatarAnimAllocMixer(inst, anims);
    anim::animMixer_s* mixer = inst->_anim.mixer;
    auto* counter = static_cast<bif::bifSpecAnimCounter_s*>(gl::glMemAlloc(static_cast<uint32_t>(sizeof(bif::bifSpecAnimCounter_s))));
    counter->nextStream = 0;
    counter->mixer = mixer;
    tree->animCounter = counter;
    tree->curGrowthStage = 0;
    tree->numGrowthStages = stats->bifcommon.numGrowthStages;
    tree->animBlendMode = stats->startsHappy != 0 ? 34 : 33;
    entityAvatarPinataBifTreeBifPartManagerCreateBifComponents(inst, nullptr);
    support::supportPinataMsg_Send_IsPastGrowthSpurt(ManagerAvatar(tree), 0u);
    support::supportPinataAvatarLogPlayerEvent(inst, 2u);
    gl::glMemClear1(&tree->explodeData, 0, static_cast<uint32_t>(sizeof(tree->explodeData)));
    juice->display.showMeter = 1;
    juice->display.shown = 1;
    tree->catalystMask = support::meGetCatalystItemCount(AsCommonStats(stats));
    meCalculateTreeValue(inst);
  }
  bif::bifWatermeterCreate(&tree->watermeter, stats->waterMeter, inst);
  // Retail quirk: the juice is written through without the null test the handlers above had.
  tree->isHappy = 1;
  juice->display.unknown_08 = 2;
  pinatajuice::pinatajuiceInstSetBifMeterValue(juice);
  const bif::bifWatermeter_s* meter = support::supportPinataMsg_Send_GetWaterMeter(inst);
  juice->display.meterMin = fpu::ConvertToInt32TowardZero(meter->spec.minLevel);
  juice->display.meterMax = fpu::ConvertToInt32TowardZero(meter->spec.levels[6]);
  bif::bifColourDispInit(&tree->colourDisp, inst, stats->colourDisp);
  bif::bifLifespan_s* lifespan = &tree->lifespan;
  lifespan->growthTime = 0.0f;
  lifespan->owner = inst;
  lifespan->spec = &stats->lifespan;
  lifespan->bestPossibleGrowthTime = stats->lifespan.bestPossibleGrowthTime;
  lifespan->standardGrowthTime = stats->lifespan.standardGrowthTime;
  lifespan->timeUntilOldAge = stats->lifespan.oldAgeTime;
  lifespan->timeUntilDieing = stats->lifespan.dieTime;
  lifespan->timeUntilDead = stats->lifespan.deadTime;
  lifespan->mode = 0;
  lifespan->excludedSurfaceTime = stats->lifespan.excludedSurfaceTime;
  lifespan->prevMode = 0;
  lifespan->deadTimerDuration = stats->lifespan.deadTime;
  tree->volume = 0;
  tree->fadeChannel = FindModelChannel(inst->_model.draw, kAngryMorphName);
  tree->fadeTimer = kFadeTime;
  pinataavatar::pinataavatarInst_s* pinata = avatar_support::PinataAvatarOf(inst);
  pinata->visible = 0;
  pinata->lastCallout = kOccupancyFlags;
  avatar::meUpdateAnim(inst, kAnimStep);
  avatar::avatarAnimBuildAnimation(inst);
  avatar::avatarMtxBuild(inst);
  avatar::avatarExtentUpdateProximitySphereScale(inst);
  gl::glModelSetDoubleBufferedPoseDirty(model);
  return 1;
}
DETIP_NATIVE(sub_823145F0, _entityAvatarPinataBifTreeInstConstruct);

// _entityAvatarPinataBifTreeInstDestruct(inst): the perch path list and the bif parts gone, the anim counter freed, the
// waiting catalysts freed (as many as were counted first), the tree out of the catalyst relay list and the anim
// manager; an exploding tree back to full size; the explosion's model flags cleared and its bits freed.
void _entityAvatarPinataBifTreeInstDestruct(avatar::avatarInst_s* inst) {
  entityAvatarPinataBifTreeInst_s* tree = BifTreeOf(inst);
  int32_t count = 0;
  for (entityAvatarPinataBifPlantCatalyst_s* node = FirstCatalyst(tree); node != nullptr; node = NextCatalyst(node)) {
    ++count;
  }
  ds::dsList2Destruct(&tree->perchPathLinks);
  entityAvatarPinataBifTreeBifPartManagerDestroyBifComponents(inst);
  if (tree->animCounter.get() != nullptr) {
    gl::glMemFree(tree->animCounter);
    tree->animCounter = nullptr;
  }
  if (count != 0) {
    entityAvatarPinataBifPlantCatalyst_s* node = FirstCatalyst(tree);
    for (int32_t i = 0; node != nullptr && i < count; ++i) {
      entityAvatarPinataBifPlantCatalyst_s* next = NextCatalyst(node);
      Unlink(&node->node);
      gl::glMemFree(node);
      node = next;
    }
  }
  Unlink(&tree->listNode);
  if (inst->animManagerList != -1) {
    avatar::avatarAnimManagerUnRegister(inst);
  }
  if (tree->mode == kBifTreeModeExplode) {
    SetUniformScale(inst, 1.0f);
  }
  support::supportAvatarExplode_s* explode = &tree->explodeData;
  if (explode->ownerAvatar.get() == nullptr) {
    return;
  }
  model::modelInst_s* explodeModel = explode->ownerAvatar->_model.draw;
  if (explodeModel != nullptr) {
    uint8_t* flags = gl::glModelGetExplodeFlags(explodeModel);
    *flags = static_cast<uint8_t>(*flags & kExplodedFlagsKept);
  }
  if (explode->bitInfo.get() != nullptr) {
    gl::glMemFree(explode->bitInfo);
    explode->bitInfo = nullptr;
  }
}
DETIP_NATIVE(sub_82314A10, _entityAvatarPinataBifTreeInstDestruct);

// _entityAvatarPinataBifTreeInstSetMode(inst, mode): leaving the old mode (the produce paused again or not, the timer
// flag set for most) then entering the new one; at the end the climb abilities follow the mode.
void _entityAvatarPinataBifTreeInstSetMode(avatar::avatarInst_s* inst, uint32_t mode) {
  entityAvatarPinataBifTreeInst_s* tree = BifTreeOf(inst);
  const uint32_t old = static_cast<uint32_t>(tree->mode);
  if (old == mode) {
    return;
  }
  switch (old) {
    case kBifTreeModeDecoy:
      support::supportPinataAvatarSetupAvailability(inst, 1u);
      tree->shouldStartTimer = 1;
      break;
    case kBifTreeModeMarkedForSale:
    case kBifTreeModeMarkedForPacking:
      support::supportPinataMsg_Send_PauseProduce(Manager(tree), 0u);
      tree->shouldStartTimer = 0;
      break;
    case kBifTreeModeRestartAnims:
      tree->shouldStartTimer = 0;
      break;
    default:
      tree->shouldStartTimer = 1;
      break;
  }
  tree->mode = static_cast<int32_t>(mode);
  const bool startTimer = tree->shouldStartTimer != 0;
  uint32_t climb = 0;
  uint32_t ability9 = 0;
  switch (mode) {
    case kBifTreeModeYoung:
      // Growing: the lifespan growing, the growing callout, the leafy message to the bif part; the host adds the
      // delayed catalysts.
      if (startTimer) {
        SetLifespanMode(tree, bif::kLifespanGrowing, false);
        CalloutExec(inst, kCalloutGrowing);
        SendToBifPart(tree, kMsgLeafy);
        if (!IsClient()) {
          _entityAvatarPinataBifTreeAddDelayCatalysts(inst, -1);
        }
      }
      climb = 1;
      break;
    case kBifTreeModeGrown:
      // Past the growth spurt: the bif part told, the path object's flag bit 3 kept as it was.
      if (startTimer) {
        const uint32_t flags = inst->_pathObject.pathObject->flags;
        support::supportPinataMsg_Send_IsPastGrowthSpurt(ManagerAvatar(tree), 1u);
        scene::scenePathObject_s* path = inst->_pathObject.pathObject;
        path->flags |= flags & 8u;
      }
      climb = 1;
      break;
    case kBifTreeModeMature:
      EnterGrown(inst);
      climb = 1;
      ability9 = 1;
      break;
    case kBifTreeModeWaitForOldAge:
      tree->isHappy = 0;
      climb = 1;
      ability9 = 1;
      break;
    case kBifTreeModeOldAged:
      EnterWilting(inst, 4u);
      climb = 1;
      ability9 = 1;
      break;
    case kBifTreeModeDying:
      EnterWilting(inst, 2u);
      climb = 1;
      ability9 = 1;
      break;
    case kBifTreeModeDecoy:
      support::supportPinataAvatarSetupAvailability(inst, 0u);
      break;
    case kBifTreeModeTolerateExcludedSurface:
    case kBifTreeModeNetSync:
      if (startTimer) {
        if (mode == kBifTreeModeTolerateExcludedSurface) {
          // Stunted: the lifespan's mode kept as its previous one and set to the excluded surface mode; an unripe tree
          // is unhappy; the character event.
          bif::bifLifespan_s* lifespan = &tree->lifespan;
          lifespan->prevMode = lifespan->mode;
          if (lifespan->mode != bif::kLifespanExcludedSurface) {
            lifespan->mode = bif::kLifespanExcludedSurface;
          }
          if (tree->maturity == 2) {
            tree->isHappy = 0;
          }
          if (game::gameGetMatureEventsOn() != 0) {
            game::gameEventSendCharacterFromTable(383u, 130u, inst, nullptr, nullptr, 1u);
          }
        } else {
          SendToBifPart(tree, kMsgStunted);
        }
      }
      climb = 1;
      ability9 = tree->maturity != 2 ? 1u : 0u;
      break;
    case kBifTreeModeMarkedForSale:
      support::supportPinataMsg_Send_PauseProduce(Manager(tree), 1u);
      climb = 1;
      ability9 = 1;
      break;
    case kBifTreeModeMarkedForPacking:
      support::supportPinataMsg_Send_PauseProduce(Manager(tree), 1u);
      break;
    case kBifTreeModeExplode:
      EnterExploding(inst);
      break;
    case kBifTreeModeRestartAnims:
      EnterRestartAnims(inst);
      climb = 1;
      ability9 = 1;
      break;
    case kBifTreeModeDelete:
      EnterGone(inst);
      break;
    default:
      break;
  }
  entityAvatarPinataBifTree_meSetClimbAbilities(inst, climb, ability9);
}
DETIP_NATIVE(sub_82314C10, _entityAvatarPinataBifTreeInstSetMode);

namespace {

// The tree's bif parts, in a pushed block: a read stream (or its stub) makes the anim counter again and, once pushed,
// builds the parts from the stream; a write stream, once pushed, writes the part object and its parts.
void SerialiseBifParts(serialise::serialiseStream_s* stream, avatar::avatarInst_s* inst) {
  entityAvatarPinataBifTreeInst_s* tree = BifTreeOf(inst);
  const uint32_t type = stream->streamType;
  if (type == serialise::kStreamRead || type == serialise::kStreamReadStub) {
    anim::animMixer_s* mixer = inst->_anim.mixer;
    auto* counter = static_cast<bif::bifSpecAnimCounter_s*>(gl::glMemAlloc(static_cast<uint32_t>(sizeof(bif::bifSpecAnimCounter_s))));
    counter->nextStream = 0;
    counter->mixer = mixer;
    tree->animCounter = counter;
    if (serialise::serialiseStreamRW_Push(stream) == 0) {
      return;
    }
    stream->isSerialisingLoop = 1;
    entityAvatarPinataBifTreeBifPartManagerCreateBifComponents(inst, stream);
  } else {
    if (serialise::serialiseStreamRW_Push(stream) == 0) {
      return;
    }
    stream->isSerialisingLoop = 1;
    obj::objInst_s* part = Manager(tree);
    serialise::serialiseStreamRW_ObjectX(stream, &part, "bifPart", nullptr);
    support::supportPinataBifSerialiseParts(tree->collaboration, stream);
  }
  stream->isSerialisingLoop = 0;
  serialise::serialiseStreamRW_EndStructureX2(stream);
}

}  // namespace

// entityAvatarPinataBifTreeInst_Serialise(stream, inst): the tree's fields by name, its perch path links, water meter,
// lifespan, colour display, volume, waiting catalysts and explosion data; then (in a pushed block) its bif parts,
// built again when reading, and its part growth stages. Its happy handle is reset to -1 on a read. Returns 1.
int32_t entityAvatarPinataBifTreeInst_Serialise(serialise::serialiseStream_s* stream, avatar::avatarInst_s* inst) {
  using namespace serialise;
  entityAvatarPinataBifTreeInst_s* tree = BifTreeOf(inst);
  serialiseStreamSetStructureSizeIfUnset(stream, avatar_support::EntityInstanceSize<entityAvatarPinataBifTreeInst_s>());
  RWStructure(stream, &tree->listNode, "listNode", kNodeListNode, 1u, ds::dsLinkedListNode_Serialise);
  RWIntLeaveSuccess(stream, &tree->mode, "mode");
  RWIntLeaveSuccess(stream, &tree->wantedMode, "wantedMode");
  RWIntLeaveSuccess(stream, &tree->prevMode, "prevMode");
  RWBool(stream, &tree->isHappy, "isHappy");
  RWBool(stream, &tree->isPermanentlyHappy, "isPermanentlyHappy");
  if (stream->streamType == kStreamRead) {
    tree->happyHandle = 0xFFFFFFFFu;
  }
  ds::dsList2_s* links = &tree->perchPathLinks;
  for (uint8_t* link = ds::dsList2SerialiseInitX(stream, links, static_cast<int32_t>(sizeof(perchPathLink_s)), "perchPathLinks"); link != nullptr; link = ds::dsList2SerialiseLoopX(stream, links, link)) {
    RWStructure(stream, reinterpret_cast<perchPathLink_s*>(link), "perchPathLinks", kNodePerchPathLink, 1u, perchPathLink_Serialise);
  }
  RWStructure(stream, &tree->watermeter, "watermeter", kNodeWatermeter, 1u, bif::bifWatermeter_Serialise);
  RWBool(stream, &tree->isBeingWatered, "isBeingWatered");
  RWFloat(stream, &tree->waitForWaterTimer, "waitForWaterTimer");
  RWFloat(stream, &tree->projectileHitDelayTimer, "projectileHitDelayTimer");
  RWFloat(stream, &tree->pathObjectTimer, "pathObjectTimer");
  RWStructure(stream, &tree->lifespan, "lifespan", kNodeLifespan, 1u, bif::bifLifespan_Serialise);
  RWStructure(stream, &tree->colourDisp, "colourDisp", kNodeColourDisp, 1u, bif::bifColourDisp_Serialise);
  RWStructure(stream, &tree->volume, "volume", kNodeVolume, 1u, bif::bifVolume_Serialise);
  RWBool(stream, &tree->isPastGrowthSpurt, "isPastGrowthSpurt");
  RWFloat(stream, &tree->growthSpurtHeightMax, "growthSpurtHeightMax");
  RWInt(stream, &tree->requiredTicks, "requiredTicks");
  RWInt(stream, &tree->growingBifPartCount, "growingBifPartCount");
  RWInt(stream, &tree->numGrowthStages, "numGrowthStages");
  RWInt(stream, &tree->curGrowthStage, "curGrowthStage");
  RWIntLeaveSuccess(stream, &tree->animBlendMode, "animBlendMode");
  RWInt(stream, &tree->preferredSurfaces, "preferredSurfaces");
  RWFloat(stream, &tree->excludedSurfaceTimer, "excludedSurfaceTimer");
  RWByteLeaveSuccess(stream, &tree->prevSurface, "prevSurface");
  RWStructure(stream, &tree->catalystsWaitingToBeAddedList, "catalystsWaitingToBeAddedList", kNodeListNode, 1u, ds::dsLinkedListNode_Serialise);
  RWInt(stream, &tree->numCatalystsAdded, "numCatalystsAdded");
  RWIntLeaveSuccess(stream, &tree->maturity, "maturity");
  RWBool(stream, &tree->wasWarningAboutWater, "wasWarningAboutWater");
  RWInt(stream, &tree->value, "value");
  RWInt(stream, &tree->numFruitProduced, "numFruitProduced");
  RWBool(stream, &tree->receivedBoostFertiliser, "receivedBoostFertiliser");
  RWBool(stream, &tree->shouldStartTimer, "shouldStartTimer");
  RWStructure(stream, &tree->explodeData, "explodeData", kNodeExplode, 1u, support::supportAvatarExplode_Serialise);
  RWInt(stream, &tree->catalystMask, "catalystMask");
  RWFloat(stream, &tree->stuntedAlertTimer, "stuntedAlertTimer");
  serialiseStreamRW_XuiHandleX(stream, &tree->stuntedAlertHandle, "stuntedAlertHandle");
  RWInt(stream, &tree->cheatFlags, "cheatFlags");
  SerialiseBifParts(stream, inst);
  if (tree->partGrowthStages.get() != nullptr) {
    stream->isSerialisingLoop = 1;
    for (int32_t i = 0; i < tree->numGrowthStages; ++i) {
      // The stage's address is read again for each step, as the original does.
      if (serialiseStreamRW_BeginStructureX(stream, &tree->partGrowthStages.get()[i], "partGrowthStages", kNodeGrowthStage, 1u) != 0) {
        support::supportPinataBifMsgRelayGrowthStage_Serialise(stream, &tree->partGrowthStages.get()[i]);
        if (serialiseStreamRW_EndStructureX2(stream) != 0) {
          continue;
        }
      }
      serialiseStreamRW_Failed(stream, &tree->partGrowthStages.get()[i], static_cast<uint32_t>(sizeof(entityAvatarPinataBifPlantGrowthStage_s)));
    }
    stream->isSerialisingLoop = 0;
  }
  return 1;
}
DETIP_NATIVE(sub_82315CA0, entityAvatarPinataBifTreeInst_Serialise);

// entityAvatarPinataBifTreeInstInitDataTable(): the tree's pack instances over their entries (the instances live with
// the net sync, entity_avatar_pinata_biftree_netsync.cpp).
void entityAvatarPinataBifTreeInstInitDataTable() {
  entityAvatarPinataBifTreeNetSyncInitPacks();
}
DETIP_NATIVE(sub_82314508, entityAvatarPinataBifTreeInstInitDataTable);

// _entityAvatarPinataBifTreeInstSetXZ(inst, pos, pyr): the tree moved (the player places it): the place ability follows
// where the cursor may put it, and the plant abilities where it may be planted.
void _entityAvatarPinataBifTreeInstSetXZ(avatar::avatarInst_s* inst, const ml::mlVec* pos, const ml::mlRot_s* pyr) {
  if (pos == nullptr) {
    return;
  }
  app::appScene_s* scene = inst->scene;
  pinataavatar::pinataavatarSetXZ(inst, pos, pyr);
  const uint32_t canPlace = support::supportPinataCursorCanBePlaced(inst, scene, 1u);
  uint32_t canPlant = 0;
  if (canPlace != 0) {
    canPlant = entityAvatarPinataBifTreeInstGetCanBePlanted(inst);
  }
  support::supportPinataMsg_Send_AbilityModify(inst, 12u, canPlace);
  support::supportPinataMsg_Send_AbilityModify(inst, 22u, canPlant);
  support::supportPinataMsg_Send_AbilityModify(inst, 13u, canPlant);
  support::supportPinataMsg_Send_AbilityModify(inst, 8u, canPlant);
}
DETIP_NATIVE(sub_82315370, _entityAvatarPinataBifTreeInstSetXZ);

// entityAvatarPinataBifTreeInstGetCanBePlanted(inst): whether the tree grows on the diggable surface it stands on.
uint32_t entityAvatarPinataBifTreeInstGetCanBePlanted(avatar::avatarInst_s* inst) {
  ml::mlVec pos;
  avatar::avatarPosGet(inst, &pos);
  const uint32_t type = support::supportPinataSurfaceGetDiggableSurfaceTypeAtPosition(inst->scene, &pos, 0u) & 0xFFu;
  // slw: a shift by 32 or more (of the low six bits) gives 0.
  const uint32_t shift = type & 63u;
  const uint32_t bit = shift < 32 ? 1u << shift : 0u;
  return (bit & BifTreeOf(inst)->preferredSurfaces) != 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_82315408, entityAvatarPinataBifTreeInstGetCanBePlanted);

// entityAvatarPinataBifTreeInstSetPreferredSurfaces(inst): the surfaces the tree grows on, from the stats of its
// surface tag.
void entityAvatarPinataBifTreeInstSetPreferredSurfaces(avatar::avatarInst_s* inst) {
  entityAvatarPinataBifTreeInst_s* tree = BifTreeOf(inst);
  tree->preferredSurfaces = 0;
  stats::statsManagerUnit_s* unit = stats::meLoadStats(BifTreeStats(inst)->bifcommon.seedTag);
  const stats::statsAvatarSeed_s* seedStats = stats::StatsAs<stats::statsAvatarSeed_s>(unit != nullptr ? unit->common.get() : nullptr);
  tree->preferredSurfaces = seedStats->preferredSurfaces;
  // The unit's use dropped again (statsCommon's close, inlined).
  --unit->refCount;
}
DETIP_NATIVE(sub_82315468, entityAvatarPinataBifTreeInstSetPreferredSurfaces);

// _entityAvatarPinataBifTreeInstTrySetOldAge(inst, dying): on the host, a tree not waiting for old age that is dying
// warns of its water meter's danger and dies; else it grows old, with fruit or bare (the manager answers 412).
void _entityAvatarPinataBifTreeInstTrySetOldAge(avatar::avatarInst_s* inst, uint32_t dying) {
  entityAvatarPinataBifTreeInst_s* tree = BifTreeOf(inst);
  if (IsClient()) {
    return;
  }
  uint32_t mode;
  if (tree->mode != kBifTreeModeWaitForOldAge && dying != 0) {
    support::supportPinataMsg_Send_WaterMeterInDangerLevels(ManagerAvatar(tree), 3u);
    mode = kBifTreeModeDying;
  } else {
    bif::bifMsg_s msg{};
    obj::objMsgInit(&msg.header, kMsgHasFruit);
    msg.value.i = -1;
    msg.growthStage.i = -1;
    msg.pass = 1;
    msg.arg[0].u = 0;
    msg.arg[1].u = 0;
    SendMsg(Manager(tree), &msg.header);
    mode = msg.arg[1].i != 0 ? kBifTreeModeWaitForOldAge : kBifTreeModeOldAged;
  }
  _entityAvatarPinataBifTreeInstSetMode(inst, mode);
}
DETIP_NATIVE(sub_82315640, _entityAvatarPinataBifTreeInstTrySetOldAge);

// entityAvatarPinataBifTree_meOnImpact(inst): the tree was hit: a loud noise where it stands, the explode mode, and the
// mode sent unless this box is a client of a running session (one that does not host it). Returns 1.
uint32_t entityAvatarPinataBifTree_meOnImpact(avatar::avatarInst_s* inst) {
  ml::mlVec pos{0.0f, 0.0f, 0.0f};
  avatar::avatarPosGet(inst, &pos);
  support::supportPinataMsg_Send_LoudNoise(&pos, inst->scene);
  _entityAvatarPinataBifTreeInstSetMode(inst, kBifTreeModeExplode);
  platform::online::liveSessionInst_s* session = platform::online::liveSessionsGetByKey(0u);
  if (session == nullptr || platform::online::liveSessionInstGetState(session) == 0 || platform::online::liveSessionInstGetIsHost(session) != 0) {
    entityAvatarPinataBifTreeNetSyncSendMode(inst);
  }
  return 1;
}
DETIP_NATIVE(sub_82315838, entityAvatarPinataBifTree_meOnImpact);

// entityAvatarPinataBifTree_meSetClimbAbilities(inst, on, ability9) (name proposed): the tree's climb abilities (3 to
// 6, 53 and 122) switched with on, ability 9 with ability9.
void entityAvatarPinataBifTree_meSetClimbAbilities(avatar::avatarInst_s* inst, uint32_t on, uint32_t ability9) {
  for (const uint32_t ability : {3u, 4u, 5u, 6u, 53u, 122u}) {
    support::supportPinataMsg_Send_AbilityModify(inst, ability, on);
  }
  support::supportPinataMsg_Send_AbilityModify(inst, 9u, ability9);
}
DETIP_NATIVE(sub_823158D0, entityAvatarPinataBifTree_meSetClimbAbilities);

// meGetTreeScale(kind, stage): a tree's scale at a growth stage: 1 for kind 1, from the kind's table for kinds 3 to 7,
// else (stage + 1) / kind. (The original reads its tables without a bound; a stage past a kind's table reads the next
// kind's.)
float meGetTreeScale(int32_t kind, int32_t stage) {
  switch (static_cast<uint32_t>(kind) - 1u) {
    case 0:
      return 1.0f;
    case 2:
    case 3:
    case 4:
    case 5:
    case 6:
      return kTreeScales[kTreeScalesStart[kind - 3] + static_cast<uint32_t>(stage)];
    default:
      break;
  }
  const float kinds = static_cast<float>(kind);
  const float stages = static_cast<float>(stage + 1);
  return stages / kinds;
}
DETIP_NATIVE(sub_82315960, meGetTreeScale);

// entityAvatarPinataBifTree_meDropSeed(inst, seedTag) (name proposed): the host drops a seed of seedTag where the tree
// stands (in the active scene), outside the garden's budget, growing in three seconds.
void entityAvatarPinataBifTree_meDropSeed(avatar::avatarInst_s* inst, int32_t seedTag) {
  if (IsClient()) {
    return;
  }
  ml::mlVec pos;
  avatar::avatarPosGet(inst, &pos);
  garden::gardenBudgetSetException(seedTag, 28);
  app::appScene_s* scene = appSceneGetSceneInState(1);
  static const ml::mlRot_s kRotZero{};  // zeroRot (0x8211A2EC)
  avatar::avatarInst_s* seed = spawn::spawn_supportPinataCreateGeneral(scene, &pos, &kRotZero, 1.0f, seedTag, 1.0f, 0u);
  garden::gardenBudgetSetException(1, 46);
  *entityAvatarPinataSeedGetMode(seed) = kSeedMode;
  // The original clears the seed's +5276, its shouldNotifyAnimalsOnRest (the plant's drop takes it for the seed hole).
  *entityAvatarPinataSeedGetShouldNotifyAnimalsOnRest(seed) = 0;
  entityAvatarPinataSeed_meRandomiseSize(seed, kSeedTime);
}
DETIP_NATIVE(sub_82315A58, entityAvatarPinataBifTree_meDropSeed);

// meAffectAStar (the tree's)(inst, blocks): in a scene, the host marks the garden's diggable surface around the tree's
// roots (their volume's radius times the stats' root scale, at least 10) as planted or not; then the tree's occupancy
// (its juice's stats, none without them) blocks path finding or stops blocking it.
void entityAvatarPinataBifTree_meAffectAStar(avatar::avatarInst_s* inst, uint32_t blocks) {
  if (inst->scene.get() == nullptr) {
    return;
  }
  if (!IsClient()) {
    diggablesurface::diggablesurfaceInst_s* surface = garden::gardenMainGetLinkedDiggableSurface(inst->scene->game->garden);
    const StatsTree* stats = BifTreeStats(inst);
    const auto* volume = reinterpret_cast<const avatar::avatarVolumeUnitSphere_s*>(avatar::avatarVolumeGetFirstVolumeUnitMatching(inst, kVolumeMaskRoots, 0u, 0xFFFFFFFFu, 0u));
    float radius = volume->radius * stats->bifcommon.avatarCommon.common.drawnScale;
    radius = std::max(kMinRootRadius, radius);
    ml::mlVec pos;
    avatar::avatarPosGet(inst, &pos);
    diggablesurface::diggablesurfacePlantUpdateAtWp(surface, &pos, radius, blocks);
  }
  uint32_t cells = 0;
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(inst);
  if (juice != nullptr && juice->statsUnit.get() != nullptr && juice->statsUnit->common.get() != nullptr) {
    cells = stats::StatsAs<StatsTree>(juice->statsUnit->common.get())->bifcommon.avatarCommon.common.canConstrainAStarFreeSpace;
  }
  pinataavatar::pinataAvatarAdjustOccupancy(inst, blocks, cells);
}
DETIP_NATIVE(sub_82315710, entityAvatarPinataBifTree_meAffectAStar);

// entityAvatarPinataBifTree_meAddDelayCatalysts(tree, count, scene) (name proposed: the delayed catalysts of a tree):
// for the first `count` of the parts 1, 2 and 4 of the tree's bif spec, a catalyst (16) at the growth stage the spec
// gives the part: sent to the tree's bif part manager at once when the tree is at that stage (counted when it took),
// else kept on the waiting list; then the manager's anim duration is set to 0.5.
void entityAvatarPinataBifTree_meAddDelayCatalysts(avatar::avatarInst_s* tree, int32_t count, app::appScene_s* scene) {
  constexpr uint32_t kCatalyst = 16;
  constexpr uint32_t kParts[] = {1, 2, 4};
  constexpr float kAnimDuration = 0.5f;  // 0x820CC70C
  entityAvatarPinataBifTreeInst_s* part = BifTreeOf(tree);
  auto* spec = static_cast<bif::bifSpecInst_s*>(gl::glMemAlloc(static_cast<uint32_t>(sizeof(bif::bifSpecInst_s))));
  spec->parents.prevPtr = nullptr;
  spec->parents.nextPtr = nullptr;
  bif::bifSpecInstReset(spec);
  uint8_t aid[avatar::kAidSize];
  support::supportPinataMsg_Send_GetBifSpecAid(tree, aid);
  const auto* items = static_cast<const bif::dbBifSpecItem_s*>(asset::assetManOpen_821D1CD0(aid));
  for (int32_t i = 0; i < count; ++i) {
    auto* node = static_cast<entityAvatarPinataBifPlantCatalyst_s*>(gl::glMemAlloc(static_cast<uint32_t>(sizeof(entityAvatarPinataBifPlantCatalyst_s))));
    node->catalyst = kCatalyst;
    // Retail quirk: past the third part the original reads the table on into its frame; its callers ask for 3 at most.
    const uint32_t which = i < 3 ? kParts[i] : 0u;
    const int32_t stage = bif::bifSpecGetPartCatalystGrowthStage(spec, items, which);
    node->growthStage = stage;
    if (stage == part->curGrowthStage) {
      const uint32_t sent = support::supportPinataMsg_Send_Catalyst(ManagerAvatar(part), node->catalyst, 1u, scene, -1);
      part->numCatalystsAdded = (sent != 0 ? 1 : 0) + part->numCatalystsAdded;
      gl::glMemFree(node);
      continue;
    }
    ds::dsLinkedListNode_s* last = &part->catalystsWaitingToBeAddedList;
    if (part->catalystsWaitingToBeAddedList.nextPtr != nullptr) {
      do {
        last = last->nextPtr;
      } while (last->nextPtr != nullptr);
    }
    last->nextPtr = &node->node;
    node->node.prevPtr = last;
    node->node.nextPtr = nullptr;
  }
  support::supportPinataMsg_Send_SetAnimDuration(ManagerAvatar(part), kAnimDuration, 0u);
  gl::glMemFree(spec);
  asset::assetManCloseData(items);
}
DETIP_NATIVE(sub_823154E0, entityAvatarPinataBifTree_meAddDelayCatalysts);

// entityAvatarPinataBifTreeInstCatalyst_Serialise(stream, catalyst): a waiting catalyst (16 bytes on the guest): its
// list node, its catalyst and its growth stage.
int32_t entityAvatarPinataBifTreeInstCatalyst_Serialise(serialise::serialiseStream_s* stream, entityAvatarPinataBifPlantCatalyst_s* catalyst) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(entityAvatarPinataBifPlantCatalyst_s)));
  RWStructure(stream, &catalyst->node, "node", kNodeListNode, 1u, ds::dsLinkedListNode_Serialise);
  RWInt(stream, &catalyst->catalyst, "catalystMask");
  RWInt(stream, &catalyst->growthStage, "growthStage");
  return 1;
}
DETIP_NATIVE(sub_82315B40, entityAvatarPinataBifTreeInstCatalyst_Serialise);

// The water meter and the colour display's target reason of the plant or tree a bud grows on (native only; the bud
// reads them inline at the tree's offsets, +4008 and +4160, whatever its parent is).
bif::bifWatermeter_s* entityAvatarPinataBudParentGetWatermeter(avatar::avatarInst_s* parent) {
  return &BifTreeOf(parent)->watermeter;
}

int32_t entityAvatarPinataBudParentGetColourTarget(const avatar::avatarInst_s* parent) {
  return static_cast<int32_t>(BifTreeOf(parent)->colourDisp.targetReason);
}

}  // namespace detip::native::entity
