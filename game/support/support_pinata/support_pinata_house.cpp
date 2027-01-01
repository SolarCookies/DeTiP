// support_pinata_house, native: pinata houses: the interior two pinatas mate in, and the textures a house's props are
// given to match the house (their OVERRIDE_ textures swapped for the house's own). The house mating workspace (the
// guest's block at 0x83D1B9A4) is a native allocation made on first use (supportPinataHouseGetMating).

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/asset/asset_aid.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_ambienttune.h"
#include "game/asset/asset.h"
#include "game/game_event/game_event_types.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/gl/gl_model/gl_model_fields.h"
#include "game/scenegraph/scenegraph.h"
#include "game/stats/stats.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_garden_support.h"
#include "game/tags/tags.h"

namespace detip::native::support {

using namespace pinata_garden;

namespace {

constexpr char kMateInteriorFormat[] = "aid_script_pinata_houseinterior_mate_%s%s";  // 0x8213DE64
constexpr char kMateInteriorOneFormat[] = "aid_script_pinata_houseinterior_mate_%s";  // 0x8213DE90
constexpr char kOverridePrefix[] = "OVERRIDE_";                                      // 0x8213DEB8
constexpr char kPropTextureFormat[] = "aid_texture_pinata_homes_props_%s_%s_%s%s";  // 0x8213DEC4

// The bytes of the aid texts and the names built from them.
constexpr uint32_t kAidTextSize = 128;
constexpr uint32_t kNameBufferSize = 1024;
constexpr uint32_t kOverrideNameSize = 1015;

// The scene id the interior scene is pushed with, and the second tag of an interior viewed alone.
constexpr int32_t kSceneIdMateHouse = 3;
constexpr int32_t kTagViewAlone = 119;

// Whether the aid of a name exists.
bool AidExists(const char* name, uint8_t* aid) {
  asset::statsCommonGetStatsAidFromTag(name, aid);
  return asset::assetDbExists(aid) != 0;
}

// Native only: the interior two of a mod's species mate in, which its record names, as it goes with the body it has and no
// script is called after the species (docs/native_fabric_pinatas.md 5.10). The game's own records name one too, unread.
bool ModsMateInterior(int32_t tag, uint8_t* aid) {
  stats::statsManagerUnit_s* const unit = stats::meLoadStats(tag);
  if (unit == nullptr) {
    return false;
  }
  const auto* const animal = stats::StatsAs<stats::statsActorAnimal_s>(unit->common.get());
  if (animal != nullptr) {
    std::memcpy(aid, animal->actorCommon.assetFilters.mateHouseScriptAid, obj::kAidSize);
  }
  --unit->refCount;
  return animal != nullptr && asset::assetDbExists(aid) != 0;
}

// The players' mating counters of the can do set in use (0 or 1) raised.
void RaiseMatingCounters() {
  const int32_t set = *ui::uiGameCanDoGetCurrent();
  if (set == 0 || set == 1) {
    *ui::uiGameCanDoSetGetMatings(static_cast<uint32_t>(set)) += 1;
    *ui::uiGameCanDoSetGetHoldCount(static_cast<uint32_t>(set)) += 1;
  }
}

// A texture override undone: its texture cleared, its mapping index found again when unknown, the model's mapping
// given back its own texture, and the override freed.
void RestoreAndFreeOverride(gl::glModelTexOverride_s* override) {
  int32_t* const index = gl::glModelTexOverrideGetMappingIndex(override);
  const int32_t was = *index;
  gl::glModelTexOverrideClearTexture(override);
  model::modelInst_s* const model = gl::glModelTexOverrideGetModel(override);
  if (was == -1) {
    *index = scenegraph::scenegraphInstGetTextureMappingIndex(gl::glModelGetScenegraph(model), gl::glModelTexOverrideGetName(override));
  }
  gl::glModelRestoreMappingTexture(model, *index);
  gl::glMemFree(override);
}

// The scene's free avatars (those whose avatar list node's +16, the delete list's link, is clear) from `node` on.
ds::dsLinkedListNode_s* FirstFreeNode(ds::dsLinkedListNode_s* node) {
  while (node != nullptr && avatar::avatarInstFromListNode(node)->deleteListNode.prevPtr != nullptr) {
    node = node->nextPtr;
  }
  return node;
}

}  // namespace

// supportPinataHouseGetMating() (native only): the house mating workspace, made cleared on first use.
supportPinataHouseMating_s* supportPinataHouseGetMating() {
  static supportPinataHouseMating_s* const mating = New<supportPinataHouseMating_s>();
  return mating;
}

// The workspace's words the interior scenes read and write inline (native only): the two pinatas' tags (+0, +4) and
// the pinatas themselves (+12, +16), by index 0 or 1; the house (+20), and clearing it; whether the interior is only
// viewed (+24, no pinatas to bring in); and the mate controller's uid, which the music block keeps beside the mate cut
// scene (0x83D1DCBA, its cutsceneUid).
int32_t supportPinataHouseMatingGetTag(uint32_t index) {
  const supportPinataHouseMating_s* const mating = supportPinataHouseGetMating();
  return index == 0 ? mating->tagA : mating->tagB;
}

avatar::avatarInst_s* supportPinataHouseMatingGetAnimal(uint32_t index) {
  const supportPinataHouseMating_s* const mating = supportPinataHouseGetMating();
  return index == 0 ? mating->a.get() : mating->b.get();
}

avatar::avatarInst_s* supportPinataHouseMatingGetHouse() {
  return supportPinataHouseGetMating()->house;
}

void supportPinataHouseMatingClearHouse() {
  supportPinataHouseGetMating()->house = nullptr;
}

uint32_t supportPinataHouseMatingIsViewing() {
  return supportPinataHouseGetMating()->viewing;
}

const obj::gameIdComplete_s* supportPinataHouseMatingGetControllerUid() {
  return &audio::audioGetMusicBlock()->cutsceneUid;
}

// meLoadInteriorForViewing(tagA, tagB, aid): the aid of the interior two pinatas mate in written to aid: the script for
// the pair (either way round), else the first pinata's own; nonzero when it exists.
uint32_t meLoadInteriorForViewing(int32_t tagA, int32_t tagB, uint8_t* aid) {
  char name[kAidTextSize];
  uint8_t probe[obj::kAidSize];
  if (tagA >= tags::kFirstModTag && ModsMateInterior(tagA, aid)) {
    return 1;
  }
  if (tagA == tagB) {
    const int32_t species = tags::BehaviourTag(supportPinataAnimalGetBaseTag(tagA));
    asset::assetIdPrintf(name, kMateInteriorOneFormat, supportPinataTagName(species));
  } else {
    const int32_t speciesB = tags::BehaviourTag(supportPinataAnimalGetBaseTag(tagB));
    const int32_t speciesA = tags::BehaviourTag(supportPinataAnimalGetBaseTag(tagA));
    asset::assetIdPrintf(name, kMateInteriorFormat, supportPinataTagName(speciesA), supportPinataTagGetShortestName(speciesB));
    if (!AidExists(name, probe)) {
      asset::assetIdPrintf(name, kMateInteriorFormat, supportPinataTagName(speciesB), supportPinataTagGetShortestName(speciesA));
    }
    if (!AidExists(name, probe)) {
      asset::assetIdPrintf(name, kMateInteriorOneFormat, supportPinataTagName(speciesA));
    }
  }
  asset::statsCommonGetStatsAidFromTag(name, aid);
  return AidExists(name, probe) ? 1u : 0u;
}
DETIP_NATIVE(sub_8257D9F0, meLoadInteriorForViewing);

// supportPinataHouseLoadInteriorForMating(house, a, b, unused, controller, answer): two pinatas start mating in a house:
// with an answer word the mate game event goes out (a timed, dismissable alert for the mate controller `controller`,
// whose answer goes to the word; the cut scene alert then loads the interior); otherwise the interior scene for the
// pair is pushed, the players' mating counters go up and the mating is remembered. Nonzero when the mating started.
uint32_t supportPinataHouseLoadInteriorForMating(avatar::avatarInst_s* house, avatar::avatarInst_s* a, avatar::avatarInst_s* b, [[maybe_unused]] uint32_t unused, const obj::gameIdComplete_s* controller, uint32_t* answer) {
  supportPinataHouseMating_s* const mating = supportPinataHouseGetMating();
  mating->active = 1;
  if (answer != nullptr) {
    game::gameEventAlertParams_s alert{};
    alert.timed = 1;
    alert.dismissable = 1;
    alert.answer = answer;
    game::gameEventSendMate(a, b, house, controller, 1, &alert);
    return 1;
  }
  app::appScene_s* const scene = app::appSceneGetActiveScene();
  if (a == nullptr || b == nullptr || house == nullptr) {
    return 0;
  }
  const int32_t tagA = a->_pinata.tag;
  const int32_t tagB = b->_pinata.tag;
  uint8_t aid[obj::kAidSize];
  if (meLoadInteriorForViewing(tagA, tagB, aid) == 0) {
    return 0;
  }
  RaiseMatingCounters();
  mating->a = a;
  mating->b = b;
  mating->tagA = tagA;
  mating->tagB = tagB;
  mating->viewing = 0;
  mating->house = house;
  char name[kAidTextSize];
  asset::assetDbFindByHash(name, aid);
  app::appScenePush(scene, name, kSceneIdMateHouse, 1, 0, 1, 0);
  return 1;
}
DETIP_NATIVE(sub_8257DB28, supportPinataHouseLoadInteriorForMating);

// supportPinataHouseLoadInteriorForMatingEx(a, b, tag, house, viewing, alone) (name proposed): the mating interior scene
// pushed for two pinatas (a missing one takes tag; viewing alone shows tag 119 as the second), the players' counters
// raised and the mating remembered. Needs both pinatas and the house, unless viewing. Nonzero when the scene was pushed.
uint32_t supportPinataHouseLoadInteriorForMatingEx(avatar::avatarInst_s* a, avatar::avatarInst_s* b, int32_t tag, avatar::avatarInst_s* house, uint32_t viewing, uint32_t alone) {
  supportPinataHouseMating_s* const mating = supportPinataHouseGetMating();
  app::appScene_s* const scene = app::appSceneGetActiveScene();
  if ((a == nullptr || b == nullptr || house == nullptr) && viewing == 0) {
    return 0;
  }
  const int32_t tagA = a != nullptr ? a->_pinata.tag : tag;
  int32_t tagB = b != nullptr ? b->_pinata.tag : tag;
  if (viewing != 0 && alone != 0) {
    tagB = kTagViewAlone;
  }
  uint8_t aid[obj::kAidSize];
  if (meLoadInteriorForViewing(tagA, tagB, aid) == 0) {
    return 0;
  }
  RaiseMatingCounters();
  mating->a = a;
  mating->b = b;
  mating->tagA = tagA;
  mating->tagB = tagB;
  mating->viewing = viewing;
  if (house != nullptr) {
    mating->house = house;
  }
  char name[kAidTextSize];
  asset::assetDbFindByHash(name, aid);
  app::appScenePush(scene, name, kSceneIdMateHouse, 1, 0, 1, 0);
  return 1;
}
DETIP_NATIVE(sub_8257D880, supportPinataHouseLoadInteriorForMatingEx);

// supportPinataHouseEndMating(scene): the running mating ends: the players' counters go down, the scene's callback runs
// (or the interior scene is popped), the local mate event goes out and the workspace is reset.
void supportPinataHouseEndMating(app::appScene_s* scene) {
  supportPinataHouseMating_s* const mating = supportPinataHouseGetMating();
  if (mating->active == 0) {
    return;
  }
  const int32_t set = *ui::uiGameCanDoGetCurrent();
  if (set == 0 || set == 1) {
    int32_t* const matings = ui::uiGameCanDoSetGetMatings(static_cast<uint32_t>(set));
    if (*matings > 0) {
      *matings -= 1;
    }
    int32_t* const total = ui::uiGameCanDoSetGetHoldCount(static_cast<uint32_t>(set));
    if (*total > 0) {
      *total -= 1;
    }
  }
  if (const supportPinataHouseMatingCallback callback = mating->callback; callback != nullptr) {
    callback(mating->callbackArg);
    mating->callback = nullptr;
    mating->callbackArg = nullptr;
  } else {
    app::appScenePop(scene, 0);
  }
  avatar::avatarInst_s* const a = mating->a;
  avatar::avatarInst_s* const b = mating->b;
  avatar::avatarInst_s* const house = mating->house;
  if (a != nullptr && b != nullptr && house != nullptr) {
    obj::gameIdComplete_s result{};
    result.id = 0;
    result.unknown_03 = 0;
    result.key = 0xFF;
    result.save = 0;
    game::meGameEventSendMateLocal(a, b, house, &result, 0, 0);
  }
  mating->a = nullptr;
  mating->tagA = 1;
  mating->tagB = 1;
  mating->b = nullptr;
  mating->active = 0;
  mating->house = nullptr;
  mating->viewing = 0;
}
DETIP_NATIVE(sub_8257DCC0, supportPinataHouseEndMating);

// supportPinataHouseRetextureApply(house): every OVERRIDE_ texture of the models of the house scene's free avatars
// swapped for the house's own prop texture (aid_texture_pinata_homes_props_...), each override kept in the workspace's
// list; an override without a texture of its own is undone.
void supportPinataHouseRetextureApply(app::appScene_s* house) {
  supportPinataHouseMating_s* const mating = supportPinataHouseGetMating();
  char houseName[kNameBufferSize];
  char textureName[kNameBufferSize];
  char propAid[kAidTextSize];
  char aid[kAidTextSize];
  const char* const tail = asset::assetIdGetTailString(house->sceneName);
  const uint32_t tailLength = static_cast<uint32_t>(std::strlen(tail));
  libcmt::strncpy_s(houseName, tailLength + 1, tail, tailLength);
  ds::dsLinkedListNode_s* node = FirstFreeNode(FirstAvatarNode(house));
  while (node != nullptr) {
    ds::dsLinkedListNode_s* const next = FirstFreeNode(node->nextPtr);
    avatar::avatarInst_s* const avatar = avatar::avatarInstFromListNode(node);
    model::modelInst_s* const model = avatar->_model.draw;
    node = next;
    if (model == nullptr || gl::glModelGetTextureCount(model) <= 0) {
      continue;
    }
    const int32_t count = gl::glModelGetTextureCount(model);
    for (int32_t i = 0; i < count; ++i) {
      const char* const name = gl::glModelGetTextureName(model, static_cast<uint32_t>(i));
      const uint32_t length = static_cast<uint32_t>(std::strlen(name));
      libcmt::strncpy_s(textureName, length + 1, name, length);
      const char* const found = std::strstr(textureName, kOverridePrefix);
      if (found == nullptr || found != textureName) {
        continue;
      }
      gl::glModelTexOverride_s* const override = gl::glModelTexOverrideAlloc(model, textureName);
      std::memcpy(aid, supportPinataHouse_meGetOverrideTextureAid(propAid, textureName, houseName), kAidTextSize);
      if (!asset::IsAid(aid)) {
        RestoreAndFreeOverride(override);
        continue;
      }
      supportPinataHouseOverride_s* const entry = static_cast<supportPinataHouseOverride_s*>(gl::glMemAllocCleared(static_cast<uint32_t>(sizeof(supportPinataHouseOverride_s))));
      entry->override = override;
      entry->avatar = avatar;
      void* const texture = asset::assetManOpen(aid);
      if (texture == nullptr) {
        gl::glModelTexOverrideReplaceTexture(override, nullptr, 0);
        gl::glMemFree(override);
        gl::glMemFree(entry);
        continue;
      }
      gl::glModelTexOverrideReplaceTexture(override, texture, 0);
      supportPinataHouseOverride_s* last = &mating->overrides;
      while (last->next != nullptr) {
        last = last->next;
      }
      last->next = entry;
      entry->prev = last;
      entry->next = nullptr;
    }
  }
}
DETIP_NATIVE(sub_8257DE10, supportPinataHouseRetextureApply);

// supportPinataHouseRetextureRemove(): every texture override the houses' props took undone and its list node freed.
// (The original reads and clears the node's links after it is freed; natively they are read before.)
void supportPinataHouseRetextureRemove() {
  supportPinataHouseMating_s* const mating = supportPinataHouseGetMating();
  supportPinataHouseOverride_s* node = mating->overrides.next;
  while (node != nullptr) {
    supportPinataHouseOverride_s* const entry = node;
    node = entry->next;
    gl::glModelReleaseTextureOverides(entry->avatar->_model.draw);
    RestoreAndFreeOverride(entry->override);
    supportPinataHouseOverride_s* const previous = entry->prev;
    supportPinataHouseOverride_s* const following = entry->next;
    gl::glMemFree(entry);
    if (previous != nullptr) {
      previous->next = following;
    }
    if (following != nullptr) {
      following->prev = previous;
    }
  }
}
DETIP_NATIVE(sub_8257E0D8, supportPinataHouseRetextureRemove);

// supportPinataHouse_meGetOverrideTextureAid(out, textureName, house): the aid text of a prop texture for the house:
// from OVERRIDE_<name>_<xyz> the lower case name and the last three letters, as
// aid_texture_pinata_homes_props_<house>_<name>_<name><xyz>. Returns out.
char* supportPinataHouse_meGetOverrideTextureAid(char* out, const char* textureName, const char* house) {
  char last[4];
  char name[kOverrideNameSize];
  char format[kNameBufferSize];
  const uint32_t length = static_cast<uint32_t>(std::strlen(textureName));
  libcmt::strncpy_s(last, 4, textureName + length - 3, 3);
  libcmt::strncpy_s(name, kOverrideNameSize, textureName + 9, kOverrideNameSize - 1);
  name[std::strlen(name) - 3] = 0;
  for (char* c = name; *c != 0; ++c) {
    const int32_t character = static_cast<int8_t>(*c);
    if (character >= 65 && character <= 90) {
      *c = static_cast<char>(character + 32);
    }
  }
  libcmt::sprintf_s(format, kNameBufferSize, kPropTextureFormat, house, name, name, last);
  asset::assetIdPrintf(out, format);
  return out;
}
DETIP_NATIVE(sub_8257E1D0, supportPinataHouse_meGetOverrideTextureAid);

}  // namespace detip::native::support
