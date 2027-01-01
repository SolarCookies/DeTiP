#pragma once

// A thing or a model as it is in the game, live: its picture with what plays on it, and beside it the ways it looks, what it
// can wear, its animations, what hangs on it, its bones and locators and what its model is made of. What is tried in it is
// for looking alone and changes nothing.

#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "fabric/ui/pieces.h"
#include "fabric/ui/program.h"
#include "fabric/ui/viewers/stage_panels.h"
#include "fabric/ui/viewers/viewer.h"
#include "fabric/ui/viewport.h"

namespace detip::native::fabric::ui {

class BodyView {
 public:
  // False when the program draws no models.
  bool Open(const Program& program) { return viewport_.Open(program); }
  bool open() const { return viewport_.stage() != nullptr; }

  // Shows a body in place of the last, with one of its animations playing, or as it was made for an empty name. A body without
  // a model is only what hangs on it.
  void Show(ThingBody body, std::string_view clip);
  const ThingBody& body() const { return body_; }
  // One of its looks, by the asset it is of (ThingLook::asset); its usual one for one it doesn't have.
  void PutOnLook(std::string_view asset);
  const ThingLook* look() const { return look_ < body_.looks.size() ? &body_.looks[look_] : nullptr; }
  void Hang(Hung hung);

  // The picture with its buttons and the bar of what plays, in all the room there is.
  void DrawView();
  // The rest, one under the other.
  void DrawAbout(ViewContext& context);

 private:
  void ShowModel(std::string_view model, std::string_view clip);
  void DrawLooks(ViewContext& context);
  void DrawWearables(ViewContext& context);
  void DrawWorn();
  void DrawHung(ViewContext& context);
  void DrawBones();
  void DrawLocators();

  Viewport viewport_;
  ThingBody body_;
  std::string model_;  // of body_.models, the one shown
  size_t look_ = 0;
  Hung hung_;
  ClipList clips_;
  std::string find_wearable_;
  std::string find_bone_;
};

// The animation of these that something plays while it does nothing, to see it alive with; empty for none.
std::string ClipAtRest(const std::vector<std::string>& clips);

// Two parts of a window beside each other, with a line between them to drag. Each draws in all the room it has.
void DrawBeside(const std::function<void()>& picture, const std::function<void()>& about);

}  // namespace detip::native::fabric::ui
