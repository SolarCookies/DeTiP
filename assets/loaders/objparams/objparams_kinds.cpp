// The objparams kinds (docs/native_install.md 10.4, Objparams): each class an objparams asset names, and the native
// params structs its parameters are made of, in order (classes.py of the generator says why); then the assets read
// by name rather than by class. Written by tools/detip/objparams_records/gen.py; the parts are defined in the
// objparams_<family>.cpp files beside this one.

#include <algorithm>
#include <string_view>

#include "assets/loaders/objparams/objparams_members.h"

namespace detip::native::assets::objparams {

// clang-format off
extern const Part kPart_actorBodyParams_s;
extern const Part kPart_actorMindParams_s;
extern const Part kPart_actorMoveParams_s;
extern const Part kPart_actorParams_s;
extern const Part kPart_actorStrategyParams_s;
extern const Part kPart_avatarParams_s;
extern const Part kPart_backgroundParams_s;
extern const Part kPart_cursorParams_s;
extern const Part kPart_entityAvatarPinataBagParams_s;
extern const Part kPart_entityAvatarPinataBifPlantParams_s;
extern const Part kPart_entityAvatarPinataBifTreeParams_s;
extern const Part kPart_entityAvatarPinataBudParams_s;
extern const Part kPart_entityAvatarPinataCompetitorParams_s;
extern const Part kPart_entityAvatarPinataEggParams_s;
extern const Part kPart_entityAvatarPinataFlowerHeadParams_s;
extern const Part kPart_entityAvatarPinataFruitParams_s;
extern const Part kPart_entityAvatarPinataHouseBlockParams_s;
extern const Part kPart_entityAvatarPinataMoneyParams_s;
extern const Part kPart_entityAvatarPinataProduceParams_s;
extern const Part kPart_entityAvatarPinataPropParams_s;
extern const Part kPart_entityAvatarPinataSeedParams_s;
extern const Part kPart_entityAvatarPinataSlotMachineParams_s;
extern const Part kPart_entityAvatarPinataSweetParams_s;
extern const Part kPart_entityAvatarPinataToyParams_s;
extern const Part kPart_entityAvatarPinataVegetableParams_s;
extern const Part kPart_entityAvatarPinataWateringCanParams_s;
extern const Part kPart_entityAvatarTestMoveDataParams_s;
extern const Part kPart_entityBodyPinataParams_s;
extern const Part kPart_entityBodyPincamParams_s;
extern const Part kPart_entityMindPinataAnimalParams_s;
extern const Part kPart_entityMovePinataParams_s;
extern const Part kPart_entitySceneControlBootSecParams_s;
extern const Part kPart_entitySceneControlPinataAchievementsParams_s;
extern const Part kPart_entitySceneControlPinataAmbientTuneParams_s;
extern const Part kPart_entitySceneControlPinataAttackParams_s;
extern const Part kPart_entitySceneControlPinataBuilderParams_s;
extern const Part kPart_entitySceneControlPinataChallengesParams_s;
extern const Part kPart_entitySceneControlPinataCompetitionLobby2Params_s;
extern const Part kPart_entitySceneControlPinataCompetitionManagerParams_s;
extern const Part kPart_entitySceneControlPinataCompetitionRace2Params_s;
extern const Part kPart_entitySceneControlPinataCompetitionShowParams_s;
extern const Part kPart_entitySceneControlPinataCreditsParams_s;
extern const Part kPart_entitySceneControlPinataCursorControlParams_s;
extern const Part kPart_entitySceneControlPinataDastardosParams_s;
extern const Part kPart_entitySceneControlPinataDedosParams_s;
extern const Part kPart_entitySceneControlPinataDoctorParams_s;
extern const Part kPart_entitySceneControlPinataDummyPlayerParams_s;
extern const Part kPart_entitySceneControlPinataFight2Params_s;
extern const Part kPart_entitySceneControlPinataFightAudienceParams_s;
extern const Part kPart_entitySceneControlPinataFrontendParams_s;
extern const Part kPart_entitySceneControlPinataGardenFeatureEditorParams_s;
extern const Part kPart_entitySceneControlPinataGardenFeatureParams_s;
extern const Part kPart_entitySceneControlPinataGardenParams_s;
extern const Part kPart_entitySceneControlPinataGenerator2Params_s;
extern const Part kPart_entitySceneControlPinataHelpersParams_s;
extern const Part kPart_entitySceneControlPinataHuntParams_s;
extern const Part kPart_entitySceneControlPinataHunterParams_s;
extern const Part kPart_entitySceneControlPinataIntroVideoParams_s;
extern const Part kPart_entitySceneControlPinataJournalParams_s;
extern const Part kPart_entitySceneControlPinataMateMiniGameEditorParams_s;
extern const Part kPart_entitySceneControlPinataMateMiniGameParams_s;
extern const Part kPart_entitySceneControlPinataMateParams_s;
extern const Part kPart_entitySceneControlPinataMeetParams_s;
extern const Part kPart_entitySceneControlPinataPestStartFightsParams_s;
extern const Part kPart_entitySceneControlPinataPlayParams_s;
extern const Part kPart_entitySceneControlPinataRuffiansParams_s;
extern const Part kPart_entitySceneControlPinataSeedosParams_s;
extern const Part kPart_entitySceneControlPinataSlotMachineParams_s;
extern const Part kPart_entitySceneControlPinataStatusBarParams_s;
extern const Part kPart_entitySceneControlPinataTinkerParams_s;
extern const Part kPart_entitySceneControlPinataTitleGardenParams_s;
extern const Part kPart_entitySceneControlPinataWeatherControllerParams_s;
extern const Part kPart_entitySceneControlUIParams_s;
extern const Part kPart_entityStatePinataAnim2StandParams_s;
extern const Part kPart_entityStatePinataConcentrateParams_s;
extern const Part kPart_entityStatePinataExplodeParams_s;
extern const Part kPart_entityStatePinataFightParams_s;
extern const Part kPart_entityStatePinataFlyIntoParams_s;
extern const Part kPart_entityStatePinataFlyParams_s;
extern const Part kPart_entityStatePinataGiveDrugsParams_s;
extern const Part kPart_entityStatePinataGroomParams_s;
extern const Part kPart_entityStatePinataHelpParams_s;
extern const Part kPart_entityStatePinataHiddenParams_s;
extern const Part kPart_entityStatePinataHumanRocketParams_s;
extern const Part kPart_entityStatePinataImpactParams_s;
extern const Part kPart_entityStatePinataParalysedParams_s;
extern const Part kPart_entityStatePinataPathParams_s;
extern const Part kPart_entityStatePinataPerchParams_s;
extern const Part kPart_entityStatePinataPerformTrickParams_s;
extern const Part kPart_entityStatePinataSickParams_s;
extern const Part kPart_entityStatePinataSleepParams_s;
extern const Part kPart_entityStatePinataSquashParams_s;
extern const Part kPart_entityStatePinataStandParams_s;
extern const Part kPart_entityStatePinataStrafeParams_s;
extern const Part kPart_entityStatePinataTestAnimParams_s;
extern const Part kPart_entityStatePinataTiptoeParams_s;
extern const Part kPart_entityStatePinataTurnParams_s;
extern const Part kPart_entityStatePinataWalkParams_s;
extern const Part kPart_entityStrategyPinataAnimalParams_s;
extern const Part kPart_pinataactorParams_s;
extern const Part kPart_pinataavatarParams_s;
extern const Part kPart_pinatabgParams_s;
extern const Part kPart_sceneControlObjParams_s;

namespace {

constexpr const Part* kParts_actor[] = {&kPart_avatarParams_s, &kPart_actorParams_s};
constexpr const Part* kParts_actorBody[] = {&kPart_actorBodyParams_s};
constexpr const Part* kParts_avatar[] = {&kPart_avatarParams_s};
constexpr const Part* kParts_cursor[] = {&kPart_cursorParams_s};
constexpr const Part* kParts_entityAvatarPinataBag[] = {&kPart_avatarParams_s, &kPart_pinataavatarParams_s, &kPart_entityAvatarPinataBagParams_s};
constexpr const Part* kParts_entityAvatarPinataBifPlant[] = {&kPart_avatarParams_s, &kPart_pinataavatarParams_s, &kPart_entityAvatarPinataBifPlantParams_s};
constexpr const Part* kParts_entityAvatarPinataBifTree[] = {&kPart_avatarParams_s, &kPart_pinataavatarParams_s, &kPart_entityAvatarPinataBifTreeParams_s};
constexpr const Part* kParts_entityAvatarPinataBouncerBoard[] = {&kPart_avatarParams_s, &kPart_pinataavatarParams_s};
constexpr const Part* kParts_entityAvatarPinataBud[] = {&kPart_avatarParams_s, &kPart_pinataavatarParams_s, &kPart_entityAvatarPinataBudParams_s};
constexpr const Part* kParts_entityAvatarPinataBuilding[] = {&kPart_avatarParams_s, &kPart_pinataavatarParams_s};
constexpr const Part* kParts_entityAvatarPinataCameraTarget[] = {&kPart_avatarParams_s, &kPart_pinataavatarParams_s};
constexpr const Part* kParts_entityAvatarPinataCompetitor[] = {&kPart_entityAvatarPinataCompetitorParams_s};
constexpr const Part* kParts_entityAvatarPinataContract[] = {&kPart_avatarParams_s, &kPart_pinataavatarParams_s};
constexpr const Part* kParts_entityAvatarPinataCrate[] = {&kPart_avatarParams_s, &kPart_pinataavatarParams_s};
constexpr const Part* kParts_entityAvatarPinataCursor[] = {&kPart_avatarParams_s, &kPart_pinataavatarParams_s};
constexpr const Part* kParts_entityAvatarPinataEgg[] = {&kPart_avatarParams_s, &kPart_pinataavatarParams_s, &kPart_entityAvatarPinataEggParams_s};
constexpr const Part* kParts_entityAvatarPinataFence[] = {&kPart_avatarParams_s, &kPart_pinataavatarParams_s};
constexpr const Part* kParts_entityAvatarPinataFertiliser[] = {&kPart_avatarParams_s, &kPart_pinataavatarParams_s};
constexpr const Part* kParts_entityAvatarPinataFertiliserPile[] = {&kPart_avatarParams_s, &kPart_pinataavatarParams_s};
constexpr const Part* kParts_entityAvatarPinataFlowerHead[] = {&kPart_avatarParams_s, &kPart_pinataavatarParams_s, &kPart_entityAvatarPinataFlowerHeadParams_s};
constexpr const Part* kParts_entityAvatarPinataFruit[] = {&kPart_avatarParams_s, &kPart_pinataavatarParams_s, &kPart_entityAvatarPinataFruitParams_s};
constexpr const Part* kParts_entityAvatarPinataHome[] = {&kPart_avatarParams_s, &kPart_pinataavatarParams_s};
constexpr const Part* kParts_entityAvatarPinataHouseBlock[] = {&kPart_avatarParams_s, &kPart_pinataavatarParams_s, &kPart_entityAvatarPinataHouseBlockParams_s};
constexpr const Part* kParts_entityAvatarPinataJournal[] = {&kPart_avatarParams_s, &kPart_pinataavatarParams_s};
constexpr const Part* kParts_entityAvatarPinataLifeSweet[] = {&kPart_avatarParams_s, &kPart_pinataavatarParams_s, &kPart_entityAvatarPinataSweetParams_s};
constexpr const Part* kParts_entityAvatarPinataMoney[] = {&kPart_avatarParams_s, &kPart_pinataavatarParams_s, &kPart_entityAvatarPinataMoneyParams_s};
constexpr const Part* kParts_entityAvatarPinataPacket[] = {&kPart_avatarParams_s, &kPart_pinataavatarParams_s};
constexpr const Part* kParts_entityAvatarPinataPaving[] = {&kPart_avatarParams_s, &kPart_pinataavatarParams_s};
constexpr const Part* kParts_entityAvatarPinataProduce[] = {&kPart_avatarParams_s, &kPart_pinataavatarParams_s, &kPart_entityAvatarPinataProduceParams_s};
constexpr const Part* kParts_entityAvatarPinataProjectile[] = {&kPart_avatarParams_s, &kPart_pinataavatarParams_s};
constexpr const Part* kParts_entityAvatarPinataProp[] = {&kPart_avatarParams_s, &kPart_pinataavatarParams_s, &kPart_entityAvatarPinataPropParams_s};
constexpr const Part* kParts_entityAvatarPinataSeed[] = {&kPart_avatarParams_s, &kPart_pinataavatarParams_s, &kPart_entityAvatarPinataSeedParams_s};
constexpr const Part* kParts_entityAvatarPinataSeedHole[] = {&kPart_avatarParams_s, &kPart_pinataavatarParams_s};
constexpr const Part* kParts_entityAvatarPinataShopKeeper[] = {&kPart_avatarParams_s, &kPart_pinataavatarParams_s};
constexpr const Part* kParts_entityAvatarPinataSignpost[] = {&kPart_avatarParams_s, &kPart_pinataavatarParams_s};
constexpr const Part* kParts_entityAvatarPinataSlotMachine[] = {&kPart_avatarParams_s, &kPart_pinataavatarParams_s, &kPart_entityAvatarPinataSlotMachineParams_s};
constexpr const Part* kParts_entityAvatarPinataSpade[] = {&kPart_avatarParams_s, &kPart_pinataavatarParams_s};
constexpr const Part* kParts_entityAvatarPinataSpadePart[] = {&kPart_avatarParams_s, &kPart_pinataavatarParams_s};
constexpr const Part* kParts_entityAvatarPinataStore[] = {&kPart_avatarParams_s, &kPart_pinataavatarParams_s};
constexpr const Part* kParts_entityAvatarPinataSurface[] = {&kPart_avatarParams_s, &kPart_pinataavatarParams_s};
constexpr const Part* kParts_entityAvatarPinataSweet[] = {&kPart_avatarParams_s, &kPart_pinataavatarParams_s, &kPart_entityAvatarPinataSweetParams_s};
constexpr const Part* kParts_entityAvatarPinataToy[] = {&kPart_avatarParams_s, &kPart_pinataavatarParams_s, &kPart_entityAvatarPinataToyParams_s};
constexpr const Part* kParts_entityAvatarPinataTrap[] = {&kPart_avatarParams_s, &kPart_pinataavatarParams_s};
constexpr const Part* kParts_entityAvatarPinataTrickStick[] = {&kPart_avatarParams_s, &kPart_pinataavatarParams_s};
constexpr const Part* kParts_entityAvatarPinataVegetable[] = {&kPart_avatarParams_s, &kPart_pinataavatarParams_s, &kPart_entityAvatarPinataVegetableParams_s};
constexpr const Part* kParts_entityAvatarPinataWateringCan[] = {&kPart_avatarParams_s, &kPart_pinataavatarParams_s, &kPart_entityAvatarPinataWateringCanParams_s};
constexpr const Part* kParts_entityAvatarTestMoveData[] = {&kPart_avatarParams_s, &kPart_entityAvatarTestMoveDataParams_s};
constexpr const Part* kParts_entityBodyPinataAnimal[] = {&kPart_entityBodyPinataParams_s};
constexpr const Part* kParts_entityBodyPincam[] = {&kPart_entityBodyPincamParams_s};
constexpr const Part* kParts_entityMindPadControl[] = {&kPart_actorMindParams_s};
constexpr const Part* kParts_entityMindPinataAnimal[] = {&kPart_entityMindPinataAnimalParams_s};
constexpr const Part* kParts_entityMindPinataBasic[] = {&kPart_actorMindParams_s};
constexpr const Part* kParts_entityMindPincam[] = {&kPart_actorMindParams_s};
constexpr const Part* kParts_entityMovePinata[] = {&kPart_entityMovePinataParams_s};
constexpr const Part* kParts_entityMoveXYZnoG[] = {&kPart_actorMoveParams_s};
constexpr const Part* kParts_entityMoveXZGravity[] = {&kPart_actorMoveParams_s};
constexpr const Part* kParts_entitySceneControlBootSec[] = {&kPart_entitySceneControlBootSecParams_s};
constexpr const Part* kParts_entitySceneControlEditFxNextGenWizard[] = {&kPart_sceneControlObjParams_s};
constexpr const Part* kParts_entitySceneControlEditPinataAnimal[] = {&kPart_sceneControlObjParams_s};
constexpr const Part* kParts_entitySceneControlEditPinataHelper[] = {&kPart_sceneControlObjParams_s};
constexpr const Part* kParts_entitySceneControlPinataAchievements[] = {&kPart_entitySceneControlPinataAchievementsParams_s};
constexpr const Part* kParts_entitySceneControlPinataAmbientTune[] = {&kPart_entitySceneControlPinataAmbientTuneParams_s};
constexpr const Part* kParts_entitySceneControlPinataAttack[] = {&kPart_entitySceneControlPinataAttackParams_s};
constexpr const Part* kParts_entitySceneControlPinataBuilder[] = {&kPart_entitySceneControlPinataBuilderParams_s};
constexpr const Part* kParts_entitySceneControlPinataCameraSystem[] = {&kPart_sceneControlObjParams_s};
constexpr const Part* kParts_entitySceneControlPinataChallenges[] = {&kPart_entitySceneControlPinataChallengesParams_s};
constexpr const Part* kParts_entitySceneControlPinataCompetitionLobby2[] = {&kPart_entitySceneControlPinataCompetitionLobby2Params_s};
constexpr const Part* kParts_entitySceneControlPinataCompetitionManager[] = {&kPart_entitySceneControlPinataCompetitionManagerParams_s};
constexpr const Part* kParts_entitySceneControlPinataCompetitionRace2[] = {&kPart_entitySceneControlPinataCompetitionRace2Params_s};
constexpr const Part* kParts_entitySceneControlPinataCompetitionShow[] = {&kPart_entitySceneControlPinataCompetitionShowParams_s};
constexpr const Part* kParts_entitySceneControlPinataCredits[] = {&kPart_entitySceneControlPinataCreditsParams_s};
constexpr const Part* kParts_entitySceneControlPinataCursorControl[] = {&kPart_entitySceneControlPinataCursorControlParams_s};
constexpr const Part* kParts_entitySceneControlPinataCutscenePlayer[] = {&kPart_sceneControlObjParams_s};
constexpr const Part* kParts_entitySceneControlPinataDastardos[] = {&kPart_entitySceneControlPinataDastardosParams_s};
constexpr const Part* kParts_entitySceneControlPinataDedos[] = {&kPart_entitySceneControlPinataDedosParams_s};
constexpr const Part* kParts_entitySceneControlPinataDigitalObjects[] = {&kPart_sceneControlObjParams_s};
constexpr const Part* kParts_entitySceneControlPinataDoctor[] = {&kPart_entitySceneControlPinataDoctorParams_s};
constexpr const Part* kParts_entitySceneControlPinataDummyPlayer[] = {&kPart_entitySceneControlPinataDummyPlayerParams_s};
constexpr const Part* kParts_entitySceneControlPinataEdit[] = {&kPart_sceneControlObjParams_s};
constexpr const Part* kParts_entitySceneControlPinataFactory[] = {&kPart_sceneControlObjParams_s};
constexpr const Part* kParts_entitySceneControlPinataFight2[] = {&kPart_entitySceneControlPinataFight2Params_s};
constexpr const Part* kParts_entitySceneControlPinataFightAudience[] = {&kPart_entitySceneControlPinataFightAudienceParams_s};
constexpr const Part* kParts_entitySceneControlPinataFrontend[] = {&kPart_entitySceneControlPinataFrontendParams_s};
constexpr const Part* kParts_entitySceneControlPinataGarden[] = {&kPart_entitySceneControlPinataGardenParams_s};
constexpr const Part* kParts_entitySceneControlPinataGardenFeature[] = {&kPart_entitySceneControlPinataGardenFeatureParams_s};
constexpr const Part* kParts_entitySceneControlPinataGardenFeatureEditor[] = {&kPart_entitySceneControlPinataGardenFeatureEditorParams_s};
constexpr const Part* kParts_entitySceneControlPinataGenerator2[] = {&kPart_entitySceneControlPinataGenerator2Params_s};
constexpr const Part* kParts_entitySceneControlPinataHeadCamera[] = {&kPart_sceneControlObjParams_s};
constexpr const Part* kParts_entitySceneControlPinataHelpers[] = {&kPart_entitySceneControlPinataHelpersParams_s};
constexpr const Part* kParts_entitySceneControlPinataHouseInteriorBedroom[] = {&kPart_sceneControlObjParams_s};
constexpr const Part* kParts_entitySceneControlPinataHouseInteriorMateRoom[] = {&kPart_sceneControlObjParams_s};
constexpr const Part* kParts_entitySceneControlPinataHunt[] = {&kPart_entitySceneControlPinataHuntParams_s};
constexpr const Part* kParts_entitySceneControlPinataHunter[] = {&kPart_entitySceneControlPinataHunterParams_s};
constexpr const Part* kParts_entitySceneControlPinataIntroVideo[] = {&kPart_entitySceneControlPinataIntroVideoParams_s};
constexpr const Part* kParts_entitySceneControlPinataJournal[] = {&kPart_entitySceneControlPinataJournalParams_s};
constexpr const Part* kParts_entitySceneControlPinataLeaderboardsRead[] = {&kPart_entitySceneControlPinataCursorControlParams_s};
constexpr const Part* kParts_entitySceneControlPinataLeaderboardsWrite[] = {&kPart_entitySceneControlPinataPlayParams_s};
constexpr const Part* kParts_entitySceneControlPinataLive[] = {&kPart_sceneControlObjParams_s};
constexpr const Part* kParts_entitySceneControlPinataMate[] = {&kPart_entitySceneControlPinataMateParams_s};
constexpr const Part* kParts_entitySceneControlPinataMateMiniGame[] = {&kPart_entitySceneControlPinataMateMiniGameParams_s};
constexpr const Part* kParts_entitySceneControlPinataMateMiniGameEditor[] = {&kPart_entitySceneControlPinataMateMiniGameEditorParams_s};
constexpr const Part* kParts_entitySceneControlPinataMeet[] = {&kPart_entitySceneControlPinataMeetParams_s};
constexpr const Part* kParts_entitySceneControlPinataMist[] = {&kPart_sceneControlObjParams_s};
constexpr const Part* kParts_entitySceneControlPinataMonkeyPlayer[] = {&kPart_sceneControlObjParams_s};
constexpr const Part* kParts_entitySceneControlPinataNetCorrect[] = {&kPart_sceneControlObjParams_s};
constexpr const Part* kParts_entitySceneControlPinataPestStartFights[] = {&kPart_entitySceneControlPinataPestStartFightsParams_s};
constexpr const Part* kParts_entitySceneControlPinataPlay[] = {&kPart_entitySceneControlPinataPlayParams_s};
constexpr const Part* kParts_entitySceneControlPinataProfileShopLoad[] = {&kPart_sceneControlObjParams_s};
constexpr const Part* kParts_entitySceneControlPinataRuffians[] = {&kPart_entitySceneControlPinataRuffiansParams_s};
constexpr const Part* kParts_entitySceneControlPinataScript[] = {&kPart_sceneControlObjParams_s};
constexpr const Part* kParts_entitySceneControlPinataSeedos[] = {&kPart_entitySceneControlPinataSeedosParams_s};
constexpr const Part* kParts_entitySceneControlPinataSlotMachine[] = {&kPart_entitySceneControlPinataSlotMachineParams_s};
constexpr const Part* kParts_entitySceneControlPinataStatusBar[] = {&kPart_entitySceneControlPinataStatusBarParams_s};
constexpr const Part* kParts_entitySceneControlPinataStore[] = {&kPart_sceneControlObjParams_s};
constexpr const Part* kParts_entitySceneControlPinataStork[] = {&kPart_sceneControlObjParams_s};
constexpr const Part* kParts_entitySceneControlPinataSubGarden[] = {&kPart_sceneControlObjParams_s};
constexpr const Part* kParts_entitySceneControlPinataTinker[] = {&kPart_entitySceneControlPinataTinkerParams_s};
constexpr const Part* kParts_entitySceneControlPinataTitleGarden[] = {&kPart_entitySceneControlPinataTitleGardenParams_s};
constexpr const Part* kParts_entitySceneControlPinataWeatherController[] = {&kPart_entitySceneControlPinataWeatherControllerParams_s};
constexpr const Part* kParts_entitySceneControlPinataWind[] = {&kPart_sceneControlObjParams_s};
constexpr const Part* kParts_entitySceneControlUI[] = {&kPart_entitySceneControlUIParams_s};
constexpr const Part* kParts_entitySceneControlXeafController[] = {&kPart_sceneControlObjParams_s};
constexpr const Part* kParts_entityStatePinataAnim2Stand[] = {&kPart_entityStatePinataAnim2StandParams_s};
constexpr const Part* kParts_entityStatePinataClimb[] = {&kPart_entityStatePinataPathParams_s};
constexpr const Part* kParts_entityStatePinataCocoon[] = {&kPart_entityStatePinataAnim2StandParams_s};
constexpr const Part* kParts_entityStatePinataConcentrate[] = {&kPart_entityStatePinataConcentrateParams_s};
constexpr const Part* kParts_entityStatePinataDizzy[] = {&kPart_entityStatePinataAnim2StandParams_s};
constexpr const Part* kParts_entityStatePinataDrink[] = {&kPart_entityStatePinataAnim2StandParams_s};
constexpr const Part* kParts_entityStatePinataEat[] = {&kPart_entityStatePinataAnim2StandParams_s};
constexpr const Part* kParts_entityStatePinataExplode[] = {&kPart_entityStatePinataExplodeParams_s};
constexpr const Part* kParts_entityStatePinataFight[] = {&kPart_entityStatePinataFightParams_s};
constexpr const Part* kParts_entityStatePinataFly[] = {&kPart_entityStatePinataFlyParams_s};
constexpr const Part* kParts_entityStatePinataFlyInto[] = {&kPart_entityStatePinataFlyIntoParams_s};
constexpr const Part* kParts_entityStatePinataFlyPath[] = {&kPart_entityStatePinataPathParams_s};
constexpr const Part* kParts_entityStatePinataGiveDrugs[] = {&kPart_entityStatePinataGiveDrugsParams_s};
constexpr const Part* kParts_entityStatePinataGroom[] = {&kPart_entityStatePinataGroomParams_s};
constexpr const Part* kParts_entityStatePinataHelp[] = {&kPart_entityStatePinataHelpParams_s};
constexpr const Part* kParts_entityStatePinataHidden[] = {&kPart_entityStatePinataHiddenParams_s};
constexpr const Part* kParts_entityStatePinataHumanRocket[] = {&kPart_entityStatePinataHumanRocketParams_s};
constexpr const Part* kParts_entityStatePinataImpact[] = {&kPart_entityStatePinataImpactParams_s};
constexpr const Part* kParts_entityStatePinataKnockBack[] = {&kPart_entityStatePinataAnim2StandParams_s};
constexpr const Part* kParts_entityStatePinataParalysed[] = {&kPart_entityStatePinataParalysedParams_s};
constexpr const Part* kParts_entityStatePinataPerch[] = {&kPart_entityStatePinataPerchParams_s};
constexpr const Part* kParts_entityStatePinataPerformTrick[] = {&kPart_entityStatePinataPerformTrickParams_s};
constexpr const Part* kParts_entityStatePinataProduceReady[] = {&kPart_entityStatePinataAnim2StandParams_s};
constexpr const Part* kParts_entityStatePinataRest[] = {&kPart_entityStatePinataAnim2StandParams_s};
constexpr const Part* kParts_entityStatePinataSick[] = {&kPart_entityStatePinataSickParams_s};
constexpr const Part* kParts_entityStatePinataSleep[] = {&kPart_entityStatePinataSleepParams_s};
constexpr const Part* kParts_entityStatePinataSpecialOnTarget[] = {&kPart_entityStatePinataAnim2StandParams_s};
constexpr const Part* kParts_entityStatePinataSquash[] = {&kPart_entityStatePinataSquashParams_s};
constexpr const Part* kParts_entityStatePinataStand[] = {&kPart_entityStatePinataStandParams_s};
constexpr const Part* kParts_entityStatePinataStrafe[] = {&kPart_entityStatePinataStrafeParams_s};
constexpr const Part* kParts_entityStatePinataTestAnim[] = {&kPart_entityStatePinataTestAnimParams_s};
constexpr const Part* kParts_entityStatePinataTimeBomb[] = {&kPart_entityStatePinataAnim2StandParams_s};
constexpr const Part* kParts_entityStatePinataTiptoe[] = {&kPart_entityStatePinataTiptoeParams_s};
constexpr const Part* kParts_entityStatePinataTurn[] = {&kPart_entityStatePinataTurnParams_s};
constexpr const Part* kParts_entityStatePinataWalk[] = {&kPart_entityStatePinataWalkParams_s};
constexpr const Part* kParts_entityStatePinataWalkPath[] = {&kPart_entityStatePinataPathParams_s};
constexpr const Part* kParts_entityStrategyPinataAnimal[] = {&kPart_entityStrategyPinataAnimalParams_s};
constexpr const Part* kParts_entityStrategyPincam[] = {&kPart_actorStrategyParams_s};
constexpr const Part* kParts_pinataactor[] = {&kPart_avatarParams_s, &kPart_actorParams_s, &kPart_pinataactorParams_s};
constexpr const Part* kParts_pinatabg[] = {&kPart_avatarParams_s, &kPart_backgroundParams_s, &kPart_pinatabgParams_s};

constexpr Kind kKinds[] = {
    {"actor", kParts_actor},
    {"actorBody", kParts_actorBody},
    {"avatar", kParts_avatar},
    {"cursor", kParts_cursor},
    {"entityAvatarPinataBag", kParts_entityAvatarPinataBag},
    {"entityAvatarPinataBifPlant", kParts_entityAvatarPinataBifPlant},
    {"entityAvatarPinataBifTree", kParts_entityAvatarPinataBifTree},
    {"entityAvatarPinataBouncerBoard", kParts_entityAvatarPinataBouncerBoard},
    {"entityAvatarPinataBud", kParts_entityAvatarPinataBud},
    {"entityAvatarPinataBuilding", kParts_entityAvatarPinataBuilding},
    {"entityAvatarPinataCameraTarget", kParts_entityAvatarPinataCameraTarget},
    {"entityAvatarPinataCompetitor", kParts_entityAvatarPinataCompetitor},
    {"entityAvatarPinataContract", kParts_entityAvatarPinataContract},
    {"entityAvatarPinataCrate", kParts_entityAvatarPinataCrate},
    {"entityAvatarPinataCursor", kParts_entityAvatarPinataCursor},
    {"entityAvatarPinataEgg", kParts_entityAvatarPinataEgg},
    {"entityAvatarPinataFence", kParts_entityAvatarPinataFence},
    {"entityAvatarPinataFertiliser", kParts_entityAvatarPinataFertiliser},
    {"entityAvatarPinataFertiliserPile", kParts_entityAvatarPinataFertiliserPile},
    {"entityAvatarPinataFlowerHead", kParts_entityAvatarPinataFlowerHead},
    {"entityAvatarPinataFruit", kParts_entityAvatarPinataFruit},
    {"entityAvatarPinataHome", kParts_entityAvatarPinataHome},
    {"entityAvatarPinataHouseBlock", kParts_entityAvatarPinataHouseBlock},
    {"entityAvatarPinataJournal", kParts_entityAvatarPinataJournal},
    {"entityAvatarPinataLifeSweet", kParts_entityAvatarPinataLifeSweet},
    {"entityAvatarPinataMoney", kParts_entityAvatarPinataMoney},
    {"entityAvatarPinataPacket", kParts_entityAvatarPinataPacket},
    {"entityAvatarPinataPaving", kParts_entityAvatarPinataPaving},
    {"entityAvatarPinataProduce", kParts_entityAvatarPinataProduce},
    {"entityAvatarPinataProjectile", kParts_entityAvatarPinataProjectile},
    {"entityAvatarPinataProp", kParts_entityAvatarPinataProp},
    {"entityAvatarPinataSeed", kParts_entityAvatarPinataSeed},
    {"entityAvatarPinataSeedHole", kParts_entityAvatarPinataSeedHole},
    {"entityAvatarPinataShopKeeper", kParts_entityAvatarPinataShopKeeper},
    {"entityAvatarPinataSignpost", kParts_entityAvatarPinataSignpost},
    {"entityAvatarPinataSlotMachine", kParts_entityAvatarPinataSlotMachine},
    {"entityAvatarPinataSpade", kParts_entityAvatarPinataSpade},
    {"entityAvatarPinataSpadePart", kParts_entityAvatarPinataSpadePart},
    {"entityAvatarPinataStore", kParts_entityAvatarPinataStore},
    {"entityAvatarPinataSurface", kParts_entityAvatarPinataSurface},
    {"entityAvatarPinataSweet", kParts_entityAvatarPinataSweet},
    {"entityAvatarPinataToy", kParts_entityAvatarPinataToy},
    {"entityAvatarPinataTrap", kParts_entityAvatarPinataTrap},
    {"entityAvatarPinataTrickStick", kParts_entityAvatarPinataTrickStick},
    {"entityAvatarPinataVegetable", kParts_entityAvatarPinataVegetable},
    {"entityAvatarPinataWateringCan", kParts_entityAvatarPinataWateringCan},
    {"entityAvatarTestMoveData", kParts_entityAvatarTestMoveData},
    {"entityBodyPinataAnimal", kParts_entityBodyPinataAnimal},
    {"entityBodyPincam", kParts_entityBodyPincam},
    {"entityMindPadControl", kParts_entityMindPadControl},
    {"entityMindPinataAnimal", kParts_entityMindPinataAnimal},
    {"entityMindPinataBasic", kParts_entityMindPinataBasic},
    {"entityMindPincam", kParts_entityMindPincam},
    {"entityMovePinata", kParts_entityMovePinata},
    {"entityMoveXYZnoG", kParts_entityMoveXYZnoG},
    {"entityMoveXZGravity", kParts_entityMoveXZGravity},
    {"entitySceneControlBootSec", kParts_entitySceneControlBootSec},
    {"entitySceneControlEditFxNextGenWizard", kParts_entitySceneControlEditFxNextGenWizard},
    {"entitySceneControlEditPinataAnimal", kParts_entitySceneControlEditPinataAnimal},
    {"entitySceneControlEditPinataHelper", kParts_entitySceneControlEditPinataHelper},
    {"entitySceneControlPinataAchievements", kParts_entitySceneControlPinataAchievements},
    {"entitySceneControlPinataAmbientTune", kParts_entitySceneControlPinataAmbientTune},
    {"entitySceneControlPinataAttack", kParts_entitySceneControlPinataAttack},
    {"entitySceneControlPinataBuilder", kParts_entitySceneControlPinataBuilder},
    {"entitySceneControlPinataCameraSystem", kParts_entitySceneControlPinataCameraSystem},
    {"entitySceneControlPinataChallenges", kParts_entitySceneControlPinataChallenges},
    {"entitySceneControlPinataCompetitionLobby2", kParts_entitySceneControlPinataCompetitionLobby2},
    {"entitySceneControlPinataCompetitionManager", kParts_entitySceneControlPinataCompetitionManager},
    {"entitySceneControlPinataCompetitionRace2", kParts_entitySceneControlPinataCompetitionRace2},
    {"entitySceneControlPinataCompetitionShow", kParts_entitySceneControlPinataCompetitionShow},
    {"entitySceneControlPinataCredits", kParts_entitySceneControlPinataCredits},
    {"entitySceneControlPinataCursorControl", kParts_entitySceneControlPinataCursorControl},
    {"entitySceneControlPinataCutscenePlayer", kParts_entitySceneControlPinataCutscenePlayer},
    {"entitySceneControlPinataDastardos", kParts_entitySceneControlPinataDastardos},
    {"entitySceneControlPinataDedos", kParts_entitySceneControlPinataDedos},
    {"entitySceneControlPinataDigitalObjects", kParts_entitySceneControlPinataDigitalObjects},
    {"entitySceneControlPinataDoctor", kParts_entitySceneControlPinataDoctor},
    {"entitySceneControlPinataDummyPlayer", kParts_entitySceneControlPinataDummyPlayer},
    {"entitySceneControlPinataEdit", kParts_entitySceneControlPinataEdit},
    {"entitySceneControlPinataFactory", kParts_entitySceneControlPinataFactory},
    {"entitySceneControlPinataFight2", kParts_entitySceneControlPinataFight2},
    {"entitySceneControlPinataFightAudience", kParts_entitySceneControlPinataFightAudience},
    {"entitySceneControlPinataFrontend", kParts_entitySceneControlPinataFrontend},
    {"entitySceneControlPinataGarden", kParts_entitySceneControlPinataGarden},
    {"entitySceneControlPinataGardenFeature", kParts_entitySceneControlPinataGardenFeature},
    {"entitySceneControlPinataGardenFeatureEditor", kParts_entitySceneControlPinataGardenFeatureEditor},
    {"entitySceneControlPinataGenerator2", kParts_entitySceneControlPinataGenerator2},
    {"entitySceneControlPinataHeadCamera", kParts_entitySceneControlPinataHeadCamera},
    {"entitySceneControlPinataHelpers", kParts_entitySceneControlPinataHelpers},
    {"entitySceneControlPinataHouseInteriorBedroom", kParts_entitySceneControlPinataHouseInteriorBedroom},
    {"entitySceneControlPinataHouseInteriorMateRoom", kParts_entitySceneControlPinataHouseInteriorMateRoom},
    {"entitySceneControlPinataHunt", kParts_entitySceneControlPinataHunt},
    {"entitySceneControlPinataHunter", kParts_entitySceneControlPinataHunter},
    {"entitySceneControlPinataIntroVideo", kParts_entitySceneControlPinataIntroVideo},
    {"entitySceneControlPinataJournal", kParts_entitySceneControlPinataJournal},
    {"entitySceneControlPinataLeaderboardsRead", kParts_entitySceneControlPinataLeaderboardsRead},
    {"entitySceneControlPinataLeaderboardsWrite", kParts_entitySceneControlPinataLeaderboardsWrite},
    {"entitySceneControlPinataLive", kParts_entitySceneControlPinataLive},
    {"entitySceneControlPinataMate", kParts_entitySceneControlPinataMate},
    {"entitySceneControlPinataMateMiniGame", kParts_entitySceneControlPinataMateMiniGame},
    {"entitySceneControlPinataMateMiniGameEditor", kParts_entitySceneControlPinataMateMiniGameEditor},
    {"entitySceneControlPinataMeet", kParts_entitySceneControlPinataMeet},
    {"entitySceneControlPinataMist", kParts_entitySceneControlPinataMist},
    {"entitySceneControlPinataMonkeyPlayer", kParts_entitySceneControlPinataMonkeyPlayer},
    {"entitySceneControlPinataNetCorrect", kParts_entitySceneControlPinataNetCorrect},
    {"entitySceneControlPinataPestStartFights", kParts_entitySceneControlPinataPestStartFights},
    {"entitySceneControlPinataPlay", kParts_entitySceneControlPinataPlay},
    {"entitySceneControlPinataProfileShopLoad", kParts_entitySceneControlPinataProfileShopLoad},
    {"entitySceneControlPinataRuffians", kParts_entitySceneControlPinataRuffians},
    {"entitySceneControlPinataScript", kParts_entitySceneControlPinataScript},
    {"entitySceneControlPinataSeedos", kParts_entitySceneControlPinataSeedos},
    {"entitySceneControlPinataSlotMachine", kParts_entitySceneControlPinataSlotMachine},
    {"entitySceneControlPinataStatusBar", kParts_entitySceneControlPinataStatusBar},
    {"entitySceneControlPinataStore", kParts_entitySceneControlPinataStore},
    {"entitySceneControlPinataStork", kParts_entitySceneControlPinataStork},
    {"entitySceneControlPinataSubGarden", kParts_entitySceneControlPinataSubGarden},
    {"entitySceneControlPinataTinker", kParts_entitySceneControlPinataTinker},
    {"entitySceneControlPinataTitleGarden", kParts_entitySceneControlPinataTitleGarden},
    {"entitySceneControlPinataWeatherController", kParts_entitySceneControlPinataWeatherController},
    {"entitySceneControlPinataWind", kParts_entitySceneControlPinataWind},
    {"entitySceneControlUI", kParts_entitySceneControlUI},
    {"entitySceneControlXeafController", kParts_entitySceneControlXeafController},
    {"entityStatePinataAnim2Stand", kParts_entityStatePinataAnim2Stand},
    {"entityStatePinataClimb", kParts_entityStatePinataClimb},
    {"entityStatePinataCocoon", kParts_entityStatePinataCocoon},
    {"entityStatePinataConcentrate", kParts_entityStatePinataConcentrate},
    {"entityStatePinataDizzy", kParts_entityStatePinataDizzy},
    {"entityStatePinataDrink", kParts_entityStatePinataDrink},
    {"entityStatePinataEat", kParts_entityStatePinataEat},
    {"entityStatePinataExplode", kParts_entityStatePinataExplode},
    {"entityStatePinataFight", kParts_entityStatePinataFight},
    {"entityStatePinataFly", kParts_entityStatePinataFly},
    {"entityStatePinataFlyInto", kParts_entityStatePinataFlyInto},
    {"entityStatePinataFlyPath", kParts_entityStatePinataFlyPath},
    {"entityStatePinataGiveDrugs", kParts_entityStatePinataGiveDrugs},
    {"entityStatePinataGroom", kParts_entityStatePinataGroom},
    {"entityStatePinataHelp", kParts_entityStatePinataHelp},
    {"entityStatePinataHidden", kParts_entityStatePinataHidden},
    {"entityStatePinataHumanRocket", kParts_entityStatePinataHumanRocket},
    {"entityStatePinataImpact", kParts_entityStatePinataImpact},
    {"entityStatePinataKnockBack", kParts_entityStatePinataKnockBack},
    {"entityStatePinataParalysed", kParts_entityStatePinataParalysed},
    {"entityStatePinataPerch", kParts_entityStatePinataPerch},
    {"entityStatePinataPerformTrick", kParts_entityStatePinataPerformTrick},
    {"entityStatePinataProduceReady", kParts_entityStatePinataProduceReady},
    {"entityStatePinataRest", kParts_entityStatePinataRest},
    {"entityStatePinataSick", kParts_entityStatePinataSick},
    {"entityStatePinataSleep", kParts_entityStatePinataSleep},
    {"entityStatePinataSpecialOnTarget", kParts_entityStatePinataSpecialOnTarget},
    {"entityStatePinataSquash", kParts_entityStatePinataSquash},
    {"entityStatePinataStand", kParts_entityStatePinataStand},
    {"entityStatePinataStrafe", kParts_entityStatePinataStrafe},
    {"entityStatePinataTestAnim", kParts_entityStatePinataTestAnim},
    {"entityStatePinataTimeBomb", kParts_entityStatePinataTimeBomb},
    {"entityStatePinataTiptoe", kParts_entityStatePinataTiptoe},
    {"entityStatePinataTurn", kParts_entityStatePinataTurn},
    {"entityStatePinataWalk", kParts_entityStatePinataWalk},
    {"entityStatePinataWalkPath", kParts_entityStatePinataWalkPath},
    {"entityStrategyPinataAnimal", kParts_entityStrategyPinataAnimal},
    {"entityStrategyPincam", kParts_entityStrategyPincam},
    {"pinataactor", kParts_pinataactor},
    {"pinatabg", kParts_pinatabg},
};

constexpr Named kNamed[] = {
    {"aid_objparams_pinata_actorstate_animal_flypathcontinue", "entityStatePinataFlyPath"},
    {"aid_objparams_pinata_actorstate_animal_walkpathcontinue", "entityStatePinataWalkPath"},
    {"aid_objparams_pinata_avatar_test_astar", "avatar"},
    {"aid_objparams_pinata_mind_animal", "entityMindPinataAnimal"},
    {"aid_objparams_pinata_mind_helper", "entityMindPinataAnimal"},
};

}  // namespace
// clang-format on

std::span<const Kind> Kinds() { return kKinds; }

std::span<const Named> NamedAssets() { return kNamed; }

const Kind* FindKind(std::string_view name) {
  const auto found = std::find_if(std::begin(kKinds), std::end(kKinds), [&](const Kind& kind) { return kind.name == name; });
  return found == std::end(kKinds) ? nullptr : &*found;
}

}  // namespace detip::native::assets::objparams
