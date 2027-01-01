#pragma once

// A render job's command buffer, native (docs/native_renderer.md 4.1). On the console a job recorded its draws into a
// Direct3D command buffer on a device of its own, and the game thread ran the buffer on the main device a tick later.
// Natively the buffer is the list of records the job made, with the pass they belong to and that pass's view (a run of
// them a pass); running it adds them to the game's open frame. Nothing in a record points into the game's memory, so a buffer may outlive
// what it drew.
//
// The render manager's job records hold a buffer as a 32 bit word, as they did on the console; natively a small handle,
// 0 for none. A buffer is written by the job that owns it and read by the game thread once the job is finished (the
// job records' busy words order the two), so it needs no lock of its own.

#include <cstdint>
#include <memory>

#include "game/render/render_device.h"
#include "render/render_types.h"

namespace detip::native::render {

class Work;

// D3DDevice_CreateCommandBuffer: a new, empty buffer. Any thread; buffers last for the program.
uint32_t renderCommandBufferCreate();

// D3DDevice_BeginCommandBuffer: the buffer emptied, and the device recording into it from here on. The records are for
// `pass`, seen through `view`.
void renderCommandBufferBegin(gpu::D3DDevice* device, uint32_t buffer, PassId pass, const View& view);

// The records from here on are for another pass, seen through another view: a job that changed its render target (the
// dual shadow job draws both cascades into one buffer).
void renderCommandBufferNextPass(const gpu::D3DDevice* device, PassId pass, const View& view);

// D3DDevice_EndCommandBuffer.
void renderCommandBufferEnd(gpu::D3DDevice* device);

// A record added to the buffer the device records into; dropped when it records into none (the main device, whose draws
// outside a job have no pass yet).
void renderCommandBufferAdd(const gpu::D3DDevice* device, std::shared_ptr<const Work> work);

// Native only. The records added from here on, in the same pass, are seen through another view: several views drawn
// into parts of one target (the cube shadow's six faces, render/frame/frame_view_work.h).
void renderCommandBufferSetView(const gpu::D3DDevice* device, const View& view);

// Alpha to mask on, with the four pixels' dither offsets, for the next model the device records
// (gpu::D3DDevice::alphaToMask).
void renderDeviceEnableAlphaToMask(gpu::D3DDevice* device, uint32_t offsets);

// D3DDevice_RunCommandBuffer on the main device: the buffer's records added to the game's open frame. Game thread.
void renderCommandBufferRun(uint32_t buffer);

// Native only. The console drew into a texture by drawing into a surface (its own, or the current target), then
// resolving the surface into the texture (the water's environment cube, the pinata labels). Natively the device's
// records from renderDeviceBeginOffscreen on are an offscreen pass seen through `view`; renderDeviceEndOffscreen, the
// resolve, names the render texture it draws into (render_frame.h, Offscreen), adds the pass to the open frame (or the
// next one) and the device records where it did before. One offscreen pass at a time a device.
struct Offscreen;
void renderDeviceBeginOffscreen(gpu::D3DDevice* device, const View& view);
void renderDeviceEndOffscreen(gpu::D3DDevice* device, const Offscreen& target);

// Native only. The camera of the device's offscreen pass changed for all its records, as a console caller changed the
// camera after it began drawing into the surface (the avatar viewer turns the ortho camera on after the clear). Nothing
// outside an offscreen pass.
void renderDeviceSetOffscreenView(gpu::D3DDevice* device, const View& view);

}  // namespace detip::native::render
