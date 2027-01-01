// mod_saves_check: the mod tags inside the bytes a save keeps whole (docs/native_tags.md 3.9), and the things that wait for
// a missing mod. A mod's tag gets another number when the set of mods changes, so each check saves, puts other numbers
// into the saved bytes, as another numbering would have left them, or another mod's name into the saved keys, as if the
// mod had gone, and loads:
//
// - a tag in a packed message: any tag there is is written and read at any bit;
// - the profile's description: a history event, a fight's alert and a most valuable pinata get their numbers back by
//   key; those of a missing mod are kept and saved again, and come back with it;
// - a crate's stored create params: every tag in a pinata's is found, by its role;
// - the profile's section: what it keeps of the raw tags is read back, and one without them stays as it was;
// - a crate and the avatar packed in it: both wait when the avatar's mod is missing, and still name each other when they
//   are saved again;
// - a tree and the bud that grows on it: the bud waits with its tree, a fallen one does not, and a tree does not wait for
//   its buds;
// - what the lists of others hold of an object that waits: its places are gone before anything is made, with the counts
//   beside them, and the rest of each list is as it was.
//
// Usage: mod_saves_check. Exits 0 when every check holds, 1 when any fails.

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <format>
#include <string>
#include <string_view>
#include <vector>

#include "game/actor/actor_mind.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_pending.h"
#include "game/desc/desc.h"
#include "game/desc/desc_tags.h"
#include "game/ds/ds_list.h"
#include "game/ds/ds_list2.h"
#include "game/ds/ds_serialise.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_crate/entity_avatar_pinata_crate_tags.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_path.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/net/net_pack.h"
#include "game/pinataactor/pinataactor_accessory_types.h"
#include "game/player/player_types.h"
#include "game/requirements/requirements_types.h"
#include "game/serialise/serialise.h"
#include "game/skeleton/skeleton.h"
#include "game/tags/tags.h"
#include "game/tags/tags_dormant.h"
#include "game/tags/tags_raw.h"
#include "game/tags/tags_save.h"
#include "game/thread/thread.h"
#include "game/ui/ui_game_alert_types.h"
#include "platform/platform_thread.h"

namespace {

namespace native = detip::native;
namespace desc = detip::native::desc;
namespace ds = detip::native::ds;
namespace player = detip::native::player;
namespace serialise = detip::native::serialise;
namespace tags = detip::native::tags;
namespace ui = detip::native::ui;

int gFailures = 0;

void Check(bool condition, const std::string& what) {
  if (!condition) {
    ++gFailures;
    std::printf("FAILED: %s\n", what.c_str());
  }
}

// The mods' keys, and names of the same length no mod has, which stand for them once their mod is gone.
constexpr std::string_view kMothKey = "demo:Animal_moth";
constexpr std::string_view kNewtKey = "demo:Animal_newt";
constexpr std::string_view kGoneMothKey = "gone:Animal_moth";
const tags::ModInfo kMod{"demo", "1.0"};
constexpr int32_t kOtherNumber = 2999;  // what another numbering gave a tag
constexpr int32_t kEmptySlot = 1903;    // no accessory

int32_t gMoth = tags::kNoTag;
int32_t gNewt = tags::kNoTag;
int32_t gWorm = tags::kNoTag;

void FreezeModTags() {
  gWorm = tags::Table().Find("tip:Animal_worm");
  const std::vector<tags::ModTag> list = {{std::string(kMothKey), 0, &kMod, gWorm}, {std::string(kNewtKey), 0, &kMod, gWorm}};
  std::string error;
  Check(tags::Freeze(list, &error), "the registry takes the mod tags: " + error);
  gMoth = tags::Find(kMothKey);
  gNewt = tags::Find(kNewtKey);
}

int32_t WordAt(const std::vector<uint8_t>& bytes, size_t at) {
  int32_t word = 0;
  if (at + sizeof(word) <= bytes.size()) {
    std::memcpy(&word, bytes.data() + at, sizeof(word));
  }
  return word;
}

void SetWord(uint8_t* bytes, size_t at, int32_t word) {
  std::memcpy(bytes + at, &word, sizeof(word));
}

// Every place a key is in the saved bytes given another of the same length.
std::vector<uint8_t> WithKey(std::vector<uint8_t> bytes, std::string_view from, std::string_view to) {
  for (auto at = std::search(bytes.begin(), bytes.end(), from.begin(), from.end()); at != bytes.end(); at = std::search(at, bytes.end(), from.begin(), from.end())) {
    std::copy(to.begin(), to.end(), at);
  }
  return bytes;
}

bool Holds(const std::vector<uint8_t>& bytes, std::string_view key) {
  return std::search(bytes.begin(), bytes.end(), key.begin(), key.end()) != bytes.end();
}

// Whether every bit of a message outside the tag entry at `bit` is still set.
bool OnlyEntryWritten(const uint8_t (&message)[16], uint32_t bit) {
  for (uint32_t i = 0; i < sizeof(message) * 8; ++i) {
    const bool inEntry = i >= bit && i < bit + native::net::kTagEntryBits;
    if (!inEntry && (message[i / 8] >> (7 - i % 8) & 1) == 0) {
      return false;
    }
  }
  return true;
}

void CheckPackedTags() {
  uint8_t message[16];
  for (const int32_t tag : {0, 1, gWorm, gMoth, tags::End() - 1}) {
    for (uint32_t bit = 0; bit < 40; ++bit) {
      std::memset(message, 0xFF, sizeof(message));
      native::net::netPackTagTo(message, tag, bit);
      Check(native::net::netPackTagFrom(message, bit) == tag, std::format("tag {} is read back at bit {}", tag, bit));
      Check(OnlyEntryWritten(message, bit), std::format("tag {} at bit {} leaves what is beside it", tag, bit));
    }
  }
}

// A description as a profile saves it: three history events, a fight, a first sighting and the most valuable lists.
constexpr size_t kEventTag = desc::kDescData + 8;
constexpr size_t kFightTagB = desc::kDescData + offsetof(ui::uiGameAlertSavedFight_s, tagB);
constexpr size_t kSightingTag = desc::kDescData + offsetof(ui::uiGameAlertSavedFirstSighting_s, tag);
constexpr size_t kValuableEntry = desc::kDescData + 2 * sizeof(player::playerMVPSavedList_s) + sizeof(player::playerMVPEntry_s);
constexpr size_t kValuableTag = kValuableEntry + offsetof(player::playerMVPEntry_s, tag);

void AddDescription(desc::descList_s* list) {
  for (const int32_t tag : {gWorm, gMoth, gNewt}) {
    SetWord(desc::descComAdd(list, 6, 9), kEventTag, tag);
  }
  uint8_t* const fight = desc::descComAdd(list, 14, 3);
  SetWord(fight, desc::kDescData, static_cast<int32_t>(ui::kSavedAlertFight));
  SetWord(fight, desc::kDescData + offsetof(ui::uiGameAlertSavedFight_s, tagA), gWorm);
  SetWord(fight, kFightTagB, gMoth);
  uint8_t* const sighting = desc::descComAdd(list, 15, 3);
  SetWord(sighting, desc::kDescData, static_cast<int32_t>(ui::kSavedAlertFirstSighting));
  SetWord(sighting, kSightingTag, gNewt);
  uint8_t* const valuable = desc::descComAdd(list, 18, 3);
  std::memset(valuable + kValuableEntry, 0x5A, sizeof(player::playerMVPEntry_s::globalId));
  SetWord(valuable, kValuableTag, gMoth);
}

// The components of a description by type, in order.
std::vector<std::vector<uint8_t>> Components(const uint8_t* list, uint32_t type) {
  std::vector<std::vector<uint8_t>> found;
  for (const uint8_t* at = list; reinterpret_cast<const desc::descHeader_s*>(at)->type != 0; at += reinterpret_cast<const desc::descHeader_s*>(at)->size) {
    if (reinterpret_cast<const desc::descHeader_s*>(at)->type == type) {
      found.emplace_back(at, at + reinterpret_cast<const desc::descHeader_s*>(at)->size);
    }
  }
  return found;
}

void CheckDescription() {
  desc::descList_s list{};
  AddDescription(&list);
  uint32_t size = 0;
  desc::desc_meCountEntries(list.components, &size);
  const std::vector<uint8_t> whole(list.components.get(), list.components.get() + size + desc::kDescData);
  const std::vector<uint8_t> kept = desc::descTagsSave(whole.data());
  Check(!kept.empty(), "a description with mod tags keeps their keys");
  Check(desc::descTagsLoad(whole.data(), kept) == whole, "a description read with the same mods is as it was");

  // The same profile as another numbering saved it.
  std::vector<uint8_t> renumbered = whole;
  for (size_t at = 0; at + 4 <= renumbered.size(); at += 4) {
    if (WordAt(renumbered, at) == gMoth || WordAt(renumbered, at) == gNewt) {
      SetWord(renumbered.data(), at, WordAt(renumbered, at) == gMoth ? kOtherNumber : gMoth);
    }
  }
  Check(renumbered != whole && desc::descTagsLoad(renumbered.data(), kept) == whole, "a description saved under other numbers gets this set's");

  // The moth's mod gone: its event and its fight wait, its place on the list names no species.
  const std::vector<uint8_t> goneKept = WithKey(kept, kMothKey, kGoneMothKey);
  const std::vector<uint8_t> without = desc::descTagsLoad(whole.data(), goneKept);
  Check(Components(without.data(), 6).size() == 2 && Components(without.data(), 14).empty() && Components(without.data(), 15).size() == 1, "what is about a missing mod's species is left out");
  Check(WordAt(Components(without.data(), 18).front(), kValuableTag) == tags::kNullTag, "a most valuable pinata of a missing mod keeps its place without its tag");
  const std::vector<uint8_t> keptWithout = desc::descTagsSave(without.data());
  Check(Holds(keptWithout, kGoneMothKey), "the profile saved without the mod still has its key");
  const std::vector<uint8_t> twice = desc::descTagsLoad(without.data(), keptWithout);
  Check(twice == without && desc::descTagsSave(twice.data()) == keptWithout, "and saved again without it, the same");

  // The mod back.
  const std::vector<uint8_t> back = desc::descTagsLoad(without.data(), WithKey(keptWithout, kGoneMothKey, kMothKey));
  const std::vector<std::vector<uint8_t>> events = Components(back.data(), 6);
  Check(events.size() == 3 && std::any_of(events.begin(), events.end(), [](const std::vector<uint8_t>& event) { return WordAt(event, kEventTag) == gMoth; }), "the history event comes back with the mod");
  Check(Components(back.data(), 14).size() == 1 && WordAt(Components(back.data(), 14).front(), kFightTagB) == gMoth, "and the fight's alert");
  Check(WordAt(Components(back.data(), 18).front(), kValuableTag) == gMoth, "and the most valuable pinata's tag");

  // A profile from before the keys, read with fewer mods: its numbers name nothing.
  const std::vector<uint8_t> old = desc::descTagsLoad(renumbered.data(), {});
  Check(Components(old.data(), 6).size() == 2 && Components(old.data(), 14).empty(), "a number no key was saved for and no tag has is left out");
  desc::descTagsClear();
  Check(desc::descTagsSave(nullptr).empty(), "another player has nothing of the last one's");
  native::gl::glMemFree(list.components.get());
}

void CheckCrateParams() {
  using Params = native::pinataactor::pinataactorDOV2CreateParams_s;
  std::vector<uint64_t> room(sizeof(Params) / sizeof(uint64_t) + 1);
  auto* const params = reinterpret_cast<Params*>(room.data());
  auto* const generic = reinterpret_cast<native::obj::objNetSyncCreateParams_s*>(params);
  generic->versionNumber = native::obj::kNetSyncVersion2;
  generic->defId = 19;
  generic->size = sizeof(Params);
  params->spawnTag = gMoth;
  params->tag = gMoth;
  std::fill(std::begin(params->accessoryTags), std::end(params->accessoryTags), kEmptySlot);
  params->accessoryTags[3] = gNewt;
  params->transmutedFrom = gNewt;
  params->memoryCount = 2;
  auto* const memories = reinterpret_cast<native::requirements::requirementsMemory_s*>(params->memories);
  memories[0].tag = gWorm;
  memories[1].tag = gNewt;
  tags::RawTags found = native::entity::CrateParamsTags(generic);
  Check(found.size() == 5, std::format("the five mod tags of a stored pinata are found, not {}", found.size()));
  Check(std::count_if(found.begin(), found.end(), [](const tags::RawTag& tag) { return tag.role == tags::RawRole::kOwn && tag.key == kMothKey; }) == 2, "two of them are its own");
  Check(tags::MissingOwnKey(found).empty(), "it can be made with its mod");

  for (tags::RawTag& tag : found) {
    tag.key = tag.key == kMothKey ? kNewtKey : kGoneMothKey;
  }
  tags::RestoreWords(reinterpret_cast<uint8_t*>(params), generic->size, found);
  Check(params->tag == gNewt && params->accessoryTags[3] == kEmptySlot && params->transmutedFrom == tags::kNullTag && memories[0].tag == gWorm && memories[1].tag == tags::kNullTag, "each gets its key's number, or its role's none");
  generic->versionNumber = 1;
  Check(native::entity::CrateParamsTags(generic).empty(), "the console's params name no mod tags");
}

void CheckProfileSection() {
  std::vector<uint8_t> plain;
  tags::AppendProfileSection(plain, tags::SaveDictionary());
  std::vector<uint8_t> none;
  tags::AppendProfileSection(none, tags::SaveDictionary(), tags::ProfileRawTags());
  Check(none == plain, "a profile without raw tags is saved as before");
  const tags::ProfileRawTags raw{{1, 2, 3}, {4, 5}};
  std::vector<uint8_t> with;
  tags::AppendProfileSection(with, tags::SaveDictionary(), raw);
  tags::ProfileRawTags read;
  tags::ReadProfileSection(with.data(), static_cast<uint32_t>(with.size()), &read);
  Check(read.description == raw.description && read.crates == raw.crates, "the raw tags come back with the profile");
}

// A crate's section and the packed avatar's, as far as the dormant objects look at them.
struct Avatar {
  int32_t tag = 0;
  int32_t locator = 0;  // a place of its model, saved as an address
  native::Ptr<int32_t> standsAt;
};

struct Unit {
  native::Ptr<Avatar> target;
};

struct Crate {
  int32_t tag = 0;
  Unit unit;
};

constexpr uint32_t kUnitNode = 0xFFFFB3BBu;  // entity_avatar_pinata_crate_serialise.cpp
constexpr uint32_t kThingNode = 6200;

int32_t SerialiseUnit(serialise::serialiseStream_s* stream, Unit* unit) {
  serialise::RWPointer(stream, &unit->target, "target");
  return 1;
}

int32_t SerialiseCrate(serialise::serialiseStream_s* stream, Crate* crate) {
  serialise::RWTagLeaveSuccess(stream, &crate->tag, "tag", tags::TagRole::kIdentity);
  serialise::RWStructure(stream, &crate->unit, "storageUnit", kUnitNode, 1u, SerialiseUnit);
  return 1;
}

int32_t SerialiseAvatar(serialise::serialiseStream_s* stream, Avatar* avatar) {
  serialise::RWTagLeaveSuccess(stream, &avatar->tag, "tag", tags::TagRole::kIdentity);
  serialise::RWPointer(stream, &avatar->standsAt, "standsAt");
  serialise::serialiseStreamRW_AddressX(stream, &avatar->locator, "locUnit");
  return 1;
}

std::vector<uint8_t> SavedBytes(serialise::serialiseStreamWrite_s* stream) {
  std::vector<uint8_t> bytes(serialise::serialiseStreamWriteGetSaveDataBytes(&stream->stream));
  serialise::serialiseStreamWriteRetrieveSaveData(&stream->stream, bytes.data());
  serialise::serialiseStreamWriteDestroy(stream);
  return bytes;
}

// The number of the first node of a type (a structure's, an address's or a pointer's) in a section of the tree.
uint32_t NumberOf(const serialise::serialiseTreeNode_s* node, uint32_t type) {
  if (node->data != nullptr && node->type == static_cast<uint16_t>(type)) {
    uint32_t number = 0;
    std::memcpy(&number, node->data.get(), sizeof(number));
    return number;
  }
  for (const serialise::serialiseTreeNode_s* child = node->firstChild; child != nullptr; child = child->nextSibling) {
    if (const uint32_t number = NumberOf(child, type); number != 0) {
      return number;
    }
  }
  return 0;
}

// The number a pointer of a name holds in a section of the tree.
uint32_t NumberNamed(const serialise::serialiseTreeNode_s* node, const char* name) {
  if (node->type == serialise::kNodePointerRef && node->data != nullptr && node->variableNameHash == static_cast<uint16_t>(native::skeleton::meGetVariableNameHash(name))) {
    uint32_t number = 0;
    std::memcpy(&number, node->data.get(), sizeof(number));
    return number;
  }
  for (const serialise::serialiseTreeNode_s* child = node->firstChild; child != nullptr; child = child->nextSibling) {
    if (const uint32_t number = NumberNamed(child, name); number != 0) {
      return number;
    }
  }
  return 0;
}

struct Sections {
  std::vector<serialise::serialiseTreeNode_s*> pushes;
};

Sections SectionsOf(const serialise::serialiseTreeNode_s* top) {
  Sections sections;
  for (serialise::serialiseTreeNode_s* child = top->firstChild; child != nullptr; child = child->nextSibling) {
    sections.pushes.push_back(child);
  }
  return sections;
}

void CheckPackedCrate() {
  Avatar avatar{.tag = gMoth};
  avatar.standsAt = &avatar.locator;
  Avatar neighbour{.tag = gWorm, .standsAt = nullptr};
  Crate crate{gWorm, {}};
  crate.unit.target = &avatar;

  tags::SaveDictionary dictionary;
  serialise::serialiseStreamWrite_s* write = serialise::serialiseStreamWriteCreate();
  {
    const tags::ScopedSave scope(&dictionary);
    serialise::serialiseStream_s* const stream = &write->stream;
    serialise::serialiseStreamRW_Push(stream);
    serialise::serialiseStreamRW_Push(stream);
    serialise::RWStructure(stream, &crate, "entity", kThingNode, 1u, SerialiseCrate);
    serialise::serialiseStreamRW_EndStructureX2(stream);
    serialise::serialiseStreamRW_Push(stream);
    serialise::RWStructure(stream, &neighbour, "entity", kThingNode, 1u, SerialiseAvatar);
    serialise::serialiseStreamRW_EndStructureX2(stream);
    serialise::serialiseStreamRW_Push(stream);
    serialise::RWStructure(stream, &avatar, "entity", kThingNode, 1u, SerialiseAvatar);
    serialise::serialiseStreamRW_EndStructureX2(stream);
    serialise::serialiseStreamRW_EndStructureX2(stream);
  }
  const std::vector<uint8_t> bytes = SavedBytes(write);
  std::vector<tags::DictionaryEntry> entries = dictionary.Entries();

  // With the mod nothing waits; without it the crate waits with the avatar, and their neighbour does not.
  tags::DormantList dormant;
  serialise::serialiseTree_s* tree = serialise::meLoadSaveData(bytes.data(), bytes.size());
  const Sections sections = SectionsOf(tree->rootNode->firstChild);
  Check(sections.pushes.size() == 3, "the save has its three sections");
  if (sections.pushes.size() != 3) {
    return;
  }
  const tags::LoadDictionary all(entries);
  dormant.Survey(tree->rootNode->firstChild, all);
  Check(std::none_of(sections.pushes.begin(), sections.pushes.end(), [&](serialise::serialiseTreeNode_s* push) { return dormant.KeepIfDormant(push, 4, all); }), "with the mod everything is made");
  for (tags::DictionaryEntry& entry : entries) {
    entry.key = entry.key == kMothKey ? std::string(kGoneMothKey) : entry.key;
  }
  const tags::LoadDictionary some(entries);
  dormant.Clear();
  dormant.Survey(tree->rootNode->firstChild, some);
  Check(dormant.KeepIfDormant(sections.pushes[0], 4, some), "a crate waits for the mod of what is packed in it");
  Check(!dormant.KeepIfDormant(sections.pushes[1], 4, some), "an avatar beside it is made");
  Check(dormant.KeepIfDormant(sections.pushes[2], 4, some), "the packed avatar waits");
  Check(dormant.Notices().size() == 1 && dormant.Notices().front().nameSpace == "gone" && dormant.Notices().front().objects == 2, "both wait for the same mod");
  serialise::serialiseTreeDestroy(tree);

  // Written again: the crate still names the avatar.
  tags::SaveDictionary again;
  write = serialise::serialiseStreamWriteCreate();
  {
    const tags::ScopedSave scope(&again);
    serialise::serialiseStream_s* const stream = &write->stream;
    dormant.BeginSave();
    serialise::serialiseStreamRW_Push(stream);
    for (const tags::DormantObject* object : dormant.ObjectsOfScene(4)) {
      serialise::serialiseStreamRW_Push(stream);
      dormant.WriteObject(stream, *object);
      serialise::serialiseStreamRW_EndStructureX2(stream);
    }
    serialise::serialiseStreamRW_EndStructureX2(stream);
  }
  const std::vector<uint8_t> rewritten = SavedBytes(write);
  tree = serialise::meLoadSaveData(rewritten.data(), rewritten.size());
  const Sections kept = SectionsOf(tree->rootNode->firstChild);
  Check(kept.pushes.size() == 2, "both are saved again");
  if (kept.pushes.size() == 2) {
    const uint32_t target = NumberOf(kept.pushes[0], serialise::kNodePointerRef);
    Check(target != 0 && target == NumberOf(kept.pushes[1], kThingNode), "and the crate names the avatar by its new number");
    const uint32_t place = NumberOf(kept.pushes[1], serialise::kNodePointerRef);
    Check(place != 0 && place == NumberOf(kept.pushes[1], serialise::kNodeAddress), "and the avatar names a place of its model by its new number");
  }
  const std::vector<tags::DictionaryEntry> named = again.Entries();
  Check(std::any_of(named.begin(), named.end(), [](const tags::DictionaryEntry& entry) { return entry.key == kGoneMothKey; }), "the save names the missing mod's key");
  serialise::serialiseTreeDestroy(tree);
}

// A tree's section and those of its buds, as far as the dormant objects look at them: the tree's part that made the bud
// names it, and the bud names the tree, that part and the place of the tree's model it hangs on.
struct Bud;

struct TreePart {
  native::Ptr<Bud> budAvatar;
};

struct Tree {
  int32_t tag = 0;
  int32_t locator = 0;
  TreePart part;
};

struct Bud {
  int32_t tag = 0;
  native::Ptr<int32_t> locUnit;
  native::Ptr<Tree> attachedToAvatar;
  native::Ptr<TreePart> owner;
};

constexpr uint32_t kPartNode = 6201;

int32_t SerialiseTreePart(serialise::serialiseStream_s* stream, TreePart* part) {
  serialise::RWPointer(stream, &part->budAvatar, "budAvatar");
  return 1;
}

int32_t SerialiseTree(serialise::serialiseStream_s* stream, Tree* tree) {
  serialise::RWTagLeaveSuccess(stream, &tree->tag, "tag", tags::TagRole::kIdentity);
  serialise::serialiseStreamRW_AddressX(stream, &tree->locator, "locUnit");
  serialise::RWStructure(stream, &tree->part, "part", kPartNode, 1u, SerialiseTreePart);
  return 1;
}

int32_t SerialiseBud(serialise::serialiseStream_s* stream, Bud* bud) {
  serialise::RWTagLeaveSuccess(stream, &bud->tag, "tag", tags::TagRole::kIdentity);
  serialise::RWPointer(stream, &bud->locUnit, "locUnit");
  serialise::RWPointer(stream, &bud->attachedToAvatar, "attachedToAvatar");
  serialise::RWPointer(stream, &bud->owner, "owner");
  return 1;
}

void CheckBudOfMissingTree() {
  Bud growing;
  growing.tag = gWorm;
  Bud fallen;
  fallen.tag = gWorm;
  Tree tree{.tag = gMoth, .part = {.budAvatar = &growing}};
  growing.locUnit = &tree.locator;
  growing.attachedToAvatar = &tree;
  growing.owner = &tree.part;

  tags::SaveDictionary dictionary;
  serialise::serialiseStreamWrite_s* write = serialise::serialiseStreamWriteCreate();
  {
    const tags::ScopedSave scope(&dictionary);
    serialise::serialiseStream_s* const stream = &write->stream;
    serialise::serialiseStreamRW_Push(stream);
    for (Bud* const bud : {&growing, &fallen}) {
      serialise::serialiseStreamRW_Push(stream);
      serialise::RWStructure(stream, bud, "entity", kThingNode, 1u, SerialiseBud);
      serialise::serialiseStreamRW_EndStructureX2(stream);
    }
    serialise::serialiseStreamRW_Push(stream);
    serialise::RWStructure(stream, &tree, "entity", kThingNode, 1u, SerialiseTree);
    serialise::serialiseStreamRW_EndStructureX2(stream);
    serialise::serialiseStreamRW_EndStructureX2(stream);
  }
  const std::vector<uint8_t> bytes = SavedBytes(write);
  const std::vector<tags::DictionaryEntry> entries = dictionary.Entries();
  serialise::serialiseTree_s* read = serialise::meLoadSaveData(bytes.data(), bytes.size());
  const Sections sections = SectionsOf(read->rootNode->firstChild);
  Check(sections.pushes.size() == 3, "the save has the two buds and the tree");
  if (sections.pushes.size() != 3) {
    serialise::serialiseTreeDestroy(read);
    return;
  }
  // Who waits when a key is missing: the growing bud, the fallen one, the tree.
  tags::DormantList dormant;
  const auto waiting = [&](std::string_view missingKey) {
    std::vector<tags::DictionaryEntry> without = entries;
    for (tags::DictionaryEntry& entry : without) {
      entry.key = entry.key == missingKey ? "gone" + entry.key.substr(entry.key.find(':')) : entry.key;
    }
    const tags::LoadDictionary loaded(without);
    dormant.Clear();
    dormant.Survey(read->rootNode->firstChild, loaded);
    std::vector<bool> waits;
    for (serialise::serialiseTreeNode_s* const push : sections.pushes) {
      waits.push_back(dormant.KeepIfDormant(push, 4, loaded));
    }
    return waits;
  };
  Check(waiting("") == std::vector<bool>{false, false, false}, "with every mod the tree and its buds are made");
  Check(waiting("tip:Animal_worm") == std::vector<bool>{true, true, false}, "a tree does not wait for the mod of its buds");
  Check(waiting(kMothKey) == std::vector<bool>{true, false, true}, "a bud waits for the mod of the tree it grows on, a fallen one does not");
  Check(dormant.Notices().size() == 1 && dormant.Notices().front().nameSpace == "gone" && dormant.Notices().front().objects == 2, "the tree and its bud wait for the same mod");
  serialise::serialiseTreeDestroy(read);

  // Written again without the mod: the two still name each other.
  tags::SaveDictionary again;
  write = serialise::serialiseStreamWriteCreate();
  {
    const tags::ScopedSave scope(&again);
    serialise::serialiseStream_s* const stream = &write->stream;
    dormant.BeginSave();
    serialise::serialiseStreamRW_Push(stream);
    for (const tags::DormantObject* object : dormant.ObjectsOfScene(4)) {
      serialise::serialiseStreamRW_Push(stream);
      dormant.WriteObject(stream, *object);
      serialise::serialiseStreamRW_EndStructureX2(stream);
    }
    serialise::serialiseStreamRW_EndStructureX2(stream);
  }
  const std::vector<uint8_t> rewritten = SavedBytes(write);
  read = serialise::meLoadSaveData(rewritten.data(), rewritten.size());
  const Sections kept = SectionsOf(read->rootNode->firstChild);
  Check(kept.pushes.size() == 2, "the bud and the tree are saved again");
  if (kept.pushes.size() == 2) {
    const serialise::serialiseTreeNode_s* const bud = kept.pushes[0];
    const serialise::serialiseTreeNode_s* const itsTree = kept.pushes[1];
    const auto names = [](const serialise::serialiseTreeNode_s* from, const char* pointer, uint32_t number) { return number != 0 && NumberNamed(from, pointer) == number; };
    Check(names(bud, "attachedToAvatar", NumberOf(itsTree, kThingNode)), "the bud names its tree by its new number");
    Check(names(bud, "owner", NumberOf(itsTree, kPartNode)), "and the part of the tree that made it");
    Check(names(bud, "locUnit", NumberOf(itsTree, serialise::kNodeAddress)), "and the place it hangs on");
    Check(names(itsTree, "budAvatar", NumberOf(bud, kThingNode)), "and that part names the bud");
  }
  serialise::serialiseTreeDestroy(read);
}

// An egg of the game's own tag, and a delivery that Storkos has yet to bring, each naming the species that hatches.
struct Egg {
  int32_t tag = tags::kNullTag;
  int32_t babyTag = tags::kNullTag;
};

int32_t SerialiseEgg(serialise::serialiseStream_s* stream, Egg* egg) {
  serialise::RWTagLeaveSuccess(stream, &egg->tag, "tag", tags::TagRole::kIdentity);
  serialise::RWTagLeaveSuccess(stream, &egg->babyTag, "babyTag");
  return 1;
}

int32_t SerialiseDelivery(serialise::serialiseStream_s* stream, Egg* egg) {
  serialise::RWTagLeaveSuccess(stream, &egg->babyTag, "babyTag");
  return 1;
}

void CheckEggOfMissingSpecies() {
  Egg ofMod{.tag = gWorm, .babyTag = gMoth};
  Egg ofGame{.tag = gWorm, .babyTag = gWorm};
  tags::SaveDictionary dictionary;
  serialise::serialiseStreamWrite_s* const write = serialise::serialiseStreamWriteCreate();
  {
    const tags::ScopedSave scope(&dictionary);
    serialise::serialiseStream_s* const stream = &write->stream;
    serialise::serialiseStreamRW_Push(stream);
    for (Egg* const egg : {&ofMod, &ofGame}) {
      serialise::serialiseStreamRW_Push(stream);
      serialise::RWStructure(stream, egg, "entity", kThingNode, 1u, SerialiseEgg);
      serialise::serialiseStreamRW_EndStructureX2(stream);
    }
    serialise::serialiseStreamRW_Push(stream);
    serialise::RWStructure(stream, &ofMod, "delivery", kThingNode, 1u, SerialiseDelivery);
    serialise::serialiseStreamRW_EndStructureX2(stream);
    serialise::serialiseStreamRW_EndStructureX2(stream);
  }
  const std::vector<uint8_t> bytes = SavedBytes(write);
  std::vector<tags::DictionaryEntry> entries = dictionary.Entries();
  serialise::serialiseTree_s* const tree = serialise::meLoadSaveData(bytes.data(), bytes.size());
  const Sections sections = SectionsOf(tree->rootNode->firstChild);
  Check(sections.pushes.size() == 3, "the save has the two eggs and the delivery");
  if (sections.pushes.size() == 3) {
    tags::DormantList dormant;
    const tags::LoadDictionary all(entries);
    Check(std::none_of(sections.pushes.begin(), sections.pushes.end(), [&](serialise::serialiseTreeNode_s* push) { return dormant.KeepIfDormant(push, 4, all); }), "with the mod both eggs are made");
    for (tags::DictionaryEntry& entry : entries) {
      entry.key = entry.key == kMothKey ? std::string(kGoneMothKey) : entry.key;
    }
    const tags::LoadDictionary some(entries);
    Check(dormant.KeepIfDormant(sections.pushes[0], 4, some), "an egg waits for the mod of what it hatches");
    Check(!dormant.KeepIfDormant(sections.pushes[1], 4, some), "an egg of the game's does not");
    Check(!dormant.KeepIfDormant(sections.pushes[2], 4, some), "and Storkos does not wait for what he brings");
    Check(dormant.Objects().size() == 1 && dormant.Objects().front().missingKeys == std::vector<std::string>{std::string(kGoneMothKey)}, "it is that species it waits for");
  }
  serialise::serialiseTreeDestroy(tree);
}

// Someone whose lists name others: who is on a path, the animals to go to one after another, the paths underfoot and what
// is remembered.
struct Holder {
  native::avatar::avatarVertexPathBranch_s branch{};
  ds::dsList2_s items{};
  int32_t itemIndex = 0;
  ds::dsList2_s paths{};
  ds::dsLinkedListNode_s memories{};
};

using Animal = native::avatar::avatarInst_s;
using AnimalPointer = native::Ptr<Animal>;
using PathPlace = native::entity::entityBodyPinataPath_s;
using Memory = native::actor::actorMindPinataMemory_s;

// An animal's strategy, of which only whom it is about matters here.
struct Errand {
  AnimalPointer target;
};

constexpr uint32_t kHolderNode = 6201;
constexpr uint32_t kErrandNode = 10111;
constexpr uint32_t kBranchNode = 7023;
constexpr uint32_t kListNode = 1003;
constexpr uint32_t kMemoryNode = 14309;
constexpr int32_t kOccupantsOfBranch = 4;

// A garden's avatars stand for themselves here: nothing of one is looked at but where it is.
int32_t SerialiseAnimal(serialise::serialiseStream_s* stream, Avatar* animal) {
  serialise::RWTagLeaveSuccess(stream, &animal->tag, "tag", tags::TagRole::kIdentity);
  return 1;
}

int32_t SerialiseHolder(serialise::serialiseStream_s* stream, Holder* holder) {
  serialise::RWStructure(stream, &holder->branch, "branch", kBranchNode, 1u, native::avatar::avatarVertexPathBranch_Serialise);
  for (uint8_t* item = ds::dsList2SerialiseInitX(stream, &holder->items, sizeof(AnimalPointer), "itemList"); item != nullptr; item = ds::dsList2SerialiseLoopX(stream, &holder->items, item)) {
    serialise::RWPointer(stream, reinterpret_cast<AnimalPointer*>(item), "avatarPtr");
  }
  serialise::RWInt(stream, &holder->itemIndex, "itemIndex");
  for (uint8_t* path = ds::dsList2SerialiseInitX(stream, &holder->paths, sizeof(PathPlace), "pathList"); path != nullptr; path = ds::dsList2SerialiseLoopX(stream, &holder->paths, path)) {
    native::entity::entityBodyPinataPath_Serialise(stream, reinterpret_cast<PathPlace*>(path));
  }
  serialise::RWStructure(stream, &holder->memories, "memoryListSentinel_sentinel", kListNode, 1u, ds::dsLinkedListNode_Serialise);
  serialise::serialiseStreamRW_Push(stream);
  stream->isSerialisingLoop = 1;
  if (stream->streamType == serialise::kStreamWrite) {
    for (ds::dsLinkedListNode_s* node = holder->memories.nextPtr; node != nullptr; node = node->nextPtr) {
      serialise::RWStructure(stream, reinterpret_cast<Memory*>(node), "memoryListSentinel", kMemoryNode, 1u, native::actor::actorMindMemory_PinataMemory_Serialise);
    }
  } else {
    while (serialise::serialiseStreamReadGetNodeType(stream) == kMemoryNode) {
      auto* const memory = static_cast<Memory*>(native::gl::glMemAllocCleared(sizeof(Memory)));
      serialise::RWStructure(stream, memory, "memoryListSentinel", kMemoryNode, 1u, native::actor::actorMindMemory_PinataMemory_Serialise);
    }
  }
  stream->isSerialisingLoop = 0;
  serialise::serialiseStreamRW_EndStructureX2(stream);
  return 1;
}

int32_t SerialiseErrand(serialise::serialiseStream_s* stream, Errand* errand) {
  serialise::RWPointer(stream, &errand->target, "target");
  return 1;
}

void CheckListsOfOthers() {
  Avatar moth{.tag = gMoth, .standsAt = nullptr};
  Avatar worm{.tag = gWorm, .standsAt = nullptr};
  auto* const mothAnimal = reinterpret_cast<Animal*>(&moth);
  auto* const wormAnimal = reinterpret_cast<Animal*>(&worm);

  Holder holder;
  holder.branch.maxFreeCount = kOccupantsOfBranch;
  holder.branch.freeCount = kOccupantsOfBranch - 1;
  *static_cast<AnimalPointer*>(ds::dsListInsert(&(holder.branch.occupiedList = ds::dsListAllocX(sizeof(AnimalPointer), kOccupantsOfBranch)))) = mothAnimal;
  ds::dsList2ConstructX(&holder.items, sizeof(AnimalPointer), 4, 0);
  for (Animal* const animal : {mothAnimal, wormAnimal, mothAnimal}) {
    *static_cast<AnimalPointer*>(ds::dsList2Insert(&holder.items)) = animal;
  }
  holder.itemIndex = 2;
  ds::dsList2ConstructX(&holder.paths, sizeof(PathPlace), 4, 0);
  for (Animal* const animal : {mothAnimal, wormAnimal, mothAnimal}) {
    *static_cast<PathPlace*>(ds::dsList2Insert(&holder.paths)) = PathPlace{.pathAvatar = animal, .currentNodeIdx = 3, .startingNodeIdx = 0, .perchIdx = 2, .isOccupied = 1};
  }
  Memory memories[4]{};
  ds::dsLinkedListNode_s* last = &holder.memories;
  for (Memory& memory : memories) {
    memory.avatar = &memory == &memories[1] || &memory == &memories[2] ? mothAnimal : wormAnimal;
    memory.extra = static_cast<int32_t>(&memory - memories);
    auto* const node = reinterpret_cast<ds::dsLinkedListNode_s*>(&memory);
    node->prevPtr = last;
    last->nextPtr = node;
    last = node;
  }

  Errand toWorm{.target = wormAnimal};
  Errand toMoth{.target = mothAnimal};

  tags::SaveDictionary dictionary;
  serialise::serialiseStreamWrite_s* const write = serialise::serialiseStreamWriteCreate();
  {
    const tags::ScopedSave scope(&dictionary);
    serialise::serialiseStream_s* const stream = &write->stream;
    serialise::serialiseStreamRW_Push(stream);
    serialise::serialiseStreamRW_Push(stream);
    serialise::RWStructure(stream, &worm, "entity", kThingNode, 1u, SerialiseAnimal);
    serialise::RWStructure(stream, &toWorm, "strategy", kErrandNode, 1u, SerialiseErrand);
    serialise::serialiseStreamRW_EndStructureX2(stream);
    serialise::serialiseStreamRW_Push(stream);
    serialise::RWStructure(stream, &holder, "holder", kHolderNode, 1u, SerialiseHolder);
    serialise::RWStructure(stream, &toMoth, "strategy", kErrandNode, 1u, SerialiseErrand);
    serialise::serialiseStreamRW_EndStructureX2(stream);
    serialise::serialiseStreamRW_Push(stream);
    serialise::RWStructure(stream, &moth, "entity", kThingNode, 1u, SerialiseAnimal);
    serialise::serialiseStreamRW_EndStructureX2(stream);
    serialise::serialiseStreamRW_EndStructureX2(stream);
  }
  const std::vector<uint8_t> bytes = SavedBytes(write);
  std::vector<tags::DictionaryEntry> entries = dictionary.Entries();
  for (tags::DictionaryEntry& entry : entries) {
    entry.key = entry.key == kMothKey ? std::string(kGoneMothKey) : entry.key;
  }

  serialise::serialiseTree_s* const tree = serialise::meLoadSaveData(bytes.data(), bytes.size());
  const tags::LoadDictionary some(entries);
  tags::DormantList dormant;
  dormant.Survey(tree->rootNode->firstChild, some);
  dormant.LeaveLists(tree->rootNode->firstChild, some);
  Avatar wormRead;
  Holder read;
  Errand toWormRead;
  Errand toMothRead;
  {
    const tags::ScopedLoad scope(&some);
    serialise::serialiseStreamRead_s* const readStream = serialise::serialiseStreamReadCreate(tree);
    serialise::serialiseStream_s* const stream = &readStream->stream;
    serialise::serialiseStreamRW_Push(stream);
    serialise::serialiseStreamRW_Push(stream);
    serialise::RWStructure(stream, &wormRead, "entity", kThingNode, 1u, SerialiseAnimal);
    serialise::RWStructure(stream, &toWormRead, "strategy", kErrandNode, 1u, SerialiseErrand);
    serialise::serialiseStreamRW_EndStructureX2(stream);
    serialise::serialiseStreamRW_Push(stream);
    serialise::RWStructure(stream, &read, "holder", kHolderNode, 1u, SerialiseHolder);
    serialise::RWStructure(stream, &toMothRead, "strategy", kErrandNode, 1u, SerialiseErrand);
    serialise::serialiseStreamRW_EndStructureX2(stream);
    dormant.ResolveOutside(readStream);
  }
  Check(toMothRead.target == nullptr && dormant.LostSomeone(&toMothRead) && !dormant.LostSomeone(&toMothRead), "who was busy with the missing one is told once");
  Check(!dormant.LostSomeone(&toWormRead), "and who was busy with another is not");
  const auto* const wormThere = reinterpret_cast<const Animal*>(&wormRead);

  Check(read.branch.occupiedList != nullptr && read.branch.occupiedList->listSize == 0, "nobody is left on the branch");
  Check(read.branch.freeCount == kOccupantsOfBranch && read.branch.allowNewOccupants == 1 && read.branch.currentDirection == native::avatar::kVertexPathDirectionAny, "the branch is free and open both ways");
  Check(read.items.listSize == 1 && reinterpret_cast<const AnimalPointer*>(read.items.base.get())->get() == wormThere && read.itemIndex == 0, "one animal is left to go to, and it is the next");
  const auto* const paths = reinterpret_cast<const PathPlace*>(read.paths.base.get());
  Check(read.paths.listSize == 2 && paths[1].pathAvatar == wormThere && paths[1].currentNodeIdx == 3, "the path of another is kept");
  Check(read.paths.listSize == 2 && paths[0].pathAvatar == nullptr && paths[0].currentNodeIdx == -1 && paths[0].perchIdx == -1 && paths[0].isOccupied == 0, "the first path stays and leads nowhere");
  const auto* const first = reinterpret_cast<const Memory*>(read.memories.nextPtr.get());
  const auto* const second = first != nullptr ? reinterpret_cast<const Memory*>(reinterpret_cast<const ds::dsLinkedListNode_s*>(first)->nextPtr.get()) : nullptr;
  Check(first != nullptr && first->extra == 0 && first->avatar == wormThere, "the first memory is kept");
  Check(second != nullptr && second->extra == 3 && second->avatar == wormThere && reinterpret_cast<const ds::dsLinkedListNode_s*>(second)->nextPtr == nullptr, "and linked to the last, those between them gone");
  Check(second != nullptr && reinterpret_cast<const ds::dsLinkedListNode_s*>(second)->prevPtr == reinterpret_cast<const ds::dsLinkedListNode_s*>(first), "both ways");
}

// An animal in the middle of a meal, with a list of others it goes to, and the food of a fruit that lies there.
struct Diner {
  Avatar animal;
  native::Ptr<native::scene::scenePinataFoodSource_s> foodSource;
  uint32_t opened = 0;
  ds::dsList2_s items{};
};

struct Food {
  AnimalPointer claimedBy;
};

constexpr uint32_t kFoodNode = 39006;

int32_t SerialiseMeal(serialise::serialiseStream_s* stream, Diner* diner) {
  serialise::RWPointer(stream, &diner->foodSource, "foodSource");
  serialise::RWBool(stream, &diner->opened, "hasOpenedFoodSourceRef");
  for (uint8_t* item = ds::dsList2SerialiseInitX(stream, &diner->items, sizeof(AnimalPointer), "itemList"); item != nullptr; item = ds::dsList2SerialiseLoopX(stream, &diner->items, item)) {
    serialise::RWPointer(stream, reinterpret_cast<AnimalPointer*>(item), "avatarPtr");
  }
  return 1;
}

int32_t SerialiseFood(serialise::serialiseStream_s* stream, Food* food) {
  serialise::RWPointer(stream, &food->claimedBy, "claimedBy");
  return 1;
}

// One garden, as it is in memory: a fruit someone eats, a worm, and the diner unless he stays away.
struct Table {
  Avatar fruit{.tag = tags::kNullTag, .standsAt = nullptr};
  Food food;
  Avatar worm{.tag = tags::kNullTag, .standsAt = nullptr};
  Diner diner;
};

void SerialiseFruit(serialise::serialiseStream_s* stream, Table& table) {
  serialise::RWStructure(stream, &table.fruit, "entity", kThingNode, 1u, SerialiseAnimal);
  serialise::RWStructure(stream, &table.food, "food", kFoodNode, 1u, SerialiseFood);
}

void SerialiseWorm(serialise::serialiseStream_s* stream, Table& table) {
  serialise::RWStructure(stream, &table.worm, "entity", kThingNode, 1u, SerialiseAnimal);
}

void SerialiseDiner(serialise::serialiseStream_s* stream, Table& table) {
  serialise::RWStructure(stream, &table.diner.animal, "entity", kThingNode, 1u, SerialiseAnimal);
  serialise::RWStructure(stream, &table.diner, "strategy", kErrandNode, 1u, SerialiseMeal);
}

using Part = void (*)(serialise::serialiseStream_s* stream, Table& table);

void SerialiseParts(serialise::serialiseStream_s* stream, Table& table, std::initializer_list<Part> parts) {
  for (const Part part : parts) {
    serialise::serialiseStreamRW_Push(stream);
    part(stream, table);
    serialise::serialiseStreamRW_EndStructureX2(stream);
  }
}

// Reads a save of a table's parts as the game reads a garden's. With every mod there nothing is asked to stay away: the answer
// would be the budget's, for which there is no game here.
void ReadTable(const std::vector<uint8_t>& bytes, const tags::LoadDictionary& dictionary, tags::DormantList& dormant, Table& table, std::initializer_list<Part> parts) {
  serialise::serialiseTree_s* const tree = serialise::meLoadSaveData(bytes.data(), bytes.size());
  serialise::serialiseTreeNode_s* const sections = tree->rootNode->firstChild;
  dormant.Survey(sections, dictionary);
  dormant.LeaveLists(sections, dictionary);
  for (serialise::serialiseTreeNode_s* section = sections->firstChild; section != nullptr && !dictionary.MissingKeys().empty(); section = section->nextSibling) {
    dormant.KeepIfDormant(section, 4, dictionary);
  }
  const tags::ScopedLoad scope(&dictionary);
  serialise::serialiseStreamRead_s* const readStream = serialise::serialiseStreamReadCreate(tree);
  serialise::serialiseStreamRW_Push(&readStream->stream);
  SerialiseParts(&readStream->stream, table, parts);
  dormant.ResolveOutside(readStream);
  serialise::serialiseStreamReadDestroy(readStream);  // a pointer to what is not in the save is none from here on
}

// The food a missing animal was after is let go, and what went while it was away is in none of its lists when it is back.
void CheckMealOfMissing() {
  Table table;
  table.fruit.tag = gWorm;
  table.worm.tag = gWorm;
  table.diner.animal.tag = gMoth;
  table.diner.foodSource = reinterpret_cast<native::scene::scenePinataFoodSource_s*>(&table.food);
  table.diner.opened = 1;
  table.food.claimedBy = reinterpret_cast<Animal*>(&table.diner.animal);
  ds::dsList2ConstructX(&table.diner.items, sizeof(AnimalPointer), 4, 0);
  for (Avatar* const animal : {&table.worm, &table.fruit}) {
    *static_cast<AnimalPointer*>(ds::dsList2Insert(&table.diner.items)) = reinterpret_cast<Animal*>(animal);
  }
  tags::SaveDictionary dictionary;
  serialise::serialiseStreamWrite_s* write = serialise::serialiseStreamWriteCreate();
  {
    const tags::ScopedSave scope(&dictionary);
    serialise::serialiseStreamRW_Push(&write->stream);
    SerialiseParts(&write->stream, table, {SerialiseFruit, SerialiseWorm, SerialiseDiner});
    serialise::serialiseStreamRW_EndStructureX2(&write->stream);
  }
  const std::vector<uint8_t> saved = SavedBytes(write);
  std::vector<tags::DictionaryEntry> entries = dictionary.Entries();
  for (tags::DictionaryEntry& entry : entries) {
    entry.key = entry.key == kMothKey ? std::string(kGoneMothKey) : entry.key;
  }

  Table without;
  tags::DormantList dormant;
  ReadTable(saved, tags::LoadDictionary(entries), dormant, without, {SerialiseFruit, SerialiseWorm});
  const std::vector<tags::LeftFood> left = dormant.TakeLeftFood();
  Check(left.size() == 1 && left.front().food == &without.food && left.front().uses == 1 && left.front().claimed, "the food of a missing animal is let go");
  Check(dormant.TakeLeftFood().empty() && without.food.claimedBy == nullptr, "once");

  // The worm leaves, and the garden is saved.
  dormant.ForgetMemory(&without.worm, sizeof(without.worm));
  tags::SaveDictionary again;
  write = serialise::serialiseStreamWriteCreate();
  {
    const tags::ScopedSave scope(&again);
    serialise::serialiseStream_s* const stream = &write->stream;
    dormant.BeginSave();
    serialise::serialiseStreamRW_Push(stream);
    SerialiseParts(stream, without, {SerialiseFruit});
    for (const tags::DormantObject* object : dormant.ObjectsOfScene(4)) {
      serialise::serialiseStreamRW_Push(stream);
      dormant.WriteObject(stream, *object);
      serialise::serialiseStreamRW_EndStructureX2(stream);
    }
    serialise::serialiseStreamRW_EndStructureX2(stream);
  }
  const std::vector<uint8_t> resaved = SavedBytes(write);
  entries = again.Entries();
  for (tags::DictionaryEntry& entry : entries) {
    entry.key = entry.key == kGoneMothKey ? std::string(kMothKey) : entry.key;
  }

  Table back;
  tags::DormantList none;
  ReadTable(resaved, tags::LoadDictionary(entries), none, back, {SerialiseFruit, SerialiseDiner});
  Check(!none.Any() && back.diner.animal.tag == gMoth && none.TakeLeftFood().empty(), "the animal is back with its mod");
  Check(back.diner.foodSource == nullptr && back.diner.opened == 0, "without the meal it had");
  Check(none.LostSomeone(&back.diner), "and is told to find something to do");
  Check(back.diner.items.listSize == 1 && reinterpret_cast<const AnimalPointer*>(back.diner.items.base.get())->get() == reinterpret_cast<Animal*>(&back.fruit), "the one that left is not in its list, the other is");
}

}  // namespace

int main() {
  native::platform::SetCurrentThreadSlot(0);
  native::thread::threadMsgInit();
  native::gl::glMemInit();
  FreezeModTags();
  CheckPackedTags();
  CheckDescription();
  CheckCrateParams();
  CheckProfileSection();
  CheckPackedCrate();
  CheckBudOfMissingTree();
  CheckEggOfMissingSpecies();
  CheckListsOfOthers();
  CheckMealOfMissing();
  if (gFailures != 0) {
    std::printf("mod_saves_check: %d checks failed\n", gFailures);
    return 1;
  }
  std::printf("mod_saves_check: every check holds\n");
  return 0;
}
