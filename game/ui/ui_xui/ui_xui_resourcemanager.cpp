// ui_xui_resourcemanager, native: the resource transport the UI opens "assetMan://aid_..." urls through
// (XuiResourceManager), and the reader it hands out for each, over the open asset's data. The data comes from the
// installed assets through the asset module.

#include <algorithm>
#include <cstring>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/asset/asset.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ui/ui_xui/ui_xui_managers.h"
#include "game/ui/ui_xui/ui_xui_module_pending.h"

namespace detip::native::ui {

namespace {

constexpr int32_t kNotFound = static_cast<int32_t>(0x80300012u);      // what Open answers for an empty name
constexpr int32_t kNotImplemented = static_cast<int32_t>(0x80004001u);  // E_NOTIMPL
constexpr char kAidTag[4] = {'a', 'i', 'd', '_'};                   // the start of an asset name
constexpr const char16_t* kName = u"assetMan";                         // 0x82129864
constexpr uint32_t kSeekSet = 1;
constexpr uint32_t kSeekCurrent = 2;
constexpr uint32_t kSeekEnd = 4;

// sprintf_s(narrow, 128, "%S", name): the wide name narrowed, at most 127 characters.
void Narrow(char* narrow, const char16_t* name) {
  uint32_t length = 0;
  for (; name[length] != 0 && length < kXuiResourceNameSize - 1; ++length) {
    narrow[length] = static_cast<char>(name[length]);
  }
  narrow[length] = 0;
}

// The vtables' slots the guest fills with shared functions: ReturnOne and rex_Null.
int32_t ManagerReturnOne([[maybe_unused]] uiXuiResourceManager_s* self) {
  return 1;
}

int32_t ReaderNull([[maybe_unused]] uiXuiResourceReader_s* self) {
  return 0;
}

}  // namespace

const uiXuiResourceManagerFuncs_s* XuiResourceManagerGetFuncs() {
  static const uiXuiResourceManagerFuncs_s* const table = [] {
    uiXuiResourceManagerFuncs_s* funcs = New<uiXuiResourceManagerFuncs_s>();
    funcs->addRef = XuiResourceManager__AddRef;
    funcs->release = XuiResourceManager__Release;
    funcs->getName = XuiResourceManager__GetName;
    funcs->slot0C = ManagerReturnOne;
    funcs->init = XuiResourceManager__Init;
    funcs->open = XuiResourceManager__Open;
    funcs->getFileAttributes = XuiResourceManager__GetFileAttributesA;
    return funcs;
  }();
  return table;
}

const uiXuiResourceReaderFuncs_s* XuiResourceReaderGetFuncs() {
  static const uiXuiResourceReaderFuncs_s* const table = [] {
    uiXuiResourceReaderFuncs_s* funcs = New<uiXuiResourceReaderFuncs_s>();
    funcs->addRef = XuiResourceReader__AddRef;
    funcs->release = XuiResourceReader__Release;
    funcs->getManager = XuiResourceReader__GetManager;
    funcs->setManager = XuiResourceReader__SetManager;
    funcs->getTotalBytes = XuiResourceReader__GetTotalBytes;
    funcs->getRemainingBytes = XuiResourceReader__GetRemainingBytes;
    funcs->read = XuiResourceReader__Read;
    funcs->seek = XuiResourceReader__Seek;
    funcs->getBuffer = XuiResourceReader__GetBuffer;
    funcs->releaseBuffer = XuiResourceReader__ReleaseBuffer;
    funcs->slot28 = ReaderNull;
    funcs->deletingDestructor = XuiResourceReader__scalar_deleting_dtor;
    return funcs;
  }();
  return table;
}

// XuiResourceManager::Open(this, name, outReader): a reader for an "aid_" asset name (its narrow copy, 127 characters
// at most); E_INVALIDARG for any other name, 0x80300012 for an empty one, E_OUTOFMEMORY without a block. The manager
// is AddRef'd for the reader.
int32_t XuiResourceManager__Open(uiXuiResourceManager_s* self, const char16_t* name, uiXuiResourceReader_s** outReader) {
  *outReader = nullptr;
  if (name == nullptr || name[0] == 0) {
    return kNotFound;
  }
  char narrow[kXuiResourceNameSize];
  Narrow(narrow, name);
  if (std::memcmp(narrow, kAidTag, sizeof(kAidTag)) != 0) {
    return kXuiInvalidArg;
  }
  // Stage 1 asks glMemGetAllocSize of the block next and drops the answer; natively that would stop the program for a
  // null block, so it is left out.
  auto* reader = static_cast<uiXuiResourceReader_s*>(gl::glMemAlloc(sizeof(uiXuiResourceReader_s)));
  if (reader == nullptr) {
    return kXuiOutOfMemory;
  }
  reader = XuiResourceReader__XuiResourceReader(reader, self, narrow);
  if (reader == nullptr) {
    return kXuiOutOfMemory;
  }
  self->vtable->addRef(self);
  *outReader = reader;
  return kXuiOk;
}
DETIP_NATIVE(sub_82296B00, XuiResourceManager__Open);

// XuiResourceManager::AddRef(this): one more reference.
void XuiResourceManager__AddRef(uiXuiResourceManager_s* self) {
  ++self->refs;
}
DETIP_NATIVE(sub_82296BF0, XuiResourceManager__AddRef);

// XuiResourceManager::Release(this): one reference less. Returns the count left.
uint32_t XuiResourceManager__Release(uiXuiResourceManager_s* self) {
  --self->refs;
  return self->refs;
}
DETIP_NATIVE(sub_82296C00, XuiResourceManager__Release);

// XuiResourceManager::GetName(this): L"assetMan".
const char16_t* XuiResourceManager__GetName([[maybe_unused]] uiXuiResourceManager_s* self) {
  return kName;
}
DETIP_NATIVE(sub_82296C18, XuiResourceManager__GetName);

// XuiResourceManager::Init(this): no references, then the first one taken (vtable slot 0, AddRef). Returns S_OK.
int32_t XuiResourceManager__Init(uiXuiResourceManager_s* self) {
  self->refs = 0;
  self->vtable->addRef(self);
  return kXuiOk;
}
DETIP_NATIVE(sub_82296C28, XuiResourceManager__Init);

// XuiResourceManager::GetFileAttributes(this, ...): not supported, E_NOTIMPL.
int32_t XuiResourceManager__GetFileAttributesA([[maybe_unused]] uiXuiResourceManager_s* self) {
  return kNotImplemented;
}
DETIP_NATIVE(sub_82296C60, XuiResourceManager__GetFileAttributesA);

// XuiResourceReader::XuiResourceReader(this, manager, name): the reader of the named asset: the manager AddRef'd, the
// name copied (127 characters at most), the asset opened and the size of its data (the package header's +8) copied
// in, one reference. Returns this.
uiXuiResourceReader_s* XuiResourceReader__XuiResourceReader(uiXuiResourceReader_s* self, uiXuiResourceManager_s* manager, const char* name) {
  self->manager = manager;
  self->refs = 0;
  self->vtable = XuiResourceReaderGetFuncs();
  self->position = 0;
  manager->vtable->addRef(manager);
  libcmt::strncpy_s(self->name, kXuiResourceNameSize, name, kXuiResourceNameSize - 1);
  auto* data = static_cast<uint8_t*>(asset::assetManOpen(self->name));
  self->data = data;
  // Stage 1 copies the size from guest address 8 when the asset did not open; natively the size stays 0.
  const auto* header = reinterpret_cast<const uiXuiResourceHeader_s*>(data);
  self->totalBytes = header != nullptr ? header->size : 0;
  ++self->refs;
  return self;
}
DETIP_NATIVE(sub_82296C70, XuiResourceReader__XuiResourceReader);

// XuiResourceReader::scalar_deleting_dtor(this, flags): the manager released, the buffer let go, the block freed when
// bit 0 of flags is set. Returns this.
uiXuiResourceReader_s* XuiResourceReader__scalar_deleting_dtor(uiXuiResourceReader_s* self, uint32_t flags) {
  self->vtable = XuiResourceReaderGetFuncs();
  uiXuiResourceManager_s* manager = self->manager;
  manager->vtable->release(manager);
  XuiResourceReader__ReleaseBuffer(self);
  if ((flags & 1) != 0) {
    gl::glMemFree(self);
  }
  return self;
}
DETIP_NATIVE(sub_82296D40, XuiResourceReader__scalar_deleting_dtor);

// XuiResourceReader::AddRef(this): one more reference.
void XuiResourceReader__AddRef(uiXuiResourceReader_s* self) {
  ++self->refs;
}
DETIP_NATIVE(sub_82296DB8, XuiResourceReader__AddRef);

// XuiResourceReader::Release(this): one reference less; the last one lets the buffer go (vtable slot 36, ReleaseBuffer;
// the reader itself is not freed). Returns the count, read again afterwards.
uint32_t XuiResourceReader__Release(uiXuiResourceReader_s* self) {
  const uint32_t refs = self->refs - 1;
  self->refs = refs;
  if (refs == 0) {
    self->vtable->releaseBuffer(self);
  }
  return self->refs;
}
DETIP_NATIVE(sub_82296DC8, XuiResourceReader__Release);

// XuiResourceReader::GetManager(this) (name proposed, vtable slot 8): the manager.
uiXuiResourceManager_s* XuiResourceReader__GetManager(uiXuiResourceReader_s* self) {
  return self->manager;
}
DETIP_NATIVE(sub_82296E18, XuiResourceReader__GetManager);

// XuiResourceReader::SetManager(this, manager): the old manager released, the new one kept and AddRef'd. Returns S_OK.
int32_t XuiResourceReader__SetManager(uiXuiResourceReader_s* self, uiXuiResourceManager_s* manager) {
  uiXuiResourceManager_s* old = self->manager;
  old->vtable->release(old);
  self->manager = manager;
  manager->vtable->addRef(manager);
  return kXuiOk;
}
DETIP_NATIVE(sub_82296E20, XuiResourceReader__SetManager);

// XuiResourceReader::GetTotalBytes(this) (name proposed, vtable slot 16): the data's size.
uint32_t XuiResourceReader__GetTotalBytes(uiXuiResourceReader_s* self) {
  return self->totalBytes;
}
DETIP_NATIVE(sub_82296E88, XuiResourceReader__GetTotalBytes);

// XuiResourceReader::GetRemainingBytes(this): the bytes past the read position.
uint32_t XuiResourceReader__GetRemainingBytes(uiXuiResourceReader_s* self) {
  return self->totalBytes - self->position;
}
DETIP_NATIVE(sub_82296E90, XuiResourceReader__GetRemainingBytes);

// XuiResourceReader::GetBuffer(this, outBuffer): the data. Returns S_OK.
int32_t XuiResourceReader__GetBuffer(uiXuiResourceReader_s* self, void** outBuffer) {
  *outBuffer = self->data;
  return kXuiOk;
}
DETIP_NATIVE(sub_82296EA0, XuiResourceReader__GetBuffer);

// XuiResourceReader::ReleaseBuffer(this): the asset of the data closed. Returns S_OK, E_UNEXPECTED without data.
int32_t XuiResourceReader__ReleaseBuffer(uiXuiResourceReader_s* self) {
  const uint8_t* data = self->data;
  if (data == nullptr) {
    return kXuiUnexpected;
  }
  asset::assetManCloseUnitX(asset::meFindUnitByData(data));
  self->data = nullptr;
  return kXuiOk;
}
DETIP_NATIVE(sub_82296EB0, XuiResourceReader__ReleaseBuffer);

// XuiResourceReader::Read(this, dst, size, outRead): up to the remaining bytes (vtable slot 20) copied from the read
// position on (nothing when empty or in place), the position moved on. Returns S_OK.
int32_t XuiResourceReader__Read(uiXuiResourceReader_s* self, void* dst, uint32_t size, uint32_t* outRead) {
  const uint32_t remaining = self->vtable->getRemainingBytes(self);
  size = std::min(remaining, size);
  const uint8_t* src = self->data + self->position;
  if (size != 0 && dst != src) {
    std::memcpy(dst, src, size);
  }
  self->position += size;
  *outRead = size;
  return kXuiOk;
}
DETIP_NATIVE(sub_82296F18, XuiResourceReader__Read);

// XuiResourceReader::Seek(this, origin, offset): the position set from the start (bit 0), the current position (bit 1)
// or the end (bit 2, size minus offset minus 1). Returns S_OK, E_INVALIDARG for a position outside the data.
int32_t XuiResourceReader__Seek(uiXuiResourceReader_s* self, uint32_t origin, uint32_t offset) {
  int32_t position = static_cast<int32_t>(offset);
  if ((origin & kSeekSet) == 0) {
    if ((origin & kSeekCurrent) != 0) {
      position = static_cast<int32_t>(self->position + offset);
    } else if ((origin & kSeekEnd) != 0) {
      position = static_cast<int32_t>(self->totalBytes - offset - 1u);
    } else {
      return kXuiInvalidArg;
    }
  }
  if (position < 0 || static_cast<int32_t>(self->totalBytes) <= position) {
    return kXuiInvalidArg;
  }
  self->position = static_cast<uint32_t>(position);
  return kXuiOk;
}
DETIP_NATIVE(sub_82296FB0, XuiResourceReader__Seek);

}  // namespace detip::native::ui
