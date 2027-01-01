// support_pinata_stage, native: the stage two actors perform on (a romance dance, a fight): a side per actor with its
// standing waypoint, the arc of angles its audience may stand in, the audience and stand distances and the actor's
// size; a path finder over the scene's waypoints to bring the actors together; and an exclusion zone that keeps others
// off the stage while it runs.

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>

#include "core/native.h"
#include "game/astar/astar.h"
#include "game/entity/entity_body/entity_body_pinata.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ml/ml_angle.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/ml/ml_serialise.h"
#include "game/pinataactor/pinataactor_body_space.h"
#include "game/scene/scene_astar.h"
#include "game/scene/scene_region.h"
#include "game/scene/scene_region_types.h"
#include "game/serialise/serialise.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_garden_support.h"
#include "game/support/support_pinata_world.h"
#include "math/math_trig.h"
#include "ml/ml_constants.h"
#include "ml/ml_fpu.h"
#include "ml/ml_vec_b1.h"
#include "ml/ml_vec_b3.h"
#include "ml/ml_vec_ops.h"
#include "ml/ml_yaw.h"

namespace detip::native::support {

using namespace pinata_garden;
namespace fpu = ml::fpu;

namespace {

constexpr int32_t kStageInitialRegionId = 3;
constexpr int32_t kNoSide = -1;

constexpr float kMinAngle = std::bit_cast<float>(0xBFC90FDBu);     // 0x82161230, -pi / 2
constexpr float kMaxAngle = std::bit_cast<float>(0x3FC90FDBu);     // 0x82161234, pi / 2
constexpr float kFiveDegrees = std::bit_cast<float>(0x3DB2B8C2u);  // 0x82161860: the margin kept inside an arc
constexpr float kLeastAudienceGap = 48.0f;                         // 0x82161844
constexpr float kNearLow = std::bit_cast<float>(0xBDCCCCCDu);      // 0x821614C8, -0.1: a centre this close to an actor moves
constexpr float kNearHigh = std::bit_cast<float>(0x3DCCCCCDu);     // 0x8215C720, 0.1
constexpr double kTwoPi = std::bit_cast<double>(0x401921FB60000000ull);      // 0x821612B0, 2 pi as a float widened
constexpr double kUnitScale = 1.0;                                 // 0x82161320
constexpr float kCloseAudience = 32.0f;                            // 0x8210A9EC: the audience distance when both waypoints meet

// The exclusion zone's data while a stand point is searched, and once it is found.
constexpr uint32_t kZoneStage = 42;
constexpr uint32_t kZoneStageDone = 43;

// The pinata body flags that pick an actor's own A* region (from +1040: +1139 region 3, else +1140 region 2 or 1).
constexpr uint32_t kBodyFlagRegionHome = 99;
constexpr uint32_t kBodyFlagRegionHigh = 100;

// The serialise node types of a stage side (li -19448) and of the stage's own path finder.
constexpr uint32_t kSideStructure = 0xFFFFB408u;
constexpr uint32_t kAStarStructure = 13004;

// An actor's pinata body (its actor part's body, guest +0x970).
entity::entityBodyPinataInst_s* StageBody(avatar::avatarInst_s* actor) {
  return PinataBodyOf(BodyOf(actor));
}

// An actor's size: its model's z scale times its z scale.
float ActorSize(const avatar::avatarInst_s* actor) {
  return actor->_model.scale.z * actor->scale.z;
}

// The surface table an actor's path searches use (its path object's search, +908 then +32, its +52).
const astar::aStarSurfaceTable_s* ActorSurfaces(const avatar::avatarInst_s* actor) {
  return &actor->_pathObject.pathObject->aStarInstance->surfaces;
}

// The A* region of an id in the scene of the actor's juice garden (the regions in the scene's region list), null when
// none has it. The original reads a region table through address 0 for an actor without juice; natively that finds
// none.
const scene::sceneRegion_s* FindRegion(const avatar::avatarInst_s* actor, int32_t regionId) {
  const pinatajuice::pinatajuiceInst_s* const juice = JuiceOf(const_cast<avatar::avatarInst_s*>(actor));
  if (juice == nullptr) {
    return nullptr;
  }
  app::appScene_s* const scene = garden::gardenMainGetScene(juice->garden);
  const scene::sceneRegionWorkspace_s& regions = scene->region;
  const auto* const end = reinterpret_cast<const scene::sceneRegion_s*>(static_cast<uint8_t*>(regions.regionList.top));
  for (const auto* entry = reinterpret_cast<const scene::sceneRegion_s*>(static_cast<uint8_t*>(regions.regionList.base)); entry < end; ++entry) {
    if (static_cast<int32_t>(entry->regionId) == regionId) {
      return entry;
    }
  }
  return nullptr;
}

}  // namespace

// supportPinataStageAlloc(actor, other, useActorScale): a stage between the two actors in the first's scene: each side
// facing the half circle from -pi / 2 to pi / 2, sized by its actor's scale, the path cycle at the middle, and a path
// finder over the scene's waypoints (none when its memory cannot be had).
supportPinataStage_s* supportPinataStageAlloc(avatar::avatarInst_s* actor, avatar::avatarInst_s* other, uint32_t useActorScale) {
  app::appScene_s* const scene = actor->scene;
  scene::sceneAStarWorkspace_s* const waypoints = &scene->aStar;
  auto* const stage = static_cast<supportPinataStage_s*>(gl::glMemAlloc(static_cast<uint32_t>(sizeof(supportPinataStage_s))));
  astar::aStarData_s* const waypointData = waypoints->data;
  stage->regionId = kStageInitialRegionId;
  stage->sides[0].actor = actor;
  stage->sides[1].actor = other;
  stage->useActorScale = useActorScale;
  stage->useMultipleRegions = 0;
  stage->randomAngle = 0;
  for (supportPinataStageSide_s& side : stage->sides) {
    side.minAngle = kMinAngle;
    side.maxAngle = kMaxAngle;
    side.size = ActorSize(side.actor);
  }
  stage->exclusionOn = 0;
  stage->isSolid = 0;
  stage->pathCycle = 0.5f;
  astar::aStarNodeInst_s* const nodes = waypoints->nodes;
  const int32_t links = waypointData->numberOfNodes;
  auto* const search = static_cast<astar::aStarInst_s*>(gl::glMemAllocCleared(static_cast<uint32_t>(sizeof(astar::aStarInst_s))));
  if (search != nullptr) {
    astar::aStarInstInitialiseForData(search, nodes, waypointData, links);
  }
  stage->aStar = search;
  stage->scene = scene;
  stage->path = nullptr;
  stage->builtPath = 0;
  stage->sceneAStar = waypoints;
  stage->generatedStandWps = 0;
  return stage;
}
DETIP_NATIVE(sub_8259E910, supportPinataStageAlloc);

// supportPinataStageFree(stage, data): the stage's exclusion zone lifted, its path finder freed, and the stage freed.
void supportPinataStageFree(supportPinataStage_s* stage, uint32_t data) {
  if (stage->exclusionOn != 0) {
    supportPinataStageDoExclusionZone(stage, stage->isSolid, 0, data);
  }
  if (astar::aStarInst_s* const search = stage->aStar; search != nullptr) {
    astar::aStarInstFree(search);
    stage->aStar = nullptr;
  }
  gl::glMemFree(stage);
}
DETIP_NATIVE(sub_8259EA18, supportPinataStageFree);

// supportPinataStageTickBuild(stage): the path between the two actors found, the stage centre taken from it at the
// path cycle (on the ground, y 0) and the standing waypoints generated around it. Whether that all worked.
int32_t supportPinataStageTickBuild(supportPinataStage_s* stage) {
  ds::dsList_s* const path = supportPinataAStarBuildPathToActor(stage->aStar, stage->sides[0].actor, stage->sides[1].actor);
  stage->path = path;
  if (path == nullptr) {
    return 0;
  }
  ml::mlVec centre;
  stage->builtPath = 1;
  astar::aStarPathGetPosAtCycle(path, stage->pathCycle, &centre);
  centre.y = 0.0f;
  return supportPinataStageGenerateStandWps(stage, &centre, stage->useActorScale) != 0 ? 1 : 0;
}
DETIP_NATIVE(sub_8259EA80, supportPinataStageTickBuild);

// supportPinataStageDoExclusionZone(stage, solid, on, data): the exclusion circle round the stage centre (the larger
// side's audience distance as its radius) switched on or off, when that changes. The circle's first unused argument
// gets `on`, as the original leaves it in r5.
void supportPinataStageDoExclusionZone(supportPinataStage_s* stage, uint32_t solid, uint32_t on, uint32_t data) {
  if (static_cast<int32_t>(on) == static_cast<int32_t>(stage->exclusionOn)) {
    return;
  }
  stage->isSolid = solid;
  const float first = stage->sides[0].audienceDistance;
  const float second = stage->sides[1].audienceDistance;
  const float radius = std::max(second, first);
  supportPinataAStarDoExclusionZoneCircle(stage->scene, &stage->centre, on, solid, on, data, radius);
  stage->exclusionOn = on;
}
DETIP_NATIVE(sub_8259EF88, supportPinataStageDoExclusionZone);

// supportPinataStageSide_Serialise(stream, side): a stage side's actor, standing waypoint and distances. Returns 1.
int32_t supportPinataStageSide_Serialise(serialise::serialiseStream_s* stream, supportPinataStageSide_s* side) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(supportPinataStageSide_s)));
  serialise::RWPointer(stream, &side->actor, "actor");
  serialise::RWStructure(stream, &side->standingWp, "standingWp", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  serialise::RWFloat(stream, &side->minAngle, "minAngle");
  serialise::RWFloat(stream, &side->maxAngle, "maxAngle");
  serialise::RWFloat(stream, &side->audienceDistance, "audienceDistance");
  serialise::RWFloat(stream, &side->standDistance, "standDistance");
  serialise::RWFloat(stream, &side->size, "size");
  return 1;
}
DETIP_NATIVE(sub_8259F448, supportPinataStageSide_Serialise);

// supportPinataStageGenerateGetTicket(stage, range, out, actor, avatar): whether the avatar can get a free audience
// spot (supportPinataStage_meTestGetUnoccupied, written to out) on the stage the actor performs on: the spot's distance
// is the larger audience distance plus the avatar's scaled reach, its yaw the one from the centre to the actor's
// standing point. The original reads 36 bytes before the stage when the actor is on neither side; natively that side's
// standing point is the centre, which gives no yaw.
int32_t supportPinataStageGenerateGetTicket(supportPinataStage_s* stage, float range, ml::mlVec* out, avatar::avatarInst_s* actor, avatar::avatarInst_s* avatar) {
  if (stage->generatedStandWps == 0) {
    return 0;
  }
  const astar::aStarSurfaceTable_s* const bounds = ActorSurfaces(avatar);
  ml::mlVec pos;
  avatar::avatarPosGet(avatar, &pos);
  int32_t side = kNoSide;
  for (int32_t i = 0; i < static_cast<int32_t>(kStageSides); ++i) {
    if (stage->sides[i].actor.get() == actor) {
      side = i;
      break;
    }
  }
  const float first = stage->sides[0].audienceDistance;
  const float second = stage->sides[1].audienceDistance;
  actor::actorBodyInst_s* const body = BodyOf(avatar);
  const float audience = std::max(second, first);
  const float distance = audience + body->actor->scale.z * body->radius;
  const ml::mlVec* const standing = side != kNoSide ? &stage->sides[side].standingWp : &stage->centre;
  float yaw = 0.0f;
  float angle = 0.0f;
  if (ml::mlVecGetYawTo(&stage->centre, standing, &yaw)) {
    angle = yaw;
  }
  return supportPinataStage_meTestGetUnoccupied(stage, angle, distance, out, range, side, &pos, bounds) != 0 ? 1 : 0;
}
DETIP_NATIVE(sub_8259EE80, supportPinataStageGenerateGetTicket);

// supportPinataStage_meGetAudiencePos(out, stage, yaw, unused, distance, arc, least, share, offset): out set to a spot
// for an audience member: from the stage centre at the yaw plus the offset plus half the share of the arc, the distance
// away. When that spot is further than least from both actors and both standing waypoints, it is pulled in to least.
void supportPinataStage_meGetAudiencePos(ml::mlVec* out, const supportPinataStage_s* stage, float yaw, float unused, float distance, float arc, float least, float share, float offset) {
  static_cast<void>(unused);
  const float half = arc * share * 0.5f;
  *out = stage->centre;
  ml::mlVecMeAddYawDist(out, (half + offset) + yaw, distance);
  float toActors[kStageSides];
  float toWaypoints[kStageSides];
  for (uint32_t i = 0; i < kStageSides; ++i) {
    const supportPinataStageSide_s& side = stage->sides[i];
    ml::mlVec pos;
    avatar::avatarPosGet(side.actor, &pos);
    const ml::mlVec& standing = side.standingWp;
    const float wpSquared = DistanceSq(*out, standing);
    const float actorSquared = DistanceSq(*out, pos);
    toWaypoints[i] = std::sqrt(wpSquared);
    toActors[i] = std::sqrt(actorSquared);
  }
  if (!(toActors[0] > least) || !(toWaypoints[0] > least) || !(toActors[1] > least) || !(toWaypoints[1] > least)) {
    return;
  }
  *out = stage->centre;
  ml::mlVecMeAddYawDist(out, (half + offset) + yaw, least);
}
DETIP_NATIVE(sub_8259E538, supportPinataStage_meGetAudiencePos);

// supportPinataStage_meTestGetUnoccupied(stage, yaw, distance, out, range, side, pos, bounds): out set to a free
// audience spot at the near or far edge of the side's free arc, whichever is nearer pos. The spot takes up the share of
// the arc asin(2 range / distance) gives; with no room left in the arc (less the share and a five degree margin on each
// side) there is none. The two candidate spots are pulled in to at least 1.5 range plus 48 (more when either actor is
// big), and the arc is narrowed past the spot chosen even when that spot turns out blocked. Returns 1 when the chosen
// spot is clear on the A* map.
uint32_t supportPinataStage_meTestGetUnoccupied(supportPinataStage_s* stage, float yaw, float distance, ml::mlVec* out, float range, int32_t sideIndex, const ml::mlVec* pos, const astar::aStarSurfaceTable_s* bounds) {
  const float twiceRange = range * 2.0f;
  const float ratio = twiceRange / distance;
  float share;
  if (!(ratio < 1.0f)) {
    share = kMaxAngle;
  } else if (!(ratio > -1.0f)) {
    share = kMinAngle;
  } else {
    share = math::mlTrigASin(ratio);
  }
  supportPinataStageSide_s& side = stage->sides[sideIndex];
  const float halfShare = share * 0.5f;
  const float minAngle = side.minAngle;
  if (!((side.maxAngle - (halfShare + kFiveDegrees)) > ((halfShare + kFiveDegrees) + minAngle))) {
    return 0;
  }
  avatar::avatarInst_s* const actor = side.actor;
  avatar::avatarInst_s* const otherActor = stage->sides[1 - sideIndex].actor;
  const float scaledRange = range * 1.5f;
  actor::actorBodyInst_s* const body = BodyOf(actor);
  actor::actorBodyInst_s* const otherBody = BodyOf(otherActor);
  const float minLeast = scaledRange + kLeastAudienceGap;
  const float size = body->actor->scale.z * body->radius;
  const float otherSize = otherBody->actor->scale.z * otherBody->radius;
  const float bigger = std::max(otherSize, size);
  float least = twiceRange + bigger * 2.5f;
  if (least < minLeast) {
    least = scaledRange + kLeastAudienceGap;
  }
  ml::mlVec nearSpot;
  ml::mlVec farSpot;
  supportPinataStage_meGetAudiencePos(&nearSpot, stage, yaw, range, distance, 1.0f, least, share, minAngle);
  supportPinataStage_meGetAudiencePos(&farSpot, stage, yaw, range, distance, -1.0f, least, share, side.maxAngle);
  const int32_t nearClear = scene::sceneAStarIsPositionClear(stage->sceneAStar, &nearSpot, bounds);
  const int32_t farClear = scene::sceneAStarIsPositionClear(stage->sceneAStar, &farSpot, bounds);
  const float nearSquared = DistanceSq(nearSpot, *pos);
  const float farSquared = DistanceSq(farSpot, *pos);
  if (!(nearSquared > farSquared)) {
    side.minAngle = (side.minAngle + share) + kFiveDegrees;
    if (nearClear == 0) {
      return 0;
    }
    *out = nearSpot;
  } else {
    side.maxAngle = (side.maxAngle - share) - kFiveDegrees;
    if (farClear == 0) {
      return 0;
    }
    *out = farSpot;
  }
  return 1;
}
DETIP_NATIVE(sub_8259E698, supportPinataStage_meTestGetUnoccupied);

// supportPinataStageGenerateStandWps(stage, centre, useActorScale): the two standing waypoints set up about centre. They
// face each other across it (the centre moved to the actors' midpoint first when it is within 0.1 of either actor), or
// a random way when the stage asks for that; each lies its stand distance away (times the actor's size when asked).
// Each is then moved to a clear waypoint near it for its actor, the first one zoned off while the second is found.
// Returns, and keeps as the stage's generatedStandWps, whether both were found.
uint32_t supportPinataStageGenerateStandWps(supportPinataStage_s* stage, const ml::mlVec* centre, uint32_t useActorScale) {
  ml::mlVec* const stageCentre = &stage->centre;
  app::appScene_s* const scene = stage->scene;
  avatar::avatarInst_s* const actor = stage->sides[0].actor;
  avatar::avatarInst_s* const otherActor = stage->sides[1].actor;
  *stageCentre = *centre;
  scene::sceneAStarWorkspace_s* const sceneAStar = &scene->aStar;
  float yaw;
  if (stage->randomAngle != 0) {
    const float unit = ml::mlRndInstStepOneToTwo(ml::mlRndGetGlobalPtr());
    yaw = (unit - 1.0f) * ml::kTwoPi - ml::kPi;
  } else {
    ml::mlVec pos;
    ml::mlVec otherPos;
    avatar::avatarPosGet(actor, &pos);
    avatar::avatarPosGet(otherActor, &otherPos);
    const auto within = [&](float x, float z) {
      const float dx = stageCentre->x - x;
      if (dx < kNearLow || dx > kNearHigh) {
        return false;
      }
      const float dz = stageCentre->z - z;
      return !(dz < kNearLow) && !(dz > kNearHigh);
    };
    if (within(pos.x, pos.z) || within(otherPos.x, otherPos.z)) {
      // The centre moved to the actors' midpoint.
      const ml::mlVec sum = otherPos + pos;
      *stageCentre = sum * 0.5f;
    }
    float yawToActor = 0.0f;
    float yawFromOther = 0.0f;
    if (!ml::mlVecGetYawTo(stageCentre, &pos, &yawToActor)) {
      return 0;
    }
    if (!ml::mlVecGetYawTo(&otherPos, stageCentre, &yawFromOther)) {
      return 0;
    }
    // Halfway between the two yaws, the gap wrapped to a turn first (fctid of the turns themselves here).
    const float turns = (yawFromOther - yawToActor) * ml::kInverseTwoPi;
    const float whole = static_cast<float>(fpu::ConvertToInt64(static_cast<double>(turns)));
    const float gap = static_cast<float>((static_cast<double>(turns) - static_cast<double>(whole)) * kTwoPi);
    yaw = ml::angle::Mod2PI(gap * 0.5f + yawToActor);
  }
  float standDistance = stage->sides[0].standDistance;
  if (useActorScale != 0) {
    standDistance *= ActorSize(actor);
  }
  ml::mlVec* const standing = &stage->sides[0].standingWp;
  *standing = *stageCentre;
  ml::mlVecMeAddYawDist(standing, yaw, standDistance);
  float otherStandDistance = stage->sides[1].standDistance;
  if (useActorScale != 0) {
    otherStandDistance *= ActorSize(otherActor);
  }
  ml::mlVec* const otherStanding = &stage->sides[1].standingWp;
  *otherStanding = *stageCentre;
  ml::mlVecMeAddYawDist(otherStanding, yaw + ml::kPi, otherStandDistance);
  uint32_t found = supportPinataStage_meFindClearWpNearWpForActor(actor, standing, standing, stage->sides[0].standDistance, sceneAStar, stage->useMultipleRegions, stage->regionId);
  if (found != 0) {
    const float space = entity::entityBodyPinataGetStandSpaceForFreespace(StageBody(otherActor));
    supportPinataAStarDoExclusionZoneCircle(actor->scene, standing, 0, 1, 1, kZoneStage, space);
    found = supportPinataStage_meFindClearWpNearWpForActor(otherActor, otherStanding, otherStanding, stage->sides[1].standDistance, sceneAStar, stage->useMultipleRegions, stage->regionId);
    supportPinataAStarDoExclusionZoneCircle(actor->scene, standing, 0, 1, 0, kZoneStageDone, space);
  }
  stage->generatedStandWps = found;
  return found;
}
DETIP_NATIVE(sub_8259EB08, supportPinataStageGenerateStandWps);

// supportPinataStageReadjustStage(stage): the stage centre and audience distances set again from the standing
// waypoints. When both waypoints are the same point it is the centre and the audience stands 32 away. Otherwise the
// centre is their midpoint, each waypoint is taken at its audience distance from the centre (never further than the
// waypoint itself; retail always takes the waypoint as it is, its scale coming out 1.0 either way), and both audience
// distances become the distance from the new centre (the midpoint of those) to the first.
void supportPinataStageReadjustStage(supportPinataStage_s* stage) {
  const ml::mlVec* const standing = &stage->sides[0].standingWp;
  const ml::mlVec* const otherStanding = &stage->sides[1].standingWp;
  ml::mlVec* const centre = &stage->centre;
  if (standing->x == otherStanding->x && standing->y == otherStanding->y && standing->z == otherStanding->z) {
    *centre = *standing;
    stage->sides[0].audienceDistance = kCloseAudience;
    stage->sides[1].audienceDistance = kCloseAudience;
    return;
  }
  ml::mlVecMidpoint(centre, standing, otherStanding);
  ml::mlVec points[kStageSides];
  for (uint32_t i = 0; i < kStageSides; ++i) {
    const supportPinataStageSide_s& side = stage->sides[i];
    const ml::mlVec& wp = side.standingWp;
    // Summed x, z then y here.
    const float length = Distance(*centre, wp);
    const float ratio = side.audienceDistance / length;
    const ml::mlVec offset = wp - *centre;
    // Retail quirk: the select tests the 0 or 1 of ratio < 1, never negative, so the scale is always 1.0.
    const double closer = ratio < 1.0f ? 1.0 : 0.0;
    const float scale = static_cast<float>(closer >= 0.0 ? kUnitScale : static_cast<double>(ratio));
    points[i] = *centre + offset * scale;
  }
  ml::mlVecMidpoint(centre, &points[0], &points[1]);
  const float audience = Distance(*centre, points[0]);
  stage->sides[0].audienceDistance = audience;
  stage->sides[1].audienceDistance = audience;
}
DETIP_NATIVE(sub_8259EFF8, supportPinataStageReadjustStage);

// supportPinataStage_meFindClearWpNearWpForActor(actor, out, wp, distance, sceneAStar, multipleRegions, region): out set
// to a clear spot for the actor near wp. When wp is inside the A* region (the region from the actor's body when
// multipleRegions is set) and safe for the actor it is taken as it is; otherwise the scene's A* map is searched for a
// free cylinder the actor's size (its reach plus distance around wp, within the region). Returns whether a spot was
// found. A region id no region has reads the region test through address 0 in the original; natively wp is then not
// in it.
uint32_t supportPinataStage_meFindClearWpNearWpForActor(avatar::avatarInst_s* actor, ml::mlVec* out, const ml::mlVec* wp, float distance, scene::sceneAStarWorkspace_s* sceneAStar, uint32_t multipleRegions, int32_t region) {
  entity::entityBodyPinataInst_s* const body = StageBody(actor);
  const actor::actorBodyInst_s* const actorBody = &body->pinataBody.actorBody;
  const astar::aStarSurfaceTable_s* const bounds = ActorSurfaces(actor);
  const float reach = pinataactor::BodySize(actorBody);
  const float height = pinataactor::StandSpace(actorBody);
  int32_t regionId = region;
  if (multipleRegions != 0) {
    if (body->pinataBody.flags[kBodyFlagRegionHome] != 0) {
      regionId = 3;
    } else {
      regionId = (body->pinataBody.flags[kBodyFlagRegionHigh] != 0 ? 1 : 0) + 1;
    }
  }
  const scene::sceneRegion_s* const found = FindRegion(actor, regionId);
  float inside = 0.0f;
  if (found != nullptr && scene::meInRegion(found, wp, &inside) != 0 && supportPinataAStarIsWpSafeForActorX(actor, wp, 0) != 0) {
    *out = *wp;
    return 1;
  }
  return scene::sceneAStarGetUnoccupiedCylinderWithinRadiusSource(sceneAStar, nullptr, wp, 0.0f, reach + distance, reach, found, nullptr, out, 0, 0, height, bounds, 1, 0) != 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_8259F240, supportPinataStage_meFindClearWpNearWpForActor);

// supportPinataStage_Serialise(stream, stage): the stage's two sides (as a loop), centre, flags, scene pointers, its own
// A* path finder (allocated when read) and its region and path state. Returns 1.
int32_t supportPinataStage_Serialise(serialise::serialiseStream_s* stream, supportPinataStage_s* stage) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(supportPinataStage_s)));
  serialise::serialiseStreamSetIsSerialisingLoop(stream, 1);
  for (supportPinataStageSide_s& side : stage->sides) {
    serialise::RWStructure(stream, &side, "side", kSideStructure, 1, supportPinataStageSide_Serialise);
  }
  serialise::serialiseStreamSetIsSerialisingLoop(stream, 0);
  serialise::RWStructure(stream, &stage->centre, "centreWp", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  serialise::RWBool(stream, &stage->randomAngle, "randomAngle");
  serialise::RWBool(stream, &stage->exclusionOn, "excluded");
  serialise::RWBool(stream, &stage->isSolid, "isSolid");
  serialise::RWFloat(stream, &stage->pathCycle, "cycle");
  serialise::RWBool(stream, &stage->generatedStandWps, "generatedStandWps");
  serialise::RWPointer(stream, &stage->scene, "scene");
  serialise::RWPointer(stream, &stage->sceneAStar, "sceneAStar");
  const uint32_t type = stream->streamType;
  if (type == serialise::kStreamRead || type == serialise::kStreamReadStub) {
    serialise::serialiseTreeNode_s* const node = serialise::serialiseStreamReadFindStructureNodeX(stream, kAStarStructure, "astar", 1);
    if (node != nullptr) {
      auto* const search = static_cast<astar::aStarInst_s*>(gl::glMemAllocCleared(static_cast<uint32_t>(sizeof(astar::aStarInst_s))));
      serialise::serialiseStreamReadBeginStructureX2(stream, node, search, "astar", kAStarStructure);
      stage->aStar = search;
      astar::aStarInst_Serialise(stream, search);
      serialise::serialiseStreamRW_EndStructureX2(stream);
    }
  } else if (astar::aStarInst_s* const search = stage->aStar; search != nullptr) {
    serialise::serialiseStreamWriteBeginStructureX(stream, search, "astar", kAStarStructure, 1);
    astar::aStarInst_Serialise(stream, search);
    serialise::serialiseStreamRW_EndStructureX2(stream);
  }
  serialise::RWBool(stream, &stage->useActorScale, "useActorScale");
  serialise::RWBool(stream, &stage->useMultipleRegions, "useMultipleRegions");
  serialise::RWIntLeaveSuccess(stream, &stage->regionId, "regionId");
  serialise::RWBool(stream, &stage->builtPath, "builtPath");
  return 1;
}
DETIP_NATIVE(sub_8259F6A0, supportPinataStage_Serialise);

// The stage's fields its users read and write inline (native only): a side's actor (slot 0 or 1, +0 and +36), the
// stage's size for its owners' allocations and saves, and its path built again between the two actors when it was
// built (the mate controller's restore, inlined in entitySceneControlPinataMate's message handler, 823E90F0).
avatar::avatarInst_s* supportPinataStageGetActor(const supportPinataStage_s* stage, uint32_t slot) {
  return stage->sides[slot].actor;
}

void supportPinataStageSetActor(supportPinataStage_s* stage, uint32_t slot, avatar::avatarInst_s* avatar) {
  stage->sides[slot].actor = avatar;
}

uint32_t supportPinataStageGetSize() {
  return static_cast<uint32_t>(sizeof(supportPinataStage_s));
}

void supportPinataStageRebuildPath(supportPinataStage_s* stage) {
  if (stage->builtPath == 0) {
    return;
  }
  stage->path = supportPinataAStarBuildPathToActor(stage->aStar, stage->sides[0].actor, stage->sides[1].actor);
}

}  // namespace detip::native::support
