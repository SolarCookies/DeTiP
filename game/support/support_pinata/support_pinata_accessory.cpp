// support_pinata_accessory, native: which accessories suit which pinata, where an accessory may be worn, and the model
// an accessory shows on a given animal.

#include <cstdint>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/modding/accessories/species_accessories.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_animal_support.h"
#include "game/support/support_pinata_msg.h"

namespace detip::native::support {

using namespace pinata_animal;

namespace {

constexpr const char* kDefaultModelFormat = "aid_accessorymodel_pinata_default_%s";        // 0x8213CD74
constexpr const char* kAnimalModelFormat = "aid_accessorymodel_pinata_avatar_animal_%s_%s";  // 0x8213CD9C

constexpr int32_t kSpeciesDefault = 1;  // the species of an animal with no models of its own
constexpr int32_t kTagClassAnimal = 0;

// The accessory position table (0x82BA66A8): 95 entries of an accessory tag and the three positions it may not be worn
// in.
struct AccessoryPositions {
  int32_t tag;
  int32_t excluded[3];
};

constexpr AccessoryPositions kPositionTable[] = {
    {3, {1978, 1987, 1963}},    {5, {1910, 1984, 1927}},    {6, {2028, 1929, 1980}},    {7, {2047, 1926, 1964}},
    {8, {1928, 2042, 1952}},    {9, {2034, 1985, 1952}},    {11, {1980, 2039, 1943}},   {13, {1948, 1987, 1971}},
    {15, {2070, 1914, 1938}},   {16, {1913, 1980, 1906}},   {17, {1933, 1955, 2019}},   {18, {2046, 1982, 1960}},
    {19, {1963, 1978, 1957}},   {20, {2035, 2078, 2000}},   {21, {1979, 1949, 2008}},   {22, {2069, 2059, 1906}},
    {23, {2043, 2058, 1938}},   {24, {1932, 1909, 1960}},   {25, {1919, 1927, 1959}},   {26, {2056, 1951, 2046}},
    {27, {1983, 2003, 1974}},   {28, {2027, 1991, 2071}},   {30, {2031, 2055, 1907}},   {33, {1947, 1995, 2081}},
    {34, {2033, 1976, 1985}},   {36, {1955, 1962, 2038}},   {38, {1934, 2075, 2076}},   {39, {1969, 2060, 2046}},
    {40, {1916, 1996, 2002}},   {42, {1984, 1988, 1959}},   {43, {2064, 1915, 1932}},   {44, {1950, 1922, 1971}},
    {45, {1953, 2040, 1912}},   {52, {1990, 2012, 2019}},   {53, {2054, 2029, 2063}},   {54, {2052, 1918, 1928}},
    {10, {1973, 2053, 1930}},   {12, {1973, 2053, 1930}},   {14, {1973, 2053, 1930}},   {55, {1973, 2053, 1930}},
    {83, {1973, 2053, 1930}},   {93, {1973, 2053, 1930}},   {95, {1973, 2053, 1930}},   {100, {1973, 2053, 1930}},
    {131, {1973, 2053, 1930}},  {137, {1973, 2053, 1930}},  {58, {1945, 2049, 2063}},   {59, {2005, 1992, 1980}},
    {60, {1944, 2079, 2024}},   {61, {2030, 1939, 1996}},   {62, {1927, 2073, 1936}},   {63, {2004, 2074, 2055}},
    {65, {2057, 2083, 2045}},   {69, {2066, 1937, 2048}},   {73, {2065, 2050, 2021}},   {75, {1978, 2043, 1934}},
    {77, {2085, 2016, 1916}},   {78, {1905, 1957, 2006}},   {79, {2047, 1994, 1952}},   {80, {2006, 2023, 1936}},
    {81, {2038, 2018, 2075}},   {84, {1958, 1983, 1980}},   {85, {2036, 2024, 1963}},   {86, {2070, 2033, 2027}},
    {87, {2028, 2068, 1980}},   {88, {1915, 1925, 1987}},   {89, {2010, 2024, 2035}},   {90, {1982, 2077, 2050}},
    {91, {2025, 1948, 1949}},   {92, {1956, 1976, 1945}},   {94, {1965, 1979, 1973}},   {96, {1951, 1969, 1961}},
    {97, {1931, 1997, 2051}},   {101, {2082, 1980, 1959}},  {103, {1955, 1946, 1984}},  {108, {2061, 1912, 2000}},
    {109, {2080, 1963, 1906}},  {111, {2062, 2015, 2083}},  {112, {1992, 1943, 2050}},  {113, {2027, 2012, 2056}},
    {114, {1963, 2032, 2021}},  {119, {2030, 1953, 1941}},  {121, {1917, 1928, 2052}},  {123, {2031, 1949, 2017}},
    {126, {1985, 1993, 1952}},  {129, {1941, 1958, 1957}},  {130, {2005, 2037, 1971}},  {132, {2035, 1995, 2075}},
    {133, {1930, 2006, 1906}},  {134, {2085, 1950, 1916}},  {135, {2045, 2054, 2022}},  {136, {1944, 1953, 1991}},
    {138, {2057, 2067, 1964}},  {140, {2053, 1986, 1949}},  {159, {2081, 1927, 1965}},
};

}  // namespace

// supportPinataAccessoryDoesAccessoryMatchActor(actorTag, accessoryTag, checkUsable): nonzero when the accessory has a
// model made for the actor's animal (aid_accessorymodel_pinata_avatar_animal_<species>_<accessory>, or the default
// model for animals without their own). Only animals match; with checkUsable the accessory must also be usable.
uint32_t supportPinataAccessoryDoesAccessoryMatchActor(int32_t actorTag, int32_t accessoryTag, uint32_t checkUsable) {
  char name[entity::kAidTextSize];
  if (checkUsable != 0 && supportPinataTagIsUsable(accessoryTag) == 0) {
    return 0;
  }
  stats::statsManagerUnit_s* unit = StatsOpen(accessoryTag);
  if (unit == nullptr) {
    return 0;
  }
  uint32_t result = 0;
  const stats::statsCommon_s* stats = unit->common;
  if (stats != nullptr && supportPinataTagClassify(actorTag) == kTagClassAnimal) {
    const int32_t species = supportPinataAnimalGetBaseTag(actorTag);
    if (species == kSpeciesDefault) {
      asset::assetIdPrintf(name, kDefaultModelFormat, stats->name);
    } else {
      const char* speciesName = supportPinataTagGetResourceName(modding::accessories::WornBySpecies(species));
      asset::assetIdPrintf(name, kAnimalModelFormat, speciesName, stats->name);
    }
    uint8_t aid[kAidBytes];
    asset::statsCommonGetStatsAidFromTag(name, aid);
    result = asset::assetDbExists(aid) != 0 ? 1u : 0u;
  }
  StatsClose(unit);
  return result;
}
DETIP_NATIVE(sub_8254CA30, supportPinataAccessoryDoesAccessoryMatchActor);

// supportPinataAccessoryGetAccessoryPos(tag, pos): 0 when the position table lists pos among the positions the
// accessory may not take, 1 otherwise.
uint32_t supportPinataAccessoryGetAccessoryPos(int32_t tag, int32_t pos) {
  for (const AccessoryPositions& entry : kPositionTable) {
    if (entry.tag != tag) {
      continue;
    }
    for (const int32_t excluded : entry.excluded) {
      if (excluded == pos) {
        return 0;
      }
    }
  }
  return 1;
}
DETIP_NATIVE(sub_8254CB30, supportPinataAccessoryGetAccessoryPos);

// supportPinataAccessoryGetModelAid(name, accessoryTag, actorTag): the name of the accessory's model on the actor's
// species written to name; returns what statsAvatarAccessoryGetModelAid does. Retail quirk: the stats unit is used and
// closed without a null check.
int32_t supportPinataAccessoryGetModelAid(char* name, int32_t accessoryTag, int32_t actorTag) {
  const int32_t species = supportPinataAnimalGetBaseTag(actorTag);
  stats::statsManagerUnit_s* unit = StatsOpen(accessoryTag);
  const int32_t result = stats::statsAvatarAccessoryGetModelAid(stats::StatsAs<stats::statsAvatarAccessory_s>(StatsData(unit)), species, name);
  StatsClose(unit);
  return result;
}
DETIP_NATIVE(sub_8254CB90, supportPinataAccessoryGetModelAid);

// supportPinataAccessoryCreateModelFromDbModel(model, accessoryTag, actorTag): the accessory's model for the actor's
// species made from the database into model; returns what glModelMakeFromDbModel does. The stats unit is closed
// without a null check, as in supportPinataAccessoryGetModelAid.
model::modelInst_s* supportPinataAccessoryCreateModelFromDbModel(db::dbModel_s* model, int32_t accessoryTag, int32_t actorTag) {
  char name[entity::kAidTextSize];
  uint8_t aid[kAidBytes];
  const int32_t species = supportPinataAnimalGetBaseTag(actorTag);
  stats::statsManagerUnit_s* unit = StatsOpen(accessoryTag);
  stats::statsAvatarAccessoryGetModelAid(stats::StatsAs<stats::statsAvatarAccessory_s>(StatsData(unit)), species, name);
  StatsClose(unit);
  asset::statsCommonGetStatsAidFromTag(name, aid);
  return gl::glModelMakeFromDbModel(aid, model, 1);
}
DETIP_NATIVE(sub_8254CBF0, supportPinataAccessoryCreateModelFromDbModel);

}  // namespace detip::native::support
