#pragma once

// The game's own draws on its device (docs/native_device_draw.md): what the game drew by setting the D3D device's
// shaders, vertex declaration, textures and render states by hand and then drawing vertices it wrote on the CPU
// (BeginVertices), outside any module of its own: the journal's backdrop (drawScreenRect) and the other screen space
// helpers. The game's device record keeps what it set (game/render/render_device_draw.h) and turns each such draw into
// a DeviceDraw: the game's vertex and pixel shader pair as a program (shaders/render_device.hlsl), the draw state, the
// constants it set and a run of the record's vertices.

#include <cstdint>
#include <vector>

#include "render/render_frame.h"
#include "render/render_types.h"

namespace detip::native::render::device {

// The game's shader pairs (shaders/render_device.hlsl).
enum class DeviceProgram : uint8_t {
  kScreenQuadCopy,  // DeviceScreenQuadVS / DeviceCopyPS: VS g_vsScreenQuad 0x82BF2354, PS g_psCopy 0x82BF3E50
  kSprite2dTexC0,   // DeviceSprite2dVS / DeviceTexC0PS: VS g_vsSprite2d 0x82BF2344, PS g_psTexC0 0x82BF3E90
  kAvatarShatterCopy,  // DeviceAvatarShatterVS / DeviceCopyPS: VS g_vsAvatarShatter 0x82BF23C4, PS g_psCopy 0x82BF3E50
  kFlatDistortWorld,   // DeviceFlatDistortWorldVS / PS: VS g_vsFlatDistortWorld 0x82BF26B4, PS g_psFlatDistortWorld 0x82BF4130
  kFlatDistortScreen,  // DeviceFlatDistortScreenVS / PS: VS g_vsFlatDistortScreen 0x82BF26C4, PS g_psFlatDistortScreen 0x82BF4140
  kLightPillar,        // DeviceLightPillarVS / PS: VS g_vsLightPillar 0x82BF26A4, PS g_psLightPillar 0x82BF4050
  kLightShaft,         // DeviceLightShaftVS / PS: VS 0x82BF2704, PS 0x82BF40A0 (the volumetric light shafts)
  kCount,
};

// The primitive types the game draws with (D3DPRIMITIVETYPE on the Xbox 360: 4 a triangle list, 6 a strip, 13 a quad
// list). A quad list is drawn through the renderer's own index list, four vertices a quad.
enum class DeviceTopology : uint8_t { kTriangleList, kTriangleStrip, kQuadList };

// One vertex: the game's g_declScreenPos3ColorUv (0x82BF2CCC) in host form, the colour as the bytes red, green, blue,
// alpha; and a second colour, which only g_declPos3UvColor2 (0x82BF2CDC, the flat effects') has (zero for the others).
struct DeviceVertex {
  float position[3];
  uint8_t colour[4];
  float uv[2];
  uint8_t colour1[4];
};
static_assert(sizeof(DeviceVertex) == 28, "DeviceVertex must match the input layout");

// The samplers a device draw binds (s0 to s2): the flat effects read three, the others s0 only.
constexpr uint32_t kDeviceTextures = 3;

// g_Flags.x bits.
constexpr uint32_t kFlagReversedDepth = 1;  // the draw's viewport ran the depth the other way
constexpr uint32_t kFlagAlphaTest = 2;      // the fixed function alpha test, with the compare in flags[1]

// DeviceConstants (shaders/render_device.hlsl), field for field.
struct DeviceConstants {
  float vertex_rows[4][4];       // VS c0..c3 as the game set them
  float vertex_rows_c4[4][4];    // VS c4..c7 (the sprites' projection rows)
  float pixel_c0[4];             // PS c0
  float alpha_reference[4];      // x: ALPHAREF
  uint32_t flags[4];             // x: kFlag* bits; y: the alpha test's compare (Compare)
  uint32_t texture_border[4];    // x: s0's border mode, filled by the renderer
  float pixel_c5[4];             // PS c5 (the flat effects' u clamp: x subtracted, then at most y)
  float vertex_rows_c8[4][4];    // VS c8..c11 (the light shafts' texture projection rows)
};
static_assert(sizeof(DeviceConstants) == 272, "DeviceConstants must match the shader's constant buffer");

struct DeviceDraw {
  DeviceProgram program = DeviceProgram::kScreenQuadCopy;
  DeviceTopology topology = DeviceTopology::kTriangleList;
  uint32_t first_vertex = 0;  // in the record's vertices
  uint32_t vertex_count = 0;
  BlendState blend;
  DepthState depth;
  TextureRef textures[kDeviceTextures];  // s0 to s2, none where unset
  // The device's viewport in pixels of the pass's targets; the whole targets when it is empty.
  Viewport viewport;
  DeviceConstants constants{};
};

class DeviceWork final : public Work {
 public:
  bool Record(frame::FrameContext& context) const override;  // device_work_frame.cpp
  bool ReadsSceneCopy() const override;

  std::vector<DeviceDraw> draws;  // in the game's order
  std::vector<DeviceVertex> vertices;
};

}  // namespace detip::native::render::device
