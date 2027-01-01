#include "game/modding/materials/materials.h"

#include <atomic>
#include <format>
#include <map>
#include <mutex>
#include <optional>
#include <shared_mutex>

#include "fabric/content/asset_registry.h"
#include "fabric/content/assets.h"
#include "fabric/report.h"
#include "game/asset/asset.h"
#include "game/db/db_types.h"
#include "game/modding/materials/material_asset.h"
#include "game/modding/modding_pictures.h"
#include "game/modding/variants/variant_look_maker.h"
#include "game/modding/variants/variant_read.h"
#include "game/render/render_device.h"
#include "game/scenegraph/scenegraph.h"
#include "game/scenegraph/scenegraph_types.h"
#include "platform/platform_log.h"

namespace detip::native::modding::materials {

// A material with its textures open.
struct WornMaterial {
  Material material;
  std::vector<std::pair<std::string, db::dbTexture_s*>> textures;  // by the slot's lower case name
  render::models::WornCoats coats;                                 // null for a material without any
  mutable std::once_flag slots_told;                               // which of them the first model drawn in it lacks
};

namespace {

using variants::Lowered;

struct Table {
  std::map<std::string, Material> materials;                          // of the loaded mods, by lower case path; the game's thread
  std::shared_mutex mutex;                                            // for what follows, which the draws read
  std::map<std::string, std::shared_ptr<const WornMaterial>> opened;  // each at its first wearer, by lower case path
  std::map<const avatar::avatarInst_s*, std::shared_ptr<const WornMaterial>> worn;
  std::atomic<bool> any = false;
};

Table& Materials() {
  static Table table;
  return table;
}

// An asset of the game's opened by its name, and left open: a material's few textures stay for the run. Null when there is
// no such asset.
void* Opened(const std::string& name) {
  uint8_t aid[sizeof(uint64_t)] = {};
  asset::statsCommonGetStatsAidFromTag(name.c_str(), aid);
  return asset::LoadAid(aid) != 0 && asset::assetDbExists(aid) != 0 ? asset::assetManOpen(name.c_str()) : nullptr;
}

// The slot of a texture inside a model, by its name or its number; -1 for none.
int32_t SlotIn(const scenegraph::dbScenegraph_s& graph, const std::string& slot) {
  if (const std::optional<int32_t> number = SlotNumberOf(slot)) {
    return *number < graph.textureMappingSize ? *number : -1;
  }
  for (int32_t i = 0; i < graph.textureMappingSize; ++i) {
    if (Lowered(graph.textureMapping[i].get()) == Lowered(slot)) {
      return i;
    }
  }
  return -1;
}

// One of the game's textures as a material names it; null with `why`.
db::dbTexture_s* GameTexture(const std::string& text, std::string& why) {
  const GameTextureName name = GameTextureNameOf(text);
  void* const opened = Opened(name.asset);
  if (opened == nullptr) {
    why = std::format("the game has no {}", name.asset);
    return nullptr;
  }
  if (name.slot.empty()) {
    return static_cast<db::dbTexture_s*>(opened);
  }
  const db::dbModelRuntime_s* const model = static_cast<const db::dbModel_s*>(opened)->runtime.get();
  const scenegraph::dbScenegraph_s* const graph = model != nullptr ? model->scenegraph.get() : nullptr;
  const int32_t slot = graph != nullptr ? SlotIn(*graph, name.slot) : -1;
  if (slot < 0) {
    why = std::format("{} has no texture slot {}", name.asset, name.slot);
    return nullptr;
  }
  return graph->textureList.textureHeaders[slot].get();
}

// A mod's picture as a texture of the game's, made as the mods loaded (ReadMaterials); null with `why`.
db::dbTexture_s* ModTexture(const std::string& texture, std::string& why) {
  const std::string name = GameTextureOf(texture, &why);
  return name.empty() ? nullptr : static_cast<db::dbTexture_s*>(Opened(name));
}

std::shared_ptr<const WornMaterial> OpenMaterial(const Material& material) {
  const auto opened = std::make_shared<WornMaterial>();
  opened->material = material;
  const auto open = [&](const auto& textures, db::dbTexture_s* (*texture_of)(const std::string&, std::string&)) {
    for (const auto& [slot, name] : textures) {
      std::string why;
      if (db::dbTexture_s* const texture = texture_of(name, why)) {
        opened->textures.emplace_back(Lowered(slot), texture);
      } else {
        platform::LogWarn("materials: {}: the slot {}: {}", material.path, slot, why);
      }
    }
  };
  open(material.textures, ModTexture);
  open(material.game_textures, GameTexture);
  if (render::Renderer* const renderer = render::renderDeviceRenderer(); renderer != nullptr && !material.coats.empty()) {
    opened->coats = std::make_shared<render::models::CoatLook>(material.coats, variants::ChromeCube(*renderer));
  }
  return opened;
}

std::shared_ptr<const WornMaterial> WornBy(const avatar::avatarInst_s* avatar) {
  Table& table = Materials();
  if (!table.any) {
    return nullptr;
  }
  std::shared_lock lock(table.mutex);
  const auto found = table.worn.find(avatar);
  return found != table.worn.end() ? found->second : nullptr;
}

int32_t SlotOf(const scenegraph::scenegraphInst_s& model, const std::string& lowered) {
  for (int32_t i = 0; i < model.textureTableSize; ++i) {
    if (Lowered(model.textureTable[i].name.get()) == lowered) {
      return i;
    }
  }
  return -1;
}

void TellSlots(const WornMaterial& worn, const scenegraph::scenegraphInst_s& model) {
  for (const auto& [slot, texture] : worn.textures) {
    if (SlotOf(model, slot) < 0) {
      std::string has;
      for (int32_t i = 0; i < model.textureTableSize; ++i) {
        has += std::format("{}{}", i == 0 ? "" : ", ", model.textureTable[i].name.get());
      }
      platform::LogWarn("materials: {}: its model has no texture slot {}, only {}", worn.material.path, slot, has);
    }
  }
}

// Two colours multiplied channel by channel: `drawn` is RGBA with red in the high byte, `by` 0xRRGGBB. The alpha stays.
uint32_t Multiplied(uint32_t drawn, uint32_t by) {
  uint32_t result = drawn & 0xFF;
  for (int shift = 24, from = 16; shift > 0; shift -= 8, from -= 8) {
    result |= ((drawn >> shift & 0xFF) * (by >> from & 0xFF) + 127) / 255 << shift;
  }
  return result;
}

constexpr uint32_t kOpaque = 0xFF;
constexpr uint32_t kWhite = 0xFFFFFFFF;

}  // namespace

void ReadMaterials() {
  Table& table = Materials();
  for (const fabric::content::Asset& asset : fabric::content::ReadableAssets(fabric::content::AssetKind::kMaterial)) {
    const std::optional<fabric::content::MaterialAsset> file = fabric::content::ReadAsset(asset, fabric::content::ReadMaterialAsset);
    if (!file) {
      continue;
    }
    std::vector<std::string> problems;
    std::optional<Material> material = ReadMaterial(asset.path, file->type, file->values, problems);
    if (material) {
      for (const auto& [slot, texture] : material->textures) {
        if (std::string why; GameTextureOf(texture, &why).empty()) {
          problems.push_back(std::format("the slot {}: {}", slot, why));
        }
      }
      table.materials.insert_or_assign(Lowered(asset.path), std::move(*material));
    }
    for (const std::string& problem : problems) {
      fabric::Warn(asset.mod, asset.path, "{}", problem);
    }
  }
}

bool OpenForLooks(std::string_view material, std::string* why) {
  Table& table = Materials();
  const std::string key = Lowered(material);
  if (table.opened.contains(key)) {
    return true;
  }
  const auto found = table.materials.find(key);
  if (found == table.materials.end()) {
    *why = std::format("no mod has a material {} the game can draw", material);
    return false;
  }
  std::shared_ptr<const WornMaterial> opened = OpenMaterial(found->second);
  std::unique_lock lock(table.mutex);
  table.opened.emplace(key, std::move(opened));
  return true;
}

std::shared_ptr<const WornMaterial> OpenedForLooks(std::string_view material) {
  Table& table = Materials();
  std::shared_lock lock(table.mutex);
  const auto found = table.opened.find(Lowered(material));
  return found != table.opened.end() ? found->second : nullptr;
}

bool MaterialPutOn(const avatar::avatarInst_s* avatar, std::string_view material, std::string* why) {
  if (!OpenForLooks(material, why)) {
    MaterialTakeOff(avatar);
    return false;
  }
  Table& table = Materials();
  std::shared_ptr<const WornMaterial> opened = OpenedForLooks(material);
  std::unique_lock lock(table.mutex);
  table.worn.insert_or_assign(avatar, std::move(opened));
  table.any = true;
  return true;
}

void MaterialTakeOff(const avatar::avatarInst_s* avatar) {
  Table& table = Materials();
  if (!table.any) {
    return;
  }
  std::unique_lock lock(table.mutex);
  table.worn.erase(avatar);
  table.any = !table.worn.empty();
}

DressedModel::DressedModel(const avatar::avatarInst_s* avatar, scenegraph::scenegraphInst_s* model) : DressedModel(WornBy(avatar), model) {}

DressedModel::DressedModel(std::shared_ptr<const WornMaterial> worn, scenegraph::scenegraphInst_s* model) : worn_(std::move(worn)) {
  if (worn_ == nullptr) {
    return;
  }
  model_ = model;
  std::call_once(worn_->slots_told, TellSlots, *worn_, *model);
  for (const auto& [slot, texture] : worn_->textures) {
    if (const int32_t index = SlotOf(*model, slot); index >= 0) {
      textures_.emplace_back(index, model->textureTable[index].currentTexture.get());
      model->textureTable[index].currentTexture = texture;
    }
  }
  ambient_ = model->ambientOverride;
  ambient_on_ = model->isAmbientOverrideEnabled;
  solid_ = model->solidColour;
  solid_on_ = model->solidColourEnabled;
  grayscale_ = model->grayscaleRemappingValue;
  const Material& material = worn_->material;
  if (material.tint) {
    model->ambientOverride = *material.tint << 8 | kOpaque;
    model->isAmbientOverrideEnabled = 1;
  }
  if (material.multiply) {
    model->solidColour = Multiplied(solid_on_ != 0 ? solid_ : kWhite, *material.multiply);
    model->solidColourEnabled = 1;
  }
  if (material.grayscale > 0.0f) {
    model->grayscaleRemappingValue = material.grayscale;
  }
  coats_ = scenegraph::scenegraphDrawSetCoats(worn_->coats);
}

DressedModel::~DressedModel() {
  if (model_ == nullptr) {
    return;
  }
  for (const auto& [index, texture] : textures_) {
    model_->textureTable[index].currentTexture = texture;
  }
  model_->ambientOverride = ambient_;
  model_->isAmbientOverrideEnabled = ambient_on_;
  model_->solidColour = solid_;
  model_->solidColourEnabled = solid_on_;
  model_->grayscaleRemappingValue = grayscale_;
  scenegraph::scenegraphDrawSetCoats(std::move(coats_));
}

}  // namespace detip::native::modding::materials
