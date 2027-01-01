#pragma once

// entity_avatar_pinata_journal, native (stage 2): the journal, the book in the garden whose pages show what the player
// has unlocked (stage 1 game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_journal.cpp). A journal is
// 3832 bytes on the guest, its parameters 616 (entityAvatarPinataJournal_meGetSize, 8234C728): a pinata avatar, then
// the journal's own part (entityAvatarPinataJournalInst_s, guest +0xEC0 on), found with JournalOf.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"

namespace detip::native::gl {

struct glModelTexOverride_s;  // a texture of a model replaced (stage 1 game/gl)

}  // namespace detip::native::gl

namespace detip::native::entity {

// A pair of texture overrides (8 bytes on the guest), saved as a structure of its own of which only the size is
// written: the covers (front, back) or a spread of pages (left, right).
struct entityAvatarPinataJournalOverrides_s {
  Ptr<gl::glModelTexOverride_s> first;
  Ptr<gl::glModelTexOverride_s> second;
};

// What the journal tells its listener: the event (kJournalEvent*) and the listener's own word.
using entityAvatarPinataJournalListener = void (*)(uint32_t event, void* extra);

// entityAvatarPinataJournalInst_s: the journal's own fields, guest +0xEC0 to +0xEF8 (the names are the ones its
// _Serialise saves them under where it saves them).
struct entityAvatarPinataJournalInst_s {
  int32_t mode;                                   // +0xEC0 kJournalMode*
  entityAvatarPinataJournalOverrides_s cover;     // +0xEC4 the front and back covers
  uint32_t coverFlipFlop;                         // +0xECC which cover shows: the back one while set
  entityAvatarPinataJournalOverrides_s page[2];   // +0xED0 this spread's left and right, then the next spread's
  Fn<entityAvatarPinataJournalListener> listener; // +0xEE0 told of each mode change, null for none
  Ptr<void> extra;                                // +0xEE4 the listener's word
  int32_t turnDelay;                              // +0xEE8 frames before the turned page shows its new textures
  Ptr<void> turnLeft;                             // +0xEEC the textures it then shows (dbTexture_s)
  Ptr<void> turnRight;                            // +0xEF0
  uint8_t unknown_EF4[4];                         // +0xEF4
};

// entityAvatarPinataJournalInst_s.mode.
inline constexpr int32_t kJournalModeOpening = 1;
inline constexpr int32_t kJournalModeOpen = 2;
inline constexpr int32_t kJournalModeTurnForward = 3;
inline constexpr int32_t kJournalModeTurnBack = 4;
inline constexpr int32_t kJournalModeClosing = 5;
inline constexpr int32_t kJournalModeClosed = 6;

// The events the listener hears.
inline constexpr uint32_t kJournalEventOpening = 0;
inline constexpr uint32_t kJournalEventOpen = 1;
inline constexpr uint32_t kJournalEventTurning = 2;
inline constexpr uint32_t kJournalEventClosing = 3;
inline constexpr uint32_t kJournalEventClosed = 4;
inline constexpr uint32_t kJournalEventModeLeft = 5;

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityAvatarPinataJournalOverrides_s) == 8);
static_assert(sizeof(entityAvatarPinataJournalInst_s) == 3832 - 0xEC0 && offsetof(entityAvatarPinataJournalInst_s, page) == 3792 - 0xEC0);
static_assert(offsetof(entityAvatarPinataJournalInst_s, listener) == 3808 - 0xEC0 && offsetof(entityAvatarPinataJournalInst_s, turnRight) == 3824 - 0xEC0);
#endif

// The journal's own part of an avatar.
inline entityAvatarPinataJournalInst_s* JournalOf(avatar::avatarInst_s* avatar) {
  return avatar_support::EntityPartOf<entityAvatarPinataJournalInst_s>(avatar);
}

}  // namespace detip::native::entity
