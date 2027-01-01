#pragma once

// xenontv, native: what the XTS console calls that has no native version yet. XTS is an Xbox Live service, so its calls
// go to the online layer (local only stubs: report offline).

#include <cstdint>

#include "platform/platform_win32.h"

namespace detip::native::platform::online {

// XTS_TaskContinue(task) and XTS_TaskClose(task): a pending XTS task moved on (its HRESULT, 2 while pending) and closed.
uint32_t XtsTaskContinue(uint32_t task);
uint32_t XtsTaskClose(uint32_t task);

// XTS_PinataInitialize(logger, profile, logName, task): the service set up for the logger; 0x80500051 when it already
// is. task gets the XTS task.
uint32_t XtsInitialize(void* logger, const char* profile, const char* logName, uint32_t* task);

// XTS_SetNetworkEventHandler(handler): the logger's event part told of network events.
uint32_t XtsSetNetworkEventHandler(void* handler);

// XTS_WebServicesSecurityHasPermission(user, permission, granted, task): whether the user may use the service.
int32_t XtsWebServicesSecurityHasPermission(uint32_t user, const char16_t* permission, uint8_t* granted, uint32_t* task);

// XUserGetXUID and XUserGetName: the user's id and name (online::GetXuid and GetGamertag in platform_online.h, which
// the digital objects call directly).

}  // namespace detip::native::platform::online

