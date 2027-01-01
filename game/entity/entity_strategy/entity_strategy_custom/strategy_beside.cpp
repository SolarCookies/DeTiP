// custom strategies, native only: the effect, sound and say steps (strategy_beside.h).

#include "game/entity/entity_strategy/entity_strategy_custom/strategy_beside.h"

#include <algorithm>
#include <iterator>
#include <utility>

#include "cue/cue_project.h"
#include "fabric/content/localisation.h"
#include "game/app/app_access.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/loc/loc_detip.h"
#include "game/scene/scene_sfx.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_speechbubble.h"

namespace detip::native::entity::custom {

using namespace strategy;

namespace {

// A sound channel of the avatar that follows it and that nothing of a pinata uses (avatar_sfx.cpp's channel table).
constexpr uint32_t kSoundChannel = 8;

uint32_t StartEmitter(avatar::avatarInst_s* actor, const Step& step) {
  uint8_t aid[asset::kAidSize];
  asset::statsCommonGetStatsAidFromTag(step.asset.c_str(), aid);
  return avatar::avatarEmitterInsertFromAidLocator(actor, aid, step.joint, avatar::kEmitterFlagFollowPosition, nullptr, step.scale);
}

// In the language the game shows, when the mod has the words in it.
uint32_t OpenBubble(avatar::avatarInst_s* actor, const Program& program, const Step& step) {
  const std::string text = fabric::content::Translate(fabric::content::TextKey(program.asset, step.textPlace), step.text);
  return ui::uiSpeechBubbleSmallOpen(actor, loc::locDetipUtf16(text).c_str());
}

StepKind KindOf(const Program& program, const Beside& beside) {
  return program.steps[beside.step].kind;
}

void Stop(avatar::avatarInst_s* actor, const Program& program, const Beside& beside) {
  switch (KindOf(program, beside)) {
    case StepKind::kSound:
      scene::sceneSfxUnitRelease(app::appSceneGetSfxWorkspace(actor->scene), &actor->_sfx.channelData[kSoundChannel].sfxUnit);
      break;
    case StepKind::kSay:
      ui::uiSpeechBubbleSmallClose(beside.shown);
      break;
    default:
      if (beside.shown != 0) {
        avatar::avatarEmitterReleaseFromRef(actor, beside.shown);
      }
      break;
  }
}

// Stops and forgets those that `ends` says are over.
template <typename Ends>
void StopThose(entityStrategyPinataAnimalInst_s* strategy, Run& run, const Program& program, Ends ends) {
  std::erase_if(run.beside, [&](Beside& beside) {
    const bool over = ends(beside);
    if (over) {
      Stop(Actor(strategy), program, beside);
    }
    return over;
  });
}

void Start(entityStrategyPinataAnimalInst_s* strategy, const Program& program, Beside& beside) {
  avatar::avatarInst_s* const actor = Actor(strategy);
  const Step& step = program.steps[beside.step];
  if (step.kind == StepKind::kSound) {
    const uint32_t token = cue::CueToken(step.asset);
    avatar::avatarSfxRequestExec(actor, kSoundChannel, &token, nullptr, 0, 0, step.scale);
  } else if (step.kind == StepKind::kSay) {
    beside.shown = OpenBubble(actor, program, step);
  } else {
    beside.shown = StartEmitter(actor, step);
  }
}

}  // namespace

void StartBeside(entityStrategyPinataAnimalInst_s* strategy, Run& run, const Program& program, int32_t step) {
  const StepKind kind = program.steps[step].kind;
  StopThose(strategy, run, program, [&](const Beside& beside) { return beside.step == step || (kind != StepKind::kEffect && KindOf(program, beside) == kind); });
  Start(strategy, program, run.beside.emplace_back(Beside{.step = step, .left = program.steps[step].timeMax}));
}

void TickBeside(entityStrategyPinataAnimalInst_s* strategy, Run& run, const Program& program, float seconds) {
  StopThose(strategy, run, program, [&](Beside& beside) {
    if (program.steps[beside.step].timeMax <= 0.0f) {
      return false;
    }
    beside.left -= seconds;
    return beside.left <= 0.0f;
  });
}

void StopBeside(entityStrategyPinataAnimalInst_s* strategy, Run& run, const Program& program) {
  StopThose(strategy, run, program, [](const Beside&) { return true; });
}

bool IsBeside(const Step& step) {
  return step.kind == StepKind::kEffect || step.kind == StepKind::kSound || step.kind == StepKind::kSay;
}

void ForgetBeside(Run& run, const Program& program) {
  for (const Beside& beside : run.beside) {
    if (KindOf(program, beside) == StepKind::kSay) {
      ui::uiSpeechBubbleSmallClose(beside.shown);
    }
  }
  run.beside.clear();
}

std::vector<Beside> SavedBeside(const Run& run, const Program& program) {
  std::vector<Beside> saved;
  std::ranges::copy_if(run.beside, std::back_inserter(saved), [&program](const Beside& beside) { return program.steps[beside.step].endless || program.steps[beside.step].timeMax > 0.0f; });
  return saved;
}

void RestartBeside(entityStrategyPinataAnimalInst_s* strategy, Run& run, const Program& program) {
  for (Beside& beside : run.beside) {
    Start(strategy, program, beside);
  }
}

}  // namespace detip::native::entity::custom
