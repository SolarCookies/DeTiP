// A plain model: solid, lit by the sun alone and in its own colours (models/model_constants.h DrawsPlain). The models'
// pixel shader (render_model.hlsl) without the parts such a draw never takes, which gives the same colour. It never drops
// a pixel, so a phone's GPU leaves out what a nearer one hides, which it cannot under a shader that may.

#define DETIP_MODEL_PLAIN
#include "render_model.hlsl"

float4 ModelPlainPS(ModelInterpolators i) : SV_Target0 { return ModelColour(i, false, false); }
