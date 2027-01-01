// support_pinata_label_netsync, native: the pinata label's net packing: a label's raw data, the size it takes, and the
// original owner's label a pinata juice carries.
//
// The same source file holds the Xbox Live Vision camera code the label printing pairs with: the printed card's bit
// string encoded into barcode columns and read back from camera frames (the column decoder), the camera's frame
// buffers and scene, the card reader that finds a card's border in a frame and fits its pose, and the card code's net
// messages. The camera goes through platform::camera, the vision scene through ui.

#include <algorithm>
#include <atomic>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/db/db.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/support/support_pinata_label.h"
#include "game/support/support_pinata_label_pending.h"
#include "game/thread/thread.h"
#include "game/support/support_pinata_label_support.h"
#include "math/math_euler.h"
#include "math/math_quat.h"
#include "math/math_trig.h"
#include "ml/ml_constants.h"
#include "ml/ml_fpu.h"
#include "ml/ml_isect.h"
#include "ml/ml_mtx_b2.h"
#include "ml/ml_pitch_yaw.h"
#include "ml/ml_rotate.h"
#include "ml/ml_scalar.h"

namespace detip::native::support {

using namespace pinata_label;
using ml::mlVec;
using ml::mlVec2;

namespace {

constexpr uint32_t kCurrentPlayer = 0xFFFFFFFFu;

// The original owner's label of a juice: its own copy, else its player's label when it wears that, else none.
const supportPinataLabelRawData_s* JuiceOriginalLabel(pinatajuice::pinatajuiceInst_s* juice) {
  if (juice == nullptr) {
    return nullptr;
  }
  const supportPinataLabelRawData_s* label = juice->originalOwnersLabelData.get();
  if (label != nullptr) {
    return label;
  }
  if (juice->labelIsPlayerLabel == 0) {
    return nullptr;
  }
  return &supportPinataLabelGetPlayersLabelTexture(kCurrentPlayer)->rawData;
}

// The bits a packed label takes: the valid and flags pack, and the three element packs of a label.
uint32_t PackedLabelBits(bool hasLabel) {
  const uint32_t bits = net::netPackInstGetBits(net::netPackGetLabelPack());
  if (!hasLabel) {
    return bits;
  }
  return net::netPackInstGetBits(net::netPackGetLabelElementPack()) * 3u + bits;
}

// The code sent to the host, kept until its reply comes (g_supportPinataLabelWaitingForOriginalOwners, 0x83E9AAE8);
// its first byte is also the flag the original owners' labels wait on. A module global natively.
char gWaitingCardCode[256];

}  // namespace

// supportPinataLabelGetWaitingCardCode() (native only): the code above, which the garden's static data reset clears.
char* supportPinataLabelGetWaitingCardCode() {
  return gWaitingCardCode;
}

// supportPinataLabelNetSyncPack(label, buffer, offset): the label's raw data packed at the bit offset *offset.
void supportPinataLabelNetSyncPack(const supportPinataLabelRawData_s* label, uint8_t* buffer, uint32_t* offset) {
  PackLabel(net::netPackGetLabelPack(), net::netPackGetLabelElementPack(), label, buffer, offset);
}
DETIP_NATIVE(sub_8257F260, supportPinataLabelNetSyncPack);

// supportPinataLabelNetSyncUnpack(label, buffer, offset): a packed label read back into its received form.
void supportPinataLabelNetSyncUnpack(supportPinataLabelReceived_s* label, const uint8_t* buffer, uint32_t* offset) {
  UnpackLabel(net::netPackGetLabelPack(), net::netPackGetLabelElementPack(), label, buffer, offset);
}
DETIP_NATIVE(sub_8257F378, supportPinataLabelNetSyncUnpack);

// supportPinataLabelNetSyncGetSizePlayersLabel(): the bits the local player's label takes. Retail quirk: the test is
// whether the label's address (the label workspace + 80) is nonzero, which it always is, so the size is always a
// label's.
uint32_t supportPinataLabelNetSyncGetSizePlayersLabel() {
  const uint32_t bits = net::netPackInstGetBits(net::netPackGetLabelPack());
  return net::netPackInstGetBits(net::netPackGetLabelElementPack()) * 3u + bits;
}
DETIP_NATIVE(sub_8257F480, supportPinataLabelNetSyncGetSizePlayersLabel);

// supportPinataLabelNetSyncPackJuicesOriginalLabel(juice, buffer, offset): the original owner's label of a juice
// packed.
void supportPinataLabelNetSyncPackJuicesOriginalLabel(pinatajuice::pinatajuiceInst_s* juice, uint8_t* buffer, uint32_t* offset) {
  supportPinataLabelNetSyncPack(JuiceOriginalLabel(juice), buffer, offset);
}
DETIP_NATIVE(sub_8257F4E0, supportPinataLabelNetSyncPackJuicesOriginalLabel);

// supportPinataLabelNetSyncGetSizeJuicesOriginalLabel(juice): the bits the original owner's label of a juice takes.
uint32_t supportPinataLabelNetSyncGetSizeJuicesOriginalLabel(pinatajuice::pinatajuiceInst_s* juice) {
  return PackedLabelBits(JuiceOriginalLabel(juice) != nullptr);
}
DETIP_NATIVE(sub_8257F558, supportPinataLabelNetSyncGetSizeJuicesOriginalLabel);

// supportPinataLabelNetSyncExecuteOrignalOwners(): the original owners' labels arrived: the active scene's cursor marker
// stops waiting for the reply, and the request is no longer out.
void supportPinataLabelNetSyncExecuteOrignalOwners() {
  app::appScene_s* scene = ActiveScene();
  if (scene != nullptr) {
    cursor::cursorMain_s* cursors = SceneCursors(scene);
    if (cursors != nullptr) {
      cursor::cursorInst_s* cursor = cursor::cursorMainGetFirstCursor(cursors);
      if (cursor != nullptr) {
        cursor::cursorMarkerSetWaitingForLiveReply(cursor::cursorInstGetMarker(cursor), 0u, 0u);
      }
    }
  }
  gWaitingCardCode[0] = 0;
}
DETIP_NATIVE(sub_82654870, supportPinataLabelNetSyncExecuteOrignalOwners);

// The vision card code: the card's bit string and its barcode columns.
namespace {

constexpr char kHexDigits[] = "0123456789ABCDEF";  // 0x820D2EA0 (the encoder's) and 0x820D2E8C (the decoder's)

// The column's bit interleave stride by its check digit (0x82BA0FC8).
constexpr uint32_t kInterleaveStrides[16] = {1, 2, 3, 5, 7, 9, 11, 13, 17, 19, 23, 27, 29, 31, 37, 39};

constexpr uint32_t kColumnDataDigits = 15;  // a column's data digits; the check digit follows
constexpr uint32_t kColumnBits = 60;        // the bits of its data digits
constexpr uint32_t kColumnCheck = 15;       // the check digit's index in a column's digits
constexpr uint32_t kCardBitsSize = ui::kVisionCardBitsSize;

constexpr float kOneSixtieth = std::bit_cast<float>(0x3C888889u);             // 0x82161294
constexpr double kAlmostHalf = std::bit_cast<double>(0x3FDFFFFFF543388Full);  // 0x821611A0, 0.49999999

constexpr uint32_t kProfileRuns = 66;

constexpr float kOneOver595 = std::bit_cast<float>(0x3ADC4A01u);        // 0x82161180
constexpr float kOneOver594 = std::bit_cast<float>(0x3ADCA8F1u);        // 0x821617D8
constexpr float kPatternUnits = 7.0f;                                   // 0x82161188: a digit's pattern is seven units wide
constexpr float kFloatMax = std::bit_cast<float>(0x7F7FFFFFu);          // 0x82161304
constexpr float kThresholdSearchEnd = 64.0f;                            // 0x821613F0
constexpr float kThresholdSearchStep = 2.0f;                            // 0x820E6F80
constexpr uint32_t kCameraFramePitch = 640;  // the YUY2 camera frame's pixels per row (2 bytes each)

constexpr uint32_t kVisionCardMsgColumns = 21;  // the card reader's thread message: the columns read and the card's place

// The digits' bar and space widths (0x82BA0DC8) and the scale of each (0x82BA0EC8).
constexpr int32_t kDigitPatternWidths[16][4] = {
    {3, 2, 1, 1}, {2, 2, 2, 1}, {2, 1, 2, 2}, {1, 4, 1, 1}, {1, 1, 3, 2}, {1, 2, 3, 1}, {1, 1, 1, 4}, {1, 3, 1, 2},
    {1, 2, 1, 3}, {3, 1, 1, 2}, {2, 1, 1, 3}, {2, 2, 1, 2}, {1, 2, 2, 2}, {1, 1, 2, 3}, {1, 3, 2, 1}, {2, 3, 1, 1},
};

constexpr uint32_t kDigitPatternScaleBits[16][4] = {
    {0x3F866666u, 0x3F6147AEu, 0x3F95C28Fu, 0x3F68F5C3u}, {0x3F88F5C3u, 0x3F68F5C3u, 0x3F8B851Fu, 0x3F5C28F6u},
    {0x3F8A3D71u, 0x3F5EB852u, 0x3F8A3D71u, 0x3F666666u}, {0x3F8F5C29u, 0x3F7851ECu, 0x3F91EB85u, 0x3F6147AEu},
    {0x3F91EB85u, 0x3F63D70Au, 0x3F87AE14u, 0x3F666666u}, {0x3F8B851Fu, 0x3F70A3D7u, 0x3F83D70Au, 0x3F6B851Fu},
    {0x3F8CCCCDu, 0x3F6B851Fu, 0x3F8B851Fu, 0x3F7851ECu}, {0x3F87AE14u, 0x3F7AE148u, 0x3F87AE14u, 0x3F7851ECu},
    {0x3F8A3D71u, 0x3F7851ECu, 0x3F8B851Fu, 0x3F75C28Fu}, {0x3F866666u, 0x3F570A3Du, 0x3F8E147Bu, 0x3F75C28Fu},
    {0x3F8A3D71u, 0x3F51EB85u, 0x3F8E147Bu, 0x3F7851ECu}, {0x3F851EB8u, 0x3F70A3D7u, 0x3F8CCCCDu, 0x3F75C28Fu},
    {0x3F90A3D7u, 0x3F75C28Fu, 0x3F828F5Cu, 0x3F75C28Fu}, {0x3F8A3D71u, 0x3F6E147Bu, 0x3F866666u, 0x3F7851ECu},
    {0x3F8B851Fu, 0x3F7AE148u, 0x3F851EB8u, 0x3F666666u}, {0x3F866666u, 0x3F7851ECu, 0x3F8E147Bu, 0x3F6147AEu},
};

// The digits' patterns in units (0x83D21F38), filled by visionInitDigitPatterns. A module global natively.
float gDigitPatterns[16][4];

// A float conversion of an integer through fcfid, as the original converts an int it stored as a doubleword.
float FloatFromInt(int64_t value) {
  return static_cast<float>(static_cast<double>(value));
}

// The check digit of a column's 15 data digits: three times the even digits and once the odd ones, negated, modulo 16.
uint32_t ColumnCheckDigit(const uint32_t* digits) {
  uint32_t even = 0;
  for (uint32_t i = 0; i < 8; ++i) {
    even += digits[i * 2];
  }
  uint32_t odd = 0;
  for (uint32_t i = 0; i < 7; ++i) {
    odd += digits[i * 2 + 1];
  }
  return (0u - (even + even * 2 + odd)) & 0xF;
}

}  // namespace

// meVisionEncodeColumn(cursor, column): the next 60 bits of the card's bit string at *cursor packed into 15 hex digits
// and a check digit, interleaved and scrambled into the 16 character column text; *cursor moves past them, null at the
// end.
void meVisionEncodeColumn(char** cursor, char* column) {
  uint32_t digits[kColumnDigits];
  char bits[kCardBitsSize];
  char copy[65];
  const char* source = *cursor;
  for (uint32_t d = 0; d < kColumnDataDigits; ++d) {
    digits[d] = 0;
    for (uint32_t bit = 0; bit < 4; ++bit, ++source) {
      if (source == nullptr || *source == 0) {
        source = nullptr;
        break;
      }
      if (*source == '1') {
        digits[d] |= static_cast<uint32_t>(8 >> bit);
      }
    }
  }
  const uint32_t check = ColumnCheckDigit(digits);
  digits[kColumnCheck] = check;
  for (uint32_t i = 0; i < kColumnDigits; ++i) {
    column[i] = kHexDigits[digits[i]];
  }
  column[16] = 0;
  libcmt::strncpy_s(bits, kCardBitsSize, column, kCardBitsSize - 1);
  ui::meVisionHexToBitString(bits);
  const uint32_t stride = kInterleaveStrides[check];
  libcmt::strncpy_s(copy, 65u, bits, 64u);
  uint32_t out = 0;
  for (uint32_t start = 0; start < stride; ++start) {
    for (uint32_t i = start; i < kColumnBits; i += stride) {
      bits[out++] = copy[i];
    }
  }
  libcmt::strncpy_s(bits + kColumnBits, 5u, copy + kColumnBits, 4u);
  ui::meVisionUnscramble(bits, check);
  ui::meVisionBitsToHex(bits);
  libcmt::strncpy_s(column, 17u, bits, 16u);
  *cursor = const_cast<char*>(source);
  if (source != nullptr && std::strlen(source) == 0) {
    *cursor = nullptr;
  }
}
DETIP_NATIVE(sub_8264E7E0, meVisionEncodeColumn);

// meVisionXorChecksum(text, chunk, remaining): the XOR of the text's '1' and '0' characters read as chunk bit numbers,
// a shorter last chunk included.
uint32_t meVisionXorChecksum(const char* text, uint32_t chunk, uint32_t remaining) {
  uint32_t sum = 0;
  if (chunk == 0) {
    return sum;
  }
  for (;;) {
    if (remaining < chunk) {
      return sum;
    }
    uint32_t value = 0;
    for (uint32_t i = 0; i < chunk; ++i) {
      value = (value << 1) | (text[i] == '1' ? 1u : 0u);
    }
    sum ^= value;
    remaining -= chunk;
    text += chunk;
    chunk = std::min(chunk, remaining);
    if (chunk == 0) {
      return sum;
    }
  }
}
DETIP_NATIVE(sub_8264EA28, meVisionXorChecksum);

// meVisionEncodeCardBits(): the cards workspace's card list (0x83D21B28: its count zeroed, the cards linked by their
// next) written into its 1024 character bit string, padded to whole 60 bit columns with a set bit and the XOR checksum
// of the string when there is room for them.
void meVisionEncodeCardBits() {
  ui::uiVisionCardsWorkspace_s* cards = ui::uiVisionGetCardsWorkspace();
  cards->count = 0;
  gl::glMemClear1(cards->bits, 0, kCardBitsSize);
  uint32_t remaining = kCardBitsSize;
  char* cursor = cards->bits;
  for (ui::uiVisionCard_s* card = cards->first; card != nullptr; card = card->next) {
    ui::meVisionEncodeCard(card, &cursor, &remaining);
  }
  const uint32_t length = static_cast<uint32_t>(std::strlen(cards->bits));
  // The length rounded up to whole columns (60 bits), negated: what is left of the last column.
  const float columns = FloatFromInt(static_cast<int64_t>(length)) * kOneSixtieth;
  const int64_t rounded = ml::fpu::ConvertToInt64(static_cast<double>(columns) + kAlmostHalf);
  const float padded = FloatFromInt(rounded) * -60.0f;
  const uint32_t left = (0u - length) - static_cast<uint32_t>(ml::fpu::ConvertToInt64TowardZero(padded));
  if (left <= 1) {
    return;
  }
  int32_t bits = static_cast<int32_t>(left - 1);
  bits = std::min(bits, 32);
  const uint32_t checksum = meVisionXorChecksum(cards->bits, static_cast<uint32_t>(bits), length);
  ui::meVisionWriteBits(&cursor, &remaining, 1u, 1u);
  ui::meVisionWriteBits(&cursor, &remaining, checksum, static_cast<uint32_t>(bits));
}
DETIP_NATIVE(sub_8264EAA0, meVisionEncodeCardBits);

// meVisionDigitsToHex(digits, count, text): a column's 16 digits as hex characters, ended by a null. The count is not
// read: a column always has 16.
void meVisionDigitsToHex(const uint32_t* digits, [[maybe_unused]] uint32_t count, char* text) {
  for (uint32_t i = 0; i < kColumnDigits; ++i) {
    text[i] = kHexDigits[digits[i]];
  }
  text[16] = 0;
}
DETIP_NATIVE(sub_8264EBF0, meVisionDigitsToHex);

// meVisionDecodeColumn(digits): the 16 digits the reader matched unscrambled and deinterleaved in place, the encoder's
// steps backwards; true when the check digit matches the data digits.
uint32_t meVisionDecodeColumn(uint32_t* digits) {
  char text[80];
  char copy[96];
  meVisionDigitsToHex(digits, 16u, text);
  const uint32_t check = digits[kColumnCheck];
  ui::meVisionHexToBitString(text);
  ui::meVisionUnscramble(text, check);
  const uint32_t stride = kInterleaveStrides[check];
  libcmt::strncpy_s(copy, 65u, text, 64u);
  uint32_t to = 0;
  uint32_t start = 0;
  for (uint32_t from = 0; from < kColumnBits; ++from) {
    text[to] = copy[from];
    to += stride;
    if (to >= kColumnBits) {
      to = ++start;
    }
  }
  libcmt::strncpy_s(text + kColumnBits, 5u, copy + kColumnBits, 4u);
  ui::meVisionBitsToHex(text);
  for (uint32_t i = 0; i < kColumnDigits; ++i) {
    const int32_t c = static_cast<int8_t>(text[i]);
    digits[i] = static_cast<uint32_t>(c < '0' || c > '9' ? c - 55 : c - 48);
  }
  return ColumnCheckDigit(digits) == digits[kColumnCheck] ? 1u : 0u;
}
DETIP_NATIVE(sub_8264EC50, meVisionDecodeColumn);

// visionSampleColumnProfile(reader, image, origin, extent, samples, mode): 595 luminance samples of the camera frame
// along a column of the card, from origin over extent (both card space), mapped into the image by the card's pose.
// The column runs along the extent's longer side; the mode places it across the other: 0 the middle, 1 sweeping
// forward, 2 sweeping back, 3 and up keep the across coordinate of the previous sample.
uint32_t visionSampleColumnProfile(visionCardReader_s* reader, const visionImage_s* image, const mlVec2* origin, const mlVec2* extent, float* samples, uint32_t mode) {
  mlVec2 point{};
  mlVec2 pixel{};
  uint32_t sample = 0;
  for (int32_t i = 0; i < static_cast<int32_t>(kProfileSamples); ++i) {
    const float fi = FloatFromInt(i);
    const float t = fi * kOneOver594;
    const float sweep = t > 1.0f ? 1.0f : std::max(0.0f, t);
    const float ex = extent->x;
    const float ey = extent->y;
    if (ex > ey) {
      point.x = origin->x + ex * kOneOver595 * fi;
      if (mode < 1) {
        point.y = ey * 0.5f + origin->y;
      } else if (mode == 1) {
        point.y = origin->y + ey * sweep;
      } else if (mode < 3) {
        point.y = origin->y + (1.0f - sweep) * ey;
      }
    } else {
      if (mode < 1) {
        point.x = ex * 0.5f + origin->x;
      } else if (mode == 1) {
        point.x = origin->x + ex * sweep;
      } else if (mode < 3) {
        point.x = origin->x + (1.0f - sweep) * ex;
      }
      point.y = origin->y + ey - ey * kOneOver595 * fi;
    }
    visionCardReaderCardToImage(reader, &point, &pixel, 1u);
    const uint32_t x = static_cast<uint32_t>(ml::fpu::ConvertToInt32TowardZero(pixel.x));
    const uint32_t y = static_cast<uint32_t>(ml::fpu::ConvertToInt32TowardZero(pixel.y));
    sample = image->pixels[(y * kCameraFramePitch + x) * 2];
    samples[i] = FloatFromInt(sample);
  }
  return sample;
}
DETIP_NATIVE(sub_8264EE48, visionSampleColumnProfile);

// visionCountRuns(reader, threshold, samples, level): the runs of dark (at or under the level) and light samples of a
// profile, counted from its first dark sample.
uint32_t visionCountRuns([[maybe_unused]] visionCardReader_s* reader, [[maybe_unused]] const float* threshold, const float* samples, float level) {
  bool started = false;
  uint32_t previous = 1;
  uint32_t changes = 0;
  for (uint32_t i = 0; i < kProfileSamples; ++i) {
    const uint32_t dark = samples[i] > level ? 0u : 1u;
    if (dark != 0) {
      started = true;
    } else if (!started) {
      continue;
    }
    if (dark != previous) {
      ++changes;
    }
    previous = dark;
  }
  return changes + 1;
}
DETIP_NATIVE(sub_8264F010, visionCountRuns);

// visionMeasureRunWidths(reader, unused, samples, widths, level): the length of each run of the profile, from its
// first dark sample, added into the zeroed widths; the number of changes between runs.
uint32_t visionMeasureRunWidths([[maybe_unused]] visionCardReader_s* reader, [[maybe_unused]] uint32_t unused, const float* samples, uint32_t* widths, float level) {
  bool started = false;
  uint32_t previous = 1;
  uint32_t changes = 0;
  uint32_t* width = widths;
  for (uint32_t i = 0; i < kProfileSamples; ++i) {
    const uint32_t dark = samples[i] > level ? 0u : 1u;
    if (dark != 0) {
      started = true;
    } else if (!started) {
      continue;
    }
    if (dark != previous) {
      ++changes;
      ++width;
    }
    previous = dark;
    ++*width;
  }
  return changes;
}
DETIP_NATIVE(sub_8264F140, visionMeasureRunWidths);

// visionMatchRunsToDigits(reader, widths, digits, count): each group of four run widths normalised to seven units
// and matched to the nearest of the 16 digit patterns; false when a group is empty.
uint32_t visionMatchRunsToDigits([[maybe_unused]] visionCardReader_s* reader, const uint32_t* widths, uint32_t* digits, [[maybe_unused]] uint32_t count) {
  for (uint32_t d = 0; d < kColumnDigits; ++d) {
    const uint32_t* group = widths + d * 4;
    const float e = FloatFromInt(group[3]);
    const float c = FloatFromInt(group[2]);
    const float b = FloatFromInt(group[1]);
    const float a = FloatFromInt(group[0]);
    const float total = ((e + c) + b) + a;
    if (total < 1.0f) {
      return 0;
    }
    const float scale = 1.0f / total;
    const float n0 = scale * a * kPatternUnits;
    const float n1 = scale * b * kPatternUnits;
    const float n2 = scale * c * kPatternUnits;
    const float n3 = scale * e * kPatternUnits;
    float best = kFloatMax;
    int32_t match = -1;
    for (uint32_t p = 0; p < kColumnDigits; ++p) {
      const float* pattern = gDigitPatterns[p];
      const float d0 = std::fabs(pattern[0] - n0);
      const float d1 = std::fabs(pattern[1] - n1);
      const float d2 = std::fabs(pattern[2] - n2);
      const float d3 = std::fabs(pattern[3] - n3);
      const float distance = ((d0 + d1) + d2) + d3;
      if (distance < best) {
        match = static_cast<int32_t>(p);
        best = distance;
      }
    }
    digits[d] = static_cast<uint32_t>(match);
  }
  return 1;
}
DETIP_NATIVE(sub_8264F2C0, visionMatchRunsToDigits);

// visionFindRunThreshold(reader, level, samples, runs, tooFew): the level near *level (the profile's mean) at which the
// profile has exactly 66 runs, tried at offsets 0, +step, -step, +2 step and so on while under 64. *tooFew is set when
// a level leaves fewer than 16 runs. True with *level moved to the level found.
uint32_t visionFindRunThreshold(visionCardReader_s* reader, float* level, const float* samples, [[maybe_unused]] uint32_t runs, uint32_t* tooFew) {
  float offset = 0.0f;
  int32_t count = 0;
  while (offset < kThresholdSearchEnd) {
    count = static_cast<int32_t>(visionCountRuns(reader, level, samples, *level + offset));
    if (count < 16) {
      *tooFew = 1;
      return 0;
    }
    if (count == static_cast<int32_t>(kProfileRuns)) {
      break;
    }
    if (offset == 0.0f) {
      offset = kThresholdSearchStep;
    } else if (offset > 0.0f) {
      offset = -offset;
    } else {
      offset = kThresholdSearchStep - offset;
    }
  }
  *tooFew = 0;
  if (count != static_cast<int32_t>(kProfileRuns)) {
    return 0;
  }
  *level += offset;
  return 1;
}
DETIP_NATIVE(sub_8264F4F8, visionFindRunThreshold);

// visionDecodeColumn(reader, image, origin, extent, unused, text, mode, tooFew): one try at reading a card column: its
// profile sampled, the level with 66 runs found near the mean, the runs measured and matched to 16 digits, checked
// and written as the column's hex text. True on success.
uint32_t visionDecodeColumn(visionCardReader_s* reader, const visionImage_s* image, const mlVec2* origin, const mlVec2* extent, [[maybe_unused]] uint32_t unused, char* text, uint32_t mode, uint32_t* tooFew) {
  float* samples = reader->profile;
  visionSampleColumnProfile(reader, image, origin, extent, samples, mode);
  float sum = 0.0f;
  for (uint32_t i = 0; i < kProfileSamples; ++i) {
    sum += samples[i];
  }
  float level = sum * kOneOver595;
  if (visionFindRunThreshold(reader, &level, samples, kProfileRuns, tooFew) == 0) {
    return 0;
  }
  gl::glMemClear1(reader->runWidths, 0, static_cast<uint32_t>(sizeof(reader->runWidths)));
  gl::glMemClear1(reader->digits, 0, static_cast<uint32_t>(sizeof(reader->digits)));
  visionMeasureRunWidths(reader, 0u, samples, reader->runWidths, level);
  if (visionMatchRunsToDigits(reader, reader->runWidths, reader->digits, kColumnDigits) == 0) {
    return 0;
  }
  if (meVisionDecodeColumn(reader->digits) == 0) {
    return 0;
  }
  meVisionDigitsToHex(reader->digits, kColumnDigits, text);
  return 1;
}
DETIP_NATIVE(sub_8264F5D0, visionDecodeColumn);

// visionInitDigitPatterns(): the 16 digit patterns the column matcher compares against, each whole width times its
// scale.
void visionInitDigitPatterns() {
  for (uint32_t p = 0; p < kColumnDigits; ++p) {
    for (uint32_t k = 4; k-- > 0;) {
      gDigitPatterns[p][k] = FloatFromInt(kDigitPatternWidths[p][k]) * std::bit_cast<float>(kDigitPatternScaleBits[p][k]);
    }
  }
}
DETIP_NATIVE(sub_8264F798, visionInitDigitPatterns);

// visionReadCardColumns(reader, cardReader, columns): the eight column readers' callbacks run on the frame, up to the
// first without one. When any read its column, thread message 21 carries the texts read, the card's centre in the
// image and the card's position. True when any column was read.
uint32_t visionReadCardColumns(void* reader, visionCardReader_s* cardReader, visionColumnReader_s* columns) {
  uint32_t found = 0;
  for (uint32_t i = 0; i < kColumnReaders; ++i) {
    visionColumnReader_s* column = &columns[i];
    const visionColumnReadFunc callback = column->callback.get();
    if (callback == nullptr) {
      break;
    }
    if (callback(reader, cardReader, column) != 0) {
      found = 1;
    }
  }
  if (found == 0) {
    return found;
  }
  thread::threadMsg_s* msg = nullptr;
  thread::threadMsgCreate(kVisionCardMsgColumns, 0u, &msg);
  auto* payload = static_cast<visionCardColumnsMsg_s*>(thread::threadMsgGetPayload(msg));
  for (uint32_t i = 0; i < kColumnReaders; ++i) {
    const char* source = columns[i].text;
    int32_t lead = 0;
    std::memcpy(&lead, source, sizeof(lead));
    if (lead != 0 && payload->texts[i] != source) {
      std::memcpy(payload->texts[i], source, kColumnTextSize);
    }
  }
  const mlVec2 centre{0.0f, 0.0f};
  mlVec2 pixel{};
  visionCardReaderCardToImage(cardReader, &centre, &pixel, 1u);
  payload->zero = 0.0f;
  payload->centreX = pixel.x;
  payload->centreY = pixel.y;
  payload->cardPosition = mlVec{cardReader->fit.best.p, cardReader->fit.best.y, cardReader->fit.best.r};
  thread::threadMsgSend(msg);
  return found;
}
DETIP_NATIVE(sub_8264F880, visionReadCardColumns);

// The camera, its frame buffers and the vision scene.
namespace {

constexpr uint32_t kCameraFrameSize = 0x028001E0;  // 640 by 480
constexpr uint32_t kCameraFramesPerSecond = 30;
constexpr uint32_t kStatCanUseVisionCards = 9344;
constexpr int32_t kCameraStarting = 0;
constexpr int32_t kCameraRunning = 2;
constexpr int32_t kReadReading = 1;
constexpr int32_t kReadFree = 2;

// The 15 camera settings (0x82BA0D50): an id and its value.
constexpr uint32_t kCameraSettings[][2] = {
    {2, 1}, {3, 1}, {0x65, 0}, {0x66, 0x40}, {0x67, 0x20}, {0x69, 2}, {0x6A, 0}, {0x6B, 0x20},
    {0x6C, 0}, {0x6D, 0xB4}, {0x6F, 1}, {0xCA, 0}, {0xCC, 0}, {0x12C, 0}, {0x12D, 0},
};

// The camera's rotation (0x82BF8160) and position (0x82BF8154), data of the original.
constexpr float kCameraEuler[3] = {std::bit_cast<float>(0xBFC90FDBu), 0.0f, 0.0f};  // -pi / 2
constexpr float kCameraPosition[3] = {0.0f, 1000.0f, 0.0f};
constexpr float kFovY = 55.0f;                                  // 0x821613EC
constexpr float kAspect = std::bit_cast<float>(0x3FE38E39u);    // 0x821612EC, 16:9
constexpr float kFarZ = 5000.0f;                                // 0x8215C730

constexpr uint32_t kVisionSceneId = 12;
constexpr const char16_t* kVisionClassAName = u"Vision";     // 0x8215A3EC
constexpr const char16_t* kVisionClassBName = u"XuiScene";   // 0x82127A3C
constexpr const char* kShopBellCue = "XACT_CUE_MISC_SHOPBELL";  // 0x8215A7C8
constexpr uint32_t kVisionCharacter = 383;
constexpr uint32_t kVisionLights = 3;

constexpr float kShowTime = 5.0f;                             // 0x820E6E90
constexpr float kMirrorX = 639.0f;                            // 0x8216117C
constexpr float kPerWidth = std::bit_cast<float>(0x3ACCCCCDu);   // 0x82161178, 1 / 640
constexpr float kPerHeight = std::bit_cast<float>(0x3B088889u);  // 0x82161174, 1 / 480

constexpr int32_t kSceneStateActive = 1;
constexpr int32_t kSceneStateJournal = 18;

// The vision scene's two classes, found once (0x83D21708 and 0x83D21704).
void* gVisionClassA = nullptr;
void* gVisionClassB = nullptr;

// A timer counted down by the frame's seconds and held at zero.
void CountDown(float* timer, float delta) {
  if (*timer > 0.0f) {
    const float left = *timer - delta;
    *timer = left;
    if (!(left > 0.0f)) {
      *timer = 0.0f;
    }
  }
}

// The vision scene's object behind its handle, its two classes looked up the first time.
void* VisionSceneObject(int32_t handle) {
  void* obj = ui::uiHandleGetObject(handle);
  if (gVisionClassA == nullptr) {
    gVisionClassA = ui::uiFindClass(kVisionClassAName);
    gVisionClassB = ui::uiFindClass(kVisionClassBName);
  }
  return ui::uiObjectFromHandle(obj);
}

}  // namespace

// visionAcquireFrameBuffer(vision, buffers): under the buffers' lock, the oldest of the five frame buffers that is free,
// read or done and not being filled, marked reading with the camera's frame time; null when none is.
visionFrameBuffer_s* visionAcquireFrameBuffer(visionWorkspace_s* vision, visionFrameBuffers_s* buffers) {
  thread::threadSpinLockLock(&buffers->lock);
  uint64_t oldest = ~0ull;
  visionFrameBuffer_s* best = nullptr;
  for (visionFrameBuffer_s& buffer : buffers->buffers) {
    thread::threadSpinLockLock(&buffer.lock);
    const int32_t state = buffer.state;
    const bool usable = state == kFrameBufferFree || state == kFrameBufferRead || state == kFrameBufferDone;
    if (usable && buffer.busy == 0 && buffer.frameTime < oldest) {
      // The new oldest keeps its lock; the one before is let go.
      if (best != nullptr) {
        thread::threadSpinLockUnlock(&best->lock);
      }
      oldest = buffer.frameTime;
      best = &buffer;
    } else if (best != &buffer) {
      thread::threadSpinLockUnlock(&buffer.lock);
    }
  }
  if (best != nullptr) {
    best->state = kFrameBufferReading;
    best->frameTime = vision->frameTime;
    thread::threadSpinLockUnlock(&best->lock);
  }
  thread::threadSpinLockUnlock(&buffers->lock);
  return best;
}
DETIP_NATIVE(sub_8264FA00, visionAcquireFrameBuffer);

// visionBeginFrameRead(camera, read): the read's frame buffer's texels locked and the camera's video asked to read a
// frame into them. A read the camera started (pending) marks the read reading, 1; any other answer gives the buffer
// back marked done and forgets it, 0. Natively there is no camera, so the video always answers "device not connected";
// the game only starts reads once a camera is attached, which natively never happens.
uint32_t visionBeginFrameRead(visionCamera_s* camera, visionCameraRead_s* read) {
  uint32_t pitch = 0;
  uint8_t* texels = nullptr;
  db::dbTextureLockTexels(read->buffer->texture.get(), &pitch, &texels);
  if (platform::camera::VideoReadFrame(camera->video.get(), texels, pitch, &read->overlapped) == platform::kIoPending) {
    read->state = kReadReading;
    return 1;
  }
  visionFrameBuffer_s* buffer = read->buffer.get();
  thread::threadSpinLockLock(&buffer->lock);
  buffer->state = kFrameBufferDone;
  thread::threadSpinLockUnlock(&buffer->lock);
  read->buffer = nullptr;
  return 0;
}
DETIP_NATIVE(sub_8264FAE0, visionBeginFrameRead);

// visionFinishFrameRead(read): a frame read the camera finished: the frame's texture unlocked and its buffer marked
// read when the read succeeded, done when it failed; the read is free again.
uint32_t visionFinishFrameRead(visionCameraRead_s* read) {
  const uint32_t status = platform::OverlappedGetExtendedError(&read->overlapped);
  db::dbTextureUnlockTexels(read->buffer->texture.get());
  visionFrameBuffer_s* buffer = read->buffer.get();
  thread::threadSpinLockLock(&buffer->lock);
  if (status != 0) {
    buffer->state = kFrameBufferDone;
  } else {
    buffer->unknown_20 = 0;
    buffer->state = kFrameBufferRead;
  }
  thread::threadSpinLockUnlock(&buffer->lock);
  read->buffer = nullptr;
  read->state = kReadFree;
  return 1;
}
DETIP_NATIVE(sub_8264FBC0, visionFinishFrameRead);

// vcam_Initialize(vision, camera): the camera started (XCam initialised, its video made, two frame reads with their
// events) and the vision camera's view and projection matrices and 640 by 480 viewport set up.
void vcam_Initialize(visionWorkspace_s* vision, visionCamera_s* camera) {
  ml::mlQuat rotation{};
  ml::mlQuat conjugate{};
  ml::mlMtx44 rotationMtx{};
  ml::mlMtx44 translationMtx{};
  camera->state = kCameraStarting;
  platform::camera::Initialize();
  camera->video = platform::camera::CreateVideo();
  camera->configure = 1;
  for (visionCameraRead_s& read : camera->reads) {
    read.overlapped.event = platform::EventCreate();
    read.state = kReadFree;
    read.buffer = nullptr;
  }
  math::mathEulerToQuat(0u, kCameraEuler[0], kCameraEuler[1], kCameraEuler[2], &rotation);
  math::mathQuatConjugate(&rotation, &conjugate);
  d3dx::D3DXMatrixRotationQuaternion(&rotationMtx, &conjugate);
  const float x = -kCameraPosition[0];
  const float y = -kCameraPosition[1];
  const float z = -kCameraPosition[2];
  d3dx::D3DXMatrixTranslation(&translationMtx, x, y, z);
  visionCardReader_s* reader = &vision->reader;
  d3dx::D3DXMatrixMultiply(&reader->view, &translationMtx, &rotationMtx);
  ml::mlMtx44* projection = &reader->projection;
  ml::mlMtxPerspective(projection, kFovY, kAspect, 1.0f, kFarZ);
  d3dx::D3DXMatrixTranspose(projection, projection);
  reader->viewport[0] = 0;
  reader->viewport[1] = 0;
  reader->viewport[2] = 640;
  reader->viewport[3] = 480;
  camera->sceneHandle = -1;
}
DETIP_NATIVE(sub_8264FCA0, vcam_Initialize);

// visionCloseScene(camera): the vision scene played back from its transition and forgotten.
void visionCloseScene(visionCamera_s* camera) {
  if (camera->sceneHandle == -1) {
    return;
  }
  if (!ui::uiSystemIsReady()) {
    return;
  }
  ui::uiGameGetIngameAllsObj();
  void* scene = ui::uiHandleGetObject(camera->sceneHandle);
  if (scene != nullptr) {
    ui::uiSceneInterruptTransitions(scene);
    ui::uiScenePlayBackFromTransition(scene);
  }
  camera->sceneHandle = -1;
}
DETIP_NATIVE(sub_8264FDD8, visionCloseScene);

// visionSetLight(camera, light): the vision scene's light shown (2 to 4, the others hidden), with the vision
// character's line for 2 and 3 and the shop bell for 4.
void visionSetLight(visionCamera_s* camera, int32_t light) {
  const int32_t handle = camera->sceneHandle;
  if (handle == -1) {
    return;
  }
  if (!ui::uiSystemIsReady()) {
    return;
  }
  void* scene = VisionSceneObject(handle);
  for (uint32_t i = 0; i < kVisionLights; ++i) {
    ui::uiElementSetShow(ui::uiVisionSceneGetLight(scene, i), light == static_cast<int32_t>(i) + 2 ? 1u : 0u);
  }
  if (light == 2) {
    game::gameEventSendCharacterFromTable(kVisionCharacter, 254u, nullptr, ui::uiVisionSceneGetAllsObj(scene), nullptr, 1u);
    return;
  }
  if (light == 3) {
    game::gameEventSendCharacterFromTable(kVisionCharacter, 255u, nullptr, ui::uiVisionSceneGetAllsObj(scene), nullptr, 1u);
    return;
  }
  if (light != 4) {
    return;
  }
  const uint32_t token = audio::audioCueIdGetToken(kShopBellCue);
  const uint32_t cue = audio::audioPrepare2d(token, 0u);
  if (cue == 0) {
    return;
  }
  audio::audioCueSetVolume(cue, 1.0f);
  audio::audioCuePlayPrepared(cue);
}
DETIP_NATIVE(sub_8264FE58, visionSetLight);

// visionCameraTick(vision, camera): the camera's finished frame reads collected, then by the camera's state: running,
// while it stays attached and the player may use vision cards, a free frame buffer read into whenever fewer than two
// reads are out; starting, once attached, its video started and configured before it runs.
void visionCameraTick(visionWorkspace_s* vision, visionCamera_s* camera) {
  const uint32_t status = platform::camera::GetStatus();
  for (visionCameraRead_s& read : camera->reads) {
    if (read.state == kReadReading && read.overlapped.status != platform::kIoPending && visionFinishFrameRead(&read) != 0) {
      --camera->readsPending;
    }
  }
  const int32_t state = camera->state;
  if (state == kCameraStarting) {
    camera->active = 0;
    if (status != platform::camera::kStatusAttached) {
      return;
    }
    if (camera->configure == 0) {
      camera->state = kCameraRunning;
      return;
    }
    platform::camera::VideoStart(camera->video.get(), kCameraFrameSize, kCameraFramesPerSecond, 0u);
    platform::camera::SetView(1u, 0u, 0u);
    for (const auto& setting : kCameraSettings) {
      platform::camera::SetConfig(setting[0], setting[1]);
    }
    camera->configure = 0;
    return;
  }
  if (state != kCameraRunning) {
    return;
  }
  if (status != platform::camera::kStatusAttached) {
    camera->state = kCameraStarting;
    return;
  }
  camera->active = 1;
  player::playerInst_s* player = player::playerInstGetCurrentPlayer();
  if (supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatCanUseVisionCards, player) == 0) {
    return;
  }
  if (meVisionCanUseCards() == 0) {
    return;
  }
  if (camera->readsPending >= 2) {
    return;
  }
  visionFrameBuffer_s* buffer = visionAcquireFrameBuffer(vision, &vision->frameBuffers);
  if (buffer == nullptr) {
    return;
  }
  visionCameraRead_s* read = nullptr;
  for (visionCameraRead_s& candidate : camera->reads) {
    if (candidate.state == kReadFree) {
      read = &candidate;
      break;
    }
  }
  // Retail quirk: with neither read free the original stores the buffer at guest address 32 and starts a read there;
  // natively there is no read to start.
  if (read == nullptr) {
    return;
  }
  read->buffer = buffer;
  if (visionBeginFrameRead(camera, read) == 0) {
    return;
  }
  ++camera->readsPending;
}
DETIP_NATIVE(sub_8264FFB0, visionCameraTick);

// visionScaleToScreenMirrored(point, width, height): a camera frame point (640 by 480) scaled to a screen of the given
// size, mirrored left to right.
void visionScaleToScreenMirrored(mlVec2* point, uint32_t width, uint32_t height) {
  const float mirrored = kMirrorX - point->x;
  const float scaleX = FloatFromInt(width) * kPerWidth;
  const float scaleY = FloatFromInt(height) * kPerHeight;
  *point = {scaleX * mirrored, scaleY * point->y};
}
DETIP_NATIVE(sub_826501C0, visionScaleToScreenMirrored);

// visionTickScene(camera): the four highlight timers counted down; for each, the vision scene fades in and opens
// while the camera can read cards and a timer runs (holding it up for five seconds after), else fades out and closes.
// Then the light timer: when it runs out the scene's lights go off; and the timer at +236.
void visionTickScene(visionCamera_s* camera) {
  const float delta = gl::glTickerGetSecs();
  for (uint32_t i = 0; i < kHighlightTimers; ++i) {
    float* timer = &camera->highlightTimers[i * kHighlightTimerStride];
    CountDown(timer, delta);
    bool showing = false;
    if (meVisionCanUseCards() != 0 && *timer > 0.0f) {
      camera->showTimer = kShowTime;
      showing = true;
    } else {
      CountDown(&camera->showTimer, delta);
      showing = camera->showTimer > 0.0f;
    }
    if (showing) {
      // The fade moves toward 1 by at most twice the frame's seconds.
      const float step = delta * 2.0f;
      const float fade = camera->fade;
      const float gap = 1.0f - fade;
      const float clamped = std::min(std::max(-step, gap), step);
      camera->fade = clamped + fade;
      if (camera->sceneHandle != -1) {
        continue;
      }
      if (!ui::uiSystemIsReady()) {
        continue;
      }
      void* allsObj = ui::uiGameGetIngameAllsObj();
      camera->sceneHandle = ui::uiSceneOpen(kVisionSceneId, allsObj);
    } else {
      // The fade moves toward 0 by at most half the frame's seconds.
      const float step = delta * 0.5f;
      const float fade = camera->fade;
      const float gap = -fade;
      const float clamped = std::min(std::max(-step, gap), step);
      camera->fade = clamped + fade;
      visionCloseScene(camera);
    }
  }
  float* lights = &camera->lightTimer;
  if (*lights > 0.0f) {
    const float left = *lights - delta;
    *lights = left;
    if (!(left > 0.0f)) {
      *lights = 0.0f;
      const int32_t handle = camera->sceneHandle;
      if (handle != -1 && ui::uiSystemIsReady()) {
        void* scene = VisionSceneObject(handle);
        for (uint32_t light = 0; light < kVisionLights; ++light) {
          ui::uiElementSetShow(ui::uiVisionSceneGetLight(scene, light), 0u);
        }
      }
    }
  }
  CountDown(&camera->timer236, delta);
}
DETIP_NATIVE(sub_82650228, visionTickScene);

// visionCardReaderReleaseFrame(reader): the frame the reader read unlocked and its buffer marked done.
void visionCardReaderReleaseFrame(visionCardReader_s* reader) {
  db::dbTextureUnlockTexels(reader->frame->texture.get());
  visionFrameBuffer_s* buffer = reader->frame.get();
  thread::threadSpinLockLock(&buffer->lock);
  buffer->state = kFrameBufferDone;
  thread::threadSpinLockUnlock(&buffer->lock);
  reader->frame = nullptr;
}
DETIP_NATIVE(sub_826539E8, visionCardReaderReleaseFrame);

// meVisionCanUseCards(): whether the vision camera may read cards now: the current scene, found among the scene units,
// showing: in state 1 with no menu open in the current can do set and the cursor free to act, or in state 18; or any
// scene in states 36 to 47.
uint32_t meVisionCanUseCards() {
  app::appScene_s* scene = app::appSceneWorkspaceGetCurrentScene();
  if (scene == nullptr) {
    return 0;
  }
  for (uint32_t unit = 0; unit < kSceneUnits; ++unit) {
    if (app::appSceneWorkspaceGetUnitScene(unit) != scene) {
      continue;
    }
    const int32_t state = app::appSceneWorkspaceGetUnitType(unit);
    if (state == kSceneStateActive) {
      if (ui::uiGameCanDoGetMenuCount(ui::uiGameCanDoGetCurrentSet()) > 0) {
        return 0;
      }
      if (ui::uiGameCanDoCursorAction(0u) == 0) {
        return 0;
      }
    } else if (state != kSceneStateJournal) {
      return state > 35 && state < 48 ? 1u : 0u;
    }
    return app::appSceneGetShowing(scene) == 1 ? 1u : 0u;
  }
  return 0;
}
DETIP_NATIVE(sub_82653EE8, meVisionCanUseCards);

// The card reader's image access and its card to image mapping.
namespace {

constexpr float kProbeStep4 = 4.0f;        // 0x8216118C
constexpr float kProbeStep8 = 8.0f;        // 0x82152408
constexpr float kProbeStepMinus4 = -4.0f;  // 0x821611B8
constexpr float kProbeStepMinus8 = -8.0f;  // 0x821613D8

// YUV and RGB (BT.601 studio range).
constexpr float kLumaOffset = 16.0f;                                      // 0x8200843C
constexpr float kChromaOffset = 128.0f;                                   // 0x82161134
constexpr float kByteMax = 255.0f;                                        // 0x82161110
constexpr float kLumaScale = std::bit_cast<float>(0x3F94FDF4u);           // 0x8216165C, 1.164
constexpr float kBlueFromU = std::bit_cast<float>(0x400126E9u);           // 0x82161658, 2.018
constexpr float kRedFromV = std::bit_cast<float>(0x3FCC49BAu);            // 0x82161660, 1.596
constexpr double kGreenFromV = std::bit_cast<double>(0x3FEA04189374BC6Aull);  // 0x82161668, 0.813
constexpr float kGreenFromU = std::bit_cast<float>(0x3EC83127u);          // 0x82161670, 0.391
constexpr float kYFromR = std::bit_cast<float>(0x3E839581u);              // 0x82161678, 0.257
constexpr float kYFromB = std::bit_cast<float>(0x3DC8B439u);              // 0x8216167C, 0.098
constexpr float kVFromB = std::bit_cast<float>(0x3D916873u);              // 0x82161680, 0.071
constexpr float kChromaMain = std::bit_cast<float>(0x3EE0C49Cu);          // 0x82161684, 0.439
constexpr float kUFromG = std::bit_cast<float>(0x3E94FDF4u);              // 0x82161688, 0.291
constexpr float kYFromG = std::bit_cast<float>(0x3F010625u);              // 0x8216168C, 0.504
constexpr float kVFromG = std::bit_cast<float>(0x3EBC6A7Fu);              // 0x82161690, 0.368
constexpr float kUFromR = std::bit_cast<float>(0x3E178D50u);              // 0x82161694, 0.148

constexpr float kBisectEpsilon = std::bit_cast<float>(0x3727C5ACu);  // 0x821613DC, 1e-5
constexpr float kBehindCamera = std::bit_cast<float>(0xB727C5ACu);   // 0x821613D4, -1e-5: a projected depth above it is behind the camera
constexpr float kClipMin = -1.0f;                                    // 0x820F5ABC
constexpr float kImageCentreX = 320.0f;                              // 0x82161650
constexpr float kImageCentreY = 240.0f;                              // 0x82161464

// An image pixel's byte offset: (y * 640 + x) * 2.
uint32_t PixelOffset(int32_t x, int32_t y) {
  return (static_cast<uint32_t>(y) * kCameraFramePitch + static_cast<uint32_t>(x)) * 2;
}

int32_t PixelX(const mlVec2* position) {
  return ml::fpu::ConvertToInt32TowardZero(position->x);
}

int32_t PixelY(const mlVec2* position) {
  return ml::fpu::ConvertToInt32TowardZero(position->y);
}

// The fsel clamp of a colour channel to 0..255, then its low byte as the original stores it.
uint8_t ClampToByte(float value) {
  const float clamped = std::min(std::max(0.0f, value), kByteMax);
  return static_cast<uint8_t>(ml::fpu::ConvertToInt64TowardZero(clamped));
}

// a + (b - a) * t, clamped between a and b as the quad code does it.
float ClampedLerp(float a, float b, float t) {
  const float value = a + (b - a) * t;
  if (b > a) {
    if (value > b) {
      return b;
    }
    return std::max(value, a);
  }
  if (value < b) {
    return b;
  }
  return std::min(value, a);
}

mlVec2 ClampedLerp(const mlVec2& a, const mlVec2& b, float t) {
  return {ClampedLerp(a.x, b.x, t), ClampedLerp(a.y, b.y, t)};
}

// The side test of the quad inverse: which side of the line from a to b the target lies.
float SideOfLine(const mlVec2& a, const mlVec2& b, const mlVec2& target) {
  const float base = b.y * a.x - b.x * a.y;
  return (b.x - a.x) * target.y + base + (a.y - b.y) * target.x;
}

// The card reader's offset and zoom applied to a projected point: zoomed about the image centre, then offset.
void ZoomAndOffset(const visionCardReader_s* reader, float zoom, mlVec2* out) {
  const float x = (out->x - kImageCentreX) * zoom + kImageCentreX;
  const float y = (out->y - kImageCentreY) * zoom + kImageCentreY;
  *out = {x, y};
  *out = {x + reader->fit.offset.x, reader->fit.offset.y + y};
}

}  // namespace

// visionImageGetYuv(image, position, y, u, v): a pixel's luma and chroma. Retail quirk: on an odd pixel the chroma
// bytes are read from the pair after it.
void visionImageGetYuv(const visionImage_s* image, const mlVec2* position, uint8_t* y, uint8_t* u, uint8_t* v) {
  const int32_t x = PixelX(position);
  const int32_t row = PixelY(position);
  const uint8_t* pixel = image->pixels.get() + PixelOffset(x, row);
  *y = pixel[0];
  if ((x & 1) != 0) {
    *u = pixel[3];
    *v = pixel[1];
  } else {
    *u = pixel[1];
    *v = pixel[3];
  }
}
DETIP_NATIVE(sub_82652B80, visionImageGetYuv);

// visionImageGetChroma(image, position, u, v): a pixel's chroma, from its own pixel pair and the next pixel's.
void visionImageGetChroma(const visionImage_s* image, const mlVec2* position, uint8_t* u, uint8_t* v) {
  const uint8_t* pixels = image->pixels.get();
  const int32_t x = PixelX(position);
  if ((x & 1) != 0) {
    *u = pixels[PixelOffset(x + 1, PixelY(position)) + 1];
    *v = pixels[PixelOffset(PixelX(position), PixelY(position)) + 1];
  } else {
    *u = pixels[PixelOffset(x, PixelY(position)) + 1];
    *v = pixels[PixelOffset(PixelX(position) + 1, PixelY(position)) + 1];
  }
}
DETIP_NATIVE(sub_82652A80, visionImageGetChroma);

// visionImageSampleProbe4(image, origin, direction, luma, u, v): four samples along a direction from a point (at 8,
// 4, -4 and -8 steps, in that order), each sample's luma and chroma written where asked.
void visionImageSampleProbe4(const visionImage_s* image, const mlVec2* origin, const mlVec2* direction, uint8_t* luma, uint8_t* u, uint8_t* v) {
  const float dx = direction->x;
  const float ox = origin->x;
  mlVec2 points[4];
  points[1].x = dx * kProbeStep4 + ox;
  points[0].x = dx * kProbeStep8 + ox;
  const float dy = direction->y;
  const float oy = origin->y;
  points[1].y = dy * kProbeStep4 + oy;
  points[0].y = dy * kProbeStep8 + oy;
  points[2] = {dx * kProbeStepMinus4 + ox, dy * kProbeStepMinus4 + oy};
  points[3] = {dx * kProbeStepMinus8 + ox, dy * kProbeStepMinus8 + oy};
  for (uint32_t i = 0; i < 4; ++i) {
    const mlVec2* point = &points[i];
    if (luma != nullptr) {
      luma[i] = image->pixels[PixelOffset(PixelX(point), PixelY(point))];
    }
    if (u != nullptr && v != nullptr) {
      visionImageGetChroma(image, point, u + i, v + i);
    }
  }
}
DETIP_NATIVE(sub_82652960, visionImageSampleProbe4);

// visionImageGetRgb(image, position, red, green, blue): a pixel converted from YUV to RGB, each channel clamped to a
// byte.
void visionImageGetRgb(const visionImage_s* image, const mlVec2* position, uint8_t* red, uint8_t* green, uint8_t* blue) {
  uint8_t yByte = 0;
  uint8_t uByte = 0;
  uint8_t vByte = 0;
  visionImageGetYuv(image, position, &yByte, &uByte, &vByte);
  const float u = FloatFromInt(uByte);
  const float v = FloatFromInt(vByte);
  const float y = FloatFromInt(yByte);
  const float luma = (y - kLumaOffset) * kLumaScale;
  const float cu = u - kChromaOffset;
  const float cv = v - kChromaOffset;
  const float b = luma + cu * kBlueFromU;
  const float r = luma + cv * kRedFromV;
  const float g = static_cast<float>(luma - cu * kGreenFromU - cv * kGreenFromV);
  const uint8_t blueByte = ClampToByte(b);
  const uint8_t redByte = ClampToByte(r);
  const uint8_t greenByte = ClampToByte(g);
  *blue = blueByte;
  *red = redByte;
  *green = greenByte;
}
DETIP_NATIVE(sub_82652C00, visionImageGetRgb);

// visionRgbToYuv(red, green, blue, y, u, v): an RGB colour converted to YUV bytes.
void visionRgbToYuv(uint32_t red, uint32_t green, uint32_t blue, uint8_t* y, uint8_t* u, uint8_t* v) {
  const float g = FloatFromInt(green & 0xFF);
  const float r = FloatFromInt(red & 0xFF);
  const float b = FloatFromInt(blue & 0xFF);
  const float uSum = r * kUFromR + g * kUFromG;
  const float yPart = g * kYFromG + b * kYFromB;
  const float vPart = r * kChromaMain - g * kVFromG;
  const float uPart = b * kChromaMain - uSum;
  const float yValue = yPart + r * kYFromR;
  const float vValue = vPart - b * kVFromB;
  const uint8_t uOut = ClampToByte(uPart + kChromaOffset);
  const uint8_t yOut = ClampToByte(yValue + kLumaOffset);
  const uint8_t vOut = ClampToByte(vValue + kChromaOffset);
  *y = yOut;
  *u = uOut;
  *v = vOut;
}
DETIP_NATIVE(sub_82651F58, visionRgbToYuv);

// visionQuadBilerp(p0, p1, p2, p3, out, uv): the point at uv of the quad p0 p1 (v = 0) to p2 p3 (v = 1).
void visionQuadBilerp(const mlVec2* p0, const mlVec2* p1, const mlVec2* p2, const mlVec2* p3, mlVec2* out, const mlVec2* uv) {
  *out = ClampedLerp(ClampedLerp(*p0, *p2, uv->y), ClampedLerp(*p1, *p3, uv->y), uv->x);
}
DETIP_NATIVE(sub_82651C60, visionQuadBilerp);

// visionQuadInverseBilerp(p0, p1, p2, p3, target, uv): the uv of a point inside the quad, found by bisection: v first
// (which side of the line across the quad at v the point is), then u.
void visionQuadInverseBilerp(const mlVec2* p0, const mlVec2* p1, const mlVec2* p2, const mlVec2* p3, const mlVec2* target, mlVec2* uv) {
  float low = 0.0f;
  float high = 1.0f;
  float side = 0.0f;
  do {
    const float mid = (high + low) * 0.5f;
    uv->y = mid;
    side = SideOfLine(ClampedLerp(*p0, *p2, mid), ClampedLerp(*p1, *p3, mid), *target);
    if (side < 0.0f) {
      high = mid;
    } else if (side > 0.0f) {
      low = mid;
    }
  } while ((low < high - kBisectEpsilon || low > high + kBisectEpsilon) && side != 0.0f);
  low = 0.0f;
  high = 1.0f;
  do {
    const float mid = (high + low) * 0.5f;
    uv->x = mid;
    side = SideOfLine(ClampedLerp(*p2, *p3, mid), ClampedLerp(*p0, *p1, mid), *target);
    if (side < 0.0f) {
      high = mid;
    } else if (side > 0.0f) {
      low = mid;
    }
  } while ((low < high - kBisectEpsilon || low > high + kBisectEpsilon) && side != 0.0f);
}
DETIP_NATIVE(sub_826518A0, visionQuadInverseBilerp);

// visionCardReaderProjectToImage(reader, position, out, inFrame): a world point through the reader's view and
// projection to image pixels (y flipped), false when it lies behind the camera. *inFrame (when asked) says whether it
// falls inside the clip square.
uint32_t visionCardReaderProjectToImage(visionCardReader_s* reader, const mlVec* position, mlVec2* out, uint32_t* inFrame) {
  ml::mlVec4 point{position->x, position->y, position->z, 1.0f};
  ml::mlVec4 viewed{};
  ml::mlVec4Transform(&reader->view, &point, &viewed);
  if (viewed.z > kBehindCamera) {
    if (inFrame != nullptr) {
      *inFrame = 0;
    }
    return 0;
  }
  ml::mlVec4Transform(&reader->projection, &viewed, &point);
  float x = 0.0f;
  float y = 0.0f;
  const float w = point.w;
  if (w != 0.0f) {
    const float scale = 1.0f / w;
    x = scale * point.x;
    y = scale * point.y;
  }
  if (inFrame != nullptr) {
    *inFrame = !(x < kClipMin) && x < 1.0f && !(y < kClipMin) && y < 1.0f ? 1u : 0u;
  }
  const float width = FloatFromInt(reader->viewport[2]);
  out->x = ml::mlMap(x, kClipMin, 1.0f, 0.0f, width);
  const float height = FloatFromInt(reader->viewport[3]);
  const float mappedY = ml::mlMap(y, kClipMin, 1.0f, height, 0.0f);
  out->y = mappedY;
  out->x += FloatFromInt(reader->viewport[0]);
  out->y = FloatFromInt(reader->viewport[1]) + mappedY;
  return 1;
}
DETIP_NATIVE(sub_82654A50, visionCardReaderProjectToImage);

// visionCardReaderCardToImage(reader, point, out, warp): a card point (x, y on the card's plane) rotated by the card's
// pose and projected to the image, zoomed about the image centre and offset; with warp, moved through the quad
// correction from the measured corners to the fitted ones. The projection's result.
uint32_t visionCardReaderCardToImage(visionCardReader_s* reader, const mlVec2* point, mlVec2* out, uint32_t warp) {
  const mlVec local{point->x, 0.0f, point->y};
  mlVec rotated{};
  const float zoom = reader->fit.bestZoom;
  ml::mlVecRotateByRotMtx(&rotated, &reader->fit.best, &local);
  // The original hands the projection its own local as the in frame flag.
  uint32_t inFrame = 0;
  const uint32_t projected = visionCardReaderProjectToImage(reader, &rotated, out, &inFrame);
  if (projected == 0) {
    return projected;
  }
  ZoomAndOffset(reader, zoom, out);
  if (warp == 0) {
    return projected;
  }
  mlVec2 uv{};
  visionQuadInverseBilerp(&reader->markerPixels[0], &reader->markerPixels[1], &reader->markerPixels[3], &reader->markerPixels[2], out, &uv);
  visionQuadBilerp(&reader->sides[0].ends[0], &reader->sides[1].ends[0], &reader->sides[3].ends[0], &reader->sides[2].ends[0], out, &uv);
  return projected;
}
DETIP_NATIVE(sub_82651E58, visionCardReaderCardToImage);

// visionBorderTracerInit(image, start, unused, side, tracer, angle): a border tracer at a start point heading along an
// angle.
void visionBorderTracerInit(visionImage_s* image, const mlVec2* start, [[maybe_unused]] uint32_t unused, uint32_t side, visionBorderTracer_s* tracer, float angle) {
  tracer->angle = angle;
  tracer->side = side;
  tracer->stop = 0;
  ml::mlVec2FromAngle(&tracer->direction.x, angle, 1.0f);
  tracer->image = image;
  tracer->state = 0;
  tracer->position = *start;
  tracer->start = *start;
}
DETIP_NATIVE(sub_82652340, visionBorderTracerInit);

// The vision workspace's set up, the card read callback and the card code's net messages.
namespace {

constexpr float kCardRepeatDelay = 10.0f;  // 0x8210A9F4: the same card is not applied again sooner
constexpr uint32_t kStatVisionCardUsed = 9324;
constexpr uint32_t kCardCodeSize = 128;
constexpr uint32_t kCardRecordSize = 24;  // a record of the card read callback: a word, then the column text

constexpr float kColumnRectStep = std::bit_cast<float>(0x3FAB3334u);  // 0x82161D94: how far each column reader's rectangle moves left
constexpr const char* kVisionName = "VisionGlobal";  // 0x8215A848

constexpr uint32_t kMsgVisionCardCode = 473;    // to the host: a card code to apply
constexpr uint32_t kMsgVisionCardResult = 474;  // the host's reply
constexpr uint32_t kWaitingCodeSize = 256;

// The last card code applied (0x83EE3B90) and when (0x83E9CE70). Module globals natively.
char gLastCardCode[kCardCodeSize];
float gLastCardTime = 0.0f;

// The next column reader's rectangle (left, top, right, bottom), data of the original (0x82BA0D10) that every set up
// moves left.
float gColumnRect[4] = {std::bit_cast<float>(0x4204FEB9u), std::bit_cast<float>(0xC23E0000u), std::bit_cast<float>(0x4202DAE2u), std::bit_cast<float>(0x423E0000u)};

}  // namespace

// meVisionOnCardRead(records): the column texts the reader found joined into the card code and, unless it is the code
// applied less than ten seconds ago, applied for the signed in user's session; the card used stat set. True when
// applied.
uint32_t meVisionOnCardRead(const void* records) {
  char code[kCardCodeSize];
  if (meVisionCanUseCards() == 0) {
    return 0;
  }
  code[0] = 0;
  const uint8_t* record = static_cast<const uint8_t*>(records);
  for (uint32_t i = 0; i < 8; ++i) {
    int32_t lead = 0;
    std::memcpy(&lead, record, sizeof(lead));
    if (lead == 0) {
      break;
    }
    libcmt::strncat_s(code, kCardCodeSize, reinterpret_cast<const char*>(record + 4), kCardCodeSize - 1);
    record += kCardRecordSize;
  }
  if (std::strlen(code) == 0) {
    return 0;
  }
  const float now = app::appGetGameSeconds();
  if (gl::glStringCompare(code, gLastCardCode) == 0) {
    if (!(now > gLastCardTime + kCardRepeatDelay)) {
      return 0;
    }
  }
  const uint32_t user = ui::uiSystemGetSignedInUser();
  uint32_t key = 0xFFFFFFFFu;
  if (live::liveUserGroupIsUserSet(user) != 0) {
    key = live::liveUserGroupGetSessionKey(user, 0u);
  }
  if (ui::meVisionDecodeCardString(code, key) == 0) {
    return 0;
  }
  supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatVisionCardUsed);
  gLastCardTime = now;
  libcmt::strncpy_s(gLastCardCode, kCardCodeSize, code, kCardCodeSize - 1);
  return 1;
}
DETIP_NATIVE(sub_82653FF8, meVisionOnCardRead);

// VisionGlobal(vision): the vision workspace set up: the camera, the five camera frame buffers with their textures,
// the digit patterns, the eight column readers (each rectangle further left, which moves the shared rectangle on
// every set up), the card read callback, the overlay colours and the eight empty slots.
void VisionGlobal(visionWorkspace_s* vision) {
  vcam_Initialize(vision, &vision->camera);
  visionFrameBuffers_s* buffers = &vision->frameBuffers;
  buffers->lock.lockedThread = -1;
  thread::threadSpinLockLock(&buffers->lock);
  for (visionFrameBuffer_s& buffer : buffers->buffers) {
    buffer.lock.lockedThread = -1;
    thread::threadSpinLockLock(&buffer.lock);
    buffer.state = kFrameBufferFree;
    buffer.texture = db::dbTextureCreateDbTexture640x480();
    thread::threadSpinLockUnlock(&buffer.lock);
  }
  thread::threadSpinLockUnlock(&buffers->lock);
  visionInitDigitPatterns();
  visionCardReader_s* reader = &vision->reader;
  float left = gColumnRect[0];
  for (uint32_t n = 0; n < kColumnReaders; ++n) {
    // The original tests the callback's address, which is never null, before adding a reader.
    int32_t slot = 0;
    while (slot < static_cast<int32_t>(kColumnReaders) && reader->columns[slot].callback != nullptr) {
      ++slot;
    }
    // Retail quirk: with no free reader the original writes the entry one reader before the list; natively it is
    // dropped, and the rectangle still moves on.
    if (slot < static_cast<int32_t>(kColumnReaders)) {
      visionColumnReader_s* column = &reader->columns[slot];
      column->rect[0] = left;
      column->rect[1] = gColumnRect[1];
      column->rect[2] = gColumnRect[2];
      column->rect[3] = gColumnRect[3];
      column->callback = visionReadCardRecord;
      column->unknown_14 = 0;
      column->unknown_18 = 0;
    }
    left = gColumnRect[0] - kColumnRectStep;
    const float right = gColumnRect[2] - kColumnRectStep;
    gColumnRect[0] = left;
    gColumnRect[2] = right;
  }
  reader->onCardReadContext = nullptr;
  reader->onCardRead = meVisionOnCardRead;
  uint8_t* colours = reader->colours;
  visionRgbToYuv(255u, 255u, 255u, colours, colours + 1, colours + 2);
  visionRgbToYuv(0u, 0u, 0u, colours + 3, colours + 4, colours + 5);
  visionRgbToYuv(255u, 0u, 0u, colours + 6, colours + 7, colours + 8);
  reader->unknown_000 = 0;
  reader->unknown_DB8 = 1;
  reader->finder.centre = {kImageCentreX, kImageCentreY};
  vision->name = kVisionName;
  for (visionSlot_s& slot : vision->slots) {
    slot.unknown_00 = 0;
    slot.unknown_08 = 0;
    slot.unknown_10 = ~0ull;
    slot.unknown_18 = 0;
    slot.unknown_20 = 0;
    slot.unknown_5C = 0;
    slot.unknown_28 = 0;
  }
}
DETIP_NATIVE(sub_82654178, VisionGlobal);

// meVisionNetSendCardCode(code, cursor, player): a card code and the player it is for sent to the host (message 473);
// the scene cursor's marker waits for the reply when the cursor asks, and the code is kept until it comes.
void meVisionNetSendCardCode(const char* code, cursor::cursorInst_s* cursor, uint32_t player) {
  uint32_t bit = 0;
  uint8_t* buffer = GetDataBuffer(1u);
  net::netPackCommonStringTo(code, kWaitingCodeSize, buffer, &bit);
  const uint32_t value = static_cast<uint32_t>(static_cast<int32_t>(static_cast<int8_t>(player)));
  const uint32_t bits = bit;
  live::netPackInst_s* pack = net::netPackGetCommonIntPack();
  net::netPackInstCompressTo(pack, buffer, &value, 0u, bits);
  SendToHost(kMsgVisionCardCode, buffer, net::netPackInstGetFirstEntryBits(pack) + bits, kChannelGame);
  if (static_cast<uint32_t>(cursor::cursorInstGetWord8(cursor)) > 0) {
    cursor::cursorInst_s* sceneCursor = nullptr;
    app::appScene_s* scene = ActiveScene();
    if (scene != nullptr) {
      cursor::cursorMain_s* cursors = SceneCursors(scene);
      if (cursors != nullptr) {
        sceneCursor = cursor::cursorMainGetFirstCursor(cursors);
      }
    }
    // Retail quirk: without the scene's cursor the marker is read from guest address 224; natively nothing waits.
    if (sceneCursor != nullptr) {
      cursor::cursorMarkerSetWaitingForLiveReply(cursor::cursorInstGetMarker(sceneCursor), 1u, 0u);
    }
  }
  ReleaseDataBuffer(buffer);
  libcmt::strncpy_s(gWaitingCardCode, kWaitingCodeSize, code, kWaitingCodeSize - 1);
}
DETIP_NATIVE(sub_82654580, meVisionNetSendCardCode);

// meVisionNetSendCardResult(member, applied): the host's reply to a card code (message 474) sent to the session member
// it came from, when that member is connected.
void meVisionNetSendCardResult(uint32_t member, uint32_t applied) {
  uint8_t* buffer = GetDataBuffer(1u);
  const uint32_t value = applied != 0 ? 1u : 0u;
  live::netPackInst_s* pack = net::netPackGetPinataBoolPack();
  net::netPackInstCompressTo(pack, buffer, &value, 0u, 0u);
  const uint32_t bits = net::netPackInstGetFirstEntryBits(pack);
  live::liveSessionInst_s* session = SendingSession();
  if (session != nullptr) {
    const int32_t index = static_cast<int8_t>(member);
    if (index != -1 && live::liveSessionInstIsMemberConnected(session, static_cast<uint8_t>(member)) != 0) {
      void* address = live::liveSessionGroupGetAddress(live::liveSessionInstGetMembers(session), member);
      if (address != nullptr) {
        live::liveMsgsOutboxSendEx(0u, live::kSessionKeyCurrent, 1u, kMsgVisionCardResult, kChannelGame, nullptr, buffer, bits, address, 0u, 1u, 0u, 0u);
      }
    }
  }
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82654718, meVisionNetSendCardResult);

// meVisionNetSyncUnpack(handler, msg, offset): the card code messages received: a code (473) applied with its sender's
// session key, the host's reply (474) ending the wait for it.
uint32_t meVisionNetSyncUnpack([[maybe_unused]] uint32_t handler, live::liveMsg_s* msg, uint32_t offset) {
  uint8_t key = 0;
  uint32_t value = 0;
  char code[kWaitingCodeSize];
  net::netPackInstCompressFrom(live::liveMsgsInstGetHeaderPack(), msg, &value, 0u, offset);
  const uint32_t id = value & 0xFFFF;
  if (id == kMsgVisionCardCode) {
    value = 0;
    uint8_t* buffer = UnpackLiveMsg(msg, offset);
    net::netPackCommonStringFrom(code, kWaitingCodeSize, buffer, &value);
    net::netPackCommonCompressSessionKeyFrom(buffer, &key, value);
    ui::meVisionDecodeCardString(code, key);
    ReleaseDataBuffer(buffer);
    return 0;
  }
  if (id != kMsgVisionCardResult) {
    return 0;
  }
  uint8_t* buffer = UnpackLiveMsg(msg, offset);
  net::netPackPinataCompressBoolFrom(buffer, &value, 0u);
  // The original passes the reply on as an argument the function does not take.
  supportPinataLabelNetSyncExecuteOrignalOwners();
  ReleaseDataBuffer(buffer);
  return 0;
}
DETIP_NATIVE(sub_82654900, meVisionNetSyncUnpack);

// The card reader's edge search: rays stepped across the frame looking for the card's border (a sharp luma drop with
// the reference colours on either side), probes of a ray each way, angle sweeps of probes and the border tracer.
namespace {

constexpr float kRayStepScale = 0.125f;                              // 0x821611F4
constexpr float kRayStep = 8.0f;                                     // 0x82152408: a ray's step in pixels, and its margin from the frame's edge
constexpr float kRayStepBack = -8.0f;                                // 0x821613D8
constexpr float kColourTolerance = 32.0f;                            // 0x8210A9EC
constexpr float kFrameRight = 632.0f;                                // 0x8216169C
constexpr float kFrameBottom = 472.0f;                               // 0x82161698
constexpr float kQuarterTurn = std::bit_cast<float>(0x3FC90FDBu);    // 0x82161234, pi / 2
constexpr float kSideLength = 1000.0f;                               // 0x82161168: the length of a side's direction vector
constexpr double kRadiansPerTurn = std::bit_cast<double>(0x401921FB60000000ull);  // 0x821612B0, 2 pi
constexpr float kMinimumSweepStep = std::bit_cast<float>(0x3C8EFA35u);  // 0x821611E0, one degree
constexpr float kMinimumSideHits = 25.0f;                            // 0x8212D030
constexpr float kSweepStart = std::bit_cast<float>(0x3F490FDBu);     // 0x821613E4, pi / 4 before the side's normal
constexpr float kSweepEnd = std::bit_cast<float>(0x4016CBE4u);       // 0x821613E8, 3 pi / 4 after the tracer's angle
constexpr float kSweepStep = std::bit_cast<float>(0x3E32B8C2u);      // 0x821613E0, ten degrees
constexpr uint32_t kVisionCardMsgSide = 22;                         // the card reader's thread message: a side found
constexpr int32_t kDropThreshold = -32;

constexpr uint32_t kTracerDone = 12;  // the tracer ended on the reader's last side so far
constexpr uint32_t kTracerOther = 13;

// The reader's reference colours: the white and black of a card's border (YUV).
constexpr uint32_t kWhiteU = 1;
constexpr uint32_t kWhiteV = 2;
constexpr uint32_t kBlackU = 4;
constexpr uint32_t kBlackV = 5;

// Whether a chroma byte lies within the tolerance of the reference byte.
bool NearColour(uint8_t value, uint8_t reference, float tolerance) {
  const float ref = FloatFromInt(reference);
  const float v = FloatFromInt(value);
  if (v < ref - tolerance) {
    return false;
  }
  return !(v > ref + tolerance);
}

// An angle scaled to turns, less its nearest whole turn, back in radians: the fctid and double arithmetic of the
// original.
float WrapTurns(float turns, double radiansPerTurn) {
  const float whole = static_cast<float>(ml::fpu::ConvertToInt64(turns));
  return static_cast<float>((static_cast<double>(turns) - static_cast<double>(whole)) * radiansPerTurn);
}

}  // namespace

// visionEdgeRayInit(image, start, unused, backwards, ray, angle): a ray from a point along an angle (backwards from it
// when asked), its counters and histograms cleared.
void visionEdgeRayInit(visionImage_s* image, const mlVec2* start, [[maybe_unused]] uint32_t unused, uint32_t backwards, visionEdgeRay_s* ray, float angle) {
  float step = kRayStep;
  ray->distance = step;
  ray->image = image;
  ray->state = 0;
  ray->hits = 0;
  ray->misses = 0;
  ray->start = *start;
  if (backwards != 0) {
    step = kRayStepBack;
  }
  ml::mlVec2FromAngle(&ray->direction.x, angle, step);
  ml::mlVec2FromAngle(&ray->side.x, angle - kQuarterTurn, 1.0f);
  ray->binned = 0;
  for (uint32_t i = 0; i < kEdgeRayBins; ++i) {
    ray->firstBins[i] = 0;
    ray->secondBins[i] = 0;
  }
}
DETIP_NATIVE(sub_82651360, visionEdgeRayInit);

// visionEdgeRaySumBins(ray, misses, first, second): a finished ray's misses and both histograms added to the totals;
// its hits.
uint32_t visionEdgeRaySumBins(const visionEdgeRay_s* ray, uint32_t* misses, uint32_t* first, uint32_t* second) {
  *misses += ray->misses;
  uint32_t firstSum = 0;
  uint32_t secondSum = 0;
  for (uint32_t i = 0; i < kEdgeRayBins; ++i) {
    firstSum += ray->firstBins[i];
    secondSum += ray->secondBins[i];
  }
  *first += firstSum;
  *second += secondSum;
  return ray->hits;
}
DETIP_NATIVE(sub_82651428, visionEdgeRaySumBins);

// visionCardReaderSetSideEdge(reader, a, b, unused, score, count, limit, side, angle): when the sweep's count leaves
// room and the score beats the best so far, side `side` becomes the line through a at the angle, with b projected onto
// it as its point; the reader then has side + 1 sides. True when set.
uint32_t visionCardReaderSetSideEdge(visionCardReader_s* reader, const mlVec2* a, const mlVec2* b, [[maybe_unused]] uint32_t unused, int32_t score, int32_t count, int32_t limit, uint32_t side, float angle) {
  if (count > limit - 32) {
    return 0;
  }
  if (!(score > reader->bestScore)) {
    return 0;
  }
  mlVec2 direction{};
  ml::mlVec2FromAngle(&direction.x, angle, kSideLength);
  const float ax = a->x;
  const float endX = ax + direction.x;
  const float endY = a->y + direction.y;
  const float dx = b->x - ax;
  const float dy = b->y - a->y;
  float nx = endX - ax;
  float ny = endY - a->y;
  const float length = std::sqrt(nx * nx + ny * ny);
  if (length != 0.0f) {
    const float inverse = 1.0f / length;
    nx *= inverse;
    ny *= inverse;
  }
  const float along = nx * dx + ny * dy;
  visionCardSide_s* slot = &reader->sides[side];
  reader->bestScore = score;
  slot->point = {ax + nx * along, a->y + along * ny};
  slot->angle = angle;
  slot->score = score;
  reader->sideCount = static_cast<int32_t>(side + 1);
  return 1;
}
DETIP_NATIVE(sub_82650F30, visionCardReaderSetSideEdge);

// visionEdgeRayStep(reader, ray): one step along a ray: inside the frame, a sample that drops sharply in luma with the
// white then black reference chroma on either side is a hit (its chroma step binned), anything else a miss. The ray
// ends after 16 misses in a row, past 32 pixels when it is beyond the frame's centre or misses outnumber hits two to
// one. True once it has ended.
uint32_t visionEdgeRayStep(visionCardReader_s* reader, visionEdgeRay_s* ray) {
  const uint32_t state = ray->state;
  if (state < 1) {
    ray->state = 1;
    return 0;
  }
  if (state != 1) {
    return state == static_cast<uint32_t>(kEdgeRayDone) ? 1u : 0u;
  }
  uint8_t luma[4] = {};
  uint8_t u[4] = {};
  uint8_t v[4] = {};
  mlVec2 point{};
  const float scaled = ray->distance * kRayStepScale;
  const float x = ray->start.x + ray->direction.x * scaled;
  const float y = ray->start.y + ray->direction.y * scaled;
  point = {x, y};
  bool hit = false;
  if (x > kRayStep && x < kFrameRight && y > kRayStep && y < kFrameBottom) {
    visionImageSampleProbe4(ray->image.get(), &point, &ray->side, luma, u, v);
    const int32_t drop = static_cast<int32_t>(luma[1]) - static_cast<int32_t>(luma[2]);
    if (drop < kDropThreshold) {
      const uint8_t u1 = u[1];
      const uint8_t v1 = v[1];
      const uint8_t* colours = reader->colours;
      hit = NearColour(u1, colours[kBlackU], kColourTolerance) && NearColour(u[2], colours[kWhiteU], kColourTolerance) && NearColour(v1, colours[kBlackV], kColourTolerance) && NearColour(v[2], colours[kWhiteV], kColourTolerance);
      if (hit) {
        if (!(static_cast<int32_t>(v1) > static_cast<int32_t>(u1) + 16)) {
          const int32_t binned = ray->binned;
          uint32_t* bin = binned < static_cast<int32_t>(kEdgeRayBins) ? &ray->firstBins[binned] : &ray->secondBins[binned % 10];
          *bin = static_cast<uint32_t>(u1) - static_cast<uint32_t>(v1);
          ++ray->binned;
        }
        const uint32_t hits = ray->hits + 1;
        ray->missRun = 0;
        ray->hits = hits;
      }
    }
  }
  if (!hit) {
    ++ray->misses;
    ++ray->missRun;
  }
  const int32_t run = ray->missRun;
  const float distance = ray->distance + kRayStep;
  ray->distance = distance;
  if (run > 16) {
    ray->state = kEdgeRayDone;
    return 0;
  }
  if (!(std::fabs(distance) > kColourTolerance)) {
    return 0;
  }
  if (distance > kImageCentreX) {
    ray->state = kEdgeRayDone;
  }
  if (static_cast<int32_t>(ray->misses) > static_cast<int32_t>(ray->hits) * 2) {
    ray->state = kEdgeRayDone;
  }
  return 0;
}
DETIP_NATIVE(sub_82651048, visionEdgeRayStep);

// visionEdgeProbeStep(reader, probe): a probe casts its ray forward then backward from its point, each run to its end,
// adding up the hits, misses and the two histograms (swapped for the backward ray). True once both are done.
uint32_t visionEdgeProbeStep(visionCardReader_s* reader, visionEdgeProbe_s* probe) {
  visionEdgeRay_s* ray = &probe->ray;
  switch (probe->state) {
    case 0:
      probe->state = 2;
      return 0;
    case 2:
      visionEdgeRayInit(probe->image.get(), &probe->point, 0u, 0u, ray, probe->angle);
      probe->state = 4;
      return 0;
    case 3:
      visionEdgeRayInit(probe->image.get(), &probe->point, 0u, 1u, ray, probe->angle);
      probe->state = 5;
      return 0;
    case 4:
      while (visionEdgeRayStep(reader, ray) == 0) {
      }
      probe->hits = visionEdgeRaySumBins(ray, &probe->misses, &probe->firstSum, &probe->secondSum);
      probe->state = 3;
      return 0;
    case 5: {
      while (visionEdgeRayStep(reader, ray) == 0) {
      }
      const uint32_t hits = visionEdgeRaySumBins(ray, &probe->misses, &probe->secondSum, &probe->firstSum);
      const uint32_t total = hits + probe->hits;
      probe->state = 7;
      probe->hits = total;
      return 0;
    }
    case 7:
      return 1;
    default:
      return 0;
  }
}
DETIP_NATIVE(sub_82651500, visionEdgeProbeStep);

// visionEdgeAngleSweepStep(reader, sweep): a sweep of probes across a range of angles at its point; each probe's hits
// that beat the best keep its angle, and an angle with at least 25 hits sets the sweep's side. When the range is done it
// narrows around the best angle at half the step, down to a degree. True once finished.
uint32_t visionEdgeAngleSweepStep(visionCardReader_s* reader, visionAngleSweep_s* sweep) {
  visionEdgeProbe_s* probe = &sweep->probe;
  switch (sweep->state) {
    case 0:
      sweep->angle = sweep->start;
      sweep->state = 1;
      return 0;
    case 1: {
      const float angle = sweep->angle;
      if (angle < sweep->end) {
        probe->state = 0;
        probe->hits = 0;
        probe->misses = 0;
        probe->image = sweep->image;
        probe->firstSum = 0;
        probe->secondSum = 0;
        probe->point = sweep->point;
        probe->angle = angle;
        sweep->state = 6;
        return 0;
      }
      const float step = sweep->step;
      if (step > kMinimumSweepStep && sweep->bestHits != 0) {
        const float best = sweep->bestAngle;
        const float start = best - step;
        sweep->start = start;
        sweep->end = best + step;
        sweep->angle = start;
        sweep->step = step * 0.5f;
        return 0;
      }
      sweep->state = 7;
      return 0;
    }
    case 6: {
      while (visionEdgeProbeStep(reader, probe) == 0) {
      }
      const int32_t hits = static_cast<int32_t>(probe->hits);
      if (hits > sweep->bestHits) {
        const float turns = sweep->angle * ml::kInverseTwoPi;
        sweep->bestHits = hits;
        sweep->bestMisses = probe->misses;
        sweep->bestAngle = WrapTurns(turns, kRadiansPerTurn);
      }
      const float turns = sweep->angle * ml::kInverseTwoPi;
      if (!(FloatFromInt(hits) < kMinimumSideHits)) {
        const float angle = WrapTurns(turns, kRadiansPerTurn);
        if (visionCardReaderSetSideEdge(reader, &sweep->point, &sweep->lineStart, 0u, hits, static_cast<int32_t>(probe->firstSum), static_cast<int32_t>(probe->secondSum), sweep->side, angle) != 0) {
          sweep->found = 1;
        }
      }
      const float current = sweep->angle;
      sweep->state = 1;
      sweep->angle = sweep->step + current;
      return 0;
    }
    case 7:
      return 1;
    default:
      return 0;
  }
}
DETIP_NATIVE(sub_82651660, visionEdgeAngleSweepStep);

// visionBorderTracerStep(reader, tracer): the tracer walks from its start along its direction; where it crosses the
// card's border (a sharp luma drop) it sweeps angles from there to find the side's line, then walks on. Leaving the
// frame or finishing a sweep posts the side (thread message 22) when one was found; the tracer ends in state 12 when
// that was the reader's last side so far, else 13. True once ended.
uint32_t visionBorderTracerStep(visionCardReader_s* reader, visionBorderTracer_s* tracer) {
  visionAngleSweep_s* sweep = &tracer->sweep;
  // Only a finished walk (state 11) falls out of the switch, to post its side.
  switch (tracer->state) {
    case 0:
      tracer->state = 5;
      return 0;
    case 5: {
      uint8_t luma[4] = {};
      uint8_t u[4] = {};
      uint8_t v[4] = {};
      visionImageSampleProbe4(tracer->image.get(), &tracer->position, &tracer->direction, luma, u, v);
      const int32_t drop = static_cast<int32_t>(luma[1]) - static_cast<int32_t>(luma[2]);
      if (!(drop < kDropThreshold)) {
        tracer->state = 11;
        return 0;
      }
      sweep->state = 0;
      sweep->side = tracer->side;
      sweep->image = tracer->image.get();
      sweep->bestHits = 0;
      sweep->bestMisses = 0;
      sweep->bestAngle = kFloatMax;
      sweep->found = 0;
      sweep->start = tracer->angle + kQuarterTurn - kSweepStart;
      sweep->end = tracer->angle + kSweepEnd;
      sweep->step = kSweepStep;
      sweep->point = tracer->position;
      sweep->lineStart = tracer->start;
      tracer->state = 10;
      return 0;
    }
    case 10:
      while (visionEdgeAngleSweepStep(reader, sweep) == 0) {
      }
      tracer->state = 11;
      return 0;
    case 11: {
      mlVec2& at = tracer->position;
      at.x += tracer->direction.x;
      at.y += tracer->direction.y;
      if (tracer->stop != 1 && !(at.x < kRayStep) && at.x < kFrameRight && !(at.y < kRayStep) && !(at.y > kFrameBottom)) {
        tracer->state = 5;
        return 0;
      }
      break;
    }
    case 12:
    case 13:
      return 1;
    default:
      return 0;
  }
  const visionCardSide_s& found = reader->sides[tracer->side];
  if (found.score != 0) {
    thread::threadMsg_s* msg = nullptr;
    thread::threadMsgCreate(kVisionCardMsgSide, 0u, &msg);
    auto* payload = static_cast<visionCardSideMsg_s*>(thread::threadMsgGetPayload(msg));
    payload->point = found.point;
    payload->angle = found.angle;
    payload->score = found.score;
    payload->side = tracer->side;
    thread::threadMsgSend(msg);
  }
  tracer->state = tracer->side + 1 == static_cast<uint32_t>(reader->sideCount) ? kTracerDone : kTracerOther;
  return 0;
}
DETIP_NATIVE(sub_82652088, visionBorderTracerStep);

// The card's corners, outline and side refinement.
namespace {

constexpr uint32_t kSidePairs[4][2] = {{0, 1}, {1, 2}, {2, 3}, {3, 0}};  // 0x82BA0CF0: the pairs of neighbouring sides
constexpr float kImageWidth = 640.0f;     // 0x82161170
constexpr float kImageHeight = 480.0f;    // 0x8216116C
constexpr float kLineBack = -480.0f;      // 0x82161654: how far back along a side its line starts
constexpr float kOutlineBack = -100.0f;   // 0x8215C71C
constexpr float kOutlineAhead = 100.0f;   // 0x8215C72C
constexpr float kRefineOffset = 6.0f;     // 0x821319B0: how far out from the side its colour is sampled
constexpr float kGridStep = 5.0f;         // 0x820E6E90
constexpr float kGridTop = 1.5f;          // 0x820F5AA8
constexpr float kGridLeft = std::bit_cast<float>(0x41936873u);  // 0x82161858, 18.426
constexpr uint32_t kGridRows = 8;
constexpr uint32_t kGridColumns = 2;

// The card's four marker points (0x82BA0D20) and its four corners (0x82BA0CA0) in its own space: the same points.
constexpr float kCardHalfWidth = std::bit_cast<float>(0x420B6666u);   // 34.85
constexpr float kCardHalfHeight = std::bit_cast<float>(0x4248999Au);  // 50.15
constexpr mlVec kCardPoints[4] = {{-kCardHalfWidth, 0.0f, -kCardHalfHeight}, {kCardHalfWidth, 0.0f, -kCardHalfHeight}, {kCardHalfWidth, 0.0f, kCardHalfHeight}, {-kCardHalfWidth, 0.0f, kCardHalfHeight}};

// A point along a side's angle from the side's point: point + (cos, sin) * length.
void SideLinePoint(const visionCardReader_s* reader, uint32_t side, float length, mlVec2* out) {
  const float angle = reader->sides[side].angle;
  const float s = math::mathSin(angle);
  const float c = math::mathCos(angle);
  const visionCardSide_s& slot = reader->sides[side];
  *out = {slot.point.x + c * length, slot.point.y + s * length};
}

// Whether an image point lies inside the 640 by 480 frame.
bool InImage(float x, float y) {
  return !(x < 0.0f) && x < kImageWidth && !(y < 0.0f) && y < kImageHeight;
}

}  // namespace

// visionCardReaderFindCorners(reader): each pair of neighbouring sides' lines intersected into a corner; how many
// corners fall inside the frame.
uint32_t visionCardReaderFindCorners(visionCardReader_s* reader) {
  uint32_t inside = 0;
  for (uint32_t i = 0; i < 4; ++i) {
    mlVec2* corner = &reader->corners[i];
    mlVec2 aStart{};
    mlVec2 aEnd{};
    mlVec2 bStart{};
    mlVec2 bEnd{};
    const uint32_t a = kSidePairs[i][0];
    SideLinePoint(reader, a, kLineBack, &aStart);
    SideLinePoint(reader, a, kImageHeight, &aEnd);
    const uint32_t b = kSidePairs[i][1];
    SideLinePoint(reader, b, kLineBack, &bStart);
    SideLinePoint(reader, b, kImageHeight, &bEnd);
    if (!ml::mlLine2DIntersect(&aStart, &aEnd, &bStart, &bEnd, corner)) {
      continue;
    }
    if (InImage(corner->x, corner->y)) {
      ++inside;
    }
  }
  return inside;
}
DETIP_NATIVE(sub_82652D30, visionCardReaderFindCorners);

// visionCardReaderSampleGrid(reader): an 8 by 2 grid of card points mapped into the image and each pixel's colour read;
// the colours are not kept.
void visionCardReaderSampleGrid(visionCardReader_s* reader) {
  mlVec2 point{};
  mlVec2 pixel{};
  uint8_t red = 0;
  uint8_t green = 0;
  uint8_t blue = 0;
  for (int32_t row = 0; row < static_cast<int32_t>(kGridRows); ++row) {
    const float y = FloatFromInt(row) * kGridStep + kGridTop;
    for (int32_t column = 0; column < static_cast<int32_t>(kGridColumns); ++column) {
      point.y = y;
      point.x = FloatFromInt(column) * kGridStep + kGridLeft;
      visionCardReaderCardToImage(reader, &point, &pixel, 1u);
      visionImageGetRgb(&reader->frame->image, &pixel, &red, &green, &blue);
    }
  }
}
DETIP_NATIVE(sub_82652F38, visionCardReaderSampleGrid);

// visionCardReaderProjectMarkers(reader): the card's four marker points rotated by its pose, projected, zoomed and
// offset into the image (where projected); true when all four fall inside the frame.
uint32_t visionCardReaderProjectMarkers(visionCardReader_s* reader) {
  bool inside = true;
  for (uint32_t i = 0; i < 4; ++i) {
    mlVec2* out = &reader->markerPixels[i];
    const mlVec local{kCardPoints[i].x, 0.0f, kCardPoints[i].z};
    mlVec rotated;
    ml::mlVecRotateByRotMtx(&rotated, &reader->fit.best, &local);
    uint32_t inFrame = 0;
    if (visionCardReaderProjectToImage(reader, &rotated, out, &inFrame) != 0) {
      ZoomAndOffset(reader, reader->fit.bestZoom, out);
    }
    inside = inside && !(out->x < 0.0f) && out->x < kImageWidth && !(out->y < 0.0f) && out->y < kImageHeight;
  }
  return inside ? 1u : 0u;
}
DETIP_NATIVE(sub_826538B8, visionCardReaderProjectMarkers);

// visionCamUpdateCardOutline(outline): the shown sides' ends set a hundred pixels back and ahead along their angles,
// then each pair of neighbouring sides cut at their intersection when it lies inside the frame.
void visionCamUpdateCardOutline(visionCardOutline_s* outline) {
  for (visionCardOutlineSide_s& side : outline->sides) {
    if (!(side.shown > 0.0f)) {
      continue;
    }
    for (uint32_t end = 0; end < 2; ++end) {
      const float length = end == 0 ? kOutlineBack : kOutlineAhead;
      mlVec2* point = &side.ends[end];
      const float angle = side.angle;
      const float s = math::mathSin(angle);
      const float c = math::mathCos(angle);
      const float dx = c * length;
      const float dy = s * length;
      *point = {dx, dy};
      *point = {dx + side.point.x, dy + side.point.y};
    }
  }
  for (uint32_t i = 0; i < 4; ++i) {
    visionCardOutlineSide_s& a = outline->sides[i];
    visionCardOutlineSide_s& b = outline->sides[(i + 1) & 3];
    mlVec2 hit{};
    if (!ml::mlLine2DIntersect(&a.ends[0], &a.ends[1], &b.ends[0], &b.ends[1], &hit)) {
      continue;
    }
    const float x = hit.x;
    const float y = hit.y;
    if (!InImage(x, y)) {
      continue;
    }
    a.ends[1] = mlVec2{x, y};
    b.ends[0] = mlVec2{x, y};
  }
}
DETIP_NATIVE(sub_82650D48, visionCamUpdateCardOutline);

// visionCardReaderRefineSide(reader, side): a line of samples walked a pixel at a time between the side's two ends,
// six pixels out from it; the reddest sample (red over green plus red over blue, above 1) moves the side's point there.
// True when one did.
uint32_t visionCardReaderRefineSide(visionCardReader_s* reader, uint32_t side) {
  visionCardSide_s* slot = &reader->sides[side];
  mlVec2 sample{};
  const float dx = slot->ends[0].x - slot->ends[1].x;
  const float dy = slot->ends[0].y - slot->ends[1].y;
  const float angle = reader->sides[side].angle - kQuarterTurn;
  const float length = std::sqrt(dx * dx + dy * dy);
  ml::mlVec2FromAngle(&sample.x, angle, kRefineOffset);
  if (!(length > 0.0f)) {
    return 0;
  }
  const visionImage_s* image = &reader->frame->image;
  const mlVec2 offset = sample;
  mlVec2 bestPoint = offset;
  float best = 1.0f;
  float t = 0.0f;
  do {
    const mlVec2 along = ClampedLerp(slot->ends[0], slot->ends[1], t / length);
    sample = {offset.x + along.x, offset.y + along.y};
    uint8_t redByte = 0;
    uint8_t greenByte = 0;
    uint8_t blueByte = 0;
    visionImageGetRgb(image, &sample, &redByte, &greenByte, &blueByte);
    const float red = FloatFromInt(redByte);
    const float score = red / FloatFromInt(greenByte) + red / FloatFromInt(blueByte);
    if (score > best) {
      best = score;
      bestPoint = {sample.x - offset.x, sample.y - offset.y};
    }
    t += 1.0f;
  } while (t < length);
  if (!(best > 1.0f)) {
    return 0;
  }
  slot->point = bestPoint;
  return 1;
}
DETIP_NATIVE(sub_82653008, visionCardReaderRefineSide);

// The card reader's side finder: four border traces from the card's centre, each side starting from the last.
namespace {

constexpr uint32_t kFinderLost = 13;
constexpr uint32_t kFinderDone = 12;
constexpr float kSideStep = 64.0f;  // 0x821613F0: how far in from the first side the second trace starts

// The tracer started from the finder's start point along its angle for its side.
void StartTrace(visionCardReader_s* reader, visionSideFinder_s* finder, uint32_t state) {
  visionBorderTracerInit(finder->image.get(), &finder->start, 0u, finder->side, &finder->tracer, finder->angle);
  reader->bestScore = 0;
  finder->state = state;
}

// The tracer run to its end; whether it found its side.
bool RunTrace(visionCardReader_s* reader, visionSideFinder_s* finder) {
  while (visionBorderTracerStep(reader, &finder->tracer) == 0) {
  }
  return finder->tracer.state == kFinderDone;
}

// Whether a trace start lies at least the ray margin inside the frame.
bool InTraceBounds(const mlVec2& point) {
  return point.x > kRayStep && point.x < kFrameRight && point.y > kRayStep && point.y < kFrameBottom;
}

void LoseSide(visionCardReader_s* reader, visionSideFinder_s* finder, int32_t side) {
  finder->state = kFinderLost;
  reader->lostSide = side;
}

}  // namespace

// visionCardReaderFindSides(reader, finder): one step of the side finder: from the probe point (inside the frame) the
// first side is traced, then the opposite side from the first's midpoint, then the two others at right angles; the
// card's centre is the mean of the four side points. A lost side records which (1 to 4) and centres on the frame. True
// once the centre is set.
uint32_t visionCardReaderFindSides(visionCardReader_s* reader, visionSideFinder_s* finder) {
  switch (finder->state) {
    case 0:
      finder->state = 1;
      finder->probe = finder->centre;
      return 0;
    case 1: {
      const mlVec2& probe = finder->probe;
      if (!(probe.x > 0.0f) || !(probe.x < kImageWidth) || !(probe.y > 0.0f) || !(probe.y < kImageHeight)) {
        LoseSide(reader, finder, 1);
        return 0;
      }
      finder->side = 0;
      finder->start = finder->probe;
      StartTrace(reader, finder, 6);
      return 0;
    }
    case 2: {
      finder->side = 1;
      finder->angle = reader->sides[0].angle;
      const mlVec2& first = reader->sides[0].point;
      const mlVec2& third = reader->sides[2].point;
      finder->probe = {(first.x + third.x) * 0.5f, (first.y + third.y) * 0.5f};
      finder->start = finder->probe;
      if (!InTraceBounds(finder->start)) {
        LoseSide(reader, finder, 2);
        return 0;
      }
      StartTrace(reader, finder, 7);
      return 0;
    }
    case 3: {
      finder->side = 2;
      finder->angle = reader->sides[0].angle + kQuarterTurn;
      mlVec2 offset{};
      ml::mlVec2FromAngle(&offset.x, finder->angle, kSideStep);
      finder->start = {reader->sides[0].point.x + offset.x, reader->sides[0].point.y + offset.y};
      if (!InTraceBounds(finder->start)) {
        LoseSide(reader, finder, 3);
        return 0;
      }
      StartTrace(reader, finder, 8);
      return 0;
    }
    case 4: {
      finder->side = 3;
      finder->angle = reader->sides[1].angle + kQuarterTurn;
      finder->start = finder->probe;
      if (!InTraceBounds(finder->start)) {
        LoseSide(reader, finder, 4);
        return 0;
      }
      StartTrace(reader, finder, 9);
      return 0;
    }
    case 6:
      if (RunTrace(reader, finder)) {
        finder->lastAngle = finder->angle;
        finder->state = 3;
        return 0;
      }
      finder->state = kFinderLost;
      finder->lastAngle += kQuarterTurn;
      reader->lostSide = 1;
      return 0;
    case 7:
      if (!RunTrace(reader, finder)) {
        LoseSide(reader, finder, 2);
        return 0;
      }
      finder->state = 4;
      return 0;
    case 8:
      if (!RunTrace(reader, finder)) {
        LoseSide(reader, finder, 3);
        return 0;
      }
      finder->state = 2;
      return 0;
    case 9:
      if (!RunTrace(reader, finder)) {
        LoseSide(reader, finder, 4);
        return 0;
      }
      finder->centre = finder->probe;
      finder->state = kFinderDone;
      return 0;
    case kFinderDone: {
      // The centre: the four side points summed (x first, then y, side by side) and quartered.
      mlVec2* centre = &finder->centre;
      *centre = reader->sides[0].point;
      for (uint32_t side = 1; side < 4; ++side) {
        *centre = {centre->x + reader->sides[side].point.x, reader->sides[side].point.y + centre->y};
      }
      *centre = {centre->x * 0.25f, centre->y * 0.25f};
      return 1;
    }
    case kFinderLost:
      finder->centre = {kImageCentreX, kImageCentreY};
      return 1;
    default:
      return 0;
  }
}
DETIP_NATIVE(sub_826523A8, visionCardReaderFindSides);

// The card reader's side order and pose fit.
namespace {

constexpr float kNoCorner = std::bit_cast<float>(0x4CEB79A3u);  // 0x821617D4, 123456789: a side end no corner was placed on yet
constexpr float kEighthTurn = std::bit_cast<float>(0x3F490FDBu);  // 0x821613E4, pi / 4: the marker search's turn from a side's angle
constexpr float kMarkerSearchStart = -10.0f;  // 0x82BF7BFC (a shared data float): the marker search's first distance
constexpr float kMarkerSearchEnd = 10.0f;     // 0x8210A9F4

// Each corner's three others (0x82BF816C).
constexpr uint32_t kCornerPeers[4][3] = {{1, 2, 3}, {0, 2, 3}, {0, 1, 3}, {0, 1, 2}};
constexpr float kThird = std::bit_cast<float>(0x3EAA7EFAu);  // 0x8216164C, 0.333
constexpr float kMinZoom = 0.25f;                            // 0x8212F904
constexpr float kMaxZoom = 25.0f;                            // 0x8212D030

// What placing a corner on a side's end needs: the card's centre (the mean of the side points) and the turn wrapping.
struct CornerContext {
  float centreX;
  float centreY;
};

// The length of (dx, dy).
float VectorLength(float dx, float dy) {
  return std::sqrt(dx * dx + dy * dy);
}

// The angle of (dx, dy) about the card's centre; the centre itself is angle zero without asking atan2.
float AngleAboutCentre(float dx, float dy) {
  if (dx == 0.0f && dy == 0.0f) {
    return 0.0f;
  }
  return math::mathATan2(dy, dx);
}

// A corner placed on one of a side's two ends: the first when, seen from the card's centre, the corner's angle less
// the side point's (wrapped to within half a turn) is negative, else the second. False when that end holds a corner
// already.
bool PlaceCorner(visionCardReader_s* reader, uint32_t side, float cornerAngle, float x, float y, const CornerContext& context) {
  visionCardSide_s* slot = &reader->sides[side];
  const float pointAngle = AngleAboutCentre(slot->point.x - context.centreX, slot->point.y - context.centreY);
  const float turns = (cornerAngle - pointAngle) * ml::kInverseTwoPi;
  mlVec2* end = &slot->ends[WrapTurns(turns, kRadiansPerTurn) < 0.0f ? 0 : 1];
  if (!(end->x == kNoCorner)) {
    return false;
  }
  *end = {x, y};
  return true;
}

// The end of a pass of the rotation search: the step shrinks, each axis's range closes in to the reach either side of
// the best rotation (never past its old bounds), and the trial rotation restarts at the range's low corner.
void NarrowFit(visionPoseFit_s* fit, float step, float highX, float highY, float highZ) {
  const float reach = fit->narrow * step;
  fit->step = fit->stepShrink * step;
  // The higher of each low bound and the lower of each high bound.
  fit->low = {std::max(fit->best.p - reach, fit->low.x), std::max(fit->best.y - reach, fit->low.y), std::max(fit->best.r - reach, fit->low.z)};
  fit->high = {std::min(highX, fit->best.p + reach), std::min(highY, fit->best.y + reach), std::min(highZ, fit->best.r + reach)};
  fit->trial = {fit->low.x, fit->low.y, fit->low.z};
}

// One step of the rotation search: y advances by the step, carrying into x and then z at the top of their ranges; past
// the top of z the pass is done and the search narrows.
void StepFit(visionPoseFit_s* fit, float step) {
  const float highY = fit->high.y;
  const float y = fit->trial.y + step;
  fit->trial.y = y;
  if (!(y < highY)) {
    const float x = fit->trial.p + step;
    fit->trial.y = fit->low.y;
    fit->trial.p = x;
  }
  const float highX = fit->high.x;
  if (!(fit->trial.p < highX)) {
    const float z = step + fit->trial.r;
    fit->trial.p = fit->low.x;
    fit->trial.r = z;
  }
  const float highZ = fit->high.z;
  if (!(fit->trial.r < highZ)) {
    NarrowFit(fit, step, highX, highY, highZ);
  }
}

}  // namespace

// visionCardReaderOrderSides(reader): the four sides linked round the card from side 0, each next side the one whose
// line meets the current side's near its point; each meeting is a corner, placed on an end of both sides. Then the
// side with the reddest pixel near its first corner (the card's marked side) is rotated to the front of the side
// records. False when the sides do not close into a card or no side is marked.
uint32_t visionCardReaderOrderSides(visionCardReader_s* reader) {
  int32_t order[4];
  mlVec2 hit{};
  mlVec2 lineEnds[4];
  mlVec2 lineStarts[4];
  visionCardSide_s sides[4];
  for (uint32_t side = 0; side < 4; ++side) {
    SideLinePoint(reader, side, kLineBack, &lineStarts[side]);
    SideLinePoint(reader, side, kImageHeight, &lineEnds[side]);
    order[side] = -1;
  }

  // The ends cleared and the card's centre taken as the mean of the side points.
  order[0] = 0;
  float sumX = 0.0f;
  float sumY = 0.0f;
  for (visionCardSide_s& slot : reader->sides) {
    slot.ends[0].x = kNoCorner;
    slot.ends[1].x = kNoCorner;
    sumY += slot.point.y;
    sumX += slot.point.x;
  }
  const CornerContext context{sumX * 0.25f, sumY * 0.25f};

  // The walk: a next side whose line meets the current one's within the line's length of the current side's point, and
  // is not the side just come from.
  bool failed = false;
  int32_t count = 0;
  while (true) {
    const uint32_t current = static_cast<uint32_t>(order[count]);
    bool found = false;
    for (uint32_t next = 0; next < 4 && !found; ++next) {
      if (next == current) {
        continue;
      }
      if (!ml::mlLine2DIntersect(&lineStarts[current], &lineEnds[current], &lineStarts[next], &lineEnds[next], &hit)) {
        continue;
      }
      const mlVec2& start = lineStarts[current];
      const mlVec2& end = lineEnds[current];
      const visionCardSide_s& slot = reader->sides[current];
      const float x = hit.x;
      const float y = hit.y;
      const float lineLength = VectorLength(start.x - end.x, start.y - end.y);
      const float distance = VectorLength(x - slot.point.x, y - slot.point.y);
      if (!(distance < lineLength)) {
        continue;
      }
      if (count >= 1 && next == static_cast<uint32_t>(order[count - 1])) {
        continue;
      }
      if (count < 3) {
        order[count + 1] = static_cast<int32_t>(next);
      }
      const float angle = AngleAboutCentre(x - context.centreX, y - context.centreY);
      if (!PlaceCorner(reader, current, angle, x, y, context)) {
        failed = true;
      }
      if (!PlaceCorner(reader, next, angle, x, y, context)) {
        failed = true;
      }
      found = true;
      ++count;
    }
    if (failed || !found) {
      return 0;
    }
    if (count >= 4) {
      break;
    }
  }

  // Retail quirk: when the last side's line does not meet the first's, the sides stay in their found order and the
  // reader still reports success, without looking for the marked side.
  const uint32_t first = static_cast<uint32_t>(order[0]);
  const uint32_t last = static_cast<uint32_t>(order[3]);
  if (!ml::mlLine2DIntersect(&lineStarts[first], &lineEnds[first], &lineStarts[last], &lineEnds[last], &hit)) {
    return 1;
  }

  // The marked side: along a line an eighth turn off each side's angle through its first corner, from 10 pixels back to
  // 10 ahead every half pixel, the sample with the most red over green and blue (above 1) wins.
  float best = 1.0f;
  int32_t marked = -1;
  std::memcpy(sides, reader->sides, sizeof(sides));
  for (uint32_t side = 0; side < 4; ++side) {
    const visionCardSide_s& slot = reader->sides[side];
    float along = kMarkerSearchStart;
    do {
      const float angle = slot.angle + kEighthTurn;
      const float s = math::mathSin(angle);
      const float c = math::mathCos(angle);
      const float x = c * along + slot.ends[0].x;
      const float y = slot.ends[0].y + s * along;
      hit = {x, y};
      if (InImage(x, y)) {
        uint8_t red = 0;
        uint8_t green = 0;
        uint8_t blue = 0;
        visionImageGetRgb(&reader->frame->image, &hit, &red, &green, &blue);
        const float score = FloatFromInt(static_cast<int32_t>(red) * 2 - static_cast<int32_t>(green) - static_cast<int32_t>(blue));
        if (score > best) {
          best = score;
          marked = static_cast<int32_t>(side);
        }
      }
      along += 0.5f;
    } while (along < kMarkerSearchEnd);
  }
  if (marked == -1) {
    return 0;
  }

  // The walk rotated to start at the marked side (the first place it appears), and the side records copied in that
  // order.
  int32_t walked[4];
  std::memcpy(walked, order, sizeof(walked));
  for (uint32_t shift = 0; shift < 4; ++shift) {
    if (walked[shift] != marked) {
      continue;
    }
    if (shift != 0) {
      for (uint32_t i = 0; i < 4; ++i) {
        order[i] = walked[(i + shift) & 3];
      }
    }
    break;
  }
  for (uint32_t i = 0; i < 4; ++i) {
    visionCardSide_s* target = &reader->sides[i];
    const visionCardSide_s* source = &sides[order[i]];
    if (target != source) {
      *target = *source;
    }
  }
  return 1;
}
DETIP_NATIVE(sub_82653238, visionCardReaderOrderSides);

// visionCardReaderFitPose(reader, fit): one step of the pose search: the card's corners rotated by the next trial
// rotation, projected, zoomed by the ratio of the found corners' diagonals to the projected ones and offset onto the
// found corners' centre; a trial whose corners all project, with no corner's error over twice the mean of the other
// three's, and the smallest summed error so far becomes the reader's pose. True once the step has shrunk to its end.
uint32_t visionCardReaderFitPose(visionCardReader_s* reader, visionPoseFit_s* fit) {
  uint32_t inFrame = 0;
  float errors[4] = {};
  mlVec2 points[4] = {};
  mlVec rotated[4] = {};
  float total = 0.0f;
  if (fit->state == 0) {
    // The first step: the offset starts as the found corners' centre less the image's.
    fit->state = 1;
    fit->offset = {total, total};
    for (const visionCardSide_s& side : reader->sides) {
      fit->offset = {fit->offset.x + side.ends[0].x, side.ends[0].y + fit->offset.y};
    }
    fit->offset = {fit->offset.x * 0.25f, fit->offset.y * 0.25f};
    fit->offset = {fit->offset.x - kImageCentreX, fit->offset.y - kImageCentreY};
  }
  const float step = fit->step;
  if (step < fit->minStep) {
    return 1;
  }
  StepFit(fit, step);

  // The corners under the trial rotation, projected and offset; once one fails to project the rest stay as projected.
  bool failed = false;
  for (uint32_t i = 0; i < 4; ++i) {
    ml::mlVecRotateByRotMtx(&rotated[i], &fit->trial, &kCardPoints[i]);
    if (visionCardReaderProjectToImage(reader, &rotated[i], &points[i], &inFrame) == 0) {
      failed = true;
    }
    if (!failed) {
      points[i].x += fit->offset.x;
      points[i].y += fit->offset.y;
    }
  }

  // The zoom: the mean ratio of the found corners' diagonals (0 to 2, 1 to 3) to the projected ones.
  const visionCardSide_s* corners = reader->sides;
  const float projected02 = VectorLength(points[0].x - points[2].x, points[0].y - points[2].y);
  const float projected13 = VectorLength(points[1].x - points[3].x, points[1].y - points[3].y);
  const float found02 = VectorLength(corners[0].ends[0].x - corners[2].ends[0].x, corners[0].ends[0].y - corners[2].ends[0].y);
  const float found13 = VectorLength(corners[1].ends[0].x - corners[3].ends[0].x, corners[1].ends[0].y - corners[3].ends[0].y);
  const float zoom = (found02 / projected02 + found13 / projected13) * 0.5f;
  if (zoom < kMinZoom || !(zoom < kMaxZoom) || failed) {
    return 0;
  }

  // Each corner projected again, zoomed about the image centre and offset, and its distance from its found corner.
  for (uint32_t i = 0; i < 4; ++i) {
    ml::mlVecRotateByRotMtx(&rotated[i], &fit->trial, &kCardPoints[i]);
    if (visionCardReaderProjectToImage(reader, &rotated[i], &points[i], &inFrame) == 0) {
      failed = true;
    }
    if (failed) {
      continue;
    }
    const mlVec2& corner = corners[i].ends[0];
    const float x = fit->offset.x + (zoom * (points[i].x - kImageCentreX) + kImageCentreX);
    const float y = fit->offset.y + ((points[i].y - kImageCentreY) * zoom + kImageCentreY);
    points[i] = {x, y};
    const float error = VectorLength(x - corner.x, y - corner.y);
    errors[i] = error;
    total += error;
  }

  // No corner's error may pass twice the mean of the other three's. The original adds the first corner's peers in the
  // table's order and the others' last to first.
  for (uint32_t i = 0; i < 4; ++i) {
    const uint32_t* peers = kCornerPeers[i];
    const uint32_t outer = i == 0 ? 0u : 2u;
    const float peerSum = (errors[peers[outer]] + errors[peers[1]]) + errors[peers[2 - outer]];
    if (errors[i] > peerSum * kThird * 2.0f) {
      failed = true;
    }
  }
  if (failed || !(total < fit->bestError)) {
    return 0;
  }
  const float bestX = fit->trial.p;
  fit->bestError = total;
  fit->bestZoom = zoom;
  fit->best.p = bestX;
  fit->best.y = fit->trial.y;
  fit->best.r = fit->trial.r;
  for (uint32_t i = 0; i < 4; ++i) {
    fit->cornerErrors[i] = errors[i];
  }
  return 0;
}
DETIP_NATIVE(sub_82654C08, visionCardReaderFitPose);

}  // namespace detip::native::support
