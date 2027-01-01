// net_pack_access, native only: the packs other modules read in place on the guest, under the names and types their
// pending headers declare: three of them lay out the pack structures again (live's and platform::online's beside net's),
// each the same as net_types.h's, so they are handed the same packs and the same compress functions. Retail leaves the
// version 1 packs of some classes without entries: those pack and read nothing.

#include <cstdint>

#include "game/ml/ml_net/ml_net.h"
#include "game/net/net_pack.h"
#include "game/net/net_pack/net_pack_tables.h"

namespace detip::native::live {

struct netPackEntry_s;
struct netPackInst_s;

net::netPackInst_s* liveMsgsGetHeaderPackInst();  // live_workspace.cpp

}  // namespace detip::native::live

namespace detip::native::platform::online {

struct netPackEntry_s;
struct netPackInst_s;
enum class netPackAvatarEntries : uint32_t;
enum class netPackBifPlantEntries : uint32_t;
enum class netPackBifTreeEntries : uint32_t;
enum class netPackCommonDoPacks : uint32_t;
enum class netPackCrateEntries : uint32_t;
enum class netPackCratePacks : uint32_t;
enum class netPackCursorEntries : uint32_t;
enum class netPackFruitEntries : uint32_t;
enum class netPackMarkerEntries : uint32_t;

}  // namespace detip::native::platform::online

namespace detip::native::net {

namespace {

constexpr uint32_t kPinataPacks = 0x83DBE370;  // the pinata pack workspace
constexpr uint32_t kPackSize = 16;             // a guest pack instance
constexpr uint32_t kPackWordBits = 8;          // the offset of its size in bits

// A pack or an entry as another module's structure, and back.
template <typename Other, typename Pack>
Other* As(Pack* pack) {
  return reinterpret_cast<Other*>(pack);
}

template <typename Other>
netPackInst_s* Own(const Other* pack) {
  return reinterpret_cast<netPackInst_s*>(const_cast<Other*>(pack));
}

uint32_t FirstEntryBits(const netPackInst_s* pack) {
  return pack->firstEntry != nullptr ? pack->firstEntry->sizeInBits : 0u;
}

}  // namespace

live::netPackInst_s* netPackGetAmbientTunePack() {
  return As<live::netPackInst_s>(netPackTablesGetPack(0x83DBF958));
}

live::netPackInst_s* netPackGetAwardIdPack() {
  return As<live::netPackInst_s>(netPackTablesGetPack(0x83DBD554));
}

live::netPackInst_s* netPackGetCommonIntPack() {
  return As<live::netPackInst_s>(netPackTablesGetPack(0x83D3CC18));
}

live::netPackInst_s* netPackGetCursorMemberPack() {
  return As<live::netPackInst_s>(netPackTablesGetPack(0x83D3CC18));
}

live::netPackInst_s* netPackGetEntityBodyPathDetailsPack() {
  return As<live::netPackInst_s>(netPackTablesGetPack(0x83A58830));
}

live::netPackInst_s* netPackGetEntityBodyPathPack() {
  return As<live::netPackInst_s>(netPackTablesGetPack(0x83A58820));
}

live::netPackInst_s* netPackGetEntityStateAnim2StandAnimPack() {
  return As<live::netPackInst_s>(netPackTablesGetPack(0x83A58F48));
}

live::netPackInst_s* netPackGetEntityStateCocoonModePack() {
  return As<live::netPackInst_s>(netPackTablesGetPack(0x83DBE168));
}

live::netPackInst_s* netPackGetEntityStateFightModePack() {
  return As<live::netPackInst_s>(netPackTablesGetPack(0x83DBE178));
}

live::netPackInst_s* netPackGetEntityStateFightStatePack() {
  return As<live::netPackInst_s>(netPackTablesGetPack(0x83DBE188));
}

live::netPackInst_s* netPackGetEntityStateImpactModePack() {
  return As<live::netPackInst_s>(netPackTablesGetPack(0x83DBE198));
}

live::netPackInst_s* netPackGetEntityStatePathUpdatePack() {
  return As<live::netPackInst_s>(netPackTablesGetPack(0x83A58F58));
}

live::netPackInst_s* netPackGetEntityStatePerchUpdatePack() {
  return As<live::netPackInst_s>(netPackTablesGetPack(0x83DBE1A8));
}

netPackInst_s* netPackGetFight2ModePack() {
  return As<netPackInst_s>(netPackTablesGetPack(0x83DBDBF8));
}

live::netPackInst_s* netPackGetLabelDov1ElementPack() {
  return As<live::netPackInst_s>(netPackTablesGetPack(0x83DC1B08));
}

live::netPackInst_s* netPackGetLabelDov1Pack() {
  return As<live::netPackInst_s>(netPackTablesGetPack(0x83DC1AF8));
}

live::netPackInst_s* netPackGetLabelElementPack() {
  return As<live::netPackInst_s>(netPackTablesGetPack(0x83DC1B28));
}

live::netPackInst_s* netPackGetLabelPack() {
  return As<live::netPackInst_s>(netPackTablesGetPack(0x83DC1B18));
}

live::netPackInst_s* netPackGetPinataActorDOV2BodyPack() {
  return As<live::netPackInst_s>(netPackTablesGetPack(0x83DBEB10));
}

live::netPackInst_s* netPackGetPinataActorDOV2Pack() {
  return As<live::netPackInst_s>(netPackTablesGetPack(0x83DBEB00));
}

live::netPackInst_s* netPackGetPinataBoolPack() {
  return As<live::netPackInst_s>(netPackTablesGetPack(0x83DBE3C0));
}

live::netPackInst_s* netPackGetPinataColourPack() {
  return As<live::netPackInst_s>(netPackTablesGetPack(0x83DBEB50));
}

live::netPackInst_s* netPackGetPinataDOV2FeelingTimePack() {
  return As<live::netPackInst_s>(netPackTablesGetPack(0x83DBDB78));
}

live::netPackInst_s* netPackGetPinataDOV2FeelingsPack() {
  return As<live::netPackInst_s>(netPackTablesGetPack(0x83DBDB68));
}

live::netPackInst_s* netPackGetPinataFeelingTimePack() {
  return As<live::netPackInst_s>(netPackTablesGetPack(0x83DBDB98));
}

live::netPackInst_s* netPackGetPinataFeelingsPack() {
  return As<live::netPackInst_s>(netPackTablesGetPack(0x83DBDB88));
}

live::netPackInst_s* netPackGetPinataHitPointsPack() {
  return As<live::netPackInst_s>(netPackTablesGetPack(0x83DBE430));
}

live::netPackInst_s* netPackGetPinataImpactSfxPack() {
  return As<live::netPackInst_s>(netPackTablesGetPack(0x83DBE5E0));
}

live::netPackInst_s* netPackGetPinataRequirementsPack() {
  return As<live::netPackInst_s>(netPackTablesGetPack(0x83DBE540));
}

live::netPackInst_s* netPackGetPinataServiceKeyPack() {
  return As<live::netPackInst_s>(netPackTablesGetPack(0x83DBE3F0));
}

live::netPackInst_s* netPackGetPinataServicePack() {
  return As<live::netPackInst_s>(netPackTablesGetPack(0x83DBE3E0));
}

live::netPackInst_s* netPackGetPinataSweetDOV1Pack() {
  return As<live::netPackInst_s>(netPackTablesGetPack(0x83DBF968));
}

live::netPackInst_s* netPackGetPinataSweetDOV2Pack() {
  return As<live::netPackInst_s>(netPackTablesGetPack(0x83DBF988));
}

live::netPackInst_s* netPackGetPinataSweetPack() {
  return As<live::netPackInst_s>(netPackTablesGetPack(0x83DBF9A8));
}

live::netPackInst_s* netPackGetPinataSwitchPack() {
  return As<live::netPackInst_s>(netPackTablesGetPack(0x83DBE540));
}

live::netPackInst_s* netPackGetPinataTagPack() {
  return As<live::netPackInst_s>(netPackTablesGetPack(0x83DBE480));
}

live::netPackInst_s* netPackGetPinataUserPack() {
  return As<live::netPackInst_s>(netPackTablesGetPack(0x83DBE4B0));
}

live::netPackInst_s* netPackGetSessionKeyPack() {
  return As<live::netPackInst_s>(netPackTablesGetPack(0x83D3CC18));
}

live::netPackInst_s* netPackGetShopAnglePack() {
  return As<live::netPackInst_s>(netPackTablesGetPack(0x83DC1F80));
}

live::netPackInst_s* netPackGetShopPropertiesPack() {
  return As<live::netPackInst_s>(netPackTablesGetPack(0x83DC1F90));
}

live::netPackInst_s* netPackPinataGetBoolPack() {
  return As<live::netPackInst_s>(netPackTablesGetPack(0x83DBE3C0));
}

live::netPackInst_s* netPackPinataGetCountPack() {
  return As<live::netPackInst_s>(netPackTablesGetPack(0x83DBE530));
}

live::netPackInst_s* netPackPinataGetInteractionSlotPack() {
  return As<live::netPackInst_s>(netPackTablesGetPack(0x83DBE460));
}

live::netPackInst_s* netPackPinataGetPackageIdPack() {
  return As<live::netPackInst_s>(netPackTablesGetPack(0x83DBE610));
}

live::netPackInst_s* netPackPinataGetValuePack() {
  return As<live::netPackInst_s>(netPackTablesGetPack(0x83DBE520));
}

netPackInst_s* netPackWeatherGetCreatePack() {
  return As<netPackInst_s>(netPackTablesGetPack(0x83DBE0A0));
}

netPackInst_s* netPackWeatherGetStatePack() {
  return As<netPackInst_s>(netPackTablesGetPack(0x83DBE0B0));
}

// A word of the pinata pack workspace by its offset: always a pack's size in bits.
uint32_t netPackPinataGetWord(uint32_t offset) {
  return netPackTablesGetPack(kPinataPacks + offset - kPackWordBits)->sizeInBits;
}

live::netPackInst_s* liveMsgsInstGetLiveHeaderPack() {
  return As<live::netPackInst_s>(live::liveMsgsGetHeaderPackInst());
}

// The live messages' packs the guest keeps past that one, which are the common workspace's: a game id, the cursor's box
// and a strategy.
netPackInst_s* liveMsgsGetGameIdPack() {
  return netPackTablesGetPack(0x83D3CC08);
}

netPackInst_s* liveMsgsGetCursorBoxPack() {
  return netPackTablesGetPack(0x83D3CC18);
}

live::netPackInst_s* liveMsgsGetStrategyPack() {
  return As<live::netPackInst_s>(netPackTablesGetPack(0x83D3CC48));
}

live::netPackInst_s* mlNetGetPosXZPack() {
  return As<live::netPackInst_s>(&ml::mlNetPosGetData()->types[0].posFullXZ);
}

// The bit the position of the common avatar pack starts at, and that pack's bits.
uint32_t mlNetPosGetPackHolderWord() {
  return netPackCommonGetWorkspace()->avatarWithPos.firstEntry.get()[1].indexInBits;
}

uint32_t mlNetPosGetPackedBits() {
  return netPackCommonGetWorkspace()->avatarWithPos.sizeInBits;
}

void meNetPackSetValues(live::netPackEntry_s* entry) {
  meNetPackSetValues(As<netPackEntry_s>(entry));
}

void meNetPackRecalculateBitOffsets(live::netPackInst_s* pack) {
  meNetPackRecalculateBitOffsets(Own(pack));
}

void netPackInstCompressFrom(live::netPackInst_s* pack, const uint8_t* buffer, uint32_t* data, uint32_t index, uint32_t extraOffset) {
  netPackInstCompressFrom(Own(pack), buffer, static_cast<void*>(data), index, extraOffset);
}

void netPackInstCompressFrom(live::netPackInst_s* pack, const void* buffer, void* data, uint32_t index, uint32_t extraOffset) {
  netPackInstCompressFrom(Own(pack), static_cast<const uint8_t*>(buffer), data, index, extraOffset);
}

void netPackInstCompressFrom(netPackInst_s* pack, const uint8_t* buffer, void* data, uint32_t index, uint32_t extraOffset) {
  netPackInstCompressFrom(static_cast<const netPackInst_s*>(pack), buffer, data, index, extraOffset);
}

void netPackInstCompressTo(live::netPackInst_s* pack, void* buffer, const void* data, uint32_t index, uint32_t extraOffset) {
  netPackInstCompressTo(static_cast<const netPackInst_s*>(Own(pack)), static_cast<uint8_t*>(buffer), data, index, extraOffset);
}

void netPackInstCompressTo(netPackInst_s* pack, uint8_t* buffer, const void* data, uint32_t index, uint32_t extraOffset) {
  netPackInstCompressTo(static_cast<const netPackInst_s*>(pack), buffer, data, index, extraOffset);
}

uint32_t netPackInstGetBits(const live::netPackInst_s* pack) {
  return Own(pack)->sizeInBits;
}

uint32_t netPackInstGetFirstEntryBits(const live::netPackInst_s* pack) {
  return FirstEntryBits(Own(pack));
}

uint32_t netPackInstGetFirstEntryBits(const netPackInst_s* pack) {
  return FirstEntryBits(pack);
}

uint32_t netPackPinataCompressSupportPinataTagTo(uint8_t* buffer, int32_t tag, uint32_t extraOffset) {
  return netPackPinataCompressSupportPinataTagTo(buffer, static_cast<uint32_t>(tag), extraOffset);
}

}  // namespace detip::native::net

namespace detip::native::platform::online {

using net::As;
using net::Own;
using net::kPinataPacks;
using net::netPackTablesGetPack;
using net::netPackTablesGetEntries;

netPackInst_s* liveMsgsGetSessionKeyPack() {
  return As<netPackInst_s>(netPackTablesGetPack(0x83D3CC18));
}

netPackInst_s* mlNetRotGetPack() {
  return As<netPackInst_s>(netPackTablesGetPack(0x83D3CAB4));
}

netPackInst_s* mlNetRotGetYawPack() {
  return As<netPackInst_s>(netPackTablesGetPack(0x83D3CAC4));
}

netPackInst_s* netPackCommonDoGetPack(netPackCommonDoPacks table) {
  constexpr uint32_t kTables[] = {0x83D3CB78, 0x83D3CB88};
  return As<netPackInst_s>(netPackTablesGetPack(kTables[static_cast<uint32_t>(table)]));
}

netPackInst_s* netPackCommonGetAvatarPosPack() {
  return As<netPackInst_s>(netPackTablesGetPack(0x83D3CB08));
}

netPackInst_s* netPackCrateGetPack(netPackCratePacks table) {
  constexpr uint32_t kTables[] = {0x83DBD720, 0x83DBD740, 0x83DC1AF8, 0x83DC1B08};
  return As<netPackInst_s>(netPackTablesGetPack(kTables[static_cast<uint32_t>(table)]));
}

netPackEntry_s* netPackGetAvatarEntries(netPackAvatarEntries table) {
  constexpr uint32_t kTables[] = {0x82BC0D7C, 0x82BF5744, 0x82BF5608, 0x82BF5674, 0x82BF56A8, 0x82BF5640};
  return As<netPackEntry_s>(netPackTablesGetEntries(kTables[static_cast<uint32_t>(table)]));
}

netPackEntry_s* netPackGetBifPlantEntries(netPackBifPlantEntries table) {
  constexpr uint32_t kTables[] = {0x82BD9600, 0x82BD8F3C, 0x82BD9B98, 0x82BD98C0};
  return As<netPackEntry_s>(netPackTablesGetEntries(kTables[static_cast<uint32_t>(table)]));
}

netPackEntry_s* netPackGetBifTreeEntries(netPackBifTreeEntries table) {
  constexpr uint32_t kTables[] = {0x82BD8C58, 0x82BD9320, 0x82BD8FE0};
  return As<netPackEntry_s>(netPackTablesGetEntries(kTables[static_cast<uint32_t>(table)]));
}

netPackEntry_s* netPackGetCrateEntries(netPackCrateEntries table) {
  constexpr uint32_t kTables[] = {0x82BD83A0, 0x82BD7FBC, 0x82BD80F4, 0x82BD822C, 0x82BD8304};
  return As<netPackEntry_s>(netPackTablesGetEntries(kTables[static_cast<uint32_t>(table)]));
}

netPackInst_s* netPackGetCreateScenePack() {
  return As<netPackInst_s>(netPackTablesGetPack(0x83D3CC58));
}

netPackEntry_s* netPackGetCursorEntries(netPackCursorEntries table) {
  constexpr uint32_t kTables[] = {0x82BDA204, 0x82BDA378, 0x82BDA448};
  return As<netPackEntry_s>(netPackTablesGetEntries(kTables[static_cast<uint32_t>(table)]));
}

netPackInst_s* netPackGetCursorMemberPack() {
  return As<netPackInst_s>(netPackTablesGetPack(0x83D3CC18));
}

netPackInst_s* netPackGetFenceCreatePack(uint32_t version) {
  constexpr uint32_t kPacks[] = {0x83DBD810, 0x83DBD7F0, 0x83DBD800};  // live, version 1, version 2
  return As<netPackInst_s>(netPackTablesGetPack(kPacks[version]));
}

netPackInst_s* netPackGetFlagPack() {
  return As<netPackInst_s>(netPackTablesGetPack(0x83DBE3C0));
}

netPackEntry_s* netPackGetFruitEntries(netPackFruitEntries table) {
  constexpr uint32_t kTables[] = {0x82BD7688, 0x82BD7828, 0x82BD75D4, 0x82BD78F8, 0x82BD7A98, 0x82BD78C4};
  return As<netPackEntry_s>(netPackTablesGetEntries(kTables[static_cast<uint32_t>(table)]));
}

netPackEntry_s* netPackGetMarkerEntries(netPackMarkerEntries table) {
  constexpr uint32_t kTables[] = {0x82BDA580, 0x82BDA284, 0x82BDA54C};
  return As<netPackEntry_s>(netPackTablesGetEntries(kTables[static_cast<uint32_t>(table)]));
}

netPackInst_s* netPackGetPieceCountPack() {
  return As<netPackInst_s>(netPackTablesGetPack(0x83DBE560));
}

netPackInst_s* netPackGetToyYawPack() {
  return As<netPackInst_s>(netPackTablesGetPack(0x83D3CAC4));
}

netPackInst_s* netPackPinataAvatarGetCreatePack(uint32_t version) {
  constexpr uint32_t kPacks[] = {0x83DBD588, 0x83DBD568, 0x83DBD578};  // live, version 1, version 2
  return As<netPackInst_s>(netPackTablesGetPack(kPacks[version]));
}

netPackInst_s* netPackPinataEggGetCreatePack() {
  return As<netPackInst_s>(netPackTablesGetPack(0x83DBD7E0));
}

netPackInst_s* netPackPinataEggGetDOV1Pack() {
  return As<netPackInst_s>(netPackTablesGetPack(0x83DBD7C0));
}

netPackInst_s* netPackPinataEggGetDOV2Pack() {
  return As<netPackInst_s>(netPackTablesGetPack(0x83DBD7D0));
}

netPackInst_s* netPackPinataGetBudModesPack(uint32_t version) {
  constexpr uint32_t kPacks[] = {0x83DBD700, 0x83DBD6C0, 0x83DBD6E0};  // live, version 1, version 2
  return As<netPackInst_s>(netPackTablesGetPack(kPacks[version]));
}

netPackInst_s* netPackPinataGetBudValuesPack(uint32_t version) {
  constexpr uint32_t kPacks[] = {0x83DBD710, 0x83DBD6D0, 0x83DBD6F0};  // live, version 1, version 2
  return As<netPackInst_s>(netPackTablesGetPack(kPacks[version]));
}

netPackInst_s* netPackPinataGetFertiliserPilePack() {
  return As<netPackInst_s>(netPackTablesGetPack(0x83DBD820));
}

netPackInst_s* netPackPinataGetFlowerHeadSpinPack() {
  return As<netPackInst_s>(netPackTablesGetPack(0x83DBD840));
}

netPackInst_s* netPackPinataGetFlowerHeadValuePack() {
  return As<netPackInst_s>(netPackTablesGetPack(0x83DBD850));
}

netPackInst_s* netPackPinataGetFruitDOV1Pack() {
  return As<netPackInst_s>(netPackTablesGetPack(0x83DBD860));
}

netPackInst_s* netPackPinataGetFruitDOV1TreePack() {
  return As<netPackInst_s>(netPackTablesGetPack(0x83DBD870));
}

netPackInst_s* netPackPinataGetGameIdPack() {
  return As<netPackInst_s>(netPackTablesGetPack(0x83DBE330));
}

netPackInst_s* netPackPinataGetLevelPack(uint32_t version) {
  constexpr uint32_t kPacks[] = {0x83DBE500, 0x83DBE340, 0x83DBE500};  // live, version 1, version 2
  return As<netPackInst_s>(netPackTablesGetPack(kPacks[version]));
}

netPackInst_s* netPackPinataGetPack(uint32_t offset) {
  return As<netPackInst_s>(netPackTablesGetPack(kPinataPacks + offset));
}

netPackInst_s* netPackPinataGetProduceDOV1Pack() {
  return As<netPackInst_s>(netPackTablesGetPack(0x83DBD974));
}

netPackInst_s* netPackPinataGetProduceDOV2Pack() {
  return As<netPackInst_s>(netPackTablesGetPack(0x83DBD9A4));
}

netPackInst_s* netPackPinataGetProducePack() {
  return As<netPackInst_s>(netPackTablesGetPack(0x83DBD9D4));
}

netPackInst_s* netPackPinataGetSeedPack(uint32_t version) {
  constexpr uint32_t kPacks[] = {0x83DBDA40, 0x83DBDA14, 0x83DBDA24};  // live, version 1, version 2
  return As<netPackInst_s>(netPackTablesGetPack(kPacks[version]));
}

netPackInst_s* netPackPinataGetSmallPack() {
  return As<netPackInst_s>(netPackTablesGetPack(0x83DBD910));
}

netPackInst_s* netPackPinataGetSpadeUpdatePack() {
  return As<netPackInst_s>(netPackTablesGetPack(0x83DBDA84));
}

netPackInst_s* netPackPinataGetVegetablePack(uint32_t version) {
  constexpr uint32_t kPacks[] = {0x83DBDB08, 0x83DBDAE8, 0x83DBDAF8};  // live, version 1, version 2
  return As<netPackInst_s>(netPackTablesGetPack(kPacks[version]));
}

netPackInst_s* netPackPinataHomeGetDOV1Pack() {
  return As<netPackInst_s>(netPackTablesGetPack(0x83DBD8F0));
}

netPackInst_s* netPackPinataHouseBlockGetModePack() {
  return As<netPackInst_s>(netPackTablesGetPack(0x83DBD920));
}

netPackInst_s* netPackPinataHouseBlockGetTimerPack() {
  return As<netPackInst_s>(netPackTablesGetPack(0x83DBD930));
}

netPackInst_s* netPackPinataMoneyGetCreatePack() {
  return As<netPackInst_s>(netPackTablesGetPack(0x83DBD944));
}

netPackInst_s* netPackPinataPropGetCreatePack() {
  return As<netPackInst_s>(netPackTablesGetPack(0x83DBD9F4));
}

netPackInst_s* netPackPinataPropGetLampPack() {
  return As<netPackInst_s>(netPackTablesGetPack(0x83DBDA04));
}

netPackInst_s* netPackPinataToyGetKindPack() {
  return As<netPackInst_s>(netPackTablesGetPack(0x83DBDA94));
}

netPackInst_s* netPackPinataToyGetLampPack() {
  return As<netPackInst_s>(netPackTablesGetPack(0x83DBDAA4));
}

netPackInst_s* liveMsgsInstGetOnlineHeaderPack() {
  return As<netPackInst_s>(live::liveMsgsGetHeaderPackInst());
}

netPackInst_s* mlNetPosGetPack() {
  return As<netPackInst_s>(&ml::mlNetPosGetData()->types[0].pos);
}

uint32_t netPackGetFirstPieceBit() {
  return net::netPackTablesGetPack(net::kPinataPacks + 496)->sizeInBits;
}

void meNetPackSetValues(netPackEntry_s* entry) {
  net::meNetPackSetValues(As<net::netPackEntry_s>(entry));
}

void meNetPackRecalculateBitOffsets(netPackInst_s* pack) {
  net::meNetPackRecalculateBitOffsets(Own(pack));
}

void netPackInstCompressFrom(const netPackInst_s* pack, const uint8_t* buffer, void* data, uint32_t index, uint32_t extraOffset) {
  net::netPackInstCompressFrom(static_cast<const net::netPackInst_s*>(Own(pack)), buffer, data, index, extraOffset);
}

void netPackInstCompressTo(const netPackInst_s* pack, uint8_t* buffer, const void* data, uint32_t index, uint32_t extraOffset) {
  net::netPackInstCompressTo(static_cast<const net::netPackInst_s*>(Own(pack)), buffer, data, index, extraOffset);
}

uint32_t netPackInstGetEntryBits(const netPackInst_s* pack, uint32_t index) {
  const net::netPackInst_s* own = Own(pack);
  return own->firstEntry != nullptr ? own->firstEntry.get()[index].sizeInBits : 0u;
}

uint32_t netPackInstGetFirstEntryBits(const netPackInst_s* pack) {
  return net::FirstEntryBits(Own(pack));
}

uint32_t netPackInstGetSizeInBits(const netPackInst_s* pack) {
  return Own(pack)->sizeInBits;
}

uint32_t netPackDOV1PinataCompressBoolTo(uint8_t* buffer, uint32_t flag, uint32_t extraOffset) {
  return net::netPackDOV1PinataCompressBoolTo(buffer, static_cast<int32_t>(flag), extraOffset);
}

uint32_t netPackCommonDoWithSizeAndObjDefIdAndParamsAidMASTERTo(uint8_t* buffer, obj::objInst_s* obj, uint32_t size, uint32_t extraOffset, uint32_t global) {
  return net::netPackCommonDoWithSizeAndObjDefIdAndParamsAidMASTERTo(buffer, obj, size, extraOffset, static_cast<int32_t>(global));
}

}  // namespace detip::native::platform::online

namespace detip::native::live {

netPackInst_s* liveMsgsInstGetHeaderPack() {
  return net::As<netPackInst_s>(liveMsgsGetHeaderPackInst());
}

netPackInst_s* liveMsgsGetNetPack() {
  return liveMsgsInstGetHeaderPack();
}

void netPackInstCompressFrom(netPackInst_s* pack, const void* buffer, void* data, uint32_t index, uint32_t extraOffset) {
  net::netPackInstCompressFrom(static_cast<const net::netPackInst_s*>(net::Own(pack)), static_cast<const uint8_t*>(buffer), data, index, extraOffset);
}

}  // namespace detip::native::live
