#pragma once

// How a stage (stage.h) is seen, in the terms the game's draws take it: the camera's matrices, the renderer's view and the
// light; and the game's own workspaces lent to a stage while it draws.

#include <array>
#include <cstdint>
#include <memory>

#include "fabric/ui/stage.h"
#include "ml/ml_types.h"
#include "render/render_types.h"

namespace detip::native::modding::ui {

ml::mlVec ToGame(const fabric::ui::Vec3& place);
fabric::ui::Vec3 FromGame(const ml::mlVec& place);

// A place under a matrix, and what a matrix says: where it puts the origin, how long it makes an axis (0 to 2) and which
// way it turns them.
fabric::ui::Vec3 Moved(const ml::mlMtx44& by, const fabric::ui::Vec3& place);
fabric::ui::Vec3 PlaceOf(const ml::mlMtx44& matrix);
float LengthOf(const ml::mlMtx44& matrix, int axis);
std::array<fabric::ui::Vec3, 3> AxesOf(const ml::mlMtx44& matrix);

struct StageView {
  StageView(const fabric::ui::StageLook& look, uint32_t width_in, uint32_t height_in);
  // The same picture for what is at the origin of a place of its own, that far off and that large: everything is as deep in it.
  StageView From(const fabric::ui::Vec3& place, float scale) const;

  fabric::ui::StageLook look;
  fabric::ui::StageCamera camera;
  uint32_t width;   // the picture's, in the pixels it is drawn with
  uint32_t height;
  float aspect;
  ml::mlMtx44 view;
  ml::mlMtx44 projection;
  ml::mlMtx44 wide_projection;  // the fur's prepass sees a little more than the picture
  ml::mlVec light_direction;    // the way it shines
  ml::mlVec4 light_colour;
  ml::mlVec4 ambient;

  // The pass's, over the top left part of its texture.
  render::View Pass() const;
};

// The game's draws and particles read the camera, the lights, the thread's draw workspace and the random seed from the
// game's own workspaces. For as long as this lives those are a stage's; then every one of them is what it was, so the
// world draws and simulates as if there were no stage. The game thread. One may be made while another lives, whose stage
// is lent again after it.
class BorrowedGame {
 public:
  // Without a view only what making and ending things may touch is kept: the seed and the draw workspace.
  explicit BorrowedGame(const StageView* view = nullptr);
  ~BorrowedGame();
  BorrowedGame(const BorrowedGame&) = delete;
  BorrowedGame& operator=(const BorrowedGame&) = delete;

 private:
  struct Kept;
  std::unique_ptr<Kept> kept_;
};

}  // namespace detip::native::modding::ui
