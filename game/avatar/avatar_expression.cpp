// avatar_expression, native: an avatar's facial expressions. Each of up to ten expressions is a blend shape asset
// listing morph targets with weights; the avatar keeps one blend per morph target any expression uses, eases each
// blend's weight toward the weights its active expressions ask for, and writes them to the model's blend shape weights.

#include <algorithm>
#include <cstdint>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_pending.h"
#include "game/avatar/avatar_support.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/serialise/serialise.h"
#include "ml/ml_fpu.h"

namespace detip::native::avatar {

namespace {

using namespace serialise;

constexpr float kDefaultSpeed = 0.75f;  // 0x8212BF74

// The blends the list grows by.
constexpr uint32_t kBlendGrowth = 4;

// The names of the morph targets, by index (the table at 0x82BE9C28). The guest's table has 52 entries; the words
// after it belong to other data.
constexpr const char* kMorphTargetNames[] = {
    "MORPH_TARGET_BLINK",          "MORPH_TARGET_ANGRY",          "MORPH_TARGET_ANGRY1",         "MORPH_TARGET_HIT",
    "MORPH_TARGET_HIT1",           "MORPH_TARGET_HIT2",           "MORPH_TARGET_MOUTH_OPEN",     "MORPH_TARGET_SMILE",
    "MORPH_TARGET_HAIR_SPIKE",     "MORPH_TARGET_SCARED",         "MORPH_TARGET_MOUTHCLOSED",    "MORPH_TARGET_BROWRAISED",
    "MORPH_TARGET_HAIRSCARED",     "MORPH_TARGET_ANGER",          "MORPH_TARGET_SAD",            "MORPH_TARGET_BLINK1",
    "MORPH_TARGET_RAISE_BROW",     "MORPH_TARGET_CHEEK_BLOW",     "MORPH_TARGET_SACK_EMPTY",     "MORPH_TARGET_SACK_FULL",
    "MORPH_TARGET_SACK_OPEN",      "MORPH_TARGET_SACK_CLOSED",    "MORPH_TARGET_LF_SNEER",       "MORPH_TARGET_RT_SNEER",
    "MORPH_TARGET_LF_BROW_DOWN",   "MORPH_TARGET_RT_BROW_DOWN",   "MORPH_TARGET_LF_BROW_UP",     "MORPH_TARGET_RT_BROW_UP",
    "MORPH_TARGET_NOSTRIL_FLAIR",  "MORPH_TARGET_MOUTH_CLOSE",    "MORPH_TARGET_TOP_LIP_UP",     "MORPH_TARGET_BOTTOM_LIP_DOWN",
    "MORPH_TARGET_SUPRISED",       "MORPH_TARGET_HAPPY",          "MORPH_TARGET_BLINKTOP",       "MORPH_TARGET_BLINKBOTTOM",
    "MORPH_TARGET_SAD_LIDS",       "MORPH_TARGET_ANGRY_LIDS",     "MORPH_TARGET_SICK1",          "MORPH_TARGET_SICK2",
    "MORPH_TARGET_LF_EYES_BIG",    "MORPH_TARGET_RT_EYES_BIG",    "MORPH_TARGET_LF_EYES_SMALL",  "MORPH_TARGET_RT_EYES_SMALL",
    "MORPH_TARGET_Whistle",        "MORPH_TARGET_MISC1",          "MORPH_TARGET_MISC2",          "MORPH_TARGET_MISC3",
    "MORPH_TARGET_TALK_O",         "MORPH_TARGET_TALK_M",         "MORPH_TARGET_TALK_E",         "MORPH_TARGET_TALK_A",
};
constexpr uint32_t kMorphTargetCount = sizeof(kMorphTargetNames) / sizeof(kMorphTargetNames[0]);

// A debug byte (0x83E9CD10): while set, every blend's speed goes back to 0.75 each tick.
bool gDebugResetSpeeds = false;

// The name of a morph target (null past the table, where the guest reads whatever follows it).
const char* MorphTargetName(uint32_t target) {
  return target < kMorphTargetCount ? kMorphTargetNames[target] : nullptr;
}

// The blend of `target` in the expression's blend list, or null.
avatarExpressionRuntime_s* FindBlend(avatarExpression_s* expression, int32_t target) {
  avatarExpressionRuntime_s* blends = expression->values;
  if (blends == nullptr) {
    return nullptr;
  }
  avatarExpressionRuntime_s* end = blends + expression->numberOfValues;
  for (avatarExpressionRuntime_s* blend = blends; blend < end; ++blend) {
    if (blend->morphTarget == target) {
      return blend;
    }
  }
  return nullptr;
}

// A new blend for `target` at the end of the list: weight and target weight 0, the default speed.
void AppendBlend(avatarExpression_s* expression, int32_t target) {
  avatarExpressionRuntime_s& blend = expression->values[expression->numberOfValues];
  blend.morphTarget = target;
  blend.weight = 0.0f;
  blend.wanted = 0.0f;
  blend.speed = kDefaultSpeed;
  ++expression->numberOfValues;
}

}  // namespace

// The debug switch that resets every blend's speed each tick (0x83E9CD10). Native only.
bool* avatarExpressionDebugResetSpeeds() {
  return &gDebugResetSpeeds;
}

// avatarExpressionConstruct(inst, params): the expressions opened from the params' assets (avatarExpressionDatabaseAsset_s
// records) with their speeds, and a blend made for every morph target they use. Retail quirk: expression 0 never adds
// blends, and the first expression to find the list empty adds only its first morph target; the capacity the list
// grows by is shared between expressions and starts over at 4 whenever the list is first allocated. The pair count is
// the record's (the console's was the asset's size in bytes over 8, assetManGetSize inlined).
void avatarExpressionConstruct(avatarInst_s* inst, const avatarParams_s* params) {
  avatarExpression_s* expression = &inst->_expression;
  uint32_t opened = 0;
  for (uint32_t i = 0; i < kExpressions; ++i) {
    const avatarExpressionParams_s& source = params->expressions[i];
    avatarExpressionData_s& entry = expression->data[i];
    if (asset::LoadAid(source.aid) == 0) {
      continue;
    }
    const auto* data = static_cast<const avatarExpressionDatabaseAsset_s*>(asset::assetManOpen_821D1CD0(source.aid));
    entry.db = data;
    entry.blendTime = source.blendTime;
    if (data == nullptr) {
      continue;
    }
    ++opened;
    entry.count = static_cast<int32_t>(data->values.size());
  }
  if (opened == 0) {
    return;
  }
  uint32_t capacity = 0;
  for (uint32_t i = 1; i < kExpressions; ++i) {
    const avatarExpressionData_s& entry = expression->data[i];
    if (entry.db == nullptr) {
      continue;
    }
    if (expression->values == nullptr) {
      expression->values = static_cast<avatarExpressionRuntime_s*>(gl::glMemAlloc(kBlendGrowth * sizeof(avatarExpressionRuntime_s)));
      capacity = kBlendGrowth;
      AppendBlend(expression, entry.db->values[0].blendShapeId);
      continue;
    }
    if (entry.count <= 0) {
      continue;
    }
    uint32_t growTo = capacity + kBlendGrowth;
    for (int32_t pair = 0; pair < entry.count; ++pair) {
      const int32_t target = entry.db->values[pair].blendShapeId;
      if (FindBlend(expression, target) != nullptr) {
        continue;
      }
      if (static_cast<uint32_t>(expression->numberOfValues) == capacity) {
        expression->values = static_cast<avatarExpressionRuntime_s*>(gl::glMemRealloc(expression->values, growTo * static_cast<uint32_t>(sizeof(avatarExpressionRuntime_s))));
        capacity += kBlendGrowth;
        growTo += kBlendGrowth;
      }
      AppendBlend(expression, entry.db->values[pair].blendShapeId);
    }
  }
}
DETIP_NATIVE(sub_821E27B8, avatarExpressionConstruct);

// avatarExpressionPostAnimUpdate(inst): every blend's target weight cleared, then set from the four active
// expressions (each pair's weight, at its expression's speed), and each weight moved toward its target by at most
// speed times the step. The target is cleared again once used. Retail quirk: a pair whose blend is missing writes
// through guest address 0; natively that stops the program.
void avatarExpressionPostAnimUpdate(avatarInst_s* inst) {
  avatarExpression_s* expression = &inst->_expression;
  {
    avatarExpressionRuntime_s* blends = expression->values;
    avatarExpressionRuntime_s* end = blends + expression->numberOfValues;
    if (blends < end) {
      const bool resetSpeeds = gDebugResetSpeeds;
      for (avatarExpressionRuntime_s* blend = blends; blend < end; ++blend) {
        blend->wanted = 0.0f;
        if (resetSpeeds) {
          blend->speed = kDefaultSpeed;
        }
      }
    }
  }
  for (uint32_t slot = 0; slot < kExpressionsActive; ++slot) {
    const avatarExpressionData_s& entry = expression->data[expression->id[slot]];
    if (entry.db == nullptr) {
      continue;
    }
    const float speed = entry.blendTime;
    const avatarExpressionDatabase_s* pairs = entry.db->values.data();
    const avatarExpressionDatabase_s* end = pairs + entry.count;
    for (const avatarExpressionDatabase_s* pair = pairs; pair < end; ++pair) {
      avatarExpressionRuntime_s* blend = FindBlend(expression, pair->blendShapeId);
      blend->wanted = pair->value;
      blend->speed = speed;
    }
  }
  avatarExpressionRuntime_s* blends = expression->values;
  const float step = inst->_timer.secs;
  avatarExpressionRuntime_s* end = blends + expression->numberOfValues;
  for (avatarExpressionRuntime_s* blend = blends; blend < end; ++blend) {
    const float most = blend->speed * step;
    const float weight = blend->weight;
    const float gap = blend->wanted - weight;
    blend->wanted = 0.0f;
    const float least = -most;
    const float clamped = std::min(std::max(least, gap), most);
    blend->weight = clamped + weight;
  }
}
DETIP_NATIVE(sub_821E2A10, avatarExpressionPostAnimUpdate);

// avatarExpressionPostAnimBuild(inst): the blend weights and the model's morph target weights exchanged. When an
// animation stream of the mixer carries one of the morph targets and the expression is not forced, the animation
// wins and the blends take the model's weights (0 for a target the model lacks); otherwise the model takes the
// blends' weights.
void avatarExpressionPostAnimBuild(avatarInst_s* inst) {
  avatarExpression_s* expression = &inst->_expression;
  model::modelInst_s* model = inst->_model.draw;
  bool animated = false;
  for (int32_t i = 0; !animated && i < expression->numberOfValues; ++i) {
    const int32_t target = expression->values[i].morphTarget;
    const anim::animMixer_s* mixer = inst->_anim.mixer;
    if (mixer == nullptr) {
      continue;
    }
    for (uint32_t stream = 0; stream < mixer->numStreams; ++stream) {
      const anim::animCtrl_s* ctrl = mixer->streamUnits[stream].anCtrl;
      if (ctrl != nullptr && anim::animIsBlendShapePresent(&ctrl->state.header, MorphTargetName(static_cast<uint32_t>(target))) != 0) {
        animated = true;
        break;
      }
    }
  }
  for (int32_t i = 0; i < expression->numberOfValues; ++i) {
    avatarExpressionRuntime_s* blend = &expression->values[i];
    float* weight = gl::glModelBlendShapeGetWeightPtrFromName(model, MorphTargetName(static_cast<uint32_t>(blend->morphTarget)));
    if (animated && expression->forced == 0) {
      blend->weight = weight == nullptr ? 0.0f : *weight;
    } else if (weight != nullptr) {
      *weight = blend->weight;
    }
  }
}
DETIP_NATIVE(sub_821E2B70, avatarExpressionPostAnimBuild);

// avatarExpressionStop(inst, index): the model's weight of every morph target of expression `index` set to 0.
void avatarExpressionStop(avatarInst_s* inst, uint32_t index) {
  model::modelInst_s* model = inst->_model.draw;
  const avatarExpressionData_s& entry = inst->_expression.data[index];
  if (entry.db == nullptr) {
    return;
  }
  const avatarExpressionDatabase_s* pairs = entry.db->values.data();
  const avatarExpressionDatabase_s* end = pairs + entry.count;
  if (pairs >= end) {
    return;
  }
  for (const avatarExpressionDatabase_s* pair = pairs; pair < end; ++pair) {
    float* weight = gl::glModelBlendShapeGetWeightPtrFromName(model, MorphTargetName(static_cast<uint32_t>(pair->blendShapeId)));
    if (weight != nullptr) {
      *weight = 0.0f;
    }
  }
}
DETIP_NATIVE(sub_821E2CE0, avatarExpressionStop);

// avatarExpression_Serialise(stream, expression): only whether it is forced.
int32_t avatarExpression_Serialise(serialiseStream_s* stream, avatarExpression_s* expression) {
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(avatarExpression_s));
  RWBool(stream, &expression->forced, "forced");
  return 1;
}
DETIP_NATIVE(sub_821E2D70, avatarExpression_Serialise);

}  // namespace detip::native::avatar
