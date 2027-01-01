#pragma once

// The garden cursor's pool light, picked out for the renderer's Cursor Light option (render/render_quality.h
// CursorLight, docs/native_deferred.md 11.18). The cursor gives itself a pool light (type 3) with no colour and a radius
// that grows to 40 as it lights (entity_avatar_pinata_cursor.cpp); the fight's lights round its two pinatas are pools
// with no colour too, so neither its colour nor its radius tells it apart. The cursor notes its light here as it makes
// it and forgets it as it removes it, and the capture marks it in the frame's copy of the lights (rendermanager_capture
// .cpp, CapturePointLights): its colour's w, which nothing reads (the game leaves it 0), set to kCursorLightMark. The
// renderer reads the mark from the copy only; nothing goes back to the game.

#include <cstdint>

#include "ml/ml_types.h"

namespace detip::native::scene {
struct sceneLightWorkspace_s;
}  // namespace detip::native::scene

namespace detip::native::rendermanager {

// The pool type, and the mark a captured cursor light's colour w takes. The cursor's light has no colour, so a model's
// light that happened to carry the mark in its own w is still told apart.
inline constexpr int32_t kCursorLightType = 3;
inline constexpr float kCursorLightMark = -1.0f;

// The cursor's light `ref` in the scene's lights `lights`: noted as it is made, forgotten as it is removed.
void rendermanagerCursorLightNote(const scene::sceneLightWorkspace_s* lights, int32_t ref);
void rendermanagerCursorLightForget(const scene::sceneLightWorkspace_s* lights, int32_t ref);
// Whether light `ref` of the scene's lights `lights` is a cursor's (the capture's question).
bool rendermanagerCursorLightNoted(const scene::sceneLightWorkspace_s* lights, int32_t ref);

// Whether a captured point light of this type and colour (rendermanagerPointLights_s's) is a garden cursor's pool.
inline bool rendermanagerIsCursorLight(int32_t type, const ml::mlVec4& colour) {
  return type == kCursorLightType && colour.w == kCursorLightMark && colour.x == 0.0f && colour.y == 0.0f && colour.z == 0.0f;
}

}  // namespace detip::native::rendermanager
