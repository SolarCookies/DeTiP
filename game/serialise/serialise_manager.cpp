// serialise_manager, native: the save and load manager. It runs a save or a load over several ticks in stages, keeps
// the streams and the tree they work on, and the saved garden kept in memory.
//
// A save or load runs in four stages, one per serialiseManagerTick while meClearObjectList says one is running: begin
// (meSaveBegin, meLoadBegin), the objects (the tick's own loop, meLoadMain), the end (meSaveEnd, meLoadEnd) and done. A
// save writes, per scene on the stack, a serialiseSection followed by the scene, its background, its scene controllers,
// its entities and, for the garden, the traps; a load reads the same sections back in a loop.
//
// The save's bytes are the guest's (serialise_savedata.h): meSaveEnd writes the 48 byte save game header big endian
// and the write tree's save data after it into the save container, which the scene's saving writes out as it is. The
// write tree lives in its own memory natively (the guest builds it in the container's 14 MB), and a load's tree is
// built from the save data instead of relocated in place, so each is freed where the guest let its memory go.

#include <cstring>

#include "game/app/app_access.h"
#include "game/app/app_scene.h"
#include "game/app/app_trap_areas.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar.h"
#include "game/budget/budget.h"
#include "game/audio/audio.h"
#include "game/avatar/avatar_types.h"
#include "game/ds/ds_list2.h"
#include "game/ds/ds_memorycontainer.h"
#include "game/ds/ds_serialise.h"
#include "game/entity/entity_strategy/entity_strategy_decl_eat.h"
#include "game/fs/fs.h"
#include "game/game_event/game_event_send.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/modding/modding_world.h"
#include "game/obj/obj.h"
#include "game/pad/pad.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/player/player.h"
#include "game/scene/scene_control.h"
#include "game/scene/scene_main.h"
#include "game/scene/scene_pinata_astar.h"
#include "game/scene/scene_pinata_saving.h"
#include "game/scene/scene_types.h"
#include "game/serialise/serialise.h"
#include "game/serialise/serialise_pending.h"
#include "game/serialise/serialise_savedata.h"
#include "game/support/support_core_types.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_msg.h"
#include "game/tags/tags_dormant.h"
#include "game/tags/tags_save.h"
#include "game/traps_manager/traps_manager.h"
#include "game/ui/ui_game.h"
#include "game/ui/ui_system.h"
#include "game/video/video_main_ida.h"
#include "core/native.h"
#include "core/native_alloc.h"
#include "platform/platform_input.h"
#include "platform/platform_log.h"

namespace detip::native::serialise {

namespace {

constexpr uint32_t kAssetIdTextStructure = 1001;  // an asset id kept as its text
constexpr uint32_t kAidBytes = 128;

// Names and types of the structures the manager serialises itself.
constexpr const char* kSectionName = "serialiseSection";
constexpr uint32_t kSectionStructure = 6007;
constexpr const char* kAppSceneSectionName = "appSceneSection";
constexpr uint32_t kAppSceneSectionStructure = 6008;
constexpr const char* kAppSceneWorkspaceName = "appSceneWorkspace";
constexpr uint32_t kAppSceneWorkspaceStructure = 6010;
constexpr const char* kTrapsManagerName = "TrapsManager";
constexpr uint32_t kTrapsManagerStructure = 0xFFFFB410;  // -19440 as the original passes it; the node type is 0xB410
constexpr const char* kSceneName = "scene";
constexpr uint32_t kSceneStructure = 11002;              // sceneMainWorkspace_s
constexpr const char* kBackgroundName = "background";
constexpr const char* kSceneControlName = "sceneControl";
constexpr const char* kEntityName = "avatar";
constexpr const char* kSaveObjectName = "meSaveObject";

// The section types of a save (serialiseSectionType_e).
constexpr int32_t kSectionAppScene = 3;
constexpr int32_t kSectionObjects = 4;
constexpr int32_t kSectionEntities = 5;
constexpr int32_t kSectionSceneControls = 6;
constexpr int32_t kSectionTraps = 8;

// The scene ids the manager tests: the one a game load keeps (it becomes the ui system's scene; every other scene is
// popped), the two a save leaves out besides it, and the garden.
constexpr int32_t kSceneIdKeptOnLoad = 20;
constexpr int32_t kSceneIdGarden = 1;

// What a save takes of a scene: controllers and entities whose class comes before this one (entities up to it).
constexpr uint32_t kLastSavedClass = 183;
constexpr uint32_t kTagDying = 9;  // an entity of this tag is not saved

// A save gives up when the write tree's node or data memory (as a save counts them) reaches these sizes. Natively they
// are the limits of a tree at room scale 1: a save past them is written again with twice the room, up to
// kMostRoomScale (docs/native_budget.md 4.1), so a big garden saves.
constexpr uint32_t kMaxNodeBytes = 0x88CCCC;
constexpr uint32_t kMaxDataBytes = 0x4BFFFF;
constexpr uint32_t kMostRoomScale = 16;

// The save container's two blocks: the headers and the 14 MB the guest's write tree is built in.
constexpr uint32_t kSaveHeaderSize = savedata::kSaveHeaderBlockBytes;
constexpr uint32_t kSaveBufferSize = 0xE00000;
static_assert(kSaveHeaderSize + kSaveBufferSize == kSerialiseSaveContainerBytes);

// A scene's timer scale, which a save raises from 0 to 1 while it writes the scene.
constexpr float kSaveHoldOff = 0.0f;  // 0x8215C724
constexpr float kSaveHoldOn = 1.0f;   // 0x8215C734

// A new garden: the garden script pushed, the tutorial's when the tutorial is on, whose player is then told.
constexpr char kTutorialGardenScript[] = "aid_script_pinata_game_garden_tutorial";
constexpr char kBlankGardenScript[] = "aid_script_pinata_game_garden_blank";
constexpr uint32_t kMsgSetClearPlayerStat = 647;
constexpr uint32_t kTutorialStartStat = 9172;

// The messages every loaded object is sent at the end of a load.
constexpr uint32_t kMsgSceneLoaded = 173;
constexpr uint32_t kMsgScenePostLoaded = 174;

// The ui game's tag a finished save start tests before it opens the loading border.
constexpr int32_t kBorderTag = 29;

// The character line a failed save start plays (gameEventSendCharacterFromTable).
constexpr uint32_t kSaveFailedCharacter = 383;
constexpr uint32_t kSaveFailedLine = 256;

// The message a new tutorial garden sends its player (objMsgId_PinataScript_SetClearPlayerStat, 12 bytes).
struct serialiseMsgSetClearPlayerStat_s {
  obj::objMsg_s header;
  uint32_t stat;
  uint32_t set;
};

serialiseManagerWorkspace_s* Workspace() {
  return serialiseManagerGetWorkspace();
}

// The garden save's and load's tag dictionaries (docs/native_tags.md 3.5), native only: a save notes the tags it
// writes from meSaveBegin to meSaveEnd and names them by key at its root; a load reads them at meLoadBegin and maps the
// tags it reads through them until meLoadMain is done.
struct GardenTags {
  tags::SaveDictionary save;
  tags::LoadDictionary load;
};

GardenTags& Tags() {
  static GardenTags gardenTags;
  return gardenTags;
}

// An int read into, or written from, value. The stream's success is left as it was.
void RWIntKeepSuccess(serialiseStream_s* stream, int32_t* value, const char* name) {
  const uint32_t type = stream->streamType;
  if (type == kStreamRead) {
    serialiseStreamReadIntX(stream, reinterpret_cast<uint32_t*>(value), name);
  } else if (type == kStreamWrite) {
    serialiseStreamWriteIntX(stream, static_cast<uint32_t>(*value), name);
  }
}

// The inlined serialiseStreamSetStubMode: a read or write stream into its stub mode, and back.
void EnterStubMode(serialiseStream_s* stream) {
  serialiseStreamSetStubMode(stream, 1);
}

void LeaveStubMode(serialiseStream_s* stream) {
  serialiseStreamSetStubMode(stream, 0);
}

// A section header read into, or written from, section. On failure a read clears it and the stream fails.
void SerialiseSection(serialiseStream_s* stream, int32_t* section) {
  RWStructure(stream, section, kSectionName, kSectionStructure, 0, serialiseSection_Serialise);
}

// An app scene section, as SerialiseSection.
void SerialiseAppSceneSection(serialiseStream_s* stream, appSceneSerialiseSection_s* section) {
  RWStructure(stream, section, kAppSceneSectionName, kAppSceneSectionStructure, 0, appSceneSerialiseSection_Serialise);
}

// A scene's own structure, registered. On failure a read clears the scene (when there is one) and the stream fails.
void SerialiseScene(serialiseStream_s* stream, app::appScene_s* scene) {
  if (serialiseStreamRW_BeginStructureX(stream, scene, kSceneName, kSceneStructure, 1) != 0) {
    scene::sceneMainWorkspace_Serialise(stream, scene);
    if (serialiseStreamRW_EndStructureX2(stream) != 0) {
      return;
    }
  }
  serialiseStreamRW_Failed(stream, scene, static_cast<uint32_t>(sizeof(app::appScene_s)));
}

// The traps manager's structure, registered.
void SerialiseTrapsManager(serialiseStream_s* stream) {
  RWStructure(stream, traps::trapsManagerGetWorkspace(), kTrapsManagerName, kTrapsManagerStructure, 1, traps::trapsManager_Serialise);
}

// The five object lists emptied: each one's size cleared and its top put back at its base.
void ClearObjectLists(serialiseManagerWorkspace_s* workspace) {
  for (ds::dsList2_s& list : workspace->objectList) {
    list.listSize = 0;
    list.top = list.base;
  }
}

// The serialise type dropped, and the pads' rumble unpaused, when a save or load had one.
void EndSerialiseType(serialiseManagerWorkspace_s* workspace) {
  if (workspace->serialiseType != 0) {
    workspace->serialiseType = 0;
    pad::padHardwareRumblePause() = 0;
  }
}

// The garden kept in memory let go (its container freed, the load data forgotten).
void DropSavedGarden(serialiseManagerWorkspace_s* workspace) {
  meFreeSaveMemory(&workspace->saveGame);
  workspace->loadData = nullptr;
  workspace->savedGardenInMemory = 0;
  workspace->savedGardenContainer = nullptr;
}

// A save bigger than the guest's 14 MB container (native only, docs/native_budget.md 4.1): the container in the saved
// garden block is let go and one of the save's own size made on the heap, its header block and buffer where the save
// data is written.
void GrowSaveContainer(serialiseManagerWorkspace_s* workspace, uint32_t bytes) {
  meFreeSaveMemory(&workspace->saveGame);
  auto* const container = static_cast<ds::dsMemoryContainer_s*>(gl::glMemAllocCleared(sizeof(ds::dsMemoryContainer_s)));
  ds::dsMemoryContainerConstruct(container, bytes);
  auto* const header = static_cast<uint8_t*>(ds::dsMemoryContainerAlloc(container, bytes, 1, 1));
  workspace->saveGame = container;
  workspace->saveHeader = header;
  workspace->saveBuffer = header + kSaveHeaderSize;
}

// The read tree, which is a native allocation (the guest's lies in the load data).
serialiseTree_s* ReadTree(serialiseManagerWorkspace_s* workspace) {
  return static_cast<serialiseTree_s*>(workspace->readTree.get());
}

// The save game header (48 bytes) stored big endian at `at`, as a save file holds it.
void StoreSaveGameHeader(uint8_t* at, const support::supportPinataSaveGameHeader_s& header) {
  const platform::SystemTime_s& time = header.time;
  const uint16_t timeWords[] = {time.year, time.month, time.dayOfWeek, time.day, time.hour, time.minute, time.second, time.milliseconds};
  for (uint16_t word : timeWords) {
    savedata::Store16(at, word);
    at += 2;
  }
  const uint32_t words[] = {header.version, header.gardenId, header.toolUseable, header.playerId[0], header.playerId[1], header.empty, header.gardenCount, header.unknown_2C};
  for (uint32_t word : words) {
    StoreBig32(at, word);
    at += 4;
  }
}

scene::sceneControlObjInst_s* ControllerOfListNode(ds::dsLinkedListNode_s* node) {
  return reinterpret_cast<scene::sceneControlObjInst_s*>(reinterpret_cast<uint8_t*>(node) - offsetof(scene::sceneControlObjInst_s, listNode));
}

// The first avatar list node from `node` on whose avatar is not waiting to be deleted (its delete list node's prevPtr,
// the node's +0x10 on the guest, is set).
ds::dsLinkedListNode_s* FirstUnskipped(ds::dsLinkedListNode_s* node) {
  while (node != nullptr && avatar::avatarInstFromListNode(node)->deleteListNode.prevPtr != nullptr) {
    node = node->nextPtr;
  }
  return node;
}

// Whether an entity's juice (its team data, +0x78) is owned as a save takes it: owners 0, 2, 5, 6 and 9 (the original's
// jump table on the juice's +0x1C).
bool JuiceOwnerSaved(const pinatajuice::pinatajuiceInst_s* juice) {
  const uint32_t owner = static_cast<uint32_t>(juice->owner);
  return !(owner > 9) && ((1u << owner) & 0x265u) != 0;
}

}  // namespace

// The manager's workspace, made cleared on first use (native only: the guest's file static at 0x82C54BF8).
serialiseManagerWorkspace_s* serialiseManagerGetWorkspace() {
  static serialiseManagerWorkspace_s* const workspace = static_cast<serialiseManagerWorkspace_s*>(AllocateCleared(sizeof(serialiseManagerWorkspace_s)));
  return workspace;
}

// meLoadTree(fileData, fileSize, file): a reader over a save's data, positioned after its header; 0 when it is not a
// BIN save. The guest allocates the reader (serialiseFileBIN_s); natively the caller gives it.
int32_t meLoadTree(const uint8_t* fileData, uint64_t fileSize, serialiseFileBIN_s* file) {
  if (fileData == nullptr || fileSize < savedata::kFileHeaderBytes) {
    return 0;
  }
  if (LoadBig32(fileData + savedata::kHeaderIdTag) != savedata::kIdTag || LoadBig32(fileData + savedata::kHeaderFileType) != savedata::kFileTypeBIN) {
    return 0;
  }
  file->header = fileData;
  file->fileData = fileData;
  file->fileSize = fileSize;
  file->currentChar = fileData + LoadBig32(fileData + savedata::kHeaderSizeOf);
  return 1;
}
DETIP_NATIVE(sub_8227E1B8, meLoadTree);

// The tree of a save's data (meLoadBegin's load, inlined there): the reader, the header's strings skipped, the tree
// restored from the memory description that follows. Null when the data is not a save.
serialiseTree_s* meLoadSaveData(const uint8_t* fileData, uint64_t fileSize) {
  serialiseFileBIN_s file{};
  if (meLoadTree(fileData, fileSize, &file) == 0) {
    return nullptr;
  }
  file.currentChar = serialiseFileHeaderProcess(file.header, file.currentChar);
  const uint64_t offset = static_cast<uint64_t>(file.currentChar - fileData);
  if (offset > fileSize) {
    return nullptr;
  }
  return serialiseStreamWriteRestoreSaveData(file.currentChar, fileSize - offset);
}

// serialiseManagerConstruct(): clears the manager, sets up its object lists and registers the XML and BIN formats.
void serialiseManagerConstruct() {
  serialiseManagerWorkspace_s* workspace = Workspace();
  std::memset(static_cast<void*>(workspace), 0, sizeof(serialiseManagerWorkspace_s));
  workspace->saveEnumsAsStrings = 0;
  workspace->savedGardenInMemory = 0;
  workspace->saveToMemoryOnly = 0;
  workspace->savedGardenMemoryInUse = 0;
  for (ds::dsList2_s& list : workspace->objectList) {
    ds::dsList2ConstructX(&list, static_cast<int32_t>(sizeof(Ptr<obj::objInst_s>)), 0, 0);
    list.allocSize = 128;
  }

  serialiseFileVirtualFuncs_s xml{};
  xml.prepareReadFn = &serialiseFileXMLPrepareRead;
  xml.readFn = &_serialiseFileXMLRead;
  xml.writeFn = &serialiseFileXMLWrite;
  xml.closeFn = &serialiseFileNoClose;
  xml.fileType = savedata::kFileTypeXML;
  serialiseFileVirtualFuncs_s bin{};
  bin.prepareReadFn = &serialiseFileBINPrepareRead;
  bin.readFn = &serialiseFileBINRead;
  bin.writeFn = &serialiseFileBINWrite;
  bin.closeFn = &serialiseFileNoClose;
  bin.fileType = savedata::kFileTypeBIN;
  serialiseFileRegisterFormat(&xml);
  serialiseFileRegisterFormat(&bin);
  workspace->loadedObject = nullptr;
}
DETIP_NATIVE(sub_8227E360, serialiseManagerConstruct);

// serialiseManagerReset(): drops whatever save or load was running: the load data, the read tree and stream, and the
// saved garden in memory. Unpauses the pads' rumble if a load paused it.
void serialiseManagerReset() {
  serialiseManagerWorkspace_s* workspace = Workspace();
  EndSerialiseType(workspace);
  workspace->stage = kSerialiseStageNone;
  workspace->save = 0;
  workspace->newGarden = 0;
  workspace->saveDataSize = 0;
  workspace->saveToMemoryOnly = 0;
  if (workspace->saveData != nullptr) {
    gl::glMemFree(workspace->saveData.get());
    workspace->saveData = nullptr;
  }
  if (workspace->readTree != nullptr) {
    serialiseTreeDestroy(ReadTree(workspace));
    workspace->readTree = nullptr;
  }
  if (workspace->readStream != nullptr) {
    serialiseStreamReadDestroy(workspace->readStream);
    workspace->readStream = nullptr;
  }
  if (workspace->savedGardenInMemory != 0) {
    DropSavedGarden(workspace);
  }
}
DETIP_NATIVE(sub_8227E468, serialiseManagerReset);

// serialiseManagerLoadFromData(data, dataSize, newGarden, loadType): starts a game load of data (copied) or, for a new
// garden, of nothing. 0 while a save or load is running. The first load pauses the pads' rumble. loadType is not read.
int32_t serialiseManagerLoadFromData(const void* data, uint32_t dataSize, uint32_t newGarden, [[maybe_unused]] uint32_t loadType) {
  serialiseManagerWorkspace_s* workspace = Workspace();
  if (workspace->stage != kSerialiseStageNone) {
    return 0;
  }
  if (newGarden != 0) {
    workspace->readTree = nullptr;
  } else {
    void* const copy = gl::glMemAlloc(dataSize);
    workspace->saveData = copy;
    if (dataSize != 0 && copy != data) {
      std::memcpy(copy, data, dataSize);
    }
    workspace->saveDataSize = dataSize;
  }
  const uint32_t type = workspace->serialiseType;
  if (type != kSerialiseTypeGame) {
    if (type == 0) {
      pad::padHardwareRumblePause() = 1;
    }
    workspace->serialiseType = kSerialiseTypeGame;
  }
  workspace->newGarden = newGarden;
  workspace->save = 0;
  return 1;
}
DETIP_NATIVE(sub_8227E588, serialiseManagerLoadFromData);

// serialiseManagerClearSavedGardenInMemory(): frees the saved garden kept in memory, if there is one.
void serialiseManagerClearSavedGardenInMemory() {
  serialiseManagerWorkspace_s* workspace = Workspace();
  if (workspace->savedGardenInMemory != 0) {
    DropSavedGarden(workspace);
  }
}
DETIP_NATIVE(sub_8227E660, serialiseManagerClearSavedGardenInMemory);

// meSaveTraps(stream): the traps section of a save: a serialiseSection of type traps, then, in a push, the traps
// manager.
void meSaveTraps(serialiseStream_s* stream) {
  int32_t section = kSectionTraps;
  SerialiseSection(stream, &section);
  if (serialiseStreamRW_Push(stream) == 0) {
    return;
  }
  SerialiseTrapsManager(stream);
  serialiseStreamRW_EndStructureX2(stream);
}
DETIP_NATIVE(sub_8227EFC0, meSaveTraps);

// meSaveEnd(): finishes a save: closes the root push, serialises the modules' post data, writes the save game header
// and the save data after it into the save container and frees the write stream and its tree. The save then goes to
// memory, to the garden save unit's next slot, or is dropped.
void meSaveEnd() {
  serialiseManagerWorkspace_s* workspace = Workspace();
  serialiseStreamWrite_s* writeStream = workspace->writeStream;
  const tags::ScopedSave tagScope(&Tags().save);
  serialiseStreamRW_EndStructureX2(&writeStream->stream);
  mePostSerialiseModules(&writeStream->stream);
  tags::WriteDictionary(&writeStream->stream, Tags().save);  // native only: the save's tags by key (docs/native_tags.md 3.5)
  if (workspace->serialiseType == kSerialiseTypeGame) {
    modding::WorldSaveWrite(&writeStream->stream);  // native only: what the mods keep in the garden (docs/native_fabric.md)
  }
  const uint32_t saveBytes = serialiseStreamWriteGetSaveDataBytes(&writeStream->stream);
  if (savedata::kSaveGameHeaderBytes + saveBytes > kSerialiseSaveContainerBytes) {
    GrowSaveContainer(workspace, savedata::kSaveGameHeaderBytes + saveBytes);
  }
  uint8_t* const header = workspace->saveHeader;
  support::supportPinataSaveGameHeader_s gameHeader{};
  support::supportPinataSaveGameSetupHeader(&gameHeader, 0);
  StoreSaveGameHeader(header, gameHeader);
  serialiseStreamWriteRetrieveSaveData(&writeStream->stream, header + savedata::kSaveGameHeaderBytes);

  Ptr<ds::dsMemoryContainer_s> saveGame = workspace->saveGame;
  serialiseStreamWriteDestroy(writeStream);
  workspace->writeStream = nullptr;

  if (workspace->saveToMemoryOnly != 0) {
    workspace->savedGardenInMemory = 1;
    workspace->savedGardenContainer = saveGame;
    workspace->saveToMemoryOnly = 0;
    return;
  }
  scene::scenePinataSavingUnit_s& unit = scene::scenePinataSavingGetWorkspace()->units[scene::kSavingUnitGarden];
  if (unit.saveBlocked != 0 || unit.hasContent == 0) {
    meFreeSaveMemory(&saveGame);
    workspace->saveGame = nullptr;
    workspace->saveHeader = nullptr;
    workspace->saveBuffer = nullptr;
    return;
  }
  if (unit.nextSlot->mode != scene::kSavingSlotIdle) {
    int32_t index = unit.nextSlotIndex + 1;
    unit.nextSlotIndex = index;
    if (index >= scene::kSavingSlots) {
      index = 0;
      unit.nextSlotIndex = 0;
    }
    unit.nextSlot = &unit.slots[index];
  }
  scene::meScenePinataSavingClearData(unit.nextSlot);
  unit.nextSlot->saveMemory = saveGame;
}
DETIP_NATIVE(sub_8227F948, meSaveEnd);

// mePostSerialiseModules(stream): the app scene workspace, serialised last. Outside a game save or load the stream is
// put in stub mode for it (and left in normal mode after).
void mePostSerialiseModules(serialiseStream_s* stream) {
  serialiseStreamSetStubMode(stream, Workspace()->serialiseType != kSerialiseTypeGame ? 1 : 0);
  RWStructure(stream, app::appSceneGetWorkspace(), kAppSceneWorkspaceName, kAppSceneWorkspaceStructure, 1, app::appSceneWorkspace_Serialise);
  LeaveStubMode(stream);
}
DETIP_NATIVE(sub_8227FAB0, mePostSerialiseModules);

// serialiseSection_Serialise(stream, section): a section's type. Returns 1.
int32_t serialiseSection_Serialise(serialiseStream_s* stream, int32_t* section) {
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(int32_t));
  RWIntKeepSuccess(stream, section, "type");
  return 1;
}
DETIP_NATIVE(sub_8227FB90, serialiseSection_Serialise);

// appSceneSerialiseSection_Serialise(stream, section): an app scene's section: the scene pointer, its aid, start mode,
// scene id and two flags. Returns 1.
int32_t appSceneSerialiseSection_Serialise(serialiseStream_s* stream, appSceneSerialiseSection_s* section) {
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(appSceneSerialiseSection_s));
  RWPointer(stream, &section->scene, "parent");
  bool aidDone = false;
  if (serialiseStreamRW_BeginStructureX(stream, section->aid, "aid", kAssetIdTextStructure, 1) != 0) {
    audio::assetIdText_Serialise(stream, section->aid);
    aidDone = serialiseStreamRW_EndStructureX2(stream) != 0;
  }
  if (!aidDone) {
    serialiseStreamRW_Failed(stream, section->aid, kAidBytes);
  }
  RWIntKeepSuccess(stream, &section->startMode, "startMode");
  RWIntKeepSuccess(stream, &section->sceneId, "sceneId");
  RWBool(stream, &section->tickIfNotActive, "tickIfNotActive");
  RWBool(stream, &section->onInitMakeActive, "onInitMakeActive");
  return 1;
}
DETIP_NATIVE(sub_8227FC18, appSceneSerialiseSection_Serialise);

// meClearObjectList() (IDA's name; the body only reports): 1 while a save or load is running, that is with a serialise
// type and past stage 0.
int32_t meClearObjectList() {
  const serialiseManagerWorkspace_s* workspace = Workspace();
  return (workspace->serialiseType != 0 && workspace->stage != kSerialiseStageNone) ? 1 : 0;
}
DETIP_NATIVE(sub_822801F0, meClearObjectList);

// meFreeSaveMemory(container): frees the save memory container *container and clears the pointer. Memory inside the
// manager's own saved garden block is not freed. The guest reads through a null container; natively there is nothing
// to free then.
void meFreeSaveMemory(Ptr<ds::dsMemoryContainer_s>* container) {
  serialiseManagerWorkspace_s* workspace = Workspace();
  workspace->savedGardenMemoryInUse = 0;
  ds::dsMemoryContainer_s* const memory = *container;
  if (memory == nullptr) {
    return;
  }
  const uint8_t* const base = memory->firstUnit.base;
  const uint8_t* const blockStart = workspace->savedGardenMemory;
  const uint8_t* const workspaceEnd = reinterpret_cast<const uint8_t*>(workspace + 1);
  if (base >= blockStart && base <= workspaceEnd) {
    memory->firstUnit.base = nullptr;
  }
  ds::dsMemoryContainerDestruct(memory);
  gl::glMemFree(memory);
  *container = nullptr;
}
DETIP_NATIVE(sub_82280220, meFreeSaveMemory);

namespace {

// A new garden instead of a load: the garden script pushed as the first scene (the tutorial's when the tutorial is
// on, and its player told to start it).
void StartNewGarden() {
  budget::NewGardenStarted();  // native only: a new garden takes its budget type (docs/native_budget.md 4.5.1)
  tags::GardenDormant().Clear();  // native only: a new garden has no dormant objects (docs/native_tags.md 3.6)
  char label[kAidBytes] = {};
  if (player::playerInstGetTutorialFlag() != 0) {
    std::memcpy(label, kTutorialGardenScript, sizeof(kTutorialGardenScript));
    app::appScenePush(nullptr, label, kSceneIdGarden, app::kSceneModePlay, 1, 1, 0);
    player::playerInst_s* const player = player::playerInstGetLocalPlayer();
    if (player == nullptr) {
      return;
    }
    serialiseMsgSetClearPlayerStat_s msg;
    obj::objMsgInit(&msg.header, kMsgSetClearPlayerStat);
    msg.stat = kTutorialStartStat;
    msg.set = 1;
    player::playerInstSendMessage(player, &msg);
    return;
  }
  std::memcpy(label, kBlankGardenScript, sizeof(kBlankGardenScript));
  app::appScenePush(nullptr, label, kSceneIdGarden, app::kSceneModePlay, 1, 1, 0);
}

// The scene the ui belongs to, which the xui system keeps too, set to scene.
void SetUiScene(app::appScene_s* scene) {
  ui::uiSystemInst_s* const system = ui::uiSystemGetInst();
  system->scene = scene;
  ui::uiXuiSystem_s* const xui = system->xuiSystem;
  if (xui != nullptr) {
    xui->scene = scene;
  }
}

// Before a game load: every scene on the stack is popped but the one a load keeps, which becomes the ui system's scene
// (the ui system loses its scene when there is none). Then the stack's changes are made.
void PopScenesForLoad() {
  app::appSceneUnit_s* units = app::appSceneGetWorkspace()->scenes;
  bool kept = false;
  for (int i = app::kAppSceneUnitCount - 1; i >= 0; --i) {
    const app::appSceneUnit_s& unit = units[i];
    app::appScene_s* const scene = unit.scene;
    if (scene == nullptr || unit.unload != 0) {
      continue;
    }
    if (unit.id != kSceneIdKeptOnLoad) {
      app::appScenePop(scene, 0);
      continue;
    }
    if (ui::uiSystemGetInst()->scene.get() != scene) {
      SetUiScene(scene);
    }
    kept = true;
  }
  if (!kept && ui::uiSystemGetInst()->scene != nullptr) {
    SetUiScene(nullptr);
  }
  app::appSceneTickSceneChanges();
}

// The load's tag dictionary read from its tree before any object is (native only, docs/native_tags.md 3.5); a save
// without one is a legacy save, whose ids are the base game's as they were. A game load starts the garden's dormant
// list afresh: what is dormant is in the save.
void ReadTagDictionary(serialiseTree_s* tree, uint32_t serialiseType) {
  std::vector<tags::DictionaryEntry> entries;
  if (tags::ReadDictionary(tree->rootNode, &entries)) {
    Tags().load = tags::LoadDictionary(entries);
    for (const std::string& key : Tags().load.MissingKeys()) {
      platform::LogInfo("serialise: the save names {}, which is no tag now", key);
    }
  } else {
    Tags().load = tags::LoadDictionary();
  }
  if (static_cast<int32_t>(serialiseType) == static_cast<int32_t>(kSerialiseTypeGame)) {
    tags::GardenDormant().Clear();
  }
}

}  // namespace

// meLoadBegin(serialiseType): the start of a load. A new garden only pushes the garden script and returns null.
// Otherwise the save data becomes the read tree (unless it is one already), a read stream over it is set up with a
// fresh pointer table, a game load pops the scenes, and the function addresses are read. Returns the read stream.
// With neither a tree nor save data the guest reads a tree at address 0 (zeros: nothing to read); natively the stream
// reads an empty tree.
serialiseStream_s* meLoadBegin(uint32_t serialiseType) {
  serialiseManagerWorkspace_s* workspace = Workspace();
  serialiseTree_s* tree = ReadTree(workspace);
  if (tree == nullptr) {
    if (workspace->newGarden != 0) {
      modding::WorldSaveRead(nullptr);
      StartNewGarden();
      return nullptr;
    }
    void* const saveData = workspace->saveData;
    if (saveData != nullptr) {
      const uint32_t saveDataSize = workspace->saveDataSize;
      video::videoMainUpdateUILoadingScreen();
      workspace->loadData = saveData;
      serialiseFileBIN_s file{};
      const int32_t isSave = meLoadTree(static_cast<const uint8_t*>(saveData), saveDataSize, &file);
      video::videoMainUpdateUILoadingScreen();
      if (isSave != 0) {
        file.currentChar = serialiseFileHeaderProcess(file.header, file.currentChar);
        const uint64_t offset = static_cast<uint64_t>(file.currentChar - file.fileData);
        tree = offset <= saveDataSize ? serialiseStreamWriteRestoreSaveData(file.currentChar, saveDataSize - offset) : nullptr;
      }
      workspace->readTree = tree;
      workspace->saveData = nullptr;
      workspace->saveDataSize = 0;
    }
  }
  if (tree == nullptr) {
    tree = serialiseTreeCreate(0, 1, 1);
    tree->rootNode = serialiseTreeCreateNode(tree, nullptr, nullptr, "GhouliesXML", kNodeRoot);
    workspace->readTree = tree;
  }
  ReadTagDictionary(tree, serialiseType);
  if (serialiseType == kSerialiseTypeGame) {
    modding::WorldSaveRead(tree->rootNode);
    if (const uint32_t leftOut = serialiseTreeLeaveOutEmptyAvatars(tree); leftOut != 0) {  // native only
      platform::LogWarn("serialise: {} avatars of the garden were saved without their part and are left out", leftOut);
    }
  }

  serialiseStreamRead_s* const readStream = serialiseStreamReadCreate(tree);
  workspace->readStream = readStream;
  serialiseStream_s* const stream = &readStream->stream;
  if (static_cast<int32_t>(serialiseType) == static_cast<int32_t>(kSerialiseTypeGame)) {
    PopScenesForLoad();
  }
  serialiseFunctionAddress_Serialise(stream);
  ds::dsHandleReadHandles_s& readHandles = ds::dsHandleReadHandles();
  if (readHandles.initialised != 0) {
    ds::dsList2Destruct(&readHandles.handles);
    readHandles.initialised = 0;
  }
  return stream;
}
DETIP_NATIVE(sub_8227E6B0, meLoadBegin);

namespace {

// One section of a load, after its header: an app scene section pushes the scene (a game load, which then loads it to
// the end) or finds it on the stack, and reads its structure; the object sections read an object into the scene's
// object list; the traps section reads the traps manager. `scene` and `unit` carry over to the sections that follow.
void LoadSection(serialiseManagerWorkspace_s* workspace, serialiseStream_s* stream, int32_t sectionType, app::appScene_s*& scene, uint32_t& unit) {
  switch (sectionType) {
    case kSectionAppScene: {
      appSceneSerialiseSection_s section{};
      SerialiseAppSceneSection(stream, &section);
      const app::appSceneUnit_s* units = app::appSceneGetWorkspace()->scenes;
      const int32_t serialiseType = static_cast<int32_t>(workspace->serialiseType);
      if (serialiseType == static_cast<int32_t>(kSerialiseTypeGame)) {
        scene = app::appScenePush(static_cast<app::appScene_s*>(section.scene.get()), section.aid, section.sceneId, section.startMode, 1, section.onInitMakeActive, section.tickIfNotActive);
        unit = 0;
        for (uint32_t i = 0; i < app::kAppSceneUnitCount; ++i) {
          if (units[i].id == section.sceneId) {
            unit = i;
            break;
          }
        }
        scene::sceneMainTickSceneChanges(scene);
        while (scene::sceneMainIsLoading(scene) != 0) {
          scene::sceneMainTickScene(scene);
          scene::sceneMainPostTickScene(scene);
          asset::assetDbPackageManagerTick();
          fs::fsTick();
          video::videoMainUpdateUILoadingScreen();
        }
      } else if (serialiseType == static_cast<int32_t>(kSerialiseTypeObjects) || serialiseType == static_cast<int32_t>(kSerialiseTypeObjectsAsStubs)) {
        scene = nullptr;
        for (uint32_t i = 0; i < app::kAppSceneUnitCount; ++i) {
          if (units[i].id == section.sceneId) {
            scene = units[i].scene;
            break;
          }
        }
        EnterStubMode(stream);
      }
      SerialiseScene(stream, scene);
      return;
    }
    case kSectionObjects:
    case kSectionEntities:
    case kSectionSceneControls: {
      if (workspace->serialiseType == kSerialiseTypeObjectsAsStubs) {
        EnterStubMode(stream);
      }
      // Native only: an entity whose own tag names a missing mod is kept dormant instead of made (docs/native_tags.md
      // 3.6), and a dormant one whose mod is back is restored when it fits the budget.
      if (sectionType == kSectionEntities && workspace->serialiseType == kSerialiseTypeGame) {
        const int32_t sceneId = app::appSceneGetWorkspace()->scenes[unit].id;
        if (tags::GardenDormant().KeepIfDormant(stream->parent, sceneId, Tags().load)) {
          return;
        }
      }
      obj::objFactoryLoadFromStream(stream, &workspace->loadedObject, scene, nullptr, nullptr);
      video::videoMainUpdateUILoadingScreen();
      if (workspace->loadedObject != nullptr) {
        auto* const entry = static_cast<Ptr<obj::objInst_s>*>(ds::dsList2Insert(&workspace->objectList[unit]));
        *entry = workspace->loadedObject;
      }
      workspace->loadedObject = nullptr;
      return;
    }
    case kSectionTraps:
      SerialiseTrapsManager(stream);
      return;
    default:
      return;
  }
}

}  // namespace

// meLoadMain(): the body of a load. The read stream's sections are read in a loop, each one in a push (LoadSection),
// then the modules' post data. The garden scene is asked to play (sceneMainSetMode, inlined), and the read tree and
// stream are let go.
void meLoadMain() {
  serialiseManagerWorkspace_s* workspace = Workspace();
  const tags::ScopedLoad tagScope(&Tags().load);
  app::appScene_s* scene = nullptr;
  uint32_t unit = 0;
  serialiseStream_s* const stream = &workspace->readStream->stream;
  if (serialiseStreamRW_Push(stream) != 0) {
    if (workspace->serialiseType == kSerialiseTypeGame) {
      tags::GardenDormant().Survey(stream->parent, Tags().load);  // native only: the crates and what is packed in them
      tags::GardenDormant().LeaveLists(stream->parent, Tags().load);
    }
    stream->isSerialisingLoop = 1;
    int32_t section = 0;
    while (serialiseStreamRW_BeginStructureX(stream, &section, nullptr, kSectionStructure, 0) != 0) {
      serialiseSection_Serialise(stream, &section);
      if (serialiseStreamRW_EndStructureX2(stream) == 0) {
        break;
      }
      if (serialiseStreamRW_Push(stream) != 0) {
        video::videoMainUpdateUILoadingScreen();
        LoadSection(workspace, stream, section, scene, unit);
        LeaveStubMode(stream);
        serialiseStreamRW_EndStructureX2(stream);
      }
    }
    serialiseStreamRW_Failed(stream, &section, sizeof(section));
    stream->isSerialisingLoop = 0;
    serialiseStreamRW_EndStructureX2(stream);
  }
  mePostSerialiseModules(stream);
  tags::GardenDormant().ResolveOutside(workspace->readStream);  // native only: the dormant objects' outside pointers

  // The garden scene asked to play, unless it plays or will already.
  app::appSceneUnit_s* units = app::appSceneGetWorkspace()->scenes;
  for (int i = 0; i < app::kAppSceneUnitCount; ++i) {
    if (units[i].id != kSceneIdGarden) {
      continue;
    }
    app::appScene_s* const garden = units[i].scene;
    if (garden != nullptr) {
      const int32_t changes = garden->numModeChanges;
      bool ask = true;
      if (changes == 0 && garden->mode == scene::kSceneModePlay) {
        ask = false;
      } else if (changes > 0) {
        const int32_t last = garden->wantedMode[changes - 1];
        if (last == scene::kSceneModePlay) {
          ask = false;
        } else if (last == scene::kSceneModePause) {
          garden->numModeChanges = changes - 1;
          ask = false;
        }
      }
      if (ask) {
        garden->wantedMode[changes] = scene::kSceneModePlay;
        ++garden->numModeChanges;
      }
    }
    break;
  }

  if (workspace->readTree != nullptr) {
    serialiseTreeDestroy(ReadTree(workspace));
    workspace->readTree = nullptr;
  }
  if (workspace->readStream != nullptr) {
    serialiseStreamReadDestroy(workspace->readStream);
    workspace->readStream = nullptr;
  }
}
DETIP_NATIVE(sub_8227E9A0, meLoadMain);

namespace {

// Every object of every scene on the stack is sent msg through its class's message handler.
void SendToLoadedObjects(serialiseManagerWorkspace_s* workspace, obj::objMsg_s* msg) {
  const app::appSceneUnit_s* units = app::appSceneGetWorkspace()->scenes;
  for (int i = 0; i < kSerialiseObjectLists; ++i) {
    if (units[i].scene == nullptr) {
      continue;
    }
    const ds::dsList2_s& list = workspace->objectList[i];
    for (uint8_t* entry = list.base; entry < list.top.get(); entry += list.blockSize) {
      obj::objInst_s* const object = *reinterpret_cast<Ptr<obj::objInst_s>*>(entry);
      obj::objInstSendMsg(object, msg);
    }
  }
}

}  // namespace

// meLoadEnd(): the end of a load. Every handle the load read gains a reference and the list of them is let go; every
// loaded object is sent message 173 and then 174, and the ui system gets the first. Retail quirk: the second message is
// built 4 bytes into the first, as here; both are one word, so the first keeps its id.
void meLoadEnd() {
  ds::dsHandleReadHandles_s& readHandles = ds::dsHandleReadHandles();
  ds::dsList2_s& handles = readHandles.handles;
  for (uint8_t* entry = handles.base; entry != nullptr && entry < handles.top.get(); entry += handles.blockSize) {
    Ptr<ds::dsHandleUnit_s>* slot = nullptr;
    std::memcpy(&slot, entry, sizeof(slot));
    ds::dsHandleUnit_s* const handle = *slot;
    if (handle != nullptr) {
      ++handle->refCount;
    }
  }
  ds::dsList2Destruct(&handles);

  serialiseManagerWorkspace_s* workspace = Workspace();
  alignas(8) uint8_t messages[16] = {};
  auto* const firstMsg = reinterpret_cast<obj::objMsg_s*>(messages);
  auto* const secondMsg = reinterpret_cast<obj::objMsg_s*>(messages + 4);
  obj::objMsgInit(firstMsg, kMsgSceneLoaded);
  SendToLoadedObjects(workspace, firstMsg);
  video::videoMainUpdateUILoadingScreen();
  obj::objMsgInit(secondMsg, kMsgScenePostLoaded);
  SendToLoadedObjects(workspace, secondMsg);
  entity::entityStrategyPinataAnimalEatLetLostGo();  // native only: the food that animals of a missing mod were after
  ui::uiSystemMessageHandler(firstMsg);
  video::videoMainUpdateUILoadingScreen();
}
DETIP_NATIVE(sub_8227F0C0, meLoadEnd);

namespace {

// One object written in the current push under `name`, then the push closed.
void WriteObject(serialiseStream_s* stream, obj::objInst_s* object, const char* name) {
  serialiseStreamRW_ObjectX(stream, &object, name, nullptr);
  serialiseStreamRW_EndStructureX2(stream);
}

// The save of one scene unit: a section of type app scene with the unit's section and the scene (in stub mode unless
// a game save), its background, a section of scene controls with each controller that is saved, a section of entities
// with each entity that is saved, natively the scene's dormant objects (docs/native_tags.md 3.6), and the traps for the
// garden. False when the write tree grew past the limits of its room (roomScale times the guest's).
bool SaveScene(serialiseStreamWrite_s* writeStream, const app::appSceneUnit_s& unit, uint32_t saveType, uint32_t roomScale) {
  serialiseStream_s* const stream = &writeStream->stream;
  app::appScene_s* const scene = unit.scene;
  video::videoMainUpdateUILoadingScreen();
  int32_t appSceneSection = kSectionAppScene;
  appSceneSerialiseSection_s section{};
  for (uint32_t i = 0; i < kAidBytes - 1 && scene->sceneName[i] != 0; ++i) {  // strncpy_s(aid, 128, scene, 127)
    section.aid[i] = scene->sceneName[i];
  }
  section.scene = unit.parent.get();
  section.sceneId = unit.id;
  section.startMode = unit.startMode;
  section.onInitMakeActive = unit.makeActive;
  section.tickIfNotActive = unit.tickIfNotActive;
  SerialiseSection(stream, &appSceneSection);

  if (serialiseStreamRW_Push(stream) != 0) {
    SerialiseAppSceneSection(stream, &section);
    if (static_cast<int32_t>(saveType) == static_cast<int32_t>(kSerialiseTypeGame)) {
      LeaveStubMode(stream);
    } else {
      EnterStubMode(stream);
    }
    avatar::avatarInst_s* const background = app::appSceneGetFirstBackground(scene);
    if (background != nullptr) {
      obj::objInst_s* object = &background->objectInstance;
      serialiseStreamRW_ObjectX(stream, &object, kBackgroundName, nullptr);
    }
    video::videoMainUpdateUILoadingScreen();
    SerialiseScene(stream, scene);
    serialiseStreamRW_EndStructureX2(stream);
  }

  int32_t sectionType = kSectionSceneControls;
  for (ds::dsLinkedListNode_s* node = scene->control.sentinel.nextPtr; node != nullptr; node = node->nextPtr) {
    scene::sceneControlObjInst_s* const controller = ControllerOfListNode(node);
    if (controller->disableScreenSaver != 0 || !(controller->objInstance.defId < kLastSavedClass) || controller->deleteListNode.prevPtr != nullptr) {
      continue;
    }
    video::videoMainUpdateUILoadingScreen();
    SerialiseSection(stream, &sectionType);
    if (serialiseStreamRW_Push(stream) != 0) {
      WriteObject(stream, &controller->objInstance, kSceneControlName);
    }
  }

  const ds::dsTreeNode_s* const owner = &scene->obj.tickTreeSentinel;
  sectionType = kSectionEntities;
  for (ds::dsLinkedListNode_s* node = FirstUnskipped(scene->obj.avatarListSentinel.nextPtr); node != nullptr; node = FirstUnskipped(node->nextPtr)) {
    avatar::avatarInst_s* const entity = avatar::avatarInstFromListNode(node);
    if (entity->objectInstance.tag == kTagDying || entity->createdFromMarker != 0 || static_cast<int32_t>(entity->objectInstance.defId) > static_cast<int32_t>(kLastSavedClass)) {
      continue;
    }
    const auto* const juice = static_cast<const pinatajuice::pinatajuiceInst_s*>(entity->_teamData.get());
    if (juice != nullptr && !JuiceOwnerSaved(juice)) {
      continue;
    }
    const ds::dsTreeNode_s* const entityOwner = entity->tickTreeNode.parentPtr;
    if (entityOwner != nullptr && entityOwner != owner) {
      continue;
    }
    video::videoMainUpdateUILoadingScreen();
    SerialiseSection(stream, &sectionType);
    if (serialiseStreamRW_Push(stream) != 0) {
      WriteObject(stream, &entity->objectInstance, kEntityName);
    }
    const serialiseTree_s* const tree = writeStream->tree;
    if (!(serialiseTreeGetNodeBytes(tree) < kMaxNodeBytes * roomScale) || !(serialiseTreeGetDataBytes(tree) < kMaxDataBytes * roomScale)) {
      return false;
    }
  }

  // Native only: the scene's dormant objects, as entity sections after its live ones, each with the mark that makes
  // its next load a restore.
  if (static_cast<int32_t>(saveType) == static_cast<int32_t>(kSerialiseTypeGame)) {
    for (const tags::DormantObject* dormant : tags::GardenDormant().ObjectsOfScene(unit.id)) {
      SerialiseSection(stream, &sectionType);
      if (serialiseStreamRW_Push(stream) != 0) {
        tags::GardenDormant().WriteObject(stream, *dormant);
        serialiseStreamRW_EndStructureX2(stream);
      }
    }
  }

  if (unit.id == kSceneIdGarden) {
    meSaveTraps(stream);
  }
  return true;
}

}  // namespace

// meSaveBegin(saveType): the start of a save, which writes the whole save in one go. The save's memory container is
// made in the saved garden block (a header block and a 14 MB buffer), a write stream is created, each scene's pinata
// A* changes are flushed and its save hold raised, then the function addresses and every scene unit are written
// (SaveScene). 0 when the write tree grew too big (the holds stay raised: a retail quirk; the guest leaves its write
// stream, whose tree lies in the container, natively it is freed), else 1 with the holds put back and the stream kept
// for the next stages.
int32_t meSaveBegin(uint32_t saveType) {
  auto* const container = static_cast<ds::dsMemoryContainer_s*>(gl::glMemAllocCleared(sizeof(ds::dsMemoryContainer_s)));
  serialiseManagerWorkspace_s* workspace = Workspace();
  workspace->savedGardenMemoryInUse = 1;
  ds::dsMemoryContainerConstructCustomMemoryX(container, kSerialiseSaveContainerBytes, workspace->savedGardenMemory, static_cast<int32_t>(kSerialiseSaveContainerBytes), 1);
  auto* const header = static_cast<uint8_t*>(ds::dsMemoryContainerAlloc(container, kSaveHeaderSize, 1, 1));
  auto* const buffer = static_cast<uint8_t*>(ds::dsMemoryContainerAlloc(container, kSaveBufferSize, 1, 1));
  serialiseStreamWrite_s* writeStream = serialiseStreamWriteCreate();
  workspace->saveGame = container;
  workspace->saveBuffer = buffer;
  workspace->saveHeader = header;
  serialiseStream_s* stream = &writeStream->stream;

  app::appSceneUnit_s* units = app::appSceneGetWorkspace()->scenes;
  bool holdRaised[app::kAppSceneUnitCount] = {};
  for (int i = 0; i < app::kAppSceneUnitCount; ++i) {
    app::appScene_s* const scene = units[i].scene;
    if (scene == nullptr) {
      continue;
    }
    // The guest flushes the workspace at the game's +0x840 even without a game (reading from address 0x840).
    if (scene->game != nullptr) {
      scene::sceneMainPinataAStarFlushDirtyNodesToAStar(&scene->game->aStar);
    }
    float& hold = scene->timer.scale;
    if (hold == kSaveHoldOff) {
      hold = kSaveHoldOn;
      holdRaised[i] = true;
    }
  }

  // Natively a save that outgrows its room is written again with twice the room (docs/native_budget.md 4.1).
  for (uint32_t roomScale = 1;; roomScale *= 2) {
    Tags().save = tags::SaveDictionary();
    tags::GardenDormant().BeginSave();
    const tags::ScopedSave tagScope(&Tags().save);
    serialiseFunctionAddress_Serialise(stream);
    serialiseStreamRW_Push(stream);
    bool fits = true;
    for (int i = 0; i < app::kAppSceneUnitCount && fits; ++i) {
      const app::appSceneUnit_s& unit = units[i];
      if (unit.scene == nullptr || unit.unload != 0) {
        continue;
      }
      const int32_t id = unit.id;
      if (id == kSceneIdKeptOnLoad || app::IsTrapArea(id)) {
        continue;
      }
      fits = SaveScene(writeStream, unit, saveType, roomScale);
    }
    if (fits) {
      break;
    }
    serialiseStreamWriteDestroy(writeStream);
    if (roomScale * 2 > kMostRoomScale) {
      platform::LogWarn("serialise: the save outgrew {} times the guest's room and is given up", roomScale);
      return 0;
    }
    platform::LogInfo("serialise: the save outgrew {} times the guest's room; written again with {} times", roomScale, roomScale * 2);
    writeStream = serialiseStreamWriteCreate(roomScale * 2);
    stream = &writeStream->stream;
  }

  for (int i = 0; i < app::kAppSceneUnitCount; ++i) {
    if (holdRaised[i]) {
      units[i].scene->timer.scale = kSaveHoldOff;
    }
  }
  workspace->writeStream = writeStream;
  return 1;
}
DETIP_NATIVE(sub_8227F268, meSaveBegin);

namespace {

// The pads polled while a save or load runs, which otherwise go unread: the connected mask rebuilt and each pad's
// rumble ticked.
void PollPads() {
  pad::padHardwareRumbleTickAssets();
  pad::padHardwareXTL_s* const xtl = pad::padHardwareGetWorkspace();
  xtl->status = 0;
  for (uint32_t i = 0; i < pad::kHardwarePads; ++i) {
    const uint32_t port = xtl->pads[i]->handle;
    platform::input::PadState state;
    if (platform::input::GetPadState(port, state)) {  // padHardwareXTLXInputWrapGetState answered success
      xtl->status |= pad::padGetFlag(i);
    }
    pad::padHardwareRumbleTickPad(xtl->pads[i]->handle);
  }
}

}  // namespace

bool serialiseManagerSnapshotGame(std::vector<uint8_t>& out) {
  out.clear();
  serialiseManagerWorkspace_s* workspace = Workspace();
  if (workspace->stage != kSerialiseStageNone || workspace->serialiseType != 0 || workspace->savedGardenInMemory != 0) {
    return false;
  }
  // AskGameSave's request (scene_pinata_saving.cpp), to memory only, then the save stages of serialiseManagerTick run
  // one after another.
  workspace->serialiseType = kSerialiseTypeGame;
  workspace->save = 1;
  workspace->saveToMemoryOnly = 1;
  workspace->stage = kSerialiseStageStart;
  bool saved = meSaveBegin(kSerialiseTypeGame) != 0;
  if (saved) {
    const tags::ScopedSave tagScope(&Tags().save);
    const ds::dsList2_s& list = workspace->objectList[0];
    for (uint8_t* entry = list.base; entry < list.top.get(); entry += list.blockSize) {
      obj::objInst_s* object = *reinterpret_cast<Ptr<obj::objInst_s>*>(entry);
      serialiseStream_s* const stream = &workspace->writeStream->stream;
      LeaveStubMode(stream);
      serialiseStreamRW_ObjectX(stream, &object, kSaveObjectName, nullptr);
    }
    meSaveEnd();
    saved = workspace->savedGardenInMemory != 0;
  }
  if (saved) {
    for (ds::dsMemoryContainerUnit_s* unit = &workspace->savedGardenContainer->firstUnit; unit != nullptr; unit = ds::UnitOfNode(unit->node.nextPtr)) {
      out.insert(out.end(), unit->base.get(), unit->top.get());
    }
  }
  meFreeSaveMemory(&workspace->saveGame);
  workspace->savedGardenInMemory = 0;
  workspace->savedGardenContainer = nullptr;
  workspace->saveToMemoryOnly = 0;
  workspace->saveHeader = nullptr;
  workspace->saveBuffer = nullptr;
  workspace->save = 0;
  EndSerialiseType(workspace);
  ClearObjectLists(workspace);
  workspace->stage = kSerialiseStageNone;
  return saved;
}

// serialiseManagerTick(): the saving scene's post tick, the pads while a save or load runs, then the save or load's
// stages run one after another until it is done (meClearObjectList, the running test, fails).
void serialiseManagerTick() {
  scene::scenePinataSavingPostTick();
  serialiseManagerWorkspace_s* workspace = Workspace();
  if (workspace->serialiseType != 0 && workspace->stage != kSerialiseStageNone) {
    PollPads();
  }
  while (meClearObjectList() != 0) {
    const uint32_t stage = workspace->stage;
    if (workspace->save != 0) {
      switch (stage) {
        case kSerialiseStageStart: {
          ui::uiPauseMenuFlags_s* const flags = ui::uiGameGetPauseMenuFlags();
          if (meSaveBegin(workspace->serialiseType) != 0) {
            const int32_t borderRequested = flags->quitAfterSave;
            workspace->stage = kSerialiseStageSerialise;
            if (borderRequested != 0) {
              flags->openLoadingBorder = 1;
              if (support::supportPinataTagIsUsable(kBorderTag) == 0) {
                *ui::uiGameGetBadProfile() = 0;
              }
              ui::uiGameOpenLoadingBorder();
            }
            flags->quitAfterSave = 0;
          } else {
            meFreeSaveMemory(&workspace->saveGame);
            workspace->savedGardenInMemory = 0;
            workspace->savedGardenContainer = nullptr;
            flags->quitAfterSave = 0;
            game::gameEventSendCharacterFromTable(kSaveFailedCharacter, kSaveFailedLine, nullptr, nullptr, nullptr, 1);
            workspace->stage = kSerialiseStageNone;
            EndSerialiseType(workspace);
          }
          break;
        }
        case kSerialiseStageSerialise: {
          // The objects of the first list, each written in place as a save object; a stub save writes them as stubs.
          const tags::ScopedSave tagScope(&Tags().save);
          const ds::dsList2_s& list = workspace->objectList[0];
          for (uint8_t* entry = list.base; entry < list.top.get(); entry += list.blockSize) {
            obj::objInst_s* object = *reinterpret_cast<Ptr<obj::objInst_s>*>(entry);
            serialiseStream_s* const stream = &workspace->writeStream->stream;
            if (workspace->serialiseType == kSerialiseTypeObjectsAsStubs) {
              EnterStubMode(stream);
            } else {
              LeaveStubMode(stream);
            }
            serialiseStreamRW_ObjectX(stream, &object, kSaveObjectName, nullptr);
          }
          workspace->stage = kSerialiseStagePostSerialise;
          break;
        }
        case kSerialiseStagePostSerialise:
          meSaveEnd();
          workspace->stage = kSerialiseStageDone;
          break;
        case kSerialiseStageDone:
          EndSerialiseType(workspace);
          ClearObjectLists(workspace);
          workspace->stage = kSerialiseStageNone;
          break;
        default:
          break;
      }
      continue;
    }

    switch (stage) {
      case kSerialiseStageStart: {
        serialiseStream_s* const stream = meLoadBegin(workspace->serialiseType);
        workspace->stage = stream == nullptr ? kSerialiseStageDone : kSerialiseStageSerialise;
        break;
      }
      case kSerialiseStageSerialise:
        meLoadMain();
        workspace->stage = kSerialiseStagePostSerialise;
        break;
      case kSerialiseStagePostSerialise:
        meLoadEnd();
        ClearObjectLists(workspace);
        if (workspace->savedGardenInMemory != 0) {
          meFreeSaveMemory(&workspace->saveGame);
          workspace->stage = kSerialiseStageDone;
          workspace->loadData = nullptr;
          workspace->savedGardenInMemory = 0;
          workspace->savedGardenContainer = nullptr;
        } else {
          if (workspace->loadData != nullptr) {
            gl::glMemFree(workspace->loadData.get());
            workspace->loadData = nullptr;
          }
          workspace->stage = kSerialiseStageDone;
        }
        break;
      case kSerialiseStageDone: {
        EndSerialiseType(workspace);
        workspace->stage = kSerialiseStageNone;
        app::appSceneUnit_s* units = app::appSceneGetWorkspace()->scenes;
        for (int i = 0; i < app::kAppSceneUnitCount; ++i) {
          app::appScene_s* const scene = units[i].scene;
          if (scene != nullptr) {
            scene::sceneControlSendBeginMessageToDynamicControllers(&scene->control, scene);
            scene::sceneControlClearDynamicControllers(&scene->control);
          }
        }
        video::videoMainUpdateUILoadingScreen();
        break;
      }
      default:
        break;
    }
  }
}
DETIP_NATIVE(sub_8227FE10, serialiseManagerTick);

// The fields other modules read and write inline on the guest.

int32_t serialiseManagerGetBusy() {
  return static_cast<int32_t>(Workspace()->serialiseType);
}

int32_t serialiseManagerGetStage() {
  return static_cast<int32_t>(Workspace()->stage);
}

uint32_t& serialiseManagerSerialiseType() {
  return Workspace()->serialiseType;
}

uint32_t& serialiseManagerFileType() {
  return Workspace()->fileType;
}

uint32_t& serialiseManagerSave() {
  return Workspace()->save;
}

uint32_t& serialiseManagerStage() {
  return Workspace()->stage;
}

int32_t* serialiseManagerWord(uint32_t offset) {
  serialiseManagerWorkspace_s* workspace = Workspace();
  uint32_t* word = nullptr;
  switch (offset) {
    case 0x00:
      word = &workspace->serialiseType;
      break;
    case 0x04:
      word = &workspace->fileType;
      break;
    case 0x08:
      word = &workspace->save;
      break;
    case 0x0C:
      word = &workspace->stage;
      break;
    case 0x94:
      word = &workspace->saveToMemoryOnly;
      break;
    default:
      break;
  }
  return reinterpret_cast<int32_t*>(word);
}

Ptr<void>& serialiseManagerReadTree() {
  return Workspace()->readTree;
}

Ptr<void>& serialiseManagerSaveData() {
  return Workspace()->saveData;
}

uint32_t& serialiseManagerSaveDataSize() {
  return Workspace()->saveDataSize;
}

uint32_t& serialiseManagerNewGarden() {
  return Workspace()->newGarden;
}

uint32_t& serialiseManagerSaveToMemoryOnly() {
  return Workspace()->saveToMemoryOnly;
}

uint32_t& serialiseManagerSaveMemoryInUse() {
  return Workspace()->savedGardenInMemory;
}

const obj::objInst_s* serialiseManagerGetLoadedObject() {
  return Workspace()->loadedObject;
}

Ptr<ds::dsMemoryContainer_s>& serialiseManagerSaveGame() {
  return Workspace()->saveGame;
}

Ptr<void>& serialiseManagerLoadData() {
  return Workspace()->loadData;
}

serialiseStream_s* serialiseManagerGetLoadStream() {
  serialiseManagerWorkspace_s* workspace = Workspace();
  if (workspace->save != 0) {
    return workspace->writeStream != nullptr ? &workspace->writeStream->stream : nullptr;
  }
  return workspace->readStream != nullptr ? &workspace->readStream->stream : nullptr;
}

ds::dsList2_s* serialiseManagerGetLoadedObjects(uint32_t index) {
  return &Workspace()->objectList[index];
}

ds::dsMemoryContainer_s* serialiseManagerGetSavedGardenInMemory() {
  serialiseManagerWorkspace_s* workspace = Workspace();
  return workspace->savedGardenInMemory != 0 ? workspace->savedGardenContainer.get() : nullptr;
}

void* serialiseManagerGetSavedGardenData() {
  serialiseManagerWorkspace_s* workspace = Workspace();
  const ds::dsMemoryContainer_s* const container = workspace->savedGardenContainer;
  if (container != nullptr && container->firstUnit.base != nullptr) {  // native only: a grown save's own container
    return container->firstUnit.base.get() + savedata::kSaveGameHeaderBytes;
  }
  return workspace->savedGardenMemory + savedata::kSaveGameHeaderBytes;
}

uint32_t serialiseSaveDataGetHeaderWord(const void* data, uint32_t offset) {
  return LoadBig32(static_cast<const uint8_t*>(data) + offset);
}

}  // namespace detip::native::serialise
