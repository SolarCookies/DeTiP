#pragma once

// ui_xui_managers, native: the structs of the xui managers (stage 1 ui_xui_packagemanager, ui_xui_resourcemanager and
// the handle manager file): the records the package manager reads out of its assets, the assetMan:// resource transport
// the UI reads the packages through (XuiResourceManager and the XuiResourceReader it hands out), and the shared video's
// callback block the handle manager file's status callback works on. The package, handle list and focus manager
// structs are in ui_xui_types.h. Offsets in the comments are the guest's.

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "core/native_ptr.h"
#include "game/ui/ui_xui/ui_xui_loadlist_types.h"
#include "game/ui/ui_xui/ui_xui_types.h"

namespace detip::native::movie {

struct moviePlayerWmv_s;  // a movie player (stage 1 game/movie)

}  // namespace detip::native::movie

namespace detip::native::ui {

// ---------------------------------------------------------------------------------------------------------------------
// The package manager's asset records
// ---------------------------------------------------------------------------------------------------------------------

// A file of a package's dependency list (the asset aid_xuicachefile_<package>depends, installed as
// content/xuicachefile/<name>.json): what kind of file it is and which asset. The xuicachefile loader
// (assets/loaders/xuicachefile.cpp) fills these from the json, and meCacheFiles caches each in the package.
struct uiXuiCacheFile_s {
  int32_t type;      // kXuiPackageFileTexture or kXuiPackageFileAsset (another number is kept and cached as nothing)
  uint8_t aid[8];    // the file's aid, the eight bytes every native module keeps an aid in
  std::string name;  // the file's asset name, or 16 hex digits for an aid no asset of the install has
};

// uiXuiCacheFileList_s: an open dependency list, the data assetManOpen gives for it: its files in order. On the console
// it was a chain of 16 byte entries, each giving the bytes to the next, ended by an entry of type 0.
struct uiXuiCacheFileList_s {
  std::vector<uiXuiCacheFile_s> files;
};

// The value types of a package's properties: XUI's property types (XUI_EPT_*) with integer and unsigned as one, since
// the class's property definition gives the type a value is set as.
enum class uiXuiPackageValueType : uint8_t {
  Bool,
  Integer,     // an integer or unsigned property, its bits in `word`
  Float,
  String,
  Colour,      // ARGB in `word`
  Vector,      // x, y, z
  Quaternion,  // x, y, z, w
  Object,      // a nested property object (a figure's Fill and Stroke, a fill's Gradient)
  Figure,      // a figure's path (XUI's custom property)
};

struct uiXuiPackageProp_s;

// A figure's path: closed cubic beziers in a width x height box, each point its position, the control point after it
// and the control point before the next point (x, y each).
struct uiXuiPackageFigure_s {
  float width = 0.0f;
  float height = 0.0f;
  std::vector<std::array<float, 6>> points;
};

// One property value, by its type (uiXuiPackageValueType says which member holds it).
struct uiXuiPackageValue_s {
  uiXuiPackageValueType type = uiXuiPackageValueType::Integer;
  uint32_t word = 0;                        // Bool (0 or 1), Integer, Colour
  float number = 0.0f;                      // Float
  std::u16string text;                      // String
  std::array<float, 4> vector = {};         // Vector, Quaternion
  std::vector<uiXuiPackageProp_s> object;   // Object
  uiXuiPackageFigure_s figure;              // Figure
};

// A property an object sets: its name (the class tables' name) and its value, or its values in order when the
// property is indexed (a gradient's stops).
struct uiXuiPackageProp_s {
  std::u16string name;
  bool indexed = false;
  std::vector<uiXuiPackageValue_s> values;
};

// A named frame of a timeline: its name, frame, command and the name of the frame a goto goes to.
struct uiXuiPackageNamedFrame_s {
  std::u16string name;
  uint32_t frame = 0;
  uint32_t command = 0;
  std::u16string target;
};

// A keyframe of a sub timeline: its frame, interpolation, three ease bytes and a value per animated property that is
// not an object or a figure (XUI keeps none for those), in the sub timeline's path order.
struct uiXuiPackageKeyFrame_s {
  uint32_t frame = 0;
  uint32_t interpolation = 0;
  std::array<uint8_t, 3> ease = {};
  std::vector<uiXuiPackageValue_s> values;
};

// A child's animation: the child by its Id, the property paths it animates ("Position", "Fill.FillColor",
// "StopColor[1]") and its keyframes.
struct uiXuiPackageSubTimeline_s {
  std::u16string target;
  std::vector<std::u16string> props;
  std::vector<uiXuiPackageKeyFrame_s> keys;
};

struct uiXuiPackageTimeline_s {
  std::vector<uiXuiPackageNamedFrame_s> namedFrames;
  std::vector<uiXuiPackageSubTimeline_s> subTimelines;
};

// An object of a .xur's tree: its class, the properties it sets, its children and its timeline (when hasTimeline).
struct uiXuiPackageNode_s {
  std::u16string className;
  std::vector<uiXuiPackageProp_s> props;
  std::vector<uiXuiPackageNode_s> children;
  bool hasTimeline = false;
  uiXuiPackageTimeline_s timeline;

  // The property of that name, null when the object does not set it.
  const uiXuiPackageProp_s* Find(std::u16string_view name) const {
    for (const uiXuiPackageProp_s& prop : props) {
      if (prop.name == name) return &prop;
    }
    return nullptr;
  }
};

// uiXuiPackageXur_s: a .xur file of a package, its name (aid_xuiscene_<...>.xur, aid_xuiskin_<...>.xur) and its tree,
// rooted in the file's canvas.
struct uiXuiPackageXur_s {
  std::u16string file;
  uiXuiPackageNode_s root;
};

// uiXuiPackageData_s: an open XUI package (aid_xuipackage_<name>, installed as content/xuipackage/<name>.json), the data
// assetManOpen gives for it and meCachePackage keeps as the package's data: its files' trees. On the console it was an
// XUIZ archive of XUIB files, which XUI decoded each time a scene or the skin was made from it; the xuipackage loader
// (assets/loaders/xuipackage.cpp) fills this from the installed json, and the UI runtime makes its scenes and
// visuals from the trees.
struct uiXuiPackageData_s {
  std::vector<uiXuiPackageXur_s> files;

  // The file of that name (compared without case, as XUI compared paths), null when the package lacks it.
  const uiXuiPackageXur_s* Find(std::u16string_view name) const {
    for (const uiXuiPackageXur_s& file : files) {
      if (file.file.size() != name.size()) continue;
      bool same = true;
      for (size_t i = 0; i < name.size() && same; ++i) {
        const char16_t a = file.file[i] >= u'A' && file.file[i] <= u'Z' ? char16_t(file.file[i] + 32) : file.file[i];
        const char16_t b = name[i] >= u'A' && name[i] <= u'Z' ? char16_t(name[i] + 32) : name[i];
        same = a == b;
      }
      if (same) return &file;
    }
    return nullptr;
  }
};

// The start of an XUI package's data (the XUIB file the asset holds): the reader takes the data's size from it.
struct uiXuiResourceHeader_s {
  uint32_t magic;    // +0x00 "XUIB"
  uint32_t version;  // +0x04
  uint32_t size;     // +0x08 the file's bytes
};

// ---------------------------------------------------------------------------------------------------------------------
// The assetMan:// resource transport
// ---------------------------------------------------------------------------------------------------------------------

struct uiXuiResourceManager_s;
struct uiXuiResourceReader_s;

// The vtable of the resource manager (vtbl_XuiResourceManager 0x8212987C), built on first use
// (XuiResourceManagerGetFuncs).
using uiXuiResourceManagerAddRefFunc = void (*)(uiXuiResourceManager_s* self);
using uiXuiResourceManagerReleaseFunc = uint32_t (*)(uiXuiResourceManager_s* self);
using uiXuiResourceManagerGetNameFunc = const char16_t* (*)(uiXuiResourceManager_s* self);
using uiXuiResourceManagerResultFunc = int32_t (*)(uiXuiResourceManager_s* self);
using uiXuiResourceManagerOpenFunc = int32_t (*)(uiXuiResourceManager_s* self, const char16_t* name, uiXuiResourceReader_s** outReader);
struct uiXuiResourceManagerFuncs_s {
  Fn<uiXuiResourceManagerAddRefFunc> addRef;               // +0x00
  Fn<uiXuiResourceManagerReleaseFunc> release;             // +0x04
  Fn<uiXuiResourceManagerGetNameFunc> getName;             // +0x08
  Fn<uiXuiResourceManagerResultFunc> slot0C;               // +0x0C ReturnOne
  Fn<uiXuiResourceManagerResultFunc> init;                 // +0x10
  Fn<uiXuiResourceManagerOpenFunc> open;                   // +0x14
  Fn<uiXuiResourceManagerResultFunc> getFileAttributes;    // +0x18
};

// XuiResourceManager (8 bytes): the transport the UI opens "assetMan://aid_..." urls through. Made by the xui system's
// start (ui_xui_system_wrapper) with its vtable set and registered with the UI.
struct uiXuiResourceManager_s {
  Ptr<const uiXuiResourceManagerFuncs_s> vtable;  // +0x00
  uint32_t refs;                                  // +0x04
};

// The vtable of the resource reader (vtbl_XuiResourceReader 0x82129898), built on first use (XuiResourceReaderGetFuncs).
using uiXuiResourceReaderAddRefFunc = void (*)(uiXuiResourceReader_s* self);
using uiXuiResourceReaderCountFunc = uint32_t (*)(uiXuiResourceReader_s* self);
using uiXuiResourceReaderGetManagerFunc = uiXuiResourceManager_s* (*)(uiXuiResourceReader_s* self);
using uiXuiResourceReaderSetManagerFunc = int32_t (*)(uiXuiResourceReader_s* self, uiXuiResourceManager_s* manager);
using uiXuiResourceReaderReadFunc = int32_t (*)(uiXuiResourceReader_s* self, void* dst, uint32_t size, uint32_t* outRead);
using uiXuiResourceReaderSeekFunc = int32_t (*)(uiXuiResourceReader_s* self, uint32_t origin, uint32_t offset);
using uiXuiResourceReaderGetBufferFunc = int32_t (*)(uiXuiResourceReader_s* self, void** outBuffer);
using uiXuiResourceReaderResultFunc = int32_t (*)(uiXuiResourceReader_s* self);
using uiXuiResourceReaderDeletingDestructorFunc = uiXuiResourceReader_s* (*)(uiXuiResourceReader_s* self, uint32_t flags);
struct uiXuiResourceReaderFuncs_s {
  Fn<uiXuiResourceReaderAddRefFunc> addRef;                          // +0x00
  Fn<uiXuiResourceReaderCountFunc> release;                          // +0x04
  Fn<uiXuiResourceReaderGetManagerFunc> getManager;                  // +0x08
  Fn<uiXuiResourceReaderSetManagerFunc> setManager;                  // +0x0C
  Fn<uiXuiResourceReaderCountFunc> getTotalBytes;                    // +0x10
  Fn<uiXuiResourceReaderCountFunc> getRemainingBytes;                // +0x14
  Fn<uiXuiResourceReaderReadFunc> read;                              // +0x18
  Fn<uiXuiResourceReaderSeekFunc> seek;                              // +0x1C
  Fn<uiXuiResourceReaderGetBufferFunc> getBuffer;                    // +0x20
  Fn<uiXuiResourceReaderResultFunc> releaseBuffer;                   // +0x24
  Fn<uiXuiResourceReaderResultFunc> slot28;                          // +0x28 rex_Null
  Fn<uiXuiResourceReaderDeletingDestructorFunc> deletingDestructor;  // +0x2C
};

// XuiResourceReader (152 bytes): one asset's data read by the UI, the asset kept open until the buffer is let go.
inline constexpr uint32_t kXuiResourceNameSize = 128;
struct uiXuiResourceReader_s {
  Ptr<const uiXuiResourceReaderFuncs_s> vtable;  // +0x00
  Ptr<uiXuiResourceManager_s> manager;           // +0x04 the manager it came from, AddRef'd
  uint32_t refs;                                 // +0x08
  Ptr<uint8_t> data;                             // +0x0C the open asset's data, null once released
  uint32_t totalBytes;                           // +0x10
  uint32_t position;                             // +0x14 the read position
  char name[kXuiResourceNameSize];               // +0x18 the asset's name
};

// ---------------------------------------------------------------------------------------------------------------------
// The shared video's callback block
// ---------------------------------------------------------------------------------------------------------------------

// What the shared video gives its movie player's frame and status callbacks as their context (CommonSharedVideo +468,
// 20 bytes). Stage 1's shared video file names +4, +8 and +12 the draw target, draw callback and draw argument and +16
// the frame; the handle manager file names +16 a timer flag. The shared video file's names are used here, as it sets
// them all and the frame callback counts +16.
using uiSharedVideoStopFunc = void (*)(void* context);
struct uiSharedVideo_s {
  Ptr<uiXuiHandle> owner;                  // +0x00 the video element's handle (CommonSharedVideo +460)
  Ptr<movie::moviePlayerWmv_s> player;     // +0x04 the movie player: +0 a timer is wanted, +4 playing, +12 its XMV player
  Fn<uiSharedVideoStopFunc> drawCallback;  // +0x08 called with the argument when a playing video ends
  Ptr<void> drawArgument;                  // +0x0C
  uint32_t frame;                          // +0x10 frames played
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(uiXuiResourceHeader_s) == 12);
static_assert(sizeof(uiXuiResourceManagerFuncs_s) == 28 && sizeof(uiXuiResourceManager_s) == 8);
static_assert(sizeof(uiXuiResourceReaderFuncs_s) == 48 && sizeof(uiXuiResourceReader_s) == 152);
static_assert(offsetof(uiXuiResourceReader_s, data) == 0x0C && offsetof(uiXuiResourceReader_s, name) == 0x18);
static_assert(sizeof(uiSharedVideo_s) == 20 && offsetof(uiSharedVideo_s, frame) == 0x10);
#endif

}  // namespace detip::native::ui
