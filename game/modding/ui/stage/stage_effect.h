#pragma once

// A particle effect of the game's on a stage, played over and over: its emitters live in a scene of their own that the game
// never hears of, with no ground, no wind and no sound. It plays at that scene's origin, and one that hangs on something is
// seen from as far off as that is (StageView::From). The game thread.

#include <cstdint>
#include <memory>
#include <string>

#include "fabric/ui/stage.h"
#include "game/modding/ui/stage/stage_view.h"

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::modding::ui {

class EffectOnStage {
 public:
  static std::unique_ptr<EffectOnStage> Open(const std::string& name, std::string* why);
  ~EffectOnStage();
  EffectOnStage(const EffectOnStage&) = delete;
  EffectOnStage& operator=(const EffectOnStage&) = delete;

  void Restart();
  // Which way it plays, as the game turns one. Started again when that is another.
  void Turn(const ml::mlRot_s& turned);
  // Whether some of it is still there: once it is over it is started again.
  void Tick(float seconds);
  uint32_t particles() const { return particles_; }
  // The room its particles take in its first moments, no parts.
  const fabric::ui::StageModel& about() const { return about_; }
  // The emitters drawn before the glass of a scene and those after, within a picture's pass and borrowed workspaces.
  void Draw(const StageView& view, bool after);

 private:
  EffectOnStage();
  void Clear();
  bool Start();
  bool Step(float seconds);
  void Measure();

  uint8_t aid_[8] = {};
  ml::mlRot_s turned_{};
  app::appScene_s* scene_;
  fabric::ui::StageModel about_;
  uint32_t particles_ = 0;
  float over_ = 0.0f;  // seconds since there was anything to see
};

}  // namespace detip::native::modding::ui
