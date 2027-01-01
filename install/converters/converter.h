#pragma once

// The installer's converters: one per kind of output, each turning part of the player's game into its installed form
// (dds, glb, json, csv, wav). install.cpp runs them: it plans every output, skips the ones the manifest already records
// at the converter's current version (docs/native_install.md 4.3), and converts the rest.
//
// A converter is one of two shapes:
//
// * Per caff (plan and convert): asked for every caff of the pack which files it makes from it (plan, from the lookup
//   table alone, before anything is read), then handed each caff whose files are not installed yet, inflated, on a
//   worker thread (convert). Textures, models, animations and every data kind stored in the pack.
// * Whole (run): reads what it needs from the source itself and keeps its own outputs (audio, from the sound projects
//   and the loose wave banks). It runs after the caff converters.
//
// Adding a kind (docs/native_install.md, Adding an asset type) is one file here, <converter name>.cpp, defining a
// Converter, and one line in the registry (converters.cpp). Its outputs are new to every existing install, so the next
// run converts exactly those and keeps everything else. Raising a converter's version redoes all of its outputs.

#include <cstdint>
#include <filesystem>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include <nlohmann/json.hpp>

#include "install/caff.h"
#include "install/game_index.h"
#include "install/install.h"
#include "install/manifest.h"
#include "install/models.h"
#include "install/progress.h"
#include "install/source.h"
#include "install/texture_pngs.h"
#include "install/textures.h"

namespace detip::install {

struct Converter;

// The caff a converter is asked about: its first asset's name, type and aid (TextureOwner, textures.h).
using CaffOwner = TextureOwner;

// One file a converter will make from a caff, and the asset it stands for (index.csv's name; "<owner>#<index>" for an
// asset inside the caff). The install finds an installed output by its converter and asset, so a converter whose file
// names come from the data rather than the lookup table (a model's private textures, named after their slots) plans
// the asset with no file and names it when it converts; an output converted again under another name has its earlier
// file removed.
struct PlannedFile {
  std::string file;  // from the content folder; empty when only the conversion knows it
  std::string asset;
};

// Every asset of the index by its aid, for data that names other assets by their 64 bit aid (the misc records).
using AidNames = std::unordered_map<uint64_t, std::string>;

// What a per caff converter converts.
struct CaffWork {
  const Caff& caff;
  const CaffOwner& owner;
  const TextureLookup& textures;  // the shared textures by name: their aid and installed file
  const AidNames& aid_names;      // every asset's name by its aid
  SharedTexturePngs* texture_pngs;  // the shared textures' PNGs, made from their own caffs, for the models to embed; null when no PNGs are made
};

// A file written beside an output, with no asset of its own, and kept with it: the install writes it with the output,
// records it in the output's record, counts the output done only while it is in place, and removes it with the output
// (a texture's PNG copy for model viewers).
struct CompanionFile {
  std::string file;  // from the content folder
  std::vector<uint8_t> bytes;
};

// One file a converter made, or why it could not (a problem, reported and not written).
struct ConvertedFile {
  std::string file;
  std::string asset;
  std::vector<uint8_t> bytes;
  nlohmann::json facts;  // what the manifest keeps of it beyond the file (its row of the converter's csv)
  std::string problem;
  std::vector<CompanionFile> companions = {};
};

// What a whole converter gets: the source, the index, where to write, the run's options, the outputs a previous
// install recorded that are still in place (less those marked to redo), and whether to convert at all (false: only carry
// those over).
struct WholeWork {
  Source& source;
  const GameIndex& index;
  const std::filesystem::path& content;
  const Options& options;
  const std::map<std::string, OutputRecord>& previous;
  bool run;
  Progress& progress;  // of its own stage, for a converter that takes long; from the thread it runs on
};

struct WholeResult {
  std::map<std::string, OutputRecord> outputs;  // every output of the converter now installed, this run's and the kept ones
  std::vector<std::string> problems;
  std::vector<std::string> summary;  // lines for the console and the log
  // The assets an output holds without being the asset it names (every text asset is in each language's texts), by
  // asset name: the output path index.csv lists as the asset's file.
  std::map<std::string, std::string> asset_files;
};

// Whether a whole converter's output is installed as `wanted` describes it: still in place, and recorded by this converter
// at its current version, from the same input (file, offset, size and hash). The skip rule install.cpp applies to the per
// caff converters, for the whole ones.
bool WholeOutputCurrent(const WholeWork& work, const Converter& converter, const OutputRecord& wanted);

// A whole converter's outputs of a previous install that are still in place, for a run that does not
// convert (WholeWork::run false) or keeps what it did not redo.
std::map<std::string, OutputRecord> WholeOutputsInPlace(const WholeWork& work, const Converter& converter);

// Writes a whole converter's output in place (a .part file renamed when complete) and appends it to the journal: the
// record gives its path, asset, input and facts, and gets the converter, its version, the file's size and hash. Its
// companions (files written beside it, kept with it) go first and are recorded with it. False, with *why, when a file
// could not be written.
bool WriteWholeOutput(const WholeWork& work, const Converter& converter, OutputRecord& record, std::span<const uint8_t> bytes, Journal& journal, std::string* why, std::span<const CompanionFile> companions = {});

// An asset type's number: its index in the game's Types table, which is the top 7 bits of its aids. The installer
// learns most from the pack's aids (game_index.h); a converter names the ones the data does not show
// (docs/native_install.md 3.1), so index.csv gives those assets their aids.
struct TypeNumber {
  std::string_view type;
  uint32_t number = 0;
};

// A csv of the converter's facts, one row per output, written from the manifest's records (textures.csv).
struct FactsTable {
  std::string_view file = {};
  std::vector<std::string> (*columns)() = nullptr;
  std::vector<std::string> (*row)(const nlohmann::json& facts) = nullptr;
  // Columns drawn from other outputs than the row's own, after the row's cells: given every caff output installed, the
  // cells of each asset's row by asset name (textures.csv's slots, from the models' facts). A row it gives none gets
  // empty cells. Null for a table without such columns.
  std::unordered_map<std::string, std::vector<std::string>> (*joined)(const std::map<std::string, OutputRecord>& outputs) = nullptr;
};

// What a converter says about its installed outputs at the end of a run.
struct ConverterSummary {
  std::vector<std::string> lines;  // printed and logged
  std::string notes_title;         // what the notes are ("layout differences")
  std::vector<std::string> notes;  // printed (the first few) and logged
  bool failed = false;             // the outputs are installed but a check of them failed
};

struct Converter {
  std::string_view name = {};    // as the manifest records it: "texture"
  std::string_view option = {};  // as --only and --redo take it: "textures"
  uint32_t version = 1;     // raise it when the output changes: every output it made is converted again
  std::span<const std::string_view> types = {};  // the asset types it installs (index.csv's type column)
  std::string_view inner_type = {};  // the type of the "<owner>#<index>" assets it writes, for their index.csv rows; empty for none
  std::span<const TypeNumber> type_numbers = {};  // the numbers of its types the data does not show
  // What its outputs are in a language of ("texts"), for the manifest's languages table; each such output's facts name
  // its "language". Empty when its outputs are not per language.
  std::string_view languages = {};

  // Per caff.
  void (*plan)(const CaffContents& contents, const CaffOwner& owner, std::vector<PlannedFile>& files) = nullptr;
  void (*convert)(const CaffWork& work, std::vector<ConvertedFile>& files) = nullptr;
  // Whole.
  WholeResult (*run)(const WholeWork& work) = nullptr;

  FactsTable facts_table = {};
  void (*summarise)(std::span<const OutputRecord* const> outputs, ConverterSummary& summary) = nullptr;

  bool PerCaff() const { return plan != nullptr && convert != nullptr; }
};

// The registry (converters.cpp), in the order they run.
std::span<const Converter* const> Converters();
const Converter* FindConverter(std::string_view name);         // by its manifest name
const Converter* FindConverterOption(std::string_view option);  // by its --only name
// The option names, comma separated, for messages.
std::string ConverterOptions();

// The manifest's tables: every converter's version by name, the converter of every asset type, and the languages
// installed of each kind ({"texts": ["dutch", ...]}) from the outputs' facts.
nlohmann::json ConverterVersionsJson();
nlohmann::json ConverterTypesJson();
nlohmann::json ConverterLanguagesJson(const std::map<std::string, OutputRecord>& outputs);

}  // namespace detip::install
