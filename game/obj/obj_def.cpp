// obj_def, native: the class table: every class's name, parent and function table getter by objDefId_e, and its
// names sorted for lookups by name.

#include <cstring>

#include "game/gl/gl_mem/gl_mem.h"
#include "game/obj/obj.h"
#include "game/obj/obj_pending.h"
#include "lib/crt/crt.h"
#include "core/native.h"
#include "core/native_alloc.h"

namespace detip::native::obj {

namespace {

// A class of the guest's constant table (0x82BF02E8, 184 units of 12 bytes): its name and its parent. The comment of
// each names the ClassFuncGet the guest's unit points at, which the class's module installs once it is native.
struct ClassEntry {
  const char* name;
  int32_t parentId;
};

constexpr ClassEntry kClasses[kDefCount] = {
    {"null", 0},  // 0 objDefId_null, no class
    {"obj", 0},  // 1 objClassFuncGet (sub_8224ED40)
    {"avatar", 1},  // 2 avatarClassFuncGet (sub_821E0100)
    {"sceneControlObj", 1},  // 3 sceneControlObjClassFuncGet (sub_8225DC80)
    {"background", 2},  // 4 backgroundClassFuncGet (sub_821EF5E8)
    {"actor", 2},  // 5 actorClassFuncGet (sub_821A5B68)
    {"actorBody", 1},  // 6 actorBodyClassFuncGet (sub_821A1520)
    {"actorMind", 1},  // 7 actorMindClassFuncGet (sub_821A7B38)
    {"actorStrategy", 1},  // 8 actorStrategyClassFuncGet (sub_821BECD0)
    {"actorState", 1},  // 9 actorStateClassFuncGet (sub_821BE480)
    {"actorMove", 1},  // 10 actorMoveClassFuncGet (sub_821BCCC8)
    {"uiObj", 1},  // 11 uiObjClassFuncGet (sub_8228DE60)
    {"entityAvatarFxExplodeParts", 2},  // 12 entityAvatarFxExplodePartsClassFuncGet (sub_8220D300)
    {"entityAvatarMiscAnimDelete", 2},  // 13 entityAvatarMiscAnimDeleteClassFuncGet (sub_8220D7E8)
    {"entityMoveXZGravity", 10},  // 14 entityMoveXZGravityClassFuncGet (sub_8220DC20)
    {"entityMoveXYZnoG", 10},  // 15 entityMoveXYZnoGClassFuncGet (sub_8220DAC8)
    {"entitySceneControlBootSec", 3},  // 16 entitySceneControlBootSecClassFuncGet (sub_8220DD98)
    {"entitySceneControlFx", 3},  // 17 entitySceneControlFxClassFuncGet (sub_8220E4C8)
    {"entitySceneControlUI", 3},  // 18 entitySceneControlUIClassFuncGet (sub_8220EDF0)
    {"pinataactor", 5},  // 19 pinataactorClassFuncGet (sub_825055D8)
    {"pinataactorBody", 6},  // 20 pinataactorBodyClassFuncGet (sub_82500F98)
    {"pinataactorStrategy", 8},  // 21 pinataactorStrategyClassFuncGet (sub_825115E0)
    {"pinataavatar", 2},  // 22 pinataavatarClassFuncGet (sub_82511DB8)
    {"pinatabg", 4},  // 23 pinatabgClassFuncGet (sub_825161F8)
    {"entityAvatarPinataBag", 22},  // 24 entityAvatarPinataBagClassFuncGet (sub_82304FA8)
    {"entityAvatarPinataBud", 22},  // 25 entityAvatarPinataBudClassFuncGet (sub_8231BE50)
    {"entityAvatarPinataCameraTarget", 22},  // 26 entityAvatarPinataCameraTargetClassFuncGet (sub_8231FB28)
    {"entityAvatarPinataCursor", 22},  // 27 entityAvatarPinataCursorClassFuncGet (sub_8232FA68)
    {"entityAvatarPinataFruit", 22},  // 28 entityAvatarPinataFruitClassFuncGet (sub_8233FF30)
    {"entityAvatarPinataEgg", 22},  // 29 entityAvatarPinataEggClassFuncGet (sub_823342F0)
    {"entityAvatarPinataHome", 22},  // 30 entityAvatarPinataHomeClassFuncGet (sub_82345E00)
    {"entityAvatarPinataProduce", 22},  // 31 entityAvatarPinataProduceClassFuncGet (sub_82352698)
    {"entityAvatarPinataProp", 22},  // 32 entityAvatarPinataPropClassFuncGet (sub_82356B98)
    {"entityAvatarPinataSweet", 22},  // 33 entityAvatarPinataSweetClassFuncGet (sub_8236EE40)
    {"entityAvatarPinataFence", 22},  // 34 entityAvatarPinataFenceClassFuncGet (sub_82338FD0)
    {"entityAvatarPinataFertiliser", 22},  // 35 entityAvatarPinataFertiliserClassFuncGet (sub_8233C730)
    {"entityAvatarPinataFertiliserPile", 22},  // 36 entityAvatarPinataFertiliserPileClassFuncGet (sub_8233CFC8)
    {"entityAvatarPinataBifTree", 22},  // 37 entityAvatarPinataBifTreeClassFuncGet (sub_82313420)
    {"entityAvatarPinataBifPlant", 22},  // 38 entityAvatarPinataBifPlantClassFuncGet (sub_82307F70)
    {"entityAvatarPinataProjectile", 22},  // 39 entityAvatarPinataProjectileClassFuncGet (sub_82354670)
    {"entityAvatarPinataSeed", 22},  // 40 entityAvatarPinataSeedClassFuncGet (sub_8235B9F0)
    {"entityAvatarPinataSeedHole", 22},  // 41 entityAvatarPinataSeedHoleClassFuncGet (sub_82360128)
    {"entityAvatarPinataSpade", 22},  // 42 entityAvatarPinataSpadeClassFuncGet (sub_823687D0)
    {"entityAvatarPinataSpadePart", 22},  // 43 entityAvatarPinataSpadePartClassFuncGet (sub_8236E2E8)
    {"entityAvatarPinataPacket", 22},  // 44 entityAvatarPinataPacketClassFuncGet (sub_8234F5A0)
    {"entityAvatarPinataCrate", 22},  // 45 entityAvatarPinataCrateClassFuncGet (sub_8232C308)
    {"entityAvatarPinataMoney", 22},  // 46 entityAvatarPinataMoneyClassFuncGet (sub_8234E3E0)
    {"entityAvatarPinataWateringCan", 22},  // 47 entityAvatarPinataWateringCanClassFuncGet (sub_8237C050)
    {"entityAvatarPinataPaving", 22},  // 48 entityAvatarPinataPavingClassFuncGet (sub_82350FA8)
    {"entityAvatarPinataHouseBlock", 22},  // 49 entityAvatarPinataHouseBlockClassFuncGet (sub_82349AB0)
    {"entityAvatarPinataFlowerHead", 22},  // 50 entityAvatarPinataFlowerHeadClassFuncGet (sub_8233DC98)
    {"entityAvatarPinataSlotMachine", 22},  // 51 entityAvatarPinataSlotMachineClassFuncGet (sub_82362140)
    {"entityAvatarPinataTrap", 22},  // 52 entityAvatarPinataTrapClassFuncGet (sub_82376578)
    {"entityAvatarPinataVegetable", 22},  // 53 entityAvatarPinataVegetableClassFuncGet (sub_823778C8)
    {"entityAvatarPinataLifeSweet", 22},  // 54 entityAvatarPinataLifeSweetClassFuncGet (sub_8234D660)
    {"entityAvatarPinataShopKeeper", 22},  // 55 entityAvatarPinataShopKeeperClassFuncGet (sub_82360C20)
    {"entityAvatarPinataContract", 22},  // 56 entityAvatarPinataContractClassFuncGet (sub_82327B80)
    {"entityAvatarPinataSignpost", 22},  // 57 entityAvatarPinataSignpostClassFuncGet (sub_82361360)
    {"entityAvatarPinataJournal", 22},  // 58 entityAvatarPinataJournalClassFuncGet (sub_8234C740)
    {"entityAvatarPinataSurface", 22},  // 59 entityAvatarPinataSurfaceClassFuncGet (sub_8236EB58)
    {"entityAvatarPinataTrickStick", 22},  // 60 entityAvatarPinataTrickStickClassFuncGet (sub_82376CC0)
    {"entityAvatarPinataStore", 22},  // 61 entityAvatarPinataStoreClassFuncGet (sub_8236E808)
    {"entityAvatarPinataToy", 22},  // 62 entityAvatarPinataToyClassFuncGet (sub_82374C20)
    {"entityAvatarPinataCompetitor", 2},  // 63 entityAvatarPinataCompetitorClassFuncGet (sub_823213C8)
    {"entityAvatarPinataBouncerBoard", 22},  // 64 entityAvatarPinataBouncerBoardClassFuncGet (sub_8231B7A0)
    {"entityBodyPinata", 20},  // 65 entityBodyPinataClassFuncGet (sub_8238ACF8)
    {"entityBodyPinataAnimal", 65},  // 66 entityBodyPinataAnimalClassFuncGet (sub_82382BD8)
    {"entityBodyPincam", 20},  // 67 entityBodyPincamClassFuncGet (sub_8238DD10)
    {"entityMovePinata", 10},  // 68 entityMovePinataClassFuncGet (sub_823A0B10)
    {"entityMindPinataAnimal", 71},  // 69 entityMindPinataAnimalClassFuncGet (sub_82394688)
    {"entityMindPinataAnimalIMapCellFormat", 176},  // 70 entityMindPinataAnimalIMapCellFormatClassFuncGet (sub_82395068)
    {"entityMindPinataBasic", 7},  // 71 entityMindPinataBasicClassFuncGet (sub_8239BCC8)
    {"entityMindPincam", 7},  // 72 entityMindPincamClassFuncGet (sub_823A03C0)
    {"entityMindPadControl", 7},  // 73 entityMindPadControlClassFuncGet (sub_8238F768)
    {"entityStatePinataAnim2Stand", 9},  // 74 entityStatePinataAnim2StandClassFuncGet (sub_82416488)
    {"entityStatePinataClimb", 89},  // 75 entityStatePinataClimbClassFuncGet (sub_82417A20)
    {"entityStatePinataConcentrate", 9},  // 76 entityStatePinataConcentrateClassFuncGet (sub_824192F0)
    {"entityStatePinataEat", 74},  // 77 entityStatePinataEatClassFuncGet (sub_8241A670)
    {"entityStatePinataDrink", 74},  // 78 entityStatePinataDrinkClassFuncGet (sub_8241A110)
    {"entityStatePinataExplode", 9},  // 79 entityStatePinataExplodeClassFuncGet (sub_8241ACD8)
    {"entityStatePinataFight", 9},  // 80 entityStatePinataFightClassFuncGet (sub_8241B7C8)
    {"entityStatePinataFly", 9},  // 81 entityStatePinataFlyClassFuncGet (sub_8241DA18)
    {"entityStatePinataFlyInto", 9},  // 82 entityStatePinataFlyIntoClassFuncGet (sub_8241F7E8)
    {"entityStatePinataFlyPath", 89},  // 83 entityStatePinataFlyPathClassFuncGet (sub_8241FF78)
    {"entityStatePinataGiveDrugs", 9},  // 84 entityStatePinataGiveDrugsClassFuncGet (sub_824203C0)
    {"entityStatePinataHelp", 9},  // 85 entityStatePinataHelpClassFuncGet (sub_82420C38)
    {"entityStatePinataHumanRocket", 9},  // 86 entityStatePinataHumanRocketClassFuncGet (sub_824223B8)
    {"entityStatePinataImpact", 9},  // 87 entityStatePinataImpactClassFuncGet (sub_82422BF0)
    {"entityStatePinataKnockBack", 74},  // 88 entityStatePinataKnockBackClassFuncGet (sub_82423B48)
    {"entityStatePinataPath", 9},  // 89 entityStatePinataPathClassFuncGet (sub_82424820)
    {"entityStatePinataPerch", 9},  // 90 entityStatePinataPerchClassFuncGet (sub_82429718)
    {"entityStatePinataRest", 74},  // 91 entityStatePinataRestClassFuncGet (sub_8242C2D8)
    {"entityStatePinataSick", 74},  // 92 entityStatePinataSickClassFuncGet (sub_8242C488)
    {"entityStatePinataSleep", 74},  // 93 entityStatePinataSleepClassFuncGet (sub_8242CF18)
    {"entityStatePinataStand", 9},  // 94 entityStatePinataStandClassFuncGet (sub_8242F9C0)
    {"entityStatePinataStrafe", 9},  // 95 entityStatePinataStrafeClassFuncGet (sub_82430BD0)
    {"entityStatePinataTurn", 9},  // 96 entityStatePinataTurnClassFuncGet (sub_824335E0)
    {"entityStatePinataWalk", 9},  // 97 entityStatePinataWalkClassFuncGet (sub_82434D08)
    {"entityStatePinataWalkPath", 89},  // 98 entityStatePinataWalkPathClassFuncGet (sub_82436848)
    {"entityStatePinataDizzy", 74},  // 99 entityStatePinataDizzyClassFuncGet (sub_82419CD8)
    {"entityStatePinataTiptoe", 9},  // 100 entityStatePinataTiptoeClassFuncGet (sub_824329C0)
    {"entityStatePinataGroom", 74},  // 101 entityStatePinataGroomClassFuncGet (sub_82420A38)
    {"entityStatePinataSpecialOnTarget", 74},  // 102 entityStatePinataSpecialOnTargetClassFuncGet (sub_8242DD08)
    {"entityStatePinataSquash", 9},  // 103 entityStatePinataSquashClassFuncGet (sub_8242E638)
    {"entityStatePinataCocoon", 74},  // 104 entityStatePinataCocoonClassFuncGet (sub_82417DB8)
    {"entityStatePinataHidden", 9},  // 105 entityStatePinataHiddenClassFuncGet (sub_82421718)
    {"entityStatePinataTestAnim", 9},  // 106 entityStatePinataTestAnimClassFuncGet (sub_82431BE8)
    {"entityStatePinataProduceReady", 74},  // 107 entityStatePinataProduceReadyClassFuncGet (sub_8242BFA0)
    {"entityStatePinataTimeBomb", 74},  // 108 entityStatePinataTimeBombClassFuncGet (sub_82432890)
    {"entityStatePinataParalysed", 9},  // 109 entityStatePinataParalysedClassFuncGet (sub_82423CF8)
    {"entityStatePinataPerformTrick", 9},  // 110 entityStatePinataPerformTrickClassFuncGet (sub_8242B250)
    {"entityStrategyPinataAnimal", 21},  // 111 entityStrategyPinataAnimalClassFuncGet (sub_824B3C48)
    {"entityStrategyPincam", 21},  // 112 entityStrategyPincamClassFuncGet (sub_824C1738)
    {"cursor", 3},  // 113 cursorClassFuncGet (sub_822C5860)
    {"entitySceneControlPinataAmbientTune", 3},  // 114 entitySceneControlPinataAmbientTuneClassFuncGet (sub_823A1FC8)
    {"entitySceneControlPinataAttack", 3},  // 115 entitySceneControlPinataAttackClassFuncGet (sub_823A63C0)
    {"entitySceneControlPinataCameraSystem", 3},  // 116 entitySceneControlPinataCameraSystemClassFuncGet (sub_823AAF10)
    {"entitySceneControlPinataDastardos", 3},  // 117 entitySceneControlPinataDastardosClassFuncGet (sub_823BF568)
    {"entitySceneControlPinataDedos", 3},  // 118 entitySceneControlPinataDedosClassFuncGet (sub_823C5008)
    {"entitySceneControlPinataDoctor", 3},  // 119 entitySceneControlPinataDoctorClassFuncGet (sub_823C67B8)
    {"entitySceneControlPinataBuilder", 3},  // 120 entitySceneControlPinataBuilderClassFuncGet (sub_823A8E48)
    {"entitySceneControlPinataGarden", 3},  // 121 entitySceneControlPinataGardenClassFuncGet (sub_823D5638)
    {"entitySceneControlPinataSubGarden", 3},  // 122 entitySceneControlPinataSubGardenClassFuncGet (sub_8240D228)
    {"entitySceneControlPinataGenerator2", 3},  // 123 entitySceneControlPinataGenerator2ClassFuncGet (sub_823D8368)
    {"entitySceneControlPinataHeadCamera", 3},  // 124 entitySceneControlPinataHeadCameraClassFuncGet (sub_823D8750)
    {"entitySceneControlPinataHelpers", 3},  // 125 entitySceneControlPinataHelpersClassFuncGet (sub_823D8DD0)
    {"entitySceneControlPinataHouseInteriorBedroom", 3},  // 126 entitySceneControlPinataHouseInteriorBedroomClassFuncGet (sub_823DAFD0)
    {"entitySceneControlPinataHouseInteriorMateRoom", 3},  // 127 entitySceneControlPinataHouseInteriorMateRoomClassFuncGet (sub_823DCC70)
    {"entitySceneControlPinataHunt", 3},  // 128 entitySceneControlPinataHuntClassFuncGet (sub_823E0C48)
    {"entitySceneControlPinataHunter", 3},  // 129 entitySceneControlPinataHunterClassFuncGet (sub_823E3440)
    {"entitySceneControlPinataLive", 3},  // 130 entitySceneControlPinataLiveClassFuncGet (sub_823E7A40)
    {"entitySceneControlPinataMeet", 3},  // 131 entitySceneControlPinataMeetClassFuncGet (sub_823F3E48)
    {"entitySceneControlPinataFight2", 3},  // 132 entitySceneControlPinataFight2ClassFuncGet (sub_823CB4D0)
    {"entitySceneControlPinataFactory", 3},  // 133 entitySceneControlPinataFactoryClassFuncGet (sub_823C8A08)
    {"entitySceneControlPinataFightAudience", 3},  // 134 entitySceneControlPinataFightAudienceClassFuncGet (sub_823CE600)
    {"entitySceneControlPinataWind", 3},  // 135 entitySceneControlPinataWindClassFuncGet (sub_82415658)
    {"entitySceneControlPinataMate", 3},  // 136 entitySceneControlPinataMateClassFuncGet (sub_823E8DC0)
    {"entitySceneControlPinataRuffians", 3},  // 137 entitySceneControlPinataRuffiansClassFuncGet (sub_823F6EC0)
    {"entitySceneControlPinataSeedos", 3},  // 138 entitySceneControlPinataSeedosClassFuncGet (sub_823FDD70)
    {"entitySceneControlPinataStork", 3},  // 139 entitySceneControlPinataStorkClassFuncGet (sub_8240B2D8)
    {"entitySceneControlPinataScript", 3},  // 140 entitySceneControlPinataScriptClassFuncGet (sub_823FCF70)
    {"entitySceneControlPinataTinker", 3},  // 141 entitySceneControlPinataTinkerClassFuncGet (sub_8240E8D8)
    {"entitySceneControlPinataWeatherController", 3},  // 142 entitySceneControlPinataWeatherControllerClassFuncGet (sub_82413520)
    {"entitySceneControlPinataPlay", 3},  // 143 entitySceneControlPinataPlayClassFuncGet (sub_823F6898)
    {"entitySceneControlPinataCursorControl", 3},  // 144 entitySceneControlPinataCursorControlClassFuncGet (sub_823BF308)
    {"entitySceneControlPinataDigitalObjects", 3},  // 145 entitySceneControlPinataDigitalObjectsClassFuncGet (sub_823C6120)
    {"entitySceneControlPinataStatusBar", 3},  // 146 entitySceneControlPinataStatusBarClassFuncGet (sub_82407428)
    {"entitySceneControlPinataMateMiniGame", 3},  // 147 entitySceneControlPinataMateMiniGameClassFuncGet (sub_823F29F0)
    {"entitySceneControlPinataSlotMachine", 3},  // 148 entitySceneControlPinataSlotMachineClassFuncGet (sub_824007E8)
    {"entitySceneControlPinataChallenges", 3},  // 149 entitySceneControlPinataChallengesClassFuncGet (sub_823AB768)
    {"entitySceneControlPinataAchievements", 3},  // 150 entitySceneControlPinataAchievementsClassFuncGet (sub_823A1310)
    {"entitySceneControlPinataCompetitionLobby2", 3},  // 151 entitySceneControlPinataCompetitionLobby2ClassFuncGet (sub_823AE7E8)
    {"entitySceneControlPinataCompetitionManager", 3},  // 152 entitySceneControlPinataCompetitionManagerClassFuncGet (sub_823AEB38)
    {"entitySceneControlPinataCompetitionRace2", 3},  // 153 entitySceneControlPinataCompetitionRace2ClassFuncGet (sub_823B0738)
    {"entitySceneControlPinataCompetitionShow", 3},  // 154 entitySceneControlPinataCompetitionShowClassFuncGet (sub_823B76B0)
    {"entitySceneControlPinataCredits", 3},  // 155 entitySceneControlPinataCreditsClassFuncGet (sub_823BC328)
    {"entitySceneControlPinataPestStartFights", 3},  // 156 entitySceneControlPinataPestStartFightsClassFuncGet (sub_823F5648)
    {"entitySceneControlPinataJournal", 3},  // 157 entitySceneControlPinataJournalClassFuncGet (sub_823E4C58)
    {"entitySceneControlPinataFrontend", 3},  // 158 entitySceneControlPinataFrontendClassFuncGet (sub_823D0A48)
    {"entitySceneControlPinataLeaderboardsWrite", 3},  // 159 entitySceneControlPinataLeaderboardsWriteClassFuncGet (sub_823E78C0)
    {"entitySceneControlPinataLeaderboardsRead", 3},  // 160 entitySceneControlPinataLeaderboardsReadClassFuncGet (sub_823E7758)
    {"entitySceneControlPinataIntroVideo", 3},  // 161 entitySceneControlPinataIntroVideoClassFuncGet (sub_823E3DD0)
    {"entitySceneControlPinataTitleGarden", 3},  // 162 entitySceneControlPinataTitleGardenClassFuncGet (sub_824100F8)
    {"entitySceneControlPinataStore", 3},  // 163 entitySceneControlPinataStoreClassFuncGet (sub_824091F0)
    {"entitySceneControlPinataGardenFeature", 3},  // 164 entitySceneControlPinataGardenFeatureClassFuncGet (sub_823D7550)
    {"entitySceneControlPinataNetCorrect", 3},  // 165 entitySceneControlPinataNetCorrectClassFuncGet (sub_823F4AA0)
    {"entitySceneControlPinataProfileShopLoad", 3},  // 166 entitySceneControlPinataProfileShopLoadClassFuncGet (sub_823F6938)
    {"bifPart", 1},  // 167 bifPartClassFuncGet (sub_822BCC20)
    {"bifPartGroup", 167},  // 168 bifPartGroupClassFuncGet (sub_822B7858)
    {"bifPartGroupBranch", 168},  // 169 bifPartGroupBranchClassFuncGet (sub_822B2F98)
    {"bifPartGroupBud", 168},  // 170 bifPartGroupBudClassFuncGet (sub_822B5FD8)
    {"bifPartPerchPath", 167},  // 171 bifPartPerchPathClassFuncGet (sub_822BB1D0)
    {"bifPartProdPoint", 167},  // 172 bifPartProdPointClassFuncGet (sub_822BB3C8)
    {"bifPartHead", 167},  // 173 bifPartHeadClassFuncGet (sub_822B8818)
    {"bifPartVegBoost", 167},  // 174 bifPartVegBoostClassFuncGet (sub_822BBF78)
    {"bifPartVegetable", 167},  // 175 bifPartVegetableClassFuncGet (sub_822BC6E8)
    {"imapCellFormat", 1},  // 176 imapCellFormatClassFuncGet (sub_824F1418)
    {"imapCombineCellFormat", 176},  // 177 imapCombineCellFormatClassFuncGet (sub_824F1D98)
    {"imapUpdatePolicy", 1},  // 178 imapUpdatePolicyClassFuncGet (sub_824F8F70)
    {"imapUpdatePolicyScratch", 178},  // 179 imapUpdatePolicyScratchClassFuncGet (sub_824F7000)
    {"imapUpdatePolicyScratchAStar", 178},  // 180 imapUpdatePolicyScratchAStarClassFuncGet (sub_824F8148)
    {"scenePinataIMapCellFormat", 176},  // 181 scenePinataIMapCellFormatClassFuncGet (sub_82540F00)
    {"entitySceneControlPinataDummyPlayer", 3},  // 182 entitySceneControlPinataDummyPlayerClassFuncGet (sub_823C8558)
    {"entitySceneControlTestPinataActorPadControl", 3},  // 183 entitySceneControlTestPinataActorPadControlClassFuncGet (sub_82415840)
};

// A copy of a name in the arena, where a Ptr can point at it.
const char* ArenaString(const char* text) {
  const size_t size = std::strlen(text) + 1;
  char* copy = static_cast<char*>(Allocate(size));
  std::memcpy(copy, text, size);
  return copy;
}

objDefWorkspace_s* BuildWorkspace() {
  objDefWorkspace_s* workspace = New<objDefWorkspace_s>();
  objDefTableUnit_s* units = NewArray<objDefTableUnit_s>(kDefCount);
  for (int32_t id = 0; id < kDefCount; ++id) {
    units[id].className = ArenaString(kClasses[id].name);
    units[id].parentId = kClasses[id].parentId;
    units[id].getFuncFn = nullptr;
  }
  units[kDefIdObj].getFuncFn = objClassFuncGet;
  workspace->data = units;
  workspace->numEntries = kDefCount;
  workspace->idMin = 0;
  workspace->idMax = kDefCount;
  workspace->reverseEntries = nullptr;
  workspace->reverseCount = 0;
  return workspace;
}

}  // namespace

// The class table (objDef_Me), built on first use from the constant table.
objDefWorkspace_s* objDefGetWorkspace() {
  static objDefWorkspace_s* const workspace = BuildWorkspace();
  return workspace;
}

// Installs a class's function table getter, the slot the guest's constant table fills from the start. Native only: a
// class module calls it once its ClassFuncGet is native.
void objDefSetClassFuncGet(int32_t defId, objClassFuncGetFunc getFuncFn) {
  objDefGetUnit(defId)->getFuncFn = getFuncFn;
}

// A class of a mod's added after the game's own, whose ids stay as they are; its id. Native only: only while mods are
// loaded, and before objDefInitGameExtensions sorts the names.
int32_t objDefAddClass(const char* className, int32_t parentId, objClassFuncGetFunc getFuncFn) {
  objDefWorkspace_s* const workspace = objDefGetWorkspace();
  const int32_t count = workspace->numEntries;
  objDefTableUnit_s* const units = NewArray<objDefTableUnit_s>(count + 1);
  for (int32_t i = 0; i < count; ++i) {
    units[i] = workspace->data[i];
  }
  units[count].className = ArenaString(className);
  units[count].parentId = parentId;
  units[count].getFuncFn = getFuncFn;
  workspace->data = units;
  workspace->numEntries = count + 1;
  workspace->idMax += 1;
  return workspace->idMin + count;
}

// The table unit of a class id (inlined everywhere: data + (id - idMin) * 12).
objDefTableUnit_s* objDefGetUnit(int32_t defId) {
  const objDefWorkspace_s* workspace = objDefGetWorkspace();
  return workspace->data + (defId - workspace->idMin);
}

// objDefGetFuncPtr(defId), inlined everywhere: a class's function table from its getter.
objFunc_s* objDefGetFuncPtr(int32_t defId) {
  return objDefGetUnit(defId)->getFuncFn();
}

// A class's name, as the original reads it inline from the table.
const char* objDefGetClassName(int32_t defId) {
  return objDefGetUnit(defId)->className;
}

// objDefInitGameExtensions(): the reverse lookup table, every class's name and id sorted by name.
void objDefInitGameExtensions() {
  objDefWorkspace_s* workspace = objDefGetWorkspace();
  const int32_t count = workspace->numEntries;
  auto* entries = static_cast<objDefReverseLookupTableUnit_s*>(gl::glMemAlloc(static_cast<uint32_t>(count) * sizeof(objDefReverseLookupTableUnit_s)));
  workspace->reverseEntries = entries;
  objDefTableUnit_s* const data = workspace->data;
  const objDefTableUnit_s* const end = data + (workspace->idMax - workspace->idMin);
  objDefReverseLookupTableUnit_s* entry = entries;
  for (const objDefTableUnit_s* unit = data; unit < end; ++unit, ++entry) {
    entry->className = unit->className;
    entry->classId = static_cast<uint32_t>(unit - workspace->data);
  }
  workspace->reverseCount = count;
  crt::qsort(workspace->reverseEntries, static_cast<uint32_t>(count), sizeof(objDefReverseLookupTableUnit_s), meReverseLookupUnitCompare);
}
DETIP_NATIVE(sub_8224EE20, objDefInitGameExtensions);

// objDefGetIdFromClassName(className): the id of the class called className (without the "objDefId_" prefix), by
// binary search; 0 when there is none or the table is not built yet.
uint32_t objDefGetIdFromClassName(const char* className) {
  const objDefWorkspace_s* workspace = objDefGetWorkspace();
  const objDefReverseLookupTableUnit_s* entries = workspace->reverseEntries;
  if (entries == nullptr) {
    return 0;
  }
  int32_t low = 0;
  int32_t high = workspace->reverseCount - 1;
  while (low <= high) {
    const int32_t middle = (low + high) >> 1;
    const objDefReverseLookupTableUnit_s& unit = entries[middle];
    const int32_t order = gl::glStringCompare(unit.className, className);
    if (order < 0) {
      low = middle + 1;
    } else if (order > 0) {
      high = middle - 1;
    } else {
      return unit.classId;
    }
  }
  return 0;
}
DETIP_NATIVE(sub_8224EEE8, objDefGetIdFromClassName);

// meReverseLookupUnitCompare(a, b): the qsort order of two reverse lookup units, by class name.
int32_t meReverseLookupUnitCompare(const void* a, const void* b) {
  const auto* first = static_cast<const objDefReverseLookupTableUnit_s*>(a);
  const auto* second = static_cast<const objDefReverseLookupTableUnit_s*>(b);
  return gl::glStringCompare(first->className, second->className);
}
DETIP_NATIVE(sub_8224EF80, meReverseLookupUnitCompare);

// objFactoryNewInstX(params): a new instance of the class params names, or null for an unknown class.
objInst_s* objFactoryNewInstX(objParams_s* params) {
  const uint32_t defId = objDefGetIdFromClassName(params->classId + kClassIdPrefixLength);
  if (defId == 0) {
    return nullptr;
  }
  objInst_s* inst = nullptr;
  objFactoryCreate(defId, params, &inst, nullptr);
  return inst;
}
DETIP_NATIVE(sub_8224EF90, objFactoryNewInstX);

}  // namespace detip::native::obj
