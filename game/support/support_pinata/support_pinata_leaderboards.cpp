// support_pinata_leaderboards, native: the player's leaderboard values. Each of the 197 boards (an int board per pinata
// species or a time board, and the five player boards 0 to 4) keeps its row in the player's stats; a changed row is
// queued as pending, and the host writes the pending rows to Xbox Live in batches of five while a session runs.

#include <array>
#include <bit>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/game/game.h"
#include "game/live/live_online_pending.h"
#include "game/player/player.h"
#include "game/player/player_types.h"
#include "game/support/support_pinata_competition.h"
#include "game/support/support_pinata_label.h"
#include "game/support/support_pinata_label_pending.h"
#include "game/support/support_pinata_label_support.h"
#include "lib/libcmt/libcmt.h"
#include "ml/ml_fpu.h"

namespace detip::native::support {

using namespace pinata_label;

namespace {

constexpr int32_t kModeIdle = 1;
constexpr int32_t kModeActive = 2;
constexpr uint32_t kStateIdle = 0;
constexpr uint32_t kStateWriting = 1;
constexpr uint32_t kStateFlushing = 2;

constexpr int32_t kTagNamed = 1;  // a board whose name is its own text, not a species'
constexpr int32_t kBoardTagged = 2;
constexpr int32_t kTagLeaderboards = 23;  // the tag whose use opens the leaderboards

constexpr uint32_t kJustForFunScore = 9999;
constexpr uint32_t kJustForFunMoney = 999999999;

constexpr float kTimeDeadZoneLow = std::bit_cast<float>(0xBDCCCCCDu);  // 0x821614C8, -0.1
constexpr float kTimeDeadZoneHigh = std::bit_cast<float>(0x3DCCCCCDu);  // 0x8215C720, 0.1
constexpr float kTimeScale = std::bit_cast<float>(0xC47A0000u);         // 0x8210AA08, -1000
constexpr float kTimerUnset = -1.0f;                                    // 0x820F5ABC

// The localised texts' groups and the species board's name (0x8213EFFC, 0x8213F024, 0x8213F010).
constexpr const char* kColumnTable = "leaderboard_column";
constexpr const char* kNameTable = "leaderboard_title";
constexpr const char* kNameFormat = "PinataValue_type";
constexpr uint32_t kColumnNameCount = 9;

// The column types of the boards and their names (0x82BA4D60), the names the localised column titles are found by.
constexpr int32_t kColumnGamertag = 0;
constexpr int32_t kColumnRank = 1;
constexpr int32_t kColumnGardenValue = 2;
constexpr int32_t kColumnValue = 3;
constexpr int32_t kColumnPinataSpecies = 4;
constexpr int32_t kColumnPlayerLevel = 5;
constexpr int32_t kColumnTime = 6;
constexpr int32_t kColumnAwards = 7;
constexpr int32_t kColumnMoney = 8;
constexpr const char* kColumnNames[kColumnNameCount] = {"Gamertag", "Rank", "GardenValue", "Value", "PinataSpecies", "PlayerLevel", "Time", "Awards", "Money"};

// The first board whose third column is a value; the boards from the player boards up to it show a time.
constexpr uint32_t kFirstValueBoard = 100;

// The columns of each board (0x820D4BB8, 24 bytes a board): its index, how many columns it shows and their types, the
// rank and the gamertag first. Board 2 (the species board) shows the species before its value.
std::array<supportPinataLeaderboardColumns_s, kLeaderboardBoards> BuildColumns() {
  constexpr int32_t kPlayerBoardColumn[kLeaderboardPlayerBoards] = {kColumnPlayerLevel, kColumnGardenValue, kColumnPinataSpecies, kColumnAwards, kColumnMoney};
  std::array<supportPinataLeaderboardColumns_s, kLeaderboardBoards> table{};
  for (uint32_t board = 0; board < kLeaderboardBoards; ++board) {
    supportPinataLeaderboardColumns_s& columns = table[board];
    columns.board = board;
    columns.count = 3;
    columns.types[0] = kColumnRank;
    columns.types[1] = kColumnGamertag;
    if (board < kLeaderboardPlayerBoards) {
      columns.types[2] = kPlayerBoardColumn[board];
    } else {
      columns.types[2] = board < kFirstValueBoard ? kColumnTime : kColumnValue;
    }
  }
  table[2].count = 4;
  table[2].types[3] = kColumnValue;
  return table;
}

// The XUSER_PROPERTY ids of the column types 2 to 8 (type 4 is a 32 bit property, the rest 64 bit).
constexpr uint32_t kPropertyRating = 0x2000000C;
constexpr uint32_t kPropertyTag = 0x1000000D;
constexpr uint32_t kPropertyValue = 0x20000002;
constexpr uint32_t kPropertyTime = 0x2000000E;
constexpr uint32_t kPropertyA = 0x20000012;
constexpr uint32_t kPropertyB = 0x20000013;
constexpr uint32_t kProperties[] = {kPropertyRating, kPropertyRating, 0, kPropertyValue, kPropertyTime, kPropertyA, kPropertyB};
constexpr uint32_t kKindTag = 2;
constexpr uint32_t kKindTime = 4;
constexpr uint32_t kKindLast = 6;

// The player the boards are kept for: the tutorial's player during the tutorial or just for fun when there is one,
// else the local player.
player::playerInst_s* BoardPlayer() {
  return player::playerInstGetCurrentPlayer();
}

// Whether just for fun runs with a tutorial player: its rows are never sent.
bool JustForFunWithPlayer() {
  return player::playerInstGetJustForFunFlag() != 0 && player::playerInstGetTutorialPlayer() != nullptr;
}

// The player's rows: its profile's most valuable lists (the profile's +48), one a board. A list's first entry holds its
// value (or time, and board 2's tag); its update flag is the row's pending word.
player::playerMVPInst_s* PlayerRows(const player::playerInst_s* player) {
  return player::playerInstGetProfile(player)->mvp;
}

// The first entry of a board's list, null when the list is empty.
const player::playerMVPEntry_s* FirstEntry(const player::playerMVPList_s& row) {
  return row.entries.top != row.entries.base ? reinterpret_cast<const player::playerMVPEntry_s*>(row.entries.base.get()) : nullptr;
}

const supportPinataLeaderboardBoard_s& Board(uint32_t board) {
  return supportPinataLeaderboardsGetBoards()[board];
}

// The pending row of a board, appended when there is none.
supportPinataLeaderboardPendingRow_s* PendingRow(int32_t board) {
  supportPinataLeaderboardWrites_s* writes = supportPinataLeaderboardsGetWrites();
  const int32_t count = static_cast<int32_t>(writes->pendingCount);
  int32_t index = -1;
  for (int32_t i = 0; i < count; ++i) {
    if (writes->pending[i].board == board) {
      index = i;
      break;
    }
  }
  if (index == -1) {
    index = count;
    writes->pendingCount = static_cast<uint32_t>(count + 1);
  }
  return &writes->pending[index];
}

// The leaderboard write's property memory freed, its XUID and count cleared and its overlapped cleared.
void ResetWrite(leaderboard::leaderboardWrite_s* write) {
  leaderboard::meFreeAllPropertyMem(write);
  write->viewCount = 0;
  write->xuid = 0;
  std::memset(&write->overlapped, 0, sizeof(write->overlapped));
}

// Whether the session's mode lets the leaderboards be written (2, 3, 4 or 6).
bool IsRankedMode(int32_t mode) {
  return mode == 2 || mode == 3 || mode == 4 || mode == 6;
}

// A board's row queued from the player's stats: an int board's value, a time board's seconds (a time within a tenth
// of zero clears it instead).
void QueueBoard(uint32_t board) {
  int32_t tag = 0;
  if (Board(board).isInt != 0) {
    uint32_t value = 0;
    if (supportPinataLeaderboardsGetIntRow(board, &value, &tag) != 0) {
      supportPinataLeaderboardsQueueInt(static_cast<int32_t>(board), value, tag);
    }
    return;
  }
  float seconds = 0.0f;
  if (supportPinataLeaderboardsGetTimeRow(board, &seconds, &tag) == 0) {
    return;
  }
  const float time = seconds;
  if (time < kTimeDeadZoneLow || time > kTimeDeadZoneHigh) {
    supportPinataLeaderboardsQueueTime(static_cast<int32_t>(board), time, tag);
  } else {
    supportPinataLeaderboardsClearPending(board);
  }
}

// Whether the leaderboards' loc text is loaded: its aid starts "aid_".
bool TextReady() {
  return std::memcmp(supportPinataLeaderboardsGetTextAid(), "aid_", 4) == 0;
}

constexpr uint32_t kTextAidSize = 128;
constexpr char kTextRefName[] = "leaderboardtext";  // 0x8213EFEC

// The leaderboards' loc text aid (the guest's 128 bytes at 0x83D1DC28, after the writes), a module global natively.
char g_textAid[kTextAidSize];

}  // namespace

// supportPinataLeaderboardsGetTextAid() (native only): the leaderboards' loc text aid, ready once it starts "aid_".
const char* supportPinataLeaderboardsGetTextAid() {
  return g_textAid;
}

// supportPinataLeaderboardsInit() (native only, no guest symbol: retail inlines it in gameLiveMainInit): the leaderboard
// text's aid from its asset ref; the reads cleared (reading idle, no readers); the writes cleared (writing idle, no
// writers, a board a tick) and then made idle; and the competition workspace reset.
void supportPinataLeaderboardsInit() {
  char aid[kTextAidSize];
  g_textAid[0] = 0;
  game::gameAssetRefGetAidString(kTextRefName, aid);
  libcmt::strncpy_s(g_textAid, kTextAidSize, aid, kTextAidSize - 1);
  supportPinataLeaderboardReads_s* const reads = supportPinataLeaderboardsGetReads();
  std::memset(static_cast<void*>(reads), 0, sizeof(*reads));
  reads->users = 0;
  reads->mode = kModeIdle;
  // The original clears the writes, then again from their +168 to their board count; the second clear finds zeros.
  supportPinataLeaderboardWrites_s* const writes = supportPinataLeaderboardsGetWrites();
  std::memset(static_cast<void*>(writes), 0, sizeof(*writes));
  writes->mode = 0;
  writes->users = 0;
  writes->boardsPerTick = 1;
  supportPinataLeaderboardsSetWriteMode(kModeIdle);
  supportPinataCompetitionWorkspace_s* const competition = supportPinataCompetitionGetWorkspace();
  competition->state = 0;
  competition->joining = 0;
  competition->lobby = nullptr;
  competition->lobbyState1 = 0;
  competition->lobbyState2 = 0xFFFFFFFFu;
  competition->invite = 1;
  competition->mode = 2;
  competition->laps = 0;
  competition->manager = nullptr;
  competition->kind = 1;
  competition->contexts.unknown_40 = 0;
  competition->padLocked = 0;
  std::memset(competition->shared, 0, sizeof(competition->shared));
}

// The leaderboard writes (the guest's at 0x83D1D1A8), a module global natively.
supportPinataLeaderboardWrites_s* supportPinataLeaderboardsGetWrites() {
  static supportPinataLeaderboardWrites_s writes{};
  return &writes;
}

// supportPinataLeaderboardsWriteGetUsers() (native only): the writes' count of the leaderboards write controllers in
// flight, which the controllers keep (the guest's word at 0x83D1D1A8 + 164, read and written inline).
int32_t* supportPinataLeaderboardsWriteGetUsers() {
  return &supportPinataLeaderboardsGetWrites()->users;
}

// supportPinataLeaderboardsSetReadMode(mode): the reads cleared when leaving mode 2, their requests stopped when
// entering it. Whether it changed.
uint32_t supportPinataLeaderboardsSetReadMode(int32_t mode) {
  supportPinataLeaderboardReads_s* reads = supportPinataLeaderboardsGetReads();
  const int32_t old = reads->mode;
  if (mode == old) {
    return 0;
  }
  if (old == kModeActive) {
    for (supportPinataLeaderboardRequest_s& request : reads->requests) {
      leaderboard::leaderboardReadClear(&request.read);
    }
  }
  reads->mode = mode;
  if (mode == kModeActive) {
    for (supportPinataLeaderboardRequest_s& request : reads->requests) {
      request.started = 0;
    }
  }
  return 1;
}
DETIP_NATIVE(sub_82581D00, supportPinataLeaderboardsSetReadMode);

// supportPinataLeaderboardsQueueInt(board, value, tag): an int board's row queued as pending: the value and the base
// tag of the tag. Returns the base tag.
int32_t supportPinataLeaderboardsQueueInt(int32_t board, uint32_t value, int32_t tag) {
  const int32_t baseTag = supportPinataAnimalGetBaseTag(tag);
  supportPinataLeaderboardPendingRow_s* row = PendingRow(board);
  row->board = board;
  row->value = value;
  row->tag = baseTag;
  return baseTag;
}
DETIP_NATIVE(sub_82581D88, supportPinataLeaderboardsQueueInt);

// supportPinataLeaderboardsQueueTime(board, seconds, tag): a time board's row queued as pending: the seconds as -1000
// times them, and the tag.
void supportPinataLeaderboardsQueueTime(int32_t board, float seconds, int32_t tag) {
  supportPinataLeaderboardPendingRow_s* row = PendingRow(board);
  row->time = seconds * kTimeScale;
  row->board = board;
  row->tag = tag;
}
DETIP_NATIVE(sub_82581E20, supportPinataLeaderboardsQueueTime);

// supportPinataLeaderboardsQueueAll(): every board's row queued from the player's stats.
void supportPinataLeaderboardsQueueAll() {
  for (uint32_t board = 0; board < kLeaderboardBoards; ++board) {
    QueueBoard(board);
  }
}
DETIP_NATIVE(sub_82581EA8, supportPinataLeaderboardsQueueAll);

// supportPinataLeaderboardsQueueSome(): this tick's boards queued: as many as the boards per tick, going round all 197.
void supportPinataLeaderboardsQueueSome() {
  supportPinataLeaderboardWrites_s* writes = supportPinataLeaderboardsGetWrites();
  for (uint32_t done = 0; done < writes->boardsPerTick; ++done) {
    const uint32_t next = writes->nextBoard;
    writes->nextBoard = next + 1;
    QueueBoard(next % kLeaderboardBoards);
  }
}
DETIP_NATIVE(sub_82581F78, supportPinataLeaderboardsQueueSome);

// supportPinataLeaderboardsGetIntRow(board, value, tag): the int row of a board for the board player: the player boards
// 0 (score), 1 (the session board, on the host), 4 (money) told to the MVP list off a client first. 0 without a player
// or for board 1 outside a hosted session.
uint32_t supportPinataLeaderboardsGetIntRow(uint32_t board, uint32_t* value, int32_t* tag) {
  player::playerInst_s* player = BoardPlayer();
  if (player == nullptr) {
    return 0;
  }
  player::playerMVPInst_s* rows = PlayerRows(player);
  const bool justForFun = player::playerInstGetJustForFunFlag() != 0 && player::playerInstGetTutorialPlayer() == player;
  uint32_t rowBoard = board;
  switch (board) {
    case 0: {
      const uint32_t score = justForFun ? kJustForFunScore : player::playerInstGetScore(player);
      if (!IsClient()) {
        player::mePlayerMVPValueChanged(rows, 0u, static_cast<int32_t>(score), nullptr);
      }
      rowBoard = 0;
      break;
    }
    case 1: {
      live::liveSessionInst_s* session = live::liveSessionsGetCurrent();
      if (session == nullptr) {
        return 0;
      }
      if (live::liveSessionInstGetState(session) != 0 && live::liveSessionInstGetHosting(session) == 0) {
        return 0;
      }
      if (!IsClient()) {
        player::mePlayerMVPValueChanged(rows, 1u, static_cast<int32_t>(player::playerInstGetSessionBoardValue(player)), nullptr);
      }
      rowBoard = 1;
      break;
    }
    case 3:
      rowBoard = 3;
      break;
    case 4: {
      const uint32_t money = justForFun ? kJustForFunMoney : player::playerInstGetMoney(player);
      if (!IsClient()) {
        player::mePlayerMVPValueChanged(rows, 4u, static_cast<int32_t>(money), nullptr);
      }
      rowBoard = 4;
      break;
    }
    default:
      break;
  }
  return supportPinataLeaderboardsReadRow(rows, static_cast<int32_t>(rowBoard), value, tag);
}
DETIP_NATIVE(sub_82582098, supportPinataLeaderboardsGetIntRow);

// supportPinataLeaderboardsReadRow(rows, board, value, tag): a row read from the player's rows: its value (0 for an
// empty row), its tag (board 2's own tag, 1 when empty, else the board's), and whether it is pending (never in just
// for fun with a tutorial player).
uint32_t supportPinataLeaderboardsReadRow(player::playerMVPInst_s* rows, int32_t board, uint32_t* value, int32_t* tag) {
  const player::playerMVPList_s& row = rows->lists[board];
  const player::playerMVPEntry_s* first = FirstEntry(row);
  *value = first != nullptr ? static_cast<uint32_t>(first->data.intValue) : 0u;
  if (board == kBoardTagged) {
    *tag = first != nullptr ? first->tag : 1;
  } else {
    *tag = Board(static_cast<uint32_t>(board)).tag;
  }
  if (JustForFunWithPlayer()) {
    return 0;
  }
  return row.requiresLeaderboardUpdate;
}
DETIP_NATIVE(sub_82582258, supportPinataLeaderboardsReadRow);

// supportPinataLeaderboardsGetTimeRow(board, seconds, tag): the time row of a board for the board player: its seconds
// (0 for an empty row) and the board's tag, and whether it is pending. The player boards 0, 1, 3 and 4 have none.
uint32_t supportPinataLeaderboardsGetTimeRow(uint32_t board, float* seconds, int32_t* tag) {
  const bool justForFun = player::playerInstGetJustForFunFlag() != 0;
  const player::playerInst_s* tutorialPlayer = player::playerInstGetTutorialPlayer();
  player::playerInst_s* player = BoardPlayer();
  if (player == nullptr) {
    return 0;
  }
  player::playerMVPInst_s* rows = PlayerRows(player);
  if (board <= 4 && board != 2) {
    return 0;
  }
  const player::playerMVPList_s& row = rows->lists[board];
  float time = 0.0f;
  const player::playerMVPEntry_s* first = FirstEntry(row);
  if (first != nullptr) {
    time = first->data.floatTime;
  }
  *seconds = time;
  *tag = Board(board).tag;
  if (justForFun && tutorialPlayer != nullptr) {
    return 0;
  }
  return row.requiresLeaderboardUpdate;
}
DETIP_NATIVE(sub_825822F0, supportPinataLeaderboardsGetTimeRow);

// supportPinataLeaderboardsTickWrite(): the leaderboard write ticked: idle, it starts a batch once the session is a
// ranked one with a signed in Live user and the write timer allows; writing, it flushes when done (or goes idle on a
// failure); flushing, it clears the written rows' pending flags and drops them from the pending rows.
void supportPinataLeaderboardsTickWrite() {
  supportPinataLeaderboardWrites_s* writes = supportPinataLeaderboardsGetWrites();
  const uint32_t state = writes->state;
  if (state == kStateIdle) {
    live::liveSessionInst_s* session = live::liveSessionsGetDefault();
    if (session == nullptr) {
      return;
    }
    if (!IsRankedMode(live::liveSessionInstGetState(session))) {
      return;
    }
    if (live::liveSessionInstGetUser(session) == 0 || live::liveUserGroupGetSignedInUser() == -1) {
      return;
    }
    const float timer = *leaderboard::leaderboardGetNextWriteTime();
    if (!(timer == kTimerUnset) && !(timer < app::appGetGameSeconds())) {
      return;
    }
    if (writes->pendingCount == 0) {
      return;
    }
    writes->state = kStateWriting;
    supportPinataLeaderboardsWriteNextBatch();
    return;
  }
  if (state >= 3) {
    return;
  }
  leaderboard::leaderboardWriteTick(&writes->write);
  const int32_t result = writes->write.state;
  if (result != 0) {
    if (result == leaderboard::kWriteFailed) {
      writes->state = kStateIdle;
    }
    return;
  }
  if (state == kStateWriting) {
    live::liveSessionInst_s* session = live::liveSessionsGetDefault();
    if (session == nullptr) {
      return;
    }
    if (IsRankedMode(live::liveSessionInstGetState(session))) {
      supportPinataLeaderboardsSetWriteState(kStateFlushing);
    }
    return;
  }
  // Retail quirk: the board player is not checked for null here.
  player::playerMVPInst_s* rows = PlayerRows(BoardPlayer());
  uint32_t written = writes->batchCount;
  for (uint32_t i = 0; i < written; ++i) {
    rows->lists[writes->batch[i].board].requiresLeaderboardUpdate = 0;
    written = writes->batchCount;
  }
  uint32_t left = writes->pendingCount - written;
  writes->pendingCount = left;
  for (uint32_t i = 0; i < left; ++i) {
    supportPinataLeaderboardPendingRow_s* dst = &writes->pending[i];
    const supportPinataLeaderboardPendingRow_s* src = &writes->pending[written + i];
    if (dst != src) {
      *dst = *src;
      left = writes->pendingCount;
    }
  }
  writes->state = kStateIdle;
}
DETIP_NATIVE(sub_825823D8, supportPinataLeaderboardsTickWrite);

// supportPinataLeaderboardsSetWriteState(state): writing starts the next batch; flushing sets the write up again for
// the session's user and flushes the session's stats, failing the write unless the flush is pending.
void supportPinataLeaderboardsSetWriteState(uint32_t state) {
  supportPinataLeaderboardWrites_s* writes = supportPinataLeaderboardsGetWrites();
  writes->state = state;
  if (static_cast<int32_t>(state) == static_cast<int32_t>(kStateWriting)) {
    supportPinataLeaderboardsWriteNextBatch();
    return;
  }
  if (static_cast<int32_t>(state) != static_cast<int32_t>(kStateFlushing)) {
    return;
  }
  leaderboard::leaderboardWrite_s* write = &writes->write;
  ResetWrite(write);
  write->state = 0;
  const uint32_t user = live::liveSessionInstGetUser(live::liveSessionsGetDefault());
  leaderboard::leaderboardWriteSetup(write, &user);
  std::memset(&write->overlapped, 0, sizeof(write->overlapped));
  write->state = 2;
  const uint32_t result = platform::online::SessionFlushStats(*write->session, &write->overlapped);
  write->result = result;
  if (result != platform::kIoPending) {
    leaderboard::meSetState(write, 3u);
  }
}
DETIP_NATIVE(sub_82582648, supportPinataLeaderboardsSetWriteState);

// supportPinataLeaderboardsSetWriteMode(mode): the write reset when leaving mode 2, every board queued when entering
// it. Whether it changed.
uint32_t supportPinataLeaderboardsSetWriteMode(int32_t mode) {
  supportPinataLeaderboardWrites_s* writes = supportPinataLeaderboardsGetWrites();
  const int32_t old = writes->mode;
  if (mode == old) {
    return 0;
  }
  if (old == kModeActive) {
    ResetWrite(&writes->write);
    writes->write.state = 0;
  }
  writes->mode = mode;
  if (mode == kModeActive) {
    supportPinataLeaderboardsQueueAll();
    writes->state = kStateIdle;
  }
  return 1;
}
DETIP_NATIVE(sub_82582A20, supportPinataLeaderboardsSetWriteMode);

// supportPinataLeaderboardsClearPending(board): the board player's row of the board no longer pending.
void supportPinataLeaderboardsClearPending(uint32_t board) {
  player::playerInst_s* player = BoardPlayer();
  if (player == nullptr) {
    return;
  }
  PlayerRows(player)->lists[board].requiresLeaderboardUpdate = 0;
}
DETIP_NATIVE(sub_82582AC0, supportPinataLeaderboardsClearPending);

// supportPinataLeaderboardsTick(): the leaderboards ticked with a board player: the reads in read mode 2, the queue and
// the write in write mode 2.
void supportPinataLeaderboardsTick() {
  if (BoardPlayer() != nullptr && supportPinataLeaderboardsGetReads()->mode == kModeActive) {
    supportPinataLeaderboardsTickRead();
  }
  if (BoardPlayer() != nullptr && supportPinataLeaderboardsGetWrites()->mode == kModeActive) {
    supportPinataLeaderboardsQueueSome();
    supportPinataLeaderboardsTickWrite();
  }
}
DETIP_NATIVE(sub_82582B28, supportPinataLeaderboardsTick);

// supportPinataLeaderboardsCanShow(): whether the leaderboards can be shown: their tag is usable, the user is signed in
// to Live and there is a board player.
uint32_t supportPinataLeaderboardsCanShow() {
  if (supportPinataTagIsUsable(kTagLeaderboards) == 0) {
    return 0;
  }
  const int32_t user = live::liveUserGroupGetSignedInUser();
  if (user == -1 || live::liveUserGroupGetSignInState(static_cast<uint32_t>(user)) != live::kUserSignedInLive) {
    return 0;
  }
  return BoardPlayer() != nullptr ? 1u : 0u;
}
DETIP_NATIVE(sub_82582BF8, supportPinataLeaderboardsCanShow);

// supportPinataLeaderboardsGetLeaderboardFromAnimal(tag): the int board of the tag's species, 197 for none.
uint32_t supportPinataLeaderboardsGetLeaderboardFromAnimal(int32_t tag) {
  const int32_t baseTag = supportPinataAnimalGetBaseTag(tag);
  for (uint32_t board = 0; board < kLeaderboardBoards; ++board) {
    const supportPinataLeaderboardBoard_s& entry = Board(board);
    if (entry.tag == baseTag && entry.isInt != 0) {
      return board;
    }
  }
  return kLeaderboardBoards;
}
DETIP_NATIVE(sub_82582CA8, supportPinataLeaderboardsGetLeaderboardFromAnimal);

// supportPinataLeaderboardsGetColumnCount(tag): the time board of the tag's species, 197 for none (the name is the
// original's).
uint32_t supportPinataLeaderboardsGetColumnCount(int32_t tag) {
  const int32_t baseTag = supportPinataAnimalGetBaseTag(tag);
  for (uint32_t board = 0; board < kLeaderboardBoards; ++board) {
    const supportPinataLeaderboardBoard_s& entry = Board(board);
    if (entry.tag == baseTag && entry.isInt == 0) {
      return board;
    }
  }
  return kLeaderboardBoards;
}
DETIP_NATIVE(sub_82582D20, supportPinataLeaderboardsGetColumnCount);

// The leaderboard tables, constant data of the original: the columns of each board and the column types' names.
const supportPinataLeaderboardColumns_s* supportPinataLeaderboardsGetColumns() {
  static const std::array<supportPinataLeaderboardColumns_s, kLeaderboardBoards> table = BuildColumns();
  return table.data();
}

const supportPinataLeaderboardColumnName_s* supportPinataLeaderboardsGetColumnNames() {
  static const std::array<supportPinataLeaderboardColumnName_s, kColumnNameCount> names = [] {
    std::array<supportPinataLeaderboardColumnName_s, kColumnNameCount> built{};
    for (uint32_t i = 0; i < kColumnNameCount; ++i) {
      built[i].type = static_cast<int32_t>(i);
      built[i].text = kColumnNames[i];
    }
    return built;
  }();
  return names.data();
}

// supportPinataLeaderboardsGetColumnName(board, column): the localised name of a board's column, null before the text
// is loaded.
const char16_t* supportPinataLeaderboardsGetColumnName(uint32_t board, uint32_t column) {
  if (!TextReady()) {
    return nullptr;
  }
  const int32_t type = supportPinataLeaderboardsGetColumns()[board].types[column];
  const char* name = nullptr;
  const supportPinataLeaderboardColumnName_s* names = supportPinataLeaderboardsGetColumnNames();
  for (uint32_t i = 0; i < kColumnNameCount && name == nullptr; ++i) {
    if (names[i].type == type) {
      name = names[i].text.get();
    }
  }
  return ui::uiLocTextGetText(supportPinataLeaderboardsGetTextAid(), kColumnTable, name);
}
DETIP_NATIVE(sub_82582D98, supportPinataLeaderboardsGetColumnName);

// supportPinataLeaderboardsGetName(board): the localised name of a board: its own text for a named board, else the
// board format filled with its species' name. Null before the text is loaded.
const char16_t* supportPinataLeaderboardsGetName(uint32_t board) {
  if (!TextReady()) {
    return nullptr;
  }
  const supportPinataLeaderboardBoard_s& entry = Board(board);
  if (entry.tag == kTagNamed) {
    return ui::uiLocTextGetText(supportPinataLeaderboardsGetTextAid(), kNameTable, entry.name.get());
  }
  const char16_t* format = ui::uiLocTextGetText(supportPinataLeaderboardsGetTextAid(), kNameTable, kNameFormat);
  const char16_t* species = pinataobj::pinataobjGetLocName(entry.tag);
  char16_t* buffer = ui::uiGetTextBuffer();
  gl::glStringUnicodePrintf(buffer, ui::kTextBufferSize, format, species);
  return buffer;
}
DETIP_NATIVE(sub_82582E30, supportPinataLeaderboardsGetName);

// supportPinataLeaderboardsWriteNextBatch(): up to five pending rows copied into the batch and turned into a
// leaderboard write for the session's user: each row's board with its columns' properties (its value, its tag, or its
// time in whole seconds), then the write started.
void supportPinataLeaderboardsWriteNextBatch() {
  supportPinataLeaderboardWrites_s* writes = supportPinataLeaderboardsGetWrites();
  uint32_t count = writes->pendingCount;
  writes->batchCount = count;
  if (count > kLeaderboardBatch) {
    count = kLeaderboardBatch;
    writes->batchCount = count;
  }
  const uint32_t signedIn = static_cast<uint32_t>(live::liveUserGroupGetSignedInUser());
  const uint32_t user = live::liveSessionInstGetUser(live::liveSessionsGetDefault());
  if (count != 0) {
    std::memcpy(writes->batch, writes->pending, count * sizeof(supportPinataLeaderboardPendingRow_s));
  }
  leaderboard::leaderboardWrite_s* write = &writes->write;
  ResetWrite(write);
  write->state = 0;
  leaderboard::leaderboardWriteSetup(write, &user);
  write->viewCount = writes->batchCount;
  write->xuid = live::liveUserGroupGetXuid(signedIn);
  leaderboard::meFreeAllPropertyMem(write);
  // A view a row (the guest's 12 byte XSESSION_VIEW_PROPERTIES; native sized here).
  write->views = static_cast<leaderboard::leaderboardWriteView_s*>(leaderboard::leaderboardWrite_meAlloc(write->viewCount * static_cast<uint32_t>(sizeof(leaderboard::leaderboardWriteView_s))));
  const supportPinataLeaderboardColumns_s* columnsTable = supportPinataLeaderboardsGetColumns();
  for (uint32_t i = 0; i < writes->batchCount; ++i) {
    const supportPinataLeaderboardPendingRow_s& row = writes->batch[i];
    const supportPinataLeaderboardColumns_s& columns = columnsTable[row.board];
    const uint32_t columnCount = columns.count;
    uint32_t numbers = 0;
    for (uint32_t c = 0; c < columnCount; ++c) {
      const int32_t type = columns.types[c];
      if (!(type < 2) && !(type > 8)) {
        ++numbers;
      }
    }
    const uint32_t boardId = Board(static_cast<uint32_t>(row.board)).viewId;
    leaderboard::leaderboardWriteSetNumProperties(write, boardId, numbers);
    for (uint32_t c = 0; c < columnCount; ++c) {
      const uint32_t kind = static_cast<uint32_t>(columnsTable[row.board].types[c]) - 2u;
      if (kind > kKindLast) {
        continue;
      }
      if (kind == kKindTag) {
        leaderboard::leaderboardStat_s* property = leaderboard::meFindProperty(write, boardId, kPropertyTag);
        if (property != nullptr) {
          property->nData = row.tag;
          property->type = leaderboard::kDataInt32;
        }
        continue;
      }
      int64_t value = 0;
      if (kind == kKindTime) {
        value = ml::fpu::ConvertToInt64TowardZero(row.time);
      } else {
        value = static_cast<int64_t>(row.value);
      }
      leaderboard::leaderboardStat_s* property = leaderboard::meFindProperty(write, boardId, kProperties[kind]);
      if (property != nullptr) {
        property->type = leaderboard::kDataInt64;
        property->i64Data = value;
      }
    }
  }
  leaderboard::meSetState(write, 1u);
}
DETIP_NATIVE(sub_82582730, supportPinataLeaderboardsWriteNextBatch);

}  // namespace detip::native::support
