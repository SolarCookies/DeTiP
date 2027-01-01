#pragma once

// gardenEntryPointAsset_s: an entry point asset (aid_entrypoint_<name>, a species' or a helper's), the data
// assetManOpen gives for one (docs/native_install.md 10.4, Entrypoint). It is installed as content/entrypoint/<name>.json
// by the installer's entry point converter (install/converters/entrypoint.cpp) and filled by the entry point
// loader (assets/loaders/entrypoint.cpp) from the json's "records", each by its "type" and its members by name.
//
// On the console the asset was a chain of the beta PDB's dbID records (dbIDType_e), each a type word and its members,
// stepped through by type (dbIdGetNextOfType, by g_dbIdRecordSizes) to a record of type 0. Every reader asks for one
// type at a time, so the record keeps the records of each type in their order in the chain:
//
//   RegionId (1)               regions            regionId (none in retail)
//   PinataEntry (2)            entries            a way point hub the species may spawn at: markerId, firstFlag,
//                                                 secondFlag, and stat (the auto player stat 29 that opens it, 1 for open
//                                                 from the start)
//   PinataPeekWalkthrough (3)  peekWalkthroughs   peekMarkerId, walkFromId (the walkthrough's entry marker) and walkToId
//                                                 (its exit marker)
//   PinataReturn (4)           returns            markerId, a hub the species may come back to

#include <cstdint>
#include <vector>

namespace detip::native::garden {

// The stat of an entry that is open from the start (any other is the auto player stat 29 key that opens it).
inline constexpr int32_t kEntryPointOpen = 1;

struct gardenEntryPointEntry_s {  // dbID_PinataEntry_Structure_s
  uint32_t markerId = 0;          // the way point hub (a halfword on the console)
  int32_t firstFlag = 0;
  int32_t secondFlag = 0;
  int32_t stat = 0;
};

struct gardenEntryPointPeekWalkthrough_s {  // dbID_PinataPeekWalkthrough_Structure_s
  uint32_t peekMarkerId = 0;
  uint32_t walkFromId = 0;
  uint32_t walkToId = 0;
};

struct gardenEntryPointAsset_s {
  std::vector<uint32_t> regions;                                  // dbID_RegionId_Structure_s regionId
  std::vector<gardenEntryPointEntry_s> entries;
  std::vector<gardenEntryPointPeekWalkthrough_s> peekWalkthroughs;
  std::vector<uint32_t> returns;                                  // dbID_PinataReturn_Structure_s markerId
};

}  // namespace detip::native::garden
