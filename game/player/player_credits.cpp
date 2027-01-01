// player_credits, native: a player's balance of chocolate coins (stage 1 game/player/player_credits.cpp), capped at
// 0x7FFFFFFF. The tutorial player of the just for fun mode has unlimited coins: its balance never changes.

#include <algorithm>

#include "core/native.h"
#include "game/cheats/cheats_player.h"
#include "game/player/player.h"
#include "game/player/player_support.h"

namespace detip::native::player {

namespace {

constexpr uint32_t kMaxCredits = 0x7FFFFFFFu;
constexpr uint32_t kNoCost = 0xFFFFFFFFu;

}  // namespace

// playerCreditsCredit(player, amount): amount added, cut so the balance does not pass the cap or wrap.
void playerCreditsCredit(playerInst_s* player, uint32_t amount) {
  if (IsJustForFunPlayer(player)) {
    return;
  }
  if (cheats::cheatsCoinsCreditHeld()) {  // native only: the cheat Unlimited Coins (game/cheats)
    return;
  }
  const uint32_t balance = player->credits;
  const uint32_t sum = balance + amount;
  if (sum > kMaxCredits || sum < balance) {
    amount = kMaxCredits - balance;
  }
  playerCreditsSetBalance(player, balance + amount);
}
DETIP_NATIVE(sub_8252B960, playerCreditsCredit);

// playerCreditsDebit(player, amount): amount taken; more than the balance leaves it at 0.
void playerCreditsDebit(playerInst_s* player, uint32_t amount) {
  if (IsJustForFunPlayer(player) || amount == 0) {
    return;
  }
  if (cheats::cheatsCoinsDebitFree()) {  // native only: the cheat Unlimited Coins (game/cheats)
    return;
  }
  const uint32_t balance = player->credits;
  if (amount <= balance) {
    playerCreditsSetBalance(player, balance - amount);
    return;
  }
  player->credits = 0;
  if (balance != 0) {
    playerMainUpdateHighestAndLowestCredits(player);
  }
}
DETIP_NATIVE(sub_8252B9C0, playerCreditsDebit);

// playerCreditsSetBalance(player, balance): the balance set (capped); a change updates the highest and lowest balances
// of the players.
void playerCreditsSetBalance(playerInst_s* player, uint32_t balance) {
  const bool changed = player->credits != balance;
  if (IsJustForFunPlayer(player)) {
    return;
  }
  player->credits = std::min(balance, kMaxCredits);
  if (changed) {
    playerMainUpdateHighestAndLowestCredits(player);
  }
}
DETIP_NATIVE(sub_8252BA50, playerCreditsSetBalance);

// playerCreditsGetCanAfford(player, cost): whether the balance covers cost; -1 is never affordable, except for the just
// for fun player, who affords anything. The original tests the just for fun player twice; the second test (a cost of
// at most 999999999) can never be reached.
int32_t playerCreditsGetCanAfford(playerInst_s* player, uint32_t cost) {
  if (IsJustForFunPlayer(player)) {
    return 1;
  }
  if (cost == kNoCost) {
    return 0;
  }
  if (cheats::cheatsCoinsAffordAnything()) {  // native only: the cheat Unlimited Coins (game/cheats)
    return 1;
  }
  if (IsJustForFunPlayer(player)) {
    return cost <= kJustForFunCredits ? 1 : 0;
  }
  return player->credits >= cost ? 1 : 0;
}
DETIP_NATIVE(sub_8252BAC0, playerCreditsGetCanAfford);

}  // namespace detip::native::player
