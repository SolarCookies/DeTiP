// entity_avatar_pinata_competitor_class, native: the competitor's class (the avatar of a racer, a watcher or a cheerer
// of the pinata race, with its own pad): its sizes and table, its draw, the callouts on its pad, its pad's release, its
// construction, destruction, messages and tick.

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/anim/anim_event_types.h"
#include "game/anim/anim_types.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_cameratarget/entity_avatar_pinata_competitor_support.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_competitionrace2.h"
#include "game/fx/fx.h"
#include "game/fx/fx_types.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/obj/obj.h"
#include "game/pinataactor/pinataactor_accessory.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/scene/scene_misc.h"
#include "game/scenegraph/scenegraph.h"
#include "game/stats/stats.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_competition.h"
#include "game/support/support_pinata_msg.h"
#include "ml/ml_constants.h"

namespace detip::native::entity {

using namespace competitor;

namespace {

constexpr int32_t kDefIdCompetitor = 63;  // objDefId_e of the class

constexpr int32_t kDrawModeFurred = 1;       // the competitor's role 1 draws with fur on, jumping 16 layers
constexpr int32_t kFurLayerJump = 16;
constexpr uint32_t kFootstepSurface = 664;  // the footstep cues' surface tag
constexpr float kStartDistance = 0.5f;       // 0x820CC70C
constexpr float kCheerScale = std::bit_cast<float>(0x3FB33333u);  // 0x8212D028: 1.4
constexpr float kPestScale = std::bit_cast<float>(0x3F19999Au);   // 0x820CC430: 0.6
constexpr float kStepScale = 5.0f;                                // 0x820E6E90
constexpr double kTwoPi = std::bit_cast<double>(0x401921FB60000000ULL);  // 0x821612B0
constexpr double kRoundBias = std::bit_cast<double>(0x3FDFFFFFF543388FULL);  // 0x821611A0: just under 0.5
constexpr float kAlertLift = 10.0f;                               // 0x8210A9F4: also the float icons' tick rate
constexpr float kAlertSize = 40.0f;                               // 0x820E6E9C
constexpr float kIconLift = 200.0f;                               // 0x8212D02C
constexpr float kIconSize = 25.0f;                                // 0x8212D030
constexpr uint32_t kWhite = 0xFFFFFFFFu;                          // 0x820E8FF8
constexpr uint32_t kRankIcon = 15;
constexpr uint32_t kAidName = 128;
constexpr uint32_t kDirtyScale = 0x100;

constexpr const char* kCursorAlertName = "aid_texture_pinata_ui_alerts_cursor";      // 0x8212CFDC
constexpr const char* kCursorAlertFormat = "aid_texture_pinata_ui_alerts_cursor%i";  // 0x8212D000

// The emitters' flags and scales (0x82BF7B80, 0x82BF7B68), the six of the competitor's.
constexpr uint32_t kEmitterFlags[kCompetitorEmitters] = {1, 1, 1, 23, 23, 23};
constexpr float kEmitterScales[kCompetitorEmitters] = {5.0f, 8.0f, 5.0f, 1.0f, 1.0f, 1.0f};

// The net sync messages the competitor's inbox handler takes.
constexpr uint32_t kNetSyncFirst = 423;
constexpr uint32_t kNetSyncLast = 456;

constexpr uint32_t kMsgAnimEvent = 11;
constexpr uint32_t kMsgAvatarRemoved = 160;
constexpr uint32_t kMsgSceneBeginRace = 163;
constexpr uint32_t kMsgSceneEndRace = 167;
constexpr uint32_t kMsgPadsChanged = 246;  // +4 a mask of the users whose pads went
constexpr uint32_t kMsgReleasePad = 709;
constexpr uint32_t kMsgEffectEnd = 188;
constexpr uint16_t kEventStep = 6;          // the anim event of a step
constexpr int32_t kSceneModeNoRace = 9;     // in a scene of this mode competitors neither tick nor race

// The step anim event's record: animEvent_FootDown, a record of the anim events asset (game/anim/anim_event_types.h);
// its leftRight says which foot (nonzero: the side the competitor reads as the left).
using StepEvent = anim::animEvent_FootDown_Structure_s;

// Message 11's anim event, and the messages that carry an avatar or a mask.
struct AnimEventMsg {
  obj::objMsg_s head;
  float cycle;
  uint32_t unknown_08;
  Ptr<const StepEvent> event;
};

struct AvatarMsg {
  obj::objMsg_s head;
  Ptr<avatar::avatarInst_s> avatar;
};

struct MaskMsg {
  obj::objMsg_s head;
  uint32_t mask;
};

const stats::statsActorAnimal_s* StatsData(const stats::statsManagerUnit_s* unit) {
  return unit != nullptr ? stats::StatsAs<stats::statsActorAnimal_s>(unit->common.get()) : nullptr;
}

// meSetLaneState(0), inlined in the construct: an electric lane state's effect killed, the lane state reset to the
// target lane, and for a racer this box drives with a pad the lane state sent (message 440: the user, the pad number
// and the 52 byte block, packed).
void ResetLaneState(avatarInst_s* inst) {
  entityAvatarPinataCompetitorInst_s* part = CompetitorOf(inst);
  competitorLaneState_s& lane = part->lane;
  const int32_t old = lane.state;
  if ((old == 4 || old == 8) && part->electricity != nullptr) {
    fx::effectMainKillEffect(part->electricity);
    part->electricity = nullptr;
  }
  lane.share = 0.0f;
  lane.timer = 0.0f;
  lane.slow = 0.0f;
  lane.move = 0.0f;
  lane.state = 0;
  lane.stateTimer = 0.0f;
  lane.lane = lane.targetLane;
  const bool hop = lane.hop != 0;
  if (!hop) {
    lane.hopFall = 0.0f;
    lane.hop = 0;
    lane.hopRise = 0.0f;
    lane.hopSpeed = 0.0f;
    lane.hopShare = 0.0f;
  }
  if (part->state != 1) {
    return;
  }
  if (!IsRacing(part)) {
    return;
  }
  uint8_t message[5 + sizeof(competitorLaneState_s)];
  std::memcpy(message + 5, &part->lane, sizeof(competitorLaneState_s));
  std::memcpy(message + 1, &part->padNumber, sizeof(uint32_t));
  message[0] = part->user;
  live::liveSessionSendMessage(1u, 2u, 0xFFFFFFFFu, 1u, 440u, 4u, message, static_cast<uint32_t>(sizeof(message)), 0u);
}

// meSetDriveState(0), inlined in the construct: the slipstream reset (a boost cooldown started when it leaves drafting
// or boosting without a hop). The original then copies the blocks into a message buffer it never sends.
void ResetSlipState(avatarInst_s* inst) {
  entityAvatarPinataCompetitorInst_s* part = CompetitorOf(inst);
  const int32_t slip = part->slip.state;
  if (slip > 0 && slip <= 2 && part->lane.hop == 0) {
    part->slip.cooldown = CourseOf(part)->slipCooldown;
  }
  part->slip.speed = 0.0f;
  part->knock.speedFactor = 1.0f;
  part->slip.charge = 0.0f;
  part->slip.state = 0;
}

// The racer's part of the construct (role 0): standing at the start with no anim state, its foot steps, its move anims,
// its lane and slipstream states reset, drive mode 1 and race state 0.
void ConstructRacer(avatarInst_s* inst) {
  entityAvatarPinataCompetitorInst_s* part = CompetitorOf(inst);
  part->lift = 0.0f;
  part->travel = 0.0f;
  part->bounce = 0.0f;
  part->animState = kCompetitorAnimNone;
  part->moveKind = 3;
  part->lane.hop = 0;
  part->distance = kStartDistance;
  meFootStepGetBestMatch(inst, kFootstepSurface, part->footstepCue);
  model::modelInst_s* feet = inst->_model.draw;
  if (feet != nullptr) {
    *model::glModelGetFadeAmount(feet) = 1.0f;
    *model::glModelGetFadeOn(feet) = 1;
  }
  inst->_anim.applyMoveData = 0;
  entityAvatarPinataCompetitor_meInitMoveAnims(inst);
  ResetLaneState(inst);
  entityAvatarPinataCompetitor_meSetDriveMode(inst, 1u, 1u);
  ResetSlipState(inst);
  entityAvatarPinataCompetitor_meSetState(inst, 0u);
}

// Message 11 for a racer: a step event plays the step callout of the surface under it (0 to 4: 117, 113, 115, 114, 116)
// at the foot (a lane width to the side of its middle, on the left for a left foot), turned as it is, scaled by how
// close it runs to the course's top speed.
void HandleStep(avatarInst_s* inst, const StepEvent* event) {
  entityAvatarPinataCompetitorInst_s* part = CompetitorOf(inst);
  avatar::dbOpCodeRunTime_s* runTime = avatar::avatarGetFxRunTime();
  runTime->flags = 0;
  const float width = RaceOf(part)->mapScale;
  ml::mlVec pos;
  avatar::avatarPosGet(inst, &pos);
  const float foot = event->extra.leftRight != 0 ? pos.x - width : pos.x + width;
  ml::mlRot_s pyr;
  avatar::avatarRotGetPYR(inst, &pyr);
  const scenecontrol::competitionRace2Tuning_s* course = CourseOf(part);
  const float base = course->baseSpeed;
  const float top = course->hopScale * base + base + course->coastScale * base;
  // meGetSpeed's second argument only reaches the spline's segment search, which does not read it.
  const float speed = entityAvatarPinataCompetitor_meGetSpeed(inst, 0u);
  const uint32_t flags = runTime->flags | avatar::kRunTimeHasWp | avatar::kRunTimeHasPYR;
  const float stepScale = CourseOf(part)->stepScale;
  runTime->wp.z = pos.z;
  runTime->flags = flags;
  runTime->wp.y = pos.y;
  runTime->wp.x = foot;
  runTime->pyr = pyr;
  const float capped = std::min(std::max(0.0f, speed), top);
  const float scale = inst->scale.z;
  runTime->flags = flags | avatar::kRunTimeHasScale;
  runTime->scale = (scale * ((capped / top) * stepScale)) * kStepScale;
  int32_t callout;
  switch (part->surface) {
    case 0:
      callout = 117;
      break;
    case 1:
      callout = 113;
      break;
    case 2:
      callout = 115;
      break;
    case 3:
      callout = 114;
      break;
    default:
      callout = 116;
      break;
  }
  entityAvatarPinataCompetitor_meCalloutOnPad(inst, callout, runTime);
}

// Message 163 for a racer: its score tables made, its scale (how well it races) and weight (between easy and hard)
// drawn at random (a pest races at up to 0.6 and full weight), and its place in the race set up.
void HandleBeginRace(avatarInst_s* inst) {
  entityAvatarPinataCompetitorInst_s* part = CompetitorOf(inst);
  entityAvatarPinataCompetitorCreateTables(inst);
  float scale;
  float weight;
  if (support::supportPinataTagIsPest(part->tag) != 0) {
    weight = 1.0f;
    scale = RandomUnit(NextRandomSeed()) * kPestScale;
  } else {
    scale = RandomUnit(NextRandomSeed());
    weight = RandomUnit(NextRandomSeed());
  }
  part->scale = scale;
  part->weight = weight;
  scenecontrol::competitionRace2CompetitorInit(&part->race, inst, part->track);
}

// Message 160 for a racer: the removed avatar leaves the list of what it dropped.
void HandleAvatarRemoved(avatarInst_s* inst, const AvatarMsg* msg) {
  ds::dsList2_s* list = &CompetitorOf(inst)->race.dropped;
  if (list->listSize == 0) {
    return;
  }
  avatarInst_s* avatar = msg->avatar;
  bool found = false;
  for (int32_t i = 0; !found && i < static_cast<int32_t>(list->listSize); ++i) {
    const uint32_t offset = static_cast<uint32_t>(list->blockSize) * static_cast<uint32_t>(i);
    uint8_t* units = list->base;
    if (reinterpret_cast<Ptr<avatarInst_s>*>(units + offset)->get() == avatar) {
      found = true;
      ds::dsList2RemoveBlockQuick(list, units + offset);
    }
  }
}

void Tick(avatarInst_s* inst) {
  entityAvatarPinataCompetitor_meInstTick(inst);
}

int32_t Draw(avatarInst_s* inst, const scene::sceneObjDrawParams_s* params) {
  return entityAvatarPinataCompetitorDraw(inst, params);
}

}  // namespace

// entityAvatarPinataCompetitor_meGetSize(sizeInfo): a competitor's instance and parameter sizes (6200 and 560 bytes on
// the guest).
void entityAvatarPinataCompetitor_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = avatar_support::AvatarPartOffset<entityAvatarPinataCompetitorInst_s>() + static_cast<uint32_t>(sizeof(entityAvatarPinataCompetitorInst_s));
  sizeInfo->parameters = static_cast<uint32_t>(sizeof(entityAvatarPinataCompetitorParams_s));
}
DETIP_NATIVE(sub_823213B0, entityAvatarPinataCompetitor_meGetSize);

// entityAvatarPinataCompetitorClassFuncGet() (IDA: rex_class_entityAvatarPinataCompetitor_ClassFuncInit; it is the
// getter): the competitor's function table, the avatar's with its own slots over it.
obj::objFunc_s* entityAvatarPinataCompetitorClassFuncGet() {
  auto& table = avatar_support::ClassFuncs<entityAvatarPinataCompetitorInst_s, avatar::avatarFunc_s>();
  return avatar_support::ClassFuncGet(table, [&table] {
    avatar::avatarFunc_s* funcs = table.funcs;
    avatar::avatarClassFuncInit(funcs);
    obj::objFunc_s& objFuncs = funcs->objFunctions;
    objFuncs.getSize = entityAvatarPinataCompetitor_meGetSize;
    objFuncs.constructor = avatar_support::ConstructSlot<entityAvatarPinataCompetitor_meInstConstruct>;
    objFuncs.destructor = avatar_support::DestructSlot<entityAvatarPinataCompetitor_meInstDestruct>;
    objFuncs.message = avatar_support::MessageSlot<entityAvatarPinataCompetitor_meInstMessage>;
    funcs->tickX = Tick;
    funcs->draw = Draw;
  });
}
DETIP_NATIVE(sub_823213C8, entityAvatarPinataCompetitorClassFuncGet);

// entityAvatarPinataCompetitorDraw(inst, drawParams): the competitor drawn in its colour variant (and, in role 1, with
// the thread's draw workspace's fur on and its layer jump 16), its accessories first. Returns 1.
int32_t entityAvatarPinataCompetitorDraw(avatarInst_s* inst, const scene::sceneObjDrawParams_s* drawParams) {
  entityAvatarPinataCompetitorInst_s* part = CompetitorOf(inst);
  const int32_t variant = part->variant;
  if (variant > -1) {
    avatar::avatarModelSetColourDisplacementForVariant(inst, variant, 1.0f);
  }
  if (part->role == kDrawModeFurred) {
    scenegraph::scenegraphDrawGetWorkspace()->furLayerJump = kFurLayerJump;
    scenegraph::scenegraphDrawGetWorkspace()->isFurEnabled = 1;
  }
  pinataactor::pinataactorAccessoryDraw(&part->accessories, drawParams, 1u, 0u);
  avatar::meDrawInst(inst, drawParams);
  return 1;
}
DETIP_NATIVE(sub_82322268, entityAvatarPinataCompetitorDraw);

// entityAvatarPinataCompetitor_meCalloutOnPad(inst, id, runTime) (name proposed): callout id run on the competitor with
// the rumble on its pad (-2 for none), in runTime or, without one, the shared run time emptied first.
void entityAvatarPinataCompetitor_meCalloutOnPad(avatarInst_s* inst, int32_t id, avatar::dbOpCodeRunTime_s* runTime) {
  const entityAvatarPinataCompetitorInst_s* part = CompetitorOf(inst);
  if (runTime == nullptr) {
    runTime = avatar::avatarGetFxRunTime();
    runTime->flags = 0;
  }
  uint32_t flags;
  if (part->mode == 1) {
    flags = runTime->flags | avatar::kRunTimeHasPad;
    runTime->pad = static_cast<uint32_t>(part->padIndex);
  } else {
    flags = runTime->flags | avatar::kRunTimeHasPad;
    runTime->pad = kNoPad;
  }
  runTime->flags = flags;
  avatar::avatarCalloutExec(&inst->_callout, id, nullptr, runTime, inst, inst);
}
DETIP_NATIVE(sub_82322308, entityAvatarPinataCompetitor_meCalloutOnPad);

// entityAvatarPinataCompetitor_meReleasePad(inst) (name proposed): the competitor's pad taken out of the lobby's
// multiplayer pads and released.
void entityAvatarPinataCompetitor_meReleasePad(avatarInst_s* inst) {
  entityAvatarPinataCompetitorInst_s* part = CompetitorOf(inst);
  pad::padInfo_s* pad = part->pad;
  if (pad == nullptr) {
    return;
  }
  scene::sceneMultiplayerRemovePad(support::supportPinataCompetitionGetLobbyPads(), pad);
  pad::padInfoRelease(part->pad);
  part->pad = nullptr;
}
DETIP_NATIVE(sub_82322F50, entityAvatarPinataCompetitor_meReleasePad);

// entityAvatarPinataCompetitor_meInstConstruct(inst, params): the competitor from its params: its stats tag, pad index,
// course, ranks, race, user and pad number, role and move speeds, cleared timers, its mode, its six emitters (aids from
// the params, flags and scales from tables), its seed (the race's for its pad number, else the time since start up),
// its stats unit, its net sync inbox handler (messages 423 to 456), its texture variant, accessories and float icons.
// Then by role: a racer is set up with its float icon, rank and cursor alert icon, a watcher chooses its rival, a
// cheerer drops three emitters and cheers; each takes the scale its stats give its role. The original reads the stats
// from guest address 0 on when there are none. Returns 1.
uint32_t entityAvatarPinataCompetitor_meInstConstruct(avatarInst_s* inst, const obj::objParams_s* objParams, [[maybe_unused]] int32_t fromStream) {
  const auto* params = reinterpret_cast<const entityAvatarPinataCompetitorParams_s*>(objParams);
  entityAvatarPinataCompetitorInst_s* part = CompetitorOf(inst);
  float scale = 1.0f;
  stats::statsManagerUnit_s* unit = stats::meLoadStats(params->race.tag);
  const stats::statsActorAnimal_s* stats = StatsData(unit);
  part->tag = params->race.tag;
  part->padIndex = static_cast<int32_t>(params->race.padIndex);
  part->course = params->race.tuning;
  part->rank = stats->competitionRank;
  part->rankAlt = stats->competitionRankAlt;
  part->track = params->race.race;
  part->user = params->race.user;
  part->padNumber = params->race.slot;
  part->role = static_cast<int32_t>(params->race.role);
  part->iconAngle = 0.0f;
  part->speedBonus = 0.0f;
  const auto* speeds = reinterpret_cast<const float*>(params->race.animSpeeds.get());  // its first speed, or null
  part->moveSpeeds = speeds;
  part->drive.padThrottle = 0.0f;
  part->pad = nullptr;
  part->drive.sentThrottle = 0.0f;
  part->variant = -1;
  part->surface = 4;
  part->electricity = nullptr;
  part->drive.throttleTicks = 0;
  entityAvatarPinataCompetitor_meSetMode(inst, params->race.mode);

  for (uint32_t k = 0; k < kCompetitorEmitters; ++k) {
    part->emitterRefs[k] = 0;
    part->emitterFlags[k] = kEmitterFlags[k];
    part->emitterScales[k] = kEmitterScales[k];
    std::memcpy(part->emitterAids[k], params->emitterAids[k], avatar::kAidSize);
  }

  uint32_t seed = support::supportPinataCompetitionGetWorkspace()->shared[support::kCompetitionSharedCompetitorSeeds + part->padNumber];
  if (seed == 0) {
    seed = static_cast<uint32_t>(platform::QueryPerformanceCounter() - platform::StartupPerformanceCounter());
  }
  part->seed = seed;
  part->statsUnit = stats::meLoadStats(part->tag);
  part->inboxHandler = live::liveMsgsInboxRegisterHandler(entityAvatarPinataCompetitorNetSyncMessageHandler, kNetSyncFirst, kNetSyncLast, 0, inst);

  // The second stats unit's use count is lowered through it even when there is none (guest address 8 then).
  stats::statsManagerUnit_s* variants = stats::meLoadStats(part->tag);
  const uint32_t texture = StatsData(variants)->textureVariant;
  StatsClose(variants);
  if (texture != 0) {
    support::supportPinataAnimalSetTextureVariantForTag(texture, inst, part->tag, part->textures);
  }
  const int32_t tag = part->tag;
  part->accessories.actor = inst;
  part->accessories.tag = tag;
  pinatajuice::pinatajuiceFloatIconsConstruct(nullptr, &part->icons);

  switch (part->role) {
    case 0: {
      ConstructRacer(inst);
      scale = stats->racerScale;
      pinatajuice::pinatajuiceFloatIconsSetIcon(&part->icons, kRankIcon, params->iconAid);
      entityAvatarPinataCompetitor_meSetRank(inst, part->rank);
      char name[kAidName];
      uint8_t aid[avatar::kAidSize];
      const uint32_t number = part->padNumber;
      if (number == 0) {
        libcmt::strncpy_s(name, kAidName, kCursorAlertName, kAidName - 1);
      } else {
        asset::assetIdPrintf(name, kCursorAlertFormat, number + 1);
      }
      asset::statsCommonGetStatsAidFromTag(name, aid);
      part->alertIcon = static_cast<db::dbTexture_s*>(asset::assetManOpen_821D1CD0(aid));
      break;
    }
    case 1:
      // meChooseRival reads only the competitor; the original's stats ride along in r4.
      entityAvatarPinataCompetitor_meChooseRival(inst);
      scale = stats->racerScale;
      break;
    case 2:
      for (uint32_t slot = 3; slot < kCompetitorEmitters; ++slot) {
        if (part->emitterRefs[slot] != 0) {
          avatar::avatarEmitterReleaseFromRef(inst, part->emitterRefs[slot]);
          part->emitterRefs[slot] = 0;
        }
      }
      part->state = 7;
      entityAvatarPinataCompetitor_mePlayRandomCheer(inst);
      scale = stats->actorCommon.common.drawnScale * kCheerScale;
      break;
    case 3:
      scale = stats->standScale;
      break;
    default:
      break;
  }

  if (!(inst->scale.x == scale) || !(inst->scale.y == scale) || !(inst->scale.z == scale)) {
    const uint32_t flags = inst->objectInstance._netsync.actualDirtyFlags;
    inst->scale.x = scale;
    inst->scale.y = scale;
    inst->_mtx.isValid = 0;
    inst->scale.z = scale;
    inst->objectInstance._netsync.actualDirtyFlags = flags | kDirtyScale;
  }
  // The first stats unit is closed without a check (guest address 8 without one).
  StatsClose(unit);
  inst->objectInstance._netsync.properties |= 1u;
  inst->objectInstance._netsync.canUpdate = obj::meObjNetSyncCanSyncAtAll(&inst->objectInstance);
  return 1;
}
DETIP_NATIVE(sub_82321460, entityAvatarPinataCompetitor_meInstConstruct);

// entityAvatarPinataCompetitor_meInstDestruct(inst): the competitor's inbox handler unregistered, its lane rows and
// their slot weights freed, its texture variants put back (the model's texture mapping restored) and freed with their
// assets, its accessories removed, its stats unit closed, its pad released, its electricity ended (message 188 to the
// effect) and its other emitters released, its float icons destructed and its alert icon's asset closed.
void entityAvatarPinataCompetitor_meInstDestruct(avatarInst_s* inst) {
  entityAvatarPinataCompetitorInst_s* part = CompetitorOf(inst);
  live::liveMsgsInboxUnregisterHandler(part->inboxHandler);
  part->inboxHandler = 0;
  if (part->rows != nullptr) {
    for (uint32_t row = 0; row < part->rowCount; ++row) {
      float* weights = part->rows.get()[row].weights;
      if (weights != nullptr) {
        gl::glMemFree(weights);
        part->rows.get()[row].weights = nullptr;
      }
    }
    gl::glMemFree(part->rows);
    part->rows = nullptr;
  }

  for (uint32_t k = 0; k < kCompetitorTextures; ++k) {
    entityBodyPinataAnimalDragonTexture_s& entry = part->textures[k];
    gl::glModelTexOverride_s* block = entry.texOverride;
    if (block != nullptr) {
      int32_t* index = gl::glModelTexOverrideGetMappingIndex(block);
      const int32_t mapping = *index;
      gl::glModelTexOverrideClearTexture(block);
      if (mapping == -1) {
        *index = scenegraph::scenegraphInstGetTextureMappingIndex(gl::glModelGetScenegraph(gl::glModelTexOverrideGetModel(block)), gl::glModelTexOverrideGetName(block));
      }
      gl::glModelRestoreMappingTexture(gl::glModelTexOverrideGetModel(block), *index);
      gl::glMemFree(block);
      entry.texOverride = nullptr;
    }
    void* data = entry.data;
    if (data != nullptr) {
      asset::assetManCloseUnitX(asset::meFindUnitByData(data));
      entry.data = nullptr;
    }
  }

  pinataactor::meRemoveAllAccessories(&part->accessories, 0u);
  StatsClose(part->statsUnit);
  part->statsUnit = nullptr;
  entityAvatarPinataCompetitor_meReleasePad(inst);

  for (uint32_t k = 0; k < kCompetitorEmitters; ++k) {
    if (k != 0) {
      ReleaseEmitter(inst, k);
      continue;
    }
    fx::effectBase* effect = part->electricity;
    if (effect == nullptr) {
      continue;
    }
    obj::objMsg_s msg;
    obj::objMsgInit(&msg, kMsgEffectEnd);
    effect->vtable->sendMsg(effect, &msg);
    part->electricity = nullptr;
  }
  pinatajuice::pinatajuiceFloatIconsDestruct(&part->icons);
  db::dbTexture_s* alert = part->alertIcon;
  if (alert != nullptr) {
    asset::assetManCloseUnitX(asset::meFindUnitByData(alert));
    part->alertIcon = nullptr;
  }
}
DETIP_NATIVE(sub_82321A60, entityAvatarPinataCompetitor_meInstDestruct);

// entityAvatarPinataCompetitor_meInstMessage(inst, msg): a racer (role 0) answers the step anim event, an avatar's
// removal (from what it dropped), the race's begin in a scene not of mode 9 (tables, skill, its place in the race) and
// its end (that place freed). Message 246 naming this box's user and message 709 release its pad. Every message then
// goes to the avatar's handler, whose answer is returned.
uint32_t entityAvatarPinataCompetitor_meInstMessage(avatarInst_s* inst, obj::objMsg_s* msg) {
  entityAvatarPinataCompetitorInst_s* part = CompetitorOf(inst);
  switch (msg->id) {
    case kMsgAnimEvent:
      if (part->role == 0) {
        const StepEvent* event = reinterpret_cast<const AnimEventMsg*>(msg)->event;
        if (event->unit.common.eventId == kEventStep) {
          HandleStep(inst, event);
        }
      }
      break;
    case kMsgAvatarRemoved:
      if (part->role == 0) {
        HandleAvatarRemoved(inst, reinterpret_cast<const AvatarMsg*>(msg));
      }
      break;
    case kMsgSceneBeginRace: {
      app::appScene_s* scene = inst->scene;
      if (scene != nullptr && app::appSceneGetMode(scene) != kSceneModeNoRace && part->role == 0) {
        HandleBeginRace(inst);
      }
      break;
    }
    case kMsgSceneEndRace:
      if (part->role == 0) {
        scenecontrol::competitionRace2CompetitorFree(&part->race);
      }
      break;
    case kMsgPadsChanged: {
      // slw: a shift of 32 or more leaves 0.
      const uint32_t shift = ui::uiSystemInstGetUserIndex() & 0x3Fu;
      const uint32_t mask = (shift & 0x20u) != 0 ? 0u : (1u << shift);
      if ((mask & reinterpret_cast<const MaskMsg*>(msg)->mask) != 0) {
        entityAvatarPinataCompetitor_meReleasePad(inst);
      }
      break;
    }
    case kMsgReleasePad:
      entityAvatarPinataCompetitor_meReleasePad(inst);
      break;
    default:
      break;
  }
  return avatar::_avatarMessageHandler(inst, msg);
}
DETIP_NATIVE(sub_82321C70, entityAvatarPinataCompetitor_meInstMessage);

// entityAvatarPinataCompetitor_meInstTick(inst): in a scene not of mode 9, a racer runs its race (its alert icon's spin
// wrapped into one turn), a watcher cheers at its target, and a cheering (or disappointed) one cheers (or sulks) again
// each time its anim's cycle ends. The float icons and accessories tick; a racer still in the race draws its alert
// sprite (when it has one) and its float icons above where the race put it; the avatar ticks.
void entityAvatarPinataCompetitor_meInstTick(avatarInst_s* inst) {
  entityAvatarPinataCompetitorInst_s* part = CompetitorOf(inst);
  ml::mlVec pos = {0.0f, 0.0f, 0.0f};
  app::appScene_s* scene = inst->scene;
  if (scene == nullptr || app::appSceneGetMode(scene) == kSceneModeNoRace) {
    return;
  }
  bool raced = false;
  const int32_t role = part->role;
  if (role == 0) {
    entityAvatarPinataCompetitor_meTickRace(inst, &pos);
    const float turns = (part->iconAngle - inst->_timer.secs) * ml::kInverseTwoPi;
    raced = true;
    const float whole = static_cast<float>(fpu::ConvertToInt64(static_cast<double>(turns) - kRoundBias));
    part->iconAngle = static_cast<float>((static_cast<double>(turns) - static_cast<double>(whole)) * kTwoPi);
  } else if (role == 1) {
    entityAvatarPinataCompetitor_meTickCheerAtTarget(inst);
  } else if (role == 2) {
    const int32_t state = part->state;
    if (state == 7) {
      if (avatar::avatarAnimHasStreamJustPassedCycle(inst, 0u, 1.0f) != 0) {
        entityAvatarPinataCompetitor_mePlayRandomCheer(inst);
      }
    } else if (state == 9) {
      if (avatar::avatarAnimHasStreamJustPassedCycle(inst, 0u, 1.0f) != 0) {
        entityAvatarPinataCompetitor_mePlayRandomDisappointment(inst);
      }
    }
  }

  pinatajuice::pinatajuiceFloatIconsTick(&part->icons, inst->_timer.secs, kAlertLift);
  // The original passes a second argument (0), which the native accessory tick does not take.
  pinataactor::pinataactorAccessoryTick(&part->accessories);
  if (raced) {
    const int32_t state = part->state;
    if (state != 5 && state != 6 && state != 4) {
      db::dbTexture_s* alert = part->alertIcon;
      const float y = pos.y;
      if (alert != nullptr) {
        pos.y = kAlertLift;
        const ml::mlVec2 size = {kAlertSize, kAlertSize};
        draw::draw25dAddSprite(alert, &pos, &size, part->iconAngle, kWhite);
      }
      pos.y = y + kIconLift;
      pinatajuice::pinatajuiceFloatIconsDraw(&part->icons, &pos, kIconSize);
    }
  }
  avatar::_avatarTickInst(inst);
}
DETIP_NATIVE(sub_82322070, entityAvatarPinataCompetitor_meInstTick);

// The competitor's class getter put on the native object factory (native only: the guest's class table has it from
// the start). Runs once before the first competitor is made.
void entityAvatarPinataCompetitorInstall() {
  obj::objDefSetClassFuncGet(kDefIdCompetitor, entityAvatarPinataCompetitorClassFuncGet);
}

}  // namespace detip::native::entity
