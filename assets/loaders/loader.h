#pragma once

// The asset loaders: one per installed asset type, each turning the installed file (dds, glb, json, csv, wav) into the
// native data the game's modules read through assetManOpen (the record structs "a loader fills from json", the native
// dbTexture_s, dbModel_s and the rest). The asset service (asset_service.cpp) finds an asset's row in the index, picks
// the loader registered for its type and keeps what it built until the asset is closed.
//
// Adding a type (docs/native_install.md, Adding an asset type) is one file here, <type>.cpp, where <type> is exactly the
// type column of the install's index.csv (texture.cpp, misc.cpp, loctext.cpp), defining that type's Loader, and one
// line in the registry (loaders.cpp). One type per file: the tracker counts a type as loading when its file exists. A
// loader shared by several types lives in one of them (or a helper header beside them), and every other type still gets
// its own small file defining a Loader that points at the shared functions. A loader never converts: everything it
// reads is already in its installed form, made by the installer's converter of the same type.

#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "assets/asset_content.h"
#include "assets/asset_made.h"
#include "core/native_alloc.h"
#include "game/asset/asset_pending.h"

namespace detip::native::assets {

struct IndexRow;
class Index;

// What a loader is asked for: the asset's index row and its installed file, and the install's index for data that
// names other assets (an aid given by the asset's name). A loader reads its file with Read and any other installed file
// it needs with ContentRead (asset_content.h), never from the disk itself, so the cache can keep the bytes.
struct LoadRequest {
  const IndexRow& row;
  const std::filesystem::path& file;  // the content root joined with row.file
  const Index& index;

  // The installed file's bytes; empty with *problem set when it cannot be read.
  ContentBytes Read(std::string* problem) const { return ContentRead(file, problem); }
};

// Lists the blocks a built asset is made of (Loaded::blocks).
using BlockList = void (*)(const void* data, std::vector<std::span<const uint8_t>>& out);

// What a loader built. The asset system hands `data` to the game (assetManOpen gives it back) and records the two
// sizes; the service frees it when the asset is closed.
struct Loaded {
  Kind_e kind = kKindNone;
  void* data = nullptr;
  uint32_t dataSize = 0;  // the bytes the game counts as the asset's CPU data (the guest's .data block)
  uint32_t gpuSize = 0;   // the bytes it counts as GPU data (the guest's .gpu block), 0 for none
  // Frees data and whatever hangs off it; null when data is one block from Allocate (core/native_alloc.h).
  void (*release)(void* data) = nullptr;
  // Appends the blocks data is made of (data's own and every one hanging off it), for the check that a built
  // asset kept by the cache comes back to the game as it was built (docs/native_assets.md 3.5). Null with a null release
  // means data's one block (OneBlock); null otherwise means the blocks are not known, and the asset is never kept.
  BlockList blocks = nullptr;
};

// Loaded::blocks of data that is one block from Allocate (core/native_alloc.h): the whole block.
inline void OneBlock(const void* data, std::vector<std::span<const uint8_t>>& out) {
  out.emplace_back(static_cast<const uint8_t*>(data), AllocationSize(data));
}

// One asset of a language's texts.
struct LoadedText {
  std::string name;  // the asset's aid name, "aid_loctext_..."
  Loaded loaded;
};

// What a texts loader is asked for: a language's texts, installed as content/texts/<language>.csv.
struct TextsRequest {
  std::string_view language;
  const std::filesystem::path& file;
  std::span<const MadeText> made = {};  // the text assets to add or change, in this order (asset_made.h)
};

struct Loader {
  // The asset type it loads: index.csv's type column ("texture", "misc").
  std::string_view type;
  // One asset. False with *problem set when the installed file cannot be read or does not hold what it should.
  bool (*load)(const LoadRequest& request, Loaded& out, std::string* problem) = nullptr;
  // A whole language's texts (only the loctext loader has it; on the guest a .bnl bundle).
  bool (*loadTexts)(const TextsRequest& request, std::vector<LoadedText>& out, std::string* problem) = nullptr;
  // Whether a built asset of the type may be kept by the cache after its last Close and handed back at its next Open
  // (level 2, docs/native_assets.md 3.5): only once an audit found that neither the type's init and release callbacks
  // nor any other game code leave its built data changed, so it comes back exactly as a fresh build would. Its loader
  // then gives Loaded::blocks for the check (--asset-verify). The audit of each type is in docs/native_assets.md, Implementation.
  bool reusable = false;
  // For a reusable type whose init callback writes into its built data, when what it writes is small and known: puts
  // that back as the loader built it, after the game let the asset go and before the cache checks and keeps it. The
  // init writes it again at the next open. Null when the init writes nothing.
  void (*reset)(void* data) = nullptr;
};

// The registry (loaders.cpp): every loader, and the one of a type (null when no loader is registered for it).
std::span<const Loader* const> Loaders();
const Loader* FindLoader(std::string_view type);

// Frees what a loader built (its release, else Free) and clears it.
void ReleaseLoaded(Loaded& loaded);

}  // namespace detip::native::assets
