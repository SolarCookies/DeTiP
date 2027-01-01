#include "game/modding/models/model_dance.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <format>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "assets/authored/body_shape.h"
#include "game/app/app_scene_types.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_pos_ida.h"
#include "game/avatar/avatar_types.h"
#include "game/cutscene/cutscene.h"
#include "game/cutscene/cutscene_types.h"
#include "game/db/db_types.h"
#include "game/ml/ml_types.h"
#include "game/modding/models/models.h"
#include "game/obj/obj.h"
#include "game/scene/scene_obj.h"
#include "platform/platform_log.h"

namespace detip::native::modding::models {

namespace {

constexpr std::string_view kAnimalModel = "aid_model_pinata_actor_animal_";
constexpr std::string_view kModelStart = "aid_model_";
constexpr std::string_view kModelEnd = "_default";
constexpr uint32_t kFilmBody = 0;     // the joint the whole of a film's dancer turns by
constexpr int32_t kCastsShadow = 2;   // as the shadow of the film's own dancers

// How a dancer goes, in the garden's units and seconds.
constexpr float kFlightSpeed = 14.0f;      // from which it flies along; below it hovers
constexpr float kWalkSpeed = 6.0f;
constexpr float kRunSpeed = 40.0f;
constexpr float kKeepsOn = 0.6f;           // of such a speed is enough to go on as before
constexpr float kCutSpeed = 400.0f;        // faster is a cut of the film, no way that was gone
constexpr float kSpeedSettles = 0.2f;      // seconds
constexpr float kShortestStay = 0.6f;      // in a clip before the next
constexpr float kSlowestSteps = 0.5f;      // of a clip's own speed
constexpr float kQuickestSteps = 2.5f;

// What is done while the film's dancer stays where it is, one after the other.
constexpr std::array<std::string_view, 3> kActs = {"flirt1", "cheer1", "stand1"};

struct Dancer {
  avatar::avatarInst_s* filmed = nullptr;  // the film's, hidden
  avatar::avatarInst_s* own = nullptr;
  MadeModel model;
  bool flies = false;  // through the whole dance, as the film's does
  ml::mlVec last{};
  float speed = 0.0f;
  std::string_view clip;
  float played = 0.0f;  // seconds of the clip
  size_t acts = 0;      // how many it has done
};

// The films with dancers of a mod's own.
std::map<const cutscene::cutsceneStackNode_s*, std::vector<Dancer>>& Dances() {
  static std::map<const cutscene::cutsceneStackNode_s*, std::vector<Dancer>> dances;
  return dances;
}

struct AssetId {
  alignas(8) uint8_t aid[asset::kAidSize];
};

AssetId IdOf(const std::string& asset) {
  AssetId id;
  asset::statsCommonGetStatsAidFromTag(asset.c_str(), id.aid);
  return id;
}

std::optional<MadeModel> OwnModelOf(const uint8_t* body) {
  for (MadeModel& made : AllModelsMade()) {
    if (made.asset.starts_with(kAnimalModel) && std::memcmp(IdOf(made.asset).aid, body, asset::kAidSize) == 0) {
      return std::move(made);
    }
  }
  return std::nullopt;
}

// A clip of a model, both by the names of their assets.
AssetId ClipOf(std::string_view model, std::string_view clip) {
  return IdOf(std::format("aid_anim_{}_{}", model.substr(kModelStart.size(), model.size() - kModelStart.size() - kModelEnd.size()), clip));
}

bool Flies(std::string_view model) {
  return model.ends_with(kModelEnd) && asset::assetDbExists(ClipOf(model, "fly").aid) != 0;
}

struct Filmed {
  avatar::avatarInst_s* actor = nullptr;
  std::string_view model;
};

// The next of the film's pinatas that nobody of the couple has yet.
Filmed FreeDancer(const cutscene::cutsceneStackNode_s* film, const std::array<avatar::avatarInst_s*, 2>& dancers) {
  for (int32_t i = 0; i < cutscene::cutsceneInstGetActorCount(film); ++i) {
    avatar::avatarInst_s* const actor = cutscene::cutsceneInstGetActor(film, i);
    const std::string_view model = film->cutscene->animations[i].name;
    if (actor != nullptr && actor->_draw.hide == 0 && std::ranges::find(dancers, actor) == dancers.end() && model.starts_with(kAnimalModel)) {
      return {actor, model};
    }
  }
  return {};
}

void Play(Dancer& dancer, std::string_view clip) {
  avatar::avatarAnimSetAnimDefault(dancer.own, ClipOf(dancer.model.asset, clip).aid, nullptr);
  dancer.own->_anim.applyMoveData = 0;  // the film moves it
  dancer.clip = clip;
  dancer.played = 0.0f;
}

// Hung on the film's dancer with its feet where that one's are, and its middle where that one has its own.
void Hang(const Dancer& dancer) {
  ml::mlVec bound;
  avatar::avatarAnimJointGetSkeletonJointPosition(dancer.own, kFilmBody, &bound, 0, 0);  // the game hangs it by this joint
  const float size = dancer.filmed->scale.z;
  const float middle = dancer.model.shape != nullptr ? static_cast<float>(dancer.model.shape->Stood().body.centre.z) * dancer.own->scale.z * dancer.own->_model.scale.z : 0.0f;
  const ml::mlVec place{-bound.x * size, -bound.y * size, -bound.z * size - middle};
  avatar::avatarPosSetLocal(dancer.own, &place);
}

avatar::avatarInst_s* MakeOwn(const Dancer& dancer) {
  avatar::avatarParams_s params;
  avatar::avatarParamsInit(&params);
  params.objParams.scene = dancer.filmed->scene;
  params.scale = dancer.filmed->scale.x;
  params.modelScale = 1.0f;
  params.shadowType = kCastsShadow;
  avatar::avatarParamsSetModelAid(&params, IdOf(dancer.model.asset).aid);
  return reinterpret_cast<avatar::avatarInst_s*>(obj::objFactoryNewInstX(&params.objParams));
}

std::string_view ActOf(const Dancer& dancer) {
  return kActs[dancer.acts % kActs.size()];
}

// Whether it is as quick as what `clip` is for.
bool Reaches(const Dancer& dancer, float speed, std::string_view clip) {
  return dancer.speed > (dancer.clip == clip ? speed * kKeepsOn : speed);
}

std::string_view ClipFor(const Dancer& dancer) {
  if (dancer.flies) {
    return Reaches(dancer, kFlightSpeed, "fly") ? "fly" : "hover";
  }
  if (Reaches(dancer, kRunSpeed, "run")) {
    return "run";
  }
  return Reaches(dancer, kWalkSpeed, "walk") ? "walk" : ActOf(dancer);
}

// A walk's steps as quick as the way that is gone, or its feet would slide.
void KeepStep(const Dancer& dancer) {
  ml::mlVec way;
  const float length = avatar::avatarAnimGetStreamDefaultCycleTime(dancer.own);
  if ((dancer.clip != "walk" && dancer.clip != "run") || length <= 0.0f || avatar::avatarAnimGetTotalMoveDeltaForStream(dancer.own, 0, &way) == 0) {
    return;
  }
  const float pace = std::hypot(way.x, way.z) / length;
  if (pace > 0.0f) {
    avatar::animMixerSetStreamCycleTime(dancer.own->_anim.mixer, 0, length / std::clamp(dancer.speed / pace, kSlowestSteps, kQuickestSteps));
  }
}

void Dance(Dancer& dancer, float seconds) {
  ml::mlVec at;
  avatar::avatarPosGet(dancer.filmed, &at);
  const float speed = std::hypot(at.x - dancer.last.x, at.y - dancer.last.y, at.z - dancer.last.z) / seconds;
  if (speed < kCutSpeed) {
    dancer.speed += (speed - dancer.speed) * std::min(seconds / kSpeedSettles, 1.0f);
  }
  dancer.last = at;
  dancer.played += seconds;
  if (dancer.clip == ActOf(dancer) && dancer.played >= avatar::avatarAnimGetStreamDefaultCycleTime(dancer.own)) {
    ++dancer.acts;
  }
  if (const std::string_view clip = ClipFor(dancer); clip != dancer.clip && dancer.played >= kShortestStay) {
    Play(dancer, clip);
  }
  KeepStep(dancer);
  Hang(dancer);
}

}  // namespace

void DanceBegins(cutscene::cutsceneStackNode_s* film, const std::array<const uint8_t*, 2>& bodies, std::array<avatar::avatarInst_s*, 2>& dancers) {
  Dances().erase(film);
  std::vector<Dancer> made;
  for (size_t i = 0; i < dancers.size(); ++i) {
    if (dancers[i] != nullptr) {
      continue;
    }
    std::optional<MadeModel> model = OwnModelOf(bodies[i]);
    const Filmed filmed = model ? FreeDancer(film, dancers) : Filmed{};
    if (filmed.actor == nullptr) {
      continue;
    }
    Dancer dancer{.filmed = filmed.actor, .model = std::move(*model), .acts = i};
    dancer.own = MakeOwn(dancer);
    if (dancer.own == nullptr) {
      continue;
    }
    ++filmed.actor->_draw.hide;
    dancer.flies = Flies(filmed.model) && Flies(dancer.model.asset);
    avatar::avatarPosGet(filmed.actor, &dancer.last);
    Play(dancer, ClipFor(dancer));
    avatar::avatarAttach_s* const attach = avatar::meAllocAttachStructure(dancer.own);
    attach->wantedMode = avatar::kAttachModeJoint;
    attach->wantedParent = filmed.actor;
    attach->data.joint = kFilmBody;
    dancers[i] = dancer.own;
    made.push_back(std::move(dancer));
  }
  if (made.empty()) {
    return;
  }
  app::appScene_s* const scene = made.front().filmed->scene;
  scene::sceneObjInsertAvatars(&scene->obj, scene);
  std::ranges::for_each(made, Hang);
  platform::LogInfo("mods: {} of a romance's dancers have a mod's own model, first {}", made.size(), made.front().model.asset);
  Dances()[film] = std::move(made);
}

void DanceGoesOn(const cutscene::cutsceneStackNode_s* film, float seconds) {
  const auto dance = Dances().find(film);
  if (dance == Dances().end() || seconds <= 0.0f) {
    return;
  }
  for (Dancer& dancer : dance->second) {
    Dance(dancer, seconds);
  }
}

void DanceEnds(const cutscene::cutsceneStackNode_s* film) {
  Dances().erase(film);
}

}  // namespace detip::native::modding::models
