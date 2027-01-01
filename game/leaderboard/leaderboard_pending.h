#pragma once

// leaderboard, native: what the leaderboard read and write call that has no native version yet. Declared only, with
// the address each stands for; where another pending header already declares one, the declaration here is the same.
// The online service's calls are in game/live/live_online_pending.h.

namespace detip::native::app {

// Me_24's seconds (0x82C34530, the tick counter's word at +8): the game clock. Read inline. (As in db_pending.h.)
float appGetGameSeconds();

}  // namespace detip::native::app
