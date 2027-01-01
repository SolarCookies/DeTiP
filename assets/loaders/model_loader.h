#pragma once

// The model loader's entry points (model.cpp), shared by the model, accessory model and model extras types
// (accessorymodel.cpp, modelextras.cpp) and by the model check (tests/model_check.cpp), which hands it a glb it
// converted itself.

#include <cstdint>
#include <span>
#include <string>

#include "assets/loaders/loader.h"

namespace detip::native::assets {

// A model asset from its installed glb (request.file).
bool LoadModel(const LoadRequest& request, Loaded& out, std::string* problem);

// A model asset from a glb's bytes; request.file names the file the bytes are of (for the content root, where the
// model's own textures are found) and request.row the asset.
bool LoadModelGlb(std::span<const uint8_t> glb, const LoadRequest& request, Loaded& out, std::string* problem);

// The extension version this loader reads (the converter's DETIP_scenegraph "version"); an older glb is refused, naming
// the reinstall it needs.
inline constexpr uint32_t kModelExtensionVersion = 3;

}  // namespace detip::native::assets
