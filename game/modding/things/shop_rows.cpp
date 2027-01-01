#include "game/modding/things/shop_rows.h"

#include <algorithm>
#include <iterator>

namespace detip::native::modding::things {

namespace {

std::vector<ShopRow> gRows;

bool IsReached(const ShopRow& row, uint32_t level) {
  return row.level <= 0 || static_cast<uint32_t>(row.level) <= level;
}

}  // namespace

void AddShopRow(const ShopRow& row) {
  gRows.push_back(row);
}

bool HasShopRows() {
  return !gRows.empty();
}

std::vector<ShopRow> ShopRowsAt(uint32_t level) {
  std::vector<ShopRow> reached;
  std::ranges::copy_if(gRows, std::back_inserter(reached), [level](const ShopRow& row) { return IsReached(row, level); });
  return reached;
}

bool IsSoldAt(int32_t tag, uint32_t level) {
  return std::ranges::any_of(gRows, [&](const ShopRow& row) { return row.tag == tag && IsReached(row, level); });
}

}  // namespace detip::native::modding::things
