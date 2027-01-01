// support_pinata_label_netsync_ida, native: the vision card reader. Each step of the vision thread counts a frame,
// lets go of the frames the camera read while it is off, and runs the card reader's state machine once under the
// workspace's stopwatch; the state machine takes the newest frame the camera read, traces the card's sides, orders them
// and finds its corners, fits its pose and reads its columns, letting go of the frame when it ends. The column readers'
// callback decodes one column of the card. Retail 0x82654388, 0x82653A60 and 0x8264F6F0, never decompiled in stage 1
// game/support/support_pinata/support_pinata_label_netsync.cpp, so converted straight from the IDB.

#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/support/support_pinata/support_pinata_label_netsync_ida.h"

#include <atomic>
#include <bit>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/db/db.h"
#include "game/os/os.h"
#include "game/support/support_pinata_label.h"
#include "game/support/support_pinata_label_pending.h"
#include "game/thread/thread.h"
#include "ml/ml_constants.h"

namespace detip::native::support {

namespace {

// The card reader's states.
constexpr int32_t kReaderIdle = 0;
constexpr int32_t kReaderFindSides = 2;
constexpr int32_t kReaderOrderSides = 3;
constexpr int32_t kReaderFitPose = 4;
constexpr int32_t kReaderLost = 5;
constexpr int32_t kReaderStartFrame = 6;
constexpr int32_t kReaderReadColumns = 7;

// The side finder's state once all four sides are traced, and the reasons a card was lost (lostSide): the sides would
// not order, the corners were not four, the markers fell off the frame.
constexpr uint32_t kFinderDone = 12;
constexpr int32_t kLostOrder = 5;
constexpr int32_t kLostCorners = 6;
constexpr int32_t kLostMarkers = 7;

// A frame buffer the card reader holds (the camera read it, state 2; the reader takes it as 3).
constexpr int32_t kFrameBufferCardReading = 3;

// The pose fit's start: the rotation searched from (-pi/2, -pi, -pi) (0x82161230, 0x821613D0) to (pi/2, pi, 0)
// (0x82161234, 0x8216123C), a step of pi/6 (0x821613CC) shrinking by half (0x820CC70C) to a degree (0x821611E0), and
// no error yet (FLT_MAX, 0x82161304).
constexpr float kSixthPi = std::bit_cast<float>(0x3F060A92u);
constexpr float kDegree = std::bit_cast<float>(0x3C8EFA35u);
constexpr float kNoError = std::bit_cast<float>(0x7F7FFFFFu);

// The side finder's first angle: a sixth of a turn's random share, less 1.8325958 (0x82161674, 105 degrees).
constexpr float kFinderAngleBase = std::bit_cast<float>(0x3FEA9280u);

// The cue lists' linear congruential random numbers.
constexpr uint32_t kRandomMultiplier = 1664525;
constexpr uint32_t kRandomIncrement = 1013904223;

// A column decoded up to three times, each in another mode.
constexpr uint32_t kColumnModes = 3;
constexpr uint32_t kColumnUnused = 16;

// The workspace's stopwatch (the osStopwatch at +0x1290 that its name, its word after and its eight slots lay out).
os::osStopwatch* Stopwatch(visionWorkspace_s* vision) {
  return reinterpret_cast<os::osStopwatch*>(&vision->name);
}

// The newest frame the camera read that nobody is filling, taken for the card reader (state 3) under the buffers'
// lock; null when there is none.
visionFrameBuffer_s* TakeNewestReadFrame(visionFrameBuffers_s* buffers) {
  thread::threadSpinLockLock(&buffers->lock);
  uint64_t newest = 0;
  visionFrameBuffer_s* best = nullptr;
  for (visionFrameBuffer_s& buffer : buffers->buffers) {
    thread::threadSpinLockLock(&buffer.lock);
    if (buffer.state == kFrameBufferRead && buffer.busy == 0 && buffer.frameTime > newest) {
      // The new newest keeps its lock; the one before is let go.
      if (best != nullptr) {
        thread::threadSpinLockUnlock(&best->lock);
      }
      newest = buffer.frameTime;
      best = &buffer;
    } else if (best != &buffer) {
      thread::threadSpinLockUnlock(&buffer.lock);
    }
  }
  if (best != nullptr) {
    best->state = kFrameBufferCardReading;
    thread::threadSpinLockUnlock(&best->lock);
  }
  thread::threadSpinLockUnlock(&buffers->lock);
  return best;
}

// The pose fit set to search from the start: no best rotation, the trial at the low end of the range.
void StartPoseFit(visionPoseFit_s* fit) {
  fit->best = ml::mlRot_s{0.0f, 0.0f, 0.0f};
  fit->low = ml::mlVec{-ml::kHalfPi, -ml::kPi, -ml::kPi};
  fit->high = ml::mlVec{ml::kHalfPi, ml::kPi, 0.0f};
  fit->trial.p = fit->low.x;
  fit->trial.y = fit->low.y;
  fit->state = 0;
  fit->trial.r = fit->low.z;
  fit->step = kSixthPi;
  fit->minStep = kDegree;
  fit->narrow = 1.0f;
  fit->stepShrink = 0.5f;
  fit->bestError = kNoError;
  for (float& error : fit->cornerErrors) {
    error = kNoError;
  }
}

// A card read started on the reader's frame: its texture locked for reading into the frame's image, the sides
// cleared, and the side finder pointed at the image with a random first angle.
void StartFrame(visionCardReader_s* reader) {
  visionFrameBuffer_s* frame = reader->frame;
  uint32_t pitch = 0;
  uint8_t* pixels = nullptr;
  db::dbTextureLockTexels(frame->texture.get(), &pitch, &pixels);
  frame->image.unknown_00 = pitch;
  frame->image.pixels = pixels;
  reader->sideCount = 0;
  for (visionCardSide_s& side : reader->sides) {
    side.point = {};
    side.score = 0;
    side.angle = 0.0f;
  }
  visionImage_s* image = &reader->frame->image;
  uint32_t* seed = ml::mlRndGetGlobalPtr();
  const uint32_t next = *seed * kRandomMultiplier + kRandomIncrement;
  *seed = next;
  reader->finder.state = 0;
  reader->finder.image = image;
  const float share = std::bit_cast<float>((next & 0x7FFFFFu) | 0x3F800000u);
  reader->finder.angle = (share - 1.0f) * kSixthPi - kFinderAngleBase;
}

}  // namespace

// visionCardReaderUpdateState(vision, reader): one step of the card reader. Idle: the newest read frame taken (1 when
// there is none). Starting a frame: see StartFrame. Then the sides traced (each trace may take several steps), ordered
// and cornered, the pose fitted, and the columns read through the markers; a card lost on the way (its reason in
// lostSide) or not read lets the frame go. 1 when a card was read, else 0.
uint32_t visionCardReaderUpdateState(visionWorkspace_s* vision, visionCardReader_s* reader) {
  switch (static_cast<int32_t>(reader->unknown_000)) {
    case kReaderIdle: {
      visionFrameBuffer_s* frame = TakeNewestReadFrame(&vision->frameBuffers);
      if (frame == nullptr) {
        return 1;
      }
      reader->frame = frame;
      reader->lostSide = 0;
      reader->unknown_000 = kReaderStartFrame;
      return 0;
    }
    case kReaderStartFrame:
      StartFrame(reader);
      reader->unknown_000 = kReaderFindSides;
      return 0;
    case kReaderFindSides:
      if (visionCardReaderFindSides(reader, &reader->finder) == 0) {
        return 0;
      }
      reader->unknown_000 = reader->finder.state == kFinderDone ? kReaderOrderSides : kReaderLost;
      return 0;
    case kReaderOrderSides:
      if (visionCardReaderOrderSides(reader) == 0) {
        reader->lostSide = kLostOrder;
        reader->unknown_000 = kReaderLost;
        return 0;
      }
      if (visionCardReaderFindCorners(reader) != 4) {
        reader->lostSide = kLostCorners;
        reader->unknown_000 = kReaderLost;
        return 0;
      }
      for (uint32_t side = 0; side < 4; ++side) {
        visionCardReaderRefineSide(reader, side);
      }
      StartPoseFit(&reader->fit);
      reader->unknown_000 = kReaderFitPose;
      return 0;
    case kReaderFitPose:
      if (visionCardReaderFitPose(reader, &reader->fit) == 0) {
        return 0;
      }
      reader->unknown_000 = kReaderReadColumns;
      return 0;
    case kReaderReadColumns:
      if (visionCardReaderProjectMarkers(reader) == 0) {
        reader->lostSide = kLostMarkers;
        reader->unknown_000 = kReaderLost;
        return 0;
      }
      visionCardReaderSampleGrid(reader);
      if (visionReadCardColumns(vision, reader, reader->columns) == 0) {
        reader->unknown_000 = kReaderLost;
        return 0;
      }
      visionCardReaderReleaseFrame(reader);
      reader->unknown_000 = kReaderIdle;
      return 1;
    case kReaderLost:
      reader->unknown_DBC[0] = 0;
      visionCardReaderReleaseFrame(reader);
      reader->unknown_000 = kReaderIdle;
      return 0;
    default:
      return 0;
  }
}
DETIP_NATIVE(sub_82653A60, visionCardReaderUpdateState);

// visionCardReaderStep(vision): the frame counted; while the camera is not active every frame it read or finished is
// freed (under the buffers' lock); then the card reader stepped once, timed by the workspace's stopwatch. Always 1.
// The original also reads the performance counter between the step and the stop while the thread's stopwatch slot is
// nested, and drops the value; that read is left out.
uint32_t visionCardReaderStep(visionWorkspace_s* vision) {
  ++vision->frameTime;
  if (vision->camera.active == 0) {
    visionFrameBuffers_s* buffers = &vision->frameBuffers;
    thread::threadSpinLockLock(&buffers->lock);
    for (visionFrameBuffer_s& buffer : buffers->buffers) {
      thread::threadSpinLockLock(&buffer.lock);
      if (buffer.state == kFrameBufferRead || buffer.state == kFrameBufferDone) {
        buffer.state = kFrameBufferFree;
      }
      thread::threadSpinLockUnlock(&buffer.lock);
    }
    thread::threadSpinLockUnlock(&buffers->lock);
  }
  os::osStopwatch* watch = Stopwatch(vision);
  os::osStopwatchReset(watch);
  os::osStopwatchStart(watch);
  visionCardReaderUpdateState(vision, &vision->reader);
  os::osStopwatchStop(watch);
  return 1;
}
DETIP_NATIVE(sub_82654388, visionCardReaderStep);

// visionReadCardRecord(reader, cardReader, column): the column of the card's frame inside the column's rectangle
// decoded into its text (after its lead word), in up to three modes until one reads it or the run threshold finds too
// few runs. The lead word keeps whether it was read; a column not read has an empty text.
uint32_t visionReadCardRecord(void* reader, visionCardReader_s* cardReader, visionColumnReader_s* column) {
  uint32_t tooFew = 0;
  uint32_t read = 0;
  const visionImage_s* image = &cardReader->frame->image;
  const ml::mlVec2 extent = {column->rect[2] - column->rect[0], column->rect[3] - column->rect[1]};
  const auto* origin = reinterpret_cast<const ml::mlVec2*>(column->rect);
  char* text = column->text + sizeof(uint32_t);
  for (uint32_t mode = 0; mode < kColumnModes && tooFew == 0;) {
    read = visionDecodeColumn(cardReader, image, origin, &extent, kColumnUnused, text, mode++, &tooFew);
    if (read != 0) {
      break;
    }
  }
  const uint32_t lead = read;
  std::memcpy(column->text, &lead, sizeof(lead));
  if (read == 0) {
    text[0] = 0;
  }
  return read;
}
DETIP_NATIVE(sub_8264F6F0, visionReadCardRecord);

}  // namespace detip::native::support
