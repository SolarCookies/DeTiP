// support_pinata_xui_live, native: the Xbox Live front end's search list items (a found session's host, title and
// counts), and the wishing well's speech (its reactions and random phrases), which the source map places here.

#include <algorithm>
#include <bit>
#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_prop/entity_avatar_pinata_prop_types.h"
#include "game/game_live/game_live_search_result.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/live/live.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/scene/scene_sfx.h"
#include "game/scene/scene_types.h"
#include "game/support/support_pinata_service_pending.h"
#include "game/support/support_pinata_shop.h"
#include "game/support/support_pinata_sweet_types.h"
#include "ml/ml_fpu.h"

namespace detip::native::support {

namespace {

constexpr uint32_t kTextBufferSize = 2048;   // the ui's shared text buffer's characters
constexpr char16_t kNumberFormat[] = u"%u";  // 0x82134290
constexpr uint32_t kTextFlags = 8;

// The well's reactions to a bonus item (its params' output reaction cues): the default one, the one of tag class 28 and
// tag 1370, and the one of tag 1371 and tags 350 to 354.
constexpr uint32_t kReactionDefault = 0;
constexpr uint32_t kReactionKind28 = 1;
constexpr uint32_t kReactionSpecial = 2;
constexpr int32_t kTagClassKind28 = 28;
constexpr int32_t kTagKind28 = 1370;
constexpr int32_t kTagSpecial = 1371;
constexpr int32_t kTagSpecialFirst = 350;
constexpr int32_t kTagSpecialLast = 354;

constexpr uint32_t kSfxDefault = 1;
constexpr float kRandomPhrasePick = -6.0f;  // 0x821616B4
constexpr uint32_t kFloatExponent = 0x7F800000;

// A text item of the list, null when it could not be made, filled from source.
ui::uiXuiHtmlText_s* NewTextItem(const char16_t* source) {
  ui::uiXuiHtmlText_s* const text = ui::uiXuiHtmlTextCreate();
  ui::uiTextExpandIconTokens(text, source, 0, 0, kTextFlags, 0);
  return text;
}

}  // namespace

// supportPinataAvatarRandomSoundDelay(params): the wishing well's next random phrase delay, a whole number of seconds at
// random between its params' range.
float supportPinataAvatarRandomSoundDelay(const supportPinataWishingWellParams_s* params) {
  const uint32_t seed = ml::NextRandomSeed();
  const int32_t high = ml::fpu::ConvertToInt32TowardZero(static_cast<double>(params->speechDelayMax));
  const int32_t low = ml::fpu::ConvertToInt32TowardZero(static_cast<double>(params->speechDelayMin));
  const float delay = static_cast<float>(high - low) * ml::RandomUnit(seed) + static_cast<float>(low);
  return static_cast<float>(static_cast<int32_t>(delay));
}
DETIP_NATIVE(sub_825A6B38, supportPinataAvatarRandomSoundDelay);

// supportPinataAvatarAmbientSoundTick(well): the wishing well's speech. A bonus item waiting for its reaction (its sample
// tag) plays the reaction of its kind once the well's second sound channel is free; otherwise, while the first channel
// is free, the random phrase delay counts down by the step and, at 0, one of the six random phrases plays and a new
// delay is drawn. A delay that is not a number (the well is made with a quiet NaN) draws one at once.
void supportPinataAvatarAmbientSoundTick(avatar::avatarInst_s* well) {
  entity::entityAvatarPinataPropWishingWell_s& speech = entity::PropOf(well)->wishingWell;
  scene::sceneSfxUnit_s* const phraseUnit = &well->_sfx.channelData[1].sfxUnit;
  scene::sceneSfxUnit_s* const reactionUnit = &well->_sfx.channelData[2].sfxUnit;
  if (speech.sampleBonusItemTag > 0) {
    if (scene::sceneSfxUnitIsActiveOrPending(&well->scene->sfx, reactionUnit) != 0) {
      return;
    }
    const int32_t tag = speech.sampleBonusItemTag;
    const int32_t kind = supportPinataTagClassify(tag);
    uint32_t reaction = kReactionDefault;
    if (kind == kTagClassKind28 || tag == kTagKind28) {
      reaction = kReactionKind28;
    } else if (tag == kTagSpecial || (tag >= kTagSpecialFirst && tag <= kTagSpecialLast)) {
      reaction = kReactionSpecial;
    }
    avatar::avatarSfxRequestExecDefault(well, kSfxDefault, speech.params->outputReactionCues[reaction].c_str(), 0, 0, 0, 1.0f);
    speech.sampleBonusItemTag = 0;
    return;
  }
  float* const delay = &speech.randomSpeechTimer;
  if ((std::bit_cast<uint32_t>(*delay) & kFloatExponent) != kFloatExponent) {
    if (scene::sceneSfxUnitIsActiveOrPending(&well->scene->sfx, phraseUnit) != 0) {
      return;
    }
    if (std::bit_cast<uint32_t>(*delay) == 0) {
      return;
    }
    const float left = *delay - well->_timer.secs;
    const float next = std::max(left, 0.0f);
    *delay = next;
    if (!(next == 0.0f)) {
      return;
    }
    // The guest picks the phrase as int(unit * -6), 0 down to -5, and reads the cue that many 128 byte cues past the first.
    const uint32_t seed = ml::NextRandomSeed();
    const float pick = ml::RandomUnit(seed) * kRandomPhrasePick;
    const int32_t index = static_cast<int32_t>(pick);
    avatar::avatarSfxRequestExecDefault(well, kSfxDefault, speech.params->randomPhraseCues[static_cast<uint32_t>(-index)].c_str(), 0, 0, 0, 1.0f);
  }
  *delay = supportPinataAvatarRandomSoundDelay(speech.params);
}
DETIP_NATIVE(sub_825A6968, supportPinataAvatarAmbientSoundTick);

// supportPinataXUILiveInitNewFrontendSearchListItem(index, item): the four texts of a search result's list item (the
// columns Gamertag, Level, Value and Spaces): the host's name, the title of its category, its garden value and the open
// slots. Retail quirk: an index past the results reads the data of guest address 0; natively that is a null result,
// which reads as empty.
uint32_t supportPinataXUILiveInitNewFrontendSearchListItem(int32_t index, supportPinataSearchListItem_s* item) {
  char16_t* const text = ui::uiGetTextBuffer();
  text[0] = u'\0';
  live::liveSearchResultsUnit_s* node = live::liveSearchResultsGetFirst();
  for (int32_t i = 0; node != nullptr && i != index; ++i) {
    node = live::liveSearchResultsUnitGetNext(node);
  }
  const live::liveSearchResult_s* const result = live::liveSearchResultsUnitGetResult(node);
  item->columns[0].text = NewTextItem(live::liveSearchResultGetHostName(result));
  player::playerTitleGetTextForCategory(live::liveSearchResultGetValueBand(result), text, kTextBufferSize);
  item->columns[1].text = NewTextItem(text);
  gl::glStringUnicodePrintf(text, kTextBufferSize, kNumberFormat, live::liveSearchResultGetGardenValue(result));
  item->columns[2].text = NewTextItem(text);
  gl::glStringUnicodePrintf(text, kTextBufferSize, kNumberFormat, live::liveSearchResultGetOpenSlots(result));
  item->columns[3].text = NewTextItem(text);
  return 1;
}
DETIP_NATIVE(sub_825A6C20, supportPinataXUILiveInitNewFrontendSearchListItem);

}  // namespace detip::native::support
