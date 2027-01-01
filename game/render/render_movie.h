#pragma once

// render movie, native only: the screen the platform's movie players draw on (platform::movie::MovieScreen,
// platform_movie.h). On the console IXMediaXmvPlayer::RenderNextFrame drew the movie's next picture straight into the
// device's render target at the rectangle it was given; the boot movies, the intro video and XUI's video control all
// relied on that. Natively a player hands its picture here as it renders, and this draws it into the game's open frame:
//
// * Each player gets three stream textures (render/textures/stream_textures.h) at its picture's size, Y, Cb and Cr,
//   written again whenever a new picture comes, and let go when the player is released.
// * A player XUI's video element drives is drawn by the UI's render walk, in the element's place among the scene's own
//   elements (a scene's backdrop under it, its subtitles over it): the element marks its player (renderMovieDrawnByUi)
//   and draws the player's planes (renderMovieGetPlanes) with its own transform and colour.
// * Any other player (the boot movies, the story intro) is drawn here: one UiWork in the kUi pass, added at once to the
//   frame being built: the player's rectangle (in the frame's pixels) as the same share of the UI's canvas, black, and
//   the picture fitted inside it keeping its shape. The UI pass places the canvas on the display as it places every
//   scene, and a rectangle over the whole screen covers the screen (ui::UiDraw::covers_screen), so a full screen movie
//   keeps its shape, centred, with black bars at the sides of a wide window and above and below a narrow one.
// * Both draw with XUI's own video shader pair, BT.709 for pictures taller than 576 lines and BT.601 below, as XuiVideo
//   chose.
//
// Threads: drawn from whichever thread holds the device (the boot movie thread, then the game's).

#include <cstdint>

#include "render/render_types.h"

namespace detip::native::render {

// A player's planes as stream textures, at its pictures' size.
struct MoviePlanes {
  TextureId y, cb, cr;
  uint32_t width = 0, height = 0;
};

// XUI's video element draws this player's pictures itself from now on, until the player is released.
void renderMovieDrawnByUi(const void* player);

// The player's planes holding its latest picture; false before it has shown one.
bool renderMovieGetPlanes(const void* player, MoviePlanes* planes);

// The screen installed for the platform's players, once the renderer runs; and taken away before it stops.
void renderMovieScreenInstall();
void renderMovieScreenRemove();

}  // namespace detip::native::render
