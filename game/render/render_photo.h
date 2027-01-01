#pragma once

// render_photo, native: the textures and buffers the camera tool's photos are made of (docs/native_photos.md).
//
// On the console a photo is a texture the frame is resolved into before the UI draws (renderTextureCreate,
// renderResolveFrameIntoTexture), saved as JPEG by D3DX into an ID3DXBuffer (D3DXSaveTextureToFileInMemory), and read
// back for the album as a texture of the size the page asks for (D3DXCreateTextureFromFileInMemoryEx). Natively:
//
// * renderTexture_s is the capture: the renderer reads the scene of the frame being built back to the CPU as the UI pass
//   begins (Renderer::ReadScene), and the photo is that picture's middle 16:9 scaled to the console's 1280 by 720.
// * renderBuffer_s is either the JPEG's bytes (a buffer) or a texture made from a JPEG (a render texture the CPU wrote),
//   as the guest's photo code hands both around through the same words (the read's callback is given the texture where
//   the write's is given the buffers).
//
// Nothing here reaches the game's state: the photo's pixels and bytes only go into its content file and onto the
// screen. The threads: the capture is made and resolved on the game thread, read back on the render thread, and saved
// as JPEG and decoded on the vision thread (game/vision/vision_thread.cpp), which waits for the read back.

#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <vector>

#include "render/render_types.h"

namespace detip::native::render {

struct renderTexture_s;  // the capture texture of a photo
struct renderBuffer_s;   // a JPEG's bytes or a texture made from one

// The console's back buffer, the size a photo is kept at whatever the window's.
inline constexpr uint32_t kPhotoWidth = 1280;
inline constexpr uint32_t kPhotoHeight = 720;

// renderTextureCreate(width, height, depth, levels, usage, format, pool, type) (0x8265C168, D3DDevice_CreateTexture):
// the camera's capture texture, empty until a frame is resolved into it. The guest's size and format are the back
// buffer's (the camera's capture size); natively the picture is kept at kPhotoWidth by kPhotoHeight whatever they are.
renderTexture_s* renderTextureCreate(uint32_t width, uint32_t height, uint32_t depth, uint32_t levels, uint32_t usage, uint32_t format, uint32_t pool, uint32_t type);
// Its release (D3DResource_Release, inlined): freed once a read back still under way for it is done.
void renderTextureRelease(renderTexture_s* texture);

// renderResolveFrameIntoTexture(texture) (D3DDevice_Resolve, inlined in uiSystemDraw): the frame being built, as the UI
// pass begins, resolved into the capture once the renderer has drawn it. Without a renderer the capture fails at once.
void renderResolveFrameIntoTexture(renderTexture_s* texture);

// Native only, for the photo's write (supportPinataPhoto_meSaveToJpeg): the capture saved as JPEG once its resolve is
// read back (waiting for it), at the best quality whose file is at most maxBytes (0: any size). Null when the resolve
// failed or never came.
renderBuffer_s* renderTextureSaveToJpegInMemory(renderTexture_s* texture, uint32_t maxBytes);

// Native only, for the pictures folder (game/photos): the photo in full, its frame's middle 16:9 as it was drawn. The
// reader keeps the capture after its texture is released and may be called once, from any thread: it waits for the read
// back, and returns none when that failed or never came.
struct renderPhotoPicture_s {
  uint32_t width = 0;
  uint32_t height = 0;
  std::vector<uint8_t> rgb;  // rows packed
};
using renderPhotoReader = std::function<std::optional<renderPhotoPicture_s>()>;
renderPhotoReader renderTextureGetPhotoReader(renderTexture_s* texture);

// Native only, for the photo's thumbnail: a JPEG decoded, scaled to width by height and saved as JPEG again at most
// maxBytes (D3DXCreateTextureFromFileInMemoryEx then D3DXSaveTextureToFileInMemory). Null when it does not decode.
renderBuffer_s* renderJpegResizedInMemory(const renderBuffer_s* jpeg, uint32_t width, uint32_t height, uint32_t maxBytes);

// Native only, for the album's pictures from the pictures folder: a picture of 8 bit grey, RGB or RGBA pixels (rows packed)
// scaled to width by height and saved as a JPEG of at most maxBytes. Empty when it does not fit. On any thread.
std::vector<uint8_t> renderPictureToJpeg(std::span<const uint8_t> pixels, uint32_t channels, uint32_t fromWidth, uint32_t fromHeight, uint32_t width, uint32_t height, uint32_t maxBytes);

// The ID3DXBuffer calls (inlined): a buffer's bytes and their count, and its release (a texture's too). A texture has
// no bytes.
void* renderBufferGetPointer(renderBuffer_s* buffer);
uint32_t renderBufferGetSize(renderBuffer_s* buffer);
void renderBufferRelease(renderBuffer_s* buffer);

// The texture a photo read made, as the ui draws it (renderBufferGetTexture in the party map's slideshow,
// renderBufferGetTextureId in the journal and the save list; the guest reads the D3D texture's word). None for a buffer.
TextureId renderBufferGetTexture(renderBuffer_s* buffer);
TextureId renderBufferGetTextureId(const renderBuffer_s* buffer);

// textureCreateFromJpegInMemory(data, size, width, height, texture) (0x82717390, D3DXCreateTextureFromFileInMemoryEx
// as the photo read calls it: one level, X8R8G8B8, a linear filter): a JPEG decoded and scaled to width by height into
// a texture the ui can draw. 0 with the texture, below 0 without one (the guest's E_FAIL).
int32_t textureCreateFromJpegInMemory(const void* data, uint32_t size, uint32_t width, uint32_t height, renderBuffer_s** texture);
// Its release (D3DResource_Release, inlined).
void textureRelease(renderBuffer_s* texture);

}  // namespace detip::native::render
