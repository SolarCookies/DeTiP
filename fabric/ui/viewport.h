#pragma once

// A 3D viewport: a stage (stage.h) shown in a window, with a camera and a light the user turns (docs/native_fabric_ui.md,
// Viewports). Any viewer or editor may have one:
//
//   Viewport viewport_;                                          // a member
//   if (!viewport_.stage()) viewport_.Open(context.program);     // the first time it's drawn
//   viewport_.stage()->ShowModel("aid_model_...");
//   viewport_.DrawTools();                                       // its buttons, where they suit
//   viewport_.Draw(ImVec2(0.0f, 0.0f));                          // the picture, as large as there is room
//
// The left button turns the camera around what it looks at, the middle one or Shift with the left moves it, the wheel goes
// nearer, the right button turns the light and F looks at the whole thing again.

#include <memory>
#include <string>

#include <imgui.h>

#include "fabric/ui/program.h"
#include "fabric/ui/stage.h"

namespace detip::native::fabric::ui {

class Overlay;  // viewport.cpp

class Viewport {
 public:
  // Makes the stage; false when the program has none to give.
  bool Open(const Program& program);
  Stage* stage() const { return stage_.get(); }

  StageLook& look() { return look_; }

  void DrawTools();
  // A side of 0 is as large as there is room.
  void Draw(ImVec2 size);

  // What is drawn over the picture.
  struct Marks {
    bool bones = false;
    bool locators = false;
    bool volumes = false;
    bool names = false;
    bool lights = true;  // those among its pieces
  };
  Marks& marks() { return marks_; }
  // What is marked besides, picked in a list beside the picture.
  struct Picked {
    std::string bone;
    int locator = -1;
    int piece = -1;
  };
  Picked& picked() { return picked_; }

 private:
  void LookAtAll();
  void Handle(ImVec2 size);
  void DrawMarks(ImDrawList& draw, ImVec2 at, ImVec2 size) const;
  void DrawPieces(const Overlay& over, const StageCamera& camera) const;

  std::unique_ptr<Stage> stage_;
  StageLook look_;
  Marks marks_;
  Picked picked_;
  float aspect_ = 1.0f;  // the width of the picture for its height
  Stage::State seen_ = Stage::State::kEmpty;  // the stage's, the last time it was drawn
};

}  // namespace detip::native::fabric::ui
