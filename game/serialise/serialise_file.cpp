// serialise_file, native: the save file formats (XML and BIN), each a table of functions registered by file type.
//
// The retail build registers both (serialiseManagerConstruct) and never reads the table: a save is the tree's memory
// (serialise_savedata.h). The formats are native all the same, so a tree can be written and read as either.

#include "game/serialise/serialise.h"
#include "core/native.h"

namespace detip::native::serialise {

namespace {

inline constexpr uint32_t kFileFormats = 2;  // serialiseFileType_e: XML, BIN

// serialiseFileWorkspace_s, a file static at 0x83DBD388.
struct serialiseFileWorkspace_s {
  uint32_t initialised;
  serialiseFileVirtualFuncs_s virtualFuncs[kFileFormats];  // by file type
};

serialiseFileWorkspace_s& FileWorkspace() {
  static serialiseFileWorkspace_s workspace{};
  return workspace;
}

}  // namespace

// The formats' close function: the guest's shared empty function (nullsub_1, 0x8249E9D0), which leaves the reader
// allocated. Native only, unmarked.
void serialiseFileNoClose([[maybe_unused]] serialiseFile_s* file) {
}

// serialiseFileRegisterFormat(funcs): registers a format's functions under its file type. The first registration
// clears the table. The guest indexes the table by the type unchecked; natively a type past the table is not kept.
void serialiseFileRegisterFormat(const serialiseFileVirtualFuncs_s* funcs) {
  serialiseFileWorkspace_s& workspace = FileWorkspace();
  if (workspace.initialised == 0) {
    for (serialiseFileVirtualFuncs_s& entry : workspace.virtualFuncs) {
      entry = serialiseFileVirtualFuncs_s{};
    }
    workspace.initialised = 1;
  }
  const uint32_t fileType = funcs->fileType;
  if (fileType >= kFileFormats) {
    return;
  }
  serialiseFileVirtualFuncs_s& entry = workspace.virtualFuncs[fileType];
  entry.prepareReadFn = funcs->prepareReadFn;
  entry.readFn = funcs->readFn;
  entry.writeFn = funcs->writeFn;
  entry.closeFn = funcs->closeFn;
  entry.fileType = fileType;
}
DETIP_NATIVE(sub_8227E120, serialiseFileRegisterFormat);

// The functions registered for a file type, null before any registration or for a type past the table (native only:
// nothing in the guest reads the table).
const serialiseFileVirtualFuncs_s* serialiseFileGetFormat(uint32_t fileType) {
  const serialiseFileWorkspace_s& workspace = FileWorkspace();
  if (workspace.initialised == 0 || fileType >= kFileFormats) {
    return nullptr;
  }
  return &workspace.virtualFuncs[fileType];
}

}  // namespace detip::native::serialise
