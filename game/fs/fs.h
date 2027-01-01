#pragma once

// fs, native (stage 2): the game's file system on the platform layer (fs_pending.h): file objects with their
// asynchronous IO ticked to an end, scatter reads, write streams, the async thread's queues of opens and decompresses,
// directories, whole file loads, and the save game content, its enumerators and its files. Paths are the game's
// ("GAME:\..." for the installed content, "<root name>:\..." inside a mounted save content); the platform maps them.
// Errors are Win32 numbers, as on the console.

#include <cstdint>

#include "game/fs/fs_game/fs_game_types.h"
#include "game/fs/fs_types.h"

namespace detip::native::fs {

// fs_error
int32_t fsErrorTrapEx(const char* function, const char* file, int32_t error);

// fs_main
void fsTick();
void fsAbort();

// fs_object
fsObjectWorkspace_s* fsObjectGetWorkspace();  // native only: the object list
int32_t fsObjectCreate(FSObject_s** object);
void fsObjectDelete(FSObject_s* object);
int32_t fsObjectTick(FSObject_s* object);

// fs_scatter
int32_t fsReadFileScatter(FSObject_s* file, void* dest, uint32_t size, fsScatterCallback callback, void* reference);
int32_t meReadFromFile(FSObject_s* file, uint32_t offset, fsScatterRead_s* scatter);
void meReadScatterUpdate(FSObject_s* file, int32_t error, void* reference);
int32_t meNotifyUser(FSObject_s* file, int32_t error, fsScatterRead_s* scatter);

// fs_stream
Ptr<fsStream_s>& fsStreamGetList();  // native only: the first stream of the list
int32_t fsFlushStream(fsStream_s* stream, uint32_t unused);

// fs_util
int32_t fsCloseFileHandle(FSObject_s* object);
int32_t fsCloseFile(FSObject_s* object);
int32_t makeDirectory(const char* path);
int32_t fsCreateDirectoryForFile(const char* path);
int32_t fsCreateDirectory(const char* path);
int32_t fsSetFilePointerEx(FSObject_s* object, uint64_t offset);
int32_t fsSetFilePointer(FSObject_s* object, uint32_t offset);
int32_t fsGetFileSize(FSObject_s* object, uint32_t* size);
int32_t fsReadFile(FSObject_s* object, void* dest, uint32_t size, fsIoCallback callback, void* reference);
char* strrchr(char* string, int32_t character);

// fs_file: the file system functions stage 1 keeps in game/fx/fx_effect/fx_effect_base.cpp.
int32_t fsWriteFile(FSObject_s* file, const void* buffer, uint32_t size);
int32_t fsGetFileSystemType();
uint32_t fsCheckFileExists(const char* path);
int32_t fsSetFileOffset(FSObject_s* file, int32_t offset);
int32_t fsLoadFile(const char* path, void** data, uint32_t* size);
void meLoadFileCompleted(FSObject_s* file, int32_t error, void* reference);

// fs_thread_async
fsThreadAsyncWorkspace_s* fsThreadAsyncGetWorkspace();  // native only: the async thread's queues
fsSyncNotify_s* fsGetSyncNotify();                      // native only: what fsSyncIO calls while it waits
void fsThreadAsyncInit();
void fsThreadAsyncCheckPostbox();
void fsThreadAsyncAddFileOpenOperation(const char* path, uint32_t access, uint32_t creation, fsOpenCallback callback, void* reference);
void MeProcessFileOpenOperations();
void MeProcessDecompressOperations();
int32_t fsSyncIO(FSObject_s* file, uint32_t wait);
int32_t fsOpenFile(FSObject_s** file, const char* path, uint32_t access, uint32_t creation);

// fs_game_content
void fsGameContentInstInitByData(fsGameContentInst_s* inst, uint32_t userIndex, const char* rootName, const platform::ContentData_s* contentData, uint32_t unused);
uint32_t fsGameContentInstTick(fsGameContentInst_s* inst, uint32_t* result, uint32_t wait);
int32_t meFsGameContentInstCloseFolder(fsGameContentInst_s* inst, int32_t overlapped);
int32_t meFsGameContentManageFolder(fsGameContentInst_s* inst, uint32_t flags, uint32_t cacheSize, uint32_t contentSize);
void meFsGameContentInstInitCommon(fsGameContentInst_s* inst, uint32_t userIndex, const char* rootName);
int32_t meFsGameContentInstFlushFolder(fsGameContentInst_s* inst);
int32_t meFsGameContentSetThumbnail(fsGameContentInst_s* inst, const void* image, uint32_t imageSize);

// fs_game_device
fsGameDeviceWorkspace_s* fsGameDeviceGetWorkspace();  // native only: the chosen device
int32_t fsGameDeviceIsValidDeviceId(uint32_t* deviceId);
void fsGameDeviceSelect(int32_t userIndex, int32_t forceUi, uint32_t bytesRequired);

// fs_game_enum
int32_t fsGameEnumInstInit(Ptr<fsGameEnumInst_s>* inst, int32_t userIndex, uint32_t deviceId);
int32_t fsGameEnumInstRelease(fsGameEnumInst_s* inst);
uint32_t fsGameEnumInstTick(fsGameEnumInst_s* inst);

// fs_game_file
void fsGameFileInstInit(Ptr<fsGameFileInst_s>* file, fsGameContentInst_s* contentInst, const char* name);
void fsGameFileInstTick(fsGameFileInst_s* file);
int32_t fsGameFileInstCloseFile(fsGameFileInst_s* file);
int32_t fsGameFileInstComplete(fsGameFileInst_s* file, uint32_t bytes);  // native only: a file written whole
int32_t meFsGameInstOpenFile(fsGameFileInst_s* file, uint32_t access, uint32_t share, uint32_t unused, uint32_t flags, uint32_t size);
int32_t meFsGameInstWriteFile(fsGameFileInst_s* file, const void* buffer, uint32_t size, int32_t offset);
void meFsGameFileClearOverlapped(fsGameFileInst_s* file, uint32_t offset);

}  // namespace detip::native::fs
