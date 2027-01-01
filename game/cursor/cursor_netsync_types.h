#pragma once

// cursor_netsync, native: the records of the cursor's net sync (stage 1 game/cursor/cursor_netsync.cpp and
// cursor_projectedtexture.cpp): the create and update parameters a message unpacks into, the message that asks a tool
// avatar for its argument or gives it one, and the projected texture as its set up writes it with the record of its
// parameters asset.
//
// The parameters hold no pointers, so their layout is the guest's in both pointer modes; the projected texture holds
// its cursor and texture as Ptr, so its offsets are the guest's in 32 bit pointer mode (checked at the end).

#include <cstddef>
#include <cstdint>
#include <string>

#include "core/native_ptr.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_cursor/entity_avatar_pinata_cursor_types_pending.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_control_types.h"
#include "ml/ml_types.h"

namespace detip::native::cursor {

// ---------------------------------------------------------------------------------------------------------------------
// The create and update messages
// ---------------------------------------------------------------------------------------------------------------------

inline constexpr uint32_t kCursorNetSyncMaxVertices = 50;

// cursorNetSyncCreateParams_s: a cursor's create message unpacked (680 bytes, cursorNetSyncGetCreateParamsSize): the
// scene controller's create params (its params aid and the app scene id), the cursor's session key and its player's,
// its position, the control scheme, whether it is a couch cursor, the area's points and the cookie cutter's state.
struct cursorNetSyncCreateParams_s {
  scene::sceneControlNetSyncCreateParams_s base;  // +0x000
  uint8_t sessionKey;                             // +0x030 cursorInst_s.sessionKey
  uint8_t playerKey;                              // +0x031 the session key of the sending box's user, -1 for none
  uint8_t unknown_032[2];                         // +0x032
  ml::mlVec position;                             // +0x034
  uint32_t controlsType;                          // +0x040 the controls' scheme (0 without controls)
  int32_t couch;                                  // +0x044
  uint32_t vertexCount;                           // +0x048 the area's point count
  ml::mlVec vertices[kCursorNetSyncMaxVertices];  // +0x04C the area's points
  int32_t cutterState;                            // +0x2A4
};

// cursorNetSyncUpdateParams_s: a cursor's update message unpacked (72 bytes, cursorNetSyncGetToolActionParamsSize):
// the generic head, the cursor's mode (3 and 4 sent as 5), whether the tool has an avatar, the tool open and its level
// (tool kinds 3 and 4 only), the position and the tool avatar's argument.
struct cursorNetSyncUpdateParams_s {
  obj::gameIdComplete_s gameId;  // +0x00 the generic head
  uint8_t unknown_06[2];         // +0x06
  uint32_t versionNumber;        // +0x08
  int32_t mode;                  // +0x0C
  uint8_t unknown_10[4];         // +0x10
  uint32_t hasToolAvatar;        // +0x14
  int32_t toolKind;              // +0x18
  int32_t toolLevel;             // +0x1C
  ml::mlVec position;            // +0x20
  uint32_t unknown_2C;           // +0x2C cleared by the unpack
  uint32_t unknown_30;           // +0x30 cleared by the unpack
  uint8_t unknown_34[12];        // +0x34
  uint32_t toolArg;              // +0x40
  uint8_t unknown_44[4];         // +0x44
};

static_assert(sizeof(cursorNetSyncCreateParams_s) == 680 && offsetof(cursorNetSyncCreateParams_s, sessionKey) == 48 && offsetof(cursorNetSyncCreateParams_s, position) == 52);
static_assert(offsetof(cursorNetSyncCreateParams_s, vertexCount) == 72 && offsetof(cursorNetSyncCreateParams_s, vertices) == 76 && offsetof(cursorNetSyncCreateParams_s, cutterState) == 676);
static_assert(sizeof(cursorNetSyncUpdateParams_s) == 72 && offsetof(cursorNetSyncUpdateParams_s, mode) == 12 && offsetof(cursorNetSyncUpdateParams_s, hasToolAvatar) == 20);
static_assert(offsetof(cursorNetSyncUpdateParams_s, position) == 32 && offsetof(cursorNetSyncUpdateParams_s, unknown_2C) == 44 && offsetof(cursorNetSyncUpdateParams_s, toolArg) == 64);

// The messages a tool avatar is asked for its argument with (310, the answer in value) and given one with (311).
inline constexpr uint32_t kMsgToolGetArg = 310;
inline constexpr uint32_t kMsgToolSetArg = 311;

struct cursorNetSyncToolArgMsg_s {
  obj::objMsg_s head;
  uint32_t value;
  uint32_t extra;
};

// ---------------------------------------------------------------------------------------------------------------------
// The projected texture (cursorProjectedTextureInit)
// ---------------------------------------------------------------------------------------------------------------------

// cursorProjectedTextureInst_s: the 56 bytes cursorProjectedTextureInit allocates: the part the cursor avatar reads
// (entity_avatar_pinata_cursor_types_pending.h), then the kind and the two distances of its parameters. The set up also
// writes the mode (+0x0C) and two scales (+0x10, +0x18) into bytes that part keeps unknown.
struct cursorProjectedTextureInst_s {
  cursorProjectedTexture_s texture;  // +0x00
  int32_t kind;                      // +0x2C
  float nearDistance;                // +0x30
  float farDistance;                 // +0x34
};

// Where the set up writes in the part's unknown bytes: the mode at +0x0C, the first scale at +0x10 and the second at
// +0x18.
inline constexpr uint32_t kProjectedTextureModeByte = 0;
inline constexpr uint32_t kProjectedTextureScaleByte = 4;
inline constexpr uint32_t kProjectedTextureSecondScaleByte = 0;

// cursorProjectedTextureParamsRecord_s: the projected texture's parameters asset
// (aid_misc_pinata_cursor_projectedtexture_*), the data assetManOpen gives for it (docs/native_install.md 10.4, Misc as
// native records), the json's fields of the same names: the texture's aid name first (opened as the texture), then the
// mode, the frame count, the kind and the two distances. The offsets are the console's.
struct cursorProjectedTextureParamsRecord_s {
  std::string textureAid;  // +0x00 128 bytes on the console
  uint32_t mode;         // +0x80
  float frames;          // +0x84
  int32_t kind;          // +0x88
  float nearDistance;    // +0x8C
  float farDistance;     // +0x90
};


#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(cursorProjectedTextureInst_s) == 56 && offsetof(cursorProjectedTextureInst_s, kind) == 44 && offsetof(cursorProjectedTextureInst_s, farDistance) == 52);
static_assert(offsetof(cursorProjectedTexture_s, unknown_0C) == 12 && offsetof(cursorProjectedTexture_s, unknown_18) == 24);
#endif

}  // namespace detip::native::cursor
