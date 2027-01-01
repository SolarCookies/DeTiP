#pragma once

// actor mind, native (stage 2): an actor's mind, the object that runs its goals and scripts, and its parameters.
// Offsets from actorMindInst_Serialise (821BB588) and _actorMindInstConstruct (821BB3F0); the mind is 264 bytes on the
// guest, its parameters 336 (actorMind_meGetSize, 821A7B20). The goals' own structures are in actor_mind_goal_types.h.
//
// Same conventions as actor_types.h: guest field order, Ptr and Fn for addresses, guest offsets in the comments and
// unknown_NN padding for what is not pinned yet.

#include <cstddef>
#include <cstdint>

#include "game/actor/actor_types.h"

namespace detip::native::scene {

struct sceneLookAt_s;  // a look at point of the scene

}  // namespace detip::native::scene

namespace detip::native::actor {

// actorMindLookAt_s: what the mind wants its body to look at (actorMindLookAt_Serialise, 821BBD10; 28 bytes).
struct actorMindLookAt_s {
  Ptr<scene::sceneLookAt_s> lookat;  // cleared when the scene removes it
  float time;
  float expiryTime;
  uint32_t useForcedPosition;  // cleared by the constructor
  ml::mlVec posForced;
};

// actorMindMood_s: the mind's mood (actorMindMood_Serialise, 821BC430; 8 bytes).
struct actorMindMood_s {
  int32_t id;  // 64 from the constructor
  float rageTimer;
};

// actorMindMemory_s: what every memory starts with (actorMindMemory_Serialise, 821BBEE0; 32 bytes). Its timers run
// down or count up as the mind ticks.
struct actorMindMemory_s {
  ds::dsLinkedListNode_s link;  // the mind's memory list
  uint16_t id;
  uint8_t reacted;
  uint8_t unknown_0B;
  float time;              // forgotten when it runs out
  float lifeTime;
  float reactionTime;      // run down to 0
  float totalTime;         // counts up
  float timeSinceRefresh;  // counts up
};

// actorMindPinataMemory_s: a memory of a pinata, the blocks of the mind's memory list
// (actorMindMemory_PinataMemory_Serialise, 821BC1B0; 60 bytes).
struct actorMindPinataMemory_s {
  actorMindMemory_s _memory;
  int32_t pinataMemoryId;
  uint8_t type;
  uint8_t unknown_25[3];
  ml::mlVec position;
  int32_t extra;
  Ptr<avatar::avatarInst_s> avatar;
};

// The mind's goals: the list's sentinel, the status of the last goal that ended and the goal new ones are added after
// (the sentinel itself when there is none; 16 bytes).
struct actorMindGoalList_s {
  ds::dsLinkedListNode_s sentinel;      // its nextPtr is the first goal
  uint32_t lastExitStatus;              // actorMindGoal_Status_e
  Ptr<ds::dsLinkedListNode_s> current;  // a goal's link, or the sentinel
};

// The bytes of a script table entry's name.
inline constexpr uint32_t kMindScriptNameSize = 64;

// actorMindScriptTableEntry_s: one entry of a script table (192 bytes), sorted by name without case. The native record of
// a script table asset (aid_scripttable_<name>, installed as content/scripttable/<name>.json): the loader
// (assets/loaders/scripttable.cpp) gives the entries in one block in the asset's order, then an end entry of no
// name (native only).
struct actorMindScriptTableEntry_s {
  char name[kMindScriptNameSize];
  char scriptAid[kAidTextSize];  // the script asset's aid_ text
};

// The entries of a script table record, up to its end entry.
inline uint32_t actorMindScriptTableCountEntries(const actorMindScriptTableEntry_s* entries) {
  uint32_t count = 0;
  while (entries[count].name[0] != 0) {
    ++count;
  }
  return count;
}

// The mind's script table (_script).
struct actorMindScript_s {
  uint32_t numEntries;
  Ptr<actorMindScriptTableEntry_s> entries;  // the asset's data, or null
};

inline constexpr uint32_t kMindDestinations = 6;

// actorMindInst_s: an actor's mind (264 bytes on the guest).
struct actorMindInst_s {
  obj::objInst_s __objectInstance;                        // +0x00
  Ptr<avatar::avatarInst_s> actor;                        // +0x68
  Ptr<avatar::avatarInst_s> focalActor;                   // +0x6C
  uint8_t inputTranslationMode;                           // +0x70
  uint8_t unknown_71[3];                                  // +0x71
  ds::dsLinkedListNode_s memoryListSentinel;              // +0x74 its nextPtr is the first actorMindPinataMemory_s
  float reactionTime;                                     // +0x7C
  actorMindLookAt_s _lookat;                              // +0x80
  actorMindMood_s _mood;                                  // +0x9C
  actorMindGoalList_s _goal;                              // +0xA4
  actorMindScript_s _script;                              // +0xB4
  int32_t destinationPositionIndex;                       // +0xBC
  ml::mlVec destinationPositionStack[kMindDestinations];  // +0xC0
};

// actorMindParams_s: what a mind is made from (_actorMindInstConstruct, 821BB3F0; 336 bytes on the guest).
struct actorMindParams_s {
  obj::objParams_s params;            // +0x000
  char scriptTableAid[kAidTextSize];  // +0x0B8 an aid_ asset id, or none
  float reactionTimeMin;              // +0x138
  float reactionTimeMax;              // +0x13C
  uint8_t unknown_140[0xC];           // +0x140
  Ptr<avatar::avatarInst_s> actor;    // +0x14C
};

static_assert(sizeof(actorMindMood_s) == 8 && sizeof(actorMindScriptTableEntry_s) == 192);

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(actorMindLookAt_s) == 28 && sizeof(actorMindMemory_s) == 32 && sizeof(actorMindPinataMemory_s) == 60);
static_assert(offsetof(actorMindPinataMemory_s, position) == 0x28 && offsetof(actorMindPinataMemory_s, avatar) == 0x38);
static_assert(sizeof(actorMindGoalList_s) == 16);
static_assert(sizeof(actorMindInst_s) == 264 && offsetof(actorMindInst_s, _goal) == 0xA4 && offsetof(actorMindInst_s, destinationPositionStack) == 0xC0);
static_assert(sizeof(actorMindParams_s) == 336 && offsetof(actorMindParams_s, reactionTimeMin) == 0x138 && offsetof(actorMindParams_s, actor) == 0x14C);
#endif

}  // namespace detip::native::actor
