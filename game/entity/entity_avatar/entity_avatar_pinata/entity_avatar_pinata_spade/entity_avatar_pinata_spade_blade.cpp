// entity_avatar_pinata_spade_blade, native: the look of the spade's blade in the area modes: sixteen cells coloured by
// the area's points and how much ground it covers, and the look the cursor draws the spade with.

#include <bit>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_spade/entity_avatar_pinata_spade_support.h"

namespace detip::native::entity {

using namespace spade;

namespace {

// The cells of a blade, and the fill that keeps the lit cells as they are (0x82161490: -123.45).
constexpr int32_t kBladeCells = 16;
constexpr int32_t kBladeCellPairs = 8;
constexpr float kBladeCellsF = 16.0f;                              // 0x8200843C
constexpr float kBladeKeep = std::bit_cast<float>(0xC2F6E666u);     // 0x82161490

// A 4 byte colour copied a byte at a time, as the original does.
void CopyColour(uint8_t (&dst)[4], const uint8_t (&src)[4]) {
  for (uint32_t i = 0; i < 4; ++i) {
    dst[i] = src[i];
  }
}

// The cursor area's point count.
int32_t AreaPointCount(cursor::cursorInst_s* cursor) {
  return static_cast<int32_t>(cursor::cursorAreaGetVertexCount(cursor::cursorInstGetArea(cursor)));
}

}  // namespace

// entityAvatarPinataSpadeInitBlade(spade) (name proposed): the blade's look from the cursor tool's, its three colours
// (the tool's own and its first even cell's, and the fixed one of the area's points), and its cells drawn from the
// cursor area's ground at the target (at most 1).
void entityAvatarPinataSpadeInitBlade(avatarInst_s* spade) {
  entityAvatarPinataSpadeInst_s* part = Spade(spade);
  cursor::cursorAppearance_s& blade = part->blade;
  cursor::cursorToolGetDefaultAppearance(cursor::cursorInstGetTool(part->parentCursor), spade, &blade);
  blade.unknown_28 = 0u;
  blade.pondHoleReach = blade.seedHoleRadius;
  blade.unknown_54 = 0u;
  blade.unknown_58 = 0u;
  part->bladeLit = 0;
  part->bladeCount = 0;
  part->colourRest[0] = blade.oddCells[0][0];
  CopyColour(part->colourLit, blade.evenCells[0]);
  CopyColour(part->colourFirst, kSpadeBladeFirstColour);
  part->colourRest[1] = blade.oddCells[0][1];
  part->colourRest[2] = blade.oddCells[0][2];
  part->colourRest[3] = blade.oddCells[0][3];
  uint32_t measured = 0;
  const float fill = BladeFill(cursor::cursorAreaGetSize(cursor::cursorInstGetArea(part->parentCursor), &part->targetPos, &measured));
  part->bladeReady = 1;
  entityAvatarPinataSpadeUpdateBlade(spade, fill, 1u);
}
DETIP_NATIVE(sub_8236C9A0, entityAvatarPinataSpadeInitBlade);

// entityAvatarPinataSpadeUpdateBlade(spade, fill, force) (name proposed): the blade's 16 cells coloured: as many as the
// area has points in the points' colour, then the lit ones (fill times 16, or as before) and the rest; skipped when
// nothing changed unless forced. A blade not set up yet is set up instead. Returns whether it drew.
uint32_t entityAvatarPinataSpadeUpdateBlade(avatarInst_s* spade, float fill, uint32_t force) {
  entityAvatarPinataSpadeInst_s* part = Spade(spade);
  if (part->bladeReady == 0) {
    entityAvatarPinataSpadeInitBlade(spade);
    return 1;
  }
  int32_t lit;
  if (fill == kBladeKeep) {
    lit = part->bladeLit;
  } else {
    lit = fpu::ConvertToInt32TowardZero(static_cast<double>(fill * kBladeCellsF));
  }
  const int32_t count = AreaPointCount(part->parentCursor);
  if (lit == part->bladeLit && count == part->bladeCount && force == 0) {
    return 0;
  }
  auto colourOf = [&](int32_t cell) -> const uint8_t(&)[4] {
    if (cell < count) {
      return part->colourFirst;
    }
    return cell < lit ? part->colourLit : part->colourRest;
  };
  static_assert(kBladeCellPairs * 2 == kBladeCells);
  for (int32_t pair = 0; pair < kBladeCellPairs; ++pair) {
    CopyColour(part->blade.evenCells[pair], colourOf(pair * 2));
    CopyColour(part->blade.oddCells[pair], colourOf(pair * 2 + 1));
  }
  part->bladeLit = lit;
  part->bladeCount = count;
  return 1;
}
DETIP_NATIVE(sub_8236CA80, entityAvatarPinataSpadeUpdateBlade);

// entityAvatarPinataSpadeGetBladeProperties(spade, out): the look the cursor draws the spade with: in the area modes
// (16 and 29) the blade (set up on the first call, copied unless out is it); otherwise the cursor tool's with the seed
// hole's radius and the pond hole's reach. Returns 0 without a cursor, else 1.
uint32_t entityAvatarPinataSpadeGetBladeProperties(avatarInst_s* spade, cursor::cursorAppearance_s* out) {
  entityAvatarPinataSpadeInst_s* part = Spade(spade);
  const int32_t mode = part->mode;
  if (mode == kSpadeModeArea || mode == kSpadeModeAreaSeedDig) {
    if (part->bladeReady == 0) {
      entityAvatarPinataSpadeInitBlade(spade);
    }
    *out = part->blade;
    return 1;
  }
  cursor::cursorInst_s* cursor = part->parentCursor;
  if (cursor == nullptr) {
    return 0;
  }
  cursor::cursorToolGetDefaultAppearance(cursor::cursorInstGetTool(cursor), spade, out);
  out->seedHoleRadius = part->seedHole.radius;
  out->pondHoleReach = part->pondHole.growth + part->pondHole.radius;
  return 1;
}
DETIP_NATIVE(sub_8236D0D0, entityAvatarPinataSpadeGetBladeProperties);

}  // namespace detip::native::entity
