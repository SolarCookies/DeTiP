// bif_factory, native: the factory that makes and destroys the plant parts, read from the load stream while a garden
// loads.
//
#include <cstdint>

#include "game/bif/bif.h"
#include "game/bif/bif_support.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/serialise/serialise.h"
#include "core/native.h"
#include "game/bif/bif_serialise.h"

namespace detip::native::bif {

namespace {

constexpr char kNameBifPart[] = "bifPart";  // 0x8211A4B0

// The do properties bit a new part loses (objInst_s._netsync.doProperties, +80).
constexpr uint32_t kDoPropertyFirst = 1u;

}  // namespace

// bifFactoryCreatePart(factory, params): a new part: read from the factory's stream while one is open, else made from
// params and given the next uid.
bifPartInst_s* bifFactoryCreatePart(bifFactory_s* factory, bifPartParams_s* params) {
  if (factory->stream) {
    obj::objInst_s* part = nullptr;
    serialise::serialiseStreamRW_ObjectX(factory->stream, &part, kNameBifPart, &params->params);
    ++factory->partsInExistanceCount;
    return AsBifPart(part);
  }
  bifPartInst_s* part = AsBifPart(obj::objFactoryNewInstX(&params->params));
  const uint32_t uid = factory->nextUid;
  factory->nextUid = uid + 1;
  ++factory->partsInExistanceCount;
  part->uid = uid;
  part->inst._netsync.doProperties &= ~kDoPropertyFirst;
  return part;
}
DETIP_NATIVE(sub_822B2328, bifFactoryCreatePart);

// bifFactoryDestroyPart(factory, part): the part destructed by its class and freed, one less in existence.
void bifFactoryDestroyPart(bifFactory_s* factory, bifPartInst_s* part) {
  obj::objFactory_meCallDestructor(&part->inst, part->inst.defId, nullptr);
  gl::glMemFree(part);
  --factory->partsInExistanceCount;
  obj::objFactoryInstanceCount() = obj::objFactoryInstanceCount() - 1;
}
DETIP_NATIVE(sub_822B23D0, bifFactoryDestroyPart);

// bifFactory_Serialise(stream, factory): the factory (12 bytes): nextUid, partsInExistanceCount. Always 1.
int32_t bifFactory_Serialise(serialise::serialiseStream_s* stream, bifFactory_s* factory) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(bifFactory_s)));
  RWInt(stream, &factory->nextUid, "nextUid");
  RWInt(stream, &factory->partsInExistanceCount, "partsInExistanceCount");
  return 1;
}
DETIP_NATIVE(sub_822B2440, bifFactory_Serialise);

}  // namespace detip::native::bif
