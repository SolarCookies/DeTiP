#pragma once

// What stands beside a viewport that shows a model: its animations and what plays, its colours, parts, switches, textures and shapes.
// Shared by the viewers and editors that have a model to show. Each draws nothing for a model that has none of them.

#include <string>
#include <vector>

#include "fabric/ui/stage.h"
#include "fabric/ui/viewers/viewer.h"

namespace detip::native::fabric::ui {

// A header over `count` things to open and close, `open` at first. False for one that is closed and for none.
bool PanelSection(const char* name, size_t count, bool open = true);

// The bar under a picture that plays and stops an animation and goes to any place in it.
void DrawClipBar(Stage& stage);

// A list of animations with a search over it, one of them playing.
class ClipList {
 public:
  void Set(std::vector<std::string> clips);
  size_t size() const { return clips_.size(); }
  // As high as `height`. A click plays one, and the one that plays, clicked again, stops.
  void Draw(Stage& stage, float height);

 private:
  std::vector<std::string> clips_;
  size_t common_ = 0;  // how much of their names is the same, and left out of the list
  std::string find_;
};

void DrawColours(Stage& stage);
void DrawParts(Stage& stage);
void DrawSwitches(Stage& stage);
void DrawTextures(ViewContext& context, Stage& stage);
void DrawShapes(Stage& stage);

}  // namespace detip::native::fabric::ui
