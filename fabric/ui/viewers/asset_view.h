#pragma once

// A mod's asset live beside its form (docs/native_fabric_ui.md, Live views): the thing, the pinata or the model it is or is
// put on, in the look it gives and with its components on it as they are edited.

#include <memory>

#include "fabric/ui/asset_editor.h"
#include "fabric/ui/viewers/viewer.h"

namespace detip::native::fabric::ui {

std::unique_ptr<LiveView> MakeAssetView(ViewContext context);

}  // namespace detip::native::fabric::ui
