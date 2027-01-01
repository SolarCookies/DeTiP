#pragma once

// Fields several of the old names have, for the files of this folder.

#include <string>

#include "fabric/content/content.h"

namespace detip::native::modding::names {

inline fabric::content::PropertyDecl MeshShown() {
  return {.name = "mesh", .type = {.type = fabric::content::PropertyType::kAsset, .of = "Mesh"}, .help = "The mod's mesh shown"};
}

inline fabric::content::PropertyDecl CastsShadow() {
  return {.name = "shadow", .type = {.type = fabric::content::PropertyType::kBool}, .value = true, .help = "Whether it casts a shadow"};
}

inline fabric::content::PropertyDecl IsSolid() {
  return {.name = "solid", .type = {.type = fabric::content::PropertyType::kBool}, .value = true, .help = "Whether pinatas walk round its walls (the garden's paths): where its steep faces stand up to a pinata's height, they don't go, and nothing is put"};
}

}  // namespace detip::native::modding::names
