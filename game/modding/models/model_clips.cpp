#include "game/modding/models/model_clips.h"

#include <algorithm>
#include <array>

namespace detip::native::modding::models {

namespace {

constexpr double kQuarter = 90.0;
constexpr double kFlyingOut = 0.4;  // the game goes over from flying to landing in half a second, and moves by a part of each

constexpr std::array kForWalk = {StandIn{.clip = "run"}, StandIn{.clip = "tiptoe"}};
constexpr std::array kForRun = {StandIn{.clip = "walk"}};
constexpr std::array kForTiptoe = {StandIn{.clip = "walk"}};
constexpr std::array kForBackwards = {StandIn{.clip = "walk", .backwards = true}};
constexpr std::array kForLeft = {StandIn{.clip = "walk", .heading = kQuarter}};
constexpr std::array kForRight = {StandIn{.clip = "walk", .heading = -kQuarter}};
constexpr std::array kForTurn = {StandIn{.clip = "walk", .stays = true}};
constexpr std::array kForRest = {StandIn{.clip = "rest1"}};
constexpr std::array kForSleepTwitch = {StandIn{.clip = "sleep"}};
constexpr std::array kForSleepInto = {StandIn{.clip = "sleep"}};
constexpr std::array kForSleepOutOf = {StandIn{.clip = "sleepoutofquick"}};
constexpr std::array kForSleepOutOfQuick = {StandIn{.clip = "sleepoutof"}};
constexpr std::array kForSick = {StandIn{.clip = "disappoint1"}};
constexpr std::array kForSickInto = {StandIn{.clip = "disappoint1"}, StandIn{.clip = "sick"}};
constexpr std::array kForSickOutOf = {StandIn{.clip = "cheer1"}};
constexpr std::array kForSickTwitch = {StandIn{.clip = "sick"}};
constexpr std::array kForDisappoint = {StandIn{.clip = "scared1"}, StandIn{.clip = "rest1"}};
constexpr std::array kForCheer = {StandIn{.clip = "flirt1"}, StandIn{.clip = "rest1"}};
constexpr std::array kForFlirt = {StandIn{.clip = "cheer1"}, StandIn{.clip = "rest1"}};
constexpr std::array kForScared = {StandIn{.clip = "disappoint1"}};
constexpr std::array kForHit = {StandIn{.clip = "scared1"}, StandIn{.clip = "disappoint1"}};
constexpr std::array kForAttack = {StandIn{.clip = "eat"}};
constexpr std::array kForFight = {StandIn{.clip = "fight_stand"}};
constexpr std::array kForHover = {StandIn{.clip = "fly", .stays = true}};
constexpr std::array kForFly = {StandIn{.clip = "hover"}};
constexpr std::array kForGlide = {StandIn{.clip = "fly"}};

constexpr std::array kClips = {
    GameClip{.name = "stand1"},
    GameClip{.name = "walk", .way = ClipWay::kTravels, .standIns = kForWalk},
    GameClip{.name = "run", .way = ClipWay::kTravels, .standIns = kForRun},
    GameClip{.name = "tiptoe", .way = ClipWay::kTravels, .standIns = kForTiptoe},
    GameClip{.name = "walkbackwards", .way = ClipWay::kTravels, .standIns = kForBackwards},
    GameClip{.name = "sidestepleft", .way = ClipWay::kTravels, .standIns = kForLeft},
    GameClip{.name = "sidestepright", .way = ClipWay::kTravels, .standIns = kForRight},
    GameClip{.name = "turnleft", .turn = kQuarter, .standIns = kForTurn},
    GameClip{.name = "turnright", .turn = -kQuarter, .standIns = kForTurn},
    GameClip{.name = "rest1"},
    GameClip{.name = "rest2", .standIns = kForRest},
    GameClip{.name = "rest3", .standIns = kForRest},
    GameClip{.name = "groom", .standIns = kForRest},
    GameClip{.name = "investigate", .standIns = kForRest},
    GameClip{.name = "eat"},
    GameClip{.name = "sleep"},
    GameClip{.name = "sleepinto", .standIns = kForSleepInto},
    GameClip{.name = "sleepoutof", .standIns = kForSleepOutOf},
    GameClip{.name = "sleepoutofquick", .standIns = kForSleepOutOfQuick},
    GameClip{.name = "sleeptwitch1", .standIns = kForSleepTwitch},
    GameClip{.name = "sick", .standIns = kForSick},
    GameClip{.name = "sickinto", .standIns = kForSickInto},
    GameClip{.name = "sickoutof", .standIns = kForSickOutOf},
    GameClip{.name = "sicktwitch1", .standIns = kForSickTwitch},
    GameClip{.name = "cheer1", .standIns = kForCheer},
    GameClip{.name = "disappoint1", .standIns = kForDisappoint},
    GameClip{.name = "scared1", .standIns = kForScared},
    GameClip{.name = "flirt1", .standIns = kForFlirt},
    GameClip{.name = "taunt1", .standIns = kForCheer},
    GameClip{.name = "cocoonstand"},
    GameClip{.name = "fight_stand"},
    GameClip{.name = "fight_attack", .standIns = kForAttack},
    GameClip{.name = "fight_chargeup", .standIns = kForFight},
    GameClip{.name = "fight_block", .standIns = kForFight},
    GameClip{.name = "fight_blockinto", .standIns = kForFight},
    GameClip{.name = "fight_blockoutof", .standIns = kForFight},
    GameClip{.name = "fight_hitsmall", .standIns = kForHit},
    GameClip{.name = "fight_hitmedium", .standIns = kForHit},
    GameClip{.name = "fight_hitlarge", .standIns = kForHit},
    GameClip{.name = "fly", .way = ClipWay::kTravels, .height = ClipHeight::kLevel, .flies = true, .standIns = kForFly},
    GameClip{.name = "hover", .height = ClipHeight::kLevel, .flies = true, .standIns = kForHover},
    GameClip{.name = "glide", .way = ClipWay::kTravels, .height = ClipHeight::kLevel, .flies = true, .standIns = kForGlide},
    GameClip{.name = "flyinto", .way = ClipWay::kTravels, .height = ClipHeight::kMove, .flies = true, .standIns = kForHover},
    GameClip{.name = "flyoutof", .way = ClipWay::kTravels, .height = ClipHeight::kMove, .flies = true, .lead = kFlyingOut, .standIns = kForHover},
};

}  // namespace

std::span<const GameClip> GameClips() {
  return kClips;
}

GameClip GameClipNamed(std::string_view name) {
  const auto found = std::ranges::find(kClips, name, &GameClip::name);
  return found != kClips.end() ? *found : GameClip{.name = name};
}

}  // namespace detip::native::modding::models
