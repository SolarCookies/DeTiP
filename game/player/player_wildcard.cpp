// player_wildcard, native: a player's wildcards (stage 1 game/player/player_wildcard.cpp): which species may come as
// wildcards (picked once per profile from a seed of the signed in user's id), and the wildcard cards the player holds,
// with their serialisers.

#include "core/native.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/player/player.h"
#include "game/player/player_pending.h"
#include "game/serialise/serialise.h"
#include "game/support/support_pinata_msg.h"
#include "game/tags/tags.h"
#include "platform/platform_online.h"

namespace detip::native::player {

using serialise::serialiseStream_s;

namespace {

// The first tag that can be a wildcard.
constexpr int32_t kFirstWildcardTag = 3;

constexpr uint32_t kFnvPrime = 16777619u;

constexpr uint32_t kNodeCard = 0xFFFFB3E4u;  // -19484 as the original passes it

}  // namespace

// meSelectFixedWildcards(flags): each species from tag 3 on gets a fixed wildcard flag (a word each from the first
// usable tag on) from the thread's random numbers, seeded with the low word of the signed in user's id, or, without
// one, of the time since the game started. The original asks XUserGetSigninInfo for the user's offline id, so the flags
// stay the profile's whether it plays signed in to Live or on System Link: the platform's offline XUID stands for it.
void meSelectFixedWildcards(playerProfileWildcards_s* flags) {
  uint64_t seedSource = 0;
  const int32_t user = live::liveGetLocalUserGroup();
  if (user != -1) {
    seedSource = platform::online::GetOfflineXuid(static_cast<uint32_t>(user));
  }
  uint32_t* seed = ml::mlRndGetGlobalPtr();
  uint64_t source = seedSource;
  if (static_cast<uint32_t>(source) == 0) {
    source = platform::QueryPerformanceCounter() - platform::StartupPerformanceCounter();
  }
  *seed = static_cast<uint32_t>(source);
  for (int32_t tag = kFirstWildcardTag; tag < support::supportPinataTagClassifyGetLastTag(0); ++tag) {
    const int32_t index = tag - support::supportPinataTagClassifyGetFirstUsableTag(0);
    uint32_t* stepped = ml::mlRndGetGlobalPtr();
    const uint32_t next = *stepped * ml::rnd::kMultiplier + ml::rnd::kIncrement;
    *stepped = next;
    flags->flags[index] = static_cast<int32_t>(next) > 0 ? 1u : 0u;
  }
}
DETIP_NATIVE(sub_82533F50, meSelectFixedWildcards);

// playerWildcardFixedForModTag(tag), native only: the fixed wildcard flag of a mod's species, 1 for about half of them,
// from the signed in user's offline id and the tag's key. The profile's flags hold the game's tags only; a mod's come
// from no draw of the random numbers, so having mods changes nothing else, and stay the same whatever mods there are.
uint32_t playerWildcardFixedForModTag(int32_t tag) {
  const int32_t user = live::liveGetLocalUserGroup();
  uint32_t hash = user != -1 ? static_cast<uint32_t>(platform::online::GetOfflineXuid(static_cast<uint32_t>(user))) : 0u;
  for (const char c : tags::Info(tag).key) {
    hash = (hash ^ static_cast<uint8_t>(c)) * kFnvPrime;
  }
  return hash >> 31;
}

// playerWildcardCard_Serialise(stream, card) (name proposed): the expiry time, the 65 bytes of the hex string in a
// serialising loop, and whether it is counted. Returns 1.
int32_t playerWildcardCard_Serialise(serialiseStream_s* stream, playerWildcardCard_s* card) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(playerWildcardCard_s));
  serialise::RWFloat(stream, &card->expirePinataTimeInSecs, "expirePinataTimeInSecs");
  stream->isSerialisingLoop = 1;
  for (uint32_t index = 0; index < kWildcardHexBytes; ++index) {
    serialise::RWByte(stream, reinterpret_cast<uint8_t*>(&card->hexString[index]), "hexString");
  }
  stream->isSerialisingLoop = 0;
  serialise::RWBool(stream, &card->counted, "counted");
  return 1;
}
DETIP_NATIVE(sub_82533C80, playerWildcardCard_Serialise);

// playerWildcards_Serialise(stream, wildcards) (name proposed): the 100 cards as structures in a serialising loop, then
// dirty and the unique count. Returns 1.
int32_t playerWildcards_Serialise(serialiseStream_s* stream, playerWildcards_s* wildcards) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(playerWildcards_s));
  stream->isSerialisingLoop = 1;
  for (playerWildcardCard_s& card : wildcards->cards) {
    serialise::RWStructure(stream, &card, "cards", kNodeCard, 1u, playerWildcardCard_Serialise);
  }
  stream->isSerialisingLoop = 0;
  serialise::RWBool(stream, &wildcards->dirty, "dirty");
  serialise::RWInt(stream, &wildcards->uniqueCount, "uniqueCount");
  return 1;
}
DETIP_NATIVE(sub_82533DD8, playerWildcards_Serialise);

}  // namespace detip::native::player
