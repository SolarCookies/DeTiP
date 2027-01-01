#pragma once

// A thing's stats record as the install keeps it, a json (stats_members.h): what a mod's file may set in it, and the values
// put over a base's or a class's (docs/native_fabric_pinatas.md 5.1 and 5.3).
//
// A value is named by its path from the record: "actorCommon.common.gameLevel", "mateDataSpecials[0].partnerTag". The
// loader ends the program over a record with a value of the wrong type or out of its range, so every value is looked at
// here first.

#include <string>
#include <string_view>
#include <utility>

#include <nlohmann/json.hpp>

#include "game/modding/things/thing_class.h"

namespace detip::native::modding::things {

// The values every record has that the fields of an asset fill, for ThingClass::Common.
inline constexpr std::string_view kOwnTag = "ownTag";
inline constexpr std::string_view kName = "name";
inline constexpr std::string_view kAssetModel = "assetModel";
inline constexpr std::string_view kDefaultModel = "assetFilters.defaultModel";
inline constexpr std::string_view kAnimFilter = "assetFilters.animFilter";
inline constexpr std::string_view kAnimEventsFilter = "assetFilters.animEventsFilter";
inline constexpr std::string_view kDrawnScale = "drawnScale";
inline constexpr std::string_view kIcon = "icon";
inline constexpr std::string_view kPrice = "pricing.price";
inline constexpr std::string_view kBuyRate = "pricing.buyRate";
inline constexpr std::string_view kLevel = "gameLevel";
// The names of the assets that are its requirements, with a star for the requirement's name.
inline constexpr std::string_view kRequirementsFilter = "assetFilters.requirementsFilter";

// What keeps a value a mod gives for a path from being used, empty when nothing does: no such value, one the game or another
// field of the asset sets, a wrong type, out of range. A tag is given by its name and looked up when it is put in.
std::string StatProblem(const ThingClass& thingClass, std::string_view path, const nlohmann::json& value);

// Whether a value is a tag, which a mod's file gives by its name as a tag's number is only good for one set of mods.
bool HoldsTag(std::string_view path);

class StatsRecord {
 public:
  StatsRecord() = default;
  StatsRecord(const ThingClass& thingClass, nlohmann::json file) : class_(&thingClass), file_(std::move(file)) {}

  // Reads an installed record, whose class its file says. False with *why when it is none.
  bool Read(std::string_view text, std::string* why);

  // Of a record that was read or made of a class.
  const ThingClass& Class() const { return *class_; }

  // The value at a path; null for none.
  nlohmann::json Get(std::string_view path) const;
  std::string Text(std::string_view path) const;
  double Number(std::string_view path) const;

  // Sets a value. A tag's name becomes its number. False with *why when it does not fit.
  bool Set(std::string_view path, nlohmann::json value, std::string* why);
  // The same for a value of the game's own making, which may be one a mod's file must leave alone.
  void Put(std::string_view path, nlohmann::json value);

  // The same for one every record has, by its path in the common part.
  std::string CommonText(std::string_view path) const { return Text(class_->Common(path)); }
  void PutCommon(std::string_view path, nlohmann::json value) { Put(class_->Common(path), std::move(value)); }

  // Takes the values that go with a body from the record of another of its class that has it (ThingClass::body).
  void TakeBody(const StatsRecord& other);

  const nlohmann::json& Json() const { return file_; }
  // The record as a file for the asset called `name`.
  std::string File(std::string_view name) const;

 private:
  const ThingClass* class_ = nullptr;
  nlohmann::json file_;
};

}  // namespace detip::native::modding::things
