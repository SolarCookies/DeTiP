// support_pinata_script, native: what the game's scripted progression asks and sets through the player's stats: the
// tutorial steps that hold back residents, sickness and events, the unlocks (the basics, the how tos, everything at
// once), and the garden wide script actions (angering the garden's pinatas).

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/scene/scene_pinata_foodsource_types.h"
#include "game/scene/scene_region.h"
#include "game/game/game_digitalobjects.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_garden_support.h"
#include "game/tags/tags.h"
#include "game/traps_manager/traps_manager.h"
#include "game/traps_manager/traps_manager_types.h"

namespace detip::native::support {

using namespace pinata_garden;

namespace {

// Player stats the script reads and sets.
constexpr uint32_t kStatTutorialRunning = 9032;
constexpr uint32_t kStatTutorialHoldsResidents = 9062;
constexpr uint32_t kStatFirstResident = 4768;
constexpr uint32_t kStatTutorialHoldsSickness = 9123;
constexpr uint32_t kStatStoryRunning = 9190;
constexpr uint32_t kStatStoryDone = 9191;
constexpr uint32_t kStatStorePairFirst = 4632;
constexpr uint32_t kStatStorePairSecond = 4993;
constexpr uint32_t kStatGardenTutorial = 9206;
constexpr uint32_t kStatGardenTutorialDone = 9207;
constexpr uint32_t kStatSicknessTutorial = 9219;
constexpr uint32_t kStatSicknessTutorialDone = 9220;
constexpr uint32_t kStatEvent1834 = 9222;
constexpr uint32_t kStatHelperA = 9232;
constexpr uint32_t kStatHelperB = 9217;
constexpr uint32_t kStatHowToFirst = 4580;
constexpr uint32_t kStatHowToCount = 38;
constexpr uint32_t kStatHowToSkipped = 4587;
constexpr uint32_t kAutoStatTag = 4;

// Message 653: the player answers at +12 whether its stat (+4) of the tag (+8) is set.
constexpr uint32_t kMsgQueryTagStat = 653;

struct MsgQueryTagStat_s {
  obj::objMsg_s head;
  uint32_t stat;
  int32_t tag;
  uint32_t answer;
};

// Message 446: the pinata answers its anger (a float) at +4.
constexpr uint32_t kMsgGetAnger = 446;

struct MsgFloat_s {
  obj::objMsg_s head;
  float value;
};

// The stats every unlock sets.
constexpr uint32_t kUnlockStuffStats[] = {9078, 4632, 4633, 4635, 4634, 4638, 4637, 4639, 4636, 4640, 9113, 9119, 9081};
constexpr uint32_t kUnlockAllHowToStats[] = {4605, 4580, 4581, 4582, 4583, 4597, 4602, 4585, 4595, 4606, 4607, 4608, 4609, 4610, 4611, 4613, 4617};
constexpr uint32_t kUnlockJustForFunHowToStats[] = {4584, 4615, 4612, 4614, 4616};
constexpr uint32_t kUnlockStuffCredit = 0x512578;  // the chocolate coins an unlock credits (5318008)

// The basics UnlockBasics sets cheekily: a stat and its value.
struct StatValue {
  uint32_t stat;
  int32_t value;
};

constexpr StatValue kBasics[] = {{9025, 6}, {9026, 1}, {9026, 2}, {9026, 3}, {9026, 4}, {9027, 5}, {9028, 6}, {9029, 1}, {9171, 1}, {9171, 2}, {9171, 3}};
constexpr uint32_t kBasicsLastStat = 9181;

// Tags and items the tutorial and story checks name.
constexpr int32_t kTagSickness = 140;
constexpr int32_t kTagHelper = 65;
constexpr int32_t kTagGardenTutorial = 1073;
constexpr int32_t kTagSicknessTutorial = 1070;
constexpr int32_t kEvent1834 = 1834;
constexpr int32_t kEventMinigame = 1839;
constexpr int32_t kEventCountedItem = 1831;
constexpr int32_t kItem1514 = 1514;
constexpr int32_t kItemMinigame = 2189;
constexpr int32_t kItemCounted = 171;
constexpr int32_t kTagNoStoryShop = 1658;
constexpr int32_t kSceneIdStory = 34;
constexpr int32_t kCountTag = 140;
constexpr int32_t kFirstTag = 3;
constexpr int32_t kTagEnd = 169;
constexpr int32_t kTagExcludedA = 32;
constexpr int32_t kTagExcludedB = 29;
constexpr uint32_t kCrateFlagOwn = 0x80;  // a crate the player sent to themself (a posted trap's is 0x90)

// The filter scenePinataCountGetNumWithTag counts by: the guest's empty filter at 0x820DA08C, which asks nothing.
constexpr scene::scenePinataSearchFlags_s kCountFilter = {0, 0, 0};

// The shortest name fragment of a pest (0x82131BEC).

constexpr int32_t kSceneIdGarden = 1;
constexpr int32_t kAngerMost = 8;
constexpr float kAngerFactor = 3.0f;  // 0x8212B3DC

// supportPinataMsg_Send_QueryPlayerStatForPlayer for the stats player: nonzero when the stat is set.
bool StatSet(uint32_t stat) {
  return supportPinataMsg_Send_QueryPlayerStatForPlayer(stat, StatsPlayer()) != 0;
}

// supportPinataMsg_Send_SetClearPlayerStat(stat, 1).
void SetStat(uint32_t stat) {
  supportPinataMsg_Send_SetClearPlayerStat(stat, 1);
}

// Whether the tag's shortest name has "pest" in it.
bool IsPestName(int32_t tag) {
  return tags::IsSour(tag);
}

}  // namespace

// supportPinataScriptAngerGardenPinatas(): up to eight of the garden's pinatas made angry (animals in a scene, not being
// deleted, resident, not angry yet, not leaving, sick or flagged), each by three times its stats' anger time. (The
// original reads a pinata without stats from guest address 1764; natively that reads 0.)
void supportPinataScriptAngerGardenPinatas() {
  app::appScene_s* const scene = appSceneGetSceneInState(kSceneIdGarden);
  if (scene == nullptr) {
    return;
  }
  int32_t angered = 0;
  for (ds::dsLinkedListNode_s* node = FirstAvatarNode(scene); node != nullptr; node = node->nextPtr) {
    avatar::avatarInst_s* const pinata = avatar::avatarInstFromListNode(node);
    if (pinata->_pinata.tagClass != 0 || pinata->scene == nullptr || pinata->deleteListNode.prevPtr != nullptr) {
      continue;
    }
    actor::actorBodyInst_s* const body = BodyOf(pinata);
    if (body != nullptr && BodyFlag(body, kBodyFlagWantResident) == 0) {
      continue;
    }
    MsgFloat_s msg = MakeMsg<MsgFloat_s>(kMsgGetAnger);
    SendMsg(pinata, &msg.head);
    if (msg.value > 0.0f) {
      continue;
    }
    if (BodyFlag(body, kBodyFlagLeaving) != 0 || BodyFlag(body, kBodyFlag1070) != 0 || BodyFlag(body, kBodyFlagSick) != 0 || BodyFlag(body, kBodyFlag1156) != 0) {
      continue;
    }
    pinatajuice::pinatajuiceInst_s* const juice = JuiceOf(pinata);
    const stats::statsCommon_s* const stats = juice != nullptr ? JuiceStats(juice) : nullptr;
    const float anger = stats != nullptr ? stats::statsAnimalGetAngryTime(stats) : 0.0f;
    supportPinataMsg_Send_SetAngry(pinata, anger * kAngerFactor);
    if (!(++angered < kAngerMost)) {
      return;
    }
  }
}
DETIP_NATIVE(sub_82593028, supportPinataScriptAngerGardenPinatas);

// supportPinataScriptGetNothingHappens(): whether the tutorial runs and holds back the garden's residents.
int32_t supportPinataScriptGetNothingHappens() {
  if (!StatSet(kStatTutorialRunning)) {
    return 0;
  }
  return static_cast<int32_t>(supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatTutorialHoldsResidents, StatsPlayer()));
}
DETIP_NATIVE(sub_825931A0, supportPinataScriptGetNothingHappens);

// supportPinataScriptUnlockStuff(): the basics and every unlock stat set, the player credited, and the how tos set
// (all but 4587).
void supportPinataScriptUnlockStuff() {
  supportPinataScriptUnlockBasics();
  for (const uint32_t stat : kUnlockStuffStats) {
    SetStat(stat);
  }
  if (player::playerInst_s* const player = StatsPlayer(); player != nullptr) {
    player::playerCreditsCredit(player, kUnlockStuffCredit);
  }
  for (uint32_t i = 0; i < kStatHowToCount; ++i) {
    const uint32_t stat = kStatHowToFirst + i;
    if (stat != kStatHowToSkipped) {
      SetStat(stat);
    }
  }
}
DETIP_NATIVE(sub_82593258, supportPinataScriptUnlockStuff);

// supportPinataScriptUnlockBasics(): the basic progress stats set to their values, and stat 9181.
void supportPinataScriptUnlockBasics() {
  for (const StatValue& basic : kBasics) {
    supportPinataMsg_Send_CheekilySetPlayerStat(basic.stat, basic.value);
  }
  SetStat(kBasicsLastStat);
}
DETIP_NATIVE(sub_825936F8, supportPinataScriptUnlockBasics);

// supportPinataScriptTutorialPreventsResidency(): whether the tutorial keeps pinatas from becoming residents: it runs,
// and it holds them back or the first resident has not come yet.
uint32_t supportPinataScriptTutorialPreventsResidency() {
  if (!StatSet(kStatTutorialRunning)) {
    return 0;
  }
  if (StatSet(kStatTutorialHoldsResidents)) {
    return 1;
  }
  return supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatFirstResident, StatsPlayer()) == 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_825937A8, supportPinataScriptTutorialPreventsResidency);

// supportPinataScriptTutorialPreventsSickness(tag, scene): during the tutorial, whether sickness is still held back;
// otherwise whether the tag is held back by the story in the scene.
int32_t supportPinataScriptTutorialPreventsSickness(int32_t tag, app::appScene_s* scene) {
  if (player::playerInstGetTutorialFlag() != 0) {
    // Only the tutorial flag picks the player here, not just for fun.
    player::playerInst_s* player = player::playerInstGetTutorialPlayer();
    if (player == nullptr) {
      player = player::playerInstGetLocalPlayer();
    }
    if (supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatTutorialRunning, player) != 0) {
      return supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatTutorialHoldsSickness, StatsPlayer()) == 0 ? 1 : 0;
    }
  }
  if (scene == nullptr) {
    return 0;
  }
  return supportPinataScriptStoryPreventsTag(tag, scene) != 0 ? 1 : 0;
}
DETIP_NATIVE(sub_825938C0, supportPinataScriptTutorialPreventsSickness);

// supportPinataScriptUnlockAllHowTos(): every how to stat set, those of just for fun too when it runs.
void supportPinataScriptUnlockAllHowTos() {
  for (const uint32_t stat : kUnlockAllHowToStats) {
    SetStat(stat);
  }
  if (player::playerInstGetJustForFunFlag() == 0) {
    return;
  }
  for (const uint32_t stat : kUnlockJustForFunHowToStats) {
    SetStat(stat);
  }
}
DETIP_NATIVE(sub_82593980, supportPinataScriptUnlockAllHowTos);

// supportPinataScript_meQueryStorePair(base, player, first, second): the player's two stats at base + 4632 and base +
// 4993, each stored where asked; whether either is set.
uint32_t supportPinataScript_meQueryStorePair(uint32_t base, player::playerInst_s* player, uint32_t* first, uint32_t* second) {
  const uint32_t a = supportPinataMsg_Send_QueryPlayerStatForPlayer(base + kStatStorePairFirst, player);
  const uint32_t b = supportPinataMsg_Send_QueryPlayerStatForPlayer(base + kStatStorePairSecond, player);
  if (first != nullptr) {
    *first = a;
  }
  if (second != nullptr) {
    *second = b;
  }
  return a != 0 || b != 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_82593AB8, supportPinataScript_meQueryStorePair);

// supportPinataScript_meIsStatSet(): whether the story runs.
int32_t supportPinataScript_meIsStatSet() {
  return StatSet(kStatStoryRunning) ? 1 : 0;
}
DETIP_NATIVE(sub_82593B28, supportPinataScript_meIsStatSet);

// supportPinataScriptStoryPreventsTag(tag, scene): whether the story holds the tag back: sickness (140) in the main
// garden while the story runs and the traps manager's tutorial scarab timer still runs, the helper (65) once either helper stat is set.
int32_t supportPinataScriptStoryPreventsTag(int32_t tag, app::appScene_s* scene) {
  if (tag == kTagSickness) {
    if (!StatSet(kStatStoryRunning) || supportSceneIsThisTheMainGardenScene(scene) == 0) {
      return 0;
    }
    return traps::trapsManagerGetWorkspace()->tutorialScarabTimer > 0.0f ? 1 : 0;
  }
  if (tag == kTagHelper) {
    return StatSet(kStatHelperA) || StatSet(kStatHelperB) ? 1 : 0;
  }
  return 0;
}
DETIP_NATIVE(sub_82593B90, supportPinataScriptStoryPreventsTag);

// supportPinataScript_meUnlockForTag(tag): the garden tutorial's done stat set at its tag (1073) while it runs, else the
// sickness tutorial's at its tag (1070).
void supportPinataScript_meUnlockForTag(int32_t tag) {
  if (StatSet(kStatGardenTutorial)) {
    if (tag == kTagGardenTutorial) {
      SetStat(kStatGardenTutorialDone);
    }
    return;
  }
  if (StatSet(kStatSicknessTutorial) && tag == kTagSicknessTutorial) {
    SetStat(kStatSicknessTutorialDone);
  }
}
DETIP_NATIVE(sub_82593CD8, supportPinataScript_meUnlockForTag);

// supportPinataScriptIsEventAllowed(event, item): whether the story lets the event happen with the item: event 1834
// once its stat is set unless for item 1514; the story scene's mini game event (1839) while the story runs and is not
// done unless for item 2189; the event 1831 once the story is done, for item 171 only, while the garden counts no pinata
// of tag 140 and a crate slot is free.
uint32_t supportPinataScriptIsEventAllowed(int32_t event, const supportPinataScriptItem_s* item) {
  if (event == kEvent1834) {
    if (!StatSet(kStatEvent1834)) {
      return 0;
    }
    return item->count == 0 && item->kind == kItem1514 ? 0u : 1u;
  }
  if (event == kEventMinigame) {
    const app::appScene_s* const scene = garden::gardenMainGetTopMostGardenScene();
    if (scene == nullptr || SceneIdOf(scene, -1) != kSceneIdStory) {
      return 0;
    }
    if (!StatSet(kStatStoryRunning) || StatSet(kStatStoryDone)) {
      return 0;
    }
    return item->count == 0 && item->kind == kItemMinigame ? 0u : 1u;
  }
  if (event == kEventCountedItem) {
    if (!StatSet(kStatStoryRunning) || !StatSet(kStatStoryDone)) {
      return 0;
    }
    if (item->count != 0 || item->kind != kItemCounted) {
      return 0;
    }
    if (scene::scenePinataCountGetNumWithTag(kSceneIdGarden, kCountTag, &kCountFilter, 0, 0, 1) != 0) {
      return 0;
    }
    return meHasFreeCrateSlot() != 0 ? 1u : 0u;
  }
  return 0;
}
DETIP_NATIVE(sub_82593DB0, supportPinataScriptIsEventAllowed);

// supportPinataScriptIsShopTagAllowed(tag): whether the shop sells the tag in the story scene: while the story runs and
// is not done, every tag but 1658.
uint32_t supportPinataScriptIsShopTagAllowed(int32_t tag) {
  const app::appScene_s* const scene = garden::gardenMainGetTopMostGardenScene();
  if (scene == nullptr || SceneIdOf(scene, -1) != kSceneIdStory) {
    return 0;
  }
  if (!StatSet(kStatStoryRunning) || StatSet(kStatStoryDone)) {
    return 0;
  }
  return tag != kTagNoStoryShop ? 1u : 0u;
}
DETIP_NATIVE(sub_82594018, supportPinataScriptIsShopTagAllowed);

// supportPinataScriptCanStoryAct(): whether the drawn scene lets the story act: outside the sub gardens always, in the
// story's scene (34) while it runs, in any other sub garden never.
uint32_t supportPinataScriptCanStoryAct() {
  const app::appScene_s* const scene = app::appSceneGetReallyActiveScene();
  if (supportSceneIsThisASubGardenScene(scene) == 0) {
    return 1;
  }
  if (scene != nullptr && SceneIdOf(scene, -1) != kSceneIdStory) {
    return 0;
  }
  return StatSet(kStatStoryRunning) ? 1u : 0u;
}
DETIP_NATIVE(sub_82594120, supportPinataScriptCanStoryAct);

// supportPinataScriptHasAnyTagStat(): whether the player has any usable pinata tag from 3 to 168 (not 29 or 32, and of
// an unclassified tag only one whose shortest name has no "pest" in it) whose tag stat (4) it has set.
uint32_t supportPinataScriptHasAnyTagStat() {
  for (int32_t tag = kFirstTag; tag < kTagEnd; ++tag) {
    if (supportPinataTagIsUsable(tag) == 0) {
      continue;
    }
    if (supportPinataTagClassify(tag) == 0 && IsPestName(tag)) {
      continue;
    }
    if (tag == kTagExcludedA || tag == kTagExcludedB) {
      continue;
    }
    player::playerInst_s* const player = StatsPlayer();
    if (player == nullptr) {
      continue;
    }
    MsgQueryTagStat_s msg = MakeMsg<MsgQueryTagStat_s>(kMsgQueryTagStat);
    msg.tag = tag;
    msg.stat = kAutoStatTag;
    msg.answer = 0;
    player::playerInstSendMessage(player, &msg);
    if (msg.answer != 0) {
      return 1;
    }
  }
  return 0;
}
DETIP_NATIVE(sub_82594200, supportPinataScriptHasAnyTagStat);

// supportPinataScript_meIsTagUnlocked(tag): whether the player's tag stat (4) of the tag is set, asking a second time
// unless the tag is its own variant.
uint32_t supportPinataScript_meIsTagUnlocked(int32_t tag) {
  if (supportPinataMsg_Send_QueryAutoPlayerStat(kAutoStatTag, tag, StatsPlayer()) != 0) {
    return 1;
  }
  if (supportPinataAnimalGetVariantTagOfBase(tag) == 1) {
    return 0;
  }
  return supportPinataMsg_Send_QueryAutoPlayerStat(kAutoStatTag, tag, StatsPlayer()) != 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_825942F8, supportPinataScript_meIsTagUnlocked);

// supportPinataScriptGetShopOrShopReqsUnlocked(crate): whether the received crates leave the crate out: while the story
// runs and is done, every crate but the player's own. Its only caller is meDisplayReceivedCrates, with a crate record;
// the original reads the record's header flags at +40, natively through the crate's own accessor, as the 64-bit record
// puts them further in.
uint32_t supportPinataScriptGetShopOrShopReqsUnlocked(const supportPinataCrate_s* crate) {
  if (!StatSet(kStatStoryRunning) || !StatSet(kStatStoryDone)) {
    return 0;
  }
  return (supportPinataCrateGetFlags(crate) & kCrateFlagOwn) == 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_825943C8, supportPinataScriptGetShopOrShopReqsUnlocked);

}  // namespace detip::native::support
