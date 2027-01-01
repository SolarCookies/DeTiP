#pragma once

// The mods' windows opened by the command line, for tests whose window is hidden and which nobody sits at:
//
//   --mods-ui "<second>:<what>[=<which>],..."
//
//   mods                      the list of mods
//   content=<folder>          the content browser, at a mod's folder or in the game's ("Game files/texture")
//   search=<text>             what is looked for there
//   edit=<asset>              an asset's editor ("MyMod/Rock")
//   view=<name>               the viewer of one of the game's files ("aid_texture_...")
//   thing=<path>              the window of one of its things ("Animals/Whirlm")
//   scroll=<notches>          the wheel turned down over the editors
//   click=<x>;<y>             the mouse clicked at a place, in shares of the picture ("0.5;0.4")
//   drag=<x>;<y>;<x>;<y>      dragged from one place to another; rightdrag and middledrag with the other buttons
//   wheel=<x>;<y>;<notches>   the wheel turned up over a place
//   shot=<file>               a picture of the frame, windows and all, as a PNG file
//   close                     every editor and viewer closed
//
// for example --mods-ui "20:content=Game files/texture,24:thing=Animals/Whirlm" with --screenshots "<folder>:23,27". The
// seconds count from the program's start, as those of --screenshots do; once a step had to wait, all after it are as much
// later, which a shot step goes with and --screenshots does not. With it the windows are drawn into the game's own frame, which the screenshots show.

namespace detip::native::fabric::ui {
class ModsUi;
}

namespace detip::native::modding::ui {

// Whether the run was given the option, and whether something of it is due.
bool testAsked();
bool testOpens();
// Does what is due.
void testFrame(fabric::ui::ModsUi& windows);

}  // namespace detip::native::modding::ui
