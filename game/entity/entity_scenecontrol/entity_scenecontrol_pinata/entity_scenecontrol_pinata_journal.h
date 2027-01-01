#pragma once

// entity_scenecontrol_pinata_journal, native: the pinata journal scene controller's functions other files call (each
// marked with its guest symbol where it is defined).

#include <cstdint>

#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_journal_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;  // a serialise stream (game/serialise)

}  // namespace detip::native::serialise

namespace detip::native::entity::scenecontrol {

obj::objFunc_s* entitySceneControlPinataJournalClassFuncGet();
int32_t entitySceneControlPinataJournalPage_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataJournalPage_s* page);
int32_t entitySceneControlPinataJournalInst_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataJournalInst_s* inst);

// The class's getter and serialiser handed to the class table and the serialise tree (native only, unmarked).
void entitySceneControlPinataJournalInstall();

}  // namespace detip::native::entity::scenecontrol
