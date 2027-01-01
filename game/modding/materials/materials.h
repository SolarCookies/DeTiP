#pragma once

// The mods' materials on the game's models (docs/native_fabric_variants.md 16). An avatar that wears one is drawn in it: its
// model has the material's textures and colours for the length of each draw and its own again after it, so nothing of a
// material is saved, and what the game itself changes on the model in the meantime is kept.
//
// Threads: changes on the game's thread, DressedModel on any thread that draws. Without a material worn it is one test.

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "render/models/coat_look.h"

namespace detip::native::avatar {
struct avatarInst_s;
}

namespace detip::native::db {
struct dbTexture_s;
}

namespace detip::native::scenegraph {
struct scenegraphInst_s;
}

namespace detip::native::modding::materials {

struct WornMaterial;

// Reads the mods' materials and makes the game's textures of their pictures (modding_features.h, makeAssets).
void ReadMaterials();

// The avatar wears a mod's material ("MyMod/RedBarrel") from here on, in the place of any it wore. False, with `why`, when no
// mod has it or it is of a kind that is not drawn; the avatar then keeps its own looks.
bool MaterialPutOn(const avatar::avatarInst_s* avatar, std::string_view material, std::string* why);
// It wears none any more; also for one that never did, and for one that goes.
void MaterialTakeOff(const avatar::avatarInst_s* avatar);

// A material a custom variant is drawn in: every pinata that is the variant shows it, without wearing one of its own.
// Opened once, on the game's thread; false, with `why`, as MaterialPutOn. What was opened is found from any thread, null for
// what was not.
bool OpenForLooks(std::string_view material, std::string* why);
std::shared_ptr<const WornMaterial> OpenedForLooks(std::string_view material);

// A model in its avatar's material from here to the end of the scope: made after the draw's own colour is on the model and
// before the model is drawn.
class DressedModel {
 public:
  DressedModel(const avatar::avatarInst_s* avatar, scenegraph::scenegraphInst_s* model);
  DressedModel(std::shared_ptr<const WornMaterial> worn, scenegraph::scenegraphInst_s* model);  // in this one, null for none
  ~DressedModel();
  DressedModel(const DressedModel&) = delete;
  DressedModel& operator=(const DressedModel&) = delete;

 private:
  scenegraph::scenegraphInst_s* model_ = nullptr;  // null when nothing is worn
  std::shared_ptr<const WornMaterial> worn_;
  std::vector<std::pair<int32_t, db::dbTexture_s*>> textures_;  // the model's own by slot
  uint32_t ambient_ = 0;
  int32_t ambient_on_ = 0;
  uint32_t solid_ = 0;
  uint8_t solid_on_ = 0;
  float grayscale_ = 0.0f;
  render::models::WornCoats coats_;  // the ones the thread's draws wore before
};

}  // namespace detip::native::modding::materials
