// net_pack_tables, native: the entries of the packs the game's modules set up through gameLiveMainInit and their own
// InitDataTable functions, as the retail data has them (read from the IDB, each by its address there), and the pack
// instances gameLiveMainInit builds over them.

#include "game/net/net_pack/net_pack_tables.h"

#include <algorithm>
#include <cstddef>
#include <iterator>

#include "game/ml/ml_net/ml_net.h"
#include "game/net/net_pack.h"

namespace detip::native::net {

namespace {

constexpr netPackEntry_s kEntries82BA476C[] = {FloatEntry(9, 0.0f, 6.2931857f)};
constexpr netPackEntry_s kEntries82BA47A0[] = {U32Entry(0u, 268435455u)};
constexpr netPackEntry_s kEntries82BA4FD4[] = {U32Entry(0u, 12u)};
constexpr netPackEntry_s kEntries82BDA6C4[] = {U32Entry(0u, 4294967295u)};
constexpr netPackEntry_s kEntries82BDA6F8[] = {FloatEntry(15, 0.0f, 25000.0f), FloatEntry(13, 0.0f, 5000.0f), FloatEntry(10, 0.0f, 1000.0f), FloatEntry(10, 0.0f, 1000.0f), U32Entry(0u, 6u), U32Entry(0u, 6u)};
constexpr netPackEntry_s kEntries82BDA830[] = {FloatEntry(15, 0.0f, 25000.0f), FloatEntry(13, 0.0f, 5000.0f), FloatEntry(10, 0.0f, 1000.0f), FloatEntry(10, 0.0f, 1000.0f), U32Entry(0u, 6u), U32Entry(0u, 6u)};
constexpr netPackEntry_s kEntries82BDA620[] = {BinaryEntry(21), U32Entry(0u, 127u), IntEntry(0, 15)};
constexpr netPackEntry_s kEntries82BBEB18[] = {U32Entry(0u, 1u), U32Entry(0u, 1u)};
constexpr netPackEntry_s kEntries82BBF130[] = {U32Entry(0u, 1u), U32Entry(0u, 1u)};
constexpr netPackEntry_s kEntries82BD880C[] = {U32Entry(0u, 16u)};
constexpr netPackEntry_s kEntries82BD8840[] = {FloatEntry(10, 0.0f, 600.0f), FloatEntry(12, 0.0f, 2.0f), FloatEntry(10, 0.0f, 500.0f), U32Entry(0u, 5u), U32Entry(0u, 5u), U32Entry(0u, 1u)};
constexpr netPackEntry_s kEntries82BD8978[] = {U32Entry(0u, 16u)};
constexpr netPackEntry_s kEntries82BD89E0[] = {FloatEntry(10, 0.0f, 600.0f), FloatEntry(12, 0.0f, 2.0f), FloatEntry(10, 0.0f, 500.0f), U32Entry(0u, 5u), U32Entry(0u, 5u), U32Entry(0u, 1u)};
constexpr netPackEntry_s kEntries82BD8338[] = {FloatEntry(5, 1e-06f, 2.0f), FloatEntry(11, 1e-06f, 128.0f)};
constexpr netPackEntry_s kEntries82BD84D8[] = {U32Entry(0u, 100u), U32Entry(0u, 999999999u), U32Entry(1903u, 2148u), U32Entry(0u, 14u), U32Entry(0u, 49u), U32Entry(170u, 182u), U32Entry(0u, 1u), U32Entry(0u, 4u), U32Entry(0u, 1u), TagEntry()};
constexpr netPackEntry_s kEntries82BD7F20[] = {U32Entry(0u, 9u)};
constexpr netPackEntry_s kEntries82BD7F54[] = {U32Entry(0u, 9u)};
constexpr netPackEntry_s kEntries82BD7E48[] = {U32Entry(1u, 6u), U32Entry(0u, 1u), FloatEntry(10, 0.0f, 800.0f), FloatEntry(10, 0.0f, 800.0f)};
constexpr netPackEntry_s kEntries82BD7DAC[] = {U32Entry(0u, 12u)};
constexpr netPackEntry_s kEntries82BD7DE0[] = {U32Entry(0u, 6u), U32Entry(0u, 6u)};
constexpr netPackEntry_s kEntries82BD7FF0[] = {U32Entry(0u, 16u), U32Entry(0u, 16u), FloatEntry(10, -1.0f, 1000.0f), U32Entry(0u, 21u), IntEntry(-1, 16)};
constexpr netPackEntry_s kEntries82BD8128[] = {U32Entry(0u, 16u), U32Entry(0u, 16u), FloatEntry(10, -1.0f, 1000.0f), U32Entry(0u, 21u), IntEntry(-1, 16)};
constexpr netPackEntry_s kEntries82BD7530[] = {U32Entry(0u, 10u)};
constexpr netPackEntry_s kEntries82BD7564[] = {U32Entry(0u, 10u)};
constexpr netPackEntry_s kEntries82BD74C8[] = {U32Entry(0u, 11u)};
constexpr netPackEntry_s kEntries82BD74FC[] = {FloatEntry(10, 0.0f, 1000.0f)};
constexpr netPackEntry_s kEntries82BD73F8[] = {U32Entry(0u, 10u), U32Entry(0u, 1u), U32Entry(0u, 1u)};
constexpr netPackEntry_s kEntries82BD6554[] = {U32Entry(0u, 9u)};
constexpr netPackEntry_s kEntries82BD6660[] = {U32Entry(0u, 12u), U32Entry(0u, 12u)};
constexpr netPackEntry_s kEntries82BD66C8[] = {U32Entry(0u, 12u), U32Entry(0u, 12u)};
constexpr netPackEntry_s kEntries82BD64B8[] = {U32Entry(0u, 16u), U32Entry(0u, 1u), U32Entry(0u, 1u)};
constexpr netPackEntry_s kEntries82BD6588[] = {U32Entry(0u, 1u), IntEntry(-1, 32), FloatEntry(10, -1.0f, 1.0f)};
constexpr netPackEntry_s kEntries82BD6108[] = {U32Entry(0u, 17u), U32Entry(0u, 17u), U32Entry(0u, 17u), U32Entry(0u, 17u), U32Entry(0u, 4u), U32Entry(0u, 1u)};
constexpr netPackEntry_s kEntries82BD5F8C[] = {U32Entry(0u, 17u)};
constexpr netPackEntry_s kEntries82BD6240[] = {U32Entry(0u, 17u), U32Entry(0u, 17u), U32Entry(0u, 17u), U32Entry(0u, 17u), FloatEntry(13, 0.0f, 1600.0f), U32Entry(0u, 4u)};
constexpr netPackEntry_s kEntries82BD5D7C[] = {U32Entry(0u, 30u)};
constexpr netPackEntry_s kEntries82BD5B74[] = {U32Entry(0u, 6u)};
constexpr netPackEntry_s kEntries82BD5FC0[] = {U32Entry(0u, 5u), U32Entry(0u, 6u), U32Entry(0u, 4u), FloatEntry(8, 0.0f, 1.0f), FloatEntry(9, 0.39f, 2.0f), U32Entry(0u, 1u)};
constexpr netPackEntry_s kEntries82BD59A0[] = {U32Entry(0u, 14u), U32Entry(0u, 14u), U32Entry(0u, 14u), U32Entry(0u, 14u), U32Entry(0u, 511u), U32Entry(0u, 511u), U32Entry(0u, 9u), U32Entry(0u, 1u), U32Entry(0u, 3u)};
constexpr netPackEntry_s kEntries82BD5BA8[] = {U32Entry(0u, 14u), U32Entry(0u, 14u), U32Entry(0u, 14u), U32Entry(0u, 14u), U32Entry(0u, 511u), U32Entry(0u, 511u), U32Entry(0u, 9u), U32Entry(0u, 1u), U32Entry(0u, 3u)};
constexpr netPackEntry_s kEntries82BD5930[] = {U32Entry(0u, 12u)};
constexpr netPackEntry_s kEntries82BD48D4[] = {U32Entry(0u, 16u)};
constexpr netPackEntry_s kEntries82BD4A64[] = {FloatEntry(10, 0.0f, 1024.0f)};
constexpr netPackEntry_s kEntries82BD5508[] = {U32Entry(0u, 16u)};
constexpr netPackEntry_s kEntries82BD553C[] = {FloatEntry(10, 0.0f, 1024.0f)};
constexpr netPackEntry_s kEntries82BD48A0[] = {IntEntry(0, 1)};
constexpr netPackEntry_s kEntries82BD4908[] = {IntEntry(0, 1), IntEntry(-1, 2000), IntEntry(-1, 2000), IntEntry(-1, 250), IntEntry(0, 7)};
constexpr netPackEntry_s kEntries82BD451C[] = {U32Entry(0u, 21u)};
constexpr netPackEntry_s kEntries82BD3DB8[] = {FloatEntry(7, 0.0f, 1.0f), FloatEntry(7, 0.0f, 1.0f), FloatEntry(7, 0.0f, 1.0f), FloatEntry(7, 0.0f, 1.0f), FloatEntry(7, 0.0f, 1.0f), FloatEntry(7, 0.0f, 1.0f), FloatEntry(7, 0.0f, 125.0f), FloatEntry(7, 0.0f, 125.0f), FloatEntry(7, 0.0f, 1.0f), FloatEntry(6, 0.0f, 360.0f), FloatEntry(6, 0.0f, 360.0f), FloatEntry(7, 0.0f, 1.0f), U32Entry(0u, 1u), FloatEntry(8, 0.0f, 24.0f), U32Entry(0u, 1u), U32Entry(0u, 1u), FloatEntry(8, 0.0f, 6.2831855f)};
constexpr netPackEntry_s kEntries82BD4140[] = {BinaryEntry(21), IntEntry(0, 127), FloatEntry(7, 0.0f, 1.0f), FloatEntry(7, 0.0f, 1.0f), FloatEntry(7, 0.0f, 125.0f), FloatEntry(6, 0.0f, 360.0f), IntEntry(0, 1), IntEntry(0, 1), IntEntry(0, 1), IntEntry(0, 1)};
constexpr netPackEntry_s kEntries82BD3CD0[] = {U32Entry(1u, 7u), U32Entry(1u, 32u)};
constexpr netPackEntry_s kEntries82BD3C9C[] = {U32Entry(0u, 7u)};
constexpr netPackEntry_s kEntries82BD3C00[] = {U32Entry(0u, 5u)};
constexpr netPackEntry_s kEntries82BD3C34[] = {U32Entry(0u, 20u)};
constexpr netPackEntry_s kEntries82BD3BC0[] = {U32Entry(0u, 6u)};
constexpr netPackEntry_s kEntries82BD3B8C[] = {U32Entry(0u, 18u)};
constexpr netPackEntry_s kEntries82BD3B50[] = {U32Entry(0u, 7u)};
constexpr netPackEntry_s kEntries82BBD320[] = {TagEntry(), TagEntry(), U32Entry(0u, 156u), U32Entry(0u, 1u), U32Entry(1903u, 2148u), U32Entry(1903u, 2148u), U32Entry(1903u, 2148u), U32Entry(1903u, 2148u), U32Entry(1903u, 2148u), U32Entry(1903u, 2148u), U32Entry(0u, 14u), U32Entry(0u, 14u), U32Entry(0u, 14u), U32Entry(0u, 14u), U32Entry(0u, 14u), U32Entry(0u, 14u), U32Entry(0u, 16u), U32Entry(0u, 1u), FloatEntry(12, 0.0f, 4095.0f), IntEntry(-1, 16), U32Entry(0u, 1u), U32Entry(0u, 255u), FloatEntry(17, 0.0f, 100000.0f), U32Entry(0u, 1u), IntEntry(-20, 20), IntEntry(0, 100000), IntEntry(0, 100000), IntEntry(-12, 12), IntEntry(-10, 100000), IntEntry(-99, 100), IntEntry(0, 1), IntEntry(0, 100000), IntEntry(0, 100), IntEntry(-13, 13)};
constexpr netPackEntry_s kEntries82BBDA08[] = {FloatEntry(10, 0.0f, 1.0f)};
constexpr netPackEntry_s kEntries82BA6268[] = {U32Entry(0u, 14u), U32Entry(0u, 14u), U32Entry(0u, 14u)};
constexpr netPackEntry_s kEntries82BA6338[] = {FloatEntry(10, 0.0f, 1000.0f), FloatEntry(10, 0.0f, 1000.0f), FloatEntry(6, 0.0f, 35.0f), U32Entry(0u, 14u), U32Entry(0u, 14u), U32Entry(0u, 14u)};
constexpr netPackEntry_s kEntries82BA4DA8[] = {U32Entry(0u, 1u), U32Entry(0u, 255u)};
constexpr netPackEntry_s kEntries82BA4E10[] = {U32Entry(0u, 255u), U32Entry(0u, 255u), U32Entry(0u, 255u)};
constexpr netPackEntry_s kEntries82BC0D7C[] = {IntEntry(0, 5)};
constexpr netPackEntry_s kEntries82BF5744[] = {BinaryEntry(32), U32Entry(0u, 32u), BinaryEntry(43), BinaryEntry(32), U32Entry(0u, 1u)};
constexpr netPackEntry_s kEntries82BF5608[] = {U32Entry(0u, 1u)};
constexpr netPackEntry_s kEntries82BF5674[] = {BinaryEntry(43)};
constexpr netPackEntry_s kEntries82BF56A8[] = {BinaryEntry(43), FloatEntry(8, -1.0f, 1.0f), FloatEntry(8, -1.0f, 1.0f)};
constexpr netPackEntry_s kEntries82BF5640[] = {FloatEntry(12, -3.1415927f, 3.1415927f)};
constexpr netPackEntry_s kEntries82BDA204[] = {U32Entry(0u, 31u)};
constexpr netPackEntry_s kEntries82BDA378[] = {BinaryEntry(30), U32Entry(0u, 4u), U32Entry(0u, 1u), U32Entry(0u, 8u)};
constexpr netPackEntry_s kEntries82BDA448[] = {U32Entry(0u, 8u), IntEntry(0, 8), U32Entry(0u, 1u), BinaryEntry(30), U32Entry(0u, 1u)};
constexpr netPackEntry_s kEntries82BDA580[] = {TagEntry(), U32Entry(0u, 17u), U32Entry(0u, 23u)};
constexpr netPackEntry_s kEntries82BDA284[] = {U32Entry(0u, 22u)};
constexpr netPackEntry_s kEntries82BDA54C[] = {IntEntry(-1, 60)};
constexpr netPackEntry_s kEntries82BD9600[] = {U32Entry(0u, 21u), U32Entry(0u, 21u), U32Entry(0u, 21u), U32Entry(0u, 1u), U32Entry(0u, 15u), U32Entry(0u, 15u), U32Entry(0u, 1u), U32Entry(0u, 10112u), U32Entry(0u, 1u), U32Entry(0u, 9u), U32Entry(0u, 1u)};
constexpr netPackEntry_s kEntries82BD8F3C[] = {FloatEntry(5, -1.0f, 14.0f)};
constexpr netPackEntry_s kEntries82BD9B98[] = {U32Entry(0u, 21u), U32Entry(0u, 21u), U32Entry(0u, 21u), U32Entry(0u, 1u), U32Entry(0u, 1u), U32Entry(0u, 1u), U32Entry(0u, 15u), U32Entry(0u, 15u), U32Entry(0u, 1u), U32Entry(0u, 10432u), BinaryEntry(4), U32Entry(0u, 1u), U32Entry(0u, 9u)};
constexpr netPackEntry_s kEntries82BD98C0[] = {U32Entry(0u, 21u), U32Entry(0u, 21u), U32Entry(0u, 21u), U32Entry(0u, 1u), U32Entry(0u, 1u), U32Entry(0u, 1u), U32Entry(0u, 15u), U32Entry(0u, 15u), U32Entry(0u, 1u), U32Entry(0u, 10112u), BinaryEntry(4), U32Entry(0u, 1u), U32Entry(0u, 9u), U32Entry(0u, 31u)};
constexpr netPackEntry_s kEntries82BD8C58[] = {U32Entry(0u, 15u), U32Entry(0u, 15u), U32Entry(0u, 15u), U32Entry(0u, 1u), U32Entry(0u, 15u), U32Entry(0u, 15u), U32Entry(0u, 1u), U32Entry(0u, 10112u), U32Entry(0u, 1u), U32Entry(0u, 9u), U32Entry(0u, 3500u), U32Entry(0u, 1u)};
constexpr netPackEntry_s kEntries82BD9320[] = {U32Entry(0u, 15u), U32Entry(0u, 15u), U32Entry(0u, 15u), U32Entry(0u, 1u), U32Entry(0u, 1u), U32Entry(0u, 1u), U32Entry(0u, 15u), U32Entry(0u, 15u), U32Entry(0u, 1u), U32Entry(0u, 10432u), BinaryEntry(4), U32Entry(0u, 1u), U32Entry(0u, 9u), U32Entry(0u, 3500u)};
constexpr netPackEntry_s kEntries82BD8FE0[] = {U32Entry(0u, 15u), U32Entry(0u, 15u), U32Entry(0u, 15u), U32Entry(0u, 1u), U32Entry(0u, 1u), U32Entry(0u, 1u), U32Entry(0u, 15u), U32Entry(0u, 15u), U32Entry(0u, 1u), U32Entry(0u, 10112u), BinaryEntry(4), U32Entry(0u, 1u), U32Entry(0u, 9u), U32Entry(0u, 3500u), U32Entry(0u, 31u)};
constexpr netPackEntry_s kEntries82BD83A0[] = {U32Entry(1903u, 2148u), U32Entry(0u, 14u), U32Entry(0u, 49u), U32Entry(170u, 182u), U32Entry(0u, 100u), U32Entry(0u, 4u)};
constexpr netPackEntry_s kEntries82BD7FBC[] = {U32Entry(0u, 999999999u)};
constexpr netPackEntry_s kEntries82BD80F4[] = {U32Entry(0u, 100u)};
constexpr netPackEntry_s kEntries82BD822C[] = {U32Entry(0u, 128u)};
constexpr netPackEntry_s kEntries82BD8304[] = {U32Entry(0u, 9u)};
constexpr netPackEntry_s kEntries82BD7688[] = {FloatEntry(13, 0.0f, 2000.0f), U32Entry(0u, 17u), U32Entry(0u, 17u), U32Entry(0u, 17u), U32Entry(0u, 17u), U32Entry(0u, 1u), U32Entry(0u, 9u), U32Entry(0u, 4u)};
constexpr netPackEntry_s kEntries82BD7828[] = {U32Entry(0u, 4294967295u), FloatEntry(12, 0.0f, 1.0f), FloatEntry(13, 0.0f, 2.0f)};
constexpr netPackEntry_s kEntries82BD75D4[] = {U32Entry(0u, 17u)};
constexpr netPackEntry_s kEntries82BD78F8[] = {FloatEntry(13, 0.0f, 2000.0f), U32Entry(0u, 17u), U32Entry(0u, 17u), U32Entry(0u, 17u), U32Entry(0u, 17u), U32Entry(0u, 1u), U32Entry(0u, 9u), U32Entry(0u, 4u)};
constexpr netPackEntry_s kEntries82BD7A98[] = {U32Entry(0u, 4294967295u), FloatEntry(12, 0.0f, 1.0f), FloatEntry(13, 0.0f, 2.0f)};
constexpr netPackEntry_s kEntries82BD78C4[] = {U32Entry(0u, 17u)};

// A run of entries by its address in the guest's data.
struct EntryTable {
  uint32_t address;
  const netPackEntry_s* entries;
  uint32_t count;
};

constexpr EntryTable kEntryTables[] = {
    {0x82BA476C, kEntries82BA476C, 1}, {0x82BA47A0, kEntries82BA47A0, 1}, {0x82BA4FD4, kEntries82BA4FD4, 1}, {0x82BDA6C4, kEntries82BDA6C4, 1},
    {0x82BDA6F8, kEntries82BDA6F8, 6}, {0x82BDA830, kEntries82BDA830, 6}, {0x82BDA620, kEntries82BDA620, 3}, {0x82BBEB18, kEntries82BBEB18, 2},
    {0x82BBF130, kEntries82BBF130, 2}, {0x82BD880C, kEntries82BD880C, 1}, {0x82BD8840, kEntries82BD8840, 6}, {0x82BD8978, kEntries82BD8978, 1},
    {0x82BD89E0, kEntries82BD89E0, 6}, {0x82BD8338, kEntries82BD8338, 2}, {0x82BD84D8, kEntries82BD84D8, 10}, {0x82BD7F20, kEntries82BD7F20, 1},
    {0x82BD7F54, kEntries82BD7F54, 1}, {0x82BD7E48, kEntries82BD7E48, 4}, {0x82BD7DAC, kEntries82BD7DAC, 1}, {0x82BD7DE0, kEntries82BD7DE0, 2},
    {0x82BD7FF0, kEntries82BD7FF0, 5}, {0x82BD8128, kEntries82BD8128, 5}, {0x82BD7530, kEntries82BD7530, 1}, {0x82BD7564, kEntries82BD7564, 1},
    {0x82BD74C8, kEntries82BD74C8, 1}, {0x82BD74FC, kEntries82BD74FC, 1}, {0x82BD73F8, kEntries82BD73F8, 3}, {0x82BD6554, kEntries82BD6554, 1},
    {0x82BD6660, kEntries82BD6660, 2}, {0x82BD66C8, kEntries82BD66C8, 2}, {0x82BD64B8, kEntries82BD64B8, 3}, {0x82BD6588, kEntries82BD6588, 3},
    {0x82BD6108, kEntries82BD6108, 6}, {0x82BD5F8C, kEntries82BD5F8C, 1}, {0x82BD6240, kEntries82BD6240, 6}, {0x82BD5D7C, kEntries82BD5D7C, 1},
    {0x82BD5B74, kEntries82BD5B74, 1}, {0x82BD5FC0, kEntries82BD5FC0, 6}, {0x82BD59A0, kEntries82BD59A0, 9}, {0x82BD5BA8, kEntries82BD5BA8, 9},
    {0x82BD5930, kEntries82BD5930, 1}, {0x82BD48D4, kEntries82BD48D4, 1}, {0x82BD4A64, kEntries82BD4A64, 1}, {0x82BD5508, kEntries82BD5508, 1},
    {0x82BD553C, kEntries82BD553C, 1}, {0x82BD48A0, kEntries82BD48A0, 1}, {0x82BD4908, kEntries82BD4908, 5}, {0x82BD451C, kEntries82BD451C, 1},
    {0x82BD3DB8, kEntries82BD3DB8, 17}, {0x82BD4140, kEntries82BD4140, 10}, {0x82BD3CD0, kEntries82BD3CD0, 2}, {0x82BD3C9C, kEntries82BD3C9C, 1},
    {0x82BD3C00, kEntries82BD3C00, 1}, {0x82BD3C34, kEntries82BD3C34, 1}, {0x82BD3BC0, kEntries82BD3BC0, 1}, {0x82BD3B8C, kEntries82BD3B8C, 1},
    {0x82BD3B50, kEntries82BD3B50, 1}, {0x82BBD320, kEntries82BBD320, 34}, {0x82BBDA08, kEntries82BBDA08, 1}, {0x82BA6268, kEntries82BA6268, 3},
    {0x82BA6338, kEntries82BA6338, 6}, {0x82BA4DA8, kEntries82BA4DA8, 2}, {0x82BA4E10, kEntries82BA4E10, 3}, {0x82BC0D7C, kEntries82BC0D7C, 1},
    {0x82BF5744, kEntries82BF5744, 5}, {0x82BF5608, kEntries82BF5608, 1}, {0x82BF5674, kEntries82BF5674, 1}, {0x82BF56A8, kEntries82BF56A8, 3},
    {0x82BF5640, kEntries82BF5640, 1}, {0x82BDA204, kEntries82BDA204, 1}, {0x82BDA378, kEntries82BDA378, 4}, {0x82BDA448, kEntries82BDA448, 5},
    {0x82BDA580, kEntries82BDA580, 3}, {0x82BDA284, kEntries82BDA284, 1}, {0x82BDA54C, kEntries82BDA54C, 1}, {0x82BD9600, kEntries82BD9600, 11},
    {0x82BD8F3C, kEntries82BD8F3C, 1}, {0x82BD9B98, kEntries82BD9B98, 13}, {0x82BD98C0, kEntries82BD98C0, 14}, {0x82BD8C58, kEntries82BD8C58, 12},
    {0x82BD9320, kEntries82BD9320, 14}, {0x82BD8FE0, kEntries82BD8FE0, 15}, {0x82BD83A0, kEntries82BD83A0, 6}, {0x82BD7FBC, kEntries82BD7FBC, 1},
    {0x82BD80F4, kEntries82BD80F4, 1}, {0x82BD822C, kEntries82BD822C, 1}, {0x82BD8304, kEntries82BD8304, 1}, {0x82BD7688, kEntries82BD7688, 8},
    {0x82BD7828, kEntries82BD7828, 3}, {0x82BD75D4, kEntries82BD75D4, 1}, {0x82BD78F8, kEntries82BD78F8, 8}, {0x82BD7A98, kEntries82BD7A98, 3},
    {0x82BD78C4, kEntries82BD78C4, 1},
};

constexpr uint32_t kTableEntries = 362;  // all of them together

// The working copies of the entries (a pack's set up writes its entries' masks and bit offsets in place), in the order
// of the tables, and the pack instances made over them, by the guest's address of each.
struct TableWorkspace {
  bool copied;
  netPackEntry_s entries[kTableEntries];
  struct {
    uint32_t address;
    netPackInst_s pack;
  } packs[std::size(kEntryTables)];
  uint32_t packCount;
  netPackInst_s none;  // a pack nothing sets up: no entries, so it packs and reads nothing
};

TableWorkspace g_tables;

// The guest's pinata pack workspace, common pack workspace and maths packs (rotations), packs of 16 bytes each.
constexpr uint32_t kPinataPacks = 0x83DBE370;
constexpr uint32_t kCommonPacks = 0x83D3CB08;
constexpr uint32_t kRotationPacks = 0x83D3CAB4;
constexpr uint32_t kGuestPackSize = 16;

// The pack at `address` of a run of packs the guest keeps from `first` on, null when it is not one of them.
netPackInst_s* PackIn(netPackInst_s* packs, size_t count, uint32_t first, uint32_t address) {
  const uint32_t index = (address - first) / kGuestPackSize;
  return address >= first && index < count ? packs + index : nullptr;
}

}  // namespace

// The entries at a guest address, as the working copies.
netPackEntry_s* netPackTablesGetEntries(uint32_t address) {
  netPackEntry_s* copy = g_tables.entries;
  netPackEntry_s* found = nullptr;
  for (const EntryTable& table : kEntryTables) {
    if (!g_tables.copied) {
      std::copy_n(table.entries, table.count, copy);
    }
    if (table.address == address) {
      found = copy;
    }
    copy += table.count;
  }
  g_tables.copied = true;
  return found;
}

// The pack instance at a guest address: one of a workspace's, one gameLiveMainInit set up, or the empty one (retail
// leaves the version 1 packs without entries too).
netPackInst_s* netPackTablesGetPack(uint32_t address) {
  netPackPinataWorkspace_s* pinata = netPackPinataGetWorkspace();
  if (netPackInst_s* pack = PackIn(pinata->packs, std::size(pinata->packs), kPinataPacks, address)) {
    return pack;
  }
  netPackCommonWorkspace_s* common = netPackCommonGetWorkspace();
  if (netPackInst_s* pack = PackIn(&common->avatarWithPos, sizeof(netPackCommonWorkspace_s) / sizeof(netPackInst_s), kCommonPacks, address)) {
    return pack;
  }
  if (netPackInst_s* pack = PackIn(&ml::mlNetRotGetData()->rot, 2, kRotationPacks, address)) {
    return pack;
  }
  for (uint32_t i = 0; i < g_tables.packCount; ++i) {
    if (g_tables.packs[i].address == address) {
      return &g_tables.packs[i].pack;
    }
  }
  return &g_tables.none;
}

// netPackInitGuestPackTable(instance, entries, count): a pack of gameLiveMainInit's set up on its entries.
void netPackInitGuestPackTable(uint32_t instance, uint32_t entries, uint32_t count) {
  netPackInst_s* pack = netPackTablesGetPack(instance);
  if (pack == &g_tables.none) {
    auto& made = g_tables.packs[g_tables.packCount++];
    made.address = instance;
    pack = &made.pack;
  }
  pack->numOfEntries = count;
  pack->firstEntry = netPackTablesGetEntries(entries);
  pack->sizeInBits = 0;
  pack->sizeInBytes = 0;
  for (uint32_t i = 0; i < count; ++i) {
    meNetPackSetValues(&pack->firstEntry.get()[i]);
  }
  meNetPackRecalculateBitOffsets(pack);
}

}  // namespace detip::native::net
