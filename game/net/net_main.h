#pragma once

// net_main, native: the network module's start up (stage 1 game/net/net_main.cpp).

#include "game/net/net_types.h"

namespace detip::native::net {

void netMainInit();

// The scene controller's create, update and destroy packs (set up by netMainInit).
netPackInst_s* netMainGetSceneControlCreatePack();
netPackInst_s* netMainGetSceneControlUpdatePack();
netPackInst_s* netMainGetSceneControlDestroyPack();

}  // namespace detip::native::net
