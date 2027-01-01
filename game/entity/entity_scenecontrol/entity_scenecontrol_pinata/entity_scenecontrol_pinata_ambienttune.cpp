// entity_scenecontrol_pinata_ambienttune, native: the pinata ambient tune scene controller, the garden's music. Its
// time line of events (fades, pauses, pushes and pops) drives the scene's stream stacks: a main tune of the time of
// day with waits between tunes that fit before dawn or dusk, an ambience, fight and flirt tunes pushed over them,
// a cutscene's freeze, the jukebox's loops and the romance dance's tune. The music player knows the main garden's tune
// and a sub garden's pushed over it.

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/app/app_trap_areas.h"
#include "game/asset/asset.h"
#include "game/db/db.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_ambienttune.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_garden_pending.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_support.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/scene/scene_sfx.h"
#include "game/scene/scene_sfx_types.h"
#include "game/serialise/serialise.h"
#include "game/support/support_pinata_garden_types.h"
#include "ml/ml_fpu.h"

namespace detip::native::entity::scenecontrol {

namespace {

using Inst = entitySceneControlPinataAmbientTuneInst_s;
using Event = entitySceneControlPinataAmbientTuneEvent_s;
using CueList = entitySceneControlPinataAmbientTuneCueList_s;
using TemporaryParams = entitySceneControlPinataAmbientTuneTemporaryParams_s;

constexpr float kStreamStartFade = 0.01f;        // 0x820E62A4
constexpr float kDanceFade = 0.5f;               // 0x820CC70C
constexpr float kDayHours = 24.0f;               // 0x821611D8
constexpr float kDayShare = 1.0f / 24.0f;        // 0x821612BC (0x3D2AAAAB)
constexpr float kDaySeconds = 86400.0f;          // 0x821611B0
constexpr float kFirstWait = 2.0f;               // 0x820E6F80
constexpr float kHoursPerSecond = 1.0f / 3600.0f;  // 0x82161418 (0x3991A2B4)
constexpr uint32_t kMaxQueuedLoops = 16;
constexpr uint32_t kPlayedSlots = 4;
constexpr uint32_t kAppSceneUnits = 5;
constexpr int32_t kNoAppScene = 29;
constexpr int32_t kAppSceneGarden = 1;

static_assert(kDayShare == 0x1.555556p-5f && kHoursPerSecond == 0x1.234568p-12f);

// The serial number of the next event (the word at 0x83A5896C), and whether the main garden was left at night (the
// word at 0x83DBDBE0); both the ambient tune's own globals.
uint32_t& EventSerial() {
  static uint32_t serial = 0;
  return serial;
}

int32_t& LeftAtNight() {
  static int32_t leftAtNight = 0;
  return leftAtNight;
}

int32_t meIsDawnOrDusk(Inst* inst);
void meStartStream(Inst* inst);
int32_t meIsTemporaryEvent(const Inst* inst);
Event* meSetTimeLineEventGeneral(Inst* inst, uint32_t kind, int32_t* stream, const uint32_t* cue, uint32_t pause, float time, float fade, float volume, uint32_t mute);
Event* meSetTimeLineEventPopStream(Inst* inst, int32_t* stream, uint32_t kind, float time);
Event* meSetTimeLineEventPushTune(Inst* inst, int32_t* stream, const uint32_t* cue, uint32_t mute, float time);
void meSetTimeLineEventPushAmbient(Inst* inst, int32_t* stream, const uint32_t* cue);
void meRemoveTimeLineEventsForStream(Inst* inst, const int32_t* stream);
int32_t meIsEnoughTimeRemainingBeforeDawnDuskTransition(Inst* inst, float margin);
void meSetEvent(Inst* inst, uint32_t event);
void meLeavingMainGarden(Inst* inst);
void meGenerateMusicDelay(Inst* inst, float length);
const uint32_t* meGenerateRandomAmbientCue(Inst* inst);
int32_t meShouldStopCurrentAmbience(Inst* inst);
const uint32_t* meGenerateRandomTuneCue(Inst* inst);
void meLoadAmbienceCuelists(Inst* inst, const entitySceneControlPinataAmbientTuneParams_s* params);
void meProcessTimeLineEvent(Inst* inst, Event* event);

// The first event of the tune's time line.
Event* FirstEvent(const Inst* inst) {
  return reinterpret_cast<Event*>(inst->timeLine.nextPtr.get());
}

Event* NextEvent(const Event* event) {
  return reinterpret_cast<Event*>(event->link.nextPtr.get());
}

// The garden clock of the tune's scene.
const pinata::pinataClockState_s* GardenClock(const Inst* inst) {
  return app::appSceneGetClockState(inst->base.scene);
}

// The tune playing: the pushed one, else the base one (null for none).
Inst* CurrentTune() {
  const entitySceneControlPinataAmbientTuneMusicPlayer_s& player = entitySceneControlPinataAmbientTuneGetMusicPlayer();
  Inst* const pushed = player.pushed;
  return pushed != nullptr ? pushed : player.base.get();
}

// meGetSize(sizeInfo): an instance and its parameters (496 and 2384 bytes on the guest).
void meGetSize(obj::objSizeInfo_s* sizeInfo) {
  SetClassSizes<Inst, entitySceneControlPinataAmbientTuneParams_s>(sizeInfo);
}
DETIP_NATIVE(sub_823A1FB0, meGetSize);

// meIsDawnOrDusk(inst): whether the garden's time of day is in the dusk hours or the dawn hours of the tune.
int32_t meIsDawnOrDusk(Inst* inst) {
  const pinata::pinataClockState_s* const time = GardenClock(inst);
  if (support::supportPinataTimeIsBetweenHours(time, inst->duskStart, inst->duskEnd) != 0) {
    return 1;
  }
  return support::supportPinataTimeIsBetweenHours(time, inst->dawnStart, inst->dawnEnd) != 0 ? 1 : 0;
}
DETIP_NATIVE(sub_823A2050, meIsDawnOrDusk);

// meStartStream(inst): with no main stream yet, the stream's time line events removed; the tune playing pushes the
// stream in 0.01 seconds, and the main tune's timer is 0.01.
void meStartStream(Inst* inst) {
  if (inst->mainStream != -1) {
    return;
  }
  meRemoveTimeLineEventsForStream(inst, &inst->mainStream);
  if (inst == CurrentTune()) {
    meSetTimeLineEventPushTune(inst, &inst->mainStream, nullptr, 0, kStreamStartFade);
  }
  inst->mainTuneTimer = kStreamStartFade;
}
DETIP_NATIVE(sub_823A42C0, meStartStream);

// meIsTemporaryEvent(inst): how many of the time line's events belong to one of the two temporary streams.
int32_t meIsTemporaryEvent(const Inst* inst) {
  int32_t count = 0;
  for (const Event* event = FirstEvent(inst); event != nullptr; event = NextEvent(event)) {
    const int32_t* const owner = event->stream;
    if (owner == &inst->fightStream || owner == &inst->flirtStream) {
      ++count;
    }
  }
  return count;
}
DETIP_NATIVE(sub_823A4B98, meIsTemporaryEvent);

// An event taken off the time line (its neighbours joined) and freed.
void RemoveEvent(Event* event) {
  scene::SceneListUnlink(&event->link);
  gl::glMemFree(event);
}

// meSetTimeLineEventGeneral(inst, kind, stream, cue, pause, time, fade, volume, mute): a new event at the end of the
// time line, numbered by the serial count. Returns the event. (The original's three unused register arguments are
// left out.)
Event* meSetTimeLineEventGeneral(Inst* inst, uint32_t kind, int32_t* stream, const uint32_t* cue, uint32_t pause, float time, float fade, float volume, uint32_t mute) {
  Event* const event = static_cast<Event*>(gl::glMemAllocCleared(sizeof(Event)));
  event->time = time;
  event->kind = kind;
  event->fade = fade;
  event->stream = stream;
  event->volume = volume;
  event->cue = cue;
  event->pause = pause;
  const uint32_t serial = EventSerial();
  event->mute = mute;
  event->serial = serial;
  ds::dsLinkedListNode_s* last = &inst->timeLine;
  if (inst->timeLine.nextPtr != nullptr) {
    do {
      last = last->nextPtr;
    } while (last->nextPtr != nullptr);
  }
  EventSerial() = serial + 1;
  last->nextPtr = &event->link;
  event->link.prevPtr = last;
  event->link.nextPtr = nullptr;
  return event;
}
DETIP_NATIVE(sub_823A4E60, meSetTimeLineEventGeneral);

// meSetTimeLineEventPopStream(inst, stream, kind, time): an event of the kind for the stream comes at the time: an
// existing one is brought forward to it (kept when sooner), else one is added. Returns the new event, null when one
// existed (the original leaves the instance in r3 then).
Event* meSetTimeLineEventPopStream(Inst* inst, int32_t* stream, uint32_t kind, float time) {
  for (Event* event = FirstEvent(inst); event != nullptr; event = NextEvent(event)) {
    if (event->stream.get() == stream && static_cast<int32_t>(event->kind) == static_cast<int32_t>(kind)) {
      float when = event->time;
      when = std::min(time, when);
      event->time = when;
      return nullptr;
    }
  }
  return meSetTimeLineEventGeneral(inst, kind, stream, nullptr, 0, time, 0.0f, 0.0f, 0);
}
DETIP_NATIVE(sub_823A4F20, meSetTimeLineEventPopStream);

// meSetTimeLineEventPushTune(inst, stream, cue, mute, time): a tune pushed on a stream at the time. On a temporary
// stream the main stream's pending push is dropped first, its time kept as the main tune's timer; while the main tune
// changes to night its main stream's pops move to the time. Retail quirk: after the drop the original tests the kind
// through guest address 0 (the word at 8, not 3 there), so a dropped push never has its time moved; natively the
// dropped event is skipped. Returns the new event.
Event* meSetTimeLineEventPushTune(Inst* inst, int32_t* stream, const uint32_t* cue, uint32_t mute, float time) {
  if (stream == &inst->flirtStream || stream == &inst->fightStream) {
    Event* event = FirstEvent(inst);
    while (event != nullptr) {
      Event* const current = event;
      event = NextEvent(current);
      if (current->stream.get() != &inst->mainStream) {
        continue;
      }
      if (static_cast<int32_t>(current->kind) == static_cast<int32_t>(kAmbientTuneEventPushTune)) {
        inst->mainTuneTimer = current->time;
        RemoveEvent(current);
        continue;
      }
      if (inst->mainTuneChangingToNight != 0 && static_cast<int32_t>(current->kind) == static_cast<int32_t>(kAmbientTuneEventPopTune)) {
        current->time = time;
      }
    }
  }
  return meSetTimeLineEventGeneral(inst, kAmbientTuneEventPushTune, stream, cue, 0, time, 0.0f, 1.0f, mute);
}
DETIP_NATIVE(sub_823A4FC0, meSetTimeLineEventPushTune);

// meSetTimeLineEventPushAmbient(inst, stream, cue): an ambience pushed on the stream now: the ambience stream's pushes
// still pending (a time below 0, or NaN) are dropped first.
void meSetTimeLineEventPushAmbient(Inst* inst, int32_t* stream, const uint32_t* cue) {
  Event* event = FirstEvent(inst);
  while (event != nullptr) {
    Event* const current = event;
    event = NextEvent(current);
    if (current->stream.get() != &inst->ambientStream || static_cast<int32_t>(current->kind) != static_cast<int32_t>(kAmbientTuneEventPushAmbient)) {
      continue;
    }
    if (!(current->time >= 0.0f)) {
      RemoveEvent(current);
    }
  }
  meSetTimeLineEventGeneral(inst, kAmbientTuneEventPushAmbient, stream, cue, 0, 0.0f, 0.0f, 1.0f, 0);
}
DETIP_NATIVE(sub_823A50D8, meSetTimeLineEventPushAmbient);

// meRemoveTimeLineEventsForStream(inst, stream): every event of the stream dropped; for the main stream each one's
// time is kept as the main tune's timer first.
void meRemoveTimeLineEventsForStream(Inst* inst, const int32_t* stream) {
  Event* event = FirstEvent(inst);
  while (event != nullptr) {
    Event* const current = event;
    event = NextEvent(current);
    if (current->stream.get() != stream) {
      continue;
    }
    if (stream == &inst->mainStream) {
      inst->mainTuneTimer = current->time;
    }
    RemoveEvent(current);
  }
}
DETIP_NATIVE(sub_823A51B8, meRemoveTimeLineEventsForStream);

// The loops waiting in the jukebox's queue (its write index at the capacity is an empty queue).
bool LoopQueued(const entitySceneControlPinataAmbientTuneLoopQueue_s* queue) {
  return queue->write != queue->capacity;
}

uint32_t LoopsQueued(const entitySceneControlPinataAmbientTuneLoopQueue_s* queue) {
  const uint32_t write = queue->write;
  const uint32_t end = queue->capacity;
  const uint32_t read = queue->read;
  return write >= read ? write - read : (end - read) + write;
}

// meIsEnoughTimeRemainingBeforeDawnDuskTransition(inst, margin): whether a tune of `margin` hours still fits before the
// dawn or dusk change: always while the jukebox holds the stream with a loop playing or queued, else when the garden's
// time is in neither the dawn hours (the dawn start less the margin, clamped to 0 to 24, to the dawn end) nor the dusk
// hours (the dusk start less the margin to the dusk end).
int32_t meIsEnoughTimeRemainingBeforeDawnDuskTransition(Inst* inst, float margin) {
  const pinata::pinataClockState_s* const time = GardenClock(inst);
  bool checkHeld = false;
  if (inst->jukebox.loop != 0) {
    checkHeld = true;
  } else {
    const entitySceneControlPinataAmbientTuneLoopQueue_s* const queue = inst->jukebox.queue;
    if (LoopQueued(queue)) {
      checkHeld = LoopsQueued(queue) + 1 != 0;
    }
  }
  if (checkHeld && inst->jukebox.on != 0) {
    return 1;
  }
  const float dawn = inst->dawnStart - margin;
  const float dusk = inst->duskStart - margin;
  const float dawnEnd = inst->dawnEnd;
  const float dawnStart = std::min(std::max(0.0f, dawn), kDayHours);
  if (support::supportPinataTimeIsBetweenHours(time, dawnStart, dawnEnd) != 0) {
    return 0;
  }
  const float duskStart = std::min(std::max(0.0f, dusk), kDayHours);
  return support::supportPinataTimeIsBetweenHours(time, duskStart, inst->duskEnd) == 0 ? 1 : 0;
}
DETIP_NATIVE(sub_823A20B8, meIsEnoughTimeRemainingBeforeDawnDuskTransition);

}  // namespace

// The music player (g_musicPlayer, 0x83D1DCA8), made cleared on first use (native only, unmarked).
entitySceneControlPinataAmbientTuneMusicPlayer_s& entitySceneControlPinataAmbientTuneGetMusicPlayer() {
  static entitySceneControlPinataAmbientTuneMusicPlayer_s* const player = New<entitySceneControlPinataAmbientTuneMusicPlayer_s>();
  return *player;
}

// entitySceneControlPinataAmbientTuneClassFuncGet(): the class table, filled on the first call: the scene controller's
// functions, then the class's own.
obj::objFunc_s* entitySceneControlPinataAmbientTuneClassFuncGet() {
  static SceneControlClassTable table = MakeClassTable();
  return SceneControlClassFuncGet(table, [](scene::sceneControlObjFunc_s& funcs) {
    funcs.__objFunc.getSize = meGetSize;
    funcs.__objFunc.constructor = ConstructSlot<entitySceneControlPinataAmbientTune_meInstConstruct>;
    funcs.__objFunc.destructor = DestructSlot<entitySceneControlPinataAmbientTune_meInstDestruct>;
    funcs.__objFunc.message = SceneControlMessageSlot;
    funcs.tick = TickSlot<entitySceneControlPinataAmbientTune_meInstTick>;
  });
}
DETIP_NATIVE(sub_823A1FC8, entitySceneControlPinataAmbientTuneClassFuncGet);

// entitySceneControlPinataAmbientTuneSetEvent(event): an event for the music. 1, 4 and 5 go to the tune playing; 6 and
// 7 count it into and out of a cutscene, its event 6 on the first and 7 on the last; 8 and 9 count the base tune into
// and out of a fight (event 2), 10 and 11 into and out of a flirt (event 3), neither while the tune is in that state or
// a cutscene. The original returns whatever the tune's meSetEvent left in r3; natively nothing is returned.
void entitySceneControlPinataAmbientTuneSetEvent(uint32_t event) {
  const entitySceneControlPinataAmbientTuneMusicPlayer_s& player = entitySceneControlPinataAmbientTuneGetMusicPlayer();
  Inst* const base = player.base;
  Inst* const current = CurrentTune();
  if (current == nullptr) {
    return;
  }
  // Counts `count` up and sets `state` unless the tune is in it already or in a cutscene.
  const auto enter = [](Inst* tune, int32_t& count, int32_t state) {
    const int32_t now = tune->currentEvent;
    ++count;
    if (now == state || now == kAmbientTuneStateCutscene) {
      return;
    }
    meSetEvent(tune, static_cast<uint32_t>(state));
  };
  // Counts `count` down while above 0.
  const auto leave = [](int32_t& count) {
    if (count > 0) {
      --count;
    }
  };
  switch (static_cast<int32_t>(event)) {
    case 1:
    case 4:
    case 5:
      meSetEvent(current, event);
      return;
    case 6: {
      const int32_t state = current->currentEvent;
      ++current->cutsceneRefCount;
      if (state != kAmbientTuneStateCutscene) {
        meSetEvent(current, static_cast<uint32_t>(kAmbientTuneStateCutscene));
      }
      return;
    }
    case 7: {
      const int32_t count = current->cutsceneRefCount;
      if (count <= 0) {
        return;
      }
      current->cutsceneRefCount = count - 1;
      if (count - 1 == 0) {
        meSetEvent(current, static_cast<uint32_t>(kAmbientTuneStateResume));
      }
      return;
    }
    case 8:
      if (base != nullptr) {
        enter(base, base->fightRefCount, kAmbientTuneStateFight);
      }
      return;
    case 9:
      if (base != nullptr) {
        leave(base->fightRefCount);
      }
      return;
    case 10:
      if (base != nullptr) {
        enter(base, base->flirtRefCount, kAmbientTuneStateFlirt);
      }
      return;
    case 11:
      if (base != nullptr) {
        leave(base->flirtRefCount);
      }
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_823A3F60, entitySceneControlPinataAmbientTuneSetEvent);

// entitySceneControlPinataAmbientTuneStartRomanceDanceTune(cue): the romance dance's tune (*cue) played at full volume
// in the base tune's dance slot (its cue id kept and its fade 0.5), the one playing there stopped first. Returns the
// cue playing (its handle), 0 when it could not be prepared. Retail quirk: without a base tune the cue is written to guest
// address 0; natively it is not kept anywhere then.
uint32_t entitySceneControlPinataAmbientTuneStartRomanceDanceTune(const uint32_t* cue) {
  entitySceneControlPinataAmbientTuneMusicPlayer_s& player = entitySceneControlPinataAmbientTuneGetMusicPlayer();
  uint32_t* slot = nullptr;
  Inst* const base = player.base;
  if (base != nullptr) {
    slot = &base->matingAudio.cue;
    base->matingAudio.mateTuneCue = *cue;
    base->matingAudio.mateTuneTimeout = kDanceFade;
    Inst* const tune = player.base;
    if (tune != nullptr && audio::audioCueGetPlayingStatus(tune->matingAudio.cue) != 0) {
      Inst* const again = player.base;
      if (again != nullptr) {
        audio::audioCueStop(again->matingAudio.cue, 0);
        again->matingAudio.cue = 0;
      }
    }
  }
  const uint32_t prepared = audio::audioPrepare2d(*cue, 0);
  if (prepared == 0) {
    if (slot != nullptr) {
      *slot = 0;
    }
    return 0;
  }
  audio::audioCueSetVolume(prepared, 1.0f);
  const uint32_t playing = audio::audioCuePlayPrepared(prepared);
  if (slot != nullptr) {
    *slot = playing;
  }
  return playing;
}
DETIP_NATIVE(sub_823A40F0, entitySceneControlPinataAmbientTuneStartRomanceDanceTune);

// entitySceneControlPinataAmbientTuneLeaveGarden(): the tune playing leaves its garden: from the main garden it leaves
// the main garden; from a sub garden its main and ambience streams (when it has them) each get a fade out now.
void entitySceneControlPinataAmbientTuneLeaveGarden() {
  Inst* const tune = CurrentTune();
  if (tune == nullptr) {
    return;
  }
  const int32_t mode = tune->mode;
  if (mode == kAmbientTuneModeMainGarden) {
    meLeavingMainGarden(tune);
    return;
  }
  if (mode <= 32 || mode > 34) {
    return;
  }
  if (tune->mainStream != -1) {
    meSetTimeLineEventGeneral(tune, kAmbientTuneEventFadeOut, &tune->mainStream, nullptr, 0, 0.0f, 1.0f, 0.0f, 0);
  }
  if (tune->ambientStream != -1) {
    meSetTimeLineEventGeneral(tune, kAmbientTuneEventFadeOut, &tune->ambientStream, nullptr, 0, 0.0f, 1.0f, 0.0f, 0);
  }
}
DETIP_NATIVE(sub_823A41C0, entitySceneControlPinataAmbientTuneLeaveGarden);

// ambientTuneSetHeld(held): the base tune in the main garden holds its main stream for the jukebox (or lets it go):
// holding pops the stream now unless a loop is playing and starts it again; letting go pops it when a loop is playing,
// which then ends.
void ambientTuneSetHeld(uint32_t held) {
  Inst* const tune = entitySceneControlPinataAmbientTuneGetMusicPlayer().base;
  if (tune == nullptr || tune->mode != kAmbientTuneModeMainGarden || tune->jukebox.on == held) {
    return;
  }
  if (held != 0) {
    if (tune->jukebox.loop == 0 && tune->mainStream != -1) {
      meSetTimeLineEventPopStream(tune, &tune->mainStream, kAmbientTuneEventPopTune, 0.0f);
    }
    meStartStream(tune);
    tune->jukebox.on = held;
    return;
  }
  if (tune->jukebox.loop != 0) {
    if (tune->mainStream != -1) {
      meSetTimeLineEventPopStream(tune, &tune->mainStream, kAmbientTuneEventPopTune, 0.0f);
    }
    tune->jukebox.loop = 0;
  }
  tune->jukebox.on = held;
}
DETIP_NATIVE(sub_823A4358, ambientTuneSetHeld);

namespace {

// The ambience's stack popped.
void PopAmbience(Inst* inst) {
  scene::mePopRefAtHeadOfStack(inst->streams, scene::sceneStreamGetAmbientStack(inst->streams));
}

// A stream of the scene's stream workspace.
scene::sceneStream_s& StreamOf(const Inst* inst, int32_t ref) {
  return inst->streams->streams[ref];
}

// The cue list's data closed.
void CloseCueList(const CueList& list) {
  asset::assetManCloseData(list.list);
}

}  // namespace

// entitySceneControlPinataAmbientTune_meInstDestruct(inst): the tune's state off and its ambience popped, its time line
// freed (the head left as it was), its cue lists closed (the four always, the fight and flirt ones when loaded), its
// loop queue freed, and the music player forgets it.
void entitySceneControlPinataAmbientTune_meInstDestruct(entitySceneControlPinataAmbientTuneInst_s* inst) {
  meSetEvent(inst, static_cast<uint32_t>(kAmbientTuneStateOff));
  if (inst->ambientStream != -1) {
    PopAmbience(inst);
  }
  Event* event = FirstEvent(inst);
  while (event != nullptr) {
    Event* const current = event;
    event = NextEvent(current);
    gl::glMemFree(current);
  }
  CloseCueList(inst->dayAmbience);
  CloseCueList(inst->nightAmbience);
  CloseCueList(inst->dayTunes);
  CloseCueList(inst->nightTunes);
  const db::dbAudioCueList_s* const fight = inst->fightTunes.list;
  inst->dayAmbience.list = nullptr;
  inst->nightAmbience.list = nullptr;
  inst->dayTunes.list = nullptr;
  inst->nightTunes.list = nullptr;
  if (fight != nullptr) {
    asset::assetManCloseData(fight);
    inst->fightTunes.list = nullptr;
  }
  if (inst->flirtTunes.list != nullptr) {
    CloseCueList(inst->flirtTunes);
    inst->flirtTunes.list = nullptr;
  }
  gl::glMemFree(inst->jukebox.queue);
  entitySceneControlPinataAmbientTuneMusicPlayer_s& player = entitySceneControlPinataAmbientTuneGetMusicPlayer();
  const int32_t mode = inst->mode;
  if (mode == kAmbientTuneModeMainGarden) {
    player.base = nullptr;
  } else if (mode > 32 && mode <= 34) {
    player.pushed = nullptr;
  }
}
DETIP_NATIVE(sub_823A3328, entitySceneControlPinataAmbientTune_meInstDestruct);

namespace {

// meCheckTemporaryTunesAreFinished(inst): 1 when neither temporary stream is in use; else the first one in use is
// ended (a fade out over its tune fade out, and a pop at that time) unless its pop is already on the time line.
// Returns 0 then.
int32_t meCheckTemporaryTunesAreFinished(Inst* inst) {
  int32_t* stream = &inst->fightStream;
  const float* fade = &inst->fightParams.tuneFadeOut;
  if (inst->fightStream == -1) {
    stream = &inst->flirtStream;
    fade = &inst->flirtParams.tuneFadeOut;
    if (inst->flirtStream == -1) {
      return 1;
    }
  }
  int32_t pops = 0;
  for (const Event* event = FirstEvent(inst); event != nullptr; event = NextEvent(event)) {
    if (event->stream.get() == stream && static_cast<int32_t>(event->kind) == static_cast<int32_t>(kAmbientTuneEventPopTune)) {
      ++pops;
    }
  }
  if (pops != 0) {
    return 0;
  }
  meSetTimeLineEventGeneral(inst, kAmbientTuneEventFadeOut, stream, nullptr, 0, 0.0f, *fade, 0.0f, 0);
  meSetTimeLineEventPopStream(inst, stream, kAmbientTuneEventPopTune, *fade);
  return 0;
}
DETIP_NATIVE(sub_823A3B50, meCheckTemporaryTunesAreFinished);

// meTickAmbientSounds(inst): with the ambience on and none playing, the tune playing picks a random ambient cue,
// pushes it and fades it in over the fade out length. A playing ambience whose cue ended is popped; one that should
// stop fades out and pops then.
void meTickAmbientSounds(Inst* inst) {
  int32_t* const stream = &inst->ambientStream;
  if (inst->playAmbientSounds != 0 && inst->ambientStream == -1 && inst == CurrentTune()) {
    meGenerateRandomAmbientCue(inst);
    meSetTimeLineEventPushAmbient(inst, stream, inst->ambientCue);
    meSetTimeLineEventGeneral(inst, kAmbientTuneEventFadeIn, stream, nullptr, 0, 0.0f, inst->fadeOutLength, 1.0f, 0);
  }
  const int32_t cue = inst->ambientStream;
  if (cue == -1) {
    return;
  }
  if (StreamOf(inst, cue).playing == 0) {
    PopAmbience(inst);
    return;
  }
  if (meShouldStopCurrentAmbience(inst) == 0) {
    return;
  }
  meSetTimeLineEventGeneral(inst, kAmbientTuneEventFadeOut, stream, nullptr, 0, 0.0f, inst->fadeOutLength, 0.0f, 0);
  meSetTimeLineEventPopStream(inst, stream, kAmbientTuneEventPopAmbient, inst->fadeOutLength);
}
DETIP_NATIVE(sub_823A3C98, meTickAmbientSounds);

// meLeavingMainGarden(inst): the stream of the tune's state (the fight's in state 2, the flirt's in 3, else the main
// one) and its ambience get a fade out now; whether the garden is at night (between the dusk end and the dawn start)
// is kept for the return.
void meLeavingMainGarden(Inst* inst) {
  const int32_t state = inst->currentEvent;
  int32_t* stream = &inst->mainStream;
  if (state == kAmbientTuneStateFight) {
    stream = &inst->fightStream;
  } else if (state == kAmbientTuneStateFlirt) {
    stream = &inst->flirtStream;
  }
  if (*stream != -1) {
    meSetTimeLineEventGeneral(inst, kAmbientTuneEventFadeOut, stream, nullptr, 0, 0.0f, 1.0f, 0.0f, 0);
  }
  if (inst->ambientStream != -1) {
    meSetTimeLineEventGeneral(inst, kAmbientTuneEventFadeOut, &inst->ambientStream, nullptr, 0, 0.0f, 1.0f, 0.0f, 0);
  }
  const float from = inst->duskEnd;
  const float to = inst->dawnStart;
  LeftAtNight() = support::supportPinataTimeIsBetweenHours(GardenClock(inst), from, to);
}
DETIP_NATIVE(sub_823A47C8, meLeavingMainGarden);

// meTickTimeLineEvents(inst): every event's time runs down by the frame's seconds; one that is due (below 0) is
// processed and dropped, unless a cutscene is allocated or it is a push on a temporary stream while more than one
// temporary event is pending. Retail quirk: an event whose time is NaN is never due. The temporary stream test
// compares the stream refs' values, so with both temporary streams and the event's stream at -1 it holds too.
void meTickTimeLineEvents(Inst* inst) {
  Event* event = FirstEvent(inst);
  if (event == nullptr) {
    return;
  }
  const float step = app::appGetDeltaTick();
  while (event != nullptr) {
    Event* const current = event;
    event = NextEvent(current);
    current->time -= step;
    if (!(current->time < 0.0f)) {
      continue;
    }
    bool process = true;
    const int32_t stream = *current->stream;
    if ((stream == inst->fightStream || stream == inst->flirtStream) && static_cast<int32_t>(current->kind) == static_cast<int32_t>(kAmbientTuneEventPushTune) && meIsTemporaryEvent(inst) > 1) {
      process = false;
    }
    if (app::appGetAllocatedCutscenes() != 0 || !process) {
      continue;
    }
    meProcessTimeLineEvent(inst, current);
    RemoveEvent(current);
  }
}
DETIP_NATIVE(sub_823A4A80, meTickTimeLineEvents);

// An hour of the day as a share of the day clamped to 0 to 1 as the original does (a NaN share is 1).
float ClampDayShare(float hours) {
  const float share = hours * kDayShare;
  return !(share <= 1.0f) ? 1.0f : std::max(0.0f, share);
}

// Whether `hour` lies outside the window from the clock's time of day a frame ago to now, as
// meShouldStopCurrentAmbience tests it (an empty window holds every hour).
bool OutsideWindow(const pinata::pinataClockState_s* clock, float hour) {
  const float seconds = ClampDayShare(hour) * kDaySeconds;
  const float now = pinata::pinataClockStateGetSecondsOfDay(clock);
  const float end = pinata::pinataClockStateGetSecondsOfDayBefore(clock);
  if (now == end) {
    return false;
  }
  if (now <= end) {
    if (seconds >= end) {
      return true;
    }
  } else if (seconds < end) {
    return false;
  }
  return seconds < now;
}

// meGenerateMusicDelay(inst, length): the wait before the next tune: random between the shortest and the time left
// until the next dawn or dusk change less the tune's length (as a share of the day's length), at most the longest
// wait. Back in a sub garden the first wait is 2 seconds.
void meGenerateMusicDelay(Inst* inst, float length) {
  const float dusk = inst->duskStart;
  const float dawn = inst->dawnStart;
  const pinata::pinataClockState_s* const clock = GardenClock(inst);
  const int32_t day = support::supportPinataTimeIsBetweenHours(clock, dawn, dusk);
  const int32_t night = support::supportPinataTimeIsBetweenHours(clock, dusk, dawn);
  float change = dusk;
  if (night != 0) {
    change = dawn;
  }
  if (day != 0) {
    change = dusk;
  }
  const float until = change - length;
  const float clamped = ClampDayShare(until);
  const float now = pinata::pinataClockStateGetSecondsOfDay(clock);
  const float dayLength = pinata::pinataClockStateGetDayLength(clock);
  const float longest = inst->maxDelay;
  const float left = (clamped * kDaySeconds - now) / dayLength;
  const float most = std::min(left, longest);
  const float shortest = inst->minDelay;
  if (!(most <= shortest)) {
    const float unit = ml::mlRndInstStepOneToTwo(ml::mlRndGetGlobalPtr()) - 1.0f;
    inst->mainTuneTimer = shortest + (most - shortest) * unit;
  } else {
    inst->mainTuneTimer = shortest;
  }
  const int32_t mode = inst->mode;
  if ((mode == kAmbientTuneModeSubGardenA || mode == kAmbientTuneModeSubGardenB) && inst->firstWait != 0) {
    inst->firstWait = 0;
    inst->mainTuneTimer = kFirstWait;
  }
}
DETIP_NATIVE(sub_823A21D0, meGenerateMusicDelay);

// A random index of `count` (the global seed stepped once), truncated toward zero.
int32_t RandomIndex(int32_t count) {
  const float unit = ml::mlRndInstStepOneToTwo(ml::mlRndGetGlobalPtr()) - 1.0f;
  return ml::fpu::ConvertToInt32TowardZero(static_cast<double>(unit * static_cast<float>(count)));
}

// meGenerateRandomAmbientCue(inst): the ambience list of the time of day (the day one between the dawn start and the
// dusk start, the night one otherwise, the night flag kept) and a random cue of it, moved on from the last one picked
// when the list has more than one. Returns the cue's entry.
const uint32_t* meGenerateRandomAmbientCue(Inst* inst) {
  const bool day = support::supportPinataTimeIsBetweenHours(GardenClock(inst), inst->dawnStart, inst->duskStart) != 0;
  inst->ambientList = day ? &inst->dayAmbience : &inst->nightAmbience;
  inst->ambientNight = day ? 0u : 1u;
  const int32_t count = inst->ambientList->count;
  int32_t pick = RandomIndex(count);
  if (count > 1) {
    bool moved = false;
    for (int32_t i = 0; i < count && !moved; ++i) {
      if (pick != inst->ambientCueIndex) {
        moved = true;
      } else if (++pick >= count) {
        pick = 0;
      }
    }
  }
  inst->ambientCueIndex = pick;
  const uint32_t* const entry = db::dbAudioCueListGetCue(inst->ambientList->list, static_cast<int32_t>(pick));
  inst->ambientCue = entry;
  return entry;
}
DETIP_NATIVE(sub_823A2370, meGenerateRandomAmbientCue);

// meShouldStopCurrentAmbience(inst): whether the ambience playing should stop: when the dawn or dusk start hour fell
// in the clock's last step, or, outside dawn and dusk with nothing of the ambience on the time line, when the time of
// day (night from the dusk end to the dawn start) no longer matches its list.
int32_t meShouldStopCurrentAmbience(Inst* inst) {
  const float dawn = inst->dawnStart;
  const pinata::pinataClockState_s* const clock = GardenClock(inst);
  if (OutsideWindow(clock, dawn) || OutsideWindow(clock, inst->duskStart)) {
    return 1;
  }
  if (meIsDawnOrDusk(inst) != 0) {
    return 0;
  }
  for (const Event* event = FirstEvent(inst); event != nullptr; event = NextEvent(event)) {
    if (event->stream.get() == &inst->ambientStream) {
      return 0;
    }
  }
  const int32_t night = support::supportPinataTimeIsBetweenHours(clock, inst->duskEnd, dawn);
  return night != static_cast<int32_t>(inst->ambientNight) ? 1 : 0;
}
DETIP_NATIVE(sub_823A3DE0, meShouldStopCurrentAmbience);

// The jukebox's queue entry at `index`.
uint32_t& QueueEntry(entitySceneControlPinataAmbientTuneLoopQueue_s* queue, uint32_t index) {
  return *reinterpret_cast<uint32_t*>(queue->data.get() + static_cast<std::size_t>(queue->entrySize) * index);
}

}  // namespace

// ambientTuneQueueLoop(cue): the base tune in the main garden, in a garden with loops allowed, queues the loop cue
// (when it exists and fewer than 16 are queued): a playing main stream is popped now unless a loop plays, the cue goes
// in at the next write index (an empty queue starts over at 0) and the stream starts. Returns 1 when queued. The
// original traps on a zero capacity, which the queue never has.
int32_t ambientTuneQueueLoop(const uint32_t* cue) {
  Inst* const tune = entitySceneControlPinataAmbientTuneGetMusicPlayer().base;
  if (tune == nullptr || tune->mode != kAmbientTuneModeMainGarden) {
    return 0;
  }
  app::appScene_s* const scene = garden::gardenMainGetTopMostGardenScene();
  garden::gardenMain_s* const garden = scene != nullptr ? scene::scenePinataGetGardenMain(app::appSceneGetPinata(scene)) : nullptr;
  if (garden::gardenMainGetLoopsAllowed(garden) <= 0) {
    return 0;
  }
  if ((audio::audioCueExists(*cue) & 0xFFu) == 0) {
    return 0;
  }
  entitySceneControlPinataAmbientTuneLoopQueue_s* const queue = tune->jukebox.queue;
  if (LoopQueued(queue) && LoopsQueued(queue) + 1 >= kMaxQueuedLoops) {
    return 0;
  }
  if (tune->jukebox.loop == 0 && tune->mainStream != -1) {
    meSetTimeLineEventPopStream(tune, &tune->mainStream, kAmbientTuneEventPopTune, 0.0f);
  }
  entitySceneControlPinataAmbientTuneLoopQueue_s* const ring = tune->jukebox.queue;
  const uint32_t size = ring->capacity;
  const uint32_t last = ring->write;
  if (last == size) {
    ring->read = 0;
    ring->write = 0;
  } else {
    const int32_t next = static_cast<int32_t>(last) + 1;
    ring->write = static_cast<uint16_t>(size != 0 ? next % static_cast<int32_t>(size) : next);
  }
  QueueEntry(ring, ring->write) = *cue;
  meStartStream(tune);
  return 1;
}
DETIP_NATIVE(sub_823A4450, ambientTuneQueueLoop);

// meReturningToMainGarden(inst): back in the main garden. When the time of day changed since it was left, or the tune
// playing has no time left for a tune or the ambience before dawn or dusk, the main stream and the ambience are popped
// now. The stream of the tune's state that was kept (the temporary ones always) and the ambience fade back in over
// their volumes. The times are the tune playing's, the streams the instance's, as in the original.
void meReturningToMainGarden(entitySceneControlPinataAmbientTuneInst_s* inst) {
  Inst* const tune = CurrentTune();
  bool keepMain = true;
  bool keepAmbience = true;
  const int32_t night = support::supportPinataTimeIsBetweenHours(GardenClock(tune), tune->duskEnd, tune->dawnStart);
  bool popMain = true;
  bool popAmbience = true;
  if (night == LeftAtNight()) {
    popMain = meIsEnoughTimeRemainingBeforeDawnDuskTransition(tune, inst->requiredTimeRemainingTune) == 0;
    popAmbience = meIsEnoughTimeRemainingBeforeDawnDuskTransition(tune, inst->requiredTimeRemainingAmbient) == 0;
  }
  if (popMain) {
    if (inst->mainStream != -1) {
      meSetTimeLineEventPopStream(inst, &inst->mainStream, kAmbientTuneEventPopTune, 0.0f);
    }
    keepMain = false;
  }
  if (popAmbience) {
    if (inst->ambientStream != -1) {
      meSetTimeLineEventPopStream(inst, &inst->ambientStream, kAmbientTuneEventPopAmbient, 0.0f);
    }
    keepAmbience = false;
  }
  const int32_t state = inst->currentEvent;
  int32_t* stream = &inst->mainStream;
  float volume = inst->mainTuneVolume;
  bool fadeIn = keepMain;
  if (state == kAmbientTuneStateFight) {
    stream = &inst->fightStream;
    volume = inst->fightTuneVolume;
    fadeIn = true;
  } else if (state == kAmbientTuneStateFlirt) {
    stream = &inst->flirtStream;
    volume = inst->flirtTuneVolume;
    fadeIn = true;
  }
  if (fadeIn && *stream != -1) {
    meSetTimeLineEventGeneral(inst, kAmbientTuneEventFadeIn, stream, nullptr, 0, 0.0f, 1.0f, volume, 0);
  }
  if (keepAmbience && inst->ambientStream != -1) {
    meSetTimeLineEventGeneral(inst, kAmbientTuneEventFadeIn, &inst->ambientStream, nullptr, 0, 0.0f, 1.0f, inst->ambientVolume, 0);
  }
}
DETIP_NATIVE(sub_823A48C8, meReturningToMainGarden);

namespace {

// Whether the garden's time is in the night hours (from the dusk's end to the dawn's start).
int32_t IsNight(const Inst* inst) {
  return support::supportPinataTimeIsBetweenHours(GardenClock(inst), inst->duskEnd, inst->dawnStart);
}

// The recently played tune cues of the time of day, and how many of its 4 slots count: one less than the tune list's
// cues, at most 4.
int32_t* PlayedCues(Inst* inst) {
  return inst->mainTuneNight != 0 ? inst->prevPlayedTuneCuesNight : inst->prevPlayedTuneCuesDay;
}

int32_t PlayedSlots(const Inst* inst) {
  const int32_t slots = inst->tuneList->count - 1;
  return std::min(static_cast<int32_t>(kPlayedSlots), slots);
}

bool RecentlyPlayed(Inst* inst, int32_t cue) {
  const int32_t* const played = PlayedCues(inst);
  const int32_t slots = PlayedSlots(inst);
  for (int32_t i = 0; i < slots; ++i) {
    if (played[i] == cue) {
      return true;
    }
  }
  return false;
}

// A slot of the played cues by index, as the original addresses it: an index below 0 lands on the words before the
// slots (the fight parameters' last words for the day's, the day's last slots for the night's), which hold no
// pointers in either layout.
int32_t& PlayedSlot(Inst* inst, int32_t* played, int32_t index) {
  uint8_t* const base = reinterpret_cast<uint8_t*>(inst) + (reinterpret_cast<uint8_t*>(played) - reinterpret_cast<uint8_t*>(inst));
  return *reinterpret_cast<int32_t*>(base + static_cast<std::ptrdiff_t>(index) * 4);
}

// meGenerateRandomTuneCue(inst): the next tune cue. With the jukebox on and a loop queued, the loop at the queue's read
// index becomes the loop playing and the cue; the read index steps on (the original traps on a zero capacity, which the
// queue never has). Else a random cue of the tune list of the time of day, moved on past the ones played lately, which
// it joins (the oldest dropped when the slots are full). Returns the cue's entry. Retail quirk: with a tune list of one
// cue or none the played cue is written one or two words before the slots.
const uint32_t* meGenerateRandomTuneCue(Inst* inst) {
  entitySceneControlPinataAmbientTuneLoopQueue_s* const queue = inst->jukebox.queue;
  if (LoopQueued(queue) && inst->jukebox.on != 0) {
    const uint32_t* const loop = &inst->jukebox.loop;
    inst->jukebox.loop = QueueEntry(queue, queue->read);
    const uint32_t read = queue->read;
    if (read == queue->write) {
      queue->write = queue->capacity;
      inst->tuneCue = loop;
      inst->tuneCueIndex = 0;
      return loop;
    }
    const uint32_t capacity = queue->capacity;
    const int32_t next = static_cast<int32_t>(read) + 1;
    queue->read = static_cast<uint16_t>(capacity != 0 ? next % static_cast<int32_t>(capacity) : next);
    inst->tuneCue = loop;
    inst->tuneCueIndex = 0;
    return loop;
  }
  const bool night = IsNight(inst) != 0;
  inst->tuneList = night ? &inst->nightTunes : &inst->dayTunes;
  inst->mainTuneNight = night ? 1u : 0u;
  const int32_t count = inst->tuneList->count;
  int32_t pick = RandomIndex(count);
  if (count > 1) {
    for (int32_t i = 0; i < count; ++i) {
      if (!RecentlyPlayed(inst, pick)) {
        break;
      }
      if (++pick >= count) {
        pick = 0;
      }
    }
  }
  int32_t* const played = PlayedCues(inst);
  const int32_t last = PlayedSlots(inst) - 1;
  int32_t top = last;
  while (top >= 0 && played[top] == -1) {
    --top;
  }
  if (top == last) {
    if (top > 0) {
      std::memmove(played, played + 1, static_cast<std::size_t>(top) * 4);
    }
    PlayedSlot(inst, played, top) = pick;
  } else {
    PlayedSlot(inst, played, top + 1) = pick;
  }
  inst->tuneCueIndex = pick;
  const uint32_t* const entry = db::dbAudioCueListGetCue(inst->tuneList->list, static_cast<int32_t>(pick));
  inst->tuneCue = entry;
  return entry;
}
DETIP_NATIVE(sub_823A24C8, meGenerateRandomTuneCue);

// meSetEvent(inst, event): the tune's state changes to the event, nothing when it is in it already. Leaving a fight or
// flirt (other than for a cutscene) drops its stream's events and fades it out and pops it over its tune fade out;
// leaving the main tune for one fades the main stream (and the ambience when muted) out and pauses it, or, for a plain
// change, pops it now. Then the event: 0 stops everything (the main stream's events and the whole tune stack), 1 ends
// the temporary tunes and fades the main tune (and ambience) back in, 2 and 3 push a random fight or flirt tune over
// the other, 4 and 5 switch the ambience on and off, 6 freezes the state for a cutscene and pauses the tune stack, 7
// resumes it into the flirt, fight or main state its counts call for. The original returns what it last left in r3;
// natively nothing is returned.
void meSetEvent(Inst* inst, uint32_t event) {
  const int32_t state = inst->currentEvent;
  const int32_t next = static_cast<int32_t>(event);
  if (next == state) {
    return;
  }
  int32_t* const mainStream = &inst->mainStream;
  int32_t* const ambient = &inst->ambientStream;
  int32_t* const fight = &inst->fightStream;
  int32_t* const flirt = &inst->flirtStream;
  const auto add = [inst](uint32_t kind, int32_t* stream, uint32_t pause, float time, float fade, float volume) {
    meSetTimeLineEventGeneral(inst, kind, stream, nullptr, pause, time, fade, volume, 0);
  };
  const auto pop = [inst](int32_t* stream, float time) {
    meSetTimeLineEventPopStream(inst, stream, kAmbientTuneEventPopTune, time);
  };

  // The fades of the change: leaving a fight or flirt uses its own parameters, entering one from the main tune the new
  // one's.
  float fadeOut = 0.0f;
  float fadeIn = 0.0f;
  bool muteAmbient = false;
  bool unmuteAmbient = false;
  if (state == kAmbientTuneStateFight) {
    fadeOut = inst->fightParams.tuneFadeOut;
    fadeIn = inst->fightParams.ambientTuneFadeIn;
    unmuteAmbient = inst->fightParams.muteAmbient != 0;
  } else if (state == kAmbientTuneStateFlirt) {
    fadeOut = inst->flirtParams.tuneFadeOut;
    fadeIn = inst->flirtParams.ambientTuneFadeIn;
    unmuteAmbient = inst->flirtParams.muteAmbient != 0;
  } else if (next == kAmbientTuneStateFight) {
    if (state == kAmbientTuneStateMain) {
      fadeOut = inst->fightParams.ambientTuneFadeOut;
      fadeIn = inst->fightParams.tuneFadeIn;
      inst->playingTemporaryTune = 1;
      muteAmbient = inst->fightParams.muteAmbient != 0;
    }
  } else if (next == kAmbientTuneStateFlirt && state == kAmbientTuneStateMain) {
    fadeOut = inst->flirtParams.ambientTuneFadeOut;
    inst->playingTemporaryTune = 1;
    muteAmbient = inst->flirtParams.muteAmbient != 0;
  }

  if (state == kAmbientTuneStateMain) {
    if (inst->playingTemporaryTune != 0) {
      if (inst->mainStream != -1) {
        add(kAmbientTuneEventFadeOut, mainStream, 0, 0.0f, fadeOut, 0.0f);
        if (inst->mainTuneChangingToNight == 0) {
          add(kAmbientTuneEventPause, mainStream, 1, fadeOut, 0.0f, 0.0f);
        }
        if (muteAmbient) {
          add(kAmbientTuneEventFadeOut, ambient, 0, 0.0f, fadeOut, 0.0f);
          if (inst->mainTuneChangingToNight == 0) {
            add(kAmbientTuneEventPause, ambient, 1, fadeOut, 0.0f, 0.0f);
          }
        }
      }
    } else if (next != kAmbientTuneStateCutscene && inst->mainStream != -1) {
      pop(mainStream, 0.0f);
    }
  } else if (state > kAmbientTuneStateMain && state <= kAmbientTuneStateFlirt && next != kAmbientTuneStateCutscene) {
    // The temporary stream's events dropped (the inlined meRemoveTimeLineEventsForStream), then it fades out and pops.
    int32_t* const stream = state == kAmbientTuneStateFight ? fight : flirt;
    Event* node = FirstEvent(inst);
    while (node != nullptr) {
      Event* const current = node;
      node = NextEvent(current);
      if (current->stream.get() == stream) {
        RemoveEvent(current);
      }
    }
    if (*stream != -1) {
      add(kAmbientTuneEventFadeOut, stream, 0, 0.0f, fadeOut, 0.0f);
      pop(stream, fadeOut);
    }
  }

  scene::sceneStreamWorkspace_s* const streams = inst->streams;
  switch (event) {
    case 0:
      inst->currentEvent = kAmbientTuneStateOff;
      meRemoveTimeLineEventsForStream(inst, mainStream);
      while (scene::sceneStreamGetTuneCount(streams) != 0) {
        scene::mePopRefAtHeadOfStack(streams, scene::sceneStreamGetTuneStack(streams));
      }
      return;
    case 1: {
      inst->currentEvent = kAmbientTuneStateMain;
      if (inst->fightStream != -1 && meIsTemporaryEvent(inst) == 0) {
        const float fade = inst->fightParams.tuneFadeOut;
        add(kAmbientTuneEventFadeOut, fight, 0, 0.0f, fade, 0.0f);
        pop(fight, inst->fightParams.tuneFadeOut);
      }
      if (inst->flirtStream != -1 && meIsTemporaryEvent(inst) == 0) {
        const float fade = inst->flirtParams.tuneFadeOut;
        add(kAmbientTuneEventFadeOut, flirt, 0, 0.0f, fade, 0.0f);
        pop(flirt, inst->flirtParams.tuneFadeOut);
      }
      if (inst->playingTemporaryTune == 0) {
        return;
      }
      if (inst->mainStream != -1) {
        add(kAmbientTuneEventPause, mainStream, 0, fadeOut, 0.0f, 0.0f);
        add(kAmbientTuneEventFadeIn, mainStream, 0, fadeOut, fadeIn, inst->mainTuneVolume);
        if (unmuteAmbient) {
          add(kAmbientTuneEventPause, ambient, 0, fadeOut, 0.0f, 0.0f);
          add(kAmbientTuneEventFadeIn, ambient, 0, fadeOut, fadeIn, inst->ambientVolume);
        }
      }
      inst->playingTemporaryTune = 0;
      return;
    }
    case 2:
    case 3: {
      // A fight pushes on its own stream over the flirt's, a flirt on its own over the fight's.
      const bool isFight = event == 2;
      int32_t* const own = isFight ? fight : flirt;
      int32_t* const other = isFight ? flirt : fight;
      Ptr<const uint32_t>& cueField = isFight ? inst->fightCue : inst->flirtCue;
      inst->currentEvent = static_cast<int32_t>(event);
      cueField = db::dbAudioCueListGetRandomCueFromList(isFight ? inst->fightTunes.list.get() : inst->flirtTunes.list.get());
      meRemoveTimeLineEventsForStream(inst, other);
      if (*other != -1) {
        add(kAmbientTuneEventFadeOut, other, 0, 0.0f, fadeOut, 0.0f);
        pop(other, fadeOut);
      }
      if (*own != -1) {
        return;
      }
      meRemoveTimeLineEventsForStream(inst, own);
      const uint32_t mute = (isFight ? inst->fightParams : inst->flirtParams).muteAmbient;
      const uint32_t* const cue = cueField;
      if (inst != CurrentTune()) {
        return;
      }
      meSetTimeLineEventPushTune(inst, own, cue, mute, fadeOut);
      return;
    }
    case 4:
      inst->playAmbientSounds = 1;
      inst->currentEvent = kAmbientTuneStateAmbientOn;
      return;
    case 5:
      inst->currentEvent = kAmbientTuneStateAmbientOff;
      if (inst->ambientStream != -1) {
        PopAmbience(inst);
      }
      inst->playAmbientSounds = 0;
      return;
    case 6: {
      const int32_t frozen = inst->currentEvent;
      inst->currentEvent = kAmbientTuneStateCutscene;
      inst->frozenEvent = frozen;
      scene::sceneStreamStackPauseTune(inst->streams, 1);
      return;
    }
    case 7:
      if (inst->flirtRefCount != 0) {
        inst->currentEvent = kAmbientTuneStateFlirt;
      } else if (inst->fightRefCount != 0) {
        inst->currentEvent = kAmbientTuneStateFight;
      } else {
        for (const int32_t* temporary : {fight, flirt}) {
          scene::sceneStreamWorkspace_s* const cues = inst->streams;
          if (*temporary != -1 && scene::sceneStreamGetTuneCount(cues) != 0) {
            scene::mePopRefAtHeadOfStack(cues, scene::sceneStreamGetTuneStack(cues));
          }
        }
        inst->currentEvent = kAmbientTuneStateMain;
      }
      scene::sceneStreamStackPauseTune(inst->streams, 0);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_823A27D0, meSetEvent);

// The type of the app scene unit holding the scene; 29 when the scene is none of them.
int32_t AppSceneType(const app::appScene_s* scene) {
  if (scene == nullptr) {
    return kNoAppScene;
  }
  for (uint32_t unit = 0; unit < kAppSceneUnits; ++unit) {
    if (app::appSceneWorkspaceGetUnitScene(unit) == scene) {
      return app::appSceneWorkspaceGetUnitType(unit);
    }
  }
  return kNoAppScene;
}

// Whether the garden app scene (the first app scene unit of type 1) has a scene controller of class `defId` among its
// controllers.
bool GardenHasController(int32_t defId) {
  for (uint32_t unit = 0; unit < kAppSceneUnits; ++unit) {
    if (app::appSceneWorkspaceGetUnitType(unit) != kAppSceneGarden) {
      continue;
    }
    app::appScene_s* const scene = app::appSceneWorkspaceGetUnitScene(unit);
    if (scene == nullptr) {
      return false;
    }
    for (const ds::dsLinkedListNode_s* node = app::appSceneGetControllers(scene)->sentinel.nextPtr; node != nullptr; node = node->nextPtr) {
      const auto* const controller = reinterpret_cast<const scene::sceneControlObjInst_s*>(reinterpret_cast<const uint8_t*>(node) - offsetof(scene::sceneControlObjInst_s, listNode));
      if (static_cast<int32_t>(controller->objInstance.defId) == defId) {
        return true;
      }
    }
    return false;
  }
  return false;
}

}  // namespace

// entitySceneControlPinataAmbientTune_meInstConstruct(inst, params, quiet): the parameters copied into the instance:
// the tune's mode (the type of its app scene, a mod's trap area as the one it is like), its cue lists loaded, nothing playing (every stream -1), the volumes,
// fades, delays (none while the tutorial freezes the happy meter; the delays in garden hours from the clock's day
// length), dawn and dusk hours, the flirt and fight parameters and the mode's own cue. The time line's serial count
// restarts, the jukebox's loop queue is made (16 cues of 4 bytes), and unless quiet the main tune starts with the
// jukebox on. The scene learns its ambient tune controller. Always 1.
int32_t entitySceneControlPinataAmbientTune_meInstConstruct(entitySceneControlPinataAmbientTuneInst_s* inst, const entitySceneControlPinataAmbientTuneParams_s* params, int32_t quiet) {
  app::appScene_s* const scene = params->base.__objParameters.scene;
  const pinata::pinataClockState_s* const clock = app::appSceneGetClockState(scene);
  inst->streams = app::appSceneGetStreams(scene);
  inst->mode = app::TrapAreaLike(AppSceneType(params->base.__objParameters.scene));
  meLoadAmbienceCuelists(inst, params);
  inst->tuneList = &inst->dayTunes;
  inst->ambientList = &inst->dayAmbience;
  inst->ambientCueIndex = 0;
  inst->ambientCue = db::dbAudioCueListGetCue(inst->dayAmbience.list, 0);
  inst->tuneCue = db::dbAudioCueListGetCue(inst->dayTunes.list, 0);
  inst->tuneCueIndex = 0;
  inst->flirtCue = nullptr;
  inst->fightCue = nullptr;
  inst->ambientStream = -1;
  inst->mainStream = -1;
  inst->fightStream = -1;
  inst->flirtStream = -1;
  inst->timeLine.prevPtr = nullptr;
  inst->timeLine.nextPtr = nullptr;
  inst->mainTuneTimer = 0.0f;
  inst->currentEvent = kAmbientTuneStateOff;
  inst->frozenEvent = 0;
  inst->mainTuneVolume = params->mainTuneVolume;
  const uint32_t frozen = ui::uiTutorialGetFrozen();
  EventSerial() = 0;
  inst->flirtTuneVolume = params->flirtTuneVolume;
  inst->fightTuneVolume = params->fightTuneVolume;
  inst->ambientVolume = params->ambientVolume;
  inst->mainTuneNight = 0;
  inst->ambientNight = 0;
  inst->mainTuneChangingToNight = 0;
  inst->playAmbientSounds = 1;
  inst->flirtIsSceneIndependant = 0;
  inst->nightTuneHasPlayed = 0;
  inst->playingTemporaryTune = 0;
  inst->fadeOutLength = params->fadeOutLength;
  if (frozen != 0) {
    inst->minDelay = 0.0f;
    inst->maxDelay = 0.0f;
  } else {
    inst->minDelay = params->minDelay;
    inst->maxDelay = params->maxDelay;
  }
  inst->minDelayPinataHours = pinata::pinataClockStateGetDayLength(clock) * inst->minDelay * kHoursPerSecond;
  inst->maxDelayPinataHours = pinata::pinataClockStateGetDayLength(clock) * inst->maxDelay * kHoursPerSecond;
  inst->dawnStart = params->dawnStart;
  inst->dawnEnd = params->dawnEnd;
  inst->duskStart = params->duskStart;
  inst->duskEnd = params->duskEnd;
  inst->requiredTimeRemainingTune = frozen != 0 ? 0.0f : params->requiredTimeRemainingTune;
  inst->requiredTimeRemainingAmbient = params->requiredTimeRemainingAmbient;
  inst->flirtParams.ambientTuneFadeOut = params->flirtFades[0];
  inst->flirtParams.ambientTuneFadeIn = params->flirtFades[1];
  inst->flirtParams.tuneFadeIn = params->flirtFades[2];
  inst->flirtParams.tuneFadeOut = params->flirtFades[3];
  inst->flirtParams.muteAmbient = params->flirtMuteAmbient;
  inst->fightParams.ambientTuneFadeOut = params->fightFades[0];
  inst->fightParams.ambientTuneFadeIn = params->fightFades[1];
  inst->fightParams.tuneFadeIn = params->fightFades[2];
  inst->fightParams.tuneFadeOut = params->fightFades[3];
  inst->fightParams.muteAmbient = params->fightMuteAmbient;
  for (uint32_t slot = 0; slot < kPlayedSlots; ++slot) {
    inst->prevPlayedTuneCuesDay[slot] = -1;
    inst->prevPlayedTuneCuesNight[slot] = -1;
  }
  const int32_t mode = inst->mode;
  inst->matingAudio.mateTuneTimeout = 0.0f;
  inst->flirtRefCount = 0;
  inst->fightRefCount = 0;
  inst->cutsceneRefCount = 0;
  inst->matingAudio.cue = 0;
  inst->matingAudio.mateTuneCue = 0;
  inst->matingAudio.mateTunePaused = 0;
  const entitySceneControlPinataAmbientTuneModeCue_s* modeCue = nullptr;
  if (mode == kAmbientTuneModeMainGarden) {
    modeCue = &params->modeCues[frozen != 0 ? 3 : 0];
  } else if (mode == kAmbientTuneModeSubGardenA) {
    modeCue = &params->modeCues[1];
  } else if (mode == kAmbientTuneModeSubGardenB) {
    modeCue = &params->modeCues[2];
  }
  if (modeCue != nullptr) {
    inst->modeCue = modeCue->cue;
    inst->modeCueVolume = modeCue->volume;
  }
  auto* const queue = static_cast<entitySceneControlPinataAmbientTuneLoopQueue_s*>(gl::glMemAlloc(sizeof(entitySceneControlPinataAmbientTuneLoopQueue_s)));
  queue->read = 0;
  queue->data = reinterpret_cast<uint8_t*>(queue->entries);
  queue->capacity = kAmbientTuneLoopQueueCapacity;
  queue->entrySize = static_cast<uint16_t>(sizeof(queue->entries[0]));
  queue->end = reinterpret_cast<uint8_t*>(queue->entries + kAmbientTuneLoopQueueCapacity);
  queue->write = kAmbientTuneLoopQueueCapacity;
  inst->jukebox.queue = queue;
  inst->firstWait = 1;
  if (quiet == 0) {
    meSetEvent(inst, static_cast<uint32_t>(kAmbientTuneStateMain));
    inst->jukebox.on = 1;
  }
  support::supportPinataSceneSetAmbientTuneController(&inst->base, inst->mode);
  return 1;
}
DETIP_NATIVE(sub_823A2FF8, entitySceneControlPinataAmbientTune_meInstConstruct);

namespace {

// The cue a temporary tune plays, kept until it is empty: else a random one of its cue list.
void KeepTemporaryCue(Ptr<const uint32_t>& cueField, const CueList& list) {
  const uint32_t* const cue = cueField;
  if (cue == nullptr || *cue == 0) {
    cueField = db::dbAudioCueListGetRandomCueFromList(list.list);
  }
}

// The pushes of the main stream still on the time line.
int32_t PendingMainPushes(const Inst* inst) {
  int32_t count = 0;
  for (const Event* event = FirstEvent(inst); event != nullptr; event = NextEvent(event)) {
    if (event->stream.get() == &inst->mainStream && static_cast<int32_t>(event->kind) == static_cast<int32_t>(kAmbientTuneEventPushTune)) {
      ++count;
    }
  }
  return count;
}

// meTickMainTune(inst): once the temporary tunes are finished. A main tune that ended is popped (the jukebox's loop
// gone); one playing (not paused) fades out and pops when the time of day changed under it, the night marked as
// coming. With none playing, for the tune playing: a queued jukebox loop is pushed (the timer 0.01); else outside dawn
// and dusk with no push pending, the night's tune is pushed at once (once a night), or by day, when the next tune and
// its delay fit before the next change, after the wait (drawn first when 0).
void meTickMainTune(Inst* inst) {
  if (meCheckTemporaryTunesAreFinished(inst) == 0) {
    return;
  }
  int32_t* const mainStream = &inst->mainStream;
  const int32_t cue = inst->mainStream;
  if (cue != -1) {
    const scene::sceneStream_s& stream = StreamOf(inst, cue);
    if (stream.playing == 0) {
      inst->jukebox.loop = 0;
      meSetTimeLineEventPopStream(inst, mainStream, kAmbientTuneEventPopTune, 0.0f);
      return;
    }
    if ((audio::audioCueIsPaused(stream.cue) & 0xFFu) != 0) {
      return;
    }
    if (IsNight(inst) == static_cast<int32_t>(inst->mainTuneNight)) {
      return;
    }
    inst->mainTuneChangingToNight = 1;
    meSetTimeLineEventGeneral(inst, kAmbientTuneEventFadeOut, mainStream, nullptr, 0, 0.0f, inst->fadeOutLength, 0.0f, 0);
    meSetTimeLineEventPopStream(inst, mainStream, kAmbientTuneEventPopTune, inst->fadeOutLength);
    inst->mainTuneNight = static_cast<uint32_t>(IsNight(inst));
    return;
  }
  if (inst != CurrentTune()) {
    return;
  }
  if (LoopQueued(inst->jukebox.queue) && inst->jukebox.on != 0) {
    if (PendingMainPushes(inst) != 0) {
      return;
    }
    meSetTimeLineEventPushTune(inst, mainStream, nullptr, 0, 0.0f);
    inst->mainTuneTimer = kStreamStartFade;
    return;
  }
  if (meIsDawnOrDusk(inst) != 0 || PendingMainPushes(inst) != 0) {
    return;
  }
  inst->mainTuneChangingToNight = 0;
  if (IsNight(inst) != 0) {
    if (inst->nightTuneHasPlayed != 0) {
      return;
    }
    inst->nightTuneHasPlayed = 1;
    inst->mainTuneTimer = 0.0f;
    if (inst == CurrentTune()) {
      meSetTimeLineEventPushTune(inst, mainStream, nullptr, 0, 0.0f);
    }
    return;
  }
  const float length = inst->requiredTimeRemainingTune;
  if (meIsEnoughTimeRemainingBeforeDawnDuskTransition(inst, inst->minDelayPinataHours + length) == 0) {
    return;
  }
  if (inst->mainTuneTimer == 0.0f) {
    meGenerateMusicDelay(inst, length);
  }
  inst->nightTuneHasPlayed = 0;
  const float wait = inst->mainTuneTimer;
  if (inst == CurrentTune()) {
    meSetTimeLineEventPushTune(inst, mainStream, nullptr, 0, wait);
  }
  inst->mainTuneTimer = 0.0f;
}
DETIP_NATIVE(sub_823A37D8, meTickMainTune);

}  // namespace

// entitySceneControlPinataAmbientTune_meInstTick(inst): the controller's clock and net sync, the time line (not in a
// cutscene), then the state: the main tune and the ambience tick; a fight or flirt whose count ran out goes to the
// other one (still counted) or the main tune, else its tune is pushed on its stream when none plays (the flirt's stream
// takes its scene independence); a fight without a fight controller or an attack controller in the garden counts the
// base tune's fight down. A cutscene whose count ran out ends (event 7).
void entitySceneControlPinataAmbientTune_meInstTick(entitySceneControlPinataAmbientTuneInst_s* inst) {
  SceneControlTick(&inst->base, SceneStep(inst->base.scene));
  if (inst->currentEvent != kAmbientTuneStateCutscene) {
    meTickTimeLineEvents(inst);
  }
  switch (inst->currentEvent) {
    case kAmbientTuneStateMain:
      meTickMainTune(inst);
      meTickAmbientSounds(inst);
      return;
    case kAmbientTuneStateFight: {
      if (inst->fightRefCount == 0) {
        meSetEvent(inst, inst->flirtRefCount != 0 ? 3u : 1u);
        return;
      }
      KeepTemporaryCue(inst->fightCue, inst->fightTunes);
      if (inst->fightStream == -1 && meIsTemporaryEvent(inst) == 0 && inst == CurrentTune()) {
        inst->fightStream = scene::sceneStreamStackPushTune(inst->streams, const_cast<uint32_t*>(inst->fightCue.get()), inst->fightTuneVolume, static_cast<int32_t>(inst->fightParams.muteAmbient));
      }
      Inst* const base = entitySceneControlPinataAmbientTuneGetMusicPlayer().base;
      if (support::supportPinataSceneGetFightController() != nullptr || GardenHasController(kDefIdPinataAttack)) {
        return;
      }
      if (base != nullptr && base->fightRefCount > 0) {
        --base->fightRefCount;
      }
      return;
    }
    case kAmbientTuneStateFlirt: {
      if (inst->flirtRefCount == 0) {
        meSetEvent(inst, inst->fightRefCount != 0 ? 2u : 1u);
        return;
      }
      KeepTemporaryCue(inst->flirtCue, inst->flirtTunes);
      const int32_t cue = inst->flirtStream;
      if (cue == -1) {
        if (meIsTemporaryEvent(inst) == 0 && inst == CurrentTune()) {
          inst->flirtStream = scene::sceneStreamStackPushTune(inst->streams, const_cast<uint32_t*>(inst->flirtCue.get()), inst->flirtTuneVolume, static_cast<int32_t>(inst->flirtParams.muteAmbient));
        }
        return;
      }
      scene::sceneStream_s& stream = StreamOf(inst, cue);
      const uint32_t independent = inst->flirtIsSceneIndependant;
      if (static_cast<uint32_t>(stream.keepThroughSceneChange) != independent) {
        stream.keepThroughSceneChange = static_cast<uint8_t>(independent);
      }
      return;
    }
    case kAmbientTuneStateCutscene:
      if (inst->cutsceneRefCount == 0) {
        meSetEvent(inst, static_cast<uint32_t>(kAmbientTuneStateResume));
      }
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_823A3450, entitySceneControlPinataAmbientTune_meInstTick);

namespace {

// A cue list opened from its asset id string and kept as the list's data.
void OpenCueList(CueList& list, const char* aid) {
  list.list = static_cast<const db::dbAudioCueList_s*>(asset::assetManOpen(aid));
}

// meLoadAmbienceCuelists(inst, params): the mode's cue lists opened from the parameters' asset ids: the main garden
// its day and night ambience and tunes, and its fight and flirt tunes (while the tutorial freezes the happy meter,
// the credits' tunes and no fight or flirt ones); a sub garden its own four, no fight or flirt. Then each list's number
// of cues (0 without the list).
void meLoadAmbienceCuelists(Inst* inst, const entitySceneControlPinataAmbientTuneParams_s* params) {
  const int32_t mode = inst->mode;
  if (mode == kAmbientTuneModeMainGarden) {
    OpenCueList(inst->dayAmbience, params->mainGarden.dayAmbience);
    OpenCueList(inst->nightAmbience, params->mainGarden.nightAmbience);
    if (ui::uiTutorialGetFrozen() != 0) {
      OpenCueList(inst->dayTunes, params->creditsDayTunes);
      OpenCueList(inst->nightTunes, params->creditsNightTunes);
    } else {
      OpenCueList(inst->dayTunes, params->mainGarden.dayTunes);
      OpenCueList(inst->nightTunes, params->mainGarden.nightTunes);
      OpenCueList(inst->fightTunes, params->fightTunes);
      OpenCueList(inst->flirtTunes, params->flirtTunes);
    }
  } else if (mode == kAmbientTuneModeSubGardenA || mode == kAmbientTuneModeSubGardenB) {
    const entitySceneControlPinataAmbientTuneGardenAids_s& aids = params->subGardens[mode == kAmbientTuneModeSubGardenA ? 0 : 1];
    OpenCueList(inst->dayAmbience, aids.dayAmbience);
    OpenCueList(inst->nightAmbience, aids.nightAmbience);
    OpenCueList(inst->dayTunes, aids.dayTunes);
    OpenCueList(inst->nightTunes, aids.nightTunes);
    inst->fightTunes.list = nullptr;
    inst->flirtTunes.list = nullptr;
  }
  for (CueList* const list : {&inst->nightAmbience, &inst->dayAmbience, &inst->dayTunes, &inst->nightTunes, &inst->fightTunes, &inst->flirtTunes}) {
    const db::dbAudioCueList_s* const data = list->list;
    list->count = data != nullptr ? db::dbAudioCueListGetNumEntries(data) : 0;
  }
}
DETIP_NATIVE(sub_823A45C0, meLoadAmbienceCuelists);

// meProcessTimeLineEvent(inst, event): an event that came due, on the stream stacks: a fade out fades its stream to 0
// over its fade; a fade in silences the stream and fades it in to its volume over its fade; a pause pauses or resumes
// it; a pop of the tune or the ambience pops its stack (the stream then none); a push of a tune pushes for the tune
// playing when its cue is a fight or flirt one or, without a cue, when a tune still fits before dawn or dusk (a random
// one then); a push of the ambience pushes it (with its mute) for the tune playing.
void meProcessTimeLineEvent(Inst* inst, Event* event) {
  scene::sceneStreamWorkspace_s* const streams = inst->streams;
  switch (event->kind) {
    case kAmbientTuneEventFadeOut: {
      const int32_t cue = *event->stream;
      if (cue == -1) {
        return;
      }
      scene::sceneStreamStackFadeToVolume(streams, cue, 0.0f, event->fade);
      return;
    }
    case kAmbientTuneEventFadeIn: {
      const int32_t cue = *event->stream;
      if (cue == -1) {
        return;
      }
      float volume = streams->ambientScale;
      for (int32_t slot = 0; slot < scene::kSceneStreamStackSize; ++slot) {
        if (streams->tuneStack.refs[slot] == cue) {
          volume = streams->tuneScale;
          break;
        }
      }
      scene::sceneStream_s& stream = streams->streams[cue];
      stream.volume = 0.0f;
      const uint32_t playing = stream.cue;
      stream.fadeTo = 0.0f;
      audio::audioCueSetVolume(playing, volume * 0.0f);
      scene::sceneStreamStackFadeToVolume(inst->streams, *event->stream, event->volume, event->fade);
      return;
    }
    case kAmbientTuneEventPause: {
      const int32_t cue = *event->stream;
      if (cue == -1) {
        return;
      }
      scene::sceneStreamStackPauseStream(streams, cue, static_cast<int32_t>(event->pause));
      return;
    }
    case kAmbientTuneEventPopTune:
      if (scene::sceneStreamGetTuneCount(streams) != 0) {
        scene::mePopRefAtHeadOfStack(streams, scene::sceneStreamGetTuneStack(streams));
      }
      *event->stream = -1;
      return;
    case kAmbientTuneEventPushTune: {
      const uint32_t* const cue = event->cue;
      bool start = false;
      if (cue != nullptr) {
        const db::dbAudioCueList_s* const fight = inst->fightTunes.list;
        start = fight != nullptr && db::dbAudioCueListIsCueInList(fight, cue);
        if (!start) {
          const db::dbAudioCueList_s* const flirt = inst->flirtTunes.list;
          start = flirt != nullptr && db::dbAudioCueListIsCueInList(flirt, cue);
        }
      } else {
        start = meIsEnoughTimeRemainingBeforeDawnDuskTransition(inst, inst->requiredTimeRemainingTune) != 0;
      }
      if (inst != CurrentTune() || !start) {
        return;
      }
      if (cue == nullptr) {
        event->cue = meGenerateRandomTuneCue(inst);
      }
      *event->stream = scene::sceneStreamStackPushTune(inst->streams, const_cast<uint32_t*>(event->cue.get()), event->volume, 0);
      return;
    }
    case kAmbientTuneEventPopAmbient:
      scene::mePopRefAtHeadOfStack(streams, scene::sceneStreamGetAmbientStack(streams));
      *event->stream = -1;
      return;
    case kAmbientTuneEventPushAmbient:
      if (inst != CurrentTune()) {
        return;
      }
      *event->stream = scene::sceneStreamStackPushAmbient(inst->streams, const_cast<uint32_t*>(event->cue.get()), event->volume, static_cast<int32_t>(event->mute));
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_823A4BE0, meProcessTimeLineEvent);

// A flirt or fight parameter structure of node 19 (its end not checked: only a failed begin fails it).
int32_t TemporaryParams_Serialise(serialise::serialiseStream_s* stream, TemporaryParams* params) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(TemporaryParams));
  serialise::RWFloat(stream, &params->ambientTuneFadeOut, "ambientTuneFadeOut");
  serialise::RWFloat(stream, &params->ambientTuneFadeIn, "ambientTuneFadeIn");
  serialise::RWFloat(stream, &params->tuneFadeIn, "tuneFadeIn");
  serialise::RWFloat(stream, &params->tuneFadeOut, "tuneFadeOut");
  serialise::RWBool(stream, &params->muteAmbient, "muteAmbient");
  return 1;
}

// A member structure whose end is not checked (the sub structure macro): only a failed begin fails it, clearing
// `size` bytes on a read.
template <typename T, typename Body>
void SerialiseSubStructure(serialise::serialiseStream_s* stream, T* member, const char* name, uint32_t nodeType, Body body) {
  if (serialise::serialiseStreamRW_BeginStructureX(stream, member, name, nodeType, 0) != 0) {
    body();
    serialise::serialiseStreamRW_EndStructureX2(stream);
    return;
  }
  serialise::serialiseStreamRW_Failed(stream, member, static_cast<uint32_t>(sizeof(T)));
}

}  // namespace

// entitySceneControlPinataAmbientTuneInst_Serialise(stream, inst): the instance (496 bytes on the guest): its state and
// frozen state (results dropped), the volumes, flags, delays and hours, the flirt and fight parameters, the tunes
// played lately (day, then night, each as a loop), the flirt and fight counts, the mating audio (its timeout, cue and
// pause) and the jukebox's on flag. Always 1. The writes stage 1 inlines make the same nodes as the calls here.
int32_t entitySceneControlPinataAmbientTuneInst_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataAmbientTuneInst_s* inst) {
  using namespace serialise;
  constexpr uint32_t kNodeStructure = 19;
  constexpr uint32_t kNodeAudioCueId = 9013;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entitySceneControlPinataAmbientTuneInst_s));
  RWIntLeaveSuccess(stream, &inst->currentEvent, "currentEvent");
  RWIntLeaveSuccess(stream, &inst->frozenEvent, "frozenEvent");
  RWFloat(stream, &inst->mainTuneTimer, "mainTuneTimer");
  RWFloat(stream, &inst->mainTuneVolume, "mainTuneVolume");
  RWFloat(stream, &inst->ambientVolume, "ambientVolume");
  RWFloat(stream, &inst->flirtTuneVolume, "flirtTuneVolume");
  RWFloat(stream, &inst->fightTuneVolume, "fightTuneVolume");
  RWBool(stream, &inst->mainTuneNight, "mainTuneNight");
  RWBool(stream, &inst->ambientNight, "ambientNight");
  RWBool(stream, &inst->mainTuneChangingToNight, "mainTuneChangingToNight");
  RWBool(stream, &inst->playAmbientSounds, "playAmbientSounds");
  RWBool(stream, &inst->flirtIsSceneIndependant, "flirtIsSceneIndependant");
  RWBool(stream, &inst->nightTuneHasPlayed, "nightTuneHasPlayed");
  RWBool(stream, &inst->playingTemporaryTune, "playingTemporaryTune");
  RWFloat(stream, &inst->fadeOutLength, "fadeOutLength");
  RWFloat(stream, &inst->minDelay, "minDelay");
  RWFloat(stream, &inst->maxDelay, "maxDelay");
  RWFloat(stream, &inst->minDelayPinataHours, "minDelayPinataHours");
  RWFloat(stream, &inst->maxDelayPinataHours, "maxDelayPinataHours");
  RWFloat(stream, &inst->dawnStart, "dawnStart");
  RWFloat(stream, &inst->dawnEnd, "dawnEnd");
  RWFloat(stream, &inst->duskStart, "duskStart");
  RWFloat(stream, &inst->duskEnd, "duskEnd");
  RWFloat(stream, &inst->requiredTimeRemainingTune, "requiredTimeRemainingTune");
  RWFloat(stream, &inst->requiredTimeRemainingAmbient, "requiredTimeRemainingAmbient");
  SerialiseSubStructure(stream, &inst->flirtParams, "flirtParams", kNodeStructure, [&] { TemporaryParams_Serialise(stream, &inst->flirtParams); });
  SerialiseSubStructure(stream, &inst->fightParams, "fightParams", kNodeStructure, [&] { TemporaryParams_Serialise(stream, &inst->fightParams); });
  serialiseStreamSetIsSerialisingLoop(stream, 1);
  for (int32_t& slot : inst->prevPlayedTuneCuesDay) {
    RWInt(stream, &slot, "prevPlayedTuneCuesDay");
  }
  serialiseStreamSetIsSerialisingLoop(stream, 1);
  for (int32_t& slot : inst->prevPlayedTuneCuesNight) {
    RWInt(stream, &slot, "prevPlayedTuneCuesNight");
  }
  serialiseStreamSetIsSerialisingLoop(stream, 0);
  RWInt(stream, &inst->flirtRefCount, "flirtRefCount");
  RWInt(stream, &inst->fightRefCount, "fightRefCount");
  SerialiseSubStructure(stream, &inst->matingAudio, "_matingAudio", kNodeStructure, [&] {
    serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entitySceneControlPinataAmbientTuneMatingAudio_s));
    RWFloat(stream, &inst->matingAudio.mateTuneTimeout, "mateTuneTimeout");
    RWStructure(stream, &inst->matingAudio.mateTuneCue, "mateTuneCue", kNodeAudioCueId, 1, audio::audioCueId_Serialise);
    RWBool(stream, &inst->matingAudio.mateTunePaused, "mateTunePaused");
  });
  SerialiseSubStructure(stream, &inst->jukebox, "jukebox", kNodeStructure, [&] {
    serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entitySceneControlPinataAmbientTuneJukebox_s));
    RWBool(stream, &inst->jukebox.on, "on");
  });
  return 1;
}
DETIP_NATIVE(sub_823A5250, entitySceneControlPinataAmbientTuneInst_Serialise);

// The ambient tune's getter handed to the class table and its serialiser to the serialise tree's node types (native
// only).
void entitySceneControlPinataAmbientTuneInstall() {
  obj::objDefSetClassFuncGet(kDefIdPinataAmbientTune, entitySceneControlPinataAmbientTuneClassFuncGet);
  serialise::serialiseTreeNodeTypeSetSerialiseFunction(ClassNodeType(kDefIdPinataAmbientTune), serialise::SerialiseFuncOf<entitySceneControlPinataAmbientTuneInst_s, entitySceneControlPinataAmbientTuneInst_Serialise>);
}

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::audio {

namespace {

using entity::scenecontrol::entitySceneControlPinataAmbientTuneInst_s;

// The ambient tune controller an audioMusicPlayer_s names (it is no type of its own, only the controller's address).
const entitySceneControlPinataAmbientTuneInst_s* TuneOf(const audioMusicPlayer_s* player) {
  return reinterpret_cast<const entitySceneControlPinataAmbientTuneInst_s*>(player);
}

entitySceneControlPinataAmbientTuneInst_s* TuneOf(audioMusicPlayer_s* player) {
  return reinterpret_cast<entitySceneControlPinataAmbientTuneInst_s*>(player);
}

using MusicPlayer = entity::scenecontrol::entitySceneControlPinataAmbientTuneMusicPlayer_s;
using MusicBlock = support::supportPinataSceneMusicBlock_s;

// The two names of the block must agree on every field the other side reads.
static_assert(sizeof(MusicPlayer) == sizeof(MusicBlock));
static_assert(offsetof(MusicPlayer, base) == offsetof(MusicBlock, ambientMain) && offsetof(MusicPlayer, pushed) == offsetof(MusicBlock, ambientMinigame));
static_assert(offsetof(MusicPlayer, minigameUid) == offsetof(MusicBlock, minigameUid) && offsetof(MusicPlayer, cutsceneUid) == offsetof(MusicBlock, cutsceneUid));
static_assert(offsetof(entitySceneControlPinataAmbientTuneInst_s, base) == 0);  // a registered controller is its tune's address

}  // namespace

// The music player block under the support module's name.
support::supportPinataSceneMusicBlock_s* audioGetMusicBlock() {
  return reinterpret_cast<support::supportPinataSceneMusicBlock_s*>(&entity::scenecontrol::entitySceneControlPinataAmbientTuneGetMusicPlayer());
}

// The word at g_musicPlayer (0x83D1DCA8): the main garden's ambient tune, null before its construct sets it.
audioMusicPlayer_s* audioGetMusicPlayer() {
  return reinterpret_cast<audioMusicPlayer_s*>(entity::scenecontrol::entitySceneControlPinataAmbientTuneGetMusicPlayer().base.get());
}

// The word after g_musicPlayer (0x83D1DCAC): the tune a mini game pushed over the main garden's, or null.
audioMusicPlayer_s* audioGetMusicPlayerPushed() {
  return reinterpret_cast<audioMusicPlayer_s*>(entity::scenecontrol::entitySceneControlPinataAmbientTuneGetMusicPlayer().pushed.get());
}

app::appScene_s* audioMusicPlayerGetScene(const audioMusicPlayer_s* player) {  // +108
  return TuneOf(player)->base.scene;
}

// The music player's romance dance tune cue (+452), 0 for none.
uint32_t audioMusicPlayerGetCue(const audioMusicPlayer_s* player) {
  return TuneOf(player)->matingAudio.cue;
}

void audioMusicPlayerSetCue(audioMusicPlayer_s* player, uint32_t cue) {
  TuneOf(player)->matingAudio.cue = cue;
}

float* audioMusicPlayerGetDanceTimer(audioMusicPlayer_s* player) {  // +456
  return &TuneOf(player)->matingAudio.mateTuneTimeout;
}

uint32_t* audioMusicPlayerGetDanceCue(audioMusicPlayer_s* player) {  // +460
  return &TuneOf(player)->matingAudio.mateTuneCue;
}

// Whether the scene pause paused that cue (+464), written back by mePauseSceneAudio.
uint32_t* audioMusicPlayerGetPaused(audioMusicPlayer_s* player) {
  return &TuneOf(player)->matingAudio.mateTunePaused;
}

int32_t audioMusicPlayerGetFlirtStream(const audioMusicPlayer_s* player) {  // +256
  return TuneOf(player)->flirtStream;
}

int32_t audioMusicPlayerGetAmbientStream(const audioMusicPlayer_s* player) {  // +244
  return TuneOf(player)->ambientStream;
}

uint32_t* audioMusicPlayerGetFlirtIsSceneIndependent(audioMusicPlayer_s* player) {  // +312
  return &TuneOf(player)->flirtIsSceneIndependant;
}

uint8_t* audioMusicPlayerGetStreamKeepThroughSceneChange(audioMusicPlayer_s* player, int32_t stream) {  // +35 of the stream at +160
  return &TuneOf(player)->streams->streams[stream].keepThroughSceneChange;
}

}  // namespace detip::native::audio
