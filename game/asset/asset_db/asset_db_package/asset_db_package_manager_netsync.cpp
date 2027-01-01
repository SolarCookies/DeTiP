// asset_db_package_manager_netsync, native: the package manager in a network game: the boxes tell each other which
// packages they load and free, load them along with each other and ack the loads, and the host's preloaded packages
// are sent to every box that joins. The package manager's own setup sits here too (placed by its link neighbours).
//
// The messages go through the game's live and net modules (asset_pending.h), whose packs decide the bits on the wire;
// a value handed to a pack is a host number here where the guest's was a big endian word.

#include <cstring>
#include <mutex>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/asset/asset_db/asset_db_package/asset_db_package_support.h"
#include "game/asset/asset_pending.h"
#include "game/asset/asset_support.h"
#include "game/ds/ds_list2.h"
#include "game/fs/fs.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/loc/loc.h"

namespace detip::native::asset {

using assetpm::BlockAt;
using assetpm::BlockCount;
using assetpm::LocalSessionKey;
using assetpm::SessionIsRunning;

namespace {

// The messages of the package manager's network sync.
constexpr uint32_t kMsgRequestPreloadList = 462;
constexpr uint32_t kMsgInitialPackageList = 463;
constexpr uint32_t kMsgLoad = 464;
constexpr uint32_t kMsgLoadComplete = 465;
constexpr uint32_t kMsgFree = 466;
constexpr uint32_t kMsgChannel = 6;

// The network timer a load unit starts with when a network load sets it up: how long it waits for acks, in seconds.
constexpr float kNetSyncAckTimeout = 10000.0f;  // 0x82161140

constexpr uint32_t kPackageRootSize = 260;
constexpr int32_t kPackageDbSpeed = 3;

using LoadUnit = assetDbPackageManagerLoadUnit_s;

assetDbPackageManagerNetSyncWorkspace_s* NetSync() {
  return assetDbPackageManagerGetNetSyncWorkspace();
}

LoadUnit* NetSyncUnit(uint32_t index) {
  return &NetSync()->dynamicPackages[index];
}

// A message's data buffer, its bytes zeroed first when clear is 1. The flag is the caller's own choice, not a send or
// receive switch: pass what the original puts in r3.
void* GetDataBuffer(uint32_t clear) {
  return live::meLiveMsgsInstGetDataBuffer(clear);
}

void CompressTo(live::netPackInst_s* pack, void* buffer, const void* data, uint32_t bitOffset) {
  net::netPackInstCompressTo(pack, buffer, data, 0, bitOffset);
}

void CompressFrom(live::netPackInst_s* pack, const void* buffer, void* data, uint32_t bitOffset) {
  net::netPackInstCompressFrom(pack, buffer, data, 0, bitOffset);
}

// The live message unpacked into the static data buffer (and its two header bytes into header when given).
void Unpack(live::liveMsg_s* msg, uint8_t* header, void* buffer, uint32_t msgOffset) {
  live::liveMsgsInstUnpackUsingStaticBufferForEx(msg, header, buffer, 0, msgOffset);
}

// One message of the network sync sent to the box at address through the outbox.
void SendTo(void* address, uint32_t msgId, const void* header, const void* buffer, uint32_t bits) {
  live::liveMsgsOutboxSendEx(0, live::kSessionKeyCurrent, 1, msgId, kMsgChannel, header, buffer, bits, address, 0, 1, 0, 0);
}

// A message sent to the member of the session sessionKey picks with that key, when the session runs and the member is
// connected. member goes to liveSessionGroupGetAddress as the caller passed it.
void SendToMember(uint32_t sessionKey, uint32_t member, uint32_t msgId, const void* buffer, uint32_t bits) {
  live::liveSessionInst_s* session = live::liveSessionsGetInstance(sessionKey);
  if (session == nullptr || !SessionIsRunning(session)) {
    return;
  }
  if (static_cast<int8_t>(member) == -1 || live::liveSessionInstIsMemberConnected(session, static_cast<uint8_t>(member)) == 0) {
    return;
  }
  void* address = live::liveSessionGroupGetAddress(live::liveSessionInstGetMembers(session), member);
  if (address != nullptr) {
    SendTo(address, msgId, nullptr, buffer, bits);
  }
}

// A message sent to every connected member of session in turn.
void SendToMembers(live::liveSessionInst_s* session, uint32_t msgId, const void* header, const void* buffer, uint32_t bits) {
  const int32_t count = live::liveSessionInstGetMemberCount(session);
  for (int32_t index = 0; index < count; ++index) {
    const uint8_t member = live::liveSessionInstGetMemberKey(session, index);
    if (live::liveSessionInstIsMemberConnected(session, member) == 0) {
      continue;
    }
    void* address = live::liveSessionGroupGetAddress(live::liveSessionInstGetMembers(session), member);
    if (address != nullptr) {
      SendTo(address, msgId, header, buffer, bits);
    }
  }
}

// assetDbPackageManagerInitLoadUnit after its memset, as the network sync inlines it (its own store order).
void ResetLoadUnit(LoadUnit* unit) {
  unit->finishedLoading = 1;
  unit->loadingBundleId = -1;
  unit->packageInfoIndex = -1;
  unit->requiredPackageId = -1;
  unit->netSyncPlayer = kNoNetSyncPlayer;
}

}  // namespace

// The network sync's workspace at 0x83D27C48, made on first use. The guest's constructs its preload list where no
// decompiled function shows; here it is made with the workspace, for whole load units.
assetDbPackageManagerNetSyncWorkspace_s* assetDbPackageManagerGetNetSyncWorkspace() {
  static assetDbPackageManagerNetSyncWorkspace_s* const workspace = [] {
    assetDbPackageManagerNetSyncWorkspace_s* made = New<assetDbPackageManagerNetSyncWorkspace_s>();
    ds::dsList2ConstructX(&made->preloadedPackages, static_cast<int32_t>(sizeof(LoadUnit)), 1, 0);
    return made;
  }();
  return workspace;
}

// assetDbPackageManagerNetSyncInit() (proposed name): every load unit kept for the other boxes cancelled and cleared,
// and the tables of pending units and freed packages emptied; no preload list yet.
void assetDbPackageManagerNetSyncInit() {
  assetDbPackageManagerNetSyncWorkspace_s* netSync = NetSync();
  for (uint32_t index = 0; index < kNetSyncUnits; ++index) {
    LoadUnit* unit = NetSyncUnit(index);
    assetDbPackageManagerCancelLoad(unit);
    std::memset(static_cast<void*>(unit), 0, sizeof(LoadUnit));
    ResetLoadUnit(unit);
    netSync->pendingUnits[index] = nullptr;
  }
  for (uint32_t index = 0; index < kNetSyncUnits; ++index) {
    netSync->freedPackages[index] = 0;
  }
  netSync->freedCount = 0;
  netSync->packagesPreloaded = 0;
}
DETIP_NATIVE(sub_821CD398, assetDbPackageManagerNetSyncInit);

// assetDbPackageManagerNetSyncRequestPreloadList(): the host asked for its preloaded packages (the session's key and
// ours in a two byte message), when the session runs; the preload list counts as not in yet.
// Retail quirk: the session's key and state are read before the null check, through guest address 0 for no session;
// natively a missing session sends nothing.
void assetDbPackageManagerNetSyncRequestPreloadList() {
  live::liveSessionInst_s* session = live::liveSessionsGetInstance(live::kSessionKeyCurrent);
  if (session != nullptr) {
    const uint32_t sessionKey = live::liveSessionInstGetKey(session) & 0xFFu;
    uint8_t request[2];
    request[0] = static_cast<uint8_t>(sessionKey);
    request[1] = static_cast<uint8_t>(LocalSessionKey(sessionKey));
    if (SessionIsRunning(session)) {
      live::meLiveSessionGroupSendToSingleBox(session, 0xFFFFFFFFu, live::liveSessionInstGetHostAddress(session), 1, kMsgRequestPreloadList, kMsgChannel, request, 0, 0, 0);
    }
  }
  NetSync()->packagesPreloaded = 0;
}
DETIP_NATIVE(sub_821CD440, assetDbPackageManagerNetSyncRequestPreloadList);

// assetDbPackageManagerNetSyncSendInitialPackageList(sessionKey, member): the ids of every package in use here (its
// info's user count nonzero), and their count, sent to the member that asked.
void assetDbPackageManagerNetSyncSendInitialPackageList(uint32_t sessionKey, uint32_t member) {
  void* buffer = GetDataBuffer(1);
  const ds::dsList2_s& infos = assetDbPackageManagerGetWorkspace()->packageInfos;
  live::netPackInst_s* valuePack = net::netPackPinataGetValuePack();
  live::netPackInst_s* packageIdPack = net::netPackPinataGetPackageIdPack();
  uint32_t value = 0;
  uint32_t count = 0;
  uint32_t bits = net::netPackInstGetBits(valuePack);
  for (uint32_t index = 0; index < BlockCount(infos); ++index) {
    const assetDbPackageManagerPackageInfo_s* info = BlockAt<assetDbPackageManagerPackageInfo_s>(infos, index);
    if (info->users == 0) {
      continue;
    }
    value = static_cast<uint32_t>(info->packageId);
    ++count;
    CompressTo(packageIdPack, buffer, &value, bits);
    bits += net::netPackInstGetBits(packageIdPack);
  }
  value = count;
  CompressTo(valuePack, buffer, &value, 0);
  SendToMember(sessionKey, member, kMsgInitialPackageList, buffer, bits);
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_821CD528, assetDbPackageManagerNetSyncSendInitialPackageList);

// meHandleInitialPackageList(msg, msgOffset): the host's package list: each package loaded (blocking) into a new load
// unit of the preloaded list. The preload list is in.
void meHandleInitialPackageList(void* msg, uint32_t msgOffset) {
  void* buffer = GetDataBuffer(0);
  Unpack(static_cast<live::liveMsg_s*>(msg), nullptr, buffer, msgOffset);
  live::netPackInst_s* valuePack = net::netPackPinataGetValuePack();
  live::netPackInst_s* packageIdPack = net::netPackPinataGetPackageIdPack();
  uint32_t value = 0;
  CompressFrom(valuePack, buffer, &value, 0);
  uint32_t count = value;
  uint32_t bits = net::netPackInstGetBits(valuePack);
  ds::dsList2_s* preloaded = &NetSync()->preloadedPackages;
  for (; count != 0; --count) {
    CompressFrom(packageIdPack, buffer, &value, bits);
    bits += net::netPackInstGetBits(packageIdPack);
    LoadUnit* unit = reinterpret_cast<LoadUnit*>(assetpm::List2InsertGrowing(preloaded));
    assetDbPackageManagerLoadPackageByIdButThisIsSlow(unit, static_cast<int32_t>(value), 1);
  }
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
  NetSync()->packagesPreloaded = 1;
}
DETIP_NATIVE(sub_821CD6F0, meHandleInitialPackageList);

// assetDbPackageManagerNetSyncSendLoad(unit, packageId): the other boxes are told to load the package along with the
// unit (the package id, the unit's number and a header of the session's key and ours). The unit waits for an ack from
// every member and times out after 10000 seconds. The guest sent the unit's address; natively a unit has no 32 bit
// address, so it sends the unit's slot in the pending table (the ack sends it back, and only pending units are
// looked up), as the number the other box keeps.
void assetDbPackageManagerNetSyncSendLoad(assetDbPackageManagerLoadUnit_s* unit, uint32_t packageId) {
  void* buffer = GetDataBuffer(1);
  live::netPackInst_s* valuePack = net::netPackPinataGetValuePack();
  live::netPackInst_s* packageIdPack = net::netPackPinataGetPackageIdPack();
  uint32_t value = packageId;
  CompressTo(packageIdPack, buffer, &value, 0);
  value = 0;
  for (uint32_t index = 0; index < kNetSyncUnits; ++index) {
    if (NetSync()->pendingUnits[index] == unit) {
      value = index + 1;
      break;
    }
  }
  const uint32_t idBits = net::netPackInstGetBits(packageIdPack);
  CompressTo(valuePack, buffer, &value, idBits);
  const uint32_t bits = net::netPackInstGetBits(valuePack) + idBits;
  live::liveSessionInst_s* session = live::liveSessionsGetInstance(live::kSessionKeyCurrent);
  unit->netSyncAcks = session != nullptr ? static_cast<uint32_t>(live::liveSessionInstGetMemberCount(session)) : 0u;
  unit->netSyncPlayer = static_cast<uint8_t>(LocalSessionKey(live::kSessionKeyCurrent));
  unit->netSyncTimer = kNetSyncAckTimeout;
  if (session != nullptr) {
    const uint32_t sessionKey = live::liveSessionInstGetKey(session) & 0xFFu;
    uint8_t header[2];
    header[0] = static_cast<uint8_t>(sessionKey);
    header[1] = static_cast<uint8_t>(LocalSessionKey(sessionKey));
    if (SessionIsRunning(session)) {
      SendToMembers(session, kMsgLoad, header, buffer, bits);
    }
  }
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_821CD860, assetDbPackageManagerNetSyncSendLoad);

// meHandleLoad(msg, msgOffset): another box loads a package: it is loaded here too in a free network load unit, which
// acks to the sender once it is in. Without a free unit, or while the inbox does not run white noise handlers, the
// load is acked at once.
void meHandleLoad(void* msg, uint32_t msgOffset) {
  void* buffer = GetDataBuffer(0);
  uint8_t header[2] = {};
  Unpack(static_cast<live::liveMsg_s*>(msg), header, buffer, msgOffset);
  uint32_t packageId = 0;
  uint32_t remoteUnit = 0;
  CompressFrom(net::netPackPinataGetPackageIdPack(), buffer, &packageId, 0);
  CompressFrom(net::netPackPinataGetValuePack(), buffer, &remoteUnit, net::netPackInstGetBits(net::netPackPinataGetPackageIdPack()));
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
  int32_t slot = -1;
  for (uint32_t index = 0; index < kNetSyncUnits; ++index) {
    if (LoadAid(NetSyncUnit(index)->aidHash) == 0) {
      slot = static_cast<int32_t>(index);
      break;
    }
  }
  if (slot < 0 || live::liveMsgsInboxGetHandleWhiteNoise() == 0) {
    assetDbPackageManagerNetSyncSendLoadComplete(header[0], header[1], packageId, remoteUnit);
    return;
  }
  LoadUnit* unit = NetSyncUnit(static_cast<uint32_t>(slot));
  assetDbPackageManagerLoadPackageByIdButThisIsSlow(unit, static_cast<int32_t>(packageId), 0);
  unit->netSyncAcks = 0;
  unit->netSyncTimer = kNetSyncAckTimeout;
  unit->netSyncPlayer = header[1];
  unit->netSyncRemoteUnit = remoteUnit;
  unit->netSyncRemoteSpare = 0;
}
DETIP_NATIVE(sub_821CDA88, meHandleLoad);

// assetDbPackageManagerNetSyncSendLoadComplete(sessionKey, member, packageId, remoteUnit): the ack of a load another
// box asked for, back to that member: the package id and the asking box's own load unit number.
void assetDbPackageManagerNetSyncSendLoadComplete(uint32_t sessionKey, uint32_t member, uint32_t packageId, uint32_t remoteUnit) {
  void* buffer = GetDataBuffer(1);
  live::netPackInst_s* valuePack = net::netPackPinataGetValuePack();
  live::netPackInst_s* packageIdPack = net::netPackPinataGetPackageIdPack();
  uint32_t value = packageId;
  CompressTo(packageIdPack, buffer, &value, 0);
  value = remoteUnit;
  const uint32_t idBits = net::netPackInstGetBits(packageIdPack);
  CompressTo(valuePack, buffer, &value, idBits);
  const uint32_t bits = net::netPackInstGetBits(valuePack) + idBits;
  SendToMember(sessionKey, member, kMsgLoadComplete, buffer, bits);
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_821CDBF8, assetDbPackageManagerNetSyncSendLoadComplete);

// meHandleLoadComplete(msg, msgOffset): another box finished a load one of our units asked for: when the unit is still
// pending, it waits for one ack less. The unit is the slot number assetDbPackageManagerNetSyncSendLoad sent.
void meHandleLoadComplete(void* msg, uint32_t msgOffset) {
  void* buffer = GetDataBuffer(0);
  Unpack(static_cast<live::liveMsg_s*>(msg), nullptr, buffer, msgOffset);
  uint32_t value = 0;
  CompressFrom(net::netPackPinataGetPackageIdPack(), buffer, &value, 0);  // the package id, overwritten by the unit
  CompressFrom(net::netPackPinataGetValuePack(), buffer, &value, net::netPackInstGetBits(net::netPackPinataGetPackageIdPack()));
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
  if (value == 0 || value > kNetSyncUnits) {
    return;
  }
  LoadUnit* unit = NetSync()->pendingUnits[value - 1];
  if (unit == nullptr) {
    return;
  }
  if (unit->netSyncAcks != 0) {
    --unit->netSyncAcks;
  }
}
DETIP_NATIVE(sub_821CDD90, meHandleLoadComplete);

// assetDbPackageManagerNetSyncSendFree(packageId): every connected member of the running session is told the package
// was freed here.
void assetDbPackageManagerNetSyncSendFree(uint32_t packageId) {
  void* buffer = GetDataBuffer(1);
  live::netPackInst_s* packageIdPack = net::netPackPinataGetPackageIdPack();
  uint32_t value = packageId;
  CompressTo(packageIdPack, buffer, &value, 0);
  live::liveSessionInst_s* session = live::liveSessionsGetInstance(live::kSessionKeyCurrent);
  const uint32_t bits = net::netPackInstGetBits(packageIdPack);
  if (session != nullptr && SessionIsRunning(session)) {
    SendToMembers(session, kMsgFree, nullptr, buffer, bits);
  }
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_821CDE98, assetDbPackageManagerNetSyncSendFree);

// meHandleFree(msg, msgOffset): another box freed a package: every network load unit of that package is cancelled
// (while it loads) or has its bundles freed, and is cleared.
void meHandleFree(void* msg, uint32_t msgOffset) {
  void* buffer = GetDataBuffer(0);
  Unpack(static_cast<live::liveMsg_s*>(msg), nullptr, buffer, msgOffset);
  uint32_t packageId = 0;
  CompressFrom(net::netPackPinataGetPackageIdPack(), buffer, &packageId, 0);
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
  for (uint32_t index = 0; index < kNetSyncUnits; ++index) {
    LoadUnit* unit = NetSyncUnit(index);
    if (static_cast<uint32_t>(unit->requiredPackageId) != packageId) {
      continue;
    }
    if (unit->isLoading != 0) {
      assetDbPackageManagerCancelLoad(unit);
    } else {
      assetDbPackageManagerFreeBundlesUsingLoadUnit(unit);
    }
    std::memset(static_cast<void*>(unit), 0, sizeof(LoadUnit));
    ResetLoadUnit(unit);
  }
}
DETIP_NATIVE(sub_821CDFF8, meHandleFree);

// meLiveMsgHandler(user, msg, msgOffset): the inbox handler of the network sync's messages, by message id. Returns 0
// (S_OK).
int32_t meLiveMsgHandler(uint32_t user, void* msg, uint32_t msgOffset) {
  uint32_t header = 0;
  CompressFrom(live::liveMsgsInstGetHeaderPack(), msg, &header, msgOffset);
  const uint32_t msgId = header & 0xFFFFu;
  switch (msgId - kMsgRequestPreloadList) {
    case 0: {
      uint8_t request[2] = {};
      Unpack(static_cast<live::liveMsg_s*>(msg), request, nullptr, msgOffset);
      assetDbPackageManagerNetSyncSendInitialPackageList(request[0], request[1]);
      break;
    }
    case kMsgInitialPackageList - kMsgRequestPreloadList:
      meHandleInitialPackageList(msg, msgOffset);
      break;
    case kMsgLoad - kMsgRequestPreloadList:
      meHandleLoad(msg, msgOffset);
      break;
    case kMsgLoadComplete - kMsgRequestPreloadList:
      meHandleLoadComplete(msg, msgOffset);
      break;
    case kMsgFree - kMsgRequestPreloadList:
      meHandleFree(msg, msgOffset);
      break;
    default:
      break;
  }
  return 0;
}
DETIP_NATIVE(sub_821CE118, meLiveMsgHandler);

// assetDbPackageManagerInit(packageRoot): the workspace set up under packageRoot, the package database registered,
// the look up table read when the install has packages.json (packageRoot + "packageLut.plt" on the guest), and the
// language's texts loaded as the common bundle when they are there (then the demand assets count as in). Returns 1
// when the table was read, else 0. The guest checked the .bnl file loc names; natively the assets layer opens the
// installed texts that path stands for.
int32_t assetDbPackageManagerInit(const char* packageRoot) {
  assetDbPackageManagerWorkspace_s* workspace = assetDbPackageManagerGetWorkspace();
  libcmt::strncpy_s(workspace->packageRoot, kPackageRootSize, packageRoot, kPackageRootSize - 1);
  workspace->packagesLoaded = 0;
  workspace->packagesOpened = 0;
  workspace->isLoading = 0;
  workspace->virtualLoaded = 0;
  workspace->physicalLoaded = 0;
  workspace->virtualInUse = 0;
  workspace->physicalInUse = 0;
  workspace->lutTimestamp = 0;
  workspace->netSyncWait = 0;
  ds::dsList2ConstructX(&workspace->pendingReadList, static_cast<int32_t>(sizeof(Ptr<LoadUnit>)), 1, 0);
  const bool missing = assets::PackagesGetTable() == nullptr;
  {
    std::lock_guard lock(workspace->bundleListLock);
    ds::dsList2ConstructX(&workspace->bundleList, static_cast<int32_t>(sizeof(assetDbPackageManagerBundleData_s)), 1, 0);
  }
  assetDbInsertX(meGetPackageTimestamp, meLoadAssetFromPackage, nullptr, meFreeAssetFromPackage, nullptr, nullptr, nullptr, meFindFromPackage, kPackageDbSpeed, nullptr);

  int32_t lutRead = 0;
  if (!missing) {
    const uint32_t timestamp = meReadLUTFile(workspace);
    lutRead = 1;
    workspace->lutTimestamp = timestamp;
  }

  int32_t error = 0;
  assets::Bundle_s* texts = assets::TextsOpen(loc::locMainGetBundlesPath(), &error);
  if (texts != nullptr) {
    LoadUnit unit;
    assetDbPackageManagerInitLoadUnit(&unit);
    meAddNewBundleDataUnit(workspace, texts, -1, 1, 0xFFFFFFFFu, &unit);
    loc::locMainGetWorkspace().demandAssetsLoaded = 1;
  }
  return lutRead;
}
DETIP_NATIVE(sub_821CE210, assetDbPackageManagerInit);

}  // namespace detip::native::asset
