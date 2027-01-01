// scene_stream, native: the scene's streamed sounds: sixteen streams, a stack of ambient streams and a stack of tunes,
// their volumes fading, and pausing them. The linker placed one scene timer function among them (sceneTimerCreate).

#include <cstring>

#include "game/audio/audio.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/scene/scene_control.h"
#include "game/scene/scene_sfx.h"
#include "game/scene/scene_sfx_pending.h"
#include "game/scene/scene_types.h"
#include "core/native.h"

namespace detip::native::scene {

namespace {

// What sceneTimerCreate gives a new timer's kind (sceneTimer_s.unknown_14), whatever it is asked for.
constexpr int32_t kTimerKind = 3;

sceneStream_s* StreamOf(sceneStreamWorkspace_s* streams, int32_t streamRef) {
  return &streams->streams[streamRef];
}

// The stream of a stack's entry `i`.
sceneStream_s* StackStream(sceneStreamWorkspace_s* streams, const sceneStreamStack_s* stack, int32_t i) {
  return StreamOf(streams, stack->refs[i]);
}

// Every stream of a stack muted once more (its count reread each step, as the original does).
void MuteStack(sceneStreamWorkspace_s* streams, const sceneStreamStack_s* stack) {
  for (int32_t i = 0; i < stack->count; ++i) {
    sceneStream_s* stream = StackStream(streams, stack, i);
    stream->muteCount = static_cast<int8_t>(stream->muteCount + 1);
  }
}

// Every stream of a stack that others mute muted once less.
void UnmuteStack(sceneStreamWorkspace_s* streams, const sceneStreamStack_s* stack) {
  for (int32_t i = 0; i < stack->count; ++i) {
    sceneStream_s* stream = StackStream(streams, stack, i);
    if (stream->muteCount > 0) {
      stream->muteCount = static_cast<int8_t>(stream->muteCount - 1);
    }
  }
}

// A ref pushed on a stack (not bounded, as in the original).
void Push(sceneStreamStack_s* stack, int32_t streamRef) {
  stack->refs[stack->count] = streamRef;
  ++stack->count;
}

// The streams of a stack from its top down: one that plays and is not paused is ticked, and marked as no longer
// playing once its cue stops or its tick says so.
void TickStack(sceneStreamWorkspace_s* streams, const sceneStreamStack_s* stack) {
  for (int32_t i = stack->count - 1; i >= 0; --i) {
    sceneStream_s* stream = StackStream(streams, stack, i);
    if (stream->playing == 0 || stream->paused != 0) {
      continue;
    }
    if (audio::audioCueGetPlayingStatus(stream->cue) != 0 && meTickStreamRef(streams, stack->refs[i])) {
      continue;
    }
    StackStream(streams, stack, i)->playing = 0;
  }
}

// The top stream of a stack paused or resumed for a scene change, when it plays and either the guide is up, the streams
// were already paused for it, or it is not kept through scene changes.
void PauseTop(sceneStreamWorkspace_s* streams, const sceneStreamStack_s* stack, int32_t pause, uint32_t guide) {
  const uint32_t count = static_cast<uint32_t>(stack->count);
  if (count == 0) {
    return;
  }
  const int32_t ref = stack->refs[count - 1];
  const sceneStream_s* stream = StreamOf(streams, ref);
  if (stream->playing == 0) {
    return;
  }
  if (guide == 0 && streams->pausedForGuide == 0 && stream->keepThroughSceneChange != 0) {
    return;
  }
  sceneStreamStackPauseStream(streams, ref, pause);
}

// The scale a stream's volume plays at: the tunes' for a ref on the tune stack (any of its eight entries), else the
// ambience's.
float ScaleOf(const sceneStreamWorkspace_s* streams, int32_t streamRef) {
  float scale = streams->ambientScale;
  for (int i = 0; i < kSceneStreamStackSize; ++i) {
    if (streams->tuneStack.refs[i] == streamRef) {
      scale = streams->tuneScale;
      break;
    }
  }
  return scale;
}

}  // namespace

// sceneStreamReset(streams): every stream stopped and set back to full volume, both stacks emptied, both scales 1.
void sceneStreamReset(sceneStreamWorkspace_s* streams) {
  for (sceneStream_s& stream : streams->streams) {
    uint32_t cue = stream.cue;
    if (cue != 0) {
      audio::audioCueStop(cue, 0);
    }
    stream.volume = 1.0f;
    stream.cueId = 0;
    stream.fadeFrom = 1.0f;
    stream.cue = 0;
    stream.fadeTo = 1.0f;
    stream.inUse = 0;
    stream.fadeLength = 0.0f;
    stream.mutedAmbient = 0;
    stream.mutedTunes = 0;
    stream.muteCount = 0;
    stream.paused = 0;
    stream.playing = 0;
    stream.keepThroughSceneChange = 0;
  }
  for (int32_t& ref : streams->ambientStack.refs) {
    ref = kSceneStreamNoRef;
  }
  streams->ambientStack.count = 0;
  for (int32_t& ref : streams->tuneStack.refs) {
    ref = kSceneStreamNoRef;
  }
  streams->tuneScale = 1.0f;
  streams->tuneStack.count = 0;
  streams->ambientScale = 1.0f;
}
DETIP_NATIVE(sub_8226E240, sceneStreamReset);

// sceneStreamStackPauseStream(streams, streamRef, pause): the stream paused or resumed.
void sceneStreamStackPauseStream(sceneStreamWorkspace_s* streams, int32_t streamRef, int32_t pause) {
  sceneStream_s* stream = StreamOf(streams, streamRef);
  audio::audioCuePause(stream->cue, pause != 0 ? 1u : 0u);
  stream->paused = static_cast<uint8_t>(pause);
}
DETIP_NATIVE(sub_8226E670, sceneStreamStackPauseStream);

// sceneStreamStackPauseTune(streams, pause): the tune on top of the stack paused or resumed.
void sceneStreamStackPauseTune(sceneStreamWorkspace_s* streams, int32_t pause) {
  sceneStreamStack_s* tunes = &streams->tuneStack;
  if (tunes->count == 0) {
    return;
  }
  audio::audioCuePause(StreamOf(streams, tunes->refs[tunes->count - 1])->cue, pause != 0 ? 1u : 0u);
  StreamOf(streams, tunes->refs[tunes->count - 1])->paused = static_cast<uint8_t>(pause);
}
DETIP_NATIVE(sub_8226E6C8, sceneStreamStackPauseTune);

// sceneStreamStackPauseStreamsForSceneChange(streams, pause): the top tune and the top ambient stream paused or resumed
// for a scene change (see PauseTop); a pause while the guide is up is remembered, a resume forgets it.
void sceneStreamStackPauseStreamsForSceneChange(sceneStreamWorkspace_s* streams, int32_t pause) {
  const uint32_t guide = app::appMainGetGuideActive() != 0 ? 1u : 0u;
  PauseTop(streams, &streams->tuneStack, pause, guide);
  PauseTop(streams, &streams->ambientStack, pause, guide);
  if (pause == 0) {
    streams->pausedForGuide = 0;
  } else if (guide != 0) {
    streams->pausedForGuide = 1;
  }
}
DETIP_NATIVE(sub_8226E760, sceneStreamStackPauseStreamsForSceneChange);

// meTickStreamRef(streams, streamRef): a playing stream's fade moved on by the tick and its volume set (by the tune
// scale for a tune, the ambient scale otherwise; 0 while muted). False when it no longer plays.
bool meTickStreamRef(sceneStreamWorkspace_s* streams, int32_t streamRef) {
  const float scale = ScaleOf(streams, streamRef);
  sceneStream_s* stream = StreamOf(streams, streamRef);
  if (audio::audioCueGetPlayingStatus(stream->cue) == 0) {
    return false;
  }
  const float to = stream->fadeTo;
  if (!(stream->volume == to)) {
    const float from = stream->fadeFrom;
    const float length = stream->fadeLength;
    const float time = app::appGetDeltaTick() + stream->fadeTime;
    stream->fadeTime = time;
    stream->volume = from + (to - from) * (time / length);
    if (time > length) {
      stream->volume = to;
    }
  }
  if (stream->muteCount != 0) {
    audio::audioCueSetVolume(stream->cue, 0.0f);
  } else {
    audio::audioCueSetVolume(stream->cue, stream->volume * scale);
  }
  return true;
}
DETIP_NATIVE(sub_8226EA50, meTickStreamRef);

// sceneStreamTick(streams): the ambient streams, then the tunes, ticked.
void sceneStreamTick(sceneStreamWorkspace_s* streams) {
  TickStack(streams, &streams->ambientStack);
  TickStack(streams, &streams->tuneStack);
}
DETIP_NATIVE(sub_8226E318, sceneStreamTick);

// sceneStream_meStartStream(streams, cueId, volume): the cue prepared at `volume` and played in the first free stream;
// its ref, or -1 when no stream is free or the cue does not play.
int32_t sceneStream_meStartStream(sceneStreamWorkspace_s* streams, uint32_t* cueId, float volume) {
  int32_t ref = 0;
  while (StreamOf(streams, ref)->inUse != 0) {
    if (++ref == kSceneStreams) {
      return kSceneStreamNoRef;
    }
  }
  sceneStream_s* stream = StreamOf(streams, ref);
  stream->volume = volume;
  stream->fadeFrom = volume;
  stream->fadeTo = volume;
  uint32_t cue = audio::audioPrepare2d(*cueId, 0);
  if (cue != 0) {
    audio::audioCueSetVolume(cue, volume);
    cue = audio::audioCuePlayPrepared(cue);
  }
  stream->cue = cue;
  if (cue == 0) {
    stream->playing = 0;
    stream->inUse = 0;
    return kSceneStreamNoRef;
  }
  stream->playing = 1;
  stream->inUse = 1;
  stream->cueId = *cueId;
  return ref;
}
DETIP_NATIVE(sub_8226E878, sceneStream_meStartStream);

// sceneStreamStackPushAmbient(streams, cueId, volume, muteOthers): a new ambient stream pushed, muting the ambient
// streams under it when asked; its ref, or -1.
int32_t sceneStreamStackPushAmbient(sceneStreamWorkspace_s* streams, uint32_t* cueId, float volume, int32_t muteOthers) {
  const int32_t ref = sceneStream_meStartStream(streams, cueId, volume);
  if (ref == kSceneStreamNoRef) {
    return ref;
  }
  uint8_t muted = 0;
  if (muteOthers != 0) {
    MuteStack(streams, &streams->ambientStack);
    muted = 1;
  }
  sceneStream_s* stream = StreamOf(streams, ref);
  stream->mutedAmbient = muted;
  stream->mutedTunes = 0;
  Push(&streams->ambientStack, ref);
  return ref;
}
DETIP_NATIVE(sub_8226E458, sceneStreamStackPushAmbient);

// sceneStreamStackPushTune(streams, cueId, volume, muteAmbient): a new tune pushed, muting every tune under it and, when
// asked, the ambient streams; its ref, or -1. The original writes the two mute flags twice, the second time from
// muteAmbient's low byte.
int32_t sceneStreamStackPushTune(sceneStreamWorkspace_s* streams, uint32_t* cueId, float volume, int32_t muteAmbient) {
  const int32_t ref = sceneStream_meStartStream(streams, cueId, volume);
  if (ref == kSceneStreamNoRef) {
    return ref;
  }
  sceneStream_s* stream = StreamOf(streams, ref);
  if (muteAmbient != 0) {
    MuteStack(streams, &streams->ambientStack);
    stream->mutedAmbient = 1;
  } else {
    stream->mutedAmbient = 0;
  }
  MuteStack(streams, &streams->tuneStack);
  stream->mutedTunes = 1;
  Push(&streams->tuneStack, ref);
  stream->mutedAmbient = static_cast<uint8_t>(muteAmbient);
  stream->mutedTunes = 1;
  return ref;
}
DETIP_NATIVE(sub_8226E530, sceneStreamStackPushTune);

// mePopRefAtHeadOfStack(streams, stack): the stream on top of the stack stopped, set back to full volume and popped,
// and what it muted unmuted. -1 once popped, 0 for an empty stack.
int32_t mePopRefAtHeadOfStack(sceneStreamWorkspace_s* streams, sceneStreamStack_s* stack) {
  if (!(stack->count > 0)) {
    return 0;
  }
  const sceneStream_s* top = StreamOf(streams, stack->refs[stack->count - 1]);
  uint32_t cue = top->cue;
  const uint8_t mutedAmbient = top->mutedAmbient;
  const uint8_t mutedTunes = top->mutedTunes;
  if (cue != 0) {
    audio::audioCueStop(cue, 0);
  }
  int32_t* entry = &stack->refs[stack->count - 1];
  const int32_t ref = *entry;
  *entry = kSceneStreamNoRef;
  --stack->count;
  sceneStream_s* stream = StreamOf(streams, ref);
  stream->volume = 1.0f;
  stream->cueId = 0;
  stream->fadeFrom = 1.0f;
  stream->cue = 0;
  stream->fadeTo = 1.0f;
  stream->inUse = 0;
  stream->fadeLength = 0.0f;
  stream->mutedAmbient = 0;
  stream->mutedTunes = 0;
  stream->muteCount = 0;
  stream->paused = 0;
  stream->playing = 0;
  stream->keepThroughSceneChange = 0;
  meRemoveRef(streams, mutedAmbient, mutedTunes);
  return kSceneStreamNoRef;
}
DETIP_NATIVE(sub_8226E958, mePopRefAtHeadOfStack);

// meRemoveRef(streams, unmuteAmbient, unmuteTunes): what a popped stream muted unmuted once.
void meRemoveRef(sceneStreamWorkspace_s* streams, int32_t unmuteAmbient, int32_t unmuteTunes) {
  if (unmuteAmbient != 0) {
    UnmuteStack(streams, &streams->ambientStack);
  }
  if (unmuteTunes != 0) {
    UnmuteStack(streams, &streams->tuneStack);
  }
}
DETIP_NATIVE(sub_8226EB58, meRemoveRef);

// sceneStreamStackFadeToVolume(streams, streamRef, volume, time): over `time` a fade from the stream's volume to
// `volume`, its clock starting at one tick; with no time the volume set at once (by the tune or ambient scale).
void sceneStreamStackFadeToVolume(sceneStreamWorkspace_s* streams, int32_t streamRef, float volume, float time) {
  sceneStream_s* stream = StreamOf(streams, streamRef);
  if (time > 0.0f) {
    const float from = stream->volume;
    stream->fadeLength = time;
    stream->fadeTo = volume;
    stream->fadeFrom = from;
    stream->fadeTime = app::appGetDeltaTick();
    return;
  }
  const float scaled = ScaleOf(streams, streamRef) * volume;
  uint32_t cue = stream->cue;
  stream->volume = volume;
  stream->fadeTo = volume;
  audio::audioCueSetVolume(cue, scaled);
}
DETIP_NATIVE(sub_8226EC50, sceneStreamStackFadeToVolume);

// sceneTimerCreate(targets, avatar, unused, unused, unused, data): a scene timer (cleared) for the avatar, put first in
// the avatar's timers and the scene's target list, the avatar flagged as holding one, the bytes of `data` copied twice,
// its three times 0. The name is proposed: the linker placed it here, and it builds the sceneTimer_s that
// sceneTimerFree takes apart.
sceneTimer_s* sceneTimerCreate(sceneTargetWorkspace_s* targets, avatar::avatarInst_s* avatar, uint32_t, uint32_t, uint32_t, const void* data) {
  sceneTimer_s* timer = static_cast<sceneTimer_s*>(gl::glMemAlloc(sizeof(sceneTimer_s)));
  gl::glMemClear1(timer, 0, sizeof(sceneTimer_s));
  timer->avatar = avatar;
  timer->unknown_20 = 0;
  timer->unknown_14 = kTimerKind;
  timer->unknown_1C = 0;
  AppendForward(avatar::avatarInstGetTargetSentinel(avatar), &timer->avatarListNode);
  AppendForward(&targets->listSentinel, &timer->sceneListNode);
  scenePartitionInst_s* partition = avatar::avatarInstGetPartitionInst(avatar);
  partition->listMask |= kAvatarListHasTimer;
  for (uint8_t* copy : {timer->data, timer->startData}) {
    if (copy != data) {
      std::memcpy(copy, data, kSceneTimerDataSize);
    }
  }
  timer->times[0] = 0.0f;
  timer->times[1] = 0.0f;
  timer->times[2] = 0.0f;
  return timer;
}
DETIP_NATIVE(sub_8226ECF0, sceneTimerCreate);

// The ambient stack and its count (native only, unmarked).
sceneStreamStack_s* sceneStreamGetAmbientStack(sceneStreamWorkspace_s* streams) {
  return &streams->ambientStack;
}

uint32_t sceneStreamGetAmbientCount(const sceneStreamWorkspace_s* streams) {
  return static_cast<uint32_t>(streams->ambientStack.count);
}

// The tune stack and its count (native only, unmarked).
sceneStreamStack_s* sceneStreamGetTuneStack(sceneStreamWorkspace_s* streams) {
  return &streams->tuneStack;
}

uint32_t sceneStreamGetTuneCount(const sceneStreamWorkspace_s* streams) {
  return static_cast<uint32_t>(streams->tuneStack.count);
}

// The ref of the tune on top of the stack (native only, unmarked). Retail quirk: on an empty stack the original reads
// the word before the refs (the ambient stack's count); natively there is no tune, -1.
int32_t sceneStreamGetTopTuneRef(const sceneStreamWorkspace_s* streams) {
  const int32_t count = streams->tuneStack.count;
  return count > 0 ? streams->tuneStack.refs[count - 1] : -1;
}

}  // namespace detip::native::scene
