#pragma once

// What hangs on a stage's model (StagePiece): the models, effects, bones and lights of a mod's components, each placed as
// the game places it (game/modding/avatars), and moved with what it hangs on. The game thread.

#include <memory>
#include <string>
#include <vector>

#include "fabric/ui/stage.h"
#include "game/modding/ui/stage/stage_effect.h"
#include "game/modding/ui/stage/stage_files.h"
#include "game/modding/ui/stage/stage_model.h"
#include "game/modding/ui/stage/stage_view.h"
#include "ml/ml_types.h"

namespace detip::native::modding::ui {

class PiecesOnStage {
 public:
  // In place of all there were. A piece that shows what the one in its place in the list did goes on showing it. Within
  // borrowed workspaces, as all that follows.
  void Set(std::vector<fabric::ui::StagePiece> pieces);
  const std::vector<fabric::ui::StagePiece>& asked() const { return asked_; }
  bool empty() const { return asked_.empty(); }

  // Opens those whose files were read since. True when there was one.
  bool Open();
  // Whether all are open, or can't be.
  bool ready() const;
  // Whether something of them moves by itself.
  bool Moves() const;

  // Puts each where it is now, `on` posed before it and null when there is none, and moves them on.
  void Pose(const ModelOnStage* on, float seconds);
  void DrawOpaque(const StageView& view);
  void DrawTransparent();
  // Those drawn before the glass of a scene and those after.
  void DrawEffects(const StageView& view, bool after);

  std::vector<fabric::ui::StagePlace> Places() const;
  // The box around them where they are; false when nothing has a size.
  bool Box(fabric::ui::Vec3* low, fabric::ui::Vec3* high) const;

 private:
  struct Shown {
    FilesAhead files;
    bool open = false;  // or can't be opened
    std::unique_ptr<ModelOnStage> model;
    std::unique_ptr<EffectOnStage> effect;
    ml::mlMtx44 place;
    bool turned = false;  // the effect the way its place is
    std::string why;
  };

  void Open(const fabric::ui::StagePiece& piece, Shown& shown);
  bool OnBone(size_t piece) const;
  ml::mlMtx44 PlaceOn(const fabric::ui::StagePiece& piece, const ModelOnStage* model) const;

  std::vector<fabric::ui::StagePiece> asked_;
  std::vector<Shown> shown_;  // of each
};

}  // namespace detip::native::modding::ui
