// cheats, native only: Unlimited Coins, Pimp My Tools (cheats.h, cheats_player.h, docs/native_cheats.md). Stage 1's
// src/modding/cheats/cheats_player.cpp, at the same points of the game's logic.
//
// Unlimited Coins. The game has the cheat already for the just for fun mode's tutorial player (player_credits.cpp): its
// balance never changes and it affords anything. The cheat is that for spending only: nothing is taken
// (playerCreditsDebit) and every price is affordable (playerCreditsGetCanAfford, and the shop's own test of the paying
// player's coins), while what the player earns still comes in. The balance is neither emptied nor topped up.
//
// A shop's checkout settles as items are marked and unmarked (cursor_marker_shop.cpp): marking bills the player (a
// purchase taken, a sale paid), unmarking undoes it (the purchase given back, the sale's pay taken back). Undoing a
// purchase the cheat never took would hand out coins, and refusing to take back a sale's pay would let marking and
// unmarking print them, so while an item is unmarked (CoinsUnbilling) a purchase's refund is held back and a sale's pay
// is taken back as the game does.
//
// Pimp My Tools. The best watering can (One Pour Wonder, stat 9025 at 6), shovel head (Dastardos, 9027 at 5) and handle
// (Platinum, 9028 at 6), and the game's four packets (the bits 1 to 4 of stat 9026), given the game's own way: the stat
// set through the player's message 648 (supportPinataMsg_Send_CheekilySetPlayerStat), whose setter runs the tool
// upgrades (meProcessToolUpgrades: the journal's entries and the tool's models) and, for a packet, adds the bit named.
// While on and in a garden, whatever is missing is given: when it is turned on, on every garden visit and every two
// seconds after. What is given is the player's, saved with the profile like a purchase: turning the cheat off takes
// nothing back. Every mod's packet a shop sells is given too, as if bought in the garden.

#include "game/cheats/cheats_player.h"

#include <cstdint>

#include "game/cheats/cheats.h"
#include "game/cheats/cheats_groups.h"
#include "game/garden/garden.h"
#include "game/modding/packets/packet_owning.h"
#include "game/modding/packets/packets.h"
#include "game/player/player.h"
#include "game/support/support_pinata/support_pinata_msg_ida.h"
#include "game/support/support_pinata_msg.h"
#include "platform/platform_log.h"

namespace detip::native::cheats {

namespace {

// Unlimited Coins

// What an unmarking now undoes.
enum Undoing : int { kUndoingNothing, kUndoingPurchase, kUndoingSale };
int g_undoing = kUndoingNothing;
bool g_coinsLogged = false;

// The first spending the cheat leaves out, logged once a run.
void NoteCoins(const char* what) {
  if (!g_coinsLogged) {
    g_coinsLogged = true;
    platform::LogInfo("cheats: Unlimited Coins: {}, the first of this run", what);
  }
}

// Pimp My Tools

struct Upgrade {
  uint32_t stat;
  uint32_t best;
};
constexpr Upgrade kBestUpgrades[] = {
    {9025, 6},  // the watering can: Rusty, Tin, Gold, Glass, Everpour 5000, One Pour Wonder
    {9027, 5},  // the shovel head: Freebie, Seed, Pond, Treecutter, Dastardos
    {9028, 6},  // the shovel handle: Freebie, Iron, Bronze, Silver, Gold, Platinum
};
constexpr uint32_t kPacketStat = 9026;
constexpr uint32_t kPackets = 4;  // Grass, Long Grass, Sand, Snow: bits 1 to 4
constexpr uint32_t kCheckEvery = 120;  // garden frames

struct Tools {
  bool given = false;  // given since the cheat was turned on, in this visit
  const garden::gardenMain_s* visit = nullptr;
  uint32_t frames = 0;
};
Tools g_tools;

// Gives what the player lacks; how many things it gave.
uint32_t GiveMissing(player::playerInst_s* player) {
  uint32_t given = 0;
  for (const Upgrade& upgrade : kBestUpgrades) {
    if (support::supportPinataMsg_Send_QueryPlayerStatForPlayer(upgrade.stat, player) < upgrade.best) {
      support::supportPinataMsg_Send_CheekilySetPlayerStat(upgrade.stat, upgrade.best);
      ++given;
    }
  }
  for (uint32_t packet = 1; packet <= kPackets; ++packet) {
    if ((support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kPacketStat, player) & (1u << packet)) == 0) {
      support::supportPinataMsg_Send_CheekilySetPlayerStat(kPacketStat, packet);
      ++given;
    }
  }
  for (const modding::packets::Packet& packet : modding::packets::Packets()) {
    if (!modding::packets::IsOwned(packet)) {
      modding::packets::Own(packet);
      ++given;
    }
  }
  return given;
}

void TickPimpMyTools(const garden::gardenMain_s* gardenMain) {
  if (!cheatsOn(Cheat::kPimpMyTools)) {
    g_tools.given = false;
    return;
  }
  player::playerInst_s* player = player::playerInstGetCurrentPlayer();
  if (player == nullptr) {
    return;
  }
  const bool due = !g_tools.given || gardenMain != g_tools.visit || ++g_tools.frames >= kCheckEvery;
  if (!due) {
    return;
  }
  g_tools = {.given = true, .visit = gardenMain, .frames = 0};
  if (const uint32_t given = GiveMissing(player); given != 0) {
    platform::LogInfo("cheats: Pimp My Tools gave the player {} tools and packets", given);
  }
}

}  // namespace

bool cheatsCoinsDebitFree() {
  if (!cheatsOn(Cheat::kUnlimitedCoins) || g_undoing == kUndoingSale) {
    return false;
  }
  NoteCoins("a debit left untaken");
  return true;
}

bool cheatsCoinsCreditHeld() {
  return cheatsOn(Cheat::kUnlimitedCoins) && g_undoing == kUndoingPurchase;
}

bool cheatsCoinsAffordAnything() {
  return cheatsOn(Cheat::kUnlimitedCoins);
}

CoinsUnbilling::CoinsUnbilling(bool sale) : outer_(g_undoing) {
  g_undoing = sale ? kUndoingSale : kUndoingPurchase;
}

CoinsUnbilling::~CoinsUnbilling() {
  g_undoing = outer_;
}

void cheatsPlayerGardenTick(garden::gardenMain_s* gardenMain) {
  if (gardenMain != garden::gardenMainGetGarden()) {
    return;
  }
  TickPimpMyTools(gardenMain);
}

}  // namespace detip::native::cheats
