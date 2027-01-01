// support_pinata_leaderboards_boards, native: the leaderboard boards table (the guest's constant data at 0x820D3940,
// 24 bytes a board, kLeaderboardBoards of them): each board's Live view id, its sort order (1 the highest first), the
// pinata species tag it ranks (1 for none), its name and whether it is an int board (else a time board). Transcribed
// from the retail executable; the names are copied into native blocks on first use so the table's pointers hold in
// both pointer modes.

#include <cstdint>
#include <cstring>

#include "core/native_alloc.h"
#include "game/support/support_pinata_label.h"
#include "game/support/support_pinata_label_types.h"

namespace detip::native::support {

namespace {

struct BoardRow {
  uint32_t viewId;
  uint32_t sortOrder;
  int32_t tag;
  const char* name;
  int32_t isInt;
};

constexpr BoardRow kBoards[kLeaderboardBoards] = {
    {93, 1, 1, "GardenerLevel", 1},  // 0
    {1, 1, 1, "GardenValue", 1},  // 1
    {7, 1, 1, "PinataValue", 1},  // 2
    {202, 1, 1, "GardenerAwards", 1},  // 3
    {203, 1, 1, "GardenerMoney", 1},  // 4
    {8, 0, 3, "MiniGame_ant", 0},  // 5
    {143, 0, 5, "MiniGame_badger", 0},  // 6
    {130, 0, 6, "MiniGame_bat", 0},  // 7
    {164, 0, 7, "MiniGame_bear", 0},  // 8
    {108, 0, 8, "MiniGame_beaver", 0},  // 9
    {191, 0, 9, "MiniGame_bee", 0},  // 10
    {197, 0, 10, "MiniGame_blackbutterfly", 0},  // 11
    {111, 0, 11, "MiniGame_bluebottle", 0},  // 12
    {192, 0, 12, "MiniGame_bluebutterfly", 0},  // 13
    {137, 0, 13, "MiniGame_boomslang", 0},  // 14
    {193, 0, 14, "MiniGame_brownbutterfly", 0},  // 15
    {186, 0, 15, "MiniGame_bushbaby", 0},  // 16
    {151, 0, 16, "MiniGame_buzzard", 0},  // 17
    {119, 0, 18, "MiniGame_canary", 0},  // 18
    {140, 0, 20, "MiniGame_cat", 0},  // 19
    {134, 0, 21, "MiniGame_chameleon", 0},  // 20
    {126, 0, 22, "MiniGame_chicken", 0},  // 21
    {167, 0, 24, "MiniGame_cow", 0},  // 22
    {154, 0, 26, "MiniGame_crocodile", 0},  // 23
    {138, 0, 27, "MiniGame_crow", 0},  // 24
    {155, 0, 28, "MiniGame_deer", 0},  // 25
    {149, 0, 30, "MiniGame_dog", 0},  // 26
    {165, 0, 33, "MiniGame_dragonfly", 0},  // 27
    {127, 0, 34, "MiniGame_duck", 0},  // 28
    {184, 0, 36, "MiniGame_eagle", 0},  // 29
    {183, 0, 38, "MiniGame_elephant", 0},  // 30
    {153, 0, 39, "MiniGame_firefly", 0},  // 31
    {168, 0, 40, "MiniGame_firesalamander", 0},  // 32
    {176, 0, 42, "MiniGame_flyingpig", 0},  // 33
    {117, 0, 43, "MiniGame_fox", 0},  // 34
    {120, 0, 44, "MiniGame_frog", 0},  // 35
    {139, 0, 52, "MiniGame_goose", 0},  // 36
    {112, 0, 54, "MiniGame_grasssnake", 0},  // 37
    {196, 0, 55, "MiniGame_greenbutterfly", 0},  // 38
    {129, 0, 58, "MiniGame_hedgehog", 0},  // 39
    {177, 0, 59, "MiniGame_hippo", 0},  // 40
    {163, 0, 60, "MiniGame_horse", 0},  // 41
    {174, 0, 62, "MiniGame_hydra", 0},  // 42
    {189, 0, 69, "MiniGame_lion", 0},  // 43
    {178, 0, 73, "MiniGame_mandrill", 0},  // 44
    {141, 0, 75, "MiniGame_mole", 0},  // 45
    {161, 0, 77, "MiniGame_monkey", 0},  // 46
    {121, 0, 79, "MiniGame_moth", 0},  // 47
    {113, 0, 80, "MiniGame_mouse", 0},  // 48
    {125, 0, 81, "MiniGame_newt", 0},  // 49
    {198, 0, 83, "MiniGame_orangebutterfly", 0},  // 50
    {175, 0, 87, "MiniGame_parrot", 0},  // 51
    {142, 0, 90, "MiniGame_pig", 0},  // 52
    {152, 0, 91, "MiniGame_pigeon", 0},  // 53
    {199, 0, 93, "MiniGame_pinkbutterfly", 0},  // 54
    {136, 0, 92, "MiniGame_poisonfrog", 0},  // 55
    {156, 0, 94, "MiniGame_pony", 0},  // 56
    {200, 0, 95, "MiniGame_purplebutterfly", 0},  // 57
    {118, 0, 96, "MiniGame_rabbit", 0},  // 58
    {148, 0, 97, "MiniGame_raccoon", 0},  // 59
    {201, 0, 100, "MiniGame_redbutterfly", 0},  // 60
    {150, 0, 108, "MiniGame_sheep", 0},  // 61
    {116, 0, 159, "MiniGame_snail", 0},  // 62
    {110, 0, 112, "MiniGame_sparrow", 0},  // 63
    {135, 0, 113, "MiniGame_spider", 0},  // 64
    {128, 0, 114, "MiniGame_squirrel", 0},  // 65
    {166, 0, 119, "MiniGame_swan", 0},  // 66
    {185, 0, 126, "MiniGame_unicorn", 0},  // 67
    {194, 0, 131, "MiniGame_whitebutterfly", 0},  // 68
    {162, 0, 133, "MiniGame_wolf", 0},  // 69
    {109, 0, 135, "MiniGame_Worm", 0},  // 70
    {195, 0, 137, "MiniGame_yellowbutterfly", 0},  // 71
    {179, 0, 138, "MiniGame_zebra", 0},  // 72
    {132, 0, 63, "MiniGame_zz1lemming", 0},  // 73
    {170, 0, 78, "MiniGame_zz1moose", 0},  // 74
    {145, 0, 89, "MiniGame_zz1penguin", 0},  // 75
    {181, 0, 88, "MiniGame_zz1polarbear", 0},  // 76
    {123, 0, 103, "MiniGame_zz1robin", 0},  // 77
    {158, 0, 136, "MiniGame_zz1yak", 0},  // 78
    {187, 0, 134, "MiniGame_zz1yeti", 0},  // 79
    {180, 0, 23, "MiniGame_zz2camel", 0},  // 80
    {122, 0, 45, "MiniGame_zz2gecko", 0},  // 81
    {131, 0, 61, "MiniGame_zz2hyena", 0},  // 82
    {169, 0, 84, "MiniGame_zz2ostrich", 0},  // 83
    {114, 0, 140, "MiniGame_zz2scarab", 0},  // 84
    {144, 0, 109, "MiniGame_zz2scorpion", 0},  // 85
    {157, 0, 129, "MiniGame_zz2vulture", 0},  // 86
    {146, 0, 19, "MiniGame_zz3armadillo", 0},  // 87
    {133, 0, 25, "MiniGame_zz3crab", 0},  // 88
    {188, 0, 53, "MiniGame_zz3gorilla", 0},  // 89
    {115, 0, 65, "MiniGame_zz3ladybird", 0},  // 90
    {171, 0, 85, "MiniGame_zz3owl", 0},  // 91
    {173, 0, 86, "MiniGame_zz3peacock", 0},  // 92
    {182, 0, 101, "MiniGame_zz3rhino", 0},  // 93
    {160, 0, 17, "MiniGame_zz3skunk", 0},  // 94
    {124, 0, 111, "MiniGame_zz3smallbird", 0},  // 95
    {190, 0, 121, "MiniGame_zz3tiger", 0},  // 96
    {147, 0, 123, "MiniGame_zz3turtle", 0},  // 97
    {172, 0, 130, "MiniGame_zz3walrus", 0},  // 98
    {159, 0, 132, "MiniGame_zz3warthog", 0},  // 99
    {66, 1, 3, "PinataValue_ant", 1},  // 100
    {55, 1, 5, "PinataValue_badger", 1},  // 101
    {65, 1, 6, "PinataValue_bat", 1},  // 102
    {41, 1, 7, "PinataValue_bear", 1},  // 103
    {46, 1, 8, "PinataValue_beaver", 1},  // 104
    {67, 1, 9, "PinataValue_bee", 1},  // 105
    {71, 1, 10, "PinataValue_blackbutterfly", 1},  // 106
    {11, 1, 11, "PinataValue_bluebottle", 1},  // 107
    {83, 1, 12, "PinataValue_bluebutterfly", 1},  // 108
    {61, 1, 13, "PinataValue_boomslang", 1},  // 109
    {84, 1, 14, "PinataValue_brownbutterfly", 1},  // 110
    {26, 1, 15, "PinataValue_bushbaby", 1},  // 111
    {51, 1, 16, "PinataValue_buzzard", 1},  // 112
    {72, 1, 18, "PinataValue_canary", 1},  // 113
    {58, 1, 20, "PinataValue_cat", 1},  // 114
    {64, 1, 21, "PinataValue_chameleon", 1},  // 115
    {75, 1, 22, "PinataValue_chicken", 1},  // 116
    {32, 1, 24, "PinataValue_cow", 1},  // 117
    {48, 1, 26, "PinataValue_crocodile", 1},  // 118
    {60, 1, 27, "PinataValue_crow", 1},  // 119
    {47, 1, 28, "PinataValue_deer", 1},  // 120
    {53, 1, 30, "PinataValue_dog", 1},  // 121
    {25, 1, 32, "PinataValue_dragon", 1},  // 122
    {37, 1, 33, "PinataValue_dragonfly", 1},  // 123
    {76, 1, 34, "PinataValue_duck", 1},  // 124
    {29, 1, 36, "PinataValue_eagle", 1},  // 125
    {30, 1, 38, "PinataValue_elephant", 1},  // 126
    {50, 1, 39, "PinataValue_firefly", 1},  // 127
    {92, 1, 40, "PinataValue_firesalamander", 1},  // 128
    {35, 1, 42, "PinataValue_flyingpig", 1},  // 129
    {80, 1, 43, "PinataValue_fox", 1},  // 130
    {74, 1, 44, "PinataValue_frog", 1},  // 131
    {59, 1, 52, "PinataValue_goose", 1},  // 132
    {12, 1, 54, "PinataValue_grasssnake", 1},  // 133
    {85, 1, 55, "PinataValue_greenbutterfly", 1},  // 134
    {68, 1, 58, "PinataValue_hedgehog", 1},  // 135
    {31, 1, 59, "PinataValue_hippo", 1},  // 136
    {39, 1, 60, "PinataValue_horse", 1},  // 137
    {43, 1, 62, "PinataValue_hydra", 1},  // 138
    {23, 1, 69, "PinataValue_lion", 1},  // 139
    {34, 1, 73, "PinataValue_mandrill", 1},  // 140
    {57, 1, 75, "PinataValue_mole", 1},  // 141
    {44, 1, 77, "PinataValue_monkey", 1},  // 142
    {73, 1, 79, "PinataValue_moth", 1},  // 143
    {77, 1, 80, "PinataValue_mouse", 1},  // 144
    {69, 1, 81, "PinataValue_newt", 1},  // 145
    {87, 1, 83, "PinataValue_orangebutterfly", 1},  // 146
    {38, 1, 87, "PinataValue_parrot", 1},  // 147
    {56, 1, 90, "PinataValue_pig", 1},  // 148
    {49, 1, 91, "PinataValue_pigeon", 1},  // 149
    {86, 1, 93, "PinataValue_pinkbutterfly", 1},  // 150
    {62, 1, 92, "PinataValue_poisonfrog", 1},  // 151
    {45, 1, 94, "PinataValue_pony", 1},  // 152
    {90, 1, 95, "PinataValue_purplebutterfly", 1},  // 153
    {79, 1, 96, "PinataValue_rabbit", 1},  // 154
    {54, 1, 97, "PinataValue_raccoon", 1},  // 155
    {89, 1, 100, "PinataValue_redbutterfly", 1},  // 156
    {52, 1, 108, "PinataValue_sheep", 1},  // 157
    {78, 1, 159, "PinataValue_snail", 1},  // 158
    {10, 1, 112, "PinataValue_sparrow", 1},  // 159
    {63, 1, 113, "PinataValue_spider", 1},  // 160
    {70, 1, 114, "PinataValue_squirrel", 1},  // 161
    {40, 1, 119, "PinataValue_swan", 1},  // 162
    {28, 1, 126, "PinataValue_unicorn", 1},  // 163
    {88, 1, 131, "PinataValue_whitebutterfly", 1},  // 164
    {42, 1, 133, "PinataValue_wolf", 1},  // 165
    {9, 1, 135, "PinataValue_Worm", 1},  // 166
    {91, 1, 137, "PinataValue_yellowbutterfly", 1},  // 167
    {33, 1, 138, "PinataValue_zebra", 1},  // 168
    {17, 1, 63, "PinataValue_zz1lemming", 1},  // 169
    {14, 1, 78, "PinataValue_zz1moose", 1},  // 170
    {16, 1, 89, "PinataValue_zz1penguin", 1},  // 171
    {81, 1, 88, "PinataValue_zz1polarbear", 1},  // 172
    {15, 1, 103, "PinataValue_zz1robin", 1},  // 173
    {13, 1, 136, "PinataValue_zz1yak", 1},  // 174
    {82, 1, 134, "PinataValue_zz1yeti", 1},  // 175
    {18, 1, 23, "PinataValue_zz2camel", 1},  // 176
    {24, 1, 45, "PinataValue_zz2gecko", 1},  // 177
    {22, 1, 61, "PinataValue_zz2hyena", 1},  // 178
    {20, 1, 84, "PinataValue_zz2ostrich", 1},  // 179
    {27, 1, 140, "PinataValue_zz2scarab", 1},  // 180
    {21, 1, 109, "PinataValue_zz2scorpion", 1},  // 181
    {19, 1, 129, "PinataValue_zz2vulture", 1},  // 182
    {97, 1, 19, "PinataValue_zz3armadillo", 1},  // 183
    {96, 1, 25, "PinataValue_zz3crab", 1},  // 184
    {106, 1, 29, "PinataValue_zz3dinosaur", 1},  // 185
    {104, 1, 53, "PinataValue_zz3gorilla", 1},  // 186
    {94, 1, 65, "PinataValue_zz3ladybird", 1},  // 187
    {107, 1, 85, "PinataValue_zz3owl", 1},  // 188
    {102, 1, 86, "PinataValue_zz3peacock", 1},  // 189
    {103, 1, 101, "PinataValue_zz3rhino", 1},  // 190
    {100, 1, 17, "PinataValue_zz3skunk", 1},  // 191
    {95, 1, 111, "PinataValue_zz3smallbird", 1},  // 192
    {105, 1, 121, "PinataValue_zz3tiger", 1},  // 193
    {98, 1, 123, "PinataValue_zz3turtle", 1},  // 194
    {101, 1, 130, "PinataValue_zz3walrus", 1},  // 195
    {99, 1, 132, "PinataValue_zz3warthog", 1},  // 196
};

}  // namespace

// supportPinataLeaderboardsGetBoards() (native only): the boards table, built from kBoards on first use.
const supportPinataLeaderboardBoard_s* supportPinataLeaderboardsGetBoards() {
  static const supportPinataLeaderboardBoard_s* const boards = [] {
    auto* const table = static_cast<supportPinataLeaderboardBoard_s*>(AllocateCleared(sizeof(supportPinataLeaderboardBoard_s) * kLeaderboardBoards));
    for (uint32_t board = 0; board < kLeaderboardBoards; ++board) {
      const BoardRow& row = kBoards[board];
      const size_t bytes = std::strlen(row.name) + 1;
      char* const name = static_cast<char*>(Allocate(bytes));
      std::memcpy(name, row.name, bytes);
      supportPinataLeaderboardBoard_s& entry = table[board];
      entry.viewId = row.viewId;
      entry.unknown_04 = row.sortOrder;
      entry.tag = row.tag;
      entry.name = name;
      entry.isInt = row.isInt;
    }
    return table;
  }();
  return boards;
}

}  // namespace detip::native::support
