#pragma once

// anim, native (stage 2): the structures of stage 1 lib/anim/anim_types.h on host data.
//
// Same names, fields and order as the guest structures, little endian, with every guest address a Ptr (native_ptr.h),
// so in 32 bit pointer mode the sizes and offsets are the guest's (checked below). The codec table is host data, not a
// guest layout, and keeps real function pointers.
//
// The state's own skeleton and its clock are the skeleton and playback libraries' native structs
// (lib/skeleton/skeleton_types.h, lib/playback/playback_types.h). The symbol table library has no native types yet: the
// asset's symbol tables are pointers to a struct declared only.

#include <cstdint>

#include "lib/playback/playback_types.h"
#include "lib/skeleton/skeleton_types.h"
#include "ml/ml_types.h"
#include "core/native_ptr.h"

namespace detip::native::symboltable {

struct symboltable;  // one of an asset's symbol tables (stage 1 lib/symboltable/symboltable_types.h)

}  // namespace detip::native::symboltable

namespace detip::native::anim {

// timeVaryingData: one compressed stream of an animation, named by its codec.
struct timeVaryingData {
  char format[22];       // the codec's name
  uint16_t formatIndex;  // the codec's index in the codec table
  Ptr<const void> data;  // what the codec decodes, in the codec's own format
};

// movedataHeader: an animation's root motion.
struct movedataHeader {
  float baseTranslateX;
  float baseTranslateY;
  float baseTranslateZ;
  float baseRotateX;
  float baseRotateY;
  float baseRotateZ;
  float baseRotateW;
  uint8_t hasTranslateX;
  uint8_t hasTranslateY;
  uint8_t hasTranslateZ;
  uint8_t hasRotateX;
  uint8_t hasRotateY;
  uint8_t hasRotateZ;
  uint8_t hasRotateW;
  uint8_t hasScaleX;
  uint8_t hasScaleY;
  uint8_t hasScaleZ;
  uint8_t isQuat;
  uint8_t unknown_27[1];
  Ptr<const float> data;  // float records, one per frame (GetMoveDataRecordSize floats each)
  float inverseFrameSkip;
};

// animBase: an animation asset.
struct animBase {
  char identifier[10];
  char version[14];
  char terminator;
  uint8_t unknown_19[3];
  float duration;
  uint16_t numJoints;
  uint16_t numFrames;
  Ptr<timeVaryingData> frameDataPtr;         // the joints
  Ptr<movedataHeader> moveDataPtr;
  Ptr<const uint8_t> parentScaleCompensate;  // one bit per joint
  Ptr<symboltable::symboltable> symbols[4];  // one per animsymbolTableType
  Ptr<const skeleton::poseBase> pose;
  Ptr<const uint16_t> lodTableDataPtr;
  uint16_t numFloatsPerJoint;
  uint16_t numBlendshapes;
  uint16_t numCustomChannels;
  uint16_t numTexanimDrivers;
  uint16_t numReferencePoses;
  uint16_t pad;
  float inverseFrameSkip;
  Ptr<timeVaryingData> extraChannelDataPtr;  // the extra channels
  Ptr<const float> refPoseDataPtr;
};

// animMoveRange: the move data's last frame, which the root motion wraps by.
struct animMoveRange {
  float x, y, z;
  float rx, ry, rz;
  float rw;
};

// animState: an animation playing onto a skeleton.
struct animState {
  Ptr<const animBase> header;
  skeleton::skeleton _skeleton;         // the state's own skeleton
  Ptr<skeleton::skeleton> skeleton;     // the skeleton posed (usually _skeleton)
  Ptr<const uint16_t> jointMap;
  playback::playback time;              // the clock
  uint32_t interpMethod;                // animInterpMethod, 1 linear after init
  uint32_t mirror;                      // animMirrorMode, 1 mirrored
  animMoveRange moveRange;
  uint16_t numExtraChannels;
  uint16_t numBlendShapes;
  uint16_t numCustomChannels;
  uint16_t numTexanimDrivers;
  uint16_t numComponentsPerJoint;
  uint16_t cacheenable;
  Ptr<uint8_t> workSpace;               // the joints' codec workspace
  Ptr<uint8_t> workSpaceExtraChannels;  // the extra channels' codec workspace
};

#if DETIP_NATIVE_POINTER_BITS == 32
// The guest's sizes (stage 1 lib/anim/anim_types.h).
static_assert(sizeof(timeVaryingData) == 0x1C && sizeof(movedataHeader) == 0x30 && sizeof(animBase) == 0x60);
static_assert(sizeof(animMoveRange) == 0x1C && sizeof(animState) == 0xF8);
#endif

// animsymbolTableType: the symbol tables of animBase.symbols.
inline constexpr uint32_t kSymbolsBlendShape = 1;
inline constexpr uint32_t kSymbolsCustomChannel = 3;

// animInterpMethod.
inline constexpr uint32_t kInterpNone = 0;
inline constexpr uint32_t kInterpLinear = 1;
inline constexpr uint32_t kInterpCatmullRom = 2;

// An UNCOMPRESSED or QUAT_UNCOMPRESSED stream: the floats of each frame, one after the other.
//
// Native only: animated, one bit a channel (QUAT_UNCOMPRESSED: a joint) or a component (UNCOMPRESSED), most significant
// bit first, the ones the stream animates. The guest's streams of these codecs had no such field and their decoders
// mark every channel animated; the animation loader (assets/loaders/anim.cpp) builds every animation's streams
// in these codecs from the installed keys of its bitstream codecs, whose decoders mark only what the stream holds, so it
// gives the bits and the decoders take them when a stream has them.
struct UncompressedStream {
  uint16_t floatsPerFrame;
  uint8_t unknown_02[2];
  Ptr<const float> frames;  // float[numFrames][floatsPerFrame]
  Ptr<const uint8_t> animated;
};

// A codec's decoder: (anim, interpPosition, data, outputBuffer, animatedBuffer, frames, lodMask, numChannels,
// numComponents, workSpace). frames are the four key frames interpCalculateInterpolationFrames finds, animatedBuffer
// one bit per channel or component decoded, lodMask the skeleton's LOD mask (one byte per joint, null with a LOD table).
using animDecompressFunc = void (*)(const animState* anim, float interpPosition, const void* data, float* outputBuffer, uint8_t* animatedBuffer, const uint32_t* frames, const uint8_t* lodMask, uint16_t numChannels, uint16_t numComponents, uint8_t* workSpace);

// A codec's workspace size for a stream, and the layout of that workspace.
using animWorkspaceSizeFunc = uint32_t (*)(const timeVaryingData* tvd);
using animWorkspaceInitFunc = void (*)(uint8_t* workspace, const timeVaryingData* tvd);

// One codec of the codec table: its name and its functions, null for none.
struct animDecompressor {
  char name[24];
  animDecompressFunc decompress;
  animWorkspaceSizeFunc getWorkspaceSize;
  animWorkspaceInitFunc initWorkspace;
};

inline constexpr uint16_t kNumDecompressors = 8;

}  // namespace detip::native::anim
