// rendermanager_system_common, native: the render manager's job records: per slot and job type, the command buffer a
// job records, whether the renderer has run it, and what the job left when it finished. Spawning a job (a thread
// message to the render thread), waiting for one, the darkness tint and the shadow buffer's UV transform.

#include <cstdint>

#include "core/frame_stats.h"
#include "core/profile.h"
#include "game/draw/draw_pending.h"
#include "game/rendermanager/rendermanager.h"
#include "game/rendermanager/rendermanager_wait.h"
#include "game/rendermanager/rendermanager_pending.h"
#include "game/thread/thread.h"
#include "core/native.h"

namespace detip::native::rendermanager {

namespace {

// A slot's job records are 3143 words apart (the size of a scene's render manager).
constexpr uint32_t kSlotBytes = 3143 * 4;

// The job message to the render thread.
constexpr uint32_t kMsgJob = 12;
constexpr uint32_t kRenderThread = 2;

// The UV scale and offset of the shadow buffer's texture space.
constexpr uint32_t kShadowViewMatrix = 6;
constexpr uint32_t kShadowProjectionMatrix = 8;

// The job records of a slot.
rendermanagerJobRecords_s* Records(scene::sceneRenderManagerWorkspace_s* manager, uint32_t slot) {
  return reinterpret_cast<rendermanagerJobRecords_s*>(reinterpret_cast<uint8_t*>(manager) + slot * kSlotBytes);
}

ml::mlMtx44 Identity() {
  ml::mlMtx44 m{};
  for (uint32_t i = 0; i < 4; ++i) {
    m.m[i][i] = 1.0f;
  }
  return m;
}

}  // namespace

// rendermanagerGetDarknessTint(manager, tint, scalars): the post process' darkness tint and its scalars, copied as
// they are.
void rendermanagerGetDarknessTint(const scene::sceneRenderManagerWorkspace_s* manager, ml::mlVec4* tint, ml::mlVec4* scalars) {
  const ml::mlVec4* from = scene::sceneRenderManagerGetDarknessTint(manager);
  *tint = from[0];
  *scalars = from[1];
}
DETIP_NATIVE(sub_82256208, rendermanagerGetDarknessTint);

// rendermanagerGetFinishedCommandBuffer(manager, parity, slot, value, type): the job's command buffer once the renderer
// has run it (and the tick it handed back into value), else 0. A type above 5 traps, as the original's six entry jump
// table has no entry for it.
uint32_t rendermanagerGetFinishedCommandBuffer(scene::sceneRenderManagerWorkspace_s* manager, uint32_t parity, uint32_t slot, uint32_t* value, uint32_t type) {
  if (type >= kJobTypes) {
    __builtin_trap();
  }
  const rendermanagerJobRecord_s& record = Records(manager, slot)->types[type];
  if (record.rendered[parity] == 0) {
    return 0;
  }
  const uint32_t buffer = record.commandBuffer[parity];
  *value = record.finishedValue[parity];
  return buffer;
}
DETIP_NATIVE(sub_822566A0, rendermanagerGetFinishedCommandBuffer);

// rendermanagerGetCommandBuffer(manager, parity, slot, type): the job's command buffer.
uint32_t rendermanagerGetCommandBuffer(scene::sceneRenderManagerWorkspace_s* manager, uint32_t parity, uint32_t slot, uint32_t type) {
  if (type >= kJobTypes) {
    __builtin_trap();
  }
  return Records(manager, slot)->types[type].commandBuffer[parity];
}
DETIP_NATIVE(sub_82256840, rendermanagerGetCommandBuffer);

// rendermanagerSystemCommonSetCommandBufferHasBeenRendered(manager, parity, slot, type): the job marked as run.
void rendermanagerSystemCommonSetCommandBufferHasBeenRendered(scene::sceneRenderManagerWorkspace_s* manager, uint32_t parity, uint32_t slot, uint32_t type) {
  if (type >= kJobTypes) {
    __builtin_trap();
  }
  Records(manager, slot)->types[type].rendered[parity] = 1;
}
DETIP_NATIVE(sub_82256908, rendermanagerSystemCommonSetCommandBufferHasBeenRendered);

// rendermanagerOnJobFinished(manager, parity, type, slot, a, b): the job no longer busy, with its two results (job type
// 5 has none). Nothing for a type above 5.
void rendermanagerOnJobFinished(scene::sceneRenderManagerWorkspace_s* manager, uint32_t parity, uint32_t type, uint32_t slot, uint32_t a, uint32_t b) {
  if (type > 5) {
    return;
  }
  rendermanagerJobRecord_s& record = Records(manager, slot)->types[type];
  record.busy[parity] = 0;
  if (type == 5) {
    return;
  }
  record.resultA[parity] = a;
  record.resultB[parity] = b;
}
DETIP_NATIVE(sub_822569E0, rendermanagerOnJobFinished);

// rendermanagerGlobalStateGetShadowbufferDualUVTransformMtx(state, index, out): the shadow buffer's view times its
// projection (the state's matrices index + 6 and index + 8), then scaled by (0.5, -0.5) and offset by (0.5, 0.5) into
// texture space.
void rendermanagerGlobalStateGetShadowbufferDualUVTransformMtx(const rendermanagerGlobalState_s* state, uint32_t index, ml::mlMtx44* out) {
  ml::mlMtx44 scale = Identity();
  scale.m[0][0] = 0.5f;
  scale.m[1][1] = -0.5f;
  ml::mlMtx44 offset = Identity();
  offset.m[3][0] = 0.5f;
  offset.m[3][1] = 0.5f;
  d3dx::D3DXMatrixMultiply(out, &state->matrices[index + kShadowViewMatrix], &state->matrices[index + kShadowProjectionMatrix]);
  d3dx::D3DXMatrixMultiply(out, out, &scale);
  d3dx::D3DXMatrixMultiply(out, out, &offset);
}
DETIP_NATIVE(sub_82255F80, rendermanagerGlobalStateGetShadowbufferDualUVTransformMtx);

// rendermanagerSystemCommonRender(manager, type, scene, slot): while the render thread runs, the command buffers made
// sure of, then, unless this tick's job of that type is still busy, a job message sent to the render thread: the job
// marked busy with the tick it was spawned on, and the render state captured into the message (job types 3 and 4 with
// the scene's draw mode). The original returns what its last call left in r3, which no caller reads.
void rendermanagerSystemCommonRender(scene::sceneRenderManagerWorkspace_s* manager, uint32_t type, app::appScene_s* scene, uint32_t slot) {
  const uint32_t parity = app::appGetTickCount() & 1;
  if (rendermanagerGetSyncFlags()->started == 0) {
    return;
  }
  rendermanagerEnsureCommandBuffers(manager, slot, type, scene);
  if (type > 5) {
    return;
  }
  if (Records(manager, slot)->types[type].busy[parity] != 0) {
    return;
  }
  thread::threadMsg_s* msg = nullptr;
  thread::threadMsgCreate(kMsgJob, kRenderThread, &msg);
  rendermanagerJobMsg_s* job = static_cast<rendermanagerJobMsg_s*>(thread::threadMsgGetPayload(msg));
  job->parity = parity;
  job->parityCopy = parity;
  job->type = type;
  job->scene = scene;
  job->slot = slot;
  job->flags = 0;
  rendermanagerJobRecord_s& record = Records(manager, slot)->types[type];
  record.busy[job->parity] = 1;
  record.finishedValue[job->parity] = app::appGetTickCount();
  // Jobs 3 and 4 hand the capture the scene's render setup callback (the word at +12572 past the manager, the scene's
  // doneCallback), which gives their draw mode; natively the capture reads it from the scene itself.
  const uint32_t withDrawMode = (type == 3 || type == 4) ? 1u : 0u;
  rendermanagerCaptureGlobalState(&job->state, job->parity, job->parityCopy, scene, withDrawMode);
  thread::threadMsgSend(msg);
}
DETIP_NATIVE(sub_822562E8, rendermanagerSystemCommonRender);

// rendermanagerSystemCommonWaitForJobToFinish(manager, parity, type, slot): the game thread's mail handled until the
// job is no longer busy (at least once for a job type of 0 to 5; nothing for a type above 5).
void rendermanagerSystemCommonWaitForJobToFinish(scene::sceneRenderManagerWorkspace_s* manager, uint32_t parity, uint32_t type, uint32_t slot) {
  if (type > 5) {
    return;
  }
  DETIP_ZONE("wait for render job");
  const profile::FrameStatScope stat(profile::FrameStat::kJobWait);
  game::gameThreadMsgPinataCheckPostbox();
  const volatile uint32_t* busy = &Records(manager, slot)->types[type].busy[parity];
  while (*busy != 0) {
    thread::threadMsgWaitForMail(kJobWaitSleepMs);  // native only: asleep between looks (rendermanager_wait.h)
    game::gameThreadMsgPinataCheckPostbox();
  }
}
DETIP_NATIVE(sub_82256B38, rendermanagerSystemCommonWaitForJobToFinish);

}  // namespace detip::native::rendermanager
