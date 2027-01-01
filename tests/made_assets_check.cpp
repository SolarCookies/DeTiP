// made_assets_check: the assets made for mods (assets/asset_made.h, docs/native_fabric.md, Made assets) in the game's own
// asset system, beside an install's. It links the game library whole with the link stubs, as mod_tags_check does.
//
// - what is refused: a name that is not one, that is taken, of a type nothing loads, and anything after CloseMade;
// - a made asset, a second name and a texture found by name, by aid and in a list, after every installed asset, and opened;
// - a model's second name with the textures inside the model;
// - texts: a new asset like an installed one, a changed line, a new line and what a language's own fill gives, found by the
//   game's lookups, in two languages; every other asset of the language as it was.
//
// Usage: made_assets_check [<install content folder>]. Exits 0 when every check holds, 1 when any fails, 77 (skipped, for
// ctest) when the folder holds no install.

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "assets/asset_made.h"
#include "assets/assets.h"
#include "game/asset/asset.h"
#include "game/asset/asset_pending.h"
#include "game/db/db_types.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/loc/loc.h"
#include "game/loc/loc_types.h"
#include "game/thread/thread.h"
#include "platform/platform.h"

namespace {

namespace fs = std::filesystem;
namespace native = detip::native;
namespace asset = native::asset;
namespace assets = native::assets;
namespace platform = native::platform;

constexpr int kSkipped = 77;
constexpr const char* kStats = "aid_statspinata_pinata_actor_animal_133";
constexpr const char* kMadeStats = "aid_statspinata_pinata_actor_animal_glowwormx1a2b3c4d";
constexpr const char* kModel = "aid_model_pinata_actor_animal_wormnew_default";
constexpr const char* kModelAgain = "aid_model_pinata_actor_animal_glowwormx1a2b3c4d_default";
constexpr const char* kPicture = "aid_texture_mod_check_0123456789abcdef";
constexpr const char* kTexts = "aid_loctext_pinata_text_actor_animal_133";
constexpr const char* kMadeTexts = "aid_loctext_pinata_text_actor_animal_glowwormx1a2b3c4d";
constexpr const char* kNewKey = "check__made_for_a_mod";

int gFailures = 0;

void Check(bool ok, const char* what) {
  if (!ok) {
    std::printf("FAILED: %s\n", what);
    ++gFailures;
  }
}

const char* NoFileName(uint32_t, const uint8_t*) { return ""; }

std::string Name(const asset::assetIdArray_s* array, uint32_t index) { return asset::assetIdArrayGetString(array, index); }

std::vector<std::string> List(const char* pattern) {
  asset::assetIdArray_s* const array = asset::assetIdArrayAllocX(16, 0);
  asset::assetDbGetList(array, pattern);
  std::vector<std::string> names;
  for (uint32_t i = 0; i < array->aidList.listSize; ++i) {
    names.push_back(Name(array, i));
  }
  asset::assetIdArrayFree(array);
  return names;
}

void Aid(const char* name, uint8_t* aid) { asset::statsCommonGetStatsAidFromTag(name, aid); }

assets::Asset_s* Open(const char* name) {
  uint8_t aid[8];
  Aid(name, aid);
  Check(asset::assetDbExists(aid) != 0, "the game's databases have it");
  char found[128];
  Check(asset::assetDbFindByHash(found, aid) != 0 && std::string_view(found) == name, "its name is found by its aid");
  int32_t error = 0;
  uint64_t number = 0;
  for (const uint8_t byte : aid) {
    number = number << 8 | byte;
  }
  assets::Asset_s* const opened = assets::Open(number, &error);
  Check(opened != nullptr && error == 0, "it opens");
  return opened;
}

void MakeAll() {
  std::string why;
  Check(assets::HasAsset(kStats) && !assets::HasAsset(kMadeStats), "only the installed one is there");
  const assets::ContentBytes base = assets::ReadAsset(kStats, &why);
  Check(static_cast<bool>(base), "an installed asset's file is read");
  const std::vector<uint8_t> file(base.Bytes().begin(), base.Bytes().end());
  Check(!assets::MakeAsset(kStats, file, &why), "a taken name is refused");
  Check(!assets::MakeAsset("aid_statspinata_Upper", file, &why), "upper case is refused");
  Check(!assets::MakeAsset("glowworm", file, &why), "a name that is no asset's is refused");
  Check(!assets::MakeAsset("aid_nosuchtype_glowworm", file, &why), "an unknown type is refused");
  Check(!assets::MakeAsset("aid_loctext_glowworm", file, &why), "a type that does not load by itself is refused");
  Check(!assets::MakeAsset("aid_statspinata_" + std::string(90, 'a'), file, &why), "a long name is refused");
  Check(assets::MakeAsset(kMadeStats, file, &why), "an asset is made");
  Check(!assets::MakeAsset(kMadeStats, file, &why), "it is not made twice");
  Check(assets::HasAsset(kMadeStats) && assets::ReadAsset(kMadeStats, &why).Size() == file.size(), "it can be read back");
  Check(assets::MakeAlias(kModelAgain, kModel, &why), "a model gets a second name");
  Check(!assets::MakeAlias("aid_model_check_none", "aid_model_no_such_model", &why), "nothing gets no second name");
  Check(!assets::MakeAlias("aid_texture_check_model", kModel, &why), "a second name of another type is refused");
  const std::vector<uint8_t> rgba(6 * 3 * 4, 200);
  Check(!assets::MakeTexture(kPicture, 6, 4, rgba, &why), "a picture with too few texels is refused");
  Check(assets::MakeTexture(kPicture, 6, 3, rgba, &why), "a texture is made");
  Check(assets::MakeTexts(kMadeTexts, kTexts, [](std::string_view language, std::vector<assets::TextLine>& lines) {
    Check(!lines.empty(), "the made texts start with the lines of the ones they are like");
    lines.front().text = "Glow " + std::string(language);
    lines.push_back({kNewKey, "caf\xC3\xA9 \xF0\x9F\x90\x9B"});
  }, &why), "texts are made");
  Check(!assets::MakeTexts(kMadeTexts, kTexts, {}, &why), "texts are not made twice");
  assets::ChangeTexts(kTexts, [](std::string_view language, std::vector<assets::TextLine>& lines) {
    if (language == "french") {
      lines.front().text = "Changed";
    }
  });
  assets::CloseMade();
  Check(!assets::MakeAsset("aid_statspinata_late", file, &why) && !assets::MakeTexts("aid_loctext_late", {}, {}, &why), "nothing is made once the game starts");
}

void CheckList() {
  const std::vector<std::string> names = List("aid_statspinata_*");
  Check(names.size() > 2 && names.back() == kMadeStats, "the made asset is after every installed one");
  Check(std::ranges::count(names, kMadeStats) == 1 && std::ranges::count(names, kStats) == 1, "each is listed once");
  const std::vector<std::string> narrow = List("aid_statspinata_pinata_actor_animal_glowwormx1a2b3c4d*");
  Check(narrow.size() == 1 && narrow.front() == kMadeStats, "a narrow pattern finds it alone");
}

void CheckOpen() {
  assets::Asset_s* const made = Open(kMadeStats);
  assets::Asset_s* const base = Open(kStats);
  if (made != nullptr && base != nullptr) {
    Check(assets::AssetGetData(made) != assets::AssetGetData(base) && assets::AssetGetDataSize(made) == assets::AssetGetDataSize(base), "it is a record of its own like the installed one");
  }
  assets::Close(made);
  assets::Close(base);
  assets::Asset_s* const model = Open(kModelAgain);
  Check(assets::AssetGetKind(model) == assets::kKindModel, "a model opens by its second name");
  assets::Close(model);
  assets::Asset_s* const picture = Open(kPicture);
  if (picture != nullptr) {
    const auto* const texture = static_cast<const native::db::dbTexture_s*>(assets::AssetGetData(picture));
    Check(texture->width == 6 && texture->height == 3 && texture->maxLOD == 3 && texture->numFrames == 1, "a made texture has its size and levels");
    Check(texture->sizeOfOneFrame == (6 * 3 + 3 * 1 + 1) * 4, "and the bytes of them all");
  }
  assets::Close(picture);
}

// A language's lines: those of a text asset, or null.
const native::loc::locText_s* TextsOf(const assets::Bundle_s* bundle, std::string_view name) {
  for (uint32_t i = 1; i <= assets::BundleGetNumAssets(bundle); ++i) {
    if (assets::BundleGetAssetName(bundle, i) == name) {
      return static_cast<const native::loc::locText_s*>(assets::BundleGetAssetData(bundle, i));
    }
  }
  return nullptr;
}

std::u16string Line(const native::loc::locText_s* texts, const std::string& key) {
  const char16_t* text = u"";
  native::loc::locStringGetString(texts, native::loc::locTextGetTagId(texts, key.c_str()), &text);
  return text;
}

// The text assets' names, which the databases know beside the languages' lines.
void CheckTextNames() {
  uint8_t aid[8];
  Aid(kMadeTexts, aid);
  char found[128];
  Check(asset::assetDbFindByHash(found, aid) != 0 && std::string_view(found) == kMadeTexts, "a made text asset's name is found by its aid");
}

void CheckTexts(const char* bundlePath, std::u16string_view first, bool changed) {
  int32_t error = 0;
  assets::Bundle_s* const bundle = assets::TextsOpen(bundlePath, &error);
  const native::loc::locText_s* const base = TextsOf(bundle, kTexts);
  const native::loc::locText_s* const made = TextsOf(bundle, kMadeTexts);
  Check(base != nullptr && made != nullptr, "both text assets are in the language");
  if (base != nullptr && made != nullptr) {
    Check(made->lines.size() == base->lines.size() + 1, "the made one has a line more");
    Check(Line(made, kNewKey) == u"caf\u00E9 \U0001F41B", "the new line is found by its key");
    uint32_t apart = 0;
    for (const native::loc::locTextLine_s& line : base->lines) {
      const std::u16string text = Line(made, line.key);
      apart += text != line.text ? 1 : 0;
      Check(text == line.text || text == first || line.text == u"Changed", "every other line is the installed one's");
      Check(Line(base, line.key) == line.text, "every line is found by its key");
    }
    Check(apart == 1, "one line differs");
    Check(std::ranges::any_of(base->lines, [](const auto& line) { return line.text == u"Changed"; }) == changed, "the installed one is changed in one language only");
  }
  assets::BundleClose(bundle);
}

}  // namespace

int main(int argc, char** argv) {
  const fs::path content = argc > 1 ? fs::path(argv[1]) : fs::path();
  if (content.empty() || !fs::exists(content / "index.csv")) {
    std::printf("made_assets_check: skipped (no install in %s)\n", content.string().c_str());
    return kSkipped;
  }
  platform::PlatformOptions options;
  options.files.contentRoot = content;
  options.files.saveRoot = fs::absolute(argv[0]).parent_path() / "made_assets_check_saves";  // never the player's
  options.openAudio = false;
  options.logFile = fs::absolute(argv[0]).parent_path() / "made_assets_check.log";
  if (!platform::Init(options)) {
    return 1;
  }
  assets::ServiceOptions service;
  service.content = platform::ContentRoot();
  service.missing = assets::MissingAssets::kReport;
  assets::ServiceInit(service);
  MakeAll();

  platform::SetCurrentThreadSlot(0);
  native::thread::threadMsgInit();
  native::gl::glMemInit();
  asset::assetDbGetAssetMemory();
  asset::assetSectionInit();
  asset::assetDbDebugAdd("packed\\", 0, NoFileName, 0, 0, 0, 1);
  CheckList();
  CheckOpen();
  CheckTextNames();
  CheckTexts("GAME:\\beta\\bundles\\englishus.bnl", u"Glow englishus", false);
  CheckTexts("GAME:\\beta\\bundles\\french.bnl", u"Glow french", true);

  assets::ServiceShutdown();
  platform::LogCloseFile();
  platform::Shutdown();
  if (gFailures != 0) {
    std::printf("made_assets_check: %d checks failed\n", gFailures);
    return 1;
  }
  std::printf("made_assets_check: every check holds\n");
  return 0;
}
