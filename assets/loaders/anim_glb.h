#pragma once

// An animation glb as the anim library's native record (anim::animBase and everything it points at, in one block),
// shared by the loaders that give animations to the game: the anim loader (anim.cpp, an animation asset's
// anim/<name>.glb) and the cutscene loader (cutscene.cpp, each object's animation beside its cutscene's json). Both
// glbs are the installer's animation converter's form (install/animations.cpp: DETIP_animation version 2).

#include <filesystem>
#include <string>

#include "assets/loaders/loader.h"

namespace detip::native::assets {

// The glb read and built into one block: out.data is its anim::animBase, out.release frees the block. False with
// *problem naming the file and what it lacks.
bool LoadAnimationGlb(const std::filesystem::path& file, Loaded& out, std::string* problem);

}  // namespace detip::native::assets
