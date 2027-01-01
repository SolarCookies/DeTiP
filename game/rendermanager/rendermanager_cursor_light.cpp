// rendermanager_cursor_light.cpp, native: the garden cursors' pool lights as the capture marks them for the renderer's
// Cursor Light option (rendermanager_cursor_light.h). Native only: the guest has no such list.

#include "game/rendermanager/rendermanager_cursor_light.h"

#include <algorithm>
#include <mutex>
#include <utility>
#include <vector>

namespace detip::native::rendermanager {

namespace {

// A cursor's light: the scene's lights it is in and its reference there. Compared by address only, never read.
using CursorLight = std::pair<const scene::sceneLightWorkspace_s*, int32_t>;

std::mutex& CursorLightsMutex() {
  static std::mutex* const mutex = new std::mutex();
  return *mutex;
}

std::vector<CursorLight>& CursorLights() {
  static auto* const lights = new std::vector<CursorLight>();
  return *lights;
}

}  // namespace

void rendermanagerCursorLightNote(const scene::sceneLightWorkspace_s* lights, int32_t ref) {
  if (ref < 0) {
    return;
  }
  const std::lock_guard lock(CursorLightsMutex());
  std::vector<CursorLight>& noted = CursorLights();
  if (std::find(noted.begin(), noted.end(), CursorLight{lights, ref}) == noted.end()) {
    noted.emplace_back(lights, ref);
  }
}

void rendermanagerCursorLightForget(const scene::sceneLightWorkspace_s* lights, int32_t ref) {
  const std::lock_guard lock(CursorLightsMutex());
  std::vector<CursorLight>& noted = CursorLights();
  noted.erase(std::remove(noted.begin(), noted.end(), CursorLight{lights, ref}), noted.end());
}

bool rendermanagerCursorLightNoted(const scene::sceneLightWorkspace_s* lights, int32_t ref) {
  const std::lock_guard lock(CursorLightsMutex());
  const std::vector<CursorLight>& noted = CursorLights();
  return std::find(noted.begin(), noted.end(), CursorLight{lights, ref}) != noted.end();
}

}  // namespace detip::native::rendermanager
