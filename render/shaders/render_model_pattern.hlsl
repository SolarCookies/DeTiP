// A pinata in a pattern's colours, a mod's custom variant (docs/native_fabric_variants.md 4): the models' pixel shaders
// (render_model.hlsl) with the pattern's parts compiled in, in each of the forms the renderer draws a model in
// (models/model_work_frame.cpp, FrameModelResources). The vertex shaders are the models' own.

#define DETIP_MODEL_PATTERN
#include "render_model.hlsl"

float4 ModelPatternPS(ModelInterpolators i) : SV_Target0 { return ModelColour(i, false, false); }

float4 ModelPatternRayPS(ModelInterpolators i) : SV_Target0 { return ModelColour(i, true, false); }

GBufferTargets ModelPatternGBufferPS(ModelInterpolators i) { return ModelGBufferFill(i, false); }

#if defined(DETIP_RAY_QUERIES) && defined(DETIP_STAGE_FRAGMENT)
float4 ModelPatternReflectPS(ModelInterpolators i) : SV_Target0 { return ModelColour(i, false, true); }

GBufferTargets ModelPatternGBufferReflectPS(ModelInterpolators i) { return ModelGBufferFill(i, true); }
#endif
