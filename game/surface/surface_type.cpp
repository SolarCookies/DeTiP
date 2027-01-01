// surface_type, native: the names of the surface types (SurfaceType_e).

#include "game/surface/surface_type.h"

#include <iterator>

#include "core/native.h"

namespace detip::native::surface {

namespace {

// Each type's name, by type: the 28 strings the original's jump table returns (the guest string at the right).
constexpr const char* kTypeNames[] = {
    "none",           // 0x82117418
    "wood",           // 0x82124AF4
    "carpet",         // 0x82124AFC
    "stone",          // 0x82124B04
    "sand",           // 0x82124B0C
    "mud",            // 0x82124B14
    "grass",          // 0x82124B18
    "gravel",         // 0x82124B20
    "twigs",          // 0x82124B28
    "metalstairs",    // 0x82124B30
    "metalfloor",     // 0x82124B3C
    "tiles",          // 0x82124B48
    "spiderweb",      // 0x82124B50
    "puddle",         // 0x82124B5C
    "winepuddle",     // 0x82124B64
    "straw",          // 0x82124B70
    "water",          // 0x8210B4B4
    "greengoo",       // 0x82124B78
    "bareearth",      // 0x82124B84
    "grasslong",      // 0x82124B90
    "snow",           // 0x82124B9C
    "boundary",       // 0x82124BA4
    "exterior",       // 0x82124BB0
    "shallow water",  // 0x82124BBC
    "deep water",     // 0x82124BCC
    "plants",         // 0x82124BD8
    "hardsoil",       // 0x82124BE0
    "max",            // 0x8210B848
};

}  // namespace

// SurfaceType_EnumToString(type): the type's name, null past the last.
const char* SurfaceType_EnumToString(uint32_t type) {
  if (type >= std::size(kTypeNames)) {
    return nullptr;
  }
  return kTypeNames[type];
}
DETIP_NATIVE(sub_8228D150, SurfaceType_EnumToString);

}  // namespace detip::native::surface
