#pragma once

// A mod's assets as a stage has them (docs/native_fabric_ui.md, Live views): the components of a class or of a patch as
// the pieces hung on it, each with its type's own values where the file gives none, as the game makes them.

#include <string>
#include <string_view>
#include <vector>

#include "fabric/ui/document.h"
#include "fabric/ui/program.h"
#include "fabric/ui/stage.h"
#include "fabric/ui/workspace.h"

namespace detip::native::fabric::ui {

// The component a piece was made of.
struct HungComponent {
  std::string name;
  std::string type;
  std::string from;  // the asset that has it, by its path
  int depth = 0;     // how many components it is on

  friend bool operator==(const HungComponent&, const HungComponent&) = default;
};

struct Hung {
  std::vector<StagePiece> pieces;
  std::vector<HungComponent> of;  // each piece's

  friend bool operator==(const Hung&, const Hung&) = default;
};

// Adds the components of `json`, the file of the asset `from` as it is now, and of every mod's class above it, those first.
void HangComponents(const Workspace& workspace, const Library& library, std::string_view from, const Json& json, Hung& to);

// Why nothing in the game comes of a patch's target ("tag"), a sentence; empty once the game puts patches on those things.
std::string WhyNotPutOn(std::string_view target);

// What an asset is seen as (Library::BodyOfAsset), its file as it is now.
AssetBody BodyOf(const Workspace& workspace, const Library& library, const AssetEntry& asset, const Json& json);

}  // namespace detip::native::fabric::ui
