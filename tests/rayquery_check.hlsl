// rayquery_check's compute shader (rayquery_check.cpp): one ray per thread from (3 * thread, 0, 0) along +z through the
// top level structure, writing whether it hit, the instance's id, the distance and the triangle. Compiled for cs_6_5
// DXIL and Vulkan 1.2 SPIR-V. The structure sits after the (no) read only storage buffers in space 0, as SDL GPU binds
// acceleration structures; the hits buffer is the first read write storage buffer, in space 1.

RaytracingAccelerationStructure Scene : register(t0, space0);
RWByteAddressBuffer Hits : register(u0, space1);

[numthreads(4, 1, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
    RayDesc ray;
    ray.Origin = float3(id.x * 3.0, 0.0, 0.0);
    ray.Direction = float3(0.0, 0.0, 1.0);
    ray.TMin = 0.0;
    ray.TMax = 100.0;

    RayQuery<RAY_FLAG_FORCE_OPAQUE | RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES> query;
    query.TraceRayInline(Scene, RAY_FLAG_NONE, 0xFF, ray);
    query.Proceed();

    const uint base = id.x * 16;
    if (query.CommittedStatus() == COMMITTED_TRIANGLE_HIT) {
        Hits.Store4(base, uint4(1, query.CommittedInstanceID(), asuint(query.CommittedRayT()), query.CommittedPrimitiveIndex()));
    } else {
        Hits.Store4(base, uint4(0, 0, 0, 0));
    }
}
