#pragma once

// entity_avatar_pinata_journal, native: the journal's functions with native versions. Each is marked with its guest
// symbol where it is defined. A journal is an avatar::avatarInst_s; its own part is JournalOf(avatar).

#include <cstdint>

#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_journal/entity_avatar_pinata_journal_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::gl {

struct glModelTexOverride_s;

}  // namespace detip::native::gl

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::entity {

// entity_avatar_pinata_journal.cpp
void entityAvatarPinataJournal_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* entityAvatarPinataJournalClassFuncGet();
uint32_t entityAvatarPinataJournal_meInstConstruct(avatar::avatarInst_s* journal, const obj::objParams_s* params, int32_t fromStream);
void entityAvatarPinataJournal_meInstDestruct(avatar::avatarInst_s* journal);
void entityAvatarPinataJournal_meInstTick(avatar::avatarInst_s* journal);
void entityAvatarPinataJournalSetNextPage(avatar::avatarInst_s* journal, void* texture, uint32_t a, uint32_t flip);
void entityAvatarPinataJournal_meSetJournalMode(avatar::avatarInst_s* journal, int32_t mode);
int32_t entityAvatarPinataJournalInst_Serialise(serialise::serialiseStream_s* stream, avatar::avatarInst_s* journal);
void entityAvatarPinataJournalRefreshOverrides(avatar::avatarInst_s* journal);
void entityAvatarPinataJournalInstall();  // native only: the getter put on the native object factory

// The journal's fields its scene controller reads and writes inline (native only): its mode, a cover's override (0
// front, 1 back), a page override of this spread (0) or the next (1) (index 0 the colour, 1 the shadow), which cover
// shows, the listener with its word, and the blank page texture (whether it is made, and the texture).
int32_t entityAvatarPinataJournalGetMode(const avatar::avatarInst_s* journal);
gl::glModelTexOverride_s* entityAvatarPinataJournalGetCoverOverride(avatar::avatarInst_s* journal, uint32_t index);
gl::glModelTexOverride_s* entityAvatarPinataJournalGetPageOverride(avatar::avatarInst_s* journal, uint32_t spread, uint32_t index);
uint32_t entityAvatarPinataJournalGetCoverFlipFlop(const avatar::avatarInst_s* journal);
void entityAvatarPinataJournalSetCoverFlipFlop(avatar::avatarInst_s* journal, uint32_t flipFlop);
void entityAvatarPinataJournalSetListener(avatar::avatarInst_s* journal, entityAvatarPinataJournalListener listener, void* extra);
uint32_t entityAvatarPinataJournalHasBlankTexture();
void* entityAvatarPinataJournalGetBlankTexture();

}  // namespace detip::native::entity
