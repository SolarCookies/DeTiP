// DeTiP native: a self test of the model roles' texture slots (render/models/model_work.h kModelRoleSlots): the shaders name
// a role's slot themselves, so no material of the table may have two roles with one slot.
//
// It takes the material table's file, prints every failed check and exits 1 when any failed.

#include <array>
#include <cstdint>
#include <cstdio>

#include "render/models/model_constants.h"
#include "render/models/model_materials.h"
#include "render/models/model_work.h"

namespace {

using namespace detip::native::render::models;

constexpr uint32_t kSlots = 16;

// Prints each slot the material's roles share. How many there are.
int SharedSlots(uint64_t hash, const PixelMaterial& material) {
  int shared = 0;
  std::array<int, kSlots> role_in;
  role_in.fill(-1);
  const uint32_t roles = RolesOf(material);
  for (uint32_t role = 0; role < kModelRoles; ++role) {
    if ((roles >> role & 1) == 0) {
      continue;
    }
    int& other = role_in[kModelRoleSlots[role]];
    if (other >= 0) {
      std::printf("FAILED: material %016llx has roles %d and %u in slot %u\n", static_cast<unsigned long long>(hash), other, role, kModelRoleSlots[role]);
      ++shared;
    }
    other = int(role);
  }
  return shared;
}

}  // namespace

int main(int argc, char** argv) {
  MaterialTable table;
  if (argc < 2 || !table.Open(argv[1]) || table.pixel_count() == 0) {
    std::printf("FAILED: no material table\n");
    return 1;
  }
  int failures = 0;
  for (const auto& [hash, material] : table.pixels()) {
    failures += SharedSlots(hash, material);
  }
  std::printf("%zu materials, %d shared slots\n", table.pixel_count(), failures);
  return failures == 0 ? 0 : 1;
}
