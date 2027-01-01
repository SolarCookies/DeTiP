#pragma once

// weather, native: the draw calls weatherSetVertexShaderTransform and weatherCelestialDrawThunk make that have no
// native version yet.

#include <cstdint>

#include "ml/ml_types.h"

namespace detip::native::gpu {

struct D3DDevice;

}  // namespace detip::native::gpu

namespace detip::native::drawcommon {

// drawCommonSetVertexShaderTransformMtxWithDeviceAndSuppliedMatrices(device, first, world, view, projection)
// (sub_82202610) and its XZ reflected form (sub_82202798, the reflection plane's height after world): the vertex shader's
// transform constants from the matrices given.
void drawCommonSetVertexShaderTransformMtxWithDeviceAndSuppliedMatrices(gpu::D3DDevice* device, uint32_t first, const ml::mlMtx44* world, const ml::mlMtx44* view, const ml::mlMtx44* projection);
void drawCommonSetVertexShaderTransformMtxXZReflectedWithDeviceAndSuppliedMatrices(gpu::D3DDevice* device, uint32_t first, const ml::mlMtx44* world, float planeY, const ml::mlMtx44* view, const ml::mlMtx44* projection);

}  // namespace detip::native::drawcommon

namespace detip::native::weather {

struct weatherComponentBaseInstance_s;

// weatherCelestialDraw(instance, device, pass) (sub_822A3DF8): the sun or moon drawn.
void weatherCelestialDraw(weatherComponentBaseInstance_s* instance, gpu::D3DDevice* device, uint32_t pass);

}  // namespace detip::native::weather

namespace detip::native::weather {

struct weatherObject_s;

// weather_main.cpp (weather.h, the weather module's own header, does not declare it).
void weatherSetVertexShaderTransform(weatherObject_s* weather, const ml::mlMtx44* world, gpu::D3DDevice* device);

}  // namespace detip::native::weather
