#include "game/tags/home_sites.h"

#include <format>

#include "game/support/support_pinata_msg.h"
#include "game/tags/tags.h"

namespace detip::native::tags {

namespace {

constexpr int32_t kSiteLessHome = 951;  // HouseBlock_worm 1585, Home_worm 634

// The key with one class's prefix in place of another's, empty when it has not the first.
std::string WithPrefix(std::string_view key, std::string_view from, std::string_view to) {
  const size_t name = key.find(':') + 1;
  if (!key.substr(name).starts_with(from)) {
    return {};
  }
  return std::format("{}{}{}", key.substr(0, name), to, key.substr(name + from.size()));
}

}  // namespace

int32_t HomeOfSite(int32_t site) {
  if (site < kFirstModTag) {
    return site - kSiteLessHome;
  }
  return Find(WithPrefix(Info(site).key, kSitePrefix, kHomePrefix));
}

int32_t SiteOfHome(int32_t home) {
  if (home >= kFirstModTag) {
    return Find(WithPrefix(Info(home).key, kHomePrefix, kSitePrefix));
  }
  const bool isHome = std::string_view(support::supportPinataTagName(home)).starts_with(kHomePrefix);
  return isHome ? home + kSiteLessHome : kNoTag;
}

std::string SiteNameOf(std::string_view homeName) {
  return WithPrefix(homeName, kHomePrefix, kSitePrefix);
}

}  // namespace detip::native::tags
