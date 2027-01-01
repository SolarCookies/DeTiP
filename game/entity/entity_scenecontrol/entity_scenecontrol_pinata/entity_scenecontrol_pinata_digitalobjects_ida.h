#pragma once

// entity scenecontrol pinata digital objects (from the IDB), native (stage 2): the digital objects controller's mode
// change (retail 0x823C6470, never decompiled in stage 1
// game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_digitalobjects.cpp, converted
// straight from the IDB).

#include <cstdint>

#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_digitalobjects_types.h"

namespace detip::native::entity::scenecontrol {

void meEntitySceneControlPinataDigitalObjectsSetMode(entitySceneControlPinataDigitalObjectsInst_s* inst, int32_t mode);

}  // namespace detip::native::entity::scenecontrol

// ---------------------------------------------------------------------------------------------------------------------
// Pending: the Live service's retrieve, the autosave and the ui system's user.
// ---------------------------------------------------------------------------------------------------------------------

namespace detip::native::platform::online {

// XTS_PinataServiceRetrieveForUser(userIndex, maxResults, context) (sub_82ACE2B8): the gifts the title's Live service
// holds for the user asked for; it answers through XTS_PinataServiceRetrieveForUser_OnCommit or _OnRollback.
void PinataServiceRetrieveForUser(uint32_t userIndex, uint32_t maxResults, uint32_t context);

}  // namespace detip::native::platform::online

namespace detip::native::game {

// The digital objects' globals (0x83A58970: +0 running, also the check pending flag; +4 retrieve on commit). Read and
// written inline. (As in entity_scenecontrol_misc_pending.h, which cannot be included beside app_types.h.)
int32_t* gameDigitalObjectsGetRunning();
int32_t* gameDigitalObjectsGetRetrieveOnCommit();

}  // namespace detip::native::game

namespace detip::native::ui {

// The ui system instance's user (MeUiSystemInst +0x2C, 0x83DBD4EC). (As in entity_scenecontrol_misc_pending.h.)
uint32_t uiSystemInstGetUserIndex();

}  // namespace detip::native::ui

namespace detip::native::support {

// supportPinataSaveGameAutoSaveToDefaultSpot(a, b, c, d) (sub_825914D0). (As in
// entity_scenecontrol_pinata_frontend_pending.h.)
uint32_t supportPinataSaveGameAutoSaveToDefaultSpot(uint32_t a, uint32_t b, uint32_t c, uint32_t d);

}  // namespace detip::native::support
