// pinatajuice_speechevents, native: a pinata's speech events: the speech asset of its kind opened at start, the mouth
// and expression animations it picks while it talks (by the time into the speech and a random variation), and the stop
// that resets them.

#include <algorithm>
#include <bit>
#include <cstring>

#include "game/asset/asset.h"
#include "game/pinataactor/pinataactor_accessory.h"
#include "game/pinatajuice/pinatajuice_support.h"
#include "ml/ml_fpu.h"
#include "core/native.h"
#include "core/native_alloc.h"

namespace detip::native::pinatajuice {

namespace {

namespace fpu = ml::fpu;

// The expression animations (0x82BBBE04) and the mouth animations (0x82BBBE1C), six of each.
constexpr uint32_t kAnimCount = 6;
constexpr uint32_t kExpressionAnims[kAnimCount] = {0, 4, 1, 2, 3, 0};
constexpr uint32_t kMouthAnims[kAnimCount] = {0, 5, 6, 7, 8, 9};

// The speech event types.
constexpr int32_t kEventEnd = 0;
constexpr int32_t kEventMouth = 1;
constexpr int32_t kEventExpression = 2;

constexpr char kDefaultSpeechRef[] = "defaultSpeechEvents";  // 0x8213BC38
constexpr char kAidPrefix[4] = {'a', 'i', 'd', '_'};         // the start of an asset tag

constexpr double kSpeechEnd = std::bit_cast<double>(0x3FEF333333333333ull);  // 0.975, 0x821616E0
constexpr float kVariations = 6.0f;                                          // 0x821319B0

// The default speech's tag, looked up once (the guest's flag at 0x83E9CE20 and tag at 0x83A616A0), an arena object
// built on first use.
struct DefaultSpeech {
  int32_t found;
  char tag[kAidTextSize];
};

DefaultSpeech* GetDefaultSpeech() {
  static DefaultSpeech* const speech = New<DefaultSpeech>();
  return speech;
}

bool IsAidText(const char* text) {
  return std::memcmp(text, kAidPrefix, sizeof(kAidPrefix)) == 0;
}

// The avatar's speech animations set from the tables.
void SetSpeechAnims(avatar::avatarInst_s* avatar, uint32_t mouth, uint32_t expression) {
  *avatar::avatarInstGetMouthAnim(avatar) = kMouthAnims[mouth];
  *avatar::avatarInstGetExpressionAnim(avatar) = kExpressionAnims[expression];
}

}  // namespace

// pinatajuiceSpeechEventsStart(juice, speaker): the speech of the speaker's kind (its speech events tag, the default
// speech's tag when that is not an asset tag) opened, a first variation interval drawn and the avatar's speech
// animations reset to the first.
void pinatajuiceSpeechEventsStart(pinatajuiceInst_s* juice, const support::supportPinataSpeechPhrase_s* speaker) {
  DefaultSpeech* const defaultSpeech = GetDefaultSpeech();
  if (defaultSpeech->found == 0) {
    defaultSpeech->found = game::gameAssetRefGetAidString(kDefaultSpeechRef, defaultSpeech->tag);
  }
  juice->speechevents.talking = 1;
  if (juice->speechevents.speech != nullptr) {
    pinatajuiceSpeechEventsStop(juice);
  }
  const char* tag = support::supportPinataSpeechPhraseGetEventsTag(speaker);
  if (!IsAidText(tag)) {
    tag = defaultSpeech->tag;
  }
  if (!IsAidText(tag)) {
    return;
  }
  uint8_t aid[kAidSize];
  asset::statsCommonGetStatsAidFromTag(tag, aid);
  if (asset::assetDbExists(aid) == 0) {
    return;
  }
  juice->speechevents.speech = static_cast<const pinatajuiceSpeech_s*>(asset::assetManOpen(tag));
  juice->speechevents.variation = 0;
  juice->speechevents.timer = pinatajuiceSpeechEventsGetInterval(juice);
  juice->speechevents.time = 0.0f;
  SetSpeechAnims(juice->avatar, 0, 0);
  *avatar::avatarInstGetTalking(juice->avatar) = 1;
}
DETIP_NATIVE(sub_82523060, pinatajuiceSpeechEventsStart);

// pinatajuiceSpeechEventsStop(juice): the speech closed, every speech animation stopped on the avatar and its speech
// animations reset to the first.
void pinatajuiceSpeechEventsStop(pinatajuiceInst_s* juice) {
  juice->speechevents.talking = 0;
  const pinatajuiceSpeech_s* speech = juice->speechevents.speech;
  if (speech == nullptr) {
    return;
  }
  asset::assetManCloseData(speech);
  juice->speechevents.speech = nullptr;
  for (uint32_t anim = 0; anim < kAnimCount; ++anim) {
    avatar::avatarExpressionStop(juice->avatar, kExpressionAnims[anim]);
  }
  for (uint32_t anim = 0; anim < kAnimCount; ++anim) {
    avatar::avatarExpressionStop(juice->avatar, kMouthAnims[anim]);
  }
  SetSpeechAnims(juice->avatar, 0, 0);
  *avatar::avatarInstGetTalking(juice->avatar) = 0;
}
DETIP_NATIVE(sub_82523160, pinatajuiceSpeechEventsStop);

// pinatajuiceSpeechEventsTick(juice): while the pinata talks, before the end of its speech: the variation timer counted
// down by the avatar's timer seconds, and at zero a new interval and a new variation (0 to 5, never the same twice);
// then the speech's events pick the mouth animation (type 1, its time range open) and the expression (type 2, the range
// closed at its start). Past the end the first animations; without a speech the variation's mouth and the first
// expression.
void pinatajuiceSpeechEventsTick(pinatajuiceInst_s* juice) {
  pinatajuiceSpeechEvents_s& events = juice->speechevents;
  if (events.talking == 0) {
    return;
  }
  const float time = events.time;
  avatar::avatarInst_s* const avatar = juice->avatar;
  if (!(static_cast<double>(time) <= kSpeechEnd)) {
    SetSpeechAnims(avatar, 0, 0);
    return;
  }
  // The original tests the timer's word, so a timer of -0 still counts down.
  if (std::bit_cast<uint32_t>(events.timer) != 0) {
    const float left = events.timer - avatar::avatarInstGetTimerSecs(avatar);
    const float timer = std::max(left, 0.0f);
    events.timer = timer;
    if (timer == 0.0f) {
      events.timer = pinatajuiceSpeechEventsGetInterval(juice);
      int32_t variation;
      do {
        variation = static_cast<int32_t>(RandomUnit() * kVariations);
      } while (variation == events.variation);
      events.variation = variation;
    }
  }
  uint32_t expression = 0;
  uint32_t mouth = static_cast<uint32_t>(events.variation);
  const pinatajuiceSpeech_s* speech = events.speech;
  if (speech == nullptr) {
    SetSpeechAnims(avatar, mouth, expression);
    return;
  }
  // The events up to the end (type 0 on the console, natively the vector's end).
  for (const pinatajuiceSpeechEvent_s& event : speech->events) {
    if (event.type == kEventEnd) {
      break;
    }
    if (event.type == kEventMouth) {
      if (event.from < time && time < event.to) {
        mouth = event.anim;
      }
    } else if (event.type == kEventExpression) {
      if (!(event.from > time) && time < event.to) {
        expression = event.anim;
      }
    }
  }
  SetSpeechAnims(avatar, mouth, expression);
}
DETIP_NATIVE(sub_82523200, pinatajuiceSpeechEventsTick);

}  // namespace detip::native::pinatajuice
