#pragma once

// The game's sound project, from the two xcuelist assets (docs/re/audio.md 2.3), into the installed audio/project.json
// (docs/native_audio.md 5). An xcuelist is fwaudio's audioDatabaseProject: the XACT global settings (.xgs), its wave
// banks by file name, and its sound banks (.xsb) with fwaudio's own record of every cue. The XGS and the XSBs are XACT
// content version 43, big endian; their layout is read here record by record (the XACT runtime's own reading of them
// is docs/native_audio.md 1 and 4), and every offset becomes an index, so the json never needs the original bytes.

#include <cstdint>
#include <optional>
#include <span>
#include <string>

#include <nlohmann/json.hpp>

#include "install/asset_reader.h"

namespace detip::install::audio {

// What the parse found, for the install's checks against the survey (docs/native_audio.md 1.2).
struct ProjectCounts {
  uint32_t sound_banks = 0;
  uint32_t cues = 0;
  uint32_t simple_cues = 0;
  uint32_t complex_cues = 0;
  uint32_t variation_cues = 0;
  uint32_t sounds = 0;
  uint32_t tracks = 0;
  uint32_t events = 0;
  uint32_t rpc_uses = 0;
  uint32_t wave_banks = 0;
  uint32_t cue_records_matched = 0;  // fwaudio cue records whose XSB cue was found by name

  void Add(const ProjectCounts& other);
};

// The XGS as the json's "globals": categories, variables, RPC curves and DSP presets (none in this game).
std::optional<nlohmann::json> ParseGlobalSettings(std::span<const uint8_t> xgs, std::string* why);

// One xcuelist asset as a project: its wave banks and sound banks, each sound bank's sounds and cues with fwaudio's
// record ("fw") of each cue. `aid_name` is the asset's name; `globals` the parsed XGS, for its curve offsets. For the
// xcuelist loader, which rebuilds fwaudio's records from the json, it also keeps the sizes of the XGS ("xgsBytes") and
// of each XSB ("xsbBytes"), the blocks fwaudio copies but natively never reads, and the order of fwaudio's cue records
// in each sound bank ("fwCueOrder", the cues' indices), the order it registers them in.
std::optional<nlohmann::json> ReadProject(const AssetReader& asset, const std::string& aid_name, std::span<const uint8_t> xgs, ProjectCounts& counts, std::string* why);

// The XGS bytes an xcuelist holds.
std::span<const uint8_t> ProjectGlobalSettings(const AssetReader& asset);

}  // namespace detip::install::audio
