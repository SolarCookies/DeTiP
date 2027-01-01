// dormant_lists_check: what a garden's lists hold of the objects whose mod is missing (docs/native_tags.md 3.6), tried on
// real gardens without a running game. Any species or thing can stand for a mod's: for each key a garden's objects have,
// the garden is read as if that key alone were missing, and once as if every animal's were. What the game would then read
// must hold:
//
// - no place in a list that names something left out, but in the lists the game keeps such places in;
// - as many places in each list as its size says;
// - no use of a food left with an animal that is left out;
// - no linked list with a gap: what follows or precedes in one is there, as it was before;
// - with every key there, the save as it was.
//
// Usage: dormant_lists_check [--names] <a garden's save.txt or @a file that lists some>... Prints a line for each garden,
// with --names also the single pointers that are read as none, by name and number. Exits 0 when every check holds, 1 when
// any fails and 77 without a garden.

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "game/gl/gl_mem/gl_mem.h"
#include "game/serialise/serialise.h"
#include "game/skeleton/skeleton.h"
#include "game/tags/tags.h"
#include "game/tags/tags_dormant.h"
#include "game/tags/tags_save.h"
#include "game/thread/thread.h"
#include "platform/platform_thread.h"

namespace {

namespace fs = std::filesystem;
namespace native = detip::native;
namespace serialise = detip::native::serialise;
namespace tags = detip::native::tags;

using Node = serialise::serialiseTreeNode_s;
using Numbers = std::set<uint32_t>;

constexpr int kSkipped = 77;
constexpr std::string_view kAnimalKeys = "tip:Animal_";
constexpr std::string_view kGone = "gone:";

// What a save's own data begins with, after the player's header in the file: the size of its header and its mark
// (serialise_savedata.h).
constexpr std::array<uint8_t, 8> kSaveStart{0, 0, 0, 0x28, 0, 0, 0x04, 0xD2};

int gFailures = 0;

uint16_t HashOf(const char* name) {
  return static_cast<uint16_t>(native::skeleton::meGetVariableNameHash(name));
}

uint32_t WordOf(const Node& node) {
  uint32_t word = 0;
  if (node.data != nullptr) {
    std::memcpy(&word, node.data.get(), sizeof(word));
  }
  return word;
}

// Every node under one, with the node it is in.
void ForEach(const Node& parent, const std::function<void(const Node& node, const Node& parent)>& visit) {
  for (const Node* child = parent.firstChild; child != nullptr; child = child->nextSibling) {
    visit(*child, parent);
    ForEach(*child, visit);
  }
}

const Node* ChildNamed(const Node& parent, uint16_t name) {
  for (const Node* child = parent.firstChild; child != nullptr; child = child->nextSibling) {
    if (child->variableNameHash == name) {
      return child;
    }
  }
  return nullptr;
}

// The keys of a section's own tags.
std::set<std::string> OwnKeys(const Node& section, const tags::LoadDictionary& dictionary) {
  std::set<std::string> keys;
  ForEach(section, [&](const Node& node, const Node&) {
    if (node.type == serialise::kNodeTagIdentity) {
      keys.insert(dictionary.KeyOf(static_cast<int32_t>(WordOf(node))));
    }
  });
  keys.erase("");
  return keys;
}

// What the checks look at in a garden that is read without some of its objects.
struct Reading {
  std::map<uint16_t, uint32_t> single;  // the single pointers read as none, by their names
  uint32_t places = 0;                  // the places in lists that still name something left out
  uint32_t wrongSizes = 0;
  uint32_t gaps = 0;
};

class Reader {
 public:
  Reader(const Node& sections, const std::set<const Node*>& leftOut) : sections_(sections), leftOut_(leftOut) {
    for (const Node* section = sections.firstChild; section != nullptr; section = section->nextSibling) {
      Numbers& numbers = leftOut.contains(section) ? gone_ : there_;
      ForEach(*section, [&numbers](const Node& node, const Node&) {
        if (serialise::IsStructureType(node.type) && WordOf(node) != 0) {
          numbers.insert(WordOf(node));
        }
      });
    }
  }

  Reading Read() {
    for (const Node* section = sections_.firstChild; section != nullptr; section = section->nextSibling) {
      if (!leftOut_.contains(section)) {
        Look(*section, nullptr, false);
      }
    }
    return reading_;
  }

 private:
  // list: the header of the list whose place this is in, if any.
  void Look(const Node& parent, const Node* list, bool keeps) {
    const Node* header = nullptr;
    for (const Node* child = parent.firstChild; child != nullptr; child = child->nextSibling) {
      if (child->type == serialise::kNodePointerRef) {
        LookAtPointer(*child, list, keeps);
        continue;
      }
      if (child->variableNameHash == kPlace) {
        Look(*child, header != nullptr ? header : list, header != nullptr ? Keeps(*header) : keeps);
        continue;
      }
      if (child->type == serialise::kNodeStructurePush && header != nullptr && header->nextSibling == child) {
        Look(*child, header, Keeps(*header));
        continue;
      }
      const Node* const size = ChildNamed(*child, kSize);
      header = child->type == serialise::kNodeStructure && size != nullptr ? child : header;
      if (header == child && WordOf(*size) != PlacesAfter(*child)) {
        ++reading_.wrongSizes;
      }
      Look(*child, list, keeps);
    }
  }

  void LookAtPointer(const Node& pointer, const Node* list, bool keeps) {
    const uint32_t number = WordOf(pointer);
    if ((pointer.variableNameHash == kNext || pointer.variableNameHash == kPrevious) && number != 0 && !there_.contains(number)) {
      ++reading_.gaps;
    }
    if (!gone_.contains(number)) {
      return;
    }
    if (list != nullptr && !keeps) {
      ++reading_.places;
    } else {
      ++reading_.single[pointer.variableNameHash];
    }
  }

  static bool Keeps(const Node& header) {
    return header.variableNameHash == kInUse || header.variableNameHash == kHistory || header.variableNameHash == kPaths;
  }

  static uint32_t PlacesAfter(const Node& header) {
    const Node* place = header.nextSibling;
    if (place != nullptr && place->type == serialise::kNodeStructurePush && place->firstChild != nullptr && place->firstChild->variableNameHash == kPlace) {
      place = place->firstChild;
    }
    uint32_t places = 0;
    for (; place != nullptr && place->variableNameHash == kPlace; place = place->nextSibling) {
      ++places;
    }
    return places;
  }

  static inline const uint16_t kPlace = HashOf("ListItem");
  static inline const uint16_t kSize = HashOf("listSize");
  static inline const uint16_t kNext = HashOf("_nextPtr");
  static inline const uint16_t kPrevious = HashOf("_prevPtr");
  static inline const uint16_t kInUse = HashOf("inUse");
  static inline const uint16_t kHistory = HashOf("history");
  static inline const uint16_t kPaths = HashOf("pathList");

  const Node& sections_;
  const std::set<const Node*>& leftOut_;
  Numbers gone_;
  Numbers there_;
  Reading reading_;
};

// The node the garden's sections hang under: the parent of the push the first section is in.
Node* SectionsOf(Node* root) {
  for (Node* child = root->firstChild; child != nullptr; child = child->nextSibling) {
    if (child->type == serialise::kNodeStructurePush && child->firstChild != nullptr) {
      return child;
    }
  }
  return nullptr;
}

class Garden {
 public:
  explicit Garden(const fs::path& path) : name_(path.string()) {
    std::ifstream file(path, std::ios::binary);
    bytes_.assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
    bytes_.erase(bytes_.begin(), std::search(bytes_.begin(), bytes_.end(), kSaveStart.begin(), kSaveStart.end()));
  }

  bool Check(std::map<uint16_t, uint32_t>* single) {
    serialise::serialiseTree_s* const tree = serialise::meLoadSaveData(bytes_.data(), bytes_.size());
    Node* const sections = tree != nullptr ? SectionsOf(tree->rootNode) : nullptr;
    if (sections == nullptr || !tags::ReadDictionary(tree->rootNode, &entries_)) {
      std::printf("  %s: no garden, or one without the names of its things: left out\n", name_.c_str());
      if (tree != nullptr) {
        serialise::serialiseTreeDestroy(tree);
      }
      return false;
    }
    const tags::LoadDictionary all(entries_);
    std::set<std::string> keys;
    for (const Node* section = sections->firstChild; section != nullptr; section = section->nextSibling) {
      keys.merge(OwnKeys(*section, all));
    }
    // A garden has gaps of its own: links to what is not saved.
    before_ = Reader(*sections, {}).Read();
    serialise::serialiseTreeDestroy(tree);

    std::set<std::string> animals;
    for (const std::string& key : keys) {
      // The background is the scene's: a garden without it is none.
      if (key.find("Background") == std::string::npos) {
        ReadWithout({key}, single);
      }
      if (key.starts_with(kAnimalKeys)) {
        animals.insert(key);
      }
    }
    ReadWithout(animals, single);
    std::printf("  %s: read without each of %zu things, %u places taken out of lists\n", name_.c_str(), keys.size(), placesTaken_);
    return true;
  }

 private:
  void ReadWithout(const std::set<std::string>& missing, std::map<uint16_t, uint32_t>* single) {
    std::vector<tags::DictionaryEntry> entries = entries_;
    for (tags::DictionaryEntry& entry : entries) {
      if (missing.contains(entry.key)) {
        entry.key = std::string(kGone) + entry.key.substr(entry.key.find(':') + 1);
      }
    }
    const tags::LoadDictionary dictionary(entries);
    serialise::serialiseTree_s* const tree = serialise::meLoadSaveData(bytes_.data(), bytes_.size());
    Node* const sections = SectionsOf(tree->rootNode);
    tags::DormantList dormant;
    dormant.Survey(sections, dictionary);
    dormant.LeaveLists(sections, dictionary);
    std::set<const Node*> leftOut;
    uint32_t meals = 0;
    for (Node* section = sections->firstChild; section != nullptr; section = section->nextSibling) {
      if (ComesBack(*section, dictionary)) {
        continue;
      }
      if (dormant.KeepIfDormant(section, 0, dictionary)) {
        leftOut.insert(section);
        ForEach(*section, [&meals](const Node& node, const Node&) { meals += (node.variableNameHash == kFoodInUse || node.variableNameHash == kNextFoodInUse) && WordOf(node) != 0 ? 1u : 0u; });
      }
    }
    const Reading reading = Reader(*sections, leftOut).Read();
    serialise::serialiseTreeDestroy(tree);
    placesTaken_ += dormant.PlacesLeft();
    for (const auto& [name, count] : reading.single) {
      (*single)[name] += count;
    }
    const std::string without = missing.size() == 1 ? *missing.begin() : std::to_string(missing.size()) + " species";
    Report(reading.places == 0, without, "places in lists name what is not there", reading.places);
    Report(reading.wrongSizes <= before_.wrongSizes, without, "lists have another size than they say", reading.wrongSizes);
    Report(meals == 0, without, "uses of food are left with who is not there", meals);
    Report(reading.gaps <= before_.gaps, without, "links lead to what is not there", reading.gaps);
  }

  // Whether a section was dormant in the save and has all its things now. Making it asks the budget, for which there is no
  // game here.
  static bool ComesBack(const Node& section, const tags::LoadDictionary& dictionary) {
    static const uint16_t kMark = HashOf(tags::DormantList::kMarkName);
    bool marked = false;
    ForEach(section, [&marked](const Node& node, const Node&) { marked = marked || node.variableNameHash == kMark; });
    return marked && std::ranges::none_of(OwnKeys(section, dictionary), [](const std::string& key) { return key.starts_with(kGone); });
  }

  void Report(bool holds, const std::string& without, const char* what, uint32_t count) const {
    if (!holds) {
      ++gFailures;
      std::printf("FAILED: %s without %s: %u %s\n", name_.c_str(), without.c_str(), count, what);
    }
  }

  static inline const uint16_t kFoodInUse = HashOf("hasOpenedFoodSourceRef");
  static inline const uint16_t kNextFoodInUse = HashOf("hasOpenedIntendedFoodSourceRef");

  std::string name_;
  std::vector<uint8_t> bytes_;
  std::vector<tags::DictionaryEntry> entries_;
  Reading before_;
  uint32_t placesTaken_ = 0;
};

std::vector<fs::path> GardensOf(int argc, char** argv, bool* names) {
  std::vector<fs::path> gardens;
  for (int i = 1; i < argc; ++i) {
    const std::string_view argument = argv[i];
    if (argument == "--names") {
      *names = true;
    } else if (argument.starts_with('@')) {
      std::ifstream list{fs::path(argument.substr(1))};
      for (std::string line; std::getline(list, line);) {
        gardens.emplace_back(line);
      }
    } else {
      gardens.emplace_back(argument);
    }
  }
  return gardens;
}

}  // namespace

int main(int argc, char** argv) {
  bool names = false;
  const std::vector<fs::path> gardens = GardensOf(argc, argv, &names);
  if (gardens.empty()) {
    std::printf("dormant_lists_check: no garden given\n");
    return kSkipped;
  }
  native::platform::SetCurrentThreadSlot(0);
  native::thread::threadMsgInit();
  native::gl::glMemInit();
  std::string error;
  if (!tags::Freeze({}, &error)) {
    std::printf("dormant_lists_check: %s\n", error.c_str());
    return 1;
  }
  uint32_t read = 0;
  std::map<uint16_t, uint32_t> single;
  for (const fs::path& garden : gardens) {
    read += Garden(garden).Check(&single) ? 1u : 0u;
  }
  if (names) {
    for (const auto& [name, count] : single) {
      std::printf("  0x%04x read as none %u times\n", name, count);
    }
  }
  if (gFailures != 0) {
    std::printf("dormant_lists_check: %d checks failed\n", gFailures);
    return 1;
  }
  std::printf("dormant_lists_check: every check holds for %u gardens\n", read);
  return read != 0 ? 0 : kSkipped;
}
