#pragma once

// xenontv, native: the XTS console, its logger, the digital objects' packing and the task results (stage 1
// game/xenontv).

#include <cstdint>

#include "game/xenontv/xenontv_types.h"

namespace detip::native::app {

struct xenontvConsole_s;

}  // namespace detip::native::app

namespace detip::native::obj {

struct objInst_s;

}  // namespace detip::native::obj

namespace detip::native::xenontv {

// xenontv_console.cpp
uint32_t ILogEvent__LogNoise(xenontvLogger_s* self, uint32_t flags, const char* text);
uint32_t ILogEvent__LogDebug(xenontvLogger_s* self, uint32_t flags, const char* text);
uint32_t ILogEvent__LogInfo(xenontvLogger_s* self, uint32_t flags, const char* text);
uint32_t ILogEvent__LogInfoAlways(xenontvLogger_s* self, uint32_t flags, const char* text);
uint32_t ILogEvent__LogWarning(xenontvLogger_s* self, uint32_t flags, const char* text);
uint32_t ILogEvent__LogError(xenontvLogger_s* self, uint32_t flags, const char* text);
uint32_t ILogEvent__LogRelease(xenontvLogger_s* self, uint32_t flags, const char* text);
void xenontvConsoleTick(app::xenontvConsole_s* console);
void xenontvConsoleSendToLog(app::xenontvConsole_s* console, uint32_t level, const char* format, ...);
int32_t meXenontvConsoleRunLogon(app::xenontvConsole_s* console);
void meXenontvConsoleSetMode(app::xenontvConsole_s* console, int32_t mode);
void RefCounted_xenontvLogger___AddRef(xenontvLogger_s* self, const char* name);
uint32_t RefCounted_xenontvLogger___Release(xenontvLogger_s* self);
xenontvLogger_s* xenontvLogger__Destruct(xenontvLogger_s* self, uint32_t flags);

// xenontv_digitalobjects.cpp
uint8_t* xenontvDigitalObjectsWriteDataRetrieveBufferFromObj(uint32_t user, obj::objInst_s* inst, uint32_t unused, uint32_t* sizeOut, uint32_t kind);

// xenontv_logger.cpp
uint32_t xenontvLogger__Log(xenontvLogger_s* self, uint32_t unused, uint32_t level, uint32_t flags, const char* text);
int32_t ZlibUncompressMemory(const void* source, uint32_t sourceSize, void* dest, uint32_t* destSize);

// xenontv_taskhandle.cpp
uint32_t xenontvTaskHandleTick(uint32_t hr);

}  // namespace detip::native::xenontv
