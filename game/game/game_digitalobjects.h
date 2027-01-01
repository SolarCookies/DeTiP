#pragma once

// game_digitalobjects, native: the digital objects (stage 1 game/game_digitalobjects.cpp and
// game_digitalobjects/game_digitalobjects_settings.cpp): the crates the game holds (the crate table, a dsList2_s of
// crates at 0x83A58FA0), the count of crates added since the last mail, and the queue of offers to show (the dsList2_s
// at 0x83A58FB8); the profile keeps both in its settings buffer.
//
// The structures keep the guest's field order; every guest address is a Ptr, so in 32 bit pointer mode the sizes and
// offsets are the guest's (checked below).

#include <cstddef>
#include <cstdint>
#include <vector>

#include "core/native_ptr.h"
#include "game/ds/ds_types.h"
#include "game/support/support_core_types.h"

namespace detip::native::avatar {
struct avatarInst_s;
}  // namespace detip::native::avatar

namespace detip::native::live {
struct liveSessionUser_s;
struct liveNetworkAddress_s;
}  // namespace detip::native::live

namespace detip::native::game {

// A digital object's header (40 bytes): what kind it is, who sent it and when, its flags and whether it is a gift.
inline constexpr uint32_t kDigitalObjectKindCrate = 35;
inline constexpr int32_t kDigitalObjectGift = 3;
inline constexpr uint32_t kDigitalObjectKindDOV1 = 32;  // a header kind whose create params are DOV1 master params

struct gameDigitalObjectsHeader_s {
  uint32_t kind;                   // +0x00 kDigitalObjectKind*
  uint32_t unknown_04;             // +0x04
  uint64_t senderId;               // +0x08 the sender's id (a forwarded crate's: the user index, a retail quirk)
  platform::SystemTime_s sentTime; // +0x10
  uint32_t flags;                  // +0x20 0x20 and 0x200 mark it handled
  int32_t giftKind;                // +0x24 kDigitalObjectGift for a gift
};

}  // namespace detip::native::game

namespace detip::native::support {

// supportPinataCrate_s: a crate of the crate table (g_pinataCrateTable; 688 bytes on the guest), the digital object
// the game holds: its data (the crate's packed version 2 create params, its first 40 bytes a header of their own), its
// header and name, its number among the crates of the same subject, and what its create params say (the cash, the
// scene, the count, the mail's subject and message, whether it was made by a host and the stored group's tag).
inline constexpr uint32_t kCrateFromChars = 16;
inline constexpr uint32_t kCrateNumberedNameChars = 24;
inline constexpr uint32_t kCrateMessageChars = 256;

struct supportPinataCrate_s {
  uint32_t dataSize;                               // +0x000
  Ptr<uint8_t> data;                               // +0x004 glMemAlloc
  game::gameDigitalObjectsHeader_s header;         // +0x008
  uint8_t name[16];                                // +0x030
  uint32_t number;                                 // +0x040 its number among the crates of its subject
  uint32_t numbered;                               // +0x044 how many share its subject, 0 until renumbered
  char16_t numberedName[kCrateNumberedNameChars];  // +0x048 "subject" or "subject(number)"
  uint32_t cash;                                   // +0x078 its create params' +40
  int32_t sceneId;                                 // +0x07C its create params' +52, the mail's sender word
  uint32_t count;                                  // +0x080 its create params' +72
  char16_t subject[kCrateFromChars];               // +0x084 its create params' from: the mail's subject
  char16_t message[kCrateMessageChars];            // +0x0A4 its create params' message: the mail's body
  uint32_t host;                                   // +0x2A4 its create params' +68: mailed only while the guest's
                                                   //        garden is played (the crate pending headers' "unlocked")
  int32_t topTag;                                  // +0x2A8 its create params' +76
  uint8_t unknown_2AC[4];                          // +0x2AC
};

// The crate table (g_pinataCrateTable, 0x83A58FA0) and the bytes of one crate, a crate by index and the table's count.
// The digital objects own the table; native only, unmarked (the original reads it in place).
ds::dsList2_s* supportPinataCrateGetTable();
uint32_t supportPinataCrateSize();
supportPinataCrate_s* supportPinataCrateTableGetCrate(int32_t index);
uint32_t supportPinataCrateTableGetCount();

// A crate's fields as the original reads them in place (each inline on the guest): its data block, its header's flags
// (+0x28) and sender's id (+0x10), its numbered name (+0x48, the post office's name line), its message (+0xA4, the
// speech bubble's text for it), the count its create params hold (+0x80, nonzero once it holds anything) and its host
// word (+0x2A4, the received crates' "unlocked").
void* supportPinataCrateGetData(const supportPinataCrate_s* crate);
uint32_t supportPinataCrateGetFlags(const supportPinataCrate_s* crate);
uint64_t supportPinataCrateGetFromId(const supportPinataCrate_s* crate);
const char16_t* supportPinataCrateGetName(const supportPinataCrate_s* crate);
const char16_t* supportPinataCrateGetText(const supportPinataCrate_s* crate);
uint32_t supportPinataCrateGetContents(const supportPinataCrate_s* crate);
uint32_t supportPinataCrateGetUnlocked(const supportPinataCrate_s* crate);

}  // namespace detip::native::support

namespace detip::native::game {

using gameDigitalObjectsCrate_s = support::supportPinataCrate_s;

// An offer to show (544 bytes on the guest): its state, its data, its kind (the user it is for), its id, its name and
// its flags (bit 3: no auto save after it).
inline constexpr uint32_t kOfferQueued = 0;
inline constexpr uint32_t kOfferShown = 1;
inline constexpr uint32_t kOfferDone = 2;
inline constexpr uint32_t kOfferNoAutosave = 0x8;
inline constexpr uint32_t kOfferNameChars = 256;

struct gameDigitalObjectsOffer_s {
  uint32_t state;                    // +0x000 kOffer*
  uint32_t dataSize;                 // +0x004
  Ptr<uint8_t> data;                 // +0x008 glMemAlloc
  uint32_t kind;                     // +0x00C
  uint64_t id;                       // +0x010
  char16_t name[kOfferNameChars];    // +0x018
  uint32_t flags;                    // +0x218
  uint8_t unknown_21C[4];            // +0x21C
};

// The digital objects' workspace (0x83A58FA0): the crate table, the crates added since the last mail and the offers.
struct gameDigitalObjectsWorkspace_s {
  ds::dsList2_s crates;     // +0x00 supportPinataCrate_s blocks
  int32_t addedCount;       // +0x14
  ds::dsList2_s offers;     // +0x18 gameDigitalObjectsOffer_s blocks
};

// The digital objects' globals (0x83A58970): running (also the check pending flag) and retrieve on commit.
struct gameDigitalObjectsGlobals_s {
  int32_t running;           // +0x00
  int32_t retrieveOnCommit;  // +0x04
};

// The profile's settings buffer (gameDigitalObjectsSettingsOutputToBuffer): a 12 byte head (the crates, the offers,
// its size), then each crate as a 64 byte record (its data size, its header at +8, its name at +48) followed by its
// data, then each queued offer as its 544 byte record followed by its data. Values are host order, as the rest of the
// native profile data (desc) is.
inline constexpr uint32_t kSettingsHeadBytes = 12;
inline constexpr uint32_t kSettingsCrateRecordBytes = 64;
inline constexpr uint32_t kSettingsOfferRecordBytes = 544;

// A crate's record (64 bytes) and an offer's (544 bytes) as the settings buffer holds them: the guest's layout, its
// pointer words kept as 0.
struct gameDigitalObjectsCrateRecord_s {
  uint32_t dataSize;                  // +0x00
  uint32_t unknown_04;                // +0x04
  gameDigitalObjectsHeader_s header;  // +0x08
  uint8_t name[16];                   // +0x30
};

struct gameDigitalObjectsOfferRecord_s {
  uint32_t state;                     // +0x000
  uint32_t dataSize;                  // +0x004
  uint32_t dataWord;                  // +0x008 the guest's data pointer, 0 natively (a load makes its own block)
  uint32_t kind;                      // +0x00C
  uint64_t id;                        // +0x010
  char16_t name[kOfferNameChars];     // +0x018
  uint32_t flags;                     // +0x218
  uint8_t unknown_21C[4];             // +0x21C
};

static_assert(sizeof(gameDigitalObjectsHeader_s) == 40, "the header holds no pointer");
static_assert(sizeof(gameDigitalObjectsCrateRecord_s) == kSettingsCrateRecordBytes && sizeof(gameDigitalObjectsOfferRecord_s) == kSettingsOfferRecordBytes);

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(offsetof(gameDigitalObjectsHeader_s, sentTime) == 16 && offsetof(gameDigitalObjectsHeader_s, flags) == 32);
static_assert(sizeof(support::supportPinataCrate_s) == 688 && offsetof(support::supportPinataCrate_s, name) == 48 && offsetof(support::supportPinataCrate_s, numberedName) == 72);
static_assert(offsetof(support::supportPinataCrate_s, subject) == 132 && offsetof(support::supportPinataCrate_s, message) == 164 && offsetof(support::supportPinataCrate_s, host) == 676);
static_assert(sizeof(gameDigitalObjectsOffer_s) == 544 && offsetof(gameDigitalObjectsOffer_s, id) == 16 && offsetof(gameDigitalObjectsOffer_s, flags) == 536);
static_assert(offsetof(gameDigitalObjectsWorkspace_s, addedCount) == 0x14 && offsetof(gameDigitalObjectsWorkspace_s, offers) == 0x18);
#endif

// The workspace and the globals, made cleared on first use (native only).
gameDigitalObjectsWorkspace_s* gameDigitalObjectsGetWorkspace();
gameDigitalObjectsGlobals_s* gameDigitalObjectsGetGlobals();

// The fields other modules read and write inline on the guest (native only, unmarked; each signature is its callers').
int32_t* gameDigitalObjectsGetRunning();
int32_t* gameDigitalObjectsGetRetrieveOnCommit();
int32_t* gameDigitalObjectsGetAddedCount();
ds::dsList2_s* gameDigitalObjectsGetList();      // the offers
uint32_t gameDigitalObjectsListBlockSize();      // an offer's bytes

// game_digitalobjects.cpp
uint32_t gameDigitalObjectsHasUnhandled();
gameDigitalObjectsOffer_s* gameDigitalObjectsQueueOffer(uint32_t kind, const uint64_t* id, const char16_t* name, uint32_t flags);
int32_t gameDigitalObjectsCanShowOffers();
void gameDigitalObjectsClearList();
avatar::avatarInst_s* gameDigitalObjectsDeliver(support::supportPinataCrate_s* crate);
void gameDigitalObjectsForward(uint32_t index, uint64_t xuid);
void gameDigitalObjectsReturnToSender(uint32_t index);
void gameDigitalObjectsLoadSettings(const uint8_t* buffer, const std::vector<uint8_t>& modTags);
void gameDigitalObjectsSend(avatar::avatarInst_s* obj, uint32_t userIndex, uint64_t xuid, const char16_t* name, uint32_t queue, uint32_t flags);
void meGameDigitalObjectsReassessCrateNumbering();
void gameDigitalObjectsTick();
support::supportPinataCrate_s* gameDigtialObjectsAdd(const uint8_t* data, uint32_t size, const gameDigitalObjectsHeader_s* header, const uint8_t* name);
uint32_t gameDigitalObjectsLiveMessageHandler(live::liveSessionUser_s* member, const uint8_t* msg, uint32_t offset, const live::liveNetworkAddress_s* address, void* context);

// game_digitalobjects/game_digitalobjects_settings.cpp
uint8_t* gameDigitalObjectsSettingsOutputToBuffer(uint32_t* size);

// game_digitalobjects/game_digitalobjects_crate.cpp (native only, unmarked: the handler of message 469 writes the placed
// crate's own part inline): the crate flagged as placed by the host (a gift too when gift is set), put in its received
// mode and given the sender's id.
void gameDigitalObjectsStampPlacedCrate(avatar::avatarInst_s* crate, uint32_t gift, uint64_t senderId);

}  // namespace detip::native::game
