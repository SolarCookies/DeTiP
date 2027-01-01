// Textures read by slot number (docs/native_rhi.md, Binding model): for passes whose shaders read more kinds of texture than
// a stage has slots (the models' twenty roles, the ground's thirty bindings). Each role or binding has a slot it always takes,
// a constant in the shader, so the switch in these functions is gone from the compiled code.
//
// Define DETIP_SLOT_COUNT (2, 8, 13 or 15) before including; the slots are g_Slot0 onwards, all Texture2D. A file that also
// reads a cube declares it itself after them. A stage binds only as many slots as its shader reads, so a stage that
// reads few textures takes a smaller count (the ground's vertex shaders read the field in slot 0 only).

#ifndef RENDER_SLOT_SELECT_HLSLI
#define RENDER_SLOT_SELECT_HLSLI

#include "render_slots.hlsli"

#ifndef DETIP_SLOT_COUNT
#error "DETIP_SLOT_COUNT must be defined before render_slot_select.hlsli"
#endif

DETIP_TEXTURE(Texture2D<float4>, g_Slot0, 0);
DETIP_TEXTURE(Texture2D<float4>, g_Slot1, 1);
#if DETIP_SLOT_COUNT > 2
DETIP_TEXTURE(Texture2D<float4>, g_Slot2, 2);
DETIP_TEXTURE(Texture2D<float4>, g_Slot3, 3);
DETIP_TEXTURE(Texture2D<float4>, g_Slot4, 4);
DETIP_TEXTURE(Texture2D<float4>, g_Slot5, 5);
DETIP_TEXTURE(Texture2D<float4>, g_Slot6, 6);
DETIP_TEXTURE(Texture2D<float4>, g_Slot7, 7);
#endif
#if DETIP_SLOT_COUNT > 8
DETIP_TEXTURE(Texture2D<float4>, g_Slot8, 8);
DETIP_TEXTURE(Texture2D<float4>, g_Slot9, 9);
DETIP_TEXTURE(Texture2D<float4>, g_Slot10, 10);
DETIP_TEXTURE(Texture2D<float4>, g_Slot11, 11);
DETIP_TEXTURE(Texture2D<float4>, g_Slot12, 12);
#endif
#if DETIP_SLOT_COUNT > 13
DETIP_TEXTURE(Texture2D<float4>, g_Slot13, 13);
DETIP_TEXTURE(Texture2D<float4>, g_Slot14, 14);
#endif

// The body of each function: `op` applied to slot n's texture and sampler, for the slot the draw named.
#define DETIP_SLOT_CASE(n, op) case n: return op(g_Slot##n, g_Slot##n##Sampler);
#if DETIP_SLOT_COUNT > 13
#define DETIP_SLOT_SWITCH(slot, op) \
  switch (slot) { \
    DETIP_SLOT_CASE(0, op) DETIP_SLOT_CASE(1, op) DETIP_SLOT_CASE(2, op) DETIP_SLOT_CASE(3, op) DETIP_SLOT_CASE(4, op) DETIP_SLOT_CASE(5, op) DETIP_SLOT_CASE(6, op) DETIP_SLOT_CASE(7, op) \
    DETIP_SLOT_CASE(8, op) DETIP_SLOT_CASE(9, op) DETIP_SLOT_CASE(10, op) DETIP_SLOT_CASE(11, op) DETIP_SLOT_CASE(12, op) DETIP_SLOT_CASE(13, op) \
    default: return op(g_Slot14, g_Slot14Sampler); \
  }
#elif DETIP_SLOT_COUNT > 8
#define DETIP_SLOT_SWITCH(slot, op) \
  switch (slot) { \
    DETIP_SLOT_CASE(0, op) DETIP_SLOT_CASE(1, op) DETIP_SLOT_CASE(2, op) DETIP_SLOT_CASE(3, op) DETIP_SLOT_CASE(4, op) DETIP_SLOT_CASE(5, op) DETIP_SLOT_CASE(6, op) DETIP_SLOT_CASE(7, op) \
    DETIP_SLOT_CASE(8, op) DETIP_SLOT_CASE(9, op) DETIP_SLOT_CASE(10, op) DETIP_SLOT_CASE(11, op) \
    default: return op(g_Slot12, g_Slot12Sampler); \
  }
#elif DETIP_SLOT_COUNT > 2
#define DETIP_SLOT_SWITCH(slot, op) \
  switch (slot) { \
    DETIP_SLOT_CASE(0, op) DETIP_SLOT_CASE(1, op) DETIP_SLOT_CASE(2, op) DETIP_SLOT_CASE(3, op) DETIP_SLOT_CASE(4, op) DETIP_SLOT_CASE(5, op) DETIP_SLOT_CASE(6, op) \
    default: return op(g_Slot7, g_Slot7Sampler); \
  }
#else
#define DETIP_SLOT_SWITCH(slot, op) \
  switch (slot) { \
    DETIP_SLOT_CASE(0, op) \
    default: return op(g_Slot1, g_Slot1Sampler); \
  }
#endif

#define DETIP_OP_SAMPLE(t, s) t.Sample(s, uv)
float4 SampleSlot(uint slot, float2 uv) { DETIP_SLOT_SWITCH(slot, DETIP_OP_SAMPLE) }

#define DETIP_OP_SAMPLE_OFFSET(t, s) t.Sample(s, uv, offset)
float4 SampleSlotOffset(uint slot, float2 uv, int2 offset) { DETIP_SLOT_SWITCH(slot, DETIP_OP_SAMPLE_OFFSET) }

#define DETIP_OP_SAMPLE_BIAS(t, s) t.SampleBias(s, uv, bias)
float4 SampleSlotBias(uint slot, float2 uv, float bias) { DETIP_SLOT_SWITCH(slot, DETIP_OP_SAMPLE_BIAS) }

#define DETIP_OP_SAMPLE_GRAD(t, s) t.SampleGrad(s, uv, dx, dy)
float4 SampleSlotGrad(uint slot, float2 uv, float2 dx, float2 dy) { DETIP_SLOT_SWITCH(slot, DETIP_OP_SAMPLE_GRAD) }

#define DETIP_OP_SAMPLE_LEVEL(t, s) t.SampleLevel(s, uv, level)
float4 SampleSlotLevel(uint slot, float2 uv, float level) { DETIP_SLOT_SWITCH(slot, DETIP_OP_SAMPLE_LEVEL) }

#define DETIP_OP_SAMPLE_LEVEL_OFFSET(t, s) t.SampleLevel(s, uv, 0.0, offset)
float4 SampleSlotLevelOffset(uint slot, float2 uv, int2 offset) { DETIP_SLOT_SWITCH(slot, DETIP_OP_SAMPLE_LEVEL_OFFSET) }

#define DETIP_OP_LOAD(t, s) t.Load(int3(texel, level))
float4 LoadSlot(uint slot, int2 texel, int level) { DETIP_SLOT_SWITCH(slot, DETIP_OP_LOAD) }

#define DETIP_OP_SIZE(t, s) SizeOf(t)
float2 SizeOf(Texture2D<float4> t) {
  float width, height;
  t.GetDimensions(width, height);
  return float2(width, height);
}
float2 SlotSize(uint slot) { DETIP_SLOT_SWITCH(slot, DETIP_OP_SIZE) }

#endif
