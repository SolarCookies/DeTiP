#pragma once

// cheats, native only: the player cheats' calls from the game's own functions (cheats_player.cpp,
// docs/native_cheats.md). Pimp My Tools works from the garden's frame alone (cheatsPlayerGardenTick).

namespace detip::native::cheats {

// Unlimited Coins, from playerCreditsDebit: true when nothing is taken (the cheat is on, and the debit is not a sale's
// pay taken back as a shop's item is unmarked).
bool cheatsCoinsDebitFree();

// Unlimited Coins, from playerCreditsCredit: true when nothing is given (a purchase the cheat never charged for being
// given back as a shop's item is unmarked).
bool cheatsCoinsCreditHeld();

// Unlimited Coins, from playerCreditsGetCanAfford and the shop's own test of the paying player's coins: every price is
// affordable (but the -1 nothing is sold at), as for the just for fun mode's tutorial player.
bool cheatsCoinsAffordAnything();

// Unlimited Coins: a shop's item unmarked at the checkout, for as long as it lives (cursorMarkerShopUnBillPlayerForItem
// and cursorMarkerShopUnBillPlayerForSelectedItem). A purchase unmarked gets no refund of what the cheat never took; a
// sale unmarked takes its pay back as the game does, so marking and unmarking cannot make coins.
class CoinsUnbilling {
 public:
  explicit CoinsUnbilling(bool sale);
  ~CoinsUnbilling();
  CoinsUnbilling(const CoinsUnbilling&) = delete;
  CoinsUnbilling& operator=(const CoinsUnbilling&) = delete;

 private:
  int outer_;
};

}  // namespace detip::native::cheats
