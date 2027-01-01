#include "game/modding/models/model_wildcards.h"

#include <algorithm>
#include <cstdint>
#include <format>
#include <string_view>

#include "fabric/names.h"

namespace detip::native::modding::models {

using namespace assets::authored;

namespace {

// The model's switches of the three: what a romance gives one by chance, then the two that a romance of two wildcards does.
constexpr std::array<uint32_t, kWildcards> kSwitches = {10, 20, 21};

constexpr std::string_view kPrefix = "wildcard";
constexpr std::string_view kNormal = "_normal";

const GltfNode* MeshNamed(const GltfFile& file, std::string_view name) {
  const auto found = std::ranges::find_if(file.nodes, [name](const GltfNode& node) { return node.mesh != kNone && fabric::Lower(node.name) == fabric::Lower(name); });
  return found != file.nodes.end() ? &*found : nullptr;
}

bool Has(const std::vector<std::string>& names, std::string_view name) {
  return std::ranges::any_of(names, [name](const std::string& each) { return fabric::Lower(each) == fabric::Lower(name); });
}

}  // namespace

Wildcards WildcardsByName(const GltfFile& file) {
  Wildcards wildcards;
  for (const GltfNode& node : file.nodes) {
    const std::string name = fabric::Lower(node.name);
    if (node.mesh == kNone || !name.starts_with(kPrefix) || name.size() == kPrefix.size()) {
      continue;
    }
    const size_t which = static_cast<size_t>(name[kPrefix.size()]) - '1';
    if (which >= kWildcards) {
      continue;
    }
    wildcards[which].show.push_back(node.name);
    const size_t part = name.find_first_not_of("_ .-", kPrefix.size() + 1);
    if (const GltfNode* const normal = part != std::string::npos ? MeshNamed(file, name.substr(part) + std::string(kNormal)) : nullptr; normal != nullptr) {
      wildcards[which].hide.push_back(normal->name);
    }
  }
  return wildcards;
}

std::vector<std::vector<ModelSwitch>> ShownWhen(const GltfFile& file, const Wildcards& wildcards, std::vector<std::string>& notes) {
  std::vector<std::vector<ModelSwitch>> shown(file.nodes.size());
  for (size_t which = 0; which < kWildcards; ++which) {
    for (const auto* const names : {&wildcards[which].show, &wildcards[which].hide}) {
      for (const std::string& name : *names) {
        if (MeshNamed(file, name) == nullptr) {
          notes.push_back(std::format("it has no mesh \"{}\", which its wildcard {} names", name, which + 1));
        }
      }
    }
  }
  for (size_t n = 0; n < file.nodes.size(); ++n) {
    const GltfNode& node = file.nodes[n];
    if (node.mesh == kNone) {
      continue;
    }
    // What one wildcard shows is on no other, so its own switch says all.
    const auto own = std::ranges::find_if(wildcards, [&node](const WildcardParts& each) { return Has(each.show, node.name); });
    if (own != wildcards.end()) {
      shown[n].push_back({.id = kSwitches[static_cast<size_t>(own - wildcards.begin())], .on = 1});
      if (std::any_of(own + 1, wildcards.end(), [&node](const WildcardParts& each) { return Has(each.show, node.name); })) {
        notes.push_back(std::format("mesh \"{}\" is shown by two wildcards, and only the first has it: give the other a copy", node.name));
      }
      continue;
    }
    for (size_t which = 0; which < kWildcards; ++which) {
      if (Has(wildcards[which].hide, node.name)) {
        shown[n].push_back({.id = kSwitches[which], .on = 0});
      }
    }
  }
  return shown;
}

}  // namespace detip::native::modding::models
