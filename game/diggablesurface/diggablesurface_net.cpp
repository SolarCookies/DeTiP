// diggablesurface_net, native: the ground kept in step between the boxes of a session: the net pack table, the row
// sync a joining box gets the garden by (pack, unpack, and the tick that writes the rows), the single edits (a dig, a
// grass brush, a sand or snow brush, a plant field cell, an avatar's mold) and the units of changes waiting to be
// applied.

#include <bit>
#include <cstdint>

#include "core/native.h"
#include "game/app/app_access.h"
#include "game/avatar/avatar_types.h"
#include "game/db/db_types.h"
#include "game/diggablesurface/diggablesurface.h"
#include "game/diggablesurface/diggablesurface_net.h"
#include "game/diggablesurface/diggablesurface_net_pending.h"
#include "game/diggablesurface/diggablesurface_support.h"
#include "game/ds/ds_types.h"
#include "game/game/game.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ml/ml_net/ml_net.h"
#include "game/modding/packets/ground_layer.h"
#include "game/net/net_pack.h"
#include "game/obj/obj_types.h"
#include "game/pinatajuice/pinatajuice_netsync_support.h"

namespace detip::native::diggablesurface {

using namespace constant;

namespace {

// How many units follow the list's first holder (the head, or the link its prev links end at), as the tick counts them
// before it starts.
uint32_t CountUnits(diggablesurfaceInst_s* surface) {
  diggablesurfaceNetLink_s* holder = &surface->netUnits;
  for (diggablesurfaceNetLink_s* prev = holder->prev; prev != nullptr; prev = prev->prev) {
    holder = prev;
  }
  uint32_t count = 0;
  for (const diggablesurfaceNetLink_s* unit = holder->next; unit != nullptr; unit = unit->next) {
    ++count;
  }
  return count;
}

// A unit's link is its first member.
diggablesurfaceNetUnit_s* UnitOf(diggablesurfaceNetLink_s* link) {
  return reinterpret_cast<diggablesurfaceNetUnit_s*>(link);
}

// A row unit written into the fields: per cell its height and plant word, every layer cleared and then the cell's
// kind's layer set to its value. Mud and the snow area are not touched.
void ApplyRowUnit(diggablesurfaceInst_s* surface, const diggablesurfaceNetRow_s& row) {
  diggableSurfaceField_s& field = surface->field;
  for (uint32_t column = 0; column < static_cast<uint32_t>(kVertices); ++column) {
    const diggablesurfaceNetCell_s& cell = row.cells[column];
    const uint32_t index = row.row * static_cast<uint32_t>(kVertices) + column;
    field.heightField[index] = cell.height;
    field.plantField[index] = cell.plant;
    field.grassLengthField[index] = 0.0f;
    field.longGrassLengthField[index] = 0.0f;
    field.driedGroundField[index] = 0.0f;
    field.sandField[index] = 0.0f;
    field.snowField[index] = 0.0f;
    switch (cell.kind) {
      case diggablesurfaceNetKind_Grass:
        field.grassLengthField[index] = cell.value;
        break;
      case diggablesurfaceNetKind_Dried:
        field.driedGroundField[index] = cell.value;
        break;
      case diggablesurfaceNetKind_LongGrass:
        field.longGrassLengthField[index] = cell.value;
        break;
      case diggablesurfaceNetKind_GrassAndLongGrass:
        field.grassLengthField[index] = cell.value;
        field.longGrassLengthField[index] = cell.value2;
        break;
      case diggablesurfaceNetKind_Snow:
        field.snowField[index] = cell.value;
        break;
      case diggablesurfaceNetKind_Sand:
        field.sandField[index] = cell.value;
        break;
      default:
        break;
    }
  }
}

// A float clamped to 0..1 the way the row sync sends a layer: below 0 gives 0, above 1 gives 1, a NaN stays.
float ClampUnit(float value) {
  if (value < 0.0f) {
    return 0.0f;
  }
  if (value > 1.0f) {
    return 1.0f;
  }
  return value;
}

}  // namespace

// diggablesurfaceNetTick(surface): the net units received since the last update applied in list order, then the list
// emptied. A row unit writes its row of heights and plant words and sets one layer per cell by the cell's kind (grass,
// long grass, dried ground, sand and snow cleared first; mud left alone); a dig or grass unit (no retail code queues
// one) applies its brush. After any row the buffers are rebuilt and the mud generated again; with any units at all the
// A* graph is updated over the whole surface.
void diggablesurfaceNetTick(diggablesurfaceInst_s* surface) {
  if (CountUnits(surface) == 0) {
    return;
  }
  bool rowsApplied = false;
  for (diggablesurfaceNetLink_s* link = surface->netUnits.next; link != nullptr; link = link->next) {
    const diggablesurfaceNetUnit_s* unit = UnitOf(link);
    if (unit->type == diggablesurfaceNetUnitType_Row) {
      ApplyRowUnit(surface, unit->row);
      rowsApplied = true;
    } else if (unit->type == diggablesurfaceNetUnitType_Dig) {
      const diggablesurfaceNetDig_s& dig = unit->dig;
      diggablesurfaceDigApplyRemoteBrush(surface, dig.x, dig.z, dig.radius, dig.height, dig.depth, dig.mode, dig.smooth, dig.flag);
    } else if (unit->type == diggablesurfaceNetUnitType_Grass) {
      const diggablesurfaceNetGrass_s& grass = unit->grass;
      meApplyGrassBrush(surface, grass.x, grass.z, grass.radius, grass.mode, 0, 1, 0);
      surface->tagCountCacheInvalid = 1;
    }
  }
  meDiggableSurfaceNetClearList(surface);
  if (rowsApplied) {
    diggablesurfaceNetRebuildAfterRows(surface);
  }
  const float half = surface->width * 0.5f;
  mlVec max{half, kBoxTop, half};
  mlVec min{-half, kBoxBottom, -half};
  diggablesurfaceAStarUpdateXZBox(surface, &min, &max, 1, 1);
}
DETIP_NATIVE(sub_823020D0, diggablesurfaceNetTick);

// diggablesurfaceNetRebuildAfterRows(surface) (name proposed): after the tick wrote rows, the attribute texture's dirty
// rectangle set to the whole surface (and marked unset), the fin buffers built again, every field uploaded into the
// current texture pair, the pair swapped, the snow area and the tag counts marked for rebuilding, and the mud field
// generated again at every vertex from the new heights.
void diggablesurfaceNetRebuildAfterRows(diggablesurfaceInst_s* surface) {
  modding::packets::ForgetLayer(surface);  // native only: the rows do not say whose ground they bring
  diggablesurfaceRect_s& rect = surface->dirtyRect;
  rect.minX = 0;
  rect.minZ = 0;
  surface->dirtyRectSet = 0;
  rect.maxX = kLastVertex;
  rect.maxZ = kLastVertex;
  diggableSurfaceBuildFinBuffers(surface);
  diggableSurfaceUploadFields(surface, 1, 1, 1, 0, surface->fieldTexturePair);
  diggableSurfaceSwapBuffers(surface);
  surface->snowAreaFieldDirty = 1;
  surface->tagCountCacheInvalid = 1;
  for (int32_t row = 0; row < kVertices; ++row) {
    for (int32_t column = 0; column < kVertices; ++column) {
      diggableSurfaceGenerateMud(surface, row, column);
    }
  }
}
DETIP_NATIVE(sub_82302478, diggablesurfaceNetRebuildAfterRows);

// meDiggableSurfaceNetCreateNewUnit(surface, unitPtr): a new empty unit, linked in after the link the head's prev links
// end at (the head itself, whose prev nothing sets), so the newest unit comes first; into *unitPtr.
void meDiggableSurfaceNetCreateNewUnit(diggablesurfaceInst_s* surface, diggablesurfaceNetUnit_s** unitPtr) {
  auto* unit = static_cast<diggablesurfaceNetUnit_s*>(gl::glMemAlloc(sizeof(diggablesurfaceNetUnit_s)));
  *unitPtr = unit;
  unit->type = diggablesurfaceNetUnitType_Row;
  unit->link.prev = nullptr;
  unit->link.next = nullptr;
  diggablesurfaceNetLink_s* node = &surface->netUnits;
  while (node->prev != nullptr) {
    node = node->prev;
  }
  diggablesurfaceNetLink_s* after = node->next;
  node->next = &unit->link;
  unit->link.prev = node;
  unit->link.next = after;
  if (after != nullptr) {
    after->prev = &unit->link;
  }
}
DETIP_NATIVE(sub_82304280, meDiggableSurfaceNetCreateNewUnit);

// meDiggableSurfaceNetClearList(surface): every unit after the head unlinked and freed.
void meDiggableSurfaceNetClearList(diggablesurfaceInst_s* surface) {
  for (diggablesurfaceNetLink_s* link = surface->netUnits.next; link != nullptr; link = surface->netUnits.next) {
    if (link->prev != nullptr) {
      link->prev->next = link->next;
    }
    if (link->next != nullptr) {
      link->next->prev = link->prev;
    }
    link->prev = nullptr;
    link->next = nullptr;
    gl::glMemFree(UnitOf(link));
  }
}
DETIP_NATIVE(sub_82304318, meDiggableSurfaceNetClearList);

// meDiggablesurfaceInstIncrementRowsAndColumns(surface, row, column, kind, value): the kind of a cell for the row sync
// and its layer value: the first of grass (1), dried ground (2), sand (6) and snow (5) above 0, its value clamped to
// 0..1; kind 0 and value 0 when none is.
void meDiggablesurfaceInstIncrementRowsAndColumns(const diggablesurfaceInst_s* surface, uint32_t row, uint32_t column, uint32_t* kind, float* value) {
  struct Layer {
    const float* field;
    uint32_t kind;
  };
  const diggableSurfaceField_s& field = surface->field;
  const Layer layers[] = {
      {field.grassLengthField, diggablesurfaceNetKind_Grass},
      {field.driedGroundField, diggablesurfaceNetKind_Dried},
      {field.sandField, diggablesurfaceNetKind_Sand},
      {field.snowField, diggablesurfaceNetKind_Snow},
  };
  const uint32_t cell = row * static_cast<uint32_t>(kVertices) + column;
  for (const Layer& layer : layers) {
    if (!(layer.field[cell] > 0.0f)) {
      continue;
    }
    *kind = layer.kind;
    *value = ClampUnit(layer.field[cell]);  // read again after the kind is stored, as the original does
    return;
  }
  *kind = diggablesurfaceNetKind_Bare;
  *value = 0.0f;
}
DETIP_NATIVE(sub_823043A0, meDiggablesurfaceInstIncrementRowsAndColumns);

namespace {

using pinatajuice::netsync::EntryBits;

diggablesurfaceNetPacks_s g_netPacks;

// The pack entries, read from the retail data (each table's address beside it).
constexpr net::netPackEntry_s kDigEntries[] = {  // 0x82BD9E80
    net::FloatEntry(10, 0.0f, 200.5f), net::FloatEntry(9, 0.0f, 25.0f), net::FloatEntry(9, 0.0f, 25.0f), net::U32Entry(0u, 5u),
    net::U32Entry(0u, 1u),             net::U32Entry(0u, 1u),           net::BinaryEntry(30),
};
constexpr net::netPackEntry_s kBrushEntries[] = {net::FloatEntry(14, 0.0f, 200.5f), net::U32Entry(0u, 5u)};  // 0x82BDA020
constexpr net::netPackEntry_s kGrassExtraEntries[] = {net::U32Entry(0u, 15u)};                              // 0x82BD9E4C
constexpr net::netPackEntry_s kRowEntries[] = {net::U32Entry(0u, 129u)};                                    // 0x82BDA124
constexpr net::netPackEntry_s kKindEntries[] = {net::U32Entry(0u, 7u)};                                     // 0x82BD9FEC
constexpr net::netPackEntry_s kHeightEntries[] = {net::FloatEntry(8, -31.0f, 41.0f)};                      // 0x82BDA088
constexpr net::netPackEntry_s kPlantEntries[] = {net::U32Entry(0u, 31u)};                                   // 0x82BDA0BC
constexpr net::netPackEntry_s kLayerEntries[] = {net::FloatEntry(4, 0.0f, 1.0f)};                          // 0x82BDA0F0
constexpr net::netPackEntry_s kPlantUpdateEntries[] = {net::U32Entry(0u, 129u), net::U32Entry(0u, 129u), net::U32Entry(0u, 31u)};  // 0x82BDA158

// The pinata packs the ground uses (byte offsets into the pinata pack workspace): one flag, a message part's length
// in bits and a run's length (0 to 31).
constexpr uint32_t kLengthPack = 0x1C0;
constexpr uint32_t kCountPack = 0x1F0;

// The dig pack's entry whose bits hold the position, and what an x and z position takes without full precision.
constexpr uint32_t kDigPositionEntry = 6;
constexpr uint32_t kPositionXZBits = 30;

// The longest run the row sync builds; the value a run table starts with (no cell matches it) and the kind before
// none.
constexpr int32_t kMaxRunLength = 31;
constexpr float kNoLastValue = -100.0f;  // 0x8215C71C
constexpr int32_t kNoLastKind = -1;

// The plant field and mold messages: their ids and properties.
constexpr uint32_t kMsgPlantUpdate = 72;
constexpr uint32_t kMsgMold = 67;
constexpr uint32_t kMsgProperties = 6;
constexpr uint32_t kErrorAvatarUnknown = 0x140A05;

// The scene control type of the background that owns the garden's surface, and the scene state that is active.
constexpr uint32_t kDefIdSurfaceOwner = 23;
constexpr int32_t kSceneStateActive = 1;

const net::netPackInst_s* BoolPack() {
  return net::netPackPinataGetPack(net::kPinataPackBool);
}

// One run table of the row sync through its words, as the original reaches it: the length after the last of 129 runs
// is repeats[0].
class RunTable {
 public:
  explicit RunTable(diggablesurfaceNetRuns_s* runs) : words_(reinterpret_cast<uint32_t*>(runs)) {}

  int32_t Length(int32_t run) const { return static_cast<int32_t>(words_[run]); }
  void SetLength(int32_t run, int32_t length) const { words_[run] = static_cast<uint32_t>(length); }
  uint32_t Repeats(int32_t run) const { return words_[run + kVertices]; }
  void SetRepeats(int32_t run, uint32_t repeats) const { words_[run + kVertices] = repeats; }
  int32_t Current() const { return static_cast<int32_t>(words_[kCurrent]); }
  void SetCurrent(int32_t run) const { words_[kCurrent] = static_cast<uint32_t>(run); }
  float Last() const { return std::bit_cast<float>(words_[kLast]); }
  void SetLast(float value) const { words_[kLast] = std::bit_cast<uint32_t>(value); }
  int32_t LastKind() const { return static_cast<int32_t>(words_[kLastKind]); }
  void SetLastKind(int32_t kind) const { words_[kLastKind] = static_cast<uint32_t>(kind); }
  uint32_t Repeating() const { return words_[kRepeating]; }
  void SetRepeating(uint32_t repeating) const { words_[kRepeating] = repeating; }

 private:
  static constexpr uint32_t kCurrent = offsetof(diggablesurfaceNetRuns_s, current) / 4;
  static constexpr uint32_t kLast = offsetof(diggablesurfaceNetRuns_s, last) / 4;
  static constexpr uint32_t kLastKind = offsetof(diggablesurfaceNetRuns_s, lastKind) / 4;
  static constexpr uint32_t kRepeating = offsetof(diggablesurfaceNetRuns_s, repeating) / 4;

  uint32_t* words_;
};

// A run table emptied for a new field: no runs, none repeating, no value before.
void ResetRuns(const RunTable& runs) {
  runs.SetRepeats(0, 0u);
  runs.SetRepeating(0u);
  runs.SetCurrent(0);
  runs.SetLength(0, 0);
  runs.SetLast(kNoLastValue);
  runs.SetLastKind(kNoLastKind);
}

// One cell added to its field's runs, as the pack's run finder does it. `differs` says whether the cell's value is not
// the one before. The run being built grows by the cell, except that a cell matching its neighbour ends a literal run of
// more than one, and a cell that does not ends a repeating run; a run that reaches 31 cells or the last cell is closed
// with the cell in it, and the next starts empty with no value before. Returns true once the run holding the last cell
// is closed.
bool AddCellToRuns(const RunTable& runs, bool differs, int32_t column) {
  const bool repeating = runs.Repeating() != 0;
  bool close = false;
  if (!differs) {
    if (!repeating) {
      if (runs.Length(runs.Current()) > 1) {
        close = true;
      } else {
        runs.SetRepeating(1u);
      }
    }
  } else {
    close = repeating;
  }
  bool full = false;
  if (!close) {
    runs.SetLength(runs.Current(), runs.Length(runs.Current()) + 1);
    if (runs.Length(runs.Current()) != kMaxRunLength && column != kLastVertex) {
      return false;
    }
    full = true;
  }
  runs.SetRepeats(runs.Current(), runs.Repeating());
  const int32_t next = runs.Current() + 1;
  runs.SetRepeating(0u);
  runs.SetCurrent(next);
  runs.SetLength(next, full ? 0 : 1);
  if (full) {
    runs.SetLast(kNoLastValue);
    runs.SetLastKind(kNoLastKind);
  }
  return column == kLastVertex;
}

// The runs of one field found over the 129 cells of the row; `differs(column)` reads the cell, says whether it is not
// the one before and stores it as the one before.
template <typename Differs>
void FindRuns(const RunTable& runs, Differs differs) {
  ResetRuns(runs);
  for (int32_t column = 0;; ++column) {
    if (AddCellToRuns(runs, differs(column), column)) {
      return;
    }
  }
}

// The runs of one field written after each other: per run its repeat flag (the bool pack) and its length (the count
// pack), then the run's one value or each of its values; `packCell(cell)` packs the value of a cell.
template <typename PackCell>
void PackRuns(const RunTable& runs, uint8_t* buffer, uint32_t& offset, PackCell packCell) {
  const net::netPackInst_s* countPack = net::netPackPinataGetPack(kCountPack);
  uint32_t cell = 0;
  for (int32_t run = 0; runs.Length(run) != 0; ++run) {
    uint32_t value = runs.Repeats(run) != 0 ? 1u : 0u;
    net::netPackInstCompressTo(BoolPack(), buffer, &value, 0u, offset);
    value = static_cast<uint32_t>(runs.Length(run));
    offset += EntryBits(BoolPack());
    net::netPackInstCompressTo(countPack, buffer, &value, 0u, offset);
    offset += countPack->sizeInBits;
    if (runs.Repeats(run) != 0) {
      packCell(cell);
      cell += static_cast<uint32_t>(runs.Length(run));
    } else {
      for (int32_t n = 0; n < runs.Length(run); ++n) {
        packCell(cell);
        ++cell;
      }
    }
  }
}

// One run's flag and length read.
void UnpackRunHeader(const uint8_t* buffer, uint32_t& offset, uint32_t* flag, uint32_t* length) {
  const net::netPackInst_s* countPack = net::netPackPinataGetPack(kCountPack);
  net::netPackInstCompressFrom(BoolPack(), buffer, flag, 0u, offset);
  offset += EntryBits(BoolPack());
  net::netPackInstCompressFrom(countPack, buffer, length, 0u, offset);
  offset += countPack->sizeInBits;
}

// The garden's diggable surface: the first background of the garden's scene when it is a scene control of type 23,
// null when any step is missing.
diggablesurfaceInst_s* GardenSurface() {
  garden::gardenMain_s* garden = garden::gardenMainGetGarden();
  if (garden == nullptr) {
    return nullptr;
  }
  const avatar::avatarInst_s* background = app::appSceneGetFirstBackground(garden::gardenMainGetScene(garden));
  if (background == nullptr || background->objectInstance.defId != kDefIdSurfaceOwner) {
    return nullptr;
  }
  return avatar::avatarInstGetDiggableSurface(background);
}

}  // namespace

diggablesurfaceNetPacks_s* diggablesurfaceNetGetPacks() {
  return &g_netPacks;
}

// diggablesurfaceNetInitDataTable(): the nine packs of the surface's net table set up over their entries.
void diggablesurfaceNetInitDataTable() {
  net::netPackInstInit(&g_netPacks.dig, kDigEntries);
  net::netPackInstInit(&g_netPacks.brush, kBrushEntries);
  net::netPackInstInit(&g_netPacks.grassExtra, kGrassExtraEntries);
  net::netPackInstInit(&g_netPacks.row, kRowEntries);
  net::netPackInstInit(&g_netPacks.kind, kKindEntries);
  net::netPackInstInit(&g_netPacks.height, kHeightEntries);
  net::netPackInstInit(&g_netPacks.plant, kPlantEntries);
  net::netPackInstInit(&g_netPacks.layer, kLayerEntries);
  net::netPackInstInit(&g_netPacks.plantUpdate, kPlantUpdateEntries);
}
DETIP_NATIVE(sub_82301EC8, diggablesurfaceNetInitDataTable);

// diggablesurfaceNetPack(surface, buffer, bit, row, findRuns, scratch): one row of the ground packed into buffer at
// *bit for a joining box, and *bit moved past it. The row number (0..129), then room for the part's length in bits
// (written last, from where the row number ends), then four run length coded fields: the heights (8 bits each,
// -31..41), the cell kinds with their layer value (3 bits and 4 bits, from meDiggablesurfaceInstIncrementRowsAndColumns),
// the long grass lengths (4 bits, clamped to 0..1) and the plant words (5 bits). Each run is a flag (repeats one value)
// and a length (1..31) followed by its values. With findRuns the four run tables in scratch (4192 bytes, cleared by the
// caller) are worked out first; without it the ones from the call before are used again. The mud, the snow area and
// the exclusion grid are not sent.
void diggablesurfaceNetPack(diggablesurfaceInst_s* surface, uint8_t* buffer, uint32_t* bit, uint32_t row, uint32_t findRuns, uint8_t* scratch) {
  uint32_t& offset = *bit;
  const net::netPackInst_s* lengthPack = net::netPackPinataGetPack(kLengthPack);
  net::netPackInstCompressTo(&g_netPacks.row, buffer, &row, 0u, offset);
  const uint32_t lengthAt = offset + g_netPacks.row.sizeInBits;
  offset = lengthAt + lengthPack->sizeInBits;
  diggablesurfaceNetRuns_s* tables = reinterpret_cast<diggablesurfaceNetRuns_s*>(scratch);
  const RunTable heights(&tables[0]);
  const RunTable kinds(&tables[1]);
  const RunTable longGrass(&tables[2]);
  const RunTable plants(&tables[3]);
  diggableSurfaceField_s& field = surface->field;
  const uint32_t rowStart = row * static_cast<uint32_t>(kVertices);
  uint32_t kind = 0;
  float value = 0.0f;
  if (findRuns != 0) {
    FindRuns(heights, [&](int32_t column) {
      const float height = field.heightField[rowStart + static_cast<uint32_t>(column)];
      const bool differs = !(height == heights.Last());
      heights.SetLast(height);
      return differs;
    });
    FindRuns(kinds, [&](int32_t column) {
      meDiggablesurfaceInstIncrementRowsAndColumns(surface, row, static_cast<uint32_t>(column), &kind, &value);
      const int32_t cellKind = static_cast<int32_t>(kind);
      bool differs = static_cast<uint32_t>(kinds.LastKind()) - static_cast<uint32_t>(cellKind) != 0;
      if (!differs) {
        differs = !(kinds.Last() == value);
      }
      kinds.SetLast(value);
      kinds.SetLastKind(cellKind);
      return differs;
    });
    FindRuns(longGrass, [&](int32_t column) {
      const float length = field.longGrassLengthField[rowStart + static_cast<uint32_t>(column)];
      const bool differs = !(length == longGrass.Last());
      longGrass.SetLast(length);
      return differs;
    });
    FindRuns(plants, [&](int32_t column) {
      const uint32_t plant = field.plantField[rowStart + static_cast<uint32_t>(column)];
      const float asFloat = static_cast<float>(plant);
      const bool differs = !(asFloat == plants.Last());
      plants.SetLast(asFloat);
      return differs;
    });
  }
  PackRuns(heights, buffer, offset, [&](uint32_t cell) {
    net::netPackInstCompressTo(&g_netPacks.height, buffer, &field.heightField[rowStart + cell], 0u, offset);
    offset += g_netPacks.height.sizeInBits;
  });
  PackRuns(kinds, buffer, offset, [&](uint32_t cell) {
    meDiggablesurfaceInstIncrementRowsAndColumns(surface, row, cell, &kind, &value);
    net::netPackInstCompressTo(&g_netPacks.kind, buffer, &kind, 0u, offset);
    offset += g_netPacks.kind.sizeInBits;
    net::netPackInstCompressTo(&g_netPacks.layer, buffer, &value, 0u, offset);
    offset += g_netPacks.layer.sizeInBits;
  });
  PackRuns(longGrass, buffer, offset, [&](uint32_t cell) {
    value = ClampUnit(field.longGrassLengthField[rowStart + cell]);
    net::netPackInstCompressTo(&g_netPacks.layer, buffer, &value, 0u, offset);
    offset += g_netPacks.layer.sizeInBits;
  });
  PackRuns(plants, buffer, offset, [&](uint32_t cell) {
    net::netPackInstCompressTo(&g_netPacks.plant, buffer, &field.plantField[rowStart + cell], 0u, offset);
    offset += g_netPacks.plant.sizeInBits;
  });
  const uint32_t length = offset - lengthAt;
  net::netPackInstCompressTo(lengthPack, buffer, &length, 0u, lengthAt);
}
DETIP_NATIVE(sub_82302558, diggablesurfaceNetPack);

// diggablesurfaceNetUnpack(surface, buffer, bit, unused, more, receivedRows): one row part of the row sync read from
// buffer at *bit, *bit moved past it and *more set to the flag after it (another row follows). A row already set in the
// receivedRows bit array is stepped over by its length; any other becomes a new row unit for the tick, its cells filled
// from the four fields as diggablesurfaceNetPack wrote them (a grass cell with long grass becomes kind 4). Returns the
// row. (The original reads into frame words it does not clear first; they are cleared here.)
uint32_t diggablesurfaceNetUnpack(diggablesurfaceInst_s* surface, const uint8_t* buffer, uint32_t* bit, [[maybe_unused]] uint32_t unused, uint32_t* more, ds::dsBitArray_s* receivedRows) {
  uint32_t& offset = *bit;
  const net::netPackInst_s* lengthPack = net::netPackPinataGetPack(kLengthPack);
  uint32_t row = 0;
  uint32_t length = 0;
  uint32_t flag = 0;
  net::netPackInstCompressFrom(&g_netPacks.row, buffer, &row, 0u, offset);
  offset += g_netPacks.row.sizeInBits;
  net::netPackInstCompressFrom(lengthPack, buffer, &length, 0u, offset);
  const uint8_t rowBits = receivedRows->base[row >> 3];
  offset += lengthPack->sizeInBits;
  if ((rowBits & (1u << (row & 7u))) != 0) {
    offset += length;
  } else {
    diggablesurfaceNetUnit_s* unit = nullptr;
    meDiggableSurfaceNetCreateNewUnit(surface, &unit);
    unit->row.row = row;
    diggablesurfaceNetCell_s* cells = unit->row.cells;
    for (uint32_t column = 0; column < static_cast<uint32_t>(kVertices);) {
      UnpackRunHeader(buffer, offset, &flag, &length);
      if (flag != 0) {
        float height = 0.0f;
        net::netPackInstCompressFrom(&g_netPacks.height, buffer, &height, 0u, offset);
        const uint32_t end = length + column;
        offset += g_netPacks.height.sizeInBits;
        for (uint32_t cell = column; cell < end; ++cell) {
          cells[cell].height = height;
        }
        column = end;
      } else {
        const uint32_t first = column;
        column += length;
        for (uint32_t n = 0; n < length; ++n) {
          net::netPackInstCompressFrom(&g_netPacks.height, buffer, &cells[first + n].height, 0u, offset);
          offset += g_netPacks.height.sizeInBits;
        }
      }
    }
    for (uint32_t column = 0; column < static_cast<uint32_t>(kVertices);) {
      UnpackRunHeader(buffer, offset, &flag, &length);
      if (flag != 0) {
        uint32_t kind = 0;
        float layerValue = 0.0f;
        net::netPackInstCompressFrom(&g_netPacks.kind, buffer, &kind, 0u, offset);
        offset += g_netPacks.kind.sizeInBits;
        net::netPackInstCompressFrom(&g_netPacks.layer, buffer, &layerValue, 0u, offset);
        const uint32_t end = length + column;
        offset += g_netPacks.layer.sizeInBits;
        for (uint32_t cell = column; cell < end; ++cell) {
          cells[cell].kind = kind;
          cells[cell].value = layerValue;
        }
        column = end;
      } else {
        const uint32_t first = column;
        column += length;
        for (uint32_t n = 0; n < length; ++n) {
          net::netPackInstCompressFrom(&g_netPacks.kind, buffer, &cells[first + n].kind, 0u, offset);
          offset += g_netPacks.kind.sizeInBits;
          net::netPackInstCompressFrom(&g_netPacks.layer, buffer, &cells[first + n].value, 0u, offset);
          offset += g_netPacks.layer.sizeInBits;
        }
      }
    }
    const auto addLongGrass = [](diggablesurfaceNetCell_s& cell, float grassLength) {
      if (grassLength > 0.0f && cell.kind == diggablesurfaceNetKind_Grass) {
        cell.kind = diggablesurfaceNetKind_GrassAndLongGrass;
      }
    };
    for (uint32_t column = 0; column < static_cast<uint32_t>(kVertices);) {
      UnpackRunHeader(buffer, offset, &flag, &length);
      if (flag != 0) {
        float grassLength = 0.0f;
        net::netPackInstCompressFrom(&g_netPacks.layer, buffer, &grassLength, 0u, offset);
        const uint32_t end = length + column;
        offset += g_netPacks.layer.sizeInBits;
        for (uint32_t cell = column; cell < end; ++cell) {
          cells[cell].value2 = grassLength;
          addLongGrass(cells[cell], grassLength);
        }
        column = end;
      } else {
        const uint32_t first = column;
        column += length;
        for (uint32_t n = 0; n < length; ++n) {
          diggablesurfaceNetCell_s& cell = cells[first + n];
          net::netPackInstCompressFrom(&g_netPacks.layer, buffer, &cell.value2, 0u, offset);
          offset += g_netPacks.layer.sizeInBits;
          addLongGrass(cell, cell.value2);
        }
      }
    }
    for (uint32_t column = 0; column < static_cast<uint32_t>(kVertices);) {
      UnpackRunHeader(buffer, offset, &flag, &length);
      if (flag != 0) {
        uint32_t plant = 0;
        net::netPackInstCompressFrom(&g_netPacks.plant, buffer, &plant, 0u, offset);
        const uint32_t end = length + column;
        offset += g_netPacks.plant.sizeInBits;
        for (uint32_t cell = column; cell < end; ++cell) {
          cells[cell].plant = plant;
        }
        column = end;
      } else {
        const uint32_t first = column;
        column += length;
        for (uint32_t n = 0; n < length; ++n) {
          uint32_t plant = 0;
          net::netPackInstCompressFrom(&g_netPacks.plant, buffer, &plant, 0u, offset);
          offset += g_netPacks.plant.sizeInBits;
          cells[first + n].plant = plant;
        }
      }
    }
  }
  net::netPackInstCompressFrom(BoolPack(), buffer, &flag, 0u, offset);
  *more = flag != 0 ? 1u : 0u;
  offset += EntryBits(BoolPack());
  return row;
}
DETIP_NATIVE(sub_823030C0, diggablesurfaceNetUnpack);

// diggablesurfaceNetDigTo(buffer, x, z, radius, height, depth, mode, smooth, flag): a dig brush packed for the other
// boxes: the three floats (0..200.5 in 10 bits, 0..25 in 9 bits, 0..25 in 9 bits) and three words (0..5, 0..1, 0..1)
// through the dig pack, then x and z as a position of the active scene. Returns the dig pack's bits.
uint32_t diggablesurfaceNetDigTo(void* buffer, float x, float z, float radius, float height, float depth, uint32_t mode, uint32_t smooth, uint32_t flag) {
  uint8_t* bytes = static_cast<uint8_t*>(buffer);
  const net::netPackInst_s* pack = &g_netPacks.dig;
  net::netPackInstCompressTo(pack, bytes, &radius, 0u, 0u);
  net::netPackInstCompressTo(pack, bytes, &height, 1u, 0u);
  net::netPackInstCompressTo(pack, bytes, &depth, 2u, 0u);
  net::netPackInstCompressTo(pack, bytes, &mode, 3u, 0u);
  net::netPackInstCompressTo(pack, bytes, &smooth, 4u, 0u);
  net::netPackInstCompressTo(pack, bytes, &flag, 5u, 0u);
  const ml::mlVec position{x, 0.0f, z};
  ml::mlNetPosXZCompressTo(bytes, &position, pack->firstEntry[kDigPositionEntry].indexInBits, app::appSceneGetSceneInState(kSceneStateActive), 0);
  return pack->sizeInBits;
}
DETIP_NATIVE(sub_82303748, diggablesurfaceNetDigTo);

// diggablesurfaceNetDigFrom(buffer, x, z, radius, height, depth, mode, smooth, flag): a dig brush unpacked into the out
// pointers, as diggablesurfaceNetDigTo packed it. Returns the dig pack's bits.
uint32_t diggablesurfaceNetDigFrom(const void* buffer, float* x, float* z, float* radius, float* height, float* depth, uint32_t* mode, uint32_t* smooth, uint32_t* flag) {
  const uint8_t* bytes = static_cast<const uint8_t*>(buffer);
  const net::netPackInst_s* pack = &g_netPacks.dig;
  net::netPackInstCompressFrom(pack, bytes, radius, 0u, 0u);
  net::netPackInstCompressFrom(pack, bytes, height, 1u, 0u);
  net::netPackInstCompressFrom(pack, bytes, depth, 2u, 0u);
  net::netPackInstCompressFrom(pack, bytes, mode, 3u, 0u);
  net::netPackInstCompressFrom(pack, bytes, smooth, 4u, 0u);
  net::netPackInstCompressFrom(pack, bytes, flag, 5u, 0u);
  ml::mlVec position{};
  ml::mlNetPosXZCompressFrom(bytes, &position, pack->firstEntry[kDigPositionEntry].indexInBits, app::appSceneGetSceneInState(kSceneStateActive), 0);
  *x = position.x;
  *z = position.z;
  return pack->sizeInBits;
}
DETIP_NATIVE(sub_823038A0, diggablesurfaceNetDigFrom);

// diggablesurfaceNetGrassTo(buffer, x, z, radius, mode, extra, flag): a grass brush packed for the other boxes: the
// radius (0..200.5 in 14 bits) and the mode (0..5), x and z as a position of the active scene, the extra word (0..15)
// and the flag. Returns the bits written.
uint32_t diggablesurfaceNetGrassTo(void* buffer, float x, float z, float radius, uint32_t mode, uint32_t extra, uint32_t flag) {
  uint8_t* bytes = static_cast<uint8_t*>(buffer);
  net::netPackInstCompressTo(&g_netPacks.brush, bytes, &radius, 0u, 0u);
  net::netPackInstCompressTo(&g_netPacks.brush, bytes, &mode, 1u, 0u);
  const ml::mlVec position{x, 0.0f, z};
  uint32_t at = g_netPacks.brush.sizeInBits;
  ml::mlNetPosXZCompressTo(bytes, &position, at, app::appSceneGetSceneInState(kSceneStateActive), 0);
  at += kPositionXZBits;
  net::netPackInstCompressTo(&g_netPacks.grassExtra, bytes, &extra, 0u, at);
  at += g_netPacks.grassExtra.sizeInBits;
  const uint32_t value = flag != 0 ? 1u : 0u;
  net::netPackInstCompressTo(BoolPack(), bytes, &value, 0u, at);
  return EntryBits(BoolPack()) + at;
}
DETIP_NATIVE(sub_823039C8, diggablesurfaceNetGrassTo);

// diggablesurfaceNetGrassFrom(buffer, x, z, radius, mode, extra, flag): a grass brush unpacked into the out pointers, as
// diggablesurfaceNetGrassTo packed it. Returns the bits read.
uint32_t diggablesurfaceNetGrassFrom(const void* buffer, float* x, float* z, float* radius, uint32_t* mode, uint32_t* extra, uint32_t* flag) {
  const uint8_t* bytes = static_cast<const uint8_t*>(buffer);
  net::netPackInstCompressFrom(&g_netPacks.brush, bytes, radius, 0u, 0u);
  net::netPackInstCompressFrom(&g_netPacks.brush, bytes, mode, 1u, 0u);
  uint32_t at = g_netPacks.brush.sizeInBits;
  ml::mlVec position{};
  ml::mlNetPosXZCompressFrom(bytes, &position, at, app::appSceneGetSceneInState(kSceneStateActive), 0);
  at += kPositionXZBits;
  *x = position.x;
  *z = position.z;
  net::netPackInstCompressFrom(&g_netPacks.grassExtra, bytes, extra, 0u, at);
  at += g_netPacks.grassExtra.sizeInBits;
  return net::netPackPinataCompressBoolFrom(bytes, flag, at) + at;
}
DETIP_NATIVE(sub_82303B08, diggablesurfaceNetGrassFrom);

// diggablesurfaceNetCompressSandOrSnowTo(buffer, position, radius, mode, flag): a sand or snow brush packed for the
// other boxes: the radius and mode through the brush pack, x and z of the position, and the flag. Returns the bits
// written.
uint32_t diggablesurfaceNetCompressSandOrSnowTo(void* buffer, const ml::mlVec* position, float radius, uint32_t mode, uint32_t flag) {
  uint8_t* bytes = static_cast<uint8_t*>(buffer);
  net::netPackInstCompressTo(&g_netPacks.brush, bytes, &radius, 0u, 0u);
  net::netPackInstCompressTo(&g_netPacks.brush, bytes, &mode, 1u, 0u);
  uint32_t at = g_netPacks.brush.sizeInBits;
  ml::mlNetPosXZCompressTo(bytes, position, at, app::appSceneGetSceneInState(kSceneStateActive), 0);
  at += kPositionXZBits;
  const uint32_t value = flag != 0 ? 1u : 0u;
  net::netPackInstCompressTo(BoolPack(), bytes, &value, 0u, at);
  return EntryBits(BoolPack()) + at;
}
DETIP_NATIVE(sub_82303C00, diggablesurfaceNetCompressSandOrSnowTo);

// diggablesurfaceNetSendPlantFieldUpdate(row, column, plant): one plant field cell sent to every member of the running
// session (message 72): its row, column and plant word.
void diggablesurfaceNetSendPlantFieldUpdate(int32_t row, int32_t column, uint32_t plant) {
  const uint32_t values[] = {static_cast<uint32_t>(row), static_cast<uint32_t>(column), plant};
  uint8_t* buffer = pinatajuice::netsync::GetDataBuffer(1u);
  for (uint32_t entry = 0; entry < 3; ++entry) {
    net::netPackInstCompressTo(&g_netPacks.plantUpdate, buffer, &values[entry], entry, 0u);
  }
  pinatajuice::netsync::SendToSessionMembers(kMsgPlantUpdate, buffer, g_netPacks.plantUpdate.sizeInBits, kMsgProperties);
  pinatajuice::netsync::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82303CF0, diggablesurfaceNetSendPlantFieldUpdate);

// diggableSurfaceNetHandlePlantFieldUpdate(msg, offset): a plant field cell received: unpacked and written into the
// garden surface's plant field (when the garden has one). (The original reads into frame words it does not clear
// first; they are cleared here.)
void diggableSurfaceNetHandlePlantFieldUpdate(const live::liveMsg_s* msg, uint32_t offset) {
  uint8_t* buffer = pinatajuice::netsync::UnpackLiveMsg(msg, offset);
  uint32_t values[3] = {};
  for (uint32_t entry = 0; entry < 3; ++entry) {
    net::netPackInstCompressFrom(&g_netPacks.plantUpdate, buffer, &values[entry], entry, 0u);
  }
  diggablesurfaceInst_s* surface = GardenSurface();
  if (surface != nullptr) {
    surface->field.plantField[values[0] * static_cast<uint32_t>(kVertices) + values[1]] = values[2];
  }
  pinatajuice::netsync::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82303E80, diggableSurfaceNetHandlePlantFieldUpdate);

// diggablesurfaceNetSendMold(avatar, flag) (name proposed): an avatar's mold of the ground (sent by
// diggablesurfaceInstApplyMoldGeometry) to every member of the running session (message 67): the avatar's game id and
// the flag.
void diggablesurfaceNetSendMold(avatar::avatarInst_s* avatar, uint32_t flag) {
  uint8_t* buffer = pinatajuice::netsync::GetDataBuffer(1u);
  net::netPackCommonAvatarTo(buffer, &avatar->objectInstance._id.complete, 0u, 1u);
  const uint32_t value = flag != 0 ? 1u : 0u;
  net::netPackInstCompressTo(BoolPack(), buffer, &value, 0u, net::kGameIdBits);
  pinatajuice::netsync::SendToSessionMembers(kMsgMold, buffer, EntryBits(BoolPack()) + net::kGameIdBits, kMsgProperties);
  pinatajuice::netsync::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82303FB8, diggablesurfaceNetSendMold);

// diggablesurfaceNetHandleMold(msg, offset) (name proposed): a mold received: the avatar found by its game id, and its
// model's mold geometry applied to the garden surface with the avatar's matrix and the flag. Returns 0x140A05 when the
// avatar is not known here, else 0. (The original reads into frame words it does not clear first; they are cleared
// here.)
uint32_t diggablesurfaceNetHandleMold(const live::liveMsg_s* msg, uint32_t offset) {
  uint32_t flag = 0;
  obj::gameIdComplete_s id{};
  uint8_t* buffer = pinatajuice::netsync::UnpackLiveMsg(msg, offset);
  net::netPackCommonAvatarFrom(buffer, &id, 0u, 1u);
  avatar::avatarInst_s* avatar = game::gameIdFindOwner(&id, 1u, 1u);
  net::netPackPinataCompressBoolFrom(buffer, &flag, net::kGameIdBits);
  pinatajuice::netsync::ReleaseDataBuffer(buffer);
  if (avatar == nullptr) {
    return kErrorAvatarUnknown;
  }
  diggablesurfaceInst_s* surface = GardenSurface();
  if (surface == nullptr) {
    return 0;
  }
  const db::dbModel_s* model = avatar->_model.model;
  if (model == nullptr) {
    return 0;
  }
  const auto* geometry = static_cast<const db::dbMoldGeometry_s*>(model->runtime->unit19.get());
  if (geometry == nullptr) {
    return 0;
  }
  diggablesurfaceInstApplyMoldGeometry(surface, geometry, &avatar->_mtx.basis, avatar, flag);
  return 0;
}
DETIP_NATIVE(sub_82304140, diggablesurfaceNetHandleMold);

}  // namespace detip::native::diggablesurface
