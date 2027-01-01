#pragma once

// The two tags of a pinata's home (docs/native_fabric_items.md 10): the building site Willy Builder sells ("HouseBlock_worm")
// and the home that comes out of it ("Home_worm"). The game's own two classes have their names in the same order, so one is a
// number away from the other. A mod's pair has the same name in the same mod.

#include <cstdint>
#include <string>
#include <string_view>

namespace detip::native::tags {

inline constexpr std::string_view kHomePrefix = "Home_";
inline constexpr std::string_view kSitePrefix = "HouseBlock_";

// The home a site becomes. For a tag of the game its number alone, whatever the tag is; for a mod's kNoTag when there is none.
int32_t HomeOfSite(int32_t site);
// The site a home is built from; kNoTag for a tag that is no home of the game with a site's name, or of a mod with a site.
int32_t SiteOfHome(int32_t home);

// The name of a site by its home's ("HouseBlock_lamp" for "Home_lamp"), empty for a name that is no home's.
std::string SiteNameOf(std::string_view homeName);

}  // namespace detip::native::tags
