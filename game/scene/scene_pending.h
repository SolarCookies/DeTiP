#pragma once

// scene, native: what the scene module calls that has no native version yet, through the pending header of each area
// (scene_<area>_pending.h). Each declaration carries the guest symbol or the guest address or offset it stands for.
// Where two areas need the same function they declare it word for word, so the area headers can be included together.

#include "game/scene/scene_astar_pending.h"
#include "game/scene/scene_control_pending.h"
#include "game/scene/scene_main_pending.h"
#include "game/scene/scene_misc_pending.h"
#include "game/scene/scene_obj_pending.h"
#include "game/scene/scene_pinata_astar_pending.h"
#include "game/scene/scene_pinata_foodsource_pending.h"
#include "game/scene/scene_pinata_pending.h"
#include "game/scene/scene_pinata_saving_pending.h"
#include "game/scene/scene_pinata_target_pending.h"
#include "game/scene/scene_region_pending.h"
#include "game/scene/scene_sfx_pending.h"
