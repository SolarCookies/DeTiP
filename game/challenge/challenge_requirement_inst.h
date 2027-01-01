#pragma once

// challenge_requirement_inst, native (stage 2; in its own folder, since a source directly in game would shadow
// the root includes): a player's challenge requirements (stage 1
// game/challenge_requirement_inst.cpp): the challenge countries of each continent, each with its list of requirement
// assets and the one open, and the tutorial entries, with the one open; the continent completed award.

#include <cstddef>
#include <cstdint>
#include <vector>
#include <string>

#include "core/native_ptr.h"
#include "game/ds/ds_types.h"

namespace detip::native::challenge {

inline constexpr uint32_t kChallengeAidSize = 8;
inline constexpr uint32_t kChallengeCountries = 23;  // country 0 unused
inline constexpr uint32_t kChallengeContinents = 8;  // continent 0 unused

// challengeRequirementCountry_s (name proposed): a country's challenge: whether it is in use, its number, its
// continent, the requirement assets' aids (128 byte blocks) and the aids of their entries, the one open (-1 for none)
// with its asset and entry aid, the record's +272 and whether every entry was passed.
struct challengeRequirementCountry_s {
  uint32_t inUse;               // +0x00
  int32_t number;               // +0x04 the country's order in the asset
  int32_t continent;            // +0x08 1 to 7
  ds::dsList2_s aids;           // +0x0C
  ds::dsList2_s names;          // +0x20
  int32_t openIndex;            // +0x34
  Ptr<void> openAsset;          // +0x38
  alignas(8) uint8_t openAid[kChallengeAidSize];  // +0x40
  uint32_t value;               // +0x48 the record's +272
  uint32_t allPassed;           // +0x4C
};

// challengeRequirementTutorial_s (name proposed): a tutorial entry (72 bytes): its aid, its asset while open, and the
// aids and word its record gives.
struct challengeRequirementTutorial_s {
  uint8_t aid[kChallengeAidSize];      // +0x00
  Ptr<void> asset;                     // +0x08
  alignas(8) uint8_t aid10[kChallengeAidSize];  // +0x10
  uint8_t aid18[kChallengeAidSize];    // +0x18 optional
  uint8_t aid20[kChallengeAidSize];    // +0x20 optional
  uint8_t aid28[kChallengeAidSize];    // +0x28 optional
  uint8_t aid30[kChallengeAidSize];    // +0x30 optional
  uint32_t word38;                     // +0x38
  uint8_t unknown_3C[4];
  uint8_t aid40[kChallengeAidSize];    // +0x40
};

// challengeRequirementInst_s (name proposed, 1904 bytes on the guest).
struct challengeRequirementInst_s {
  uint8_t aid[kChallengeAidSize];                                // +0x000 the requirements asset
  challengeRequirementCountry_s countries[kChallengeCountries];  // +0x008
  uint32_t continentNeeds[kChallengeContinents];                 // +0x738 the countries each continent needs
  ds::dsList2_s tutorials;                                       // +0x758 of challengeRequirementTutorial_s
  int32_t open;                                                  // +0x76C the open tutorial entry, -1 for none
};

// The requirements asset's records (the json's records[i], each switched by its kind): a country's (kind 1) or a
// tutorial entry's (kind 2). On the console each record gave its size (the next followed it) and a kind of 0 ended the
// list; the offsets below are the console's.
inline constexpr int32_t kChallengeRecordCountry = 1;
inline constexpr int32_t kChallengeRecordTutorial = 2;

struct challengeRequirementCountryRecord_s {
  uint32_t country;          // +0x08 its entry
  int32_t continent;         // +0x0C
  std::string aidsPattern;   // +0x10 the asset db list of its requirement assets (128 bytes)
  std::string namesPattern;  // +0x90 and of their entries (128 bytes)
  uint32_t value;            // +0x110
};

struct challengeRequirementTutorialRecord_s {
  uint8_t aid[kChallengeAidSize];    // +0x08
  uint8_t aid10[kChallengeAidSize];  // +0x10
  uint8_t aid18[kChallengeAidSize];  // +0x18
  uint8_t aid20[kChallengeAidSize];  // +0x20
  uint8_t aid28[kChallengeAidSize];  // +0x28
  uint8_t aid30[kChallengeAidSize];  // +0x30
  uint32_t word38;                   // +0x38
  uint8_t aid40[kChallengeAidSize];  // +0x40
};

// A record of the asset: its kind and, by kind, the country's or the tutorial entry's fields (a record of another kind
// keeps neither).
struct challengeRequirementRecord_s {
  int32_t kind;
  challengeRequirementCountryRecord_s country;
  challengeRequirementTutorialRecord_s tutorial;
};

// challengeRequirementList_s: a challenge requirements asset (aid_misc_pinata_challenges_requirements, its demo and
// just for fun versions), the data assetManOpen gives for it (docs/native_install.md 10.4, Misc as native records): its
// records in order, up to the end (which is not a record).
struct challengeRequirementList_s {
  std::vector<challengeRequirementRecord_s> records;
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(challengeRequirementCountry_s) == 80 && offsetof(challengeRequirementCountry_s, openAid) == 64 && sizeof(challengeRequirementTutorial_s) == 72);
static_assert(sizeof(challengeRequirementInst_s) == 1904 && offsetof(challengeRequirementInst_s, continentNeeds) == 1848 && offsetof(challengeRequirementInst_s, open) == 1900);
#endif

void challengeRequirementCountryOpen(uint32_t index, challengeRequirementCountry_s* country);
void meReleaseReqsInst(challengeRequirementInst_s* reqs);
void meInitReqsInst(challengeRequirementInst_s* reqs, const uint8_t* aid);
void meAddCountryReq(challengeRequirementInst_s* reqs, const challengeRequirementCountryRecord_s* record, int32_t number);
void meAddTutorialReq(challengeRequirementInst_s* reqs, const challengeRequirementTutorialRecord_s* record);
void challengeRequirementInstUpdateContinentCompleted(challengeRequirementInst_s* reqs, int32_t continent);
void challengeRequirementInstOpenLatestForCountry(challengeRequirementInst_s* reqs, uint32_t country);
int32_t challengeRequirementInstOpenLatestTutorial(challengeRequirementInst_s* reqs);
void challengeRequirementInstOpenEntry(challengeRequirementInst_s* reqs, uint32_t index);

// The names of the countries (0x82BA61F8: "MIN", then the 22 countries) and of the continents, the party map's regions
// (0x82BA48EC: "MIN", then "Region1" to "Region7"). Native only: the original reads the tables inline.
const char* challengeGetCountryName(uint32_t index);
const char* challengeGetRegionName(uint32_t index);

// Native only: the accessors other modules declared for the fields (cursor_cookiecutter_pending.h, player_pending.h).
uint32_t challengeRequirementInstSize();
uint8_t* challengeRequirementInstGetAid(challengeRequirementInst_s* reqs);
uint32_t* challengeRequirementInstGetWord1900(challengeRequirementInst_s* reqs);

}  // namespace detip::native::challenge
