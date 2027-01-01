#pragma once

// ui_xui_pinata, native: the structs of the game's xui system and the vision card code (stage 1
// game/ui/ui_xui/ui_xui_pinata.cpp): the keystroke the system's button press gets, a decoded vision card, the decoder's
// state, the cards the encoder writes, and the blocks the card code hands other modules. Offsets in the comments are the
// guest's.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/obj/obj_types.h"

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::ui {

// XINPUT_KEYSTROKE: the pad button XuiSystemPinata::_MeOnGameButtonPress gets.
struct uiXuiKeystroke_s {
  uint16_t virtualKey;  // +0x0
  uint16_t unicode;     // +0x2
  uint16_t flags;       // +0x4
  uint8_t userIndex;    // +0x6 the pad that pressed it
  uint8_t hidCode;      // +0x7
};

// The fields a vision card has, each a field read once or a list, its count first (the count read as "is set" by the
// code that applies the card). A card's bit string names each field by its 5 bit opcode (meVisionReadFields); the
// names here say what the code that uses a field does with it. The bytes are the guest's: a card is copied whole into
// a photo's content (2684 bytes with its link), so the data part keeps the guest's size in both pointer modes.
inline constexpr uint32_t kVisionCardItems = 16;
inline constexpr uint32_t kVisionCardAccessories = 6;
inline constexpr uint32_t kVisionCardUnlocks = 16;
inline constexpr uint32_t kVisionCardNameSize = 36;
inline constexpr uint32_t kVisionCardSwitches = 16;
inline constexpr uint32_t kVisionCardSwitchesInPlace = 4;

struct uiVisionCardData_s {
  uint32_t headerCount;                       // +0x000 the card was read (the opcode 0 field)
  uint32_t kind;                              // +0x004 0 a checksum only card, 1 a card with fields
  uint32_t itemCount;                         // +0x008 opcode 1
  int32_t items[kVisionCardItems];            // +0x00C the item tags
  uint32_t itemColours[kVisionCardItems];     // +0x04C each item's colour (the colour codes set them; the first is also an accessory's amount)
  uint32_t triggerCount;                      // +0x08C opcode 15
  uint32_t trigger;                           // +0x090 a trigger kind byte by index (the dragon's pattern byte)
  uint32_t triggerValues[5];                  // +0x094 the trigger's values (the dragon's five pattern values)
  uint32_t colourCount;                       // +0x0A8 opcode 14
  uint32_t colourIndex;                       // +0x0AC the counter's start less 1 (the dinosaur's colour index)
  uint32_t colours[3];                        // +0x0B0 the counter's bytes less 1 (the dinosaur's colours; [0] the pinata variant)
  uint32_t accessoryCount;                    // +0x0BC opcode 29's first list (6 at most)
  int32_t accessoryTags[kVisionCardAccessories];        // +0x0C0 each tag (read as a byte plus 1904)
  uint32_t accessoryColours[kVisionCardAccessories];    // +0x0D8
  uint32_t extraAccessoryCount;               // +0x0F0 opcode 29's second list
  int32_t extraAccessoryTags[kVisionCardAccessories];   // +0x0F4
  uint32_t moneyCount;                        // +0x10C opcode 24
  uint32_t moneyDigits;                       // +0x110 the amount is moneyDigits times ten to the moneyPower
  int32_t moneyPower;                         // +0x114
  uint32_t tuneCount;                         // +0x118 opcode 26
  uint32_t tune;                              // +0x11C the ambient tune's cue
  uint32_t flagsCount;                        // +0x120 opcode 11
  uint32_t flagA;                             // +0x124
  uint32_t flagB;                             // +0x128
  int32_t makeAdult;                          // +0x12C the pinata is made an adult
  uint32_t unlockCount;                       // +0x130 opcode 2
  int32_t unlockTags[kVisionCardUnlocks];     // +0x134
  uint32_t pinataTagCount;                    // +0x174 opcode 20
  int32_t pinataTag;                          // +0x178 the pinata the card names, 1 for the held one
  uint32_t requestTagCount;                   // +0x17C opcode 27
  int32_t requestTag;                         // +0x180
  uint8_t requestTagLevel;                    // +0x184 0 to 100
  uint8_t unknown_185[3];
  uint32_t requestClassCount;                 // +0x188 opcode 28
  uint32_t requestClass;                      // +0x18C
  uint8_t requestClassLevel;                  // +0x190 0 to 100
  uint8_t unknown_191[3];
  uint32_t fromDateCount;                     // +0x194 opcode 3
  uint32_t fromDay;                           // +0x198
  uint32_t fromMonth;                         // +0x19C
  uint32_t fromYear;                          // +0x1A0 years from 2007
  uint32_t untilDateCount;                    // +0x1A4 opcode 4
  uint32_t untilDay;                          // +0x1A8
  uint32_t untilMonth;                        // +0x1AC
  uint32_t untilYear;                         // +0x1B0
  uint32_t weekdaysCount;                     // +0x1B4 opcode 25
  uint32_t firstWeekday;                      // +0x1B8
  uint32_t lastWeekday;                       // +0x1BC
  uint32_t fromHourCount;                     // +0x1C0 opcode 5
  uint32_t fromHour;                          // +0x1C4
  uint32_t untilHourCount;                    // +0x1C8 opcode 6
  uint32_t untilHour;                         // +0x1CC
  uint32_t placeCount;                        // +0x1D0 opcode 21
  uint8_t placeFlags;                         // +0x1D4 kVisionPlace*
  uint8_t unknown_1D5[3];
  uint32_t nameCount;                         // +0x1D8 opcode 7
  char name[kVisionCardNameSize];             // +0x1DC 33 characters at most, the end included
  uint32_t playerCount;                       // +0x200 opcode 8
  uint32_t playerHash;                        // +0x204 the hash of the Live name the card is for
  uint32_t playerInverted;                    // +0x208 the card is for everyone else
  int32_t playerQuiet;                        // +0x20C
  uint32_t variantCount;                      // +0x210 opcode 10
  uint32_t variantColour;                     // +0x214
  uint32_t wildcardCount;                     // +0x218 opcode 9
  uint32_t wildcardReward;                    // +0x21C 1 to 3, the item reward
  uint32_t regionCount;                       // +0x220 opcode 12
  uint32_t regions;                           // +0x224 a bit per game region
  uint32_t regionInverted;                    // +0x228
  uint32_t languageCount;                     // +0x22C opcode 13
  uint32_t language;                          // +0x230
  uint32_t languageInverted;                  // +0x234
  uint32_t useLimitCount;                     // +0x238 opcode 22
  uint32_t useLimit;                          // +0x23C 0 for none
  uint32_t cooldownCount;                     // +0x240 opcode 23
  uint32_t cooldownUnit;                      // +0x244 0 seconds, 1 minutes, 2 hours, 3 days
  uint32_t cooldownUnits;                     // +0x248
  uint32_t switchCount;                       // +0x24C opcode 16, 16 at most
  // +0x250 the switches, 16 bit values. Retail quirk: the list holds 16 but only four fit before the time of day, so
  // the fifth and later switches land on the fields below (uiVisionCardSwitchGet and Set reach them).
  uint16_t switches[kVisionCardSwitchesInPlace];
  uint32_t timeCount;                         // +0x258 opcode 17
  uint32_t hour;                              // +0x25C
  uint32_t minute;                            // +0x260
  uint32_t weatherCount;                      // +0x264 opcode 18
  uint32_t weather;                           // +0x268 0 to 4
  uint32_t weatherTimeCount;                  // +0x26C opcode 19
  uint32_t weatherTimeUnit;                   // +0x270 0 seconds, 1 minutes, 2 hours, 3 days
  uint32_t weatherTime;                       // +0x274
  uint8_t unknown_278[0xA78 - 0x278];         // +0x278 never read or written by the card code
};

// A decoded card: its data and the next card of its chain (+0xA78).
struct uiVisionCard_s : uiVisionCardData_s {
  Ptr<uiVisionCard_s> next;
};

inline constexpr uint32_t kVisionCardDataSize = 2680;
static_assert(sizeof(uiVisionCardData_s) == kVisionCardDataSize);
static_assert(offsetof(uiVisionCardData_s, itemColours) == 0x4C && offsetof(uiVisionCardData_s, accessoryCount) == 0xBC && offsetof(uiVisionCardData_s, moneyCount) == 0x10C);
static_assert(offsetof(uiVisionCardData_s, unlockCount) == 0x130 && offsetof(uiVisionCardData_s, placeFlags) == 0x1D4 && offsetof(uiVisionCardData_s, name) == 0x1DC);
static_assert(offsetof(uiVisionCardData_s, playerCount) == 0x200 && offsetof(uiVisionCardData_s, switchCount) == 0x24C && offsetof(uiVisionCardData_s, switches) == 0x250);
static_assert(offsetof(uiVisionCardData_s, timeCount) == 0x258 && offsetof(uiVisionCardData_s, weatherTime) == 0x274);
#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(uiVisionCard_s) == 2684);
#endif

// The place flags (+0x1D4): only in the guest's garden or only outside it, only with or without a second player's
// cursor, only in or outside a multiplayer game.
inline constexpr uint8_t kVisionPlaceGuestGarden = 1;
inline constexpr uint8_t kVisionPlaceNotGuestGarden = 2;
inline constexpr uint8_t kVisionPlaceSecondCursor = 4;
inline constexpr uint8_t kVisionPlaceNoSecondCursor = 8;
inline constexpr uint8_t kVisionPlaceMultiplayer = 16;
inline constexpr uint8_t kVisionPlaceNotMultiplayer = 32;

// The decoder's state (0x82BA1168, 96 bytes on the guest): the alert asked for, the code of the decoded cards, the
// cards waiting, the card in use, the place it is applied to, the tick's step, the pad its item goes to and why the
// card was refused.
inline constexpr uint32_t kVisionCardIdSize = 68;
struct uiVisionDecodeState_s {
  int32_t alert;                     // +0x00 the alert shown, -1 for none
  char cardId[kVisionCardIdSize];    // +0x04 the code the cards came from (65 bytes kept)
  Ptr<uiVisionCard_s> nextCard;      // +0x48 the decoded cards waiting
  Ptr<uiVisionCard_s> card;          // +0x4C the card in use
  Ptr<avatar::avatarInst_s> place;   // +0x50 the avatar the card is applied to
  uint32_t step;                     // +0x54 meVisionTick's step
  uint8_t itemSlot;                  // +0x58 the pad whose cursor gets the item
  uint8_t unknown_59[3];
  uint32_t refusal;                  // +0x5C why meVisionValidateCard refused the card, 0 for none
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(uiVisionDecodeState_s) == 96 && offsetof(uiVisionDecodeState_s, nextCard) == 0x48 && offsetof(uiVisionDecodeState_s, refusal) == 0x5C);
#endif

// The cards the encoder writes into a bit string (0x83D21B28): a count cleared before each encode, the chain of cards
// and the bit string (one '0' or '1' character a bit).
inline constexpr uint32_t kVisionCardBitsSize = 1024;
struct uiVisionCardsWorkspace_s {
  uint32_t count;                     // +0x000
  Ptr<uiVisionCard_s> first;          // +0x004
  char bits[kVisionCardBitsSize];     // +0x008
};

// The item part of a placed item a card sets up (the avatar's +4840 to +4877): a reward, an extra, a counter and a
// trigger, each with its set word.
struct uiVisionCardItem_s {
  uint32_t hasReward;        // +4840
  uint32_t reward;           // +4844
  uint32_t unknown_08;       // +4848
  uint32_t hasExtra;         // +4852
  uint32_t extra;            // +4856
  uint32_t counterStart;     // +4860
  uint8_t counter[3];        // +4864
  uint8_t unknown_13;
  uint32_t hasTrigger;       // +4868
  uint8_t trigger;           // +4872 the trigger's kind
  uint8_t triggerValues[5];  // +4873
};

// The message a card sends its place for a garden switch (438): the switch's seven low bits, one a word.
struct uiVisionSwitchesMsg_s {
  obj::objMsg_s base;
  uint32_t bits[7];
};

// The message that sets a player's stat (648): the stat and its value.
struct uiVisionSetStatMsg_s {
  obj::objMsg_s base;
  uint32_t stat;
  uint32_t value;
};

}  // namespace detip::native::ui
