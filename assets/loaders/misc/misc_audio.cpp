// The misc loader's kinds of the sound settings and cue lists (misc_kinds.h): each fills the record its reader casts assetManOpen's pointer to,
// from the json's fields by name (docs/native_install.md 10.4, Misc as native records).

#include <string>
#include <utility>

#include "assets/loaders/misc/misc_kinds.h"
#include "game/audio/audio_types.h"
#include "game/db/db_types.h"

namespace detip::native::assets::misc {

namespace {

using records::BytesOf;
using records::Fields;

bool AudioSettings(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  audio::audioMainSettings_s settings{};
  fields.Read("threeD", settings.threeD);
  fields.Read("streams", settings.streams);
  fields.Read("releaseTime", settings.releaseTime);
  fields.Read("cueListAsset", settings.cueListAsset);
  fields.Read("muteTextureAsset", settings.muteTextureAsset);
  fields.Read("missingSoundCue", settings.missingSoundCue);
  fields.Read("rainCue", settings.weatherCues[0]);
  fields.Read("thunderCue", settings.weatherCues[1]);
  fields.Read("speechCueListAsset", settings.speechCueListAsset);
  fields.Read("voxSoundCone", settings.voxSoundCone);
  fields.Read("sfxTestCue", settings.testCues[0]);
  fields.Read("musicTestCue", settings.testCues[1]);
  fields.Read("speechTestCue", settings.testCues[2]);
  return fields.Give(std::move(settings), sizeof(settings), out, problem);
}

bool AudioCueList(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  db::dbAudioCueList_s list;
  fields.Read("cues", list.cues);
  for (size_t i = 0; i < list.cues.size(); ++i) {
    if (list.cues[i] == 0) {
      list.cues.resize(i);
      break;
    }
  }
  const uint32_t bytes = static_cast<uint32_t>(sizeof(list)) + BytesOf(list.cues);
  return fields.Give(std::move(list), bytes, out, problem);
}

constexpr MiscKind kKinds[] = {
    {"audio settings", AudioSettings},
    {"audio cue list", AudioCueList},
};

}  // namespace

std::span<const MiscKind> MiscKindsAudio() {
  return kKinds;
}

}  // namespace detip::native::assets::misc
