// The aidlist loader: a list of assets (aid_aidlist_*), installed as content/aidlist/<name>.csv by the installer's
// aidlist converter (install/converters/aidlist.cpp, docs/native_install.md 10.4), given to the game as the
// native record asset::assetList_s (game/asset/asset_list_types.h): the listed assets in order, each its aid and its
// name. The game reads the items through assetListGetNextAid (game/asset/asset_list.cpp), PipIndex in the character
// alert, PickFromList in game/game_event/game_event_send.cpp and supportPinataPhoto_meGetPipsAsset.
//
// The csv's column "item" names each listed asset, a row per item: its asset name, looked up in the install's index for
// its aid, or 16 hex digits for an aid no asset of the index has. An empty item is the list's end (the zero aid that
// ended a list on the console); one list, aid_aidlist_pinata_pip_animalill_reason, has none and ends with its rows.
// Nothing may follow the end. The other columns (asset, aid, entry) are for people.

#include <format>
#include <string>
#include <string_view>
#include <utility>

#include "assets/asset_csv.h"
#include "assets/loaders/loader.h"
#include "assets/loaders/loader_records.h"
#include "game/asset/asset_list_types.h"

namespace detip::native::assets {

namespace {

bool Load(const LoadRequest& request, Loaded& out, std::string* problem) {
  CsvTable csv;
  if (!csv.Load(request.file, problem)) {
    return false;
  }
  records::Sheet sheet(csv, request.file, "an aid list");
  const int32_t item = sheet.Need("item");
  if (!sheet.Complete(problem)) {
    return false;
  }

  asset::assetList_s list;
  size_t end = sheet.Rows();
  for (size_t row = 0; row < sheet.Rows(); ++row) {
    const std::string_view name = sheet.Text(row, item);
    if (end < row) {
      if (!name.empty()) {
        sheet.Refuse(std::format("row {} names \"{}\" after the list's end (the empty item of row {})", row + 1, name, end + 1));
      }
      continue;
    }
    if (name.empty()) {
      end = row;
      continue;
    }
    asset::assetListItem_s& entry = list.items.emplace_back();
    sheet.Aid(row, item, request.index, entry.aid, false);
    entry.name = name;
  }
  const uint32_t bytes = static_cast<uint32_t>(sizeof(list)) + records::BytesOf(list.items);
  return sheet.Give(std::move(list), bytes, out, problem);
}

}  // namespace

extern const Loader kLoaderAidlist;
const Loader kLoaderAidlist{
    .type = "aidlist",
    .load = Load,
    .reusable = true,  // docs/native_assets.md, Implementation: the audit
};

}  // namespace detip::native::assets
