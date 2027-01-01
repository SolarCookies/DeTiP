// entity mind pinata animal imap, native (stage 1 game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/
// entity_mind_pinata_animal_imap.cpp): the animal mind's influence map: its creation and the food and friend or foe
// influences it weighs.

#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_imap.h"

#include <algorithm>
#include <bit>

#include "core/native.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_imap/entity_mind_pinata_animal_imap_cellformat.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_support.h"
#include "game/imap/imap.h"
#include "game/obj/obj.h"
#include "game/requirements/requirements.h"
#include "game/scene/scene_region.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::entity {

namespace {

// The avatar kind the influence map leaves out (its pinata tag class, unnamed in the beta): no map.
constexpr uint32_t kKindNoMap = 2;

// The reaction supportPinataObjHasReactionTo looks for in food.
constexpr uint32_t kReactionFood = 768;

// The requirement sets: an actor's own when its unit is of tag 32 or 29, and the eat set's index.
constexpr int32_t kOwnRequirementsTagA = 32;
constexpr int32_t kOwnRequirementsTagB = 29;
constexpr uint32_t kRequirementsEat = 2;  // reqAnimalSet_eat (the unit's +8)

// The first region of kind 3 is the garden's centre.
constexpr uint32_t kRegionKindGarden = 3;

// The map's cells are 16 times the mind's cell scale across.
constexpr float kCellsPerScale = 16.0f;

constexpr float kVisibleMinimum = std::bit_cast<float>(0x3C23D70Au);  // 0.01 (0x820E62A4)
constexpr double kRoundUp = std::bit_cast<double>(0x3FDFFFFFF543388Full);  // 0.49999999 (0x821611A0)

// meCreateIMap(mind, cellSideLength, propagationCutoff, falloffFood, falloffFriendFoe): the animal's influence map,
// when its garden is active (its size above 0, gardenMainGetIsActive inlined): square, centred on the garden
// (supportPinataIMapGenerateGardenCentricParams, inlined), as many cells across as the garden's largest size over the
// cell side rounds to, in the animal cell format, refreshed by an A* flood fill policy that sees what the animal sees.
// Its handle goes to the mind; 1 when made.
uint32_t meCreateIMap(entityMindPinataAnimalInst_s* mind, float cellSideLength, float propagationCutoff, float falloffFood, float falloffFriendFoe) {
  avatar::avatarInst_s* const actor = AnimalActor(mind);
  app::appScene_s* const scene = actor->scene;
  const float active = static_cast<float>(garden::gardenMainGetSize(ActorJuice(actor)->garden));
  if (!(active > 0.0f)) {
    return 0;
  }
  ml::mlVec centre;
  scene::sceneRegionGetFirstOfKind3Position(&garden::gardenMainGetScene(garden::gardenMainGetGarden())->region, kRegionKindGarden, &centre);
  const float size = static_cast<float>(garden::gardenMainGetMaxSize(garden::gardenMainGetGarden()));
  const double cells = static_cast<double>(size / cellSideLength) + kRoundUp;
  const float rounded = static_cast<float>(ml::fpu::ConvertToInt64(cells));
  const uint32_t across = static_cast<uint32_t>(ml::fpu::ConvertToInt64TowardZero(rounded)) & 0xFFFFu;
  entityMindPinataAnimalIMapCellFormatParams_s cellParams;
  entityMindPinataAnimalIMapCellFormatParamsInit(&cellParams);
  cellParams.cellFormat.sideLength = cellSideLength;
  cellParams.falloffConstantFood = falloffFood;
  cellParams.falloffConstantFriendFoe = falloffFriendFoe;
  cellParams.cellFormat.useFloodFillDepths = 1;
  imap::imapUpdatePolicyScratchAStarParams_s policyParams;
  imap::imapUpdatePolicyScratchAStarParamsInit(&policyParams);
  policyParams.__policyParameters.propagationCutoffValue = propagationCutoff;
  policyParams.__policyParameters.subject = actor;
  policyParams.propagationInitFn = imap::imapPropagateAStarFloodFillNoInhibitInit;
  policyParams.propagationFn = imap::imapPropagateAStarFloodFillNoInhibit;
  policyParams.propagationReleaseFn = imap::imapPropagateAStarFloodFillNoInhibitRelease;
  policyParams.__policyParameters.visibilityFn = entityMindPinataAnimalIMapCellFormatIsInVisibleRange;
  imap::imapUpdatePolicyInst_s* const policy = reinterpret_cast<imap::imapUpdatePolicyInst_s*>(obj::objFactoryNewInstX(&policyParams.__policyParameters.__objParameters));
  mind->_imap.mapHandle = static_cast<uint32_t>(imap::imapSystemCreateIMap(scene, &cellParams.cellFormat, policy, &centre, across, across));
  return 1;
}
DETIP_NATIVE(sub_82395620, meCreateIMap);

}  // namespace

// entityMindPinataAnimalIMapOnSceneInsert(mind): the animal's influence map made on its scene insert (unless the actor
// is of kind 2 or a decoy) from the mind's map settings, its cells 16 times the cell scale, and the A* overlay set up
// (entityMindPinataAnimalIMapAStarOverlayConstruct, inlined). No map leaves the handle -1.
void entityMindPinataAnimalIMapOnSceneInsert(entityMindPinataAnimalInst_s* mind) {
  avatar::avatarInst_s* const actor = AnimalActor(mind);
  mind->_imap.mapHandle = 0xFFFFFFFFu;
  if (actor->_pinata.tagClass == kKindNoMap || support::supportPinataObjIsDecoy(actor) != 0) {
    return;
  }
  const float scale = mind->_imap.aStarNodesPerCellSide;
  const float falloffFriendFoe = mind->_imap.falloffFriendFoe;
  const float falloffFood = mind->_imap.falloffFood;
  const float propagationCutoff = mind->_imap.propagationCutoffValue;
  if (meCreateIMap(mind, scale * kCellsPerScale, propagationCutoff, falloffFood, falloffFriendFoe) == 0) {
    mind->_imap.mapHandle = 0xFFFFFFFFu;
  }
  entityMindPinataAnimalIMapAStarOverlay_s& overlay = mind->_imap.aStarOverlay;
  overlay.mindAnimal = mind;
  overlay.overlayMap = nullptr;
  overlay.extraCostNodeList = nullptr;
  overlay.influenceWeightArray = nullptr;
  overlay.extraCostScale = 0.0f;
  overlay.influenceWeightArrayLength = 0;
  overlay.threshold = 0.0f;
  overlay.analysisFlags = 0;
}
DETIP_NATIVE(sub_823952E0, entityMindPinataAnimalIMapOnSceneInsert);

// entityMindPinataAnimalIMapCellFormatIsInVisibleRange(avatar, position, adjustment): whether position is in the
// animal's sight: its distance squared across the ground (the height is the animal's own) inside the eyesight range
// squared plus adjustment, which counts as at least 0.01.
int32_t entityMindPinataAnimalIMapCellFormatIsInVisibleRange(avatar::avatarInst_s* avatar, const ml::mlVec* position, float adjustment) {
  const entityMindPinataAnimalInst_s* const mind = EntityAnimalMindOf(ActorPart(avatar)->mind.get());
  ml::mlVec own;
  avatar::avatarPosGet(avatar, &own);
  const float range = mind->_eyesight.rangeSqr + adjustment;
  const float larger = std::max(range, kVisibleMinimum);  // mlFloatLarger
  return larger - DistanceSqXZ(own, *position) > 0.0f ? 1 : 0;
}
DETIP_NATIVE(sub_82395390, entityMindPinataAnimalIMapCellFormatIsInVisibleRange);

// entityMindPinataAnimalIMapEvaluateInfluence_Food(avatar, candidate, value): whether the candidate is food the animal
// reacts to (reaction 768), with the animal's food influence in value (when asked for). An animal without stats gives
// 0, what the original reads from low guest memory.
int32_t entityMindPinataAnimalIMapEvaluateInfluence_Food(avatar::avatarInst_s* avatar, avatar::avatarInst_s* candidate, float* value) {
  if (value != nullptr) {
    *value = 0.0f;
  }
  if (candidate == avatar) {
    return 0;
  }
  if (support::supportPinataObjHasReactionTo(avatar, candidate, kReactionFood) == 0) {
    return 0;
  }
  if (value != nullptr) {
    *value = StatOrZero(ActorStats(avatar), stats::statsActorAnimalGetImapInfluenceFood);
  }
  return 1;
}
DETIP_NATIVE(sub_82395428, entityMindPinataAnimalIMapEvaluateInfluence_Food);

// entityMindPinataAnimalIMapEvaluateInfluence_FriendFoe(avatar, candidate, value): whether the candidate (another
// animal, its +0x90 set: the word game/avatar names isMature, which stage 1 reads as on the A* data) is a
// friend, one of the animal's own kind, or a foe, an animal whose eat requirements the animal meets; value (when asked
// for) gets the animal's friend or foe influence. An animal without stats gives 0.
int32_t entityMindPinataAnimalIMapEvaluateInfluence_FriendFoe(avatar::avatarInst_s* avatar, avatar::avatarInst_s* candidate, float* value) {
  if (value != nullptr) {
    *value = 0.0f;
  }
  if (candidate == avatar || candidate->_pinata.isMature == 0) {
    return 0;
  }
  if (avatar->_pinata.tag == candidate->_pinata.tag) {
    if (value != nullptr) {
      *value = StatOrZero(ActorStats(avatar), stats::statsActorAnimalGetImapInfluenceFriend);
    }
    return 1;
  }
  if (candidate->_pinata.tagClass != 0) {
    return 0;
  }
  // pinataactorGetRequirements(candidate, eat), inlined: the actor's own requirement sets when its juice's avatar says
  // so (its +0x90) or they are of tag 32 or 29, else the default sets. A missing avatar reads as zero.
  const pinatajuice::pinatajuiceInst_s* const juice = ActorJuice(candidate);
  const avatar::avatarInst_s* const holder = juice->avatar;
  const requirements::requirementsManagerUnit_s* const own = juice->requirementsUnit;
  const requirements::reqAnimal_Structure_s* requirement = nullptr;
  if ((holder != nullptr && holder->_pinata.isMature != 0) || (own != nullptr && (own->tag == kOwnRequirementsTagA || own->tag == kOwnRequirementsTagB))) {
    if (own != nullptr) {
      requirement = own->requirements[kRequirementsEat];
    }
  } else {
    requirement = requirements::requirementsGetWorkspace()->defaultRequirement;
  }
  if (requirement == nullptr) {
    return 0;
  }
  if (requirements::requirementsMet(juice->garden, requirement, avatar, 0, candidate, nullptr) == 0) {
    return 0;
  }
  if (value != nullptr) {
    *value = StatOrZero(ActorStats(avatar), stats::statsActorAnimalGetImapInfluenceFoe);
  }
  return 1;
}
DETIP_NATIVE(sub_823954C0, entityMindPinataAnimalIMapEvaluateInfluence_FriendFoe);

}  // namespace detip::native::entity
