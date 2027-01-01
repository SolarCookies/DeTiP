#pragma once

// A species' requirements (docs/native_fabric_pinatas.md 5.1 and 5.4): the programs of tests that say when it appears,
// visits, moves in, romances, what it eats and the rest. A mod's are written as steps, in the format of the old mods'
// Requirement assets; a base's are the install's own, which have to ask about the new species where they ask about the base.
//
// A program is a json here, as the install keeps one: {"entries": [{"test": "BeginSection"}, ...]}.

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

namespace detip::native::modding::pinatas {

// The requirements a mod can give, by the names of tip.PinataRequirement ("Visit"), in the order of the game's indices
// (reqAnimalSet_e). -1 for none.
int32_t RequirementNamed(std::string_view name);
const std::vector<std::string>& RequirementNames();

// What is wrong with the steps as a program, a line each: a step of no kind, one that lacks what it needs, tests with no And or
// Or between them, brackets that do not match. The names in them are not looked up.
std::vector<std::string> StepProblems(const nlohmann::json& steps);

// The steps as a program; none with *why for a tag or a group that is not there.
std::optional<nlohmann::json> ProgramOfSteps(const nlohmann::json& steps, std::string* why);

// A program for what a species eats or likes: any of the tags and tag groups of a list of names. None with *why.
std::optional<nlohmann::json> ProgramOfFoods(const nlohmann::json& names, std::string* why);

// A base's program for a species made from it: the tests on the base's tag, its counts and its own tag group ask about the
// new species instead (5.4), and those on its home about the other. Anything else stays.
struct Species {
  int32_t base = 0;
  int32_t tag = 0;
  std::string baseGroup;  // the assets of the tag groups that stand for one species alone
  std::string group;
  // Where the base lives and where the new species does, the same when it lives with its base.
  int32_t baseHome = 0;
  int32_t home = 0;
  std::string baseHomeGroup = {};
  std::string homeGroup = {};
};
void AskAbout(const Species& species, nlohmann::json& program);

}  // namespace detip::native::modding::pinatas
