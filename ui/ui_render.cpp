// ui, the runtime's start, drawing and resources: XuiInit, the renderer the UI draws with (its device context,
// begun and ended a frame), the render walk, fonts and the skin's visuals, textures, and the resource transports a url
// is opened through (memory:// blocks and the game's assetMan transport).
//
// The elements draw in ui_drawing.cpp and ui_text.cpp, through the renderer's UI pass (render/ui).

#include <cctype>
#include <cstring>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>

#include "game/asset/asset_pending.h"
#include "game/ui/ui_xui/ui_xui_managers_types.h"
#include "platform/platform_input_script.h"
#include "platform/platform_log.h"
#include "ui/ui_drawing.h"

namespace detip::native::ui {

namespace runtime {

namespace {

constexpr int32_t kFileNotFound = static_cast<int32_t>(0x80070002u);  // HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND)

struct RenderState {
  bool initialised = false;
  uiXuiTextureLoaderFunc textureLoader = nullptr;
  void* textureLoaderContext = nullptr;
  uiXuiRenderDc_s* device = nullptr;
  std::unordered_map<std::u16string, std::u16string> typefaces;  // face to url
  float baselineAdjust = 0.0f;  // the default typeface's baseline adjust (uiXuiTypeface_s)
  std::vector<uiXuiResourceManager_s*> transports;
  // The skin's visuals by their Id: a copy of each XuiVisual of the skin's canvas (the package may be purged and read
  // again while they are in use) and the prefix it was loaded under.
  std::unordered_map<std::u16string, std::pair<std::u16string, uiXuiPackageNode_s>> visuals;
  // The texture brushes the game attached (XuiAttachTextureBrush), by their handle, and the last handle given out.
  std::unordered_map<uiXuiHandle, render::TextureId> brushes;
  uiXuiHandle lastBrush = 0;
};

RenderState& Render() {
  static RenderState state;
  return state;
}

// Logged once per name: what the UI could not find.
bool FirstTime(const std::string& what) {
  static std::unordered_set<std::string> logged;
  return logged.insert(what).second;
}

// Whether the install has a file for an asset name (the index read once into a set of lower case names).
bool Installed(const std::string& name) {
  static std::unordered_set<std::string> installed;
  static bool read = false;
  if (!read) {
    read = true;
    const uint32_t count = assets::IndexGetCount();
    for (uint32_t index = 0; index < count; ++index) {
      if (assets::IndexHasFile(index) != 0) {
        std::string lower = assets::IndexGetName(index);
        for (char& c : lower) {
          c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        }
        installed.insert(std::move(lower));
      }
    }
  }
  std::string lower = name;
  for (char& c : lower) {
    c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  }
  return installed.contains(lower);
}

}  // namespace

bool SameNameIgnoringCase(std::u16string_view a, std::u16string_view b) {
  if (a.size() != b.size()) {
    return false;
  }
  for (size_t i = 0; i < a.size(); ++i) {
    const char16_t x = a[i] >= u'A' && a[i] <= u'Z' ? static_cast<char16_t>(a[i] + 32) : a[i];
    const char16_t y = b[i] >= u'A' && b[i] <= u'Z' ? static_cast<char16_t>(b[i] + 32) : b[i];
    if (x != y) {
      return false;
    }
  }
  return true;
}

// A memory:// locator: "<address in hex>,<size in hex>" before an optional "#<file in it>".
bool ParseMemory(std::u16string_view rest, uint64_t* address, uint32_t* size, std::u16string_view* file) {
  const size_t comma = rest.find(u',');
  if (comma == std::u16string_view::npos) {
    return false;
  }
  const size_t hash = rest.find(u'#', comma);
  const std::string addressText = ToNarrow(rest.substr(0, comma));
  const std::string sizeText = ToNarrow(rest.substr(comma + 1, hash == std::u16string_view::npos ? std::u16string_view::npos : hash - comma - 1));
  *address = std::strtoull(addressText.c_str(), nullptr, 16);
  *size = static_cast<uint32_t>(std::strtoul(sizeText.c_str(), nullptr, 16));
  *file = hash == std::u16string_view::npos ? std::u16string_view() : rest.substr(hash + 1);
  return true;
}

const uiXuiPackageNode_s* FindVisual(std::u16string_view name) {
  const auto& visuals = Render().visuals;
  const auto found = visuals.find(std::u16string(name));
  return found != visuals.end() ? &found->second.second : nullptr;
}

// The texture of a url through the loader the game registered (XuiRenderInitShared), as XUI loaded every image it did
// not open itself: null without a loader, or when it fails.
void* LoadTexture(std::u16string_view url) {
  const RenderState& state = Render();
  if (state.textureLoader == nullptr) {
    return nullptr;
  }
  const std::u16string terminated(url);
  uiXuiImageInfo_s info{};
  void* texture = nullptr;
  if (state.textureLoader(state.textureLoaderContext, terminated.c_str(), &info, &texture) < 0) {
    return nullptr;
  }
  return texture;
}

render::TextureId BrushTexture(uiXuiHandle brush) {
  const auto& brushes = Render().brushes;
  const auto found = brushes.find(brush);
  return found != brushes.end() ? found->second : render::TextureId{};
}

void RenderChildren(Element* element, const uiXuiMessage_s* msg) {
  // The children are listed first, as a message may change them. One list serves the whole walk: each call adds its own
  // at the end and takes them off again.
  static std::vector<uiXuiHandle> waiting;
  const size_t first = waiting.size();
  for (const Element* child : element->children) {
    if (child->shown) {
      waiting.push_back(child->Outer());
    }
  }
  const size_t end = waiting.size();
  for (size_t i = first; i < end; ++i) {
    Element* at = ElementOf(waiting[i]);
    if (at == nullptr) {
      continue;
    }
    uiXuiMessage_s copy = *msg;
    copy.handled = 0;
    Send(at, &copy);
  }
  waiting.resize(first);
}

float TypefaceBaselineAdjust() {
  return Render().baselineAdjust;
}

}  // namespace runtime

using namespace runtime;

// ---------------------------------------------------------------------------------------------------------------------
// The runtime and its renderer
// ---------------------------------------------------------------------------------------------------------------------

// XuiInit(): the built in classes made. S_OK.
int32_t uiXuiInit() {
  BuiltIn(BuiltInKind::kElement);
  return kXuiOk;
}

void uiXuiUninit() {}

// XuiRenderInitShared(device, presentParams, textureLoader): the UI's renderer started on the game's device (the
// renderer's own natively) with the texture loader. S_OK.
int32_t uiXuiRenderInitShared(uiXuiTextureLoaderFunc loader) {
  RenderState& state = Render();
  state.initialised = true;
  state.textureLoader = loader;
  return kXuiOk;
}

int32_t uiXuiRenderIsInitialised() {
  return Render().initialised ? 1 : 0;
}

void uiXuiRenderRelease() {
  Render().initialised = false;
}

void uiXuiSetTextureLoader(uiXuiTextureLoaderFunc loader, void* context) {
  RenderState& state = Render();
  state.textureLoader = loader;
  state.textureLoaderContext = context;
}

// XuiRenderCreateDC(dc): a device context of the UI's canvas. E_UNEXPECTED before the renderer started.
int32_t uiXuiRenderCreateDc(uiXuiRenderDc_s** dc) {
  *dc = nullptr;
  if (!Render().initialised) {
    return kXuiUnexpected;
  }
  auto* made = new uiXuiRenderDc_s();
  made->width = static_cast<uint32_t>(kCanvasWidth);
  made->height = static_cast<uint32_t>(kCanvasHeight);
  *dc = made;
  return kXuiOk;
}

void uiXuiRenderDestroyDc(uiXuiRenderDc_s* dc) {
  if (dc == nullptr) {
    return;
  }
  RenderState& state = Render();
  if (state.device == dc) {
    // The device keeps its own reference (XUI AddRef'd the dc it kept); it goes with the renderer.
    return;
  }
  delete dc;
}

int32_t uiXuiRenderGetDcSize(uiXuiRenderDc_s* dc, uint32_t* width, uint32_t* height) {
  if (dc == nullptr) {
    return kXuiInvalidArg;
  }
  *width = dc->width;
  *height = dc->height;
  return kXuiOk;
}

uiXuiRenderDc_s* uiXuiRenderGetDevice() {
  return Render().device;
}

void uiXuiRenderSetDevice(uiXuiRenderDc_s* dc) {
  Render().device = dc;
}

// XuiRenderBeginDraw(dc, clearColour, preRender) and the rest of the frame: what is rendered until the end goes into the
// renderer's UI pass. XUI ran in shared mode, where the begin does not clear, so the clear colour is not used.
int32_t uiXuiRenderBeginDraw(uiXuiRenderDc_s* dc, [[maybe_unused]] uint32_t clearColour, [[maybe_unused]] uint32_t preRender) {
  if (dc == nullptr) {
    return kXuiInvalidArg;
  }
  dc->drawing = true;
  DrawBegin(dc);
  // A test route waiting on the focus sees each user's focused element (platform_input_script.h): its id and its text.
  if (platform::input::InputScriptWatching()) {
    for (uint32_t user = 0; user < 4; ++user) {
      if (const Element* focus = UserFocus(user)) {
        platform::input::InputScriptNote(platform::input::RouteSign::kFocus, ToNarrow(focus->id));
        platform::input::InputScriptNote(platform::input::RouteSign::kFocus, ToNarrow(focus->text));
      }
    }
  }
  return kXuiOk;
}

int32_t uiXuiRenderBeginDrawOffscreen(uiXuiRenderDc_s* dc, float left, float top, float width, float height) {
  if (dc == nullptr) {
    return kXuiInvalidArg;
  }
  dc->drawing = true;
  DrawBeginOffscreen(dc, left, top, width, height);
  return kXuiOk;
}

void uiXuiRenderEndDraw(uiXuiRenderDc_s* dc) {
  if (dc != nullptr) {
    dc->drawing = false;
    DrawEnd(dc);
  }
}

void uiXuiRenderPresent([[maybe_unused]] uiXuiRenderDc_s* dc) {}

void uiXuiRenderDeviceResetIfIdle() {}

int32_t uiXuiFontRenderIsIdle() {
  return 1;
}

void uiXuiFontRenderAttemptRestart() {}

// XuiMessageDiscardResources(msg, data, flags): message 40 with its 4 byte block, the flags.
void uiXuiMessageDiscardResources(uiXuiMessage_s* msg, uint32_t* data, uint32_t flags) {
  uiXuiMessageInit(msg, kXmDiscardResources);
  uiXuiMessageExtra(msg, data, sizeof(uint32_t));
  *data = flags;
}

// ---------------------------------------------------------------------------------------------------------------------
// Fonts, visuals, textures
// ---------------------------------------------------------------------------------------------------------------------

// XuiRegisterTypeface(typeface, isDefault): the face kept with the url of its font. The glyphs come from the game's
// font cache (fontcache), which reads the installed fonts itself. S_OK.
int32_t uiXuiRegisterTypeface(const uiXuiTypeface_s* typeface, uint32_t isDefault) {
  if (typeface == nullptr || typeface->face == nullptr) {
    return kXuiInvalidArg;
  }
  Render().typefaces[typeface->face] = typeface->url != nullptr ? std::u16string(typeface->url) : std::u16string();
  if (isDefault != 0) {
    Render().baselineAdjust = typeface->baselineAdjust;
  }
  return kXuiOk;
}

void uiXuiUnregisterTypeface(const char16_t* face) {
  if (face != nullptr) {
    Render().typefaces.erase(face);
  }
}

// XuiLoadVisualFromBinary(url, prefix): the skin's visuals, the XuiVisual objects under the canvas of the skin file
// the url names in its package (memory://<the open package>,<size>#aid_xuiskin_<...>.xur), kept by their Id under the
// prefix. kLoadFailed, logged once, for a url naming no file of an open package, as XUI failed on a skin it could not
// read.
int32_t uiXuiLoadVisualFromBinary(const char16_t* url, const char16_t* prefix) {
  const std::u16string_view text = url != nullptr ? std::u16string_view(url) : std::u16string_view();
  const uiXuiPackageXur_s* skin = FindPackageFile(text, {});
  if (skin == nullptr) {
    if (FirstTime("skin " + ToNarrow(text))) {
      platform::LogWarn("ui: the skin {} is not in its package; no visuals", ToNarrow(text));
    }
    return kLoadFailed;
  }
  const std::u16string under = prefix != nullptr ? prefix : u"";
  for (const uiXuiPackageNode_s& node : skin->root.children) {
    const uiXuiPackageProp_s* id = node.Find(u"Id");
    if (node.className != u"XuiVisual" || id == nullptr || id->values.empty()) {
      continue;
    }
    Render().visuals.insert_or_assign(id->values.front().text, std::make_pair(under, node));
  }
  return kXuiOk;
}

// XuiFreeVisuals(prefix): the visuals loaded under the prefix let go, every one for a null prefix.
void uiXuiFreeVisuals(const char16_t* prefix) {
  auto& visuals = Render().visuals;
  if (prefix == nullptr) {
    visuals.clear();
    return;
  }
  std::erase_if(visuals, [prefix](const auto& entry) { return entry.second.first == prefix; });
}

void uiXuiFreeUnusedTextures() {}

// The textures the loader hands the UI are the game's db textures, which the game keeps alive itself; the UI holds no
// count of its own.
void uiXuiTextureAddRef([[maybe_unused]] void* texture) {}

// XuiAttachTextureBrush(texture, brush): a new brush showing the texture. XUI's brush held the texture AddRef'd; a
// render texture is the game's to release, so the brush only names it.
int32_t uiXuiAttachTextureBrush(render::TextureId texture, uiXuiHandle* brush) {
  if (brush == nullptr) {
    return kXuiInvalidArg;
  }
  *brush = 0;
  if (!texture) {
    return kXuiInvalidArg;
  }
  RenderState& state = Render();
  do {
    ++state.lastBrush;
  } while (state.lastBrush == 0 || state.brushes.contains(state.lastBrush));
  state.brushes.emplace(state.lastBrush, texture);
  *brush = state.lastBrush;
  return kXuiOk;
}

void uiXuiDestroyBrush(uiXuiHandle brush) {
  Render().brushes.erase(brush);
}

// The text icons (uiXuiRegisterTextIcon, uiXuiRemoveGlyphSubstitution) are ui_text.cpp's.

// ---------------------------------------------------------------------------------------------------------------------
// Resources
// ---------------------------------------------------------------------------------------------------------------------

// XuiRegisterResourceTransport(transport, out): urls of the transport's name (its GetName) open through it from now
// on; the transport AddRef'd. S_OK.
int32_t uiXuiRegisterResourceTransport(uiXuiResourceManager_s* transport, [[maybe_unused]] void* out) {
  if (transport == nullptr) {
    return kXuiInvalidArg;
  }
  transport->vtable->addRef(transport);
  Render().transports.push_back(transport);
  return kXuiOk;
}

void uiXuiUnregisterResourceTransport(const char16_t* name) {
  auto& transports = Render().transports;
  for (auto at = transports.begin(); at != transports.end(); ++at) {
    uiXuiResourceManager_s* transport = *at;
    if (SameNameIgnoringCase(transport->vtable->getName(transport), name != nullptr ? name : u"")) {
      transport->vtable->release(transport);
      transports.erase(at);
      return;
    }
  }
}

// XuiResourceOpen(url, resource): "memory://<address>,<size>" opens the block itself; "<transport>://<name>" opens
// through the registered transport of that name. A name the install has no file for fails as a missing file
// (0x80070002, logged once), as XUI went on without a file it could not open. A memory url naming a file inside its
// block (a package's .xur) fails the same way: packages are not XUIZ archives natively, and their scenes and skin are
// made from the package's record (uiXuiSceneCreate, uiXuiLoadVisualFromBinary), not read as bytes.
int32_t uiXuiResourceOpen(const char16_t* url, uiXuiResource_s** resource) {
  if (resource == nullptr) {
    return kXuiInvalidArg;
  }
  *resource = nullptr;
  if (url == nullptr || url[0] == 0) {
    return kEmptyName;
  }
  const std::u16string_view text(url);
  const size_t scheme = text.find(u"://");
  if (scheme == std::u16string_view::npos) {
    return kXuiInvalidArg;
  }
  const std::u16string_view name = text.substr(0, scheme);
  const std::u16string_view rest = text.substr(scheme + 3);
  if (SameNameIgnoringCase(name, u"memory")) {
    uint64_t address = 0;
    uint32_t size = 0;
    std::u16string_view file;
    if (!ParseMemory(rest, &address, &size, &file) || address == 0 || !file.empty()) {
      return kFileNotFound;
    }
    auto* opened = new uiXuiResource_s();
    opened->memory = reinterpret_cast<const uint8_t*>(static_cast<uintptr_t>(address));
    opened->size = size;
    *resource = opened;
    return kXuiOk;
  }
  for (uiXuiResourceManager_s* transport : Render().transports) {
    if (!SameNameIgnoringCase(transport->vtable->getName(transport), name)) {
      continue;
    }
    const std::string asset = ToNarrow(rest);
    if (!Installed(asset)) {
      if (FirstTime(asset)) {
        platform::LogWarn("ui: {} is not installed (no converter for its type yet); the UI goes on without it", asset);
      }
      return kFileNotFound;
    }
    const std::u16string wide(rest);
    uiXuiResourceReader_s* reader = nullptr;
    const int32_t result = transport->vtable->open(transport, wide.c_str(), &reader);
    if (result < 0) {
      return result;
    }
    auto* opened = new uiXuiResource_s();
    opened->reader = reader;
    *resource = opened;
    return kXuiOk;
  }
  return kXuiInvalidArg;
}

// XuiResourceReadAll(resource, data, size): the whole resource copied into a block of its own (freed by
// uiXuiResourceFreeData).
int32_t uiXuiResourceReadAll(uiXuiResource_s* resource, void** data, uint32_t* size) {
  *data = nullptr;
  *size = 0;
  if (resource == nullptr) {
    return kXuiInvalidArg;
  }
  if (resource->reader != nullptr) {
    uiXuiResourceReader_s* reader = resource->reader;
    const uint32_t total = reader->vtable->getTotalBytes(reader);
    auto* block = new uint8_t[total != 0 ? total : 1];
    uint32_t read = 0;
    const int32_t result = reader->vtable->read(reader, block, total, &read);
    if (result < 0) {
      delete[] block;
      return result;
    }
    *data = block;
    *size = read;
    return kXuiOk;
  }
  auto* block = new uint8_t[resource->size != 0 ? resource->size : 1];
  std::memcpy(block, resource->memory, resource->size);
  *data = block;
  *size = resource->size;
  return kXuiOk;
}

void uiXuiResourceClose(uiXuiResource_s* resource) {
  if (resource == nullptr) {
    return;
  }
  if (uiXuiResourceReader_s* reader = resource->reader) {
    if (reader->vtable->release(reader) == 0) {
      reader->vtable->deletingDestructor(reader, 1);
    }
  }
  delete resource;
}

void uiXuiResourceFreeData(void* data) {
  delete[] static_cast<uint8_t*>(data);
}

}  // namespace detip::native::ui
