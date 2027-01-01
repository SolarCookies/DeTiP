// db_audiocuelist, native: lists of audio cues (their hashes), the native record dbAudioCueList_s (db_types.h) the misc
// loader fills from an audio cue list asset.

#include "game/db/db.h"

#include "core/native.h"
#include "game/db/db_support.h"
#include "game/ml/ml_rnd/ml_rnd.h"

namespace detip::native::db {

namespace {

// The end of an empty list, which a random pick of it gives (the console's list held its ending 0 there).
constexpr uint32_t kListEnd = 0;

}  // namespace

// dbAudioCueListGetNumEntries(list): the list's cues; 0 without a list.
int32_t dbAudioCueListGetNumEntries(const dbAudioCueList_s* list) {
  return list != nullptr ? static_cast<int32_t>(list->cues.size()) : 0;
}
DETIP_NATIVE(sub_822EEBC0, dbAudioCueListGetNumEntries);

// dbAudioCueListGetRandomCueFromList(list): a random entry of the list (the thread's linear congruential seed stepped,
// its mantissa bits made a float from 0 to 1).
// An empty list gives its end (a 0), no list null.
const uint32_t* dbAudioCueListGetRandomCueFromList(const dbAudioCueList_s* list) {
  const int32_t count = dbAudioCueListGetNumEntries(list);
  const float unit = ml::mlRndInstStepOneToTwo(ml::mlRndGetGlobalPtr()) - 1.0f;
  const int32_t index = fpu::ConvertToInt32TowardZero(unit * static_cast<float>(count));
  if (list == nullptr) {
    return nullptr;
  }
  return index < count ? &list->cues[static_cast<size_t>(index)] : &kListEnd;
}
DETIP_NATIVE(sub_822EEC20, dbAudioCueListGetRandomCueFromList);

// dbAudioCueListIsCueInList(list, cue): true when the list holds *cue.
bool dbAudioCueListIsCueInList(const dbAudioCueList_s* list, const uint32_t* cue) {
  const int32_t count = dbAudioCueListGetNumEntries(list);
  if (count <= 0) {
    return false;
  }
  const uint32_t wanted = *cue;
  for (const uint32_t entry : list->cues) {
    if (wanted == entry) {
      return true;
    }
  }
  return false;
}
DETIP_NATIVE(sub_822EECD8, dbAudioCueListIsCueInList);

// dbAudioCueListGetCue(list, index) (native only): the cue at index of the list, as a pointer to its hash; past the
// cues the list's end (a 0, which the console's list held there), null without a list. Stage 1 added the index to the
// list's address.
const uint32_t* dbAudioCueListGetCue(const dbAudioCueList_s* list, int32_t index) {
  if (list == nullptr) {
    return nullptr;
  }
  return index >= 0 && static_cast<size_t>(index) < list->cues.size() ? &list->cues[static_cast<size_t>(index)] : &kListEnd;
}

}  // namespace detip::native::db
