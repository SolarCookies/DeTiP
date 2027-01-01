#pragma once

// support_pinata_competition, native: the competition workspace's getter (the rest of support_pinata_competition.cpp is
// declared in support_pinata_garden.h with the garden group). Kept apart so the competition scene controllers, whose
// pending headers hold views of other garden structures, can include it.

#include "game/support/support_pinata_competition_types.h"

namespace detip::native::support {

// The competition workspace (g_supportPinataCompetitionWorkspace, 0x83D1BE08). Native only.
supportPinataCompetitionWorkspace_s* supportPinataCompetitionGetWorkspace();

// The workspace's lobby scene (+0x2C, null for none), read and written inline by the original. Native only.
ui::uiCompetitionLobby_s* supportPinataCompetitionGetLobby();
void supportPinataCompetitionSetLobby(ui::uiCompetitionLobby_s* lobby);

// The lobby's multiplayer pads (+1220 of the lobby), which a racing competitor's pad joins; null without a lobby. Read
// inline by the original. Native only.
scene::sceneMultiplayerWorkspace_s* supportPinataCompetitionGetLobbyPads();

}  // namespace detip::native::support
