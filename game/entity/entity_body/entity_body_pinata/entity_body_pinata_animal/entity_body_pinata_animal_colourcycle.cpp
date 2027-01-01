// entity_body_pinata_animal_colourcycle, native: the colour cycle of the animal with a mane (tag 69): its colour
// displacement moves from one mane node to the next, a cosine blend over 0.8 seconds each.

#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_animal/entity_body_pinata_animal_colourcycle.h"

#include <algorithm>
#include <cstdarg>
#include <cstdio>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_animal/entity_body_pinata_animal_support.h"
#include "game/scenegraph/scenegraph_types.h"
#include "game/serialise/serialise.h"
#include "math/math_trig.h"
#include "ml/ml_constants.h"
#include "ml/ml_scalar.h"

namespace detip::native::entity {

using namespace animal;

namespace {

constexpr uint32_t kNodeCount = 6;
constexpr uint32_t kNodeNameSize = 20;
constexpr float kCycleTime = 0.8f;                 // 0x8204CCD0

// MeColourNodeList (0x82BD5918): the model's colour displacement index of each mane node, -1 when the model has none.
// One list for every maned animal, filled by the last one constructed.
int32_t g_colourNodes[kNodeCount];

}  // namespace

// entityBodyPinataAnimalColourCycleConstruct(cycle, actor): for the maned animal, the cycle cleared and the model's
// colour displacement of each mane node ("mane_01" to "mane_06", -1 when the model has none) looked up.
void entityBodyPinataAnimalColourCycleConstruct(entityBodyPinataAnimalColourCycle_s* cycle, avatar::avatarInst_s* actor) {
  if (actor->_pinata.tag != kTagManed) {
    return;
  }
  cycle->currentColourNode = 0;
  cycle->displacementTimer = 0.0f;
  cycle->displacementBlend = 0.0f;
  char name[kNodeNameSize];
  for (uint32_t node = 0; node < kNodeCount; ++node) {
    sprintf_s_20(name, "mane_0%d", node + 1);
    int32_t found = -1;
    model::modelInst_s* model = actor->_model.draw;
    if (model != nullptr) {
      const scenegraph::scenegraphInst_s* displacements = gl::glModelGetScenegraphInst(model);
      const int32_t count = displacements->colourDisplacementTableSize;
      for (int32_t i = 0; i < count; ++i) {
        if (gl::glStringCompareI(name, displacements->colourDisplacementTable[i].name) == 0) {
          found = i;
          break;
        }
      }
    }
    g_colourNodes[node] = found;
  }
}
DETIP_NATIVE(sub_8237D5B0, entityBodyPinataAnimalColourCycleConstruct);

// entityBodyPinataAnimalColourCyclePreAnimUpdate(cycle, actor): the cycle's timer run down; when it runs out the next
// node comes up with a new 0.8 seconds, and the blend follows 1 - cos of the time spent, mapped onto a quarter turn.
void entityBodyPinataAnimalColourCyclePreAnimUpdate(entityBodyPinataAnimalColourCycle_s* cycle, avatar::avatarInst_s* actor) {
  if (actor->_pinata.tag != kTagManed) {
    return;
  }
  if (IsSet(cycle->displacementTimer)) {
    RunDown(cycle->displacementTimer, actor);
  }
  if (!(cycle->displacementTimer > 0.0f)) {
    cycle->displacementTimer = kCycleTime;
    ++cycle->currentColourNode;
    if (cycle->currentColourNode >= static_cast<int32_t>(kNodeCount)) {
      cycle->currentColourNode = 0;
    }
  }
  float timer = cycle->displacementTimer;
  timer = std::max(timer, 0.0f);
  const float angle = ml::mlMap(kCycleTime - timer, 0.0f, kCycleTime, 0.0f, ml::kHalfPi);
  const float cosine = math::mathCos(angle);
  cycle->displacementBlend = 1.0f - cosine;
}
DETIP_NATIVE(sub_8237D680, entityBodyPinataAnimalColourCyclePreAnimUpdate);

// entityBodyPinataAnimalColourCycleDraw(cycle, actor): the current mane node's colour displacement blended in and the
// previous node's out, scaled down by the variant colour's blend, which also goes to the "default" layer. The original
// takes the avatar back from each call's r3, which those calls leave as the avatar.
void entityBodyPinataAnimalColourCycleDraw(entityBodyPinataAnimalColourCycle_s* cycle, avatar::avatarInst_s* actor) {
  float variant = 0.0f;
  if (actor->_pinata.tag != kTagManed) {
    return;
  }
  const entityBodyPinataAnimalInst_s* body = BodyOfActor(actor);
  if (body != nullptr && !(body->variantColour < 0)) {
    variant = PinataActorPart(actor)->variantColBlendTimer;
  }
  avatar::avatarModelClearColourDisplacement(actor);
  const int32_t current = cycle->currentColourNode;
  const uint32_t currentNode = static_cast<uint32_t>(g_colourNodes[current]);
  int32_t previous = current - 1;
  if (previous < 0) {
    previous = 5;
  }
  const float blend = cycle->displacementBlend;
  const float keep = 1.0f - variant;
  const uint32_t previousNode = static_cast<uint32_t>(g_colourNodes[previous]);
  avatar::avatarModelSetColourDisplacementByIndex(actor, currentNode & 0xFFu, blend * keep);
  const float other = 1.0f - cycle->displacementBlend;
  avatar::avatarModelSetColourDisplacementByIndex(actor, previousNode & 0xFFu, other * keep);
  model::modelInst_s* model = actor->_model.draw;
  if (model != nullptr) {
    gl::glModelSetColourDisplacementBlendByName(model, "default", variant);
  }
}
DETIP_NATIVE(sub_8237D750, entityBodyPinataAnimalColourCycleDraw);

// entityBodyPinataAnimalColourCycleClear(cycle, actor): the maned animal's mane node displacements set to 0 while it
// has no variant colour.
void entityBodyPinataAnimalColourCycleClear([[maybe_unused]] entityBodyPinataAnimalColourCycle_s* cycle, avatar::avatarInst_s* actor) {
  if (actor->_pinata.tag != kTagManed) {
    return;
  }
  const entityBodyPinataAnimalInst_s* body = BodyOfActor(actor);
  if (body != nullptr && body->variantColour >= 0) {
    return;
  }
  for (uint32_t node = 0; node < kNodeCount; ++node) {
    model::modelInst_s* model = actor->_model.draw;
    if (model == nullptr) {
      continue;
    }
    scenegraph::scenegraphInst_s* displacements = gl::glModelGetScenegraphInst(model);
    const int32_t index = static_cast<int32_t>(static_cast<uint32_t>(g_colourNodes[node]) & 0xFFu);
    if (index < displacements->colourDisplacementTableSize) {
      displacements->colourDisplacementTable[index].blend = 0.0f;
    }
  }
}
DETIP_NATIVE(sub_8237D820, entityBodyPinataAnimalColourCycleClear);

// entityBodyPinataAnimalColourCycle_Serialise(stream, colourCycle): the colourCycle (12 bytes): displacementTimer,
// displacementBlend, currentColourNode.
int32_t entityBodyPinataAnimalColourCycle_Serialise(serialise::serialiseStream_s* stream, entityBodyPinataAnimalColourCycle_s* colourCycle) {
  using namespace serialise;
  SetSize<entityBodyPinataAnimalColourCycle_s>(stream);
  RWFloat(stream, &colourCycle->displacementTimer, "displacementTimer");
  RWFloat(stream, &colourCycle->displacementBlend, "displacementBlend");
  RWInt(stream, &colourCycle->currentColourNode, "currentColourNode");
  return 1;
}
DETIP_NATIVE(sub_8237D9B0, entityBodyPinataAnimalColourCycle_Serialise);

// sprintf_s_20(buffer, format, ...): sprintf_s into a 20 character buffer (vsprintf_s). Natively the text is cut at
// the buffer's end rather than handed to the CRT's invalid parameter handler; the mane names fit.
int32_t sprintf_s_20(char* buffer, const char* format, ...) {
  va_list arguments;
  va_start(arguments, format);
  const int32_t written = std::vsnprintf(buffer, kNodeNameSize, format, arguments);
  va_end(arguments);
  return written;
}
DETIP_NATIVE(sub_8237DAF0, sprintf_s_20);

}  // namespace detip::native::entity
