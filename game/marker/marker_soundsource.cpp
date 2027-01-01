// marker_soundsource, native: the sound source markers of a level, made into the scene's hashed sound sources.

#include "game/marker/marker.h"
#include "game/marker/marker_pending.h"
#include "core/native.h"

namespace detip::native::marker {

// markerSoundSourceExecute(marker, scene): the marker's cue added as a sound source at its position, unless the
// closest sound source marker to it is its child (its childId is this marker's unique id) or it has no cue. The
// original also tests the cue's address against 0, which a marker's field never is. Always 0.
int32_t markerSoundSourceExecute(const marker_SoundSource_Structure_s* marker, app::appScene_s* scene) {
  const mlVec* pos = &marker->common.pos;
  scene::sceneMarkerWorkspace_s* markers = app::appSceneGetMarkers(scene);
  const uint32_t closest = scene::sceneMarkerGetClosestOfType(markers, pos, kMarkerTypeSoundSource);
  if ((closest & 0xFFFF) != 0) {
    const marker_Common_Structure_s* found = markerListGet(scene::sceneMarkerWorkspaceGetList(markers), closest);
    if (found != nullptr && found->childId == marker->common.uniqueId) {
      return 0;
    }
  }
  const audio::audioCueHash_s* cue = &marker->cue;
  if (cue->hash != 0) {
    scene::sceneSfxInsertHashSource(app::appSceneGetSfx(scene), cue, pos);
  }
  return 0;
}
DETIP_NATIVE(sub_82241A88, markerSoundSourceExecute);

}  // namespace detip::native::marker
