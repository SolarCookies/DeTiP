// loc_string, native: the bundles' path, and the lookups in an open loctext asset (locText_s, loc_types.h): a key to
// its string id through the collision table, and a string id to its text.

#include "game/loc/loc.h"

#include <algorithm>
#include <string_view>

#include "game/loc/loc_pending.h"
#include "core/native.h"

namespace detip::native::loc {

namespace {

constexpr uint32_t kRootSize = 256;
constexpr const char* kGameRoot = "GAME:\\beta\\";
constexpr const char* kBundles = "bundles";
constexpr const char* kBundleFormat = "%s%s\\%s.bnl";

// What a missing id gives: the empty string at 0x820EBE98.
constexpr char16_t kMissingString[] = u"";

// The shared buffer locMainGetBundlesPath writes the path into (the guest's 2048 bytes at 0x83E9ECB0).
constexpr uint32_t kPathBufferSize = 2048;
char g_pathBuffer[kPathBufferSize];

}  // namespace

// locMainGetBundlesPath(): "GAME:\beta\bundles\<language>.bnl", in a shared buffer it returns.
char* locMainGetBundlesPath() {
  char root[kRootSize];
  libcmt::strncpy_s(root, kRootSize, kGameRoot, kRootSize - 1);
  libcmt::sprintf_s(g_pathBuffer, kPathBufferSize, kBundleFormat, root, kBundles, locMainGetWorkspace().languagePrefix);
  return g_pathBuffer;
}
DETIP_NATIVE(sub_82240ED8, locMainGetBundlesPath);

// locStringGetString(text, uId, string): the line of the asset with the id; *string becomes its text, or the missing
// string. Returns whether it was found. A null asset finds nothing.
//
// On the console the first argument was the asset's string blob (its header, its 6 byte entries sorted by id, its
// UTF-16 strings and a flag that blocked lookups, which its one caller always cleared), binary searched by byte
// offsets. The lines are sorted by id with each id once (the loader refuses an asset with an id twice), so a binary
// search over them finds exactly the ids that search found.
int32_t locStringGetString(const locText_s* text, uint32_t uId, const char16_t** string) {
  if (text != nullptr) {
    const auto found = std::lower_bound(text->lines.begin(), text->lines.end(), uId, [](const locTextLine_s& line, uint32_t id) { return line.id < id; });
    if (found != text->lines.end() && found->id == uId) {
      *string = found->text.c_str();
      return 1;
    }
  }
  *string = kMissingString;
  return 0;
}
DETIP_NATIVE(sub_82240F48, locStringGetString);

// locTextGetTagId(text, tag): the string id a key names in the asset: the id of the collision table's entry with the
// key's hash and the key, else the key's hash. Native only: the first half of locTextGetText (marker_avatar.cpp, where
// the source file map puts it), here so the lookup by key is the loc module's and a check can link it alone. A null
// asset has no collision table.
uint32_t locTextGetTagId(const locText_s* text, const char* tag) {
  const uint16_t hash = locTextKeyHash(tag);
  if (text != nullptr) {
    for (const locTextTag_s& entry : text->tags) {
      if (entry.hash == hash && entry.name == tag) {
        return entry.id;
      }
    }
  }
  return hash;
}

}  // namespace detip::native::loc
