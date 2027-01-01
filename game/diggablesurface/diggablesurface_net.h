#pragma once

// diggablesurface_net, native: the diggable surface over the network (stage 1 game/diggablesurface/diggablesurface_net.cpp
// and diggablesurface_net.h): its pack table, the run tables of the row sync, and the functions that pack and unpack
// the ground, its brushes and its single cell edits, and send and handle the plant field and mold messages.
//
// The ground travels between boxes in two ways. Single edits (a dig, a grass brush, a sand or snow brush, a plant field
// cell, an avatar's mold) are packed by the To and Send functions and applied by the receiving box when the message
// arrives. A box joining a session gets the whole garden instead: the host sends it row by row
// (diggablesurfaceNetPack, run length coded), the joining box turns each row into a net unit (diggablesurfaceNetUnpack)
// and diggablesurfaceNetTick writes the queued rows into the fields on the next update.

#include <cstddef>
#include <cstdint>

#include "game/diggablesurface/diggablesurface_types.h"
#include "game/net/net_types.h"
#include "ml/ml_types.h"

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::ds {

struct dsBitArray_s;

}  // namespace detip::native::ds

namespace detip::native::live {

struct liveMsg_s;  // a received live message: the message bytes the handler unpacks from

}  // namespace detip::native::live

namespace detip::native::diggablesurface {

// The surface's net pack table (nine instances, 0x83DBD610 on the guest): the dig brush (7 entries: three floats, three
// words, 30 bits for x and z), a brush's radius and mode, the grass brush's extra word, a row number, a cell kind, a
// height, a plant word, a layer value, and the plant field update (row, column, plant word).
struct diggablesurfaceNetPacks_s {
  net::netPackInst_s dig;
  net::netPackInst_s brush;
  net::netPackInst_s grassExtra;
  net::netPackInst_s row;
  net::netPackInst_s kind;
  net::netPackInst_s height;
  net::netPackInst_s plant;
  net::netPackInst_s layer;
  net::netPackInst_s plantUpdate;
};

diggablesurfaceNetPacks_s* diggablesurfaceNetGetPacks();

// The run table of one row sync field (name proposed, 1048 bytes): diggablesurfaceNetPack's caller keeps four in a
// cleared block of 4192 bytes (heights, kinds, long grass, plants). A run is up to 31 cells that either repeat one value
// (sent once) or are sent one by one; a zero length ends the table. When a row has 129 runs the original reads the length
// after the last one from repeats[0], so the pack reaches the table through its words (diggablesurface_net.cpp).
struct diggablesurfaceNetRuns_s {
  int32_t length[kVertices];   // +0x000 the cells in each run
  uint32_t repeats[kVertices];  // +0x204 whether each run repeats one value
  int32_t current;              // +0x408 the run being built
  float last;                   // +0x40C the value of the cell before, -100 for none
  int32_t lastKind;             // +0x410 the kind of the cell before, -1 for none (the kind table only)
  uint32_t repeating;           // +0x414 whether the run being built repeats
};

inline constexpr uint32_t kNetRunTables = 4;

static_assert(sizeof(diggablesurfaceNetRuns_s) == 1048 && offsetof(diggablesurfaceNetRuns_s, current) == 0x408);

void diggablesurfaceNetInitDataTable();
void diggablesurfaceNetPack(diggablesurfaceInst_s* surface, uint8_t* buffer, uint32_t* bit, uint32_t row, uint32_t findRuns, uint8_t* scratch);
uint32_t diggablesurfaceNetUnpack(diggablesurfaceInst_s* surface, const uint8_t* buffer, uint32_t* bit, uint32_t unused, uint32_t* more, ds::dsBitArray_s* receivedRows);
uint32_t diggablesurfaceNetDigTo(void* buffer, float x, float z, float radius, float height, float depth, uint32_t mode, uint32_t smooth, uint32_t flag);
uint32_t diggablesurfaceNetDigFrom(const void* buffer, float* x, float* z, float* radius, float* height, float* depth, uint32_t* mode, uint32_t* smooth, uint32_t* flag);
uint32_t diggablesurfaceNetGrassTo(void* buffer, float x, float z, float radius, uint32_t mode, uint32_t extra, uint32_t flag);
uint32_t diggablesurfaceNetGrassFrom(const void* buffer, float* x, float* z, float* radius, uint32_t* mode, uint32_t* extra, uint32_t* flag);
uint32_t diggablesurfaceNetCompressSandOrSnowTo(void* buffer, const ml::mlVec* position, float radius, uint32_t mode, uint32_t flag);
void diggablesurfaceNetSendPlantFieldUpdate(int32_t row, int32_t column, uint32_t plant);
void diggableSurfaceNetHandlePlantFieldUpdate(const live::liveMsg_s* msg, uint32_t offset);
void diggablesurfaceNetSendMold(avatar::avatarInst_s* avatar, uint32_t flag);
uint32_t diggablesurfaceNetHandleMold(const live::liveMsg_s* msg, uint32_t offset);

}  // namespace detip::native::diggablesurface
