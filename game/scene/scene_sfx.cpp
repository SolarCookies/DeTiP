// scene_sfx, native: the scene's placed sounds: units that ask to play a cue, the two lists of active and requested
// units, the sound sources, and pausing them, all under the workspace's nested spin lock.

#include "game/audio/audio.h"
#include "game/scene/scene_sfx.h"
#include "game/scene/scene_sfx_unit_types.h"

#include <algorithm>
#include <bit>
#include <mutex>
#include <unordered_set>

#include "game/cam/cam.h"
#include "game/cam/cam_types.h"
#include "game/ds/ds_linkedlist.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/obj/obj.h"
#include "game/scene/scene_control.h"
#include "game/scene/scene_sfx_pending.h"
#include "game/scene/scene_types.h"
#include "core/native.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::scene {

namespace {

constexpr float kNoValue = -1.0f;                                     // 0x820F5ABC
constexpr float kFrontendVolume = std::bit_cast<float>(0x3F4CCCCDu);  // 0x8204CCD0, 0.8

constexpr uint32_t kDefaultFirstListLimit = 256;
constexpr uint32_t kDefaultSecondListLimit = 6;

// The app scene ids the request tests: the journal plays its sounds flat, a full volume at 0.8.
constexpr int32_t kAppSceneIdJournal = 18;

// The messages a unit's avatar gets (objMsgId_Scene_Sfx_*).
constexpr uint32_t kMsgSfxStarted = 177;
constexpr uint32_t kMsgSfxFinished = 178;
constexpr uint32_t kMsgSfxUpdatePos = 179;
constexpr uint32_t kMsgSfxUpdateDir = 180;

// mlVecConstOrigin (0x820EB760): where the request sort listens from without a listener.
constexpr ml::mlVec kOrigin{0.0f, 0.0f, 0.0f};

// The avatars sceneSfxSetAvatarSoundsFlat names, under their own lock: requests come from whichever thread ticks the
// avatar.
struct FlatAvatars {
  std::mutex mutex;
  std::unordered_set<const avatar::avatarInst_s*> avatars;
};

FlatAvatars& Flat() {
  static FlatAvatars flat;
  return flat;
}

bool PlaysFlat(const avatar::avatarInst_s* avatar) {
  FlatAvatars& flat = Flat();
  std::lock_guard lock(flat.mutex);
  return flat.avatars.contains(avatar);
}

void Take(sceneSfxWorkspace_s* sfx) {
  thread::threadSpinLockNestedLock(sceneSfxGetLock(sfx));
}

void Give(sceneSfxWorkspace_s* sfx) {
  thread::threadSpinLockNestedUnlock(sceneSfxGetLock(sfx));
}

sceneSfxUnit_s* UnitOf(ds::dsLinkedListNode_s* node) {
  return reinterpret_cast<sceneSfxUnit_s*>(node);
}

// How many nodes follow the node the previous links from `head` lead to (the list's sentinel).
int32_t CountFromHead(ds::dsLinkedListNode_s* head) {
  ds::dsLinkedListNode_s* node = head;
  while (node->prevPtr != nullptr) {
    node = node->prevPtr;
  }
  int32_t count = 0;
  for (ds::dsLinkedListNode_s* next = node->nextPtr; next != nullptr; next = next->nextPtr) {
    ++count;
  }
  return count;
}

// The node the previous links from the unit's own lead to, the sentinel of the list it is in; null when it is in none.
// (The retail code is the list walk folded into threadSpinLockNestedUnlock, sub_8220AEA0, IDA's name for it.)
const ds::dsLinkedListNode_s* SentinelOf(const sceneSfxUnit_s* unit) {
  const ds::dsLinkedListNode_s* node = unit->listNode.prevPtr;
  if (node == nullptr) {
    return nullptr;
  }
  const ds::dsLinkedListNode_s* last = node;
  while (node != nullptr) {
    last = node;
    node = node->prevPtr;
  }
  return last;
}

// Whether the unit is among the active units of either list.
bool IsInActiveList(sceneSfxWorkspace_s* sfx, const sceneSfxUnit_s* unit) {
  bool found = false;
  for (int i = 0; i < kSceneSfxLists; ++i) {
    if (SentinelOf(unit) == &sfx->lists[i].activeListSentinel) {
      found = true;
    }
  }
  return found;
}

// The unit's avatar sent message `id` about the unit.
void TellAvatar(sceneSfxUnit_s* unit, uint32_t id) {
  sceneSfxMsg_s msg;
  obj::objMsgInit(&msg.header, id);
  msg.unit = unit;
  obj::objInstSendMsg(reinterpret_cast<obj::objInst_s*>(unit->avatar.get()), &msg.header);
}

}  // namespace

// sceneSfxRelease(sfx): every active unit of both lists reset, the requests unlinked, the sound sources stopped and
// forgotten.
void sceneSfxRelease(sceneSfxWorkspace_s* sfx) {
  Take(sfx);
  for (int i = 0; i < kSceneSfxLists; ++i) {
    sceneSfxListUnit_s* list = &sfx->lists[i];
    for (ds::dsLinkedListNode_s* node = list->activeListSentinel.nextPtr; node != nullptr; node = list->activeListSentinel.nextPtr) {
      meUnitReset(sfx, UnitOf(node));
    }
    for (ds::dsLinkedListNode_s* node = list->requestListSentinel.nextPtr; node != nullptr; node = list->requestListSentinel.nextPtr) {
      SceneListUnlink(node);
    }
  }
  for (int32_t i = 0; i < sfx->numSoundSources; ++i) {
    audio::audioCueStop(sfx->soundSourceList[i].sfxRef, 0);
  }
  sfx->numSoundSources = 0;
  Give(sfx);
}
DETIP_NATIVE(sub_8226CBA8, sceneSfxRelease);

// sceneSfxInitDefaults(sfx): 256 units at most on the first list, 6 on the second.
void sceneSfxInitDefaults(sceneSfxWorkspace_s* sfx) {
  Take(sfx);
  sfx->lists[0].sfxLimit = kDefaultFirstListLimit;
  sfx->lists[1].sfxLimit = kDefaultSecondListLimit;
  Give(sfx);
}
DETIP_NATIVE(sub_8226CCB0, sceneSfxInitDefaults);

// sceneSfxInsertHashSource(sfx, cue, position): a new sound source of the cue at position. The number of sources is not
// checked.
void sceneSfxInsertHashSource(sceneSfxWorkspace_s* sfx, const audio::audioCueHash_s* cue, const ml::mlVec* position) {
  Take(sfx);
  sceneSfxSoundSource_s* source = &sfx->soundSourceList[sfx->numSoundSources];
  source->position = *position;
  if (&source->cue != cue) {
    source->cue = *cue;
  }
  ++sfx->numSoundSources;
  Give(sfx);
}
DETIP_NATIVE(sub_8226CD20, sceneSfxInsertHashSource);

// sceneSfxPause(sfx, pause): the sound sources and the playing active units paused or resumed.
void sceneSfxPause(sceneSfxWorkspace_s* sfx, int32_t pause) {
  Take(sfx);
  const uint32_t paused = pause != 0 ? 1u : 0u;
  for (int32_t i = 0; i < sfx->numSoundSources; ++i) {
    audio::audioCuePause(sfx->soundSourceList[i].sfxRef, paused);
  }
  for (int i = 0; i < kSceneSfxLists; ++i) {
    for (ds::dsLinkedListNode_s* node = sfx->lists[i].activeListSentinel.nextPtr; node != nullptr; node = node->nextPtr) {
      sceneSfxUnit_s* unit = UnitOf(node);
      if (audio::audioCueGetPlayingStatus(unit->sfxRef) != 0) {
        audio::audioCuePause(unit->sfxRef, pause != 0 ? 1u : 0u);
      }
    }
  }
  sfx->isPaused = pause;
  Give(sfx);
}
DETIP_NATIVE(sub_8226CE10, sceneSfxPause);

// sceneSfxUnitInit(unit): a cleared unit with nothing to play, no slider and no slider value.
void sceneSfxUnitInit(sceneSfxUnit_s* unit) {
  gl::glMemClear1(unit, 0, sizeof(sceneSfxUnit_s));
  unit->sfxRef = 0;
  unit->rpc.variable[0] = 0;
  unit->isFirstFrame = 1;
  unit->rpc.value = kNoValue;
}
DETIP_NATIVE(sub_8226CEF8, sceneSfxUnitInit);

// sceneSfxUnitRequestPlay(sfx, unit, listId, avatar, cueId, channel, pos, volume): the cue of the name asked for on the
// unit (sceneSfxUnitRequestHash). The retail build asks on list 0 for no avatar.
void sceneSfxUnitRequestPlay(sceneSfxWorkspace_s* sfx, sceneSfxUnit_s* unit, [[maybe_unused]] uint32_t listId, [[maybe_unused]] avatar::avatarInst_s* avatar, const char* cueId, uint32_t channel, const ml::mlVec* pos, float volume) {
  const uint32_t token = audio::audioCueIdGetToken(cueId);
  sceneSfxUnitRequestHash(sfx, unit, 0, nullptr, &token, channel, pos, 0, volume);
}
DETIP_NATIVE(sub_8226CF50, sceneSfxUnitRequestPlay);

// sceneSfxUnitRelease(sfx, unit): a unit in a list reset.
void sceneSfxUnitRelease(sceneSfxWorkspace_s* sfx, sceneSfxUnit_s* unit) {
  if (unit->listNode.nextPtr == nullptr && unit->listNode.prevPtr == nullptr) {
    return;
  }
  Take(sfx);
  meUnitReset(sfx, unit);
  Give(sfx);
}
DETIP_NATIVE(sub_8226D228, sceneSfxUnitRelease);

// sceneSfxAvatarRemoved(avatar): every active unit of the avatar's scene that plays for the avatar reset.
void sceneSfxAvatarRemoved(avatar::avatarInst_s* avatar) {
  sceneSfxWorkspace_s* sfx = &avatar::avatarInstGetScene(avatar)->sfx;
  Take(sfx);
  for (int i = 0; i < kSceneSfxLists; ++i) {
    ds::dsLinkedListNode_s* node = sfx->lists[i].activeListSentinel.nextPtr;
    while (node != nullptr) {
      ds::dsLinkedListNode_s* next = node->nextPtr;
      sceneSfxUnit_s* unit = UnitOf(node);
      if (unit->avatar.get() == avatar && (next != nullptr || node->prevPtr != nullptr)) {
        Take(sfx);
        meUnitReset(sfx, unit);
        Give(sfx);
      }
      node = next;
    }
  }
  Give(sfx);
}
DETIP_NATIVE(sub_8226D2A0, sceneSfxAvatarRemoved);

// sceneSfxUnitIsActive(sfx, unit): whether the unit is among the active units and its cue plays.
int32_t sceneSfxUnitIsActive(sceneSfxWorkspace_s* sfx, sceneSfxUnit_s* unit) {
  Take(sfx);
  const bool found = IsInActiveList(sfx, unit);
  Give(sfx);
  if (!found) {
    return 0;
  }
  return audio::audioCueGetPlayingStatus(unit->sfxRef) != 0 ? 1 : 0;
}
DETIP_NATIVE(sub_8226D378, sceneSfxUnitIsActive);

bool sceneSfxUnitIsOnActiveList(sceneSfxWorkspace_s* sfx, const sceneSfxUnit_s* unit) {
  return IsInActiveList(sfx, unit);
}

// sceneSfxUnitIsActiveOrPending(sfx, unit): whether the unit is linked into a list.
int32_t sceneSfxUnitIsActiveOrPending(sceneSfxWorkspace_s* sfx, sceneSfxUnit_s* unit) {
  Take(sfx);
  const bool linked = unit->listNode.prevPtr != nullptr;
  Give(sfx);
  return linked ? 1 : 0;
}
DETIP_NATIVE(sub_8226D440, sceneSfxUnitIsActiveOrPending);

// sceneSfxUnitIsPendingOrJustStarted(sfx, unit): whether the unit is linked and either waits among the requests or has
// not yet played a tick.
int32_t sceneSfxUnitIsPendingOrJustStarted(sceneSfxWorkspace_s* sfx, sceneSfxUnit_s* unit) {
  Take(sfx);
  if (unit->listNode.prevPtr == nullptr) {
    Give(sfx);
    return 0;
  }
  const bool active = IsInActiveList(sfx, unit);
  Give(sfx);
  if (active && unit->isFirstFrame == 0) {
    return 0;
  }
  return 1;
}
DETIP_NATIVE(sub_8226D4D8, sceneSfxUnitIsPendingOrJustStarted);

// meUnitReset(sfx, unit): the unit's cue stopped when it plays, the unit unlinked and idle.
void meUnitReset(sceneSfxWorkspace_s* sfx, sceneSfxUnit_s* unit) {
  Take(sfx);
  if (sceneSfxUnitIsActive(sfx, unit) != 0) {
    audio::audioCueStop(unit->sfxRef, 0);
  }
  unit->sfxRef = 0;
  SceneListUnlink(&unit->listNode);
  unit->isFirstFrame = 1;
  Give(sfx);
}
DETIP_NATIVE(sub_8226DA78, meUnitReset);

// sceneSfxUnitRequestHash(sfx, unit, listId, avatar, token, channel, pos, unused, volume): the unit reset and put first
// among the list's requests to play the cue of the token: placed in 3D at pos (else at the avatar, facing its way), or
// played flat for no place, for an avatar shown away from the world, or for an avatar of the frontend scene (where full
// volume plays at 0.8). The volume is clamped to 0 to 1. Nothing while the workspace is paused.
void sceneSfxUnitRequestHash(sceneSfxWorkspace_s* sfx, sceneSfxUnit_s* unit, uint32_t listId, avatar::avatarInst_s* avatar, const uint32_t* token, uint32_t channel, const ml::mlVec* pos, uint32_t, float volume) {
  if (sfx->isPaused != 0) {
    return;
  }
  Take(sfx);
  meUnitReset(sfx, unit);
  if (&unit->cue.hash != token) {
    unit->cue.hash = *token;
  }
  bool placed = true;
  if (pos == nullptr && avatar == nullptr) {
    placed = false;
  } else if (avatar != nullptr && PlaysFlat(avatar)) {
    placed = false;
  } else if (avatar != nullptr && avatar::avatarInstGetScene(avatar) != nullptr) {
    if (app::appSceneGetId(avatar::avatarInstGetScene(avatar)) == kAppSceneIdJournal) {
      placed = false;
      if (volume == 1.0f) {
        volume = kFrontendVolume;
      }
    }
  }
  if (!placed) {
    unit->is3D = 0;
  } else {
    unit->is3D = 1;
    const bool facing = avatar != nullptr;
    if (pos != nullptr) {
      unit->position = *pos;
    } else if (avatar != nullptr) {
      avatar::avatarPosGet(avatar, &unit->position);
    } else {
      unit->position = {};
    }
    if (facing) {
      avatar::avatarRotGetDirectionVector(avatar, &unit->direction);
    } else {
      unit->direction = {0.0f, 1.0f, 0.0f};
    }
  }
  unit->distanceSqr = 0.0f;
  unit->avatar = avatar;
  unit->sfxRef = 0;
  unit->channel = static_cast<uint16_t>(channel);
  unit->runTimeVolumeScale = std::min(std::max(0.0f, volume), 1.0f);
  AppendForward(&sfx->lists[listId].requestListSentinel, &unit->listNode);
  Give(sfx);
}
DETIP_NATIVE(sub_8226CFB8, sceneSfxUnitRequestHash);

// meUpdateActiveSounds(sfx, list): each active unit of the list: one whose cue stopped tells its avatar it finished, is
// stopped, goes idle and leaves the list; one still playing tells its avatar to place it, follows its place and
// direction in 3D (telling the avatar again), and has its slider and volume set.
void meUpdateActiveSounds(sceneSfxWorkspace_s*, sceneSfxListUnit_s* list) {
  ds::dsLinkedListNode_s* node = list->activeListSentinel.nextPtr;
  while (node != nullptr) {
    ds::dsLinkedListNode_s* next = node->nextPtr;
    sceneSfxUnit_s* unit = UnitOf(node);
    if (audio::audioCueGetPlayingStatus(unit->sfxRef) == 0) {
      if (unit->avatar != nullptr) {
        TellAvatar(unit, kMsgSfxFinished);
      }
      audio::audioCueStop(unit->sfxRef, 0);
      unit->isFirstFrame = 1;
      SceneListUnlink(&unit->listNode);
    } else {
      if (unit->avatar != nullptr) {
        TellAvatar(unit, kMsgSfxUpdatePos);
      }
      if (unit->is3D != 0) {
        audio::audioCueSetPosition(unit->sfxRef, &unit->position);
        audio::audioCueSetDirection(unit->sfxRef, &unit->direction);
        if (unit->avatar != nullptr) {
          TellAvatar(unit, kMsgSfxUpdateDir);
        }
      }
      audio::audioCueSetSliderValue(unit->sfxRef, unit->rpc.variable, unit->rpc.value);
      unit->isFirstFrame = 0;
      audio::audioCueSetVolume(unit->sfxRef, unit->runTimeVolumeScale);
    }
    node = next;
  }
}
DETIP_NATIVE(sub_8226D5B0, meUpdateActiveSounds);

// meSortRequestList(list): each request's squared distance to the listener (the main camera's viewed camera, the
// pointer at 0x82C34E98, its position at +8; the origin without one) worked out, and the requests insertion sorted
// nearest first.
void meSortRequestList(sceneSfxListUnit_s* list) {
  const cam::camVirt_s* listener = cam::camMainGetWorkspace()->virtCam;
  const ml::mlVec* ear = listener != nullptr ? &listener->pos : &kOrigin;
  ds::dsLinkedListNode_s* node = list->requestListSentinel.nextPtr;
  if (node == nullptr) {
    return;
  }
  {
    sceneSfxUnit_s* unit = UnitOf(node);
    const ml::mlVec delta = *ear - unit->position;
    unit->distanceSqr = LengthSq(delta);
  }
  node = node->nextPtr;
  while (node != nullptr) {
    sceneSfxUnit_s* unit = UnitOf(node);
    ds::dsLinkedListNode_s* before = node->prevPtr;
    ds::dsLinkedListNode_s* next = node->nextPtr;
    const ml::mlVec offset = *ear - unit->position;
    unit->distanceSqr = LengthSq(offset);
    while (before->prevPtr != nullptr) {
      if (!(unit->distanceSqr < UnitOf(before)->distanceSqr)) {
        break;
      }
      ds::dsLinkedListNode_s* earlier = before->prevPtr;
      ds::meSortAvatars(node, before);
      before = earlier;
    }
    node = next;
  }
}
DETIP_NATIVE(sub_8226D718, meSortRequestList);

// meStartNewSounds(sfx, list): as many requests as the list has room for (its limit less its active units) started,
// nearest first: placed ones through audioMainPlayHashPosDir, flat ones prepared and played. Each that plays joins the
// active units (paused with the workspace) and its avatar is told it started; the rest of the requests are dropped.
void meStartNewSounds(sceneSfxWorkspace_s* sfx, sceneSfxListUnit_s* list) {
  const int32_t active = CountFromHead(&list->activeListSentinel);
  const int32_t pending = CountFromHead(&list->requestListSentinel);
  int32_t room = static_cast<int32_t>(list->sfxLimit - static_cast<uint32_t>(active));
  room = std::min(pending, room);
  sceneSfxMsg_s msg;
  bool msgReady = false;
  for (int32_t i = room; i > 0; --i) {
    sceneSfxUnit_s* unit = UnitOf(list->requestListSentinel.nextPtr);
    SceneListUnlink(&unit->listNode);
    if (unit->is3D != 0) {
      unit->sfxRef = audio::audioMainPlayHashPosDir(&unit->cue.hash, &unit->position, &unit->direction, unit->runTimeVolumeScale);
    } else {
      const float unitVolume = unit->runTimeVolumeScale;
      uint32_t cue = audio::audioPrepare2d(unit->cue.hash, 0);
      if (cue != 0) {
        audio::audioCueSetVolume(cue, unitVolume);
        cue = audio::audioCuePlayPrepared(cue);
      }
      unit->sfxRef = cue;
    }
    if (audio::audioCueGetPlayingStatus(unit->sfxRef) == 0) {
      continue;
    }
    AppendForward(&list->activeListSentinel, &unit->listNode);
    if (sfx->isPaused != 0) {
      audio::audioCuePause(unit->sfxRef, 1);
    }
    if (unit->avatar == nullptr) {
      continue;
    }
    if (!msgReady) {
      obj::objMsgInit(&msg.header, kMsgSfxStarted);
      msgReady = true;
    }
    msg.unit = unit;
    obj::objInstSendMsg(reinterpret_cast<obj::objInst_s*>(unit->avatar.get()), &msg.header);
  }
  for (ds::dsLinkedListNode_s* node = list->requestListSentinel.nextPtr; node != nullptr; node = list->requestListSentinel.nextPtr) {
    SceneListUnlink(node);
  }
}
DETIP_NATIVE(sub_8226D820, meStartNewSounds);

// The workspace's lock, taken through the thread module's nested spin lock functions.
thread::threadSpinLockNested_s* sceneSfxGetLock(sceneSfxWorkspace_s* sfx) {
  return reinterpret_cast<thread::threadSpinLockNested_s*>(&sfx->lock);
}

// One of the workspace's two lists.
sceneSfxListUnit_s* sceneSfxGetList(sceneSfxWorkspace_s* sfx, uint32_t index) {
  return &sfx->lists[index];
}

// How many sound sources the scene has.
int32_t sceneSfxGetNumSoundSources(const sceneSfxWorkspace_s* sfx) {
  return sfx->numSoundSources;
}

// A sound source of the scene.
sceneSfxSoundSource_s* sceneSfxGetSoundSource(sceneSfxWorkspace_s* sfx, int32_t index) {
  return &sfx->soundSourceList[index];
}

// The token of the cue a sound source plays.
uint32_t sceneSfxSoundSourceGetCue(const sceneSfxSoundSource_s* source) {
  return source->cue.hash;
}

// Where a sound source plays.
const ml::mlVec* sceneSfxSoundSourceGetPosition(const sceneSfxSoundSource_s* source) {
  return &source->position;
}

// The cue a sound source plays through, once the scene's load starts it.
void sceneSfxSoundSourceSetSfxRef(sceneSfxSoundSource_s* source, uint32_t cue) {
  source->sfxRef = cue;
}

// The avatar's sounds heard flat (or placed again), whatever its scene.
void sceneSfxSetAvatarSoundsFlat(const avatar::avatarInst_s* avatar, bool flat) {
  FlatAvatars& set = Flat();
  std::lock_guard lock(set.mutex);
  if (flat) {
    set.avatars.insert(avatar);
  } else {
    set.avatars.erase(avatar);
  }
}

}  // namespace detip::native::scene
