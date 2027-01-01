// entity_avatar_pinata_competitor_netsync, native: the race messages a competitor takes from the other boxes: its lane
// state, its slipstream and knock, its drive state, its throttle, its distance, its taking a place and its drops.

#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_cameratarget/entity_avatar_pinata_competitor_support.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_competitionrace2.h"
#include "game/fx/fx.h"
#include "game/fx/fx_types.h"

namespace detip::native::entity {

using namespace competitor;

namespace {

// The competitor's net sync messages (their id from the live messages' net pack).
constexpr uint32_t kNetLaneState = 440;
constexpr uint32_t kNetDriveState = 441;
constexpr uint32_t kNetDriveMode = 442;
constexpr uint32_t kNetThrottle = 443;
constexpr uint32_t kNetDistance = 444;
constexpr uint32_t kNetTakePlace = 445;
constexpr uint32_t kNetDrop = 446;

// The unpacked messages as the original's frame holds them (packed: a byte, then words at odd places): the small one
// (the throttle, the distance, a place), the medium one (the slipstream and knock, a drop) and the large one (the lane
// state, the drive state).
constexpr uint32_t kSmallSize = 24;
constexpr uint32_t kMediumSize = 80;
constexpr uint32_t kLargeSize = 112;
constexpr uint32_t kBlockAt = 5;  // a racer message's block, after its user byte and its pad number

// The slipstream state as a message carries it (28 bytes): the racer drafted is the other box's address, a word.
struct SlipStateWire {
  float charge;
  float speed;
  int32_t state;
  uint32_t target;
  uint8_t unknown_10[4];
  float delay;
  float cooldown;
};

static_assert(sizeof(SlipStateWire) == 28);

uint32_t WordAt(const uint8_t* buffer, uint32_t at) {
  uint32_t value;
  std::memcpy(&value, buffer + at, sizeof(value));
  return value;
}

// The slipstream state taken from a message. The drafted racer arrives as another box's address, which names no native
// avatar: the racer this box has is kept.
void SlipFromWire(competitorSlipState_s* slip, const SlipStateWire& wire) {
  slip->charge = wire.charge;
  slip->speed = wire.speed;
  slip->state = wire.state;
  std::memcpy(slip->unknown_B18, wire.unknown_10, sizeof(wire.unknown_10));
  slip->delay = wire.delay;
  slip->cooldown = wire.cooldown;
}

SlipStateWire SlipToWire(const competitorSlipState_s& slip) {
  SlipStateWire wire{};
  wire.charge = slip.charge;
  wire.speed = slip.speed;
  wire.state = slip.state;
  wire.target = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(slip.target.get()));
  std::memcpy(wire.unknown_10, slip.unknown_B18, sizeof(wire.unknown_10));
  wire.delay = slip.delay;
  wire.cooldown = slip.cooldown;
  return wire;
}

// Whether a rival in the racer's target lane is within the course's close range (its gap into `distance`).
bool RivalClose(avatarInst_s* inst, float* distance) {
  entityAvatarPinataCompetitorInst_s* part = CompetitorOf(inst);
  if (scenecontrol::competitionRace2FindNearestRival(part->track, inst, part->lane.targetLane, distance) == nullptr) {
    return false;
  }
  // bgt: a NaN distance is close.
  return !(std::fabs(*distance) > CourseOf(part)->closeRange);
}

void SetLaneState(avatarInst_s* inst, uint32_t state) {
  entityAvatarPinataCompetitor_meSetLaneState(inst, state, 0u, 0u, 0u);
}

// A lane change (state 1 or 2) to `lane`: its timers reset and, unless it hops already, a hop set up when it boosts
// (callout 108 on its pad). A rival close in the new lane makes it bump (`bump`).
void StartLaneChange(avatarInst_s* inst, uint32_t lane, uint32_t bump, float* distance) {
  entityAvatarPinataCompetitorInst_s* part = CompetitorOf(inst);
  const scenecontrol::competitionRace2Tuning_s* course = CourseOf(part);
  const bool hopping = part->lane.hop != 0;
  part->lane.targetLane = lane;
  part->lane.share = 0.0f;
  part->lane.timer = course->laneTime;
  part->lane.stateTimer = 0.0f;
  if (!hopping) {
    const int32_t slip = part->slip.state;
    part->lane.hopFall = 0.0f;
    const uint32_t hop = slip == 2 ? 1u : 0u;
    part->lane.hop = hop;
    if (hop != 0) {
      part->lane.hopRise = course->hopRise;
      entityAvatarPinataCompetitor_meCalloutOnPad(inst, 108, nullptr);
    } else {
      part->lane.hopRise = 0.0f;
    }
  }
  if (RivalClose(inst, distance)) {
    SetLaneState(inst, bump);
  }
}

// Message 440: the racer's lane state changes (not while its drive mode is 1), then the lane state block is taken.
void ReceiveLaneState(avatarInst_s* inst, const uint8_t* message, float* distance) {
  entityAvatarPinataCompetitorInst_s* part = CompetitorOf(inst);
  competitorLaneState_s block;
  std::memcpy(&block, message + kBlockAt, sizeof(block));
  const int32_t state = block.state;
  const int32_t old = part->lane.state;
  if (state != old && part->drive.mode != 1) {
    if ((old == 4 || old == 8) && part->electricity != nullptr) {
      fx::effectMainKillEffect(part->electricity);
      part->electricity = nullptr;
    }
    part->lane.state = state;
    const scenecontrol::competitionRace2Tuning_s* course = CourseOf(part);
    switch (state) {
      case 0: {
        const bool hopping = part->lane.hop != 0;
        part->lane.lane = part->lane.targetLane;
        part->lane.share = 0.0f;
        part->lane.timer = 0.0f;
        part->lane.slow = 0.0f;
        part->lane.move = 0.0f;
        part->lane.stateTimer = 0.0f;
        if (!hopping) {
          part->lane.hopFall = 0.0f;
          part->lane.hop = 0;
          part->lane.hopRise = 0.0f;
          part->lane.hopSpeed = 0.0f;
          part->lane.hopShare = 0.0f;
        }
        break;
      }
      case 1: {
        const uint32_t lane = part->lane.lane;
        if (lane >= course->rows - 1) {
          SetLaneState(inst, 0u);
          break;
        }
        StartLaneChange(inst, lane + 1, 3u, distance);
        break;
      }
      case 2: {
        const uint32_t lane = part->lane.lane;
        if (lane == 0) {
          SetLaneState(inst, 0u);
          break;
        }
        StartLaneChange(inst, lane - 1, 7u, distance);
        break;
      }
      case 3:
      case 7:
        part->lane.stateTimer = course->windUpTime;
        entityAvatarPinataCompetitor_meCalloutOnPad(inst, 118, nullptr);
        break;
      case 4:
      case 8: {
        const uint32_t target = part->lane.targetLane;
        if (RivalClose(inst, distance)) {
          part->lane.stateTimer = CourseOf(part)->shoveTime;
          if (part->electricity == nullptr) {
            void* memory = Allocate(sizeof(fx::effectElectricity));
            fx::effectElectricity* effect = memory != nullptr ? fx::effectElectricity__effectElectricity(static_cast<fx::effectElectricity*>(memory), inst->scene, inst, nullptr, part->emitterAids[0]) : nullptr;
            part->electricity = effect != nullptr ? &effect->base : nullptr;
          }
          break;
        }
        part->lane.lane = target;
        SetLaneState(inst, state == 4 ? 5u : 9u);
        break;
      }
      case 5:
      case 9:
        part->lane.stateTimer = course->recoverTime;
        entityAvatarPinataCompetitor_meCalloutOnPad(inst, 120, nullptr);
        break;
      case 6:
      case 10:
        part->lane.stateTimer = course->missTime;
        entityAvatarPinataCompetitor_meCalloutOnPad(inst, 119, nullptr);
        break;
      default:
        break;
    }
  }
  std::memcpy(&part->lane, message + kBlockAt, sizeof(competitorLaneState_s));
}

// Message 441: the racer's slipstream state changes, then the slipstream and knock blocks are taken. A racer this box
// keeps (mode 1 or 3) first copies its own blocks over the larger message buffer's (retail quirk: a buffer this message
// does not use).
void ReceiveDriveState(avatarInst_s* inst, const uint8_t* message, uint8_t* spare) {
  entityAvatarPinataCompetitorInst_s* part = CompetitorOf(inst);
  SlipStateWire wire;
  std::memcpy(&wire, message + kBlockAt, sizeof(wire));
  const int32_t state = wire.state;
  const int32_t old = part->slip.state;
  if (state != old) {
    if (old > 0 && old <= 2 && part->lane.hop == 0) {
      part->slip.cooldown = CourseOf(part)->slipCooldown;
    }
    part->slip.state = state;
    switch (state) {
      case 0:
        if (part->lane.hop != 0) {
          part->slip.charge = 0.0f;
          part->slip.speed = 0.0f;
        }
        part->knock.speedFactor = 1.0f;
        break;
      case 1: {
        const scenecontrol::competitionRace2Tuning_s* course = CourseOf(part);
        part->slip.cooldown = 0.0f;
        part->slip.delay = course->slipDelay;
        break;
      }
      case 2:
        entityAvatarPinataCompetitor_meCalloutOnPad(inst, 109, nullptr);
        break;
      case 3: {
        const scenecontrol::competitionRace2Tuning_s* course = CourseOf(part);
        part->knock.timer = course->knockTime;
        part->knock.speedFactor = 1.0f;
        part->slip.charge = 0.0f;
        part->slip.speed = 0.0f;
        part->slip.cooldown = 0.0f;
        entityAvatarPinataCompetitorSetAnimState(inst, kCompetitorAnimKnocked, 0);
        entityAvatarPinataCompetitor_meCalloutOnPad(inst, 110, nullptr);
        break;
      }
      default:
        break;
    }
    if (IsRacing(part)) {
      const SlipStateWire own = SlipToWire(part->slip);
      std::memcpy(spare, &own, sizeof(own));
      std::memcpy(spare + sizeof(own), &part->knock, sizeof(competitorKnockState_s));
    }
  }
  SlipFromWire(&part->slip, wire);
  std::memcpy(&part->knock, message + kBlockAt + sizeof(SlipStateWire), sizeof(competitorKnockState_s));
}

// Message 442: the racer's drive mode changes (leaving 2 restores its boost, 1 clears its speed parts), then the drive
// state block is taken. A racer this box keeps first copies its own block over the other message buffer's.
void ReceiveDriveMode(avatarInst_s* inst, const uint8_t* message, uint8_t* spare) {
  entityAvatarPinataCompetitorInst_s* part = CompetitorOf(inst);
  const int32_t mode = static_cast<int32_t>(WordAt(message, kBlockAt));
  const int32_t old = part->drive.mode;
  if (mode != old) {
    if (old == 2) {
      part->drive.boost = CourseOf(part)->boost;
    }
    part->drive.mode = mode;
    if (mode == 1) {
      part->drive.speed = 0.0f;
      part->drive.share = 0.0f;
      part->drive.coastSpeed = 0.0f;
      part->drive.coast = 0.0f;
      part->drive.unknown_B38 = 0.0f;
      part->drive.groundTimer = 0.0f;
      part->drive.groundCurve = 0.0f;
      part->drive.onGround = 0.0f;
      part->drive.boost = 0.0f;
    } else if (mode == 2) {
      part->drive.boost = 0.0f;
    }
    if (IsRacing(part)) {
      std::memcpy(spare, &part->drive, sizeof(competitorDriveState_s));
    }
  }
  std::memcpy(&part->drive, message + kBlockAt, sizeof(competitorDriveState_s));
}

}  // namespace

// entityAvatarPinataCompetitorNetSyncMessageHandler(sender, msg, offset, address, inst) (name proposed): a race message
// from another box, unpacked when it is for this racer (its pad number at the message's +1, or +0 for 445 and 446): its
// lane state (440), slipstream and knock (441) and drive state (442) with what each change starts, its throttle (443),
// its distance gap (444), its taking a place (445) and a drop it made (446, unless its user is local). Returns 0.
uint32_t entityAvatarPinataCompetitorNetSyncMessageHandler([[maybe_unused]] live::liveSessionUser_s* sender, const uint8_t* msg, uint32_t offset, [[maybe_unused]] const live::liveNetworkAddress_s* address, void* context) {
  auto* inst = static_cast<avatarInst_s*>(context);
  entityAvatarPinataCompetitorInst_s* part = CompetitorOf(inst);
  uint32_t id = 0;
  float distance = 0.0f;
  uint8_t small[kSmallSize] = {};
  uint8_t medium[kMediumSize] = {};
  uint8_t large[kLargeSize] = {};
  net::netPackInstCompressFrom(live::liveMsgsGetNetPack(), msg, &id, 0u, offset);
  auto unpack = [&](uint8_t* buffer) { live::liveMsgsInstUnpackUsingStaticBufferForEx(msg, buffer, nullptr, nullptr, offset); };
  switch (id & 0xFFFFu) {
    case kNetLaneState:
      unpack(large);
      if (part->padNumber == WordAt(large, 1)) {
        ReceiveLaneState(inst, large, &distance);
      }
      break;
    case kNetDriveState:
      unpack(medium);
      if (part->padNumber == WordAt(medium, 1)) {
        ReceiveDriveState(inst, medium, large + kBlockAt);
      }
      break;
    case kNetDriveMode:
      unpack(large);
      if (part->padNumber == WordAt(large, 1)) {
        ReceiveDriveMode(inst, large, medium + kBlockAt);
      }
      break;
    case kNetThrottle:
      unpack(small);
      if (part->padNumber == WordAt(small, 1)) {
        part->drive.padThrottle = std::bit_cast<float>(WordAt(small, kBlockAt));
      }
      break;
    case kNetDistance:
      unpack(small);
      if (part->padNumber == WordAt(small, 1)) {
        const float current = part->distance;
        part->speedBonus = std::bit_cast<float>(WordAt(small, kBlockAt)) - current;
      }
      break;
    case kNetTakePlace:
      unpack(small);
      if (WordAt(small, 0) == part->padNumber) {
        entityAvatarPinataCompetitor_meTakePlace(inst, WordAt(small, 4), WordAt(small, 8));
      }
      break;
    case kNetDrop:
      unpack(medium);
      if (WordAt(medium, 0) == part->padNumber) {
        const uint8_t user = part->user;
        // The original passes what r5 holds as the third argument; natively 0.
        if (static_cast<int8_t>(user) > -1 && live::liveSessionGroupUserIsLocal(1u, user) == 0) {
          scenecontrol::competitionRace2CompetitorDrop(&part->race, WordAt(medium, 28), 0u);
        }
      }
      break;
    default:
      break;
  }
  return 0;
}
DETIP_NATIVE(sub_82322FA8, entityAvatarPinataCompetitorNetSyncMessageHandler);

}  // namespace detip::native::entity
