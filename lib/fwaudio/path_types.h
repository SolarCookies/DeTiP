#pragma once

// path_types, native: fwaudio's audio paths (stage 1 lib/fwaudio/audiopath.cpp and audiopathmanager.cpp).
//
// An AudioPath_c is a line of nodes a sound moves along (a river, a fence): each update the sound is put at the point
// of the path nearest the listener. A path can also follow the listener's height between two ends and give a variable
// (0 to 1 along it, or between its first two nodes' values) for the game to drive a cue with. AudioSoundSource3DLine_c
// sources follow a path and count themselves on it (refCount); a path destroyed while followed only marks itself
// (ownsItself) and is deleted by its last source.
//
// Each workspace's AudioPathManager_c keeps its paths in a std::map by id, and builds them from the project's node
// groups (a std::map of node id to node per path), link groups (a std::vector of links per path) and limiters (a path's
// two ends): CreateAvailablePaths orders each group's nodes along its links into an array of points and makes the path.
//
// The vtables are direct calls natively (docs/native_progress_fwaudio.md, Decisions); their words stay in the layouts,
// null. AudioPath_c's (0x8209D494) has one slot, +0x00 the vector deleting destructor. AudioPathManager_c's
// (0x8209A458): +0x00 CreateAudioPath, +0x04 DestroyAudioPath, +0x08 AddAudioNodeSimple, +0x0C AddAudioNode, +0x10
// AddAudioLink, +0x14 AddAudioPathLimiter, +0x18 CreateAvailablePaths, +0x1C DestroyAllAudioPaths, +0x20
// GetVariableValue, +0x24 the scalar deleting destructor.

#include <cstdint>

#include "core/native_ptr.h"
#include "lib/fwaudio/audiosystem_types.h"
#include "lib/fwaudio/fwaudio_std.h"
#include "lib/fwaudio/listener_types.h"
#include "ml/ml_types.h"

namespace detip::native::fwaudio {

// ---------------------------------------------------------------------------------------------------------------------
// AudioPath_c

// The path types: an open line, or a loop whose last node joins the first. -1 until set.
inline constexpr int32_t kPathTypeOpen = 0;
inline constexpr int32_t kPathTypeLooped = 1;

// The behaviours (what the path drives; -1 until set): 1 follows the listener's height, 2 gives a variable between the
// first two nodes' values, 3 a variable along the path, 4 both a variable along the path and the height.
inline constexpr int32_t kPathBehaviourHeight = 1;
inline constexpr int32_t kPathBehaviourFirstTwoValues = 2;
inline constexpr int32_t kPathBehaviourVariable = 3;
inline constexpr int32_t kPathBehaviourVariableAndHeight = 4;

// No node (the other node of the segment, the closest node before the first update).
inline constexpr int32_t kNoPathNode = -1;

// An end's types: kPathEndUnset gives the variable -2 past it (read back as -1), kPathEndOne gives 1, any other 0.
inline constexpr int32_t kPathEndUnset = 1;
inline constexpr int32_t kPathEndOne = 3;

// A point of a path as Init takes it (16): its position and its value.
struct audioPathPoint_s {
  ml::mlVec position;
  float value;  // +0x0C
};

// An end of a path as Init takes it (16): its position and its type.
struct audioPathEnd_s {
  ml::mlVec position;
  int32_t type;  // +0x0C
};

// std::vector<vec3d> and std::vector<float>: the nodes and a value per node.
using audioPathNodeVector_s = msstd::msVector_s<ml::mlVec, FwAllocator>;
using audioPathValueVector_s = msstd::msVector_s<float, FwAllocator>;

// The most nodes and values the vectors hold (max_size).
inline constexpr uint32_t kMaxPathNodes = 0x15555555;
inline constexpr uint32_t kMaxPathValues = 0x3FFFFFFF;

// AudioPath_c (132). Made with fwaudio's operator new.
struct AudioPath_c {
  Ptr<const void> vtable;
  Ptr<AudioSystem_c> system;      // +0x04
  int32_t type;                   // +0x08
  int32_t behaviour;              // +0x0C
  audioPathNodeVector_s nodes;    // +0x10
  audioPathValueVector_s values;  // +0x20
  int32_t other;                  // +0x30: the other node of the segment the sound is on, -1 at a node
  int32_t closest;                // +0x34: the node closest to the listener, -1 before the first update
  ml::mlVec sum;                  // +0x38: the nodes added up
  ml::mlVec centre;               // +0x44: their average
  ml::mlVec lowEnd;               // +0x50: the lower of the two ends Init was given
  float lowValue;                 // +0x5C: the variable below the lower end, -1 without ends
  uint8_t belowLow;               // +0x60: the listener is below the lower end
  uint8_t pad_61[3];
  ml::mlVec highEnd;              // +0x64: the higher end
  float highValue;                // +0x70: the variable above the higher end, -1 without ends
  uint8_t aboveHigh;              // +0x74: the listener is above the higher end
  uint8_t pad_75[3];
  float value;                    // +0x78: the variable last worked out
  uint32_t refCount;              // +0x7C: the line sources following the path
  uint8_t ownsItself;             // +0x80: deleted by its last source (DestroyAudioPath while it was followed)
  uint8_t pad_81[3];
};

// The record the game's debug draw callbacks take (the audio system's +0x174 text and +0x17C shapes), as the path's
// display fills it: a label's scale and text, a colour, a point, a line's second point, a sphere's radius and the kind.
struct audioPathDebugDraw_s {
  float textScale;     // +0x00
  uint8_t colour[4];   // +0x04: red, green, blue, alpha
  ml::mlVec point;     // +0x08
  ml::mlVec lineEnd;   // +0x14
  uint8_t unknown_20[8];
  Ptr<char> text;      // +0x28
  float radius;        // +0x2C
  float unknown_30;
  uint32_t kind;       // +0x34
};

// The kinds of shape the path draws.
inline constexpr uint32_t kPathDrawLine = 1;
inline constexpr uint32_t kPathDrawSphere = 2;

// ---------------------------------------------------------------------------------------------------------------------
// AudioPathManager_c

// AudioPathManager_c::NodeInfo (20): a node AddAudioNode was given. Made with the game's operator new.
struct AudioPathNodeInfo_s {
  ml::mlVec position;
  int32_t behaviour;  // +0x0C: the path's behaviour (ProcessPath takes the last node's)
  float value;        // +0x10
};

// AudioPathManager_c::LinkInfo (8): the two node ids a link joins. Made with the game's operator new.
struct AudioPathLinkInfo_s {
  int32_t from;
  int32_t to;
};

// A path's limiter (32): its two ends as Init takes them, the second's type -1 until it is given. Made with the game's
// operator new.
struct AudioPathLimiter_s {
  audioPathEnd_s ends[2];
};

// The manager's maps, all std::map<int, T*> on the system's allocator (the shared word map node, listener_types.h): the
// paths, each path's node group (itself a map of node id to node, made with the game's operator new), each path's link
// group (a std::vector of links, made with the game's operator new) and each path's limiter.
using audioPathMap_s = msstd::msMap_s<int32_t, Ptr<AudioPath_c>, FwAllocator>;
using audioPathNodeInfoMap_s = msstd::msMap_s<int32_t, Ptr<AudioPathNodeInfo_s>, FwAllocator>;
using audioPathNodeGroupMap_s = msstd::msMap_s<int32_t, Ptr<audioPathNodeInfoMap_s>, FwAllocator>;
using audioPathLinkVector_s = msstd::msVector_s<Ptr<AudioPathLinkInfo_s>, FwAllocator>;
using audioPathLinkGroupMap_s = msstd::msMap_s<int32_t, Ptr<audioPathLinkVector_s>, FwAllocator>;
using audioPathLimiterMap_s = msstd::msMap_s<int32_t, Ptr<AudioPathLimiter_s>, FwAllocator>;

// A pair of any int keyed word map (std::pair<const int, T*>), as the folded _Buynode takes it.
struct audioPathWordPair_s {
  int32_t key;
  Ptr<void> value;
};

using audioIntWordNode_s = audioIntWordMap_s::Node;
using audioIntWordIterator_s = msstd::msMapIterator_s<audioIntWordMap_s>;

// A std::vector<LinkInfo*>::const_iterator kept in a map (8): the vector and the element.
struct audioPathLinkIterator_s {
  Ptr<audioPathLinkVector_s> container;
  Ptr<Ptr<AudioPathLinkInfo_s>> element;
};

// ProcessPath's map of each link's first node to its link (std::map<int, vector const_iterator>), the link vector's end
// once a second link starts at the node. Its 28 byte nodes come from the game's operator new.
using audioPathStartMap_s = msstd::msMap_s<int32_t, audioPathLinkIterator_s, msstd::NewAllocator>;
using audioPathStartNode_s = audioPathStartMap_s::Node;
using audioPathStartIterator_s = msstd::msMapIterator_s<audioPathStartMap_s>;
using audioPathStartInsertResult_s = msstd::msMapInsertResult_s<audioPathStartMap_s>;

// A pair of the start map, as insert takes it.
struct audioPathStartPair_s {
  int32_t key;
  audioPathLinkIterator_s link;
};

// The most nodes the start map holds (max_size), and the guest's node size _Allocate checks a count against.
inline constexpr uint32_t kMaxPathStarts = 0x15555554;
inline constexpr uint32_t kPathStartNodeGuestBytes = 28;

// AudioPathManager_c (60). Made with fwaudio's operator new.
struct AudioPathManager_c {
  Ptr<const void> vtable;
  Ptr<AudioSystem_c> system;             // +0x04
  Ptr<AudioWorkspace_c> workspace;       // +0x08
  audioPathMap_s paths;                  // +0x0C
  audioPathNodeGroupMap_s nodeGroups;    // +0x18
  audioPathLinkGroupMap_s linkGroups;    // +0x24
  audioPathLimiterMap_s limiters;        // +0x30
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(audioPathPoint_s) == 16 && sizeof(audioPathEnd_s) == 16 && sizeof(AudioPath_c) == 132);
static_assert(sizeof(audioPathDebugDraw_s) == 56);
static_assert(sizeof(AudioPathNodeInfo_s) == 20 && sizeof(AudioPathLinkInfo_s) == 8 && sizeof(AudioPathLimiter_s) == 32);
static_assert(sizeof(audioPathLinkIterator_s) == 8 && sizeof(audioPathStartNode_s) == 28 && sizeof(audioIntWordNode_s) == 24);
static_assert(sizeof(AudioPathManager_c) == 60);
#endif

}  // namespace detip::native::fwaudio
