// actorgoals_check: the installed mind script assets, as the actor goals loader gives them to the game (the native record
// actor::actorMindScriptAsset_s, game/actor/actor_mind_goal_types.h), against what stage 1 reads from the game's own
// pack (docs/native_install.md 10, Adding an asset type; the converter is install/converters/actorgoals.cpp, the
// loader assets/loaders/actorgoals.cpp).
//
// Stage 1's actorMindScriptBegin and actorMindScriptPush (821BC7D0, 821BC8B0) step a script's goals in place: each its
// size (+0, a halfword) and its goal type's name (+4), the next goal at its size on, until a name that is no goal
// (actorMindGoalId_Null). Each goal's settings (+68 on) are copied as they are into a new goal of the type after its
// actorMindGoal_s part, where the goal type's extra structure is. So for every mind script asset of the install's
// index.csv this reads the asset's caff from Beta/packed/debug_pack.bin (found through debug_hash.bin) with the
// installer's caff reader, steps it as stage 1 does, loads content/actorgoals/<name>.json through the loader, and
// compares each goal with the loader's goal of the same place: its goal type, the bytes of its settings (its extra
// structure's native size), and each member of the extra structure where the guest lays it out (words and floats by
// their bits, texts as strncpy copies them: up to their zero within their room, the rest zero) with the same member of
// the native structure (by offsetof), and that no settings byte of the pack outside those members is set.
//
// Usage: actorgoals_check <game folder holding Beta> <install content folder>. Exits 0 when everything matches, 1 when
// anything differs, 77 (skipped, for ctest) when the game folder or the install has no mind script assets.

#include <cstddef>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "assets/asset_index.h"
#include "assets/loaders/loader.h"
#include "game/actor/actor_mind_goal_types.h"
#include "tests/pack_reader.h"

namespace detip::native::assets {
extern const Loader kLoaderActorgoals;
}

namespace {

namespace fs = std::filesystem;
namespace native = detip::native;
namespace tests = detip::tests;
namespace install = detip::install;
namespace actor = detip::native::actor;

using Settings = actor::actorMindScriptGoalSettings_u;

constexpr int kSkipped = 77;
constexpr uint32_t kHeadBytes = 68;
constexpr uint32_t kNameBytes = 64;
constexpr std::string_view kGoalPrefix = "actorMindGoalId_";

// A member of a goal's settings: where the guest lays it out in the goal's record, where the native extra structure
// keeps it (in the settings union) and its bytes (4 for a word or a float, a text's room).
struct Member {
  const char* name;
  uint32_t packAt;
  uint32_t nativeAt;
  uint32_t bytes;
  bool text;
};

#define WORD_OF(member, packAt) Member{#member, packAt, static_cast<uint32_t>(offsetof(Settings, member)), 4, false}
#define TEXT_OF(member, packAt) Member{#member, packAt, static_cast<uint32_t>(offsetof(Settings, member)), static_cast<uint32_t>(sizeof(std::declval<Settings&>().member)), true}

// A goal type the retail scripts use: its name, its id, its extra structure's native size and its members.
struct GoalType {
  std::string_view name;
  uint32_t id;
  uint32_t settingsBytes;
  std::vector<Member> members;
};

const std::vector<GoalType>& GoalTypes() {
  static const std::vector<GoalType> types = {
      {"ClearGoalsIfExitStatus", actor::actorMindGoalId_ClearGoalsIfExitStatus, sizeof(actor::actorMindGoal_ClearGoalsIfExitStatus_Extra_s), {WORD_OF(clearGoalsIfExitStatus.exitStatus, 68)}},
      {"ClimbAround", actor::actorMindGoalId_ClimbAround, sizeof(actor::actorMindGoal_ClimbAround_Extra_s), {WORD_OF(climbAround.direction, 68), WORD_OF(climbAround.postEscapeDirection, 72), WORD_OF(climbAround.desiredNode, 76), WORD_OF(climbAround.stopMinTime, 80), WORD_OF(climbAround.stopMaxTime, 84)}},
      {"GenerateRandomDestination", actor::actorMindGoalId_GenerateRandomDestination, sizeof(actor::actorMindGoal_GenerateRandomDestination_Extra_s), {WORD_OF(generateRandomDestination.distMin, 68), WORD_OF(generateRandomDestination.distMax, 72), WORD_OF(generateRandomDestination.relativeToSetupPosition, 76)}},
      {"GetFlying", actor::actorMindGoalId_GetFlying, sizeof(actor::actorMindGoal_TakeOff_Extra_s), {WORD_OF(takeOff.getFlyingQuick, 68)}},
      {"GetStanding", actor::actorMindGoalId_GetStanding, 0, {}},
      {"GetStandingQuick", actor::actorMindGoalId_GetStandingQuick, 0, {}},
      {"GetWalking", actor::actorMindGoalId_GetWalking, sizeof(actor::actorMindGoal_GetWalking_Extra_s), {WORD_OF(getWalking.allowTiptoe, 68), WORD_OF(getWalking.getWalkingQuick, 72)}},
      {"GoToStateUsingButtons", actor::actorMindGoalId_GoToStateUsingButtons, sizeof(actor::actorMindGoal_GoToStateUsingButtons_Extra_s), {TEXT_OF(goToStateUsingButtons.transitionDb, 68)}},
      {"LandAnywhere", actor::actorMindGoalId_LandAnywhere, sizeof(actor::actorMindGoal_LandAnywhere_Extra_s), {WORD_OF(landAnywhere._common._common.goalTime, 68), WORD_OF(landAnywhere._common.type, 72), WORD_OF(landAnywhere._common.flyRegion, 76), WORD_OF(landAnywhere.timeOutTimer, 80), WORD_OF(landAnywhere.runOnlyIfLastGoalFailed, 84), WORD_OF(landAnywhere.canLandOnReluctantSurface, 88)}},
      {"LandAtTarget", actor::actorMindGoalId_LandAtTarget, sizeof(actor::actorMindGoal_LandAtTarget_Extra_s), {WORD_OF(landAtTarget._common._common.goalTime, 68), WORD_OF(landAtTarget._common.type, 72), WORD_OF(landAtTarget._common.flyRegion, 76), WORD_OF(landAtTarget.filterType, 84), WORD_OF(landAtTarget.timeOutTimer, 88), WORD_OF(landAtTarget.cosAngleTolerance, 92), WORD_OF(landAtTarget.noLand, 96)}},
      {"LandImmediately", actor::actorMindGoalId_LandImmediately, 0, {}},
      {"MeanderWait", actor::actorMindGoalId_MeanderWait, 0, {}},
      {"PopDestinationPosition", actor::actorMindGoalId_PopDestinationPosition, 0, {}},
      {"SimulateButtonPressWithAbort", actor::actorMindGoalId_SimulateButtonPressWithAbort, sizeof(actor::actorMindGoal_SimulateButtonPressWithAbort_Extra_s), {WORD_OF(simulateButtonPressWithAbort.buttons, 68)}},
      {"TakeOff", actor::actorMindGoalId_TakeOff, sizeof(actor::actorMindGoal_TakeOff_Extra_s), {WORD_OF(takeOff.getFlyingQuick, 68)}},
      {"Wait", actor::actorMindGoalId_Wait, sizeof(actor::actorMindGoal_SetNoAttackTimer_Extra_s), {WORD_OF(wait.timeMin, 68), WORD_OF(wait.timeMax, 72)}},
      {"WaitForFlag", actor::actorMindGoalId_WaitForFlag, sizeof(actor::actorMindGoal_WaitForFlag_Extra_s), {TEXT_OF(waitForFlag.flag, 68), WORD_OF(waitForFlag.value, 116)}},
      {"WalkToDestination", actor::actorMindGoalId_WalkToDestination, sizeof(actor::actorMindGoal_WalkToDestination_Extra_s), {WORD_OF(walkToDestination.walkTo.rndFracTopSpeed.min, 68), WORD_OF(walkToDestination.walkTo.rndFracTopSpeed.max, 72), WORD_OF(walkToDestination.walkTo.distThreshold, 76), WORD_OF(walkToDestination.walkTo.distBeforeDecel, 80), WORD_OF(walkToDestination.walkTo.urgency, 84), WORD_OF(walkToDestination.walkTo.ignoreUnsafeDest, 88), WORD_OF(walkToDestination.dontRunIfLastGoalFailed, 92)}},
      {"WalkToDestinationSurfaceAware", actor::actorMindGoalId_WalkToDestinationSurfaceAware, sizeof(actor::actorMindGoal_WalkToDestinationSurfaceAware_Extra_s), {TEXT_OF(walkToDestinationSurfaceAware.reluctantSurfaceScript, 68), TEXT_OF(walkToDestinationSurfaceAware.preferredSurfaceScript, 116), TEXT_OF(walkToDestinationSurfaceAware.openGateScript, 164), WORD_OF(walkToDestinationSurfaceAware.isPlayerDirected, 212), WORD_OF(walkToDestinationSurfaceAware.initWalkToCommonUsingSoftwareDefaults, 216), WORD_OF(walkToDestinationSurfaceAware.failIfDestinationOccupied, 220), WORD_OF(walkToDestinationSurfaceAware.ignoreActorOccupancy, 224), WORD_OF(walkToDestinationSurfaceAware.walkTo.rndFracTopSpeed.min, 228), WORD_OF(walkToDestinationSurfaceAware.walkTo.rndFracTopSpeed.max, 232), WORD_OF(walkToDestinationSurfaceAware.walkTo.distThreshold, 236), WORD_OF(walkToDestinationSurfaceAware.walkTo.distBeforeDecel, 240), WORD_OF(walkToDestinationSurfaceAware.walkTo.urgency, 244), WORD_OF(walkToDestinationSurfaceAware.walkTo.ignoreUnsafeDest, 248)}},
  };
  return types;
}

#undef WORD_OF
#undef TEXT_OF

// The goal type a goal's name gives, null when it is not one the scripts use (the null goal ends a script).
const GoalType* GoalTypeOf(std::string_view name) {
  if (!name.starts_with(kGoalPrefix)) return nullptr;
  name.remove_prefix(kGoalPrefix.size());
  for (const GoalType& type : GoalTypes()) {
    if (type.name == name) return &type;
  }
  return nullptr;
}

// One goal compared: the pack's record beside the loader's goal; the values compared.
uint64_t CompareGoal(const char* asset, size_t index, const GoalType& type, const uint8_t* pack, uint32_t size, const actor::actorMindScriptGoal_s& goal, tests::Failures& failures) {
  const char* const name = type.name.data();
  uint64_t values = 1;
  if (goal.settingsBytes != type.settingsBytes) failures.Fail("%s: goal %zu (%s): %u bytes of settings, its extra structure's %u", asset, index, name, goal.settingsBytes, type.settingsBytes);
  const auto* settings = reinterpret_cast<const uint8_t*>(&goal.settings);
  std::vector<bool> covered(size, false);
  for (const Member& member : type.members) {
    ++values;
    const uint8_t* got = settings + member.nativeAt;
    const uint8_t* want = pack + member.packAt;
    for (uint32_t i = 0; i < member.bytes; ++i) covered[member.packAt + i] = true;
    if (member.text) {
      const size_t length = strnlen(reinterpret_cast<const char*>(want), member.bytes);
      std::vector<uint8_t> copied(member.bytes, 0);
      std::memcpy(copied.data(), want, length);
      if (std::memcmp(copied.data(), got, member.bytes) != 0) failures.Fail("%s: goal %zu (%s): %s is \"%.*s\", the pack's \"%.*s\"", asset, index, name, member.name, static_cast<int>(member.bytes), reinterpret_cast<const char*>(got), static_cast<int>(length), reinterpret_cast<const char*>(want));
    } else {
      uint32_t value = 0;
      std::memcpy(&value, got, sizeof(value));
      if (value != install::LoadBigU32(want)) failures.Fail("%s: goal %zu (%s): %s is 0x%08X, the pack's 0x%08X", asset, index, name, member.name, value, install::LoadBigU32(want));
    }
  }
  for (uint32_t at = kHeadBytes; at < size; ++at) {
    if (!covered[at] && pack[at] != 0) failures.Fail("%s: goal %zu (%s): the pack's settings byte at +%u is 0x%02X, which no member holds", asset, index, name, at, pack[at]);
  }
  return values;
}

}  // namespace

int main(int argc, char** argv) {
  if (argc < 3) {
    std::printf("usage: actorgoals_check <game folder holding Beta> <install content folder>\n");
    return 1;
  }
  const fs::path game = argv[1];
  const fs::path content = argv[2];
  tests::Pack pack;
  native::assets::Index index;
  std::string why;
  if (!pack.Open(game) || !index.Load(content, &why) || index.CountOfType("actorgoals") == 0) {
    std::printf("actorgoals_check: skipped (no pack under %s or no mind script assets in %s)\n", game.string().c_str(), content.string().c_str());
    return kSkipped;
  }

  tests::Failures failures;
  uint32_t assets = 0, same = 0;
  uint64_t goals = 0, values = 0;
  for (uint32_t r = 0; r < index.Count(); ++r) {
    const native::assets::IndexRow& row = index.Row(r);
    if (row.type != "actorgoals") continue;
    ++assets;
    const char* const asset = row.name.c_str();
    const std::optional<std::vector<uint8_t>> block = pack.Asset(row.aid);
    if (row.file.empty() || !block) {
      failures.Fail("%s: not installed or not read from the pack", asset);
      continue;
    }
    const fs::path file = content / fs::path(std::u8string(row.file.begin(), row.file.end()));
    native::assets::Loaded loaded;
    std::string problem;
    if (!native::assets::kLoaderActorgoals.load(native::assets::LoadRequest{row, file, index}, loaded, &problem)) {
      failures.Fail("%s: the loader refused it: %s", asset, problem.c_str());
      continue;
    }
    const int before = failures.Count();
    const auto& script = *static_cast<const actor::actorMindScriptAsset_s*>(loaded.data);

    // Stage 1's walk: each goal its size on, to the first name that is no goal.
    size_t at = 0, goal = 0;
    for (;;) {
      if (at + kHeadBytes > block->size()) {
        failures.Fail("%s: the pack's goal at +%zu runs past its %zu bytes", asset, at, block->size());
        break;
      }
      const uint32_t size = (static_cast<uint32_t>((*block)[at]) << 8) | (*block)[at + 1];
      const std::string name(reinterpret_cast<const char*>(block->data() + at + 4), strnlen(reinterpret_cast<const char*>(block->data() + at + 4), kNameBytes));
      if (name == "actorMindGoalId_Null") break;
      const GoalType* type = GoalTypeOf(name);
      if (type == nullptr || size < kHeadBytes || at + size > block->size()) {
        failures.Fail("%s: the pack's goal at +%zu is %s of %u bytes, not a goal type this check knows", asset, at, name.c_str(), size);
        break;
      }
      if (goal >= script.goals.size()) {
        failures.Fail("%s: the loader gives %zu goals, the pack's go on at +%zu", asset, script.goals.size(), at);
        break;
      }
      const actor::actorMindScriptGoal_s& mine = script.goals[goal];
      ++values;
      if (mine.id != type->id) {
        failures.Fail("%s: goal %zu is of id %u, the pack's %s (%u)", asset, goal, mine.id, name.c_str(), type->id);
        break;
      }
      values += CompareGoal(asset, goal, *type, block->data() + at, size, mine, failures);
      ++goal;
      at += size;
    }
    if (goal != script.goals.size()) failures.Fail("%s: the loader gives %zu goals, the pack %zu", asset, script.goals.size(), goal);
    goals += goal;
    loaded.release(loaded.data);
    if (failures.Count() == before) ++same;
  }

  std::printf("actorgoals_check: %u of %u mind script assets the same as the pack (%llu goals; %llu values compared)\n", same, assets, static_cast<unsigned long long>(goals), static_cast<unsigned long long>(values));
  if (failures.Count() != 0) {
    std::printf("actorgoals_check: %d differences\n", failures.Count());
    return 1;
  }
  return 0;
}
