#include "assets/authored/authored_shape.h"

#include <algorithm>
#include <array>
#include <format>
#include <iterator>
#include <optional>
#include <utility>

namespace detip::native::assets::authored {

namespace {

constexpr std::array kRoles = {
    ShapeRole{"blink", kBlinkTarget, "Shuts the eyes, or brings down the upper lid when another key has the lower"},
    ShapeRole{"blink_bottom", kBlinkBottomTarget, "Brings up the lower lid"},
    ShapeRole{"angry", kAngryTarget, "Angry lids: in a fight, and while it frowns"},
    ShapeRole{"sad", kSadTarget, "Sad: when it is unhappy, let down or ill"},
    ShapeRole{"sad_lids", kSadLidsTarget, "Sad lids, when another key has the mouth"},
    ShapeRole{"happy", kHappyTarget, "Happy: when it cheers, and the happier it is the more"},
    ShapeRole{"surprised", kSurprisedTarget, "Surprised or scared"},
    ShapeRole{"sick", kSickTarget, "Ill"},
    ShapeRole{"sick2", "MORPH_TARGET_SICK2", "Ill, another way"},
    ShapeRole{"big_right_eye", "MORPH_TARGET_RT_EYES_BIG", "The right eye wide open"},
    ShapeRole{"big_left_eye", "MORPH_TARGET_LF_EYES_BIG", "The left eye wide open"},
    ShapeRole{"small_right_eye", "MORPH_TARGET_RT_EYES_SMALL", "The right pupil or eye small"},
    ShapeRole{"small_left_eye", "MORPH_TARGET_LF_EYES_SMALL", "The left pupil or eye small"},
    ShapeRole{"ready", "MORPH_TARGET_MISC1", "Ready to give what it produces"},
};

// What authors call their keys, in small letters without spaces, marks and sides.
struct Guess {
  std::string_view name;
  std::string_view role;
  bool lid = false;  // one lid's, which a key that shuts the whole eye makes needless
};
constexpr std::array kGuesses = {
    Guess{"blink", "blink"}, Guess{"eyeblink", "blink"}, Guess{"eyesclosed", "blink"}, Guess{"eyeclosed", "blink"}, Guess{"eyesclose", "blink"}, Guess{"eyeclose", "blink"}, Guess{"closeeyes", "blink"},
    Guess{"closedeyes", "blink"}, Guess{"eyesshut", "blink"}, Guess{"lidsclosed", "blink"}, Guess{"eyelidsclosed", "blink"}, Guess{"sleep", "blink"},
    Guess{"topeyelid", "blink", true}, Guess{"uppereyelid", "blink", true}, Guess{"toplid", "blink", true}, Guess{"upperlid", "blink", true}, Guess{"eyelidtop", "blink", true}, Guess{"eyelidupper", "blink", true}, Guess{"blinktop", "blink", true},
    Guess{"bottomeyelid", "blink_bottom", true}, Guess{"lowereyelid", "blink_bottom", true}, Guess{"bottomlid", "blink_bottom", true}, Guess{"lowerlid", "blink_bottom", true}, Guess{"eyelidbottom", "blink_bottom", true}, Guess{"eyelidlower", "blink_bottom", true}, Guess{"blinkbottom", "blink_bottom", true},
    Guess{"angry", "angry"}, Guess{"anger", "angry"}, Guess{"mad", "angry"}, Guess{"angrylids", "angry"}, Guess{"angryeyes", "angry"},
    Guess{"sad", "sad"}, Guess{"sadlids", "sad_lids"}, Guess{"sadeyes", "sad_lids"},
    Guess{"happy", "happy"}, Guess{"smile", "happy"},
    Guess{"surprised", "surprised"}, Guess{"surprise", "surprised"}, Guess{"suprised", "surprised"}, Guess{"scared", "surprised"}, Guess{"shocked", "surprised"},
    Guess{"sick", "sick"}, Guess{"sick1", "sick"}, Guess{"ill", "sick"}, Guess{"sick2", "sick2"},
    Guess{"eyesbig", "big_left_eye"}, Guess{"eyebig", "big_left_eye"}, Guess{"bigeyes", "big_left_eye"}, Guess{"bigeye", "big_left_eye"}, Guess{"eyewide", "big_left_eye"}, Guess{"eyeswide", "big_left_eye"},
    Guess{"eyessmall", "small_left_eye"}, Guess{"eyesmall", "small_left_eye"}, Guess{"smalleyes", "small_left_eye"}, Guess{"smalleye", "small_left_eye"},
    Guess{"misc1", "ready"},
};
constexpr std::array<std::pair<std::string_view, std::string_view>, 2> kRightOnes = {{{"big_left_eye", "big_right_eye"}, {"small_left_eye", "small_right_eye"}}};

constexpr std::array<std::string_view, 3> kMoods = {"angry", "sad", "happy"};
constexpr std::array<std::string_view, 3> kShut = {"blink", "sleep", "closed"};

constexpr std::string_view kGamePrefix = "morphtarget";

struct Spelled {
  std::string name;
  bool right = false;
};

// A key's name as the guesses are written.
Spelled Spell(std::string_view key) {
  std::vector<std::string> words(1);
  char before = 0;
  for (const char c : key) {
    const bool afterSmall = std::exchange(before, c) >= 'a';
    if (c >= 'A' && c <= 'Z') {
      // A capital after a small letter starts another word: eyeBlinkLeft.
      if (!words.back().empty() && afterSmall) {
        words.emplace_back();
      }
      words.back() += static_cast<char>(c - 'A' + 'a');
    } else if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) {
      words.back() += c;
    } else if (!words.back().empty()) {
      words.emplace_back();
    }
  }
  Spelled spelled;
  for (const std::string& word : words) {
    const bool right = word == "r" || word == "rt" || word == "right";
    spelled.right = spelled.right || right;
    if (!right && word != "l" && word != "lf" && word != "left") {
      spelled.name += word;
    }
  }
  if (spelled.name.starts_with(kGamePrefix)) {
    spelled.name.erase(0, kGamePrefix.size());
  }
  return spelled;
}

const Guess* GuessOf(const Spelled& spelled) {
  const auto found = std::ranges::find(kGuesses, spelled.name, &Guess::name);
  return found != kGuesses.end() ? &*found : nullptr;
}

// A key of two at once, for a tool that shows one key at a time: a mood with the eyes shut.
bool IsBoth(const Spelled& spelled) {
  const auto has = [&spelled](std::string_view part) { return spelled.name.find(part) != std::string::npos; };
  return std::ranges::any_of(kMoods, has) && std::ranges::any_of(kShut, has);
}

std::string Listed(const std::vector<std::string>& names) {
  std::string list;
  for (const std::string& name : names) {
    list += std::format("{}\"{}\"", list.empty() ? "" : ", ", name);
  }
  return list;
}

// Reads the names of the keys of all the meshes, each once, into roles.
class Planner {
 public:
  Planner(const GltfFile& file, const std::map<std::string, std::string>& given) : given_(given) {
    for (const GltfMesh& mesh : file.meshes) {
      for (const std::string& key : mesh.shapes) {
        if (std::ranges::find(keys_, key) == keys_.end()) {
          keys_.push_back(key);
        }
      }
    }
    whole_ = std::ranges::any_of(keys_, [this](const std::string& key) { return Shuts(key); });
  }

  // The role of every key, and none for one that is left out.
  std::map<std::string, const ShapeRole*> Roles(std::vector<std::string>& notes) const {
    std::map<std::string, const ShapeRole*> roles;
    std::vector<std::string> both;
    std::vector<std::string> unknown;
    for (const std::string& key : keys_) {
      const Spelled spelled = Spell(key);
      const Guess* const guess = GuessOf(spelled);
      const ShapeRole* role = nullptr;
      if (const auto said = given_.find(key); said != given_.end()) {
        role = FindShapeRole(said->second);
      } else if (guess != nullptr) {
        role = guess->lid && whole_ ? nullptr : RoleOf(*guess, spelled.right);
      } else {
        (IsBoth(spelled) ? both : unknown).push_back(key);
      }
      roles[key] = role;
    }
    if (!both.empty()) {
      notes.push_back(std::format("its shape keys {} are a mood and shut eyes in one, which the game makes from the two, so they are left out", Listed(both)));
    }
    if (!unknown.empty()) {
      notes.push_back(std::format("its shape keys {} are left out: \"shapes\" can say what they are", Listed(unknown)));
    }
    return roles;
  }

 private:
  // Whether a key shuts the whole eye.
  bool Shuts(const std::string& key) const {
    if (given_.contains(key)) {
      return false;
    }
    const Guess* const guess = GuessOf(Spell(key));
    return guess != nullptr && !guess->lid && guess->role == "blink";
  }

  static const ShapeRole* RoleOf(const Guess& guess, bool right) {
    const auto other = std::ranges::find(kRightOnes, guess.role, &std::pair<std::string_view, std::string_view>::first);
    return FindShapeRole(right && other != kRightOnes.end() ? other->second : guess.role);
  }

  const std::map<std::string, std::string>& given_;
  std::vector<std::string> keys_;
  bool whole_ = false;
};

}  // namespace

std::span<const ShapeRole> ShapeRoles() {
  return kRoles;
}

const ShapeRole* FindShapeRole(std::string_view name) {
  const auto found = std::ranges::find(kRoles, name, &ShapeRole::name);
  return found != kRoles.end() ? &*found : nullptr;
}

ShapePlan PlanShapes(const GltfFile& file, const std::map<std::string, std::string>& given, std::vector<std::string>& notes) {
  const std::map<std::string, const ShapeRole*> roles = Planner(file, given).Roles(notes);
  ShapePlan plan;
  for (const ShapeRole& role : kRoles) {
    if (std::ranges::any_of(roles, [&role](const auto& key) { return key.second == &role; })) {
      plan.targets.emplace_back(role.target);
    }
  }
  for (const GltfMesh& mesh : file.meshes) {
    std::vector<uint32_t>& targets = plan.ofMesh.emplace_back();
    for (const std::string& key : mesh.shapes) {
      const ShapeRole* const role = roles.at(key);
      targets.push_back(role != nullptr ? static_cast<uint32_t>(std::ranges::find(plan.targets, role->target) - plan.targets.begin()) : kNone);
    }
  }
  return plan;
}

}  // namespace detip::native::assets::authored
