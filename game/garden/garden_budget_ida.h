#pragma once

// garden budget (from the IDB), native (stage 2): the budget's space checks and the shop's purchase check (retail
// 0x824DC380, 0x824DD4B0, 0x824DD508 and 0x824DD5D8, never decompiled in stage 1 game/garden/garden_budget.cpp,
// converted straight from the IDB).

#include <cstdint>

namespace detip::native::garden {

int32_t SpaceCheck1(int32_t tag, int32_t type);
int32_t CheckSpace();
int32_t SpaceCheck2(uint32_t kind);
int32_t gardenBudgetGetCanBuyFromShop(int32_t tag);

}  // namespace detip::native::garden
