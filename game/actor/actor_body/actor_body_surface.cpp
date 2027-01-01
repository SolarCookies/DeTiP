// actor_body_surface, native: the save of the surface a body is on.

#include "game/actor/actor_body/actor_body_support.h"
#include "core/native.h"

namespace detip::native::actor {

// actorBodySurface_Serialise(stream, surface): a body's surface (16 bytes): type, affectedByMask, tag, override (its
// type and counter). Only the counter keeps its result as the stream's success.
int32_t actorBodySurface_Serialise(serialise::serialiseStream_s* stream, actorBodySurface_s* surface) {
  using namespace serialise;
  SetSize<actorBodySurface_s>(stream);
  RWByteLeaveSuccess(stream, &surface->type, "type");
  RWIntLeaveSuccess(stream, &surface->affectedByMask, "affectedByMask");
  RWIntLeaveSuccess(stream, &surface->tag, "tag");
  actorBodySurfaceOverride_s* override = &surface->override;
  SerialiseSubStructure(stream, override, static_cast<uint32_t>(sizeof(actorBodySurfaceOverride_s)), "override", [&] {
    SetSize<actorBodySurfaceOverride_s>(stream);
    RWByteLeaveSuccess(stream, &override->type, "type");
    RWShort(stream, &override->counter, "counter");
  });
  return 1;
}
DETIP_NATIVE(sub_821A5880, actorBodySurface_Serialise);

}  // namespace detip::native::actor
