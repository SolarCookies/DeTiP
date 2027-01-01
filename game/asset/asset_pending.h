#pragma once

// asset, native: what the native asset system calls that has no native version yet. Declared only, with the guest
// symbol each stands for where there is one; declarations other pending headers already have are repeated word for
// word.
//
// The assets layer (namespace assets, to be implemented in assets)
// ======================================================================
//
// The stage 1 asset system read CAFF sections: the pack's index (db_index.bin, debug_hash.bin) named every asset, the
// section library read an asset's file out of debug_pack.bin and relocated its pointers, a package's .pkg file held its
// bundles, and packageLut.plt said which packages a root entity needs. The installer turns all of that into the
// installed content (docs/native_install.md): content/index.csv, one file per asset in its own format (DDS, glb, json,
// csv, wav, mp4) and packages.json. The assets layer is the one place that reads it; the asset system above keeps the
// game's own bookkeeping (units, reference counts, databases, packages, bundles) and asks the layer for three things:
//
// 1. The index. content/index.csv read once: per asset its name, its 64 bit aid (as a number), its type number (the
//    aid's top 7 bits, the index of the type in the Types table), its timestamp from db_index.bin and whether the
//    installer wrote a file for it. Lookups by position, by aid and by name (case ignored, as the aid hash ignores
//    case). This stands for db_index.bin, debug_hash.bin and the hash table search of the packed file.
//
// 2. Opening one asset. Open(aid) reads the asset's installed file and builds its typed native data: the native struct
//    the game's modules read through assetManOpen. Which struct is the kind's: a texture (dbTexture_s with its render
//    texture id, from the DDS and its textures.csv row), a model or accessory (dbModel_s and its units, from the glb and
//    its DETIP_scenegraph extension), a skeleton, an animation or a cutscene (from their glb), a json or csv document
//    built into the record structs its module reads (the fx streams in host order, tables, requirements, markers,
//    scripts), a wave (wav and its bank json) or a movie (mp4). The layer owns what it built: the handle (Asset_s)
//    gives the data, its kind and two sizes (the CPU bytes, the guest's .data block, and the GPU bytes, the guest's
//    .gpu block), and Close frees it all. A handle is what the guest's section was: the asset system keeps it in the
//    database asset and closes it on free. OpenBegin starts the same work in the background; the asset system polls
//    the request from its tick (RequestIsDone, then RequestFinishAsset), so a callback still runs on the main thread
//    at the same point of the frame as the guest's did.
//
// 3. Packages and bundles, from packages.json. PackagesGetTable gives the look up table packageLut.plt held (its
//    timestamp, the root entities with their package, the packages with their timestamps and bundle ids, the sizes of
//    every bundle by id); PackageGetHeader gives what a package file's 4 KB header held (its bundles in order, their
//    offsets and sizes kept as numbers). BundleOpenBegin opens one bundle in the background, like the guest's
//    asynchronous section load of a bundle: the bundle owns the native data of every asset in it, which the asset
//    system reads by index from 1 (as the section library numbered them) with the asset's aid name. TextsOpenBegin and
//    TextsOpen do the same for the texts of a language (a .bnl bundle on the guest, content/texts/<language>.csv
//    installed), named by the path loc gives. BundleClose frees a bundle and its assets' data.
//
// Errors are the Win32 numbers the guest's file calls gave (2 for a missing file), so the game's dirty disc reports
// keep their codes. Nothing here byte swaps: every installed format is little endian or text.

#include <cstdarg>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/live/live_session_keys.h"
#include "platform/platform_win32.h"

namespace detip::native::assets {

struct Asset_s;
struct Bundle_s;
struct Request_s;

// What an opened asset's data is.
enum Kind_e : uint32_t {
  kKindNone = 0,
  kKindTexture = 1,    // dbTexture_s, its frames slices of a render texture made from the DDS
  kKindModel = 2,      // dbModel_s (model, accessorymodel, modelextras)
  kKindSkeleton = 3,
  kKindAnimation = 4,  // the timeVaryingData the game's decoders read, built from the glb's keys
  kKindCutscene = 5,
  kKindRecords = 6,    // a json or csv document built into the records its module reads
  kKindWave = 7,
  kKindMovie = 8,
  kKindTexts = 9,      // one asset of a language's texts
};

// The index (content/index.csv).
int32_t IndexIsLoaded();
uint32_t IndexGetCount();
uint32_t IndexGetInstalledCount();         // the first ones are the install's, the rest made for mods (assets/asset_made.h)
const char* IndexGetName(uint32_t index);
uint64_t IndexGetAid(uint32_t index);
uint32_t IndexGetTimeStamp(uint32_t index);
int32_t IndexHasFile(uint32_t index);
const char* IndexGetFile(uint32_t index);  // the installed file, relative to the content root; empty for none
int32_t IndexFindAid(uint64_t aid);        // the position of aid, -1 when the index has none

// One asset. Open gives null when the index has no file for aid or the file cannot be read.
Asset_s* Open(uint64_t aid, int32_t* error);
Request_s* OpenBegin(uint64_t aid);
void Close(Asset_s* asset);
Kind_e AssetGetKind(const Asset_s* asset);
void* AssetGetData(const Asset_s* asset);
uint32_t AssetGetDataSize(const Asset_s* asset);
uint32_t AssetGetGpuSize(const Asset_s* asset);

// Requests running in the background. A finished request is freed by its finish call, which gives null and the error
// when the open failed.
int32_t RequestIsDone(const Request_s* request);
Asset_s* RequestFinishAsset(Request_s* request, int32_t* error);
Bundle_s* RequestFinishBundle(Request_s* request, int32_t* error);

// Bundles. Asset indices run from 1 to the count.
Request_s* BundleOpenBegin(int32_t bundleId);
Request_s* TextsOpenBegin(const char* bundlesPath);
Bundle_s* TextsOpen(const char* bundlesPath, int32_t* error);
uint32_t BundleGetNumAssets(const Bundle_s* bundle);
const char* BundleGetAssetName(const Bundle_s* bundle, uint32_t index);  // the asset's aid string
void* BundleGetAssetData(const Bundle_s* bundle, uint32_t index);
uint32_t BundleGetAssetDataSize(const Bundle_s* bundle, uint32_t index);
uint32_t BundleGetAssetGpuSize(const Bundle_s* bundle, uint32_t index);
void BundleClose(Bundle_s* bundle);

// Packages (packages.json).
struct PackageRoot_s {
  uint64_t aid;  // the root entity's aid, as a number
  int32_t packageId;
};

struct PackageInfo_s {
  int32_t packageId;
  uint32_t timestamp;
  uint32_t numBundles;
  const int32_t* bundleIds;
};

struct PackageBundleSizes_s {
  int32_t bundleId;
  uint32_t virtualSize;
  uint32_t physicalSize;
};

struct PackageTable_s {
  uint32_t timestamp;
  uint32_t numRoots;
  const PackageRoot_s* roots;
  uint32_t numPackages;
  const PackageInfo_s* packages;
  uint32_t numBundleSizes;
  const PackageBundleSizes_s* bundleSizes;
};

struct PackageBundle_s {
  int32_t bundleId;
  uint32_t offset;
  uint32_t fileSize;
};

struct PackageHeader_s {
  int32_t packageId;
  uint32_t numBundles;
  const PackageBundle_s* bundles;
};

const PackageTable_s* PackagesGetTable();               // null when the install has no packages.json
const PackageHeader_s* PackageGetHeader(int32_t packageId);  // null for a package the table does not know

}  // namespace detip::native::assets

namespace detip::native::app {

struct appScene_s;  // a scene of the scene stack (stage 1 game/app)

// appSceneGetActiveScene() (sub_821C9F78): the active unit's scene, null without one. The model init reads it inline.
appScene_s* appSceneGetActiveScene();

// appSceneKeepGardenTicking(scene) (sub_821CB680): the garden's loading step run while a long load holds the frame.
void appSceneKeepGardenTicking(appScene_s* scene);

// appErrorReportDirtyDisk(error) (rex_appErrorReportDirtyDisk_821C4C48): the dirty disc error for a failed read.
void appErrorReportDirtyDisk(int32_t error);

}  // namespace detip::native::app

namespace detip::native::video {

// videoMainUpdateUILoadingScreen() (sub_8229B828): the loading screen drawn once more while something waits.
void videoMainUpdateUILoadingScreen();

}  // namespace detip::native::video

namespace detip::native::ui {

// The signed in user of MeUiSystemInst (0x83DBD4C0 +0x2C), the pinata net workspace's user index at the same place.
uint32_t uiSystemInstGetUserIndex();

}  // namespace detip::native::ui

namespace detip::native::model {

struct modelInst_s;  // a drawn model (glModel_s)

}  // namespace detip::native::model

namespace detip::native::gl {

// glStringCompare(a, b) (sub_822276D0): strcmp. (Also in other pending headers.)
int32_t glStringCompare(const char* a, const char* b);

// glStringCompareI(str1, str2) (sub_822271E0): strcmp ignoring case.
int32_t glStringCompareI(const char* str1, const char* str2);

// glStringCompareMaxLengthWildCards(a, b, lengthA, lengthB, wildcard) (sub_822273C0): 0 when a and b match over their
// lengths, case ignored, wildcard in b matching any run.
int32_t glStringCompareMaxLengthWildCards(const char* a, const char* b, uint32_t lengthA, uint32_t lengthB, int32_t wildcard);

// glStringSearchForLastString(text, find) (sub_82227730): the last place find starts in text, null for none.
const char* glStringSearchForLastString(const char* text, const char* find);

// glTickerWorkspace_s.secs (the float at 0x83D30254): the frame's length in seconds. Read inline. (Also in
// avatar_pending.h.)
float glTickerGetSecs();

struct glModel_s;             // a model instance (stage 1 game/gl/gl_model; model::modelInst_s elsewhere)
struct glModelTexOverride_s;  // a texture of a model replaced

// glModelTexOverrideAlloc(model, name) (sub_822241E0): an override of the model's texture called name.
glModelTexOverride_s* glModelTexOverrideAlloc(model::modelInst_s* model, const char* name);

// glModelTexOverrideReplaceTexture(override, texture, frame) (sub_82224328): the override's texture set (null restores
// the model's own).
void glModelTexOverrideReplaceTexture(glModelTexOverride_s* override, void* texture, uint32_t frame);

}  // namespace detip::native::gl

namespace detip::native::game {

// gameAssetRefGetAid(label, aid) (sub_822215D8): the assetId_s label stands for, or a cleared one and false.
int32_t gameAssetRefGetAid(const char* label, uint8_t* aid);

}  // namespace detip::native::game

namespace detip::native::entity {

struct entityAvatarPinataProp_s;  // a garden prop (stage 1 game/entity)

// A prop's fields the lights texture code reads: its pinata tag (+132), its model (+596), its lights texture override
// (+3960) and the texture asset it holds open (+3964).
uint32_t entityAvatarPinataPropGetTag(const entityAvatarPinataProp_s* prop);
gl::glModel_s* entityAvatarPinataPropGetModel(entityAvatarPinataProp_s* prop);
Ptr<gl::glModelTexOverride_s>* entityAvatarPinataPropGetLightsOverride(entityAvatarPinataProp_s* prop);
Ptr<void>* entityAvatarPinataPropGetLightsTexture(entityAvatarPinataProp_s* prop);

}  // namespace detip::native::entity

namespace detip::native::live {

struct liveSessionInst_s;  // a session of the session workspace (stage 1 game/live)
struct liveMsgAddress_s;   // a machine's address
struct liveMsg_s;          // a received live message

// The session instance of a session key (the current one for 101), null for none, as retail inlines it.
liveSessionInst_s* liveSessionsGetInstance(uint32_t key);

// A session's fields: its key (+4), its state (+12), the host's address (+116), its member group (+176), the member
// count (+460) and the members' keys (+468, a byte each), and whether the member with a key is connected (it has a
// player, whose bit 0 at +12 is set).
uint32_t liveSessionInstGetKey(const liveSessionInst_s* session);
int32_t liveSessionInstGetState(const liveSessionInst_s* session);
liveMsgAddress_s* liveSessionInstGetHostAddress(liveSessionInst_s* session);
struct liveSessionGroup_s;     // a session's member group
struct liveNetworkAddress_s;   // a network address
liveSessionGroup_s* liveSessionInstGetMembers(liveSessionInst_s* session);
int32_t liveSessionInstGetMemberCount(const liveSessionInst_s* session);
uint8_t liveSessionInstGetMemberKey(const liveSessionInst_s* session, int32_t index);
int32_t liveSessionInstIsMemberConnected(const liveSessionInst_s* session, uint8_t member);

// Whether the user group's slot of a user holds a user (meLiveUserGroup_s.users[user].set).
int32_t liveUserGroupIsUserSet(uint32_t user);

// liveUserGroupGetSessionKey(user, sessionKey) (sub_8223EA30): the user's key in the session the key picks.
uint32_t liveUserGroupGetSessionKey(uint32_t user, uint32_t sessionKey);

// liveSessionGroupGetAddress(members, member) (sub_82235540): the address of a member, null for none.
liveNetworkAddress_s* liveSessionGroupGetAddress(liveSessionGroup_s* group, uint32_t key);

// meLiveSessionGroupSendToSingleBox(session, a, address, b, msgId, channel, data, c, d, e) (sub_822342A0).
uint32_t meLiveSessionGroupSendToSingleBox(liveSessionInst_s* session, uint32_t a, void* address, uint32_t b, uint32_t msgId, uint32_t channel, const void* data, uint32_t c, uint32_t d, uint32_t e);

// liveMsgsOutboxSendEx(a, sessionKey, b, msgId, channel, header, buffer, bits, address, c, d, e, f) (sub_82230E28).
uint32_t liveMsgsOutboxSendEx(uint32_t a, uint32_t sessionKey, uint32_t b, uint32_t msgId, uint32_t channel, const void* header, const void* buffer, uint32_t bits, void* address, uint32_t c, uint32_t d, uint32_t e, uint32_t f);

// meLiveMsgsInstGetDataBuffer(clear) (sub_8222ED40): a message data buffer, its 1264 bytes zeroed when clear is 1.
void* meLiveMsgsInstGetDataBuffer(uint32_t clear);

// meLiveMsgsInstReleaseDataBuffer(buffer): a data buffer let go; the netsync inlines it, so it has no guest function
// of its own (the outbox buffer's use count at +1264 lowered).
void meLiveMsgsInstReleaseDataBuffer(void* buffer);

// liveMsgsInstUnpackUsingStaticBufferForEx(msg, header, buffer, a, msgOffset) (sub_822308F0): a message unpacked
// into the static data buffer, its two header bytes into header when given.
uint32_t liveMsgsInstUnpackUsingStaticBufferForEx(liveMsg_s* msg, uint8_t* header, void* buffer, uint32_t a, uint32_t msgOffset);

// The inbox runs the white noise handlers (the first word of its state at 0x83D3C938), the only time loads from other
// boxes start.
uint32_t liveMsgsInboxGetHandleWhiteNoise();

// The header pack of a live message (liveMsgsInst, 0x83D3C9B8), whose first field is the message id.
struct netPackInst_s;
netPackInst_s* liveMsgsInstGetHeaderPack();

}  // namespace detip::native::live

namespace detip::native::net {

// netPackInstCompressTo(pack, buffer, data, a, bitOffset) (sub_8224E998) and netPackInstCompressFrom(pack, buffer,
// data, a, bitOffset) (sub_8224EAE0): a value packed into a message buffer at a bit offset, and back.
void netPackInstCompressTo(live::netPackInst_s* pack, void* buffer, const void* data, uint32_t a, uint32_t bitOffset);
void netPackInstCompressFrom(live::netPackInst_s* pack, const void* buffer, void* data, uint32_t a, uint32_t bitOffset);

// A pack's size in bits (its word at +8).
uint32_t netPackInstGetBits(const live::netPackInst_s* pack);

// The pinata net packs (g_netPackPinataWorkspace, 0x83DBE370): the 32 bit value pack (+432) and the package id pack
// (+672).
live::netPackInst_s* netPackPinataGetValuePack();
live::netPackInst_s* netPackPinataGetPackageIdPack();

}  // namespace detip::native::net

namespace detip::native::libcmt {

// strncpy_s(dst, size, src, count) (sub_82ADE340): at most count characters of src into dst of size bytes, terminated;
// an errno.
int32_t strncpy_s(char* dst, uint32_t size, const char* src, uint32_t count);

// strncat_s(dst, size, src, count) (sub_82ADE8C8): at most count characters of src after dst's in size bytes,
// terminated; an errno.
int32_t strncat_s(char* dst, uint32_t size, const char* src, uint32_t count);

// sprintf_s(buffer, size, format, ...) (sub_82ADE598): the guest CRT's printf into size bytes.
int32_t sprintf_s(char* buffer, uint32_t size, const char* format, ...);

// _vsnprintf_s(buffer, size, count, format, arguments) (sub_82ADF0E8): at most count characters of a printf into size
// bytes.
int32_t _vsnprintf_s(char* buffer, uint32_t size, uint32_t count, const char* format, va_list arguments);

}  // namespace detip::native::libcmt
