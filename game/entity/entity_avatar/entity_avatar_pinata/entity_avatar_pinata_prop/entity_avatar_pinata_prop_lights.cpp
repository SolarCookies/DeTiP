// entity_avatar_pinata_prop_lights, native: the disco lamp's sweep along the garden's paving grid: the line of disco
// slabs it lights, moved on as its timer runs out, and let go of.

#include <bit>
#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_paving/entity_avatar_pinata_paving.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_paving/entity_avatar_pinata_paving_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_prop/entity_avatar_pinata_prop_support.h"
#include "ml/ml_constants.h"

namespace detip::native::entity {

using namespace prop;

namespace {

constexpr float kYawLow = std::bit_cast<float>(0xBDCCCCCDu);       // 0x821614C8: -0.1
constexpr float kYawHigh = std::bit_cast<float>(0x3DCCCCCDu);      // 0x8215C720: 0.1
constexpr float kYawHalfLow = std::bit_cast<float>(0x4042A975u);   // 0x821619D8: pi - 0.1
constexpr float kYawHalfHigh = std::bit_cast<float>(0x404F7641u);  // 0x821619DC: pi + 0.1
constexpr float kSweepStep = 0.25f;                                // 0x8212F904: the time a lit line stays
constexpr int32_t kGridSize = 32;

// Every slab of the sweep's line let go of and its slot emptied.
void UnlightSlots(entityAvatarPinataPropDisco_s* disco) {
  for (Ptr<avatarInst_s>& slab : disco->slabs) {
    if (slab != nullptr) {
      entityAvatarPinataPavingSetLit(slab, 0u, 0u);
      slab = nullptr;
    }
  }
}

}  // namespace

// entityAvatarPinataPropUnlightPavings(prop) (name proposed): every slab the lamp lights let go of and the sweep
// stopped, when the lamp is in a scene and lights a line.
void entityAvatarPinataPropUnlightPavings(avatarInst_s* prop) {
  entityAvatarPinataPropDisco_s* disco = PropOf(prop)->discoControl;
  if (prop->scene != nullptr && disco->scanLine >= 0) {
    UnlightSlots(disco);
  }
  PropOf(prop)->discoControl->on = 0;
}
DETIP_NATIVE(sub_8235A728, entityAvatarPinataPropUnlightPavings);

// entityAvatarPinataPropStartLightSweep(prop, line, time) (name proposed): the lamp's sweep along the paving grid set
// up from its yaw (wrapped into 0 to 2 pi): the axis it faces (along x unless it faces about 0 or pi), the way it goes,
// the time to the next line (0.25 for a negative time) and the line it starts on (the first used one when `line` is
// negative), which is then lit. Lit slabs of an earlier sweep are let go of first. Retail quirk: an infinite or NaN yaw
// spins in the wrap for ever, as the original does.
void entityAvatarPinataPropStartLightSweep(avatarInst_s* prop, int32_t line, float time) {
  app::appScene_s* scene = prop->scene;
  ml::mlRot_s pyr;
  avatar::avatarRotGetPYR(prop, &pyr);
  float yaw = pyr.y;
  while (yaw < kYawLow) {
    yaw += ml::kTwoPi;
  }
  while (!(yaw < ml::kTwoPi)) {
    yaw -= ml::kTwoPi;
  }
  if (PropOf(prop)->discoControl->on != 0) {
    entityAvatarPinataPropUnlightPavings(prop);
  }
  entityAvatarPinataPropDisco_s* disco = PropOf(prop)->discoControl;
  const bool nearZero = !(yaw < kYawLow) && yaw <= kYawHigh;
  const bool nearPi = !(yaw < kYawHalfLow) && yaw <= kYawHalfHigh;
  disco->inXDirection = (nearZero || nearPi) ? 0u : 1u;
  if (disco->inXDirection != 0) {
    disco->reversed = yaw > kYawHalfHigh ? 1u : 0u;
  } else {
    disco->reversed = !(yaw < kYawHalfLow) ? 1u : 0u;
  }
  disco->timer = !(time < 0.0f) ? time : kSweepStep;
  disco->on = 1;
  if (scene == nullptr) {
    return;
  }
  int32_t start = line;
  if (line < 0) {
    start = garden::gardenPaving_meFindFirstUsedLine(scene->game->garden, disco->inXDirection, disco->reversed);
  }
  disco->scanLine = start;
  entityAvatarPinataPropLightLine(prop, 1);
}
DETIP_NATIVE(sub_8235A598, entityAvatarPinataPropStartLightSweep);

// entityAvatarPinataPropLightLine(prop, on) (name proposed): the disco slabs of the sweep's line lit, as many as the
// grid counts on that line (each in the slot of its place along the line), or every lit one let go of. Retail quirk: the
// walk along the line goes on until it has lit the count, past the grid's end when it cannot, as the original does.
void entityAvatarPinataPropLightLine(avatarInst_s* prop, int32_t on) {
  app::appScene_s* scene = prop->scene;
  if (scene == nullptr) {
    return;
  }
  const int32_t line = PropOf(prop)->discoControl->scanLine;
  if (line < 0) {
    return;
  }
  if (on == 0) {
    UnlightSlots(PropOf(prop)->discoControl);
    return;
  }
  int32_t column = -1;
  int32_t row = line;
  if (PropOf(prop)->discoControl->inXDirection == 0) {
    column = line;
    row = -1;
  }
  garden::gardenMain_s* garden = scene->game->garden;
  int32_t count = 0;
  // The original indexes the garden's first count table (+18856) by the row and its second (+18984) by the column.
  if (row >= 0 && row < kGridSize) {
    count = static_cast<int32_t>(*garden::gardenMainGetPavingColumnCount(garden, row));
  } else if (column >= 0 && column < kGridSize) {
    count = static_cast<int32_t>(*garden::gardenMainGetPavingRowCount(garden, column));
  }
  if (count <= 0) {
    return;
  }
  int32_t lit = 0;
  for (int32_t i = 0; lit < count; ++i) {
    entityAvatarPinataPropDisco_s* disco = PropOf(prop)->discoControl;
    const bool alongX = disco->inXDirection != 0;
    const int32_t x = alongX ? disco->scanLine : i;
    const int32_t z = alongX ? i : disco->scanLine;
    if (x < 0 || z < 0 || x >= kGridSize || z >= kGridSize) {
      continue;
    }
    avatarInst_s* slab = *garden::gardenMainGetPavingSquare(scene->game->garden, x, z);
    if (slab == nullptr || PavingOf(slab)->isDiscoPaving == 0) {
      continue;
    }
    disco->slabs[i] = slab;
    entityAvatarPinataPavingSetLit(slab, 1u, 0u);
    ++lit;
  }
}
DETIP_NATIVE(sub_8235A7A0, entityAvatarPinataPropLightLine);

// entityAvatarPinataPropTickLightSweep(prop) (name proposed): the sweep's timer run down by the step; when it is out
// the line's slabs are let go of and the next line lit (back to the first used one past the last), the timer 0.25 on.
void entityAvatarPinataPropTickLightSweep(avatarInst_s* prop) {
  app::appScene_s* scene = prop->scene;
  if (scene == nullptr || PropOf(prop)->discoControl->on == 0) {
    return;
  }
  entityAvatarPinataPropDisco_s* disco = PropOf(prop)->discoControl;
  disco->timer -= prop->_timer.secs;
  if (disco->timer > 0.0f) {
    return;
  }
  if (prop->scene != nullptr && disco->scanLine >= 0) {
    UnlightSlots(disco);
  }
  const int32_t step = disco->reversed == 0 ? 1 : -1;
  disco->scanLine += step;
  disco->timer += kSweepStep;
  garden::gardenMain_s* garden = scene->game->garden;
  const int32_t first = garden::gardenPaving_meFindFirstUsedLine(garden, disco->inXDirection, disco->reversed == 0 ? 1u : 0u);
  const int32_t next = disco->scanLine;
  const bool past = disco->reversed == 0 ? first < next : first > next;
  if (past) {
    disco->scanLine = garden::gardenPaving_meFindFirstUsedLine(garden, disco->inXDirection, disco->reversed);
  }
  entityAvatarPinataPropLightLine(prop, 1);
}
DETIP_NATIVE(sub_8235A930, entityAvatarPinataPropTickLightSweep);

}  // namespace detip::native::entity
