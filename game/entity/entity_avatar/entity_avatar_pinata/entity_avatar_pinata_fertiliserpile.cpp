// entity_avatar_pinata_fertiliserpile, native: a pile of fertiliser on the ground, set on the diggable surface, that
// plants near it feed on: its construction, messages and modes (stage 1
// game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_fertiliserpile.cpp).

#include <algorithm>
#include <bit>
#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_fertiliserpile/entity_avatar_pinata_fertiliserpile.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_fertiliserpile/entity_avatar_pinata_fertiliserpile_pending.h"
#include "game/scenegraph/scenegraph_types.h"
#include "game/serialise/serialise.h"
#include "ml/ml_fpu.h"

namespace detip::native::entity {

namespace {

using avatar::avatarInst_s;
namespace fpu = ml::fpu;

constexpr uint32_t kVariantRotten = 8;  // the model variant of a rotten pile

constexpr uint32_t kMsgEggAbilitiesOff = 276;
constexpr uint32_t kMsgEggAbilitiesOn = 279;

constexpr uint32_t kAbilityFeed = 83;
constexpr int32_t kCalloutFed = 127;
constexpr uint32_t kToolBag = 4;  // the cursor tool the pile goes back into when picked up

// The original tests a timer's word, so a negative zero counts as running.
bool IsRunning(float timer) {
  return std::bit_cast<uint32_t>(timer) != 0;
}

// A timer less the avatar's step, held at 0 (fsel: a NaN stays). True once it is 0.
bool CountDown(avatarInst_s* inst, float* timer) {
  const float left = *timer - inst->_timer.secs;
  const float held = std::max(left, 0.0f);
  *timer = held;
  return held == 0.0f;
}

// The blend of the model's colour displacement `index` (a byte), clamped to at most 1, when the model has it.
void SetVariantWeight(model::modelInst_s* model, uint32_t index, float weight) {
  scenegraph::scenegraphInst_s* const graph = gl::glModelGetScenegraphInst(model);
  const int32_t variant = static_cast<int32_t>(index & 0xFFu);
  if (variant >= graph->colourDisplacementTableSize) {
    return;
  }
  graph->colourDisplacementTable[variant].blend = std::min(weight, 1.0f);
}

}  // namespace

// meInstConstruct (the fertiliser pile's)(inst): the pile sits on the diggable surface, takes its life and variant from
// its stats, and starts in mode 1.
uint32_t entityAvatarPinataFertiliserPile_meInstConstruct(avatarInst_s* inst) {
  entityAvatarPinataFertiliserPileInst_s* pile = FertiliserPileOf(inst);
  const stats::statsAvatarFertiliserPile_s* stats = FertiliserPileStats(inst);
  auto* juice = static_cast<pinatajuice::pinatajuiceInst_s*>(inst->_teamData.get());
  if (juice != nullptr) {
    pinatajuice::pinatajuiceInstSetOnSetXZ(juice, support::supportPinataAvatarPosRePosOnDiggSurfByVolume);
  }
  pile->mode = 0;
  pile->lifeTimer = stats->lifeDuration;
  pile->iAmRotting = 0;
  pile->variant = stats->colourDisp;
  entityAvatarPinataFertiliserPileSetMode(inst, kFertiliserPileModeFresh, nullptr);
  return 1;
}
DETIP_NATIVE(sub_8233D090, entityAvatarPinataFertiliserPile_meInstConstruct);

// meInstMessage (the fertiliser pile's)(inst, msg): messages 276 and 279 switch the egg abilities off and on; then the
// pinata avatar's handler, whose answer it returns.
uint32_t entityAvatarPinataFertiliserPile_meInstMessage(avatarInst_s* inst, obj::objMsg_s* msg) {
  const uint32_t id = msg->id;
  if (id == kMsgEggAbilitiesOff) {
    support::supportPinataAvatarSweet_meSetEggAbilities(inst, 0);
  } else if (id == kMsgEggAbilitiesOn) {
    support::supportPinataAvatarSweet_meSetEggAbilities(inst, 1);
  }
  return pinataavatar::_pinataavatarMessageHandler(inst, msg);
}
DETIP_NATIVE(sub_8233D3A0, entityAvatarPinataFertiliserPile_meInstMessage);

// _entityAvatarPinataFertiliserPileSetMode(inst, mode, cursor): modes 1 and 2 offer feeding (ability 83); mode 3 is
// fed: no more feeding, its rot timers from the stats, marked rotting, its fed callout; mode 4 takes its fade time from
// the stats; mode 5 picks it up: a cursor of this box gets it back in its bag (tool 4 at the stats' level), and the pile
// leaves the scene. (The original leaves the last call's result in r3, which no caller reads.)
void entityAvatarPinataFertiliserPileSetMode(avatarInst_s* inst, int32_t mode, cursor::cursorInst_s* cursor) {
  entityAvatarPinataFertiliserPileInst_s* pile = FertiliserPileOf(inst);
  pile->mode = mode;
  switch (mode) {
    case kFertiliserPileModeFresh:
    case kFertiliserPileModeFreshB:
      support::supportPinataMsg_Send_AbilityModify(inst, kAbilityFeed, 1);
      return;
    case kFertiliserPileModeRotting: {
      const stats::statsAvatarFertiliserPile_s* stats = FertiliserPileStats(inst);
      const float rotBlendTime = stats->rotBlendDuration;
      const float rotTime = stats->rotDuration;
      support::supportPinataMsg_Send_AbilityModify(inst, kAbilityFeed, 0);
      pile->rotBlendTimer = rotBlendTime;
      pile->rotTimer = rotTime;
      pile->iAmRotting = 1;
      avatar::avatarCalloutExec(&inst->_callout, kCalloutFed, nullptr, nullptr, inst, inst);
      return;
    }
    case kFertiliserPileModeFading:
      pile->fadeTimer = FertiliserPileStats(inst)->fadeDuration;
      return;
    case kFertiliserPileModePickedUp: {
      const obj::gameIdComplete_s& id = reinterpret_cast<const obj::objInst_s*>(cursor)->_id.complete;
      if (static_cast<int8_t>(obj::objIdIsLocal(id.key, id.save)) == -1) {
        const stats::statsAvatarFertiliserPile_s* stats = FertiliserPileStats(inst);
        const uint32_t data[4] = {0, 0, 0, 1};
        cursor::cursorInstOpenToolEx(cursor, kToolBag, stats->fertiliserToolLevel, 1, data, sizeof(data));
      }
      scene::sceneAvatarRemoveInstX(inst);
      return;
    }
    default:
      return;
  }
}
DETIP_NATIVE(sub_8233D408, entityAvatarPinataFertiliserPileSetMode);

// meInstTick (the fertiliser pile's)(inst): a fresh pile (modes 1 and 2) waits out its life and starts to rot (mode 3);
// a rotting one blends from its variant to the rotten one as its blend timer runs, then waits out its rot and fades
// (mode 4); a fading one fades by its fade timer and leaves the scene when it ends. Each frame the model's fresh
// variant gets 1 less the blend and the rotten one the blend; then the pinata avatar's tick.
void entityAvatarPinataFertiliserPile_meInstTick(avatarInst_s* inst) {
  entityAvatarPinataFertiliserPileInst_s* pile = FertiliserPileOf(inst);
  uint32_t fromVariant = 0;
  uint32_t toVariant = pile->variant;
  float blend = 1.0f;
  switch (pile->mode) {
    case kFertiliserPileModeFresh:
    case kFertiliserPileModeFreshB:
      if (IsRunning(pile->lifeTimer) && CountDown(inst, &pile->lifeTimer)) {
        entityAvatarPinataFertiliserPileSetMode(inst, kFertiliserPileModeRotting, nullptr);
      }
      break;
    case kFertiliserPileModeRotting: {
      const float blendTime = FertiliserPileStats(inst)->rotBlendDuration;
      if (IsRunning(pile->rotBlendTimer)) {
        CountDown(inst, &pile->rotBlendTimer);
      }
      const float left = pile->rotBlendTimer;
      if (left > 0.0f) {
        if (blendTime == 0.0f) {
          blend = 1.0f;
        } else {
          const float progress = (left - blendTime) / -blendTime;
          blend = progress > 1.0f ? 1.0f : std::max(0.0f, progress);
        }
      }
      fromVariant = toVariant;
      toVariant = kVariantRotten;
      if (IsRunning(pile->rotTimer) && CountDown(inst, &pile->rotTimer)) {
        entityAvatarPinataFertiliserPileSetMode(inst, kFertiliserPileModeFading, nullptr);
      }
      break;
    }
    case kFertiliserPileModeFading: {
      const float fadeTime = FertiliserPileStats(inst)->fadeDuration;
      support::supportPinataAvatarFadeOut(inst, pile->fadeTimer, fadeTime);
      fromVariant = toVariant;
      toVariant = kVariantRotten;
      if (IsRunning(pile->fadeTimer) && CountDown(inst, &pile->fadeTimer)) {
        scene::sceneAvatarRemoveInstX(inst);
        return;
      }
      break;
    }
    default:
      break;
  }
  model::modelInst_s* model = inst->_model.draw;
  if (model != nullptr) {
    const float fresh = 1.0f - blend;
    SetVariantWeight(model, fromVariant, std::max(0.0f, fresh));
  }
  if (inst->_model.draw.get() != nullptr) {
    SetVariantWeight(inst->_model.draw, toVariant, std::max(0.0f, blend));
  }
  pinataavatar::pinataavatarInstTick(inst);
}
DETIP_NATIVE(sub_8233D118, entityAvatarPinataFertiliserPile_meInstTick);

// entityAvatarPinataFertiliserPileInst_Serialise(stream, inst): the pile's timers, its mode (whose result the original
// drops) and whether it rots.
int32_t entityAvatarPinataFertiliserPileInst_Serialise(serialise::serialiseStream_s* stream, avatarInst_s* inst) {
  using namespace serialise;
  entityAvatarPinataFertiliserPileInst_s* pile = FertiliserPileOf(inst);
  serialiseStreamSetStructureSizeIfUnset(stream, avatar_support::EntityInstanceSize<entityAvatarPinataFertiliserPileInst_s>());
  RWFloat(stream, &pile->lifeTimer, "lifeTimer");
  RWFloat(stream, &pile->rotTimer, "rotTimer");
  RWFloat(stream, &pile->rotBlendTimer, "rotBlendTimer");
  RWFloat(stream, &pile->fadeTimer, "fadeTimer");
  RWIntLeaveSuccess(stream, &pile->mode, "mode");
  RWBool(stream, &pile->iAmRotting, "iAmRotting");
  return 1;
}
DETIP_NATIVE(sub_8233D658, entityAvatarPinataFertiliserPileInst_Serialise);

}  // namespace detip::native::entity
