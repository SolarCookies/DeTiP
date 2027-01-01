#include "game/modding/ui/ui_clips.h"

#include <algorithm>

#include "fabric/names.h"

namespace detip::native::modding::ui {

namespace {

constexpr std::string_view kModelType = "model";
constexpr std::string_view kClipType = "anim";
constexpr std::string_view kModelPrefix = "aid_model_";
constexpr std::string_view kClipPrefix = "aid_anim_";
constexpr std::string_view kDefault = "default";

// A name without the prefix, in lower case.
std::string Rest(std::string_view name, std::string_view prefix) {
  std::string rest = fabric::Lower(name);
  return rest.starts_with(prefix) ? rest.substr(prefix.size()) : std::string();
}

// A name without its last word, empty when it has one word only.
std::string WithoutLastWord(const std::string& name) {
  const size_t last = name.rfind('_');
  return last == std::string::npos ? std::string() : name.substr(0, last);
}

}  // namespace

void ClipIndex::Build(std::span<const fabric::ui::LibraryItem> items) {
  models_.clear();
  clips_.clear();
  for (const fabric::ui::LibraryItem& item : items) {
    const std::string name = item.kind == kModelType ? Rest(item.name, kModelPrefix) : std::string();
    if (name.empty()) {
      continue;
    }
    models_[name] = item.name;
    // The "default" one stands for a name that many models begin with.
    const std::string stem = WithoutLastWord(name);
    if (!stem.empty() && (name.ends_with(kDefault) || !models_.contains(stem))) {
      models_[stem] = item.name;
    }
  }
  for (const fabric::ui::LibraryItem& item : items) {
    if (item.kind != kClipType) {
      continue;
    }
    if (std::string stem = StemOf(item.name); !stem.empty()) {
      clips_[std::move(stem)].push_back(item.name);
    }
  }
  for (auto& [stem, clips] : clips_) {
    std::sort(clips.begin(), clips.end());
  }
}

std::string ClipIndex::StemOf(std::string_view clip) const {
  std::string stem = Rest(clip, kClipPrefix);
  while (!stem.empty() && !models_.contains(stem)) {
    stem = WithoutLastWord(stem);
  }
  return stem;
}

std::vector<std::string> ClipIndex::ClipsOf(std::string_view model) const {
  const std::string name = Rest(model, kModelPrefix);
  std::vector<std::string> clips;
  for (const std::string& stem : {name, WithoutLastWord(name)}) {
    if (const auto found = clips_.find(stem); found != clips_.end()) {
      clips.insert(clips.end(), found->second.begin(), found->second.end());
    }
  }
  return clips;
}

std::string ClipIndex::ModelOf(std::string_view clip) const {
  const auto found = models_.find(StemOf(clip));
  return found != models_.end() ? found->second : std::string();
}

}  // namespace detip::native::modding::ui
