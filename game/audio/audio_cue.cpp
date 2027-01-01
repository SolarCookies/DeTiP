// audio_cue, native (stage 1 game/audio/audio_cue.cpp): audio cue ids and asset ids: formatting a cue name, hashing it
// to the token the sound engine knows it by, and serialising an asset id as its number and as its text.

#include <array>
#include <cstdarg>
#include <cstdio>
#include <cstring>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/audio/audio.h"
#include "game/serialise/serialise.h"

namespace detip::native::audio {

namespace {

constexpr const char* kCuePrefix = "XACT_CUE_";         // 0x82113EB4
constexpr uint32_t kCuePrefixLength = 9;
constexpr const char* kBankPrefix = "XACT_SOUNDBANK_";  // 0x82113EC0
constexpr uint32_t kBankPrefixLength = 15;

constexpr uint32_t kAssetIdSize = 8;      // an assetId_s is a 64 bit hash
constexpr uint32_t kAssetIdTextSize = 128;  // the text form of an asset id

// The CRC32 table the tokens are hashed with (0x82109BF0): the standard reflected table.
constexpr std::array<uint32_t, 256> kCrc32Table = [] {
  std::array<uint32_t, 256> table{};
  for (uint32_t i = 0; i < 256; ++i) {
    uint32_t value = i;
    for (int bit = 0; bit < 8; ++bit) {
      value = (value & 1) != 0 ? (value >> 1) ^ 0xEDB88320u : value >> 1;
    }
    table[i] = value;
  }
  return table;
}();

// The 256 words of the XEX just below the table (0x821097F0): a character above 0x7F is sign extended before it picks
// its entry, so it reads one of these instead, as the original does with its 32 bit index.
constexpr std::array<uint32_t, 256> kBelowCrc32Table = {
    0x00001B62, 0x82117CD8, 0x00000010, 0x00001B63, 0x82117CB8, 0x00000008, 0x00001B64, 0x82117C94,
    0x00000010, 0x00001B65, 0x82117C78, 0x00000008, 0x00001B66, 0x82117C58, 0x00000010, 0x00001B67,
    0x82117C3C, 0x00000008, 0x00001B68, 0x82117C1C, 0x00000010, 0x00001B69, 0x82117BFC, 0x00000010,
    0x00001B6A, 0x82117BD8, 0x00000010, 0x00001B6B, 0x82117BB4, 0x00000008, 0x00001B6C, 0x82117B98,
    0x00000038, 0x00001B6D, 0x82117B84, 0x00000008, 0x00001B6E, 0x82117B68, 0x00000010, 0x00001B6F,
    0x82117B48, 0x00000020, 0x00001B70, 0x82117B24, 0x00000010, 0x00001B71, 0x82117B00, 0x00000008,
    0x00001B72, 0x82117AE8, 0x00000008, 0x00001B73, 0x82117AD0, 0x00000038, 0x00001B74, 0x82117AAC,
    0x00000048, 0x00001B75, 0x82117A8C, 0x00000028, 0x00001B76, 0x82117A64, 0x00000020, 0x00001B77,
    0x82117A40, 0x00000018, 0x00001B78, 0x82117A20, 0x00000028, 0x00001B79, 0x82117A00, 0x00000098,
    0x00001B7A, 0x821179E4, 0x00000010, 0x00001B7B, 0x821179C0, 0x00000018, 0x00001B7C, 0x8211799C,
    0x00000028, 0x00001B7D, 0x82117978, 0x00000028, 0x00001F41, 0x82117954, 0x00000008, 0x00001F42,
    0x82117934, 0x00000008, 0x00001F43, 0x82117910, 0x00000018, 0x00001F44, 0x821178EC, 0x00000018,
    0x00001F45, 0x821178C8, 0x00000018, 0x00001F46, 0x821178A4, 0x00000018, 0x00001F47, 0x82117880,
    0x00000020, 0x00001F48, 0x82117858, 0x00000028, 0x00001F49, 0x82117838, 0x00000020, 0x00001F4A,
    0x82117818, 0x00000010, 0x00001F4B, 0x821177F8, 0x00000010, 0x00001F4C, 0x821177D4, 0x00000010,
    0x00001F4D, 0x821177B8, 0x00000010, 0x00001F4E, 0x8211779C, 0x00000010, 0x00001F4F, 0x82117780,
    0x00000068, 0x00001F50, 0x82117760, 0x00000008, 0x00001F51, 0x82117748, 0x00000098, 0x00001F52,
    0x82117728, 0x00000010, 0x00001F53, 0x8211770C, 0x00000010, 0x00001F54, 0x821176F0, 0x00000010,
    0x00001F55, 0x821176D4, 0x00000108, 0x00001F56, 0x821176BC, 0x00000010, 0x00001F57, 0x82117694,
    0x00000018, 0x00001F58, 0x82117674, 0x00000078, 0x00001F59, 0x82117658, 0x00000010, 0x00001F5A,
    0x8211763C, 0x00000010, 0x00001F5B, 0x82117618, 0x00000010, 0x41200000, 0x40B00000, 0x42200000,
    0x41180000, 0x41200000, 0x3F000000, 0x42200000, 0x3FC00000, 0x41200000, 0xBE322D0E, 0x42200000,
    0xBE178D50, 0x41200000, 0x41580000, 0x42200000, 0x41CC0000, 0x41200000, 0x40600000, 0x42200000,
    0x41000000, 0x41200000, 0xBE3851EC, 0x42200000, 0xBE4CCCCD, 0x3E800000, 0x41200000, 0x41680000,
    0x40900000, 0xBE428F5C, 0x42C80000, 0x41B00000, 0x40A00000, 0xBE428F5C, 0x3F4CCCCD, 0x3F051EB8,
    0x3D4CCCCD, 0x3E99999A, 0x40800000, 0x40C00000, 0x41100000, 0x40400000, 0x3F000000, 0x3D4CCCCD,
    0x42700000, 0x42960000, 0x43200000, 0x42480000, 0x43C80000, 0x40A00000, 0x44200000, 0x44BB8000,
    0x3FCCCCCD, 0x3F000000, 0x3F266666, 0x00000000, 0x3E99999A, 0x41A00000, 0x3F19999A, 0x42340000,
    0x40A00000, 0x00000002, 0x41A00000, 0x3E99999A, 0x3E99999A, 0x3F19999A, 0x41000000, 0x00000001,
    0x00000000, 0x3FC90FDB, 0x40490FDB, 0xBFC90FDB, 0x3ECCCCCD, 0x41400000, 0x00000000, 0x82115CAC,
    0x00000001, 0x82115C8C, 0x00000002, 0x82115C70, 0x00000003, 0x82115C4C, 0x00000004, 0x82115C30,
    0x00000005, 0x82115C14, 0x00000006, 0x82115BF0, 0x00000007, 0x82115BD4, 0x00000000, 0x3F800000,
};

}  // namespace

// assetId_Serialise(stream, aid): the asset id's 64 bit value. Returns 1.
int32_t assetId_Serialise(serialise::serialiseStream_s* stream, uint8_t* aid) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, kAssetIdSize);
  uint64_t value = asset::LoadAid(aid);
  serialise::RWInt64(stream, &value, "value");
  asset::StoreAid(aid, value);
  return 1;
}
DETIP_NATIVE(sub_821D1AB8, assetId_Serialise);

// audioCueIdPrintf(cueId, format, ...): the cue name formatted into cueId (128 bytes, at most 127 characters), then in
// upper case. What _vsnprintf_s gives: the characters written, -1 when the name was cut short.
int32_t audioCueIdPrintf(char* cueId, const char* format, ...) {
  va_list arguments;
  va_start(arguments, format);
  int32_t written = std::vsnprintf(cueId, kCueIdSize, format, arguments);
  va_end(arguments);
  if (written > static_cast<int32_t>(kCueIdSize - 1)) {
    written = -1;
  }
  for (char* p = cueId; *p != 0; ++p) {
    const signed char c = static_cast<signed char>(*p);
    if (c >= 'a' && c <= 'z') {
      *p = static_cast<char>(c - 32);
    }
  }
  return written;
}
DETIP_NATIVE(sub_821D9C38, audioCueIdPrintf);

// audioCueIdGetToken(cueId): the token of a cue name, a CRC32 (not inverted at the end) of the name after an
// "XACT_CUE_" or "XACT_SOUNDBANK_" prefix; -1 for an empty name. Retail quirk: each character is sign extended before
// it picks the table entry, so a character above 0x7F reads a word of the 256 below the table.
uint32_t audioCueIdGetToken(const char* cueId) {
  const char* name = cueId + kCuePrefixLength;
  if (std::strncmp(cueId, kCuePrefix, kCuePrefixLength) != 0) {
    name = cueId + kBankPrefixLength;
    if (std::strncmp(cueId, kBankPrefix, kBankPrefixLength) != 0) {
      name = cueId;
    }
  }
  uint32_t token = 0xFFFFFFFFu;
  for (const char* p = name; *p != 0; ++p) {
    const uint32_t index = (token & 0xFF) ^ static_cast<uint32_t>(static_cast<int32_t>(static_cast<signed char>(*p)));
    const uint32_t entry = index < 256 ? kCrc32Table[index] : kBelowCrc32Table[index & 0xFF];
    token = entry ^ (token >> 8);
  }
  return token;
}
DETIP_NATIVE(sub_821D9CD8, audioCueIdGetToken);

// assetId_Serialise of the text form (IDA: rex_assetId_Serialise): the id's 128 character text. Returns 1.
int32_t assetIdText_Serialise(serialise::serialiseStream_s* stream, char* text) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, kAssetIdTextSize);
  serialise::serialiseStreamRW_StringX(stream, text, "text", kAssetIdTextSize);
  return 1;
}
DETIP_NATIVE(sub_821D9D90, assetIdText_Serialise);

}  // namespace detip::native::audio
