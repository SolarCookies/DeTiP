#pragma once

// scene, native: every native function of the scene module, through the header of the area that defines it. Each area
// header groups its declarations by the stage 1 source file they mirror, and each function is marked with its guest
// symbol where it is defined.
//
// The areas: astar (the scene's A* graph and lists), misc (visibility, partition, search, extent, flags, setup,
// multiplayer, action), obj (object lists, ticking, messages, hit tests, deflection, shadows, avatars), main (mode,
// construct, destruct, kill, load, tick), pinata (the pinata game's workspace, pause and lighting), control
// (controllers, clock and timers, lighting, look ats, markers, effects), sfx (placed sounds, one shots, streams, sky
// dome, script2), region (regions, path objects, pinata counts, script2 and effects), pinata_astar (the pinata A*
// searches, passability map and triggers), pinata_target (targets and fences), pinata_foodsource (food sources and
// the pinata searches) and pinata_saving. scene_access.h has the scene's fields other modules read inline.

#include "game/scene/scene_access.h"
#include "game/scene/scene_astar.h"
#include "game/scene/scene_control.h"
#include "game/scene/scene_main.h"
#include "game/scene/scene_misc.h"
#include "game/scene/scene_obj.h"
#include "game/scene/scene_pinata.h"
#include "game/scene/scene_pinata_astar.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/scene/scene_pinata_saving.h"
#include "game/scene/scene_pinata_target.h"
#include "game/scene/scene_region.h"
#include "game/scene/scene_sfx.h"
#include "game/scene/scene_types.h"
