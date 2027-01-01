// pinatajuice_status, native: a pinata's status (how its value compares with its basic value, in four steps): the
// status itself, the game event when it rises, the name with the status written after it, and the random speech
// interval.

#include <bit>
#include <climits>
#include <cstdlib>
#include <iterator>

#include "game/asset/asset_misc_types.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/pinatajuice/pinatajuice_support.h"
#include "core/native.h"
#include "core/native_alloc.h"

namespace detip::native::pinatajuice {

namespace {

constexpr int32_t kStatusCount = 4;
constexpr uint32_t kNameLength = 36;  // the characters of the name buffer (0x83EB1A90)

constexpr float kDefaultSpeechInterval = std::bit_cast<float>(0x3E000000u);  // 0.125, 0x821611F4

// The status event: a game event of type 2 with the text 383 and the name twice.
constexpr uint32_t kStatusEventType = 2;
constexpr uint32_t kStatusEventText = 383;

// The superstar event (game event 17, value 3).
constexpr uint32_t kSuperstarEventType = 17;
constexpr uint32_t kSuperstarEventValue = 3;
constexpr int32_t kStatusSuperstar = 3;

// The status texts written after the name (0x82BBBDF4, by status).
constexpr const char16_t* kStatusNames[kStatusCount] = {u"", u"[FAMOUS]", u"[STAR]", u"[SUPERSTAR]"};

// The name and status format (0x8213BCA0).
constexpr const char16_t* kNameFormat = u"%s %s";

// The shared buffer the name and status are written to (the guest's 0x83EB1A90), an arena object built on first use.
char16_t* NameBuffer() {
  static char16_t* const buffer = NewArray<char16_t>(kNameLength);
  return buffer;
}

// The status params (the guest's 0x83DBEC58 on): whether they are loaded, and an entry per status.
struct StatusParams {
  int32_t loaded;
  pinatajuiceStatusEntry_s entries[kStatusCount];
};

StatusParams& Params() {
  static StatusParams params{};
  return params;
}

}  // namespace

int32_t* pinatajuiceStatusGetParamsLoaded() {
  return &Params().loaded;
}

pinatajuiceStatusEntry_s* pinatajuiceStatusGetEntries() {
  return Params().entries;
}

// Native only: the status params read from their asset (aid_misc_pinata_status_levels, whose 64 bytes the guest copies as
// they are): the ratio each status's next starts at, from the json's floats by their offset there (+16, +32 and +48).
void pinatajuiceStatusSetParams(const asset::assetMiscRecord_s& record) {
  struct Source {
    const char* field;
    uint32_t value;
  };
  constexpr Source kRatios[] = {{"+0x0", 4}, {"+0x20", 0}, {"+0x30", 0}};
  for (uint32_t status = 0; status < std::size(kRatios); ++status) {
    const asset::assetMiscField_s* field = record.Find(kRatios[status].field);
    if (field != nullptr && field->words.size() > kRatios[status].value) {
      Params().entries[status].nextStatusRatio = std::bit_cast<float>(field->words[kRatios[status].value]);
    }
  }
}

// pinatajuiceSpeechEventsGetInterval(juice) (name proposed): a random number of seconds in the juice's speech interval
// (its expression params' range), or 0.125 without one.
float pinatajuiceSpeechEventsGetInterval(const pinatajuiceInst_s* juice) {
  const pinatajuiceExpressionParams_s* range = juice->speechevents.expression;
  if (range == nullptr) {
    return kDefaultSpeechInterval;
  }
  const float random = RandomUnit();
  const float low = range->GabbleTime.flMin;
  const float high = range->GabbleTime.flMax;
  return low + (high - low) * random;
}
DETIP_NATIVE(sub_825233C0, pinatajuiceSpeechEventsGetInterval);

// pinatajuiceStatusGetStatus(juice): the status the pinata's value reaches against its basic value: 0, or the highest
// of 1 to 3 whose ratio the value over the basic value (an integer division) reaches. A basic value of 0 and the
// overflowing division stop the program, as the original's traps do.
int32_t pinatajuiceStatusGetStatus(const pinatajuiceInst_s* juice) {
  const int32_t value = support::supportPinataMsg_Send_CalculateValue(juice->avatar, 0, 0);
  const int32_t basic = juice->basicValue;
  if (basic == 0 || (value == INT_MIN && basic == -1)) {
    std::abort();
  }
  const float level = static_cast<float>(value / basic);
  const pinatajuiceStatusEntry_s* entries = pinatajuiceStatusGetEntries();
  int32_t status = 0;
  for (int32_t next = 1; next < kStatusCount; ++next) {
    if (level < entries[next - 1].nextStatusRatio) {
      break;
    }
    status = next;
  }
  return status;
}
DETIP_NATIVE(sub_825235A8, pinatajuiceStatusGetStatus);

// pinatajuiceStatusGetUserDefinedNameAndStatus(juice): the pinata's user defined name (null without one), with its
// status text written after it into the shared name buffer when the status is above 0.
const char16_t* pinatajuiceStatusGetUserDefinedNameAndStatus(const pinatajuiceInst_s* juice) {
  if (juice->userDefinedName == nullptr) {
    return nullptr;
  }
  const int32_t status = pinatajuiceStatusGetStatus(juice);
  if (status <= 0) {
    return juice->userDefinedName;
  }
  char16_t* const buffer = NameBuffer();
  gl::glStringUnicodePrintf(buffer, kNameLength, kNameFormat, juice->userDefinedName.get(), kStatusNames[status]);
  return buffer;
}
DETIP_NATIVE(sub_82523648, pinatajuiceStatusGetUserDefinedNameAndStatus);

// pinatajuiceStatusCheck(juice): when the pinata's status rises past the highest it reached (for a pinata of class 0
// whose status is not locked), it is kept; a pinata in a garden sends the status game event with its name, and status
// 3 also sends game event 17.
void pinatajuiceStatusCheck(pinatajuiceInst_s* juice) {
  if (juice->tagClass != 0) {
    return;
  }
  const int32_t status = pinatajuiceStatusGetStatus(juice);
  if (!(status > juice->highestReportedStatus) || juice->speechevents.statusLocked != 0) {
    return;
  }
  juice->highestReportedStatus = status;
  if (juice->garden != nullptr) {
    ui::uiLocTextArgList_s* args = ui::uiLocTextArgListInit();
    const char16_t* name = pinatajuiceStatusGetUserDefinedNameAndStatus(juice);
    ui::uiLocTextArgListAddTextArg(args, name, kNameLength);
    ui::uiLocTextArgListAddTextArg(args, name, kNameLength);
    support::supportPinataGameEvent_s event{};
    event.type = kStatusEventType;
    event.alert[0] = 0;
    event.alert[1] = 1;
    event.alert[2] = 1;
    event.alert[3] = 1;
    event.fields[0].pointer = &pinatajuiceStatusGetEntries()[status];
    event.fields[1].pointer = juice->avatar.get();
    event.fields[2].word = kStatusEventText;
    event.fields[4].pointer = args;
    event.fields[6].value = -1;
    event.fields[8].value = -1;
    support::supportPinataMsg_Send_GameEvent(&event);
    ui::uiLocTextArgListRelease(args);
  }
  if (status == kStatusSuperstar) {
    // The original sets only the event's type and value and leaves the rest as its frame holds it; here it is cleared.
    support::supportPinataGameEvent_s event{};
    event.type = kSuperstarEventType;
    event.alert[0] = kSuperstarEventValue;
    support::supportPinataMsg_Send_GameEvent(&event);
  }
}
DETIP_NATIVE(sub_82523478, pinatajuiceStatusCheck);

}  // namespace detip::native::pinatajuice
