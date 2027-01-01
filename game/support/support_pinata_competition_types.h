#pragma once

// support_pinata_competition, native: the competition workspace (stage 1 support_pinata_competition.cpp and the
// competition scene controllers that share it), apart from the garden group's other structures so the competition
// controllers can reach it beside their own pending views (support_pinata_garden_types.h includes it).
//
// Fields keep the guest's order; offsets in the comments are the guest's, checked in 32 bit pointer mode.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"

namespace detip::native::scene {

struct sceneControlObjInst_s;        // a scene controller (scene_control_types.h)
struct sceneMultiplayerWorkspace_s;  // a set of multiplayer pads (scene_misc_types.h)

}  // namespace detip::native::scene

namespace detip::native::ui {

struct uiCompetitionLobby_s;  // the competition lobby scene (stage 1 game/ui, XuiCompetitionLobby)

}  // namespace detip::native::ui

namespace detip::native::support {

// The competition's session contexts (+0x40 of the workspace), which the competition manager's meSetupSessionContext
// fills for the live session.
struct supportPinataCompetitionSessionContexts_s {
  uint32_t unknown_40;  // +0x40
  uint32_t gameType;    // +0x44
  uint32_t set;         // +0x48
  uint32_t mode;        // +0x4C
  uint32_t contextId;   // +0x50
};

// The shared numbers (supportPinataCompetitionWorkspace_s.shared) and what reads each: the race's cluster surface's
// point seed (0) and cell seed (1), its spectators' seed (2) and its items' seed (3); a competitor's seed by its pad number from 1; the
// judge talk's seed (0) and the show's judge seed (1). A reader draws its own seed when its number is 0.
inline constexpr uint32_t kCompetitionSharedNumbers = 5;
inline constexpr uint32_t kCompetitionSharedClusterPointSeed = 0;
inline constexpr uint32_t kCompetitionSharedClusterSurfaceSeed = 1;
inline constexpr uint32_t kCompetitionSharedSpectatorSeed = 2;
inline constexpr uint32_t kCompetitionSharedItemSeed = 3;
inline constexpr uint32_t kCompetitionSharedCompetitorSeeds = 1;
inline constexpr uint32_t kCompetitionSharedJudgeTalkSeed = 0;
inline constexpr uint32_t kCompetitionSharedJudgeSeed = 1;

// supportPinataCompetitionWorkspace_s: the competition workspace (g_supportPinataCompetitionWorkspace, 0x83D1BE08, 88
// bytes, zero in the image): what supportPinataCompetitionSetup sets up (state, the two lobby states and the invite
// word), its mode, the race's numbers and seeds, the lobby scene and the competition manager, whether a join is
// under way and whether it holds the pad manager's lock.
struct supportPinataCompetitionWorkspace_s {
  uint32_t state;                                  // +0x00 the lobby's state (the setup's first word)
  uint32_t lobbyState1;                            // +0x04 (the setup's second word)
  uint32_t lobbyState2;                            // +0x08 handed to the lobby scene, then -1
  uint32_t joining;                                // +0x0C a join (or the competition) is under way
  uint32_t mode;                                   // +0x10 0 a race, 1 a show (by the session type)
  uint32_t laps;                                   // +0x14 the lobby's tweak as it launches, the race's laps
  uint32_t shared[kCompetitionSharedNumbers];      // +0x18 the numbers the host deals (0 to 49) and sends to every member
                                                   // (message 415), 0 offline; see kCompetitionShared*
  Ptr<ui::uiCompetitionLobby_s> lobby;             // +0x2C the lobby scene, its four slots from its +508
  Ptr<scene::sceneControlObjInst_s> manager;       // +0x30 the competition manager, cleared by its release
  uint32_t kind;                                   // +0x34 the session type
  uint32_t invite;                                 // +0x38 the setup's last word; the property finish clears it
  uint32_t padLocked;                              // +0x3C holds a lock of the pad manager (0x83DBCCA8) while set
  supportPinataCompetitionSessionContexts_s contexts;  // +0x40
  uint32_t multiplayer;                            // +0x54 the competitors coast at half while set
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(offsetof(supportPinataCompetitionWorkspace_s, lobby) == 44 && offsetof(supportPinataCompetitionWorkspace_s, contexts) == 64 && sizeof(supportPinataCompetitionWorkspace_s) == 88);
#endif

}  // namespace detip::native::support
