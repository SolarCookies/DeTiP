// ui, timelines: an element's named frames, the range it plays and the keyframes of its children, run by
// XuiAnimRun. The run follows XUITimeline::Run (826B8400), its sub timelines' (826B7A60) and the ease curve (826B0B50).
//
// What that means for the game's classes, which read it through XuiControlGetVisual and the timeline's getters:
//
// * The first run after a play sends message 20 (kXmNamedFrameEnd in the game's headers) for the start; reaching the
//   end of the range sends message 15 (kXmNamedFrameStart) for its end, again on every pass of a loop. The headers'
//   names for the two are the wrong way round; the numbers are XUI's. Both bubble up from the timeline's element.
// * The "current named frame" is the next one the timeline will come to, -1 past the last. So a range that ends on the
//   frame before another range's start reports that start with its end message, which is how the borders go from one
//   phase to the next.
// * A named frame's command runs as it is passed: 1 stops the timeline, 2 to 4 go to the target frame and loop from there
//   to the timeline's last frame (3 ignores the next stop, 4 stops on the next run).
// * Ranges are played looping, so it is a stop command that ends one.
//
// Not done: the start and end messages to each animated child, and events among the keyframes.

#include <algorithm>
#include <cmath>
#include <numbers>

#include "ui/ui_runtime.h"

namespace detip::native::ui {

namespace runtime {

namespace {

constexpr float kFrameMilliseconds = 16.666666f;            // a frame, 60 a second
constexpr float kFrameSlack = 0.1f / kFrameMilliseconds;     // XUI compares its milliseconds to a tenth
constexpr uint32_t kMessageEnd = kXmNamedFrameStart;             // 15
constexpr uint32_t kMessageStart = kXmNamedFrameEnd;             // 20

// The bits of a timeline's play state (XUITimeline's +4).
constexpr uint32_t kStopped = 1;
constexpr uint32_t kStarting = 2;

// A named frame's commands.
constexpr uint32_t kCommandStop = 1;
constexpr uint32_t kCommandGoto = 2;
constexpr uint32_t kCommandGotoAndPlay = 3;
constexpr uint32_t kCommandGotoAndStop = 4;

std::vector<uiXuiTimeline_s*>& Running() {
  static std::vector<uiXuiTimeline_s*> running;
  return running;
}

// A message about the timeline, with its element's handle, bubbled up from the element.
void Notify(uiXuiTimeline_s* timeline, uint32_t id) {
  uiXuiMessage_s msg{};
  uint32_t data = 0;
  uiXuiMessageInit(&msg, id);
  uiXuiMessageExtra(&msg, &data, sizeof(data));
  data = timeline->element->Outer();
  Bubble(timeline->element, &msg);
}

// The first named frame at or after a frame, -1 for none.
int32_t NextNamedFrame(const uiXuiTimeline_s* timeline, float frame) {
  for (uint32_t index = 0; index < timeline->namedFrames.size(); ++index) {
    if (static_cast<float>(timeline->namedFrames[index].time) >= frame) {
      return static_cast<int32_t>(index);
    }
  }
  return -1;
}

// A key's ease applied to the way `t` to the next (interpolation 2): a cubic from 0 to 1 whose handles have the length of
// the third byte and lean from the diagonal towards flat as the first (leaving the key) and second (reaching the next)
// grow; all three in hundredths.
float Ease(const std::array<uint8_t, 3>& ease, float t) {
  constexpr float kDiagonal = std::numbers::pi_v<float> / 4.0f;
  const auto part = [&](size_t index) { return static_cast<float>(static_cast<int8_t>(ease[index])) * 0.01f; };
  const float length = part(2);
  const float leaving = length * std::sin((1.0f - part(0)) * kDiagonal);
  const float reaching = 1.0f - length * std::sin((1.0f - part(1)) * kDiagonal);
  const float u = 1.0f - t;
  return 3.0f * u * t * (leaving * u + reaching * t) + t * t * t;
}

// The value between two keys, `t` of the way: numbers, vectors, rotations (the short way round) and colours are mixed,
// anything else holds the first key's.
uiXuiPackageValue_s Between(const uiXuiPackageValue_s& a, const uiXuiPackageValue_s& b, float t) {
  uiXuiPackageValue_s out = a;
  const auto mix = [t](float x, float y) { return x + (y - x) * t; };
  switch (a.type) {
    case uiXuiPackageValueType::Float: out.number = mix(a.number, b.number); break;
    case uiXuiPackageValueType::Vector:
      for (int i = 0; i < 3; ++i) out.vector[i] = mix(a.vector[i], b.vector[i]);
      break;
    case uiXuiPackageValueType::Quaternion: {
      float dot = 0.0f, length = 0.0f;
      for (int i = 0; i < 4; ++i) dot += a.vector[i] * b.vector[i];
      for (int i = 0; i < 4; ++i) {
        out.vector[i] = mix(a.vector[i], dot < 0.0f ? -b.vector[i] : b.vector[i]);
        length += out.vector[i] * out.vector[i];
      }
      if (length > 0.0f) {
        for (float& part : out.vector) part /= std::sqrt(length);
      }
      break;
    }
    case uiXuiPackageValueType::Colour:
      out.word = 0;
      for (int shift = 0; shift < 32; shift += 8) {
        out.word |= static_cast<uint32_t>(std::lround(mix(static_cast<float>(a.word >> shift & 0xFF), static_cast<float>(b.word >> shift & 0xFF)))) << shift;
      }
      break;
    default: break;
  }
  return out;
}

// The frame a timeline is at written into the element's children: each animated property the value of the last key at
// or before it, mixed towards the next (0 evenly, 1 not at all, 2 along the key's ease curve).
void ApplyFrame(uiXuiTimeline_s* timeline) {
  constexpr uint32_t kInterpolationHold = 1;
  constexpr uint32_t kInterpolationEase = 2;
  for (const uiXuiPackageSubTimeline_s& sub : timeline->subTimelines) {
    const auto& children = timeline->element->children;
    const auto child = std::find_if(children.begin(), children.end(), [&](const Element* at) { return at->id == sub.target; });
    if (child == children.end() || sub.keys.empty()) {
      continue;
    }
    size_t at = 0;
    while (at + 1 < sub.keys.size() && static_cast<float>(sub.keys[at + 1].frame) <= timeline->frame + kFrameSlack) {
      ++at;
    }
    const uiXuiPackageKeyFrame_s& key = sub.keys[at];
    if (static_cast<float>(key.frame) > timeline->frame + kFrameSlack) {
      continue;  // before the first key
    }
    const uiXuiPackageKeyFrame_s* next = at + 1 < sub.keys.size() && key.interpolation != kInterpolationHold ? &sub.keys[at + 1] : nullptr;
    float t = next != nullptr && next->frame > key.frame ? std::max(timeline->frame - static_cast<float>(key.frame), 0.0f) / static_cast<float>(next->frame - key.frame) : 0.0f;
    if (key.interpolation == kInterpolationEase) {
      t = Ease(key.ease, t);
    }
    for (size_t prop = 0; prop < sub.props.size() && prop < key.values.size(); ++prop) {
      if (next != nullptr && prop < next->values.size()) {
        SetPackageValue(*child, sub.props[prop], Between(key.values[prop], next->values[prop], t));
      } else {
        SetPackageValue(*child, sub.props[prop], key.values[prop]);
      }
    }
  }
}

// The named frame a timeline has just reached: the next one is now current, and its command runs.
void RunCommand(uiXuiTimeline_s* timeline) {
  const uiXuiNamedFrame_s& reached = timeline->namedFrames[static_cast<uint32_t>(timeline->currentNamedFrame)];
  if (++timeline->currentNamedFrame >= static_cast<int32_t>(timeline->namedFrames.size())) {
    timeline->currentNamedFrame = -1;
  }
  if (reached.command == kCommandStop) {
    if (timeline->playOnNext) {
      timeline->playOnNext = false;
    } else {
      timeline->playState = kStopped;
    }
  } else if (reached.command >= kCommandGoto && reached.command <= kCommandGotoAndStop) {
    timeline->start = static_cast<int32_t>(reached.target);
    timeline->end = static_cast<int32_t>(timeline->length);
    timeline->loop = true;
    timeline->playState = kStarting;
    timeline->frame = static_cast<float>(reached.target);
    timeline->currentNamedFrame = NextNamedFrame(timeline, timeline->frame - 2.0f * kFrameSlack);
    timeline->stopOnNext = reached.command == kCommandGotoAndStop;
    timeline->playOnNext = reached.command == kCommandGotoAndPlay;
  }
}

// XUITimeline::Run(this, frames): the timeline moved on, stepping from named frame to named frame so each one's command
// runs at its time, until the frames are used up, the range's end is reached or a command stops it.
void Run(uiXuiTimeline_s* timeline, float frames) {
  if (timeline->startPending) {
    timeline->startPending = false;
    timeline->frame = static_cast<float>(timeline->start + timeline->initialOffset);
    timeline->currentNamedFrame = NextNamedFrame(timeline, timeline->frame - 2.0f * kFrameSlack);
    frames = 0.0f;
  }
  const auto rangeEnd = [timeline] { return static_cast<float>(timeline->end < 0 ? static_cast<int32_t>(timeline->length) : timeline->end); };
  if (std::abs(rangeEnd() - static_cast<float>(timeline->start)) < kFrameSlack) {
    frames = 0.0f;
  }
  bool told = false;
  for (;;) {
    if (timeline->currentNamedFrame < 0) {
      timeline->currentNamedFrame = NextNamedFrame(timeline, timeline->frame);
    }
    float step = frames;
    if (timeline->currentNamedFrame >= 0) {
      const float named = static_cast<float>(timeline->namedFrames[static_cast<uint32_t>(timeline->currentNamedFrame)].time);
      if (named >= timeline->frame && timeline->frame + frames > named) {
        step = named - timeline->frame;
      }
    }
    timeline->frame += step;
    const bool atEnd = timeline->frame >= rangeEnd() - kFrameSlack;
    if (atEnd) {
      step = std::max(step - (timeline->frame - rangeEnd()), 0.0f);
      timeline->frame = rangeEnd();
    }
    ApplyFrame(timeline);
    if (!told && (timeline->playState & kStarting) != 0) {
      told = true;
      timeline->playState &= ~kStarting;
      Notify(timeline, kMessageStart);
    }
    const bool ended = timeline->notifyEnd >= 0 && timeline->frame >= static_cast<float>(timeline->notifyEnd) - kFrameSlack;
    if (timeline->stopOnNext) {
      timeline->stopOnNext = false;
      timeline->playState = kStopped;
    }
    const float reached = timeline->frame;
    if (timeline->currentNamedFrame >= 0 && reached >= static_cast<float>(timeline->namedFrames[static_cast<uint32_t>(timeline->currentNamedFrame)].time) - kFrameSlack) {
      RunCommand(timeline);
    }
    if (atEnd && timeline->loop && timeline->frame == reached) {
      timeline->frame = static_cast<float>(timeline->start);
    }
    if (ended) {
      Notify(timeline, kMessageEnd);
      return;
    }
    frames -= std::max(step, kFrameSlack);
    if ((timeline->playState & kStopped) != 0 || frames <= kFrameSlack) {
      return;
    }
  }
}

// Xui::XuiElement::PlayTimeline: the element's timeline played, and with `recurse` those of its children and theirs, a
// control's visual left out (it plays its own ranges) and an element that asks for no recursion not gone into.
void PlayTree(Element* element, int32_t start, int32_t initial, int32_t end, bool loop, bool recurse) {
  if (uiXuiTimeline_s* timeline = element->timeline.get()) {
    Play(timeline, start, initial, end, loop);
  }
  const NamedValue* alone = FindValue(element, u"DisableTimelineRecursion");
  if (!recurse || (alone != nullptr && alone->value.value != 0)) {
    return;
  }
  for (Element* child : element->children) {
    if (!ElementIsA(child, BuiltIn(BuiltInKind::kVisual))) {
      PlayTree(child, start, initial, end, loop, true);
    }
  }
}

}  // namespace

uiXuiTimeline_s* TimelineOf(Element* element) {
  return element != nullptr ? element->timeline.get() : nullptr;
}

int32_t FindNamedFrame(const uiXuiTimeline_s* timeline, std::u16string_view name) {
  for (uint32_t index = 0; index < timeline->names.size(); ++index) {
    if (timeline->names[index] == name) {
      return static_cast<int32_t>(index);
    }
  }
  return -1;
}

void Play(uiXuiTimeline_s* timeline, int32_t start, int32_t initial, int32_t end, bool loop) {
  timeline->start = start;
  timeline->end = end;
  timeline->notifyEnd = end;
  timeline->initialOffset = initial - start;
  timeline->loop = loop;
  timeline->playState = kStarting;
  timeline->startPending = true;
  timeline->currentNamedFrame = -1;
  timeline->stopOnNext = false;
  timeline->playOnNext = false;
  auto& running = Running();
  if (std::find(running.begin(), running.end(), timeline) == running.end()) {
    running.push_back(timeline);
  }
}

// Xui::_EndTimeline (826C23D8): the timeline's children set to its range's end (the timeline's last frame for an open
// range), the timeline stopped, and its end message (15) bubbled up from its element, as when the range ends by itself.
void EndTimeline(uiXuiTimeline_s* timeline) {
  if (timeline == nullptr) {
    return;
  }
  timeline->frame = static_cast<float>(timeline->end < 0 ? static_cast<int32_t>(timeline->length) : timeline->end);
  ApplyFrame(timeline);
  timeline->playState = kStopped;
  timeline->startPending = false;
  TimelinesForget(timeline);
  Notify(timeline, kMessageEnd);
}

void TimelinesForget(const uiXuiTimeline_s* timeline) {
  auto& running = Running();
  std::erase(running, timeline);
}

}  // namespace runtime

using namespace runtime;

// XuiAnimRun(milliseconds): every playing timeline moved on. S_OK.
int32_t uiXuiAnimRun(float milliseconds) {
  const float frames = milliseconds / kFrameMilliseconds;
  // A message sent while running may start or stop timelines (or destroy their elements), so the list is copied and
  // each timeline looked for again before it runs.
  const std::vector<uiXuiTimeline_s*> running = Running();
  for (uiXuiTimeline_s* timeline : running) {
    auto& live = Running();
    if (std::find(live.begin(), live.end(), timeline) == live.end() || (timeline->playState & kStopped) != 0) {
      continue;
    }
    const Lock lock(timeline->element);
    Run(timeline, frames);
  }
  std::erase_if(Running(), [](const uiXuiTimeline_s* timeline) { return (timeline->playState & kStopped) != 0; });
  return kXuiOk;
}

uiXuiTimeline_s* uiXuiElementGetTimeline(uiXuiHandle element) {
  return TimelineOf(ElementOf(element));
}

// XuiElementFindNamedFrame(element, name, frame): the frame a name marks, -1 (and E_INVALIDARG) when the element's
// timeline has no frame of that name or it has no timeline.
int32_t uiXuiElementFindNamedFrame(uiXuiHandle element, const char16_t* name, int32_t* frame) {
  *frame = -1;
  const uiXuiTimeline_s* timeline = TimelineOf(ElementOf(element));
  if (timeline == nullptr || name == nullptr) {
    return kXuiInvalidArg;
  }
  const int32_t index = FindNamedFrame(timeline, name);
  if (index < 0) {
    return kXuiInvalidArg;
  }
  *frame = static_cast<int32_t>(timeline->namedFrames[static_cast<uint32_t>(index)].time);
  return kXuiOk;
}

// XuiElementPlayTimeline(element, start, initial, end, loop, recurse): the element's timeline (and with recurse its
// children's) played from the initial frame to the end, an end below 0 the timeline's last frame; it begins with the
// next XuiAnimRun. S_OK whether there is a timeline or not.
int32_t uiXuiElementPlayTimeline(uiXuiHandle element, int32_t start, int32_t initial, int32_t end, uint32_t loop, uint32_t recurse) {
  Element* at = ElementOf(element);
  if (at == nullptr) {
    return kXuiNoElement;
  }
  PlayTree(at, start, initial, end, loop != 0, recurse != 0);
  return kXuiOk;
}

uint32_t uiXuiTimelineGetNamedFrameCount(const uiXuiTimeline_s* timeline) {
  return timeline != nullptr ? static_cast<uint32_t>(timeline->namedFrames.size()) : 0;
}

const uiXuiNamedFrame_s* uiXuiTimelineGetNamedFrame(const uiXuiTimeline_s* timeline, uint32_t index) {
  if (timeline == nullptr || index >= timeline->namedFrames.size()) {
    return nullptr;
  }
  return &timeline->namedFrames[index];
}

int32_t uiXuiTimelineGetLastNamedFrame(const uiXuiTimeline_s* timeline) {
  return timeline != nullptr ? timeline->currentNamedFrame : -1;
}

void uiXuiTimelinePlayRange(uiXuiTimeline_s* timeline, uint32_t from, uint32_t to, uint32_t loop) {
  if (timeline != nullptr) {
    Play(timeline, static_cast<int32_t>(from), static_cast<int32_t>(from), static_cast<int32_t>(to), loop != 0);
  }
}

uint32_t uiXuiTimelineGetPlayState(const uiXuiTimeline_s* timeline) {
  return timeline != nullptr ? timeline->playState : 0;
}

}  // namespace detip::native::ui
