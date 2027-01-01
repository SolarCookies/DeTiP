#pragma once

// The mods' windows in the game (docs/native_fabric_ui.md): fabric/ui's, over the game's frame. F10 opens and closes
// them, wherever the game is. Nothing of them is made until they are first opened, and while they are closed a frame costs
// one test of a key.
//
// While they are open the game reads a pad with nothing pressed, as with the PC settings, so what is typed and clicked is
// theirs alone; the game itself goes on. What they save counts from the next start. A recording being played keeps them shut,
// and they are not drawn while the game shows a loading screen.

namespace detip::native::modding::ui {

// Between ImGui's NewFrame and Render, every frame (render_hud.cpp). The thread that runs ImGui.
void Frame();
bool IsOpen();
// Lets go of the windows and their pictures: before the ImGui context and the overlay go.
void Shutdown();

}  // namespace detip::native::modding::ui
