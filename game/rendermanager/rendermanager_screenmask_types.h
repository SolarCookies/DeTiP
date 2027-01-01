#pragma once

// rendermanager_screenmask_types, native: the screen mask manager of a pinata scene, the one definition the render
// manager (rendermanager.h, which reads its query list) and the scene (scene_main_pinata_construct.cpp and
// scene_main_pinata_destruct.cpp, which make, clear and free it) share.

#include <cstddef>
#include <cstdint>

#include "render/render_types.h"
#include "core/native_ptr.h"

namespace detip::native::model {

struct modelInst_s;  // a drawn model (game/model)

}  // namespace detip::native::model

namespace detip::native::rendermanager {

// The tick parities a job's words come in pairs for.
inline constexpr uint32_t kTickParities = 2;

// The screen mask manager of a pinata scene (name proposed; made by sceneMainPinataConstruct and kept at
// sceneMainPinataWorkspace_s +0x8E0): the screen mask job's (job 6) records, a word a tick parity each (its command
// buffer, whether it was rendered, busy, the tick it was spawned on, whether it asked for a fence, its two results),
// whether its queries are paused and the fence of the last one, the items whose occlusion queries are in flight (the
// gl models, their query at +0x130), their count, and a made flag. 1128 bytes on the guest. A slot's part is 1096 bytes
// (274 words): the game uses slot and list 0 only, and a higher one reaches past the manager as on the guest.
inline constexpr uint32_t kScreenMaskPairs = 2;
inline constexpr uint32_t kScreenMaskQueries = 256;
struct rendermanagerScreenMaskManager_s {
  uint32_t commandBuffers[kScreenMaskPairs];                    // +0x000 (render_command_buffer.h)
  uint32_t rendered[kTickParities];                             // +0x008
  uint32_t busy[kTickParities];                                 // +0x010
  uint32_t spawnTick[kTickParities];                            // +0x018
  uint32_t fenceWanted[kTickParities];                          // +0x020 the job collected occlusion queries: fence them
  int32_t queriesPaused;                                        // +0x028
  uint32_t lastQueryFence;                                      // +0x02C 0xFFFF when reset or made
  uint32_t resultA[kTickParities];                              // +0x030
  uint32_t resultB[kTickParities];                              // +0x038
  Ptr<model::modelInst_s> queries[kScreenMaskQueries];          // +0x040
  int32_t queryCount;                                           // +0x440 cleared with the lists
  uint8_t unknown_444[4];                                       // +0x444
  int32_t made;                                                 // +0x448
  uint8_t unknown_44C[28];                                      // +0x44C
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(rendermanagerScreenMaskManager_s) == 1128 && offsetof(rendermanagerScreenMaskManager_s, queries) == 64 && offsetof(rendermanagerScreenMaskManager_s, queryCount) == 1088);
static_assert(offsetof(rendermanagerScreenMaskManager_s, queriesPaused) == 40 && offsetof(rendermanagerScreenMaskManager_s, made) == 1096);
#endif

}  // namespace detip::native::rendermanager
