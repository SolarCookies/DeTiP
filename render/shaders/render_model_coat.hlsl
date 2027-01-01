// A model in a mod's coat (docs/native_fabric_variants.md 16.3): the models' pixel shaders (render_model.hlsl) with the coat's
// parts compiled in, in each of the forms the renderer draws a model in (models/model_work_frame.cpp, FrameModelResources). The
// vertex shaders are the models' own.

#define DETIP_MODEL_COAT
#include "render_model.hlsl"

float4 ModelCoatPS(ModelInterpolators i) : SV_Target0 { return ModelColour(Coated(i), false, false); }

float4 ModelCoatRayPS(ModelInterpolators i) : SV_Target0 { return ModelColour(Coated(i), true, false); }

GBufferTargets ModelCoatGBufferPS(ModelInterpolators i) { return ModelGBufferFill(Coated(i), false); }

#if defined(DETIP_RAY_QUERIES) && defined(DETIP_STAGE_FRAGMENT)
float4 ModelCoatReflectPS(ModelInterpolators i) : SV_Target0 { return ModelColour(Coated(i), false, true); }

GBufferTargets ModelCoatGBufferReflectPS(ModelInterpolators i) { return ModelGBufferFill(Coated(i), true); }
#endif
