#pragma once

// The asset workers (docs/native_assets.md 3.8, stage 5 of its plan), native only: a small pool of threads that build
// assets before the game thread asks for them, so a background open or a queued one overlaps with the rest of its frame.
// The pool only runs the work it is given; what a build is, and how the game thread takes or waits for one, is the
// service's (asset_service.cpp). A worker never calls game code, never completes anything for the game and never frees
// anything the game holds (D6), so the workers need no lockstep turn.

#include <cstdint>

namespace detip::native::assets {

// The queue's classes, served in this order (3.8).
enum class WorkClass : uint8_t {
  kWantedNow,  // an aid the game thread is waiting on
  kStarted,    // an aid the game opened in the background (OpenBegin) and polls on its next assetSectionTick
  kAhead,      // an aid the game queued behind other background loads, built ahead of its turn
  kCount,
};

// Builds one aid on a worker.
using WorkFn = void (*)(uint64_t aid);

// Starts `count` workers named "asset worker N", below the game thread's priority, running `work` for each aid queued.
// 0 starts none: every build then runs on the thread that asks, as before the workers.
void WorkersStart(uint32_t count, WorkFn work);
// Drops what is still queued, lets the running builds end and joins the workers.
void WorkersStop();
uint32_t WorkersCount();
// On desktops the processor count less two, between 1 and 6 (3.8).
uint32_t WorkersDefaultCount();

// Queues an aid in a class, or moves one still queued up to a class served sooner. False when there are no workers.
bool WorkersPush(uint64_t aid, WorkClass workClass);
// Takes an aid off the queue before a worker started it (the game thread then builds it itself, with no handoff). False
// when it is not queued: a worker has it, or it was never queued.
bool WorkersTake(uint64_t aid);

}  // namespace detip::native::assets
