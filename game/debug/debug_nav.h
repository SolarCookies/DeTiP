#pragma once

// debug nav, native only: the navigation debug view, a test option that draws the garden's path finding over the 3D view
// (docs/native_nav_debug.md). Off by default; the --nav-debug command line option (app/main.cpp) or the Navigation Debug
// View switch on the PC settings' Cheats page (settings::kNavDebug) turns it on.
//
// It shows, for the garden being played:
//
// * the A* graph's base cells: clear, solid (red), occupied (orange) or disabled (grey), and on each cell's edges the
//   steps its connection mask bars (magenta ticks), which is how fence panels cut the graph; the overlay cells that are
//   solid as red dots;
// * the garden's fence panels (yellow; a gate's opening cyan);
// * every path object's footprint, coloured by what it does to the graph (solid, occupancy or cost);
// * each actor's current A* path (its waypoints and the lines between them), the path search's destination node, and
//   the mind's destination with the name of its current goal.
//
// Two halves on the game thread: debugNavTick, from the garden's frame, takes a snapshot of what to draw in world space;
// debugNavDraw, from the heads up display's frame (render/render_hud.cpp), projects it through the main camera onto
// ImGui's background draw list, which is part of the game's frame and so shows in screenshots. Not part of the original
// game.

namespace detip::native::garden {

struct gardenMain_s;

}  // namespace detip::native::garden

namespace detip::native::debug {

// Whether the view is on (the setting, or the command line's value for this run).
bool debugNavEnabled();

// Called each frame of the garden being played (beside debugSpawnTick): the snapshot taken again while the view is on.
void debugNavTick(garden::gardenMain_s* gardenMain);

// Called once a frame between ImGui's NewFrame and Render: the last snapshot drawn, unless the view is off or no garden
// has been ticked lately (a garden left behind is not drawn).
void debugNavDraw();

}  // namespace detip::native::debug
