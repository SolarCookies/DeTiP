// The objparams converter (docs/native_install.md 2.4 and 10.4): every object parameters asset (type objparams, 309 in
// the retail build: what each object class, scene controller, state, mind and avatar is built from) to one json file,
// content/objparams/<name>.json. Each is the only asset of a plain caff, one .data section with no relocations: the
// parameters of the class its classId names, big endian, as the guest's construct functions read them.
//
// The game reads each through its class's native params structs, which the objparams loader
// (assets/loaders/objparams.cpp) fills by member name: so the json gives every member nested as the structs nest,
// each at its own width and kind. An asset's kind is its class (objParams_s.classId without "objDefId_"), or for the
// few read by name (an empty classId, or a test asset of another class's size) the kind kNamed gives; a kind lists its
// parts, the structs its parameters are made of in order, each after the one before at that size rounded up to the
// part's alignment (an avatar's: avatarParams_s, pinataavatarParams_s, then the class's own). The parts and kinds below
// are the native structs as the guest lays them out, written by tools/detip/objparams_records/gen.py from the structs
// and held by it against every asset; a part is a list of
//
//   <type> <path>@<offset>   a member at the part's offset; its path is its place in the json object of the part
//                            ("base.__objParameters.tag", "subGardens[1].dayTunes")
//
// with the types u8 i8 u16 i16 u32 i32 f32 (a value that is not a finite number as the string of its bits), aid (the
// asset's name, 16 hex digits for an aid no asset of the index has, empty for none), aid[N] (N of them), char[N] (text
// of at most N characters, the rest zero), <type>[N] (N of them, a json array), hex[N] (bytes the struct does not name
// yet, as hex digits), and three the json leaves out: size (the parameters' size, which must be the asset's), runtime[N]
// (the parameters' own aid and pointers, which the game sets: zero in every asset) and zero[N] (padding and unknown
// bytes zero in every asset). An asset is refused when a byte no member names, or a runtime or zero member, is not zero,
// or its size is not its kind's. The json:
//
//   {"asset": "aid_objparams_pinata_scenecontrol_ambienttune", "aid": "...", "kind": "entitySceneControlPinataAmbientTune",
//    "size": 2384, "record": {"entitySceneControlPinataAmbientTune": {"base": {"__objParameters": {"tag": ...}, ...},
//                             "mainGarden": {"dayTunes": "aid_misc_pinata_audio_cuelist_ambienttune_tune_day", ...}}}}

#include <algorithm>
#include <bit>
#include <charconv>
#include <cmath>
#include <cstdlib>
#include <format>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "install/asset_reader.h"
#include "install/caff.h"
#include "install/converters/converter.h"
#include "install/game_index.h"

namespace detip::install {

namespace {

// Version 2: the competitor's race members named mode, padIndex and role (were unknown_1CC, unknown_1D0 and synced).
// Version 3: the race's tuning typed whole (its curves and the racers' course were raw bytes in the console's order),
// and its cluster seed named pointsPerCluster.
// Version 4: the race's tuning given the racers' course names (one struct now: wraps, runUp, coastScale, the walk curve,
// hopScale, the hard skill set, the lane choice and the lanes' tuning), and the racer's mode a word as it is named.
constexpr uint32_t kVersion = 4;
constexpr std::string_view kTypes[] = {"objparams"};
constexpr std::string_view kFolder = "objparams/";

// objParams_s.classId: "objDefId_" and the class's name, 64 characters at +74 of every asset.
constexpr uint32_t kClassIdOffset = 74;
constexpr uint32_t kClassIdSize = 64;
constexpr std::string_view kClassIdPrefix = "objDefId_";

// ---------------------------------------------------------------------------------------------------------------------
// The parts and kinds (generated with assets/loaders/objparams/; edit them through the generator)
// ---------------------------------------------------------------------------------------------------------------------

struct PartText {
  std::string_view record;
  uint32_t size;   // the guest's
  uint32_t align;  // the guest's
  std::string_view items;
};

struct KindText {
  std::string_view kind;
  std::string_view parts;  // the parts' records in order, space separated
};

struct NamedText {
  std::string_view asset;
  std::string_view kind;
};

// clang-format off
// ---- generated: begin ----
constexpr PartText kParts[] = {
    {"actorBodyParams_s", 624, 4,
     "runtime[8] params.objParamsAid@0;"
     "size params.size@8;"
     "char[64] params.tag@10;"
     "char[64] params.classId@74;"
     "zero[2] params.unknown_8A@138;"
     "runtime[4] params.scene@140;"
     "i32 params.idParams.useParams@144;"
     "i32 params.idParams.createdLocally@148;"
     "u16 params.idParams.id.id@152;"
     "u8 params.idParams.id.key@154;"
     "zero[1] params.idParams.id.unknown_03@155;"
     "u8 params.idParams.id.save@156;"
     "zero[1] params.idParams.id.unknown_05@157;"
     "zero[2] params.idParams.unknown_0E@158;"
     "u32 params.netSyncParams.properties@160;"
     "u32 params.netSyncParams.dirtyFlags@164;"
     "u32 params.netSyncParams.doProperties@168;"
     "f32 params.netSyncParams.updateDelayTimerDefault@172;"
     "f32 params.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] params.unknown_B4@180;"
     "char[128] stateTableAid@184;"
     "zero[128] unknown_138@312;"
     "char[64] stateName@440;"
     "f32 sizeVariation@504;"
     "f32 height@508;"
     "f32 radius@512;"
     "f32 width@516;"
     "zero[4] unknown_208@520;"
     "u8 deflectPriority@524;"
     "char[67] surfaceTag@525;"
     "runtime[4] actor@592;"
     "u32 surfaceAffectedBy@596;"
     "u32 boundingVolumeMask@600;"
     "u32 waterTests@604;"
     "f32 testDist@608;"
     "f32 hitDist@612;"
     "aid breathEmitterAid@616;"},
    {"actorMindParams_s", 336, 4,
     "runtime[8] params.objParamsAid@0;"
     "size params.size@8;"
     "char[64] params.tag@10;"
     "char[64] params.classId@74;"
     "zero[2] params.unknown_8A@138;"
     "runtime[4] params.scene@140;"
     "i32 params.idParams.useParams@144;"
     "i32 params.idParams.createdLocally@148;"
     "u16 params.idParams.id.id@152;"
     "u8 params.idParams.id.key@154;"
     "zero[1] params.idParams.id.unknown_03@155;"
     "u8 params.idParams.id.save@156;"
     "zero[1] params.idParams.id.unknown_05@157;"
     "zero[2] params.idParams.unknown_0E@158;"
     "u32 params.netSyncParams.properties@160;"
     "u32 params.netSyncParams.dirtyFlags@164;"
     "u32 params.netSyncParams.doProperties@168;"
     "f32 params.netSyncParams.updateDelayTimerDefault@172;"
     "f32 params.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] params.unknown_B4@180;"
     "char[128] scriptTableAid@184;"
     "f32 reactionTimeMin@312;"
     "f32 reactionTimeMax@316;"
     "hex[12] unknown_140@320;"
     "runtime[4] actor@332;"},
    {"actorMoveParams_s", 192, 4,
     "runtime[8] params.objParamsAid@0;"
     "size params.size@8;"
     "char[64] params.tag@10;"
     "char[64] params.classId@74;"
     "zero[2] params.unknown_8A@138;"
     "runtime[4] params.scene@140;"
     "i32 params.idParams.useParams@144;"
     "i32 params.idParams.createdLocally@148;"
     "u16 params.idParams.id.id@152;"
     "u8 params.idParams.id.key@154;"
     "zero[1] params.idParams.id.unknown_03@155;"
     "u8 params.idParams.id.save@156;"
     "zero[1] params.idParams.id.unknown_05@157;"
     "zero[2] params.idParams.unknown_0E@158;"
     "u32 params.netSyncParams.properties@160;"
     "u32 params.netSyncParams.dirtyFlags@164;"
     "u32 params.netSyncParams.doProperties@168;"
     "f32 params.netSyncParams.updateDelayTimerDefault@172;"
     "f32 params.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] params.unknown_B4@180;"
     "runtime[4] body@184;"
     "zero[4] unknown_BC@188;"},
    {"actorParams_s", 544, 4,
     "u32 type@0;"
     "u32 basis@4;"
     "u32 flightModel@8;"
     "u32 threat@12;"
     "char[128] strategyAid@16;"
     "runtime[4] strategyPtr@144;"
     "char[128] mindAid@148;"
     "runtime[4] mindPtr@276;"
     "char[128] bodyAid@280;"
     "runtime[4] bodyPtr@408;"
     "zero[132] unknown_364@412;"},
    {"actorStrategyParams_s", 576, 4,
     "runtime[8] params.objParamsAid@0;"
     "size params.size@8;"
     "char[64] params.tag@10;"
     "char[64] params.classId@74;"
     "zero[2] params.unknown_8A@138;"
     "runtime[4] params.scene@140;"
     "i32 params.idParams.useParams@144;"
     "i32 params.idParams.createdLocally@148;"
     "u16 params.idParams.id.id@152;"
     "u8 params.idParams.id.key@154;"
     "zero[1] params.idParams.id.unknown_03@155;"
     "u8 params.idParams.id.save@156;"
     "zero[1] params.idParams.id.unknown_05@157;"
     "zero[2] params.idParams.unknown_0E@158;"
     "u32 params.netSyncParams.properties@160;"
     "u32 params.netSyncParams.dirtyFlags@164;"
     "u32 params.netSyncParams.doProperties@168;"
     "f32 params.netSyncParams.updateDelayTimerDefault@172;"
     "f32 params.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] params.unknown_B4@180;"
     "runtime[4] actor@184;"
     "char[64] strategyName@188;"
     "char[64] postCelebrateStrategyId@252;"
     "char[64] postDroneActionId@316;"
     "char[64] noTargetStrategyId@380;"
     "char[64] noTargetInvisibleStrategyId@444;"
     "char[64] actionResumedStrategyId@508;"
     "zero[4] unknown_23C@572;"},
    {"avatarParams_s", 456, 8,
     "runtime[8] objParams.objParamsAid@0;"
     "size objParams.size@8;"
     "char[64] objParams.tag@10;"
     "char[64] objParams.classId@74;"
     "zero[2] objParams.unknown_8A@138;"
     "runtime[4] objParams.scene@140;"
     "i32 objParams.idParams.useParams@144;"
     "i32 objParams.idParams.createdLocally@148;"
     "u16 objParams.idParams.id.id@152;"
     "u8 objParams.idParams.id.key@154;"
     "zero[1] objParams.idParams.id.unknown_03@155;"
     "u8 objParams.idParams.id.save@156;"
     "zero[1] objParams.idParams.id.unknown_05@157;"
     "zero[2] objParams.idParams.unknown_0E@158;"
     "u32 objParams.netSyncParams.properties@160;"
     "u32 objParams.netSyncParams.dirtyFlags@164;"
     "u32 objParams.netSyncParams.doProperties@168;"
     "f32 objParams.netSyncParams.updateDelayTimerDefault@172;"
     "f32 objParams.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] objParams.unknown_B4@180;"
     "f32 position.x@184;"
     "f32 position.y@188;"
     "f32 position.z@192;"
     "f32 rotation.p@196;"
     "f32 rotation.y@200;"
     "f32 rotation.r@204;"
     "f32 scale@208;"
     "f32 modelScale@212;"
     "aid modelAid@216;"
     "aid skeletonAid@224;"
     "aid animAid@232;"
     "u8[8] animName@240;"
     "aid animTableAid@248;"
     "aid calloutAid@256;"
     "aid emitterAid@264;"
     "u16 emitterJoint@272;"
     "zero[6] unknown_112@274;"
     "u16 markerUniqueId@280;"
     "u16 markerChildId@282;"
     "i32 shadowType@284;"
     "zero[4] unknown_120@288;"
     "u32 netSyncType@292;"
     "aid expressions[0].aid@296;"
     "f32 expressions[0].blendTime@304;"
     "aid expressions[1].aid@312;"
     "f32 expressions[1].blendTime@320;"
     "aid expressions[2].aid@328;"
     "f32 expressions[2].blendTime@336;"
     "aid expressions[3].aid@344;"
     "f32 expressions[3].blendTime@352;"
     "aid expressions[4].aid@360;"
     "f32 expressions[4].blendTime@368;"
     "aid expressions[5].aid@376;"
     "f32 expressions[5].blendTime@384;"
     "aid expressions[6].aid@392;"
     "f32 expressions[6].blendTime@400;"
     "aid expressions[7].aid@408;"
     "f32 expressions[7].blendTime@416;"
     "aid expressions[8].aid@424;"
     "f32 expressions[8].blendTime@432;"
     "aid expressions[9].aid@440;"
     "f32 expressions[9].blendTime@448;"},
    {"backgroundParams_s", 8, 1,
     "aid clearDisablersAid@0;"},
    {"cursorParams_s", 1312, 4,
     "runtime[8] base.__objParameters.objParamsAid@0;"
     "size base.__objParameters.size@8;"
     "char[64] base.__objParameters.tag@10;"
     "char[64] base.__objParameters.classId@74;"
     "zero[2] base.__objParameters.unknown_8A@138;"
     "runtime[4] base.__objParameters.scene@140;"
     "i32 base.__objParameters.idParams.useParams@144;"
     "i32 base.__objParameters.idParams.createdLocally@148;"
     "u16 base.__objParameters.idParams.id.id@152;"
     "u8 base.__objParameters.idParams.id.key@154;"
     "zero[1] base.__objParameters.idParams.id.unknown_03@155;"
     "u8 base.__objParameters.idParams.id.save@156;"
     "zero[1] base.__objParameters.idParams.id.unknown_05@157;"
     "zero[2] base.__objParameters.idParams.unknown_0E@158;"
     "u32 base.__objParameters.netSyncParams.properties@160;"
     "u32 base.__objParameters.netSyncParams.dirtyFlags@164;"
     "u32 base.__objParameters.netSyncParams.doProperties@168;"
     "f32 base.__objParameters.netSyncParams.updateDelayTimerDefault@172;"
     "f32 base.__objParameters.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] base.__objParameters.unknown_B4@180;"
     "u32 base.netsync@184;"
     "u32 base.disablePause@188;"
     "u32 base.disableNoControllerTest@192;"
     "zero[4] base.unknown_C4@196;"
     "u32 base.disableScreenSaver@200;"
     "zero[4] base.unknown_CC@204;"
     "u32 controlsType@208;"
     "f32[20] stickCurves@212;"
     "hex[52] unknown_124@292;"
     "char[128] cameraAid@344;"
     "char[128] targetParams@472;"
     "char[128] markerParams@600;"
     "f32 suck@728;"
     "f32 snapAngle@732;"
     "f32 suckDistance@736;"
     "f32 speed@740;"
     "f32 boostScale@744;"
     "f32 turboRingScale@748;"
     "u32 defaultTool@752;"
     "u32 defaultToolSub@756;"
     "f32[10] toolCurve@760;"
     "f32 toolOpenTime@800;"
     "f32 offsetMin@804;"
     "f32 offsetHeight@808;"
     "f32 offsetDistance@812;"
     "hex[8] unknown_330@816;"
     "f32 repeatDelay@824;"
     "f32 tutorialSpeed@828;"
     "f32 tether@832;"
     "u32 couch@836;"
     "i8 user@840;"
     "zero[3] unknown_349@841;"
     "i32 userData@844;"
     "char[128] cookieCutter.shapeAid@848;"
     "char[128] cookieCutter.outlineAid@976;"
     "u32 cookieCutter.blendColour@1104;"
     "i32 cookieCutter.cellCount@1108;"
     "hex[24] cookieCutter.unknown_108@1112;"
     "f32 cookieCutter.flightReach@1136;"
     "f32 cookieCutter.flightClose@1140;"
     "f32[10] cookieCutter.risingKeys@1144;"
     "f32 cookieCutter.risingTime.least@1184;"
     "f32 cookieCutter.risingTime.offset@1188;"
     "f32 cookieCutter.risingTime.end@1192;"
     "f32[10] cookieCutter.flyingKeys@1196;"
     "f32 cookieCutter.flyingTime.least@1236;"
     "f32 cookieCutter.flyingTime.offset@1240;"
     "f32 cookieCutter.flyingTime.end@1244;"
     "f32[10] cookieCutter.landingKeys@1248;"
     "f32 cookieCutter.landingTime.least@1288;"
     "f32 cookieCutter.landingTime.offset@1292;"
     "f32 cookieCutter.landingTime.end@1296;"
     "u32 playerSlot@1300;"
     "u32 inGarden@1304;"
     "zero[4] unknown_51C@1308;"},
    {"entityAvatarPinataBagParams_s", 152, 4,
     "f32 displayHeight@0;"
     "f32 fertiliseRadius@4;"
     "f32 animSpeed@8;"
     "zero[4] unknown_274@12;"
     "aid fx@16;"
     "char[128] texture@24;"},
    {"entityAvatarPinataBifPlantParams_s", 128, 1,
     "char[128] unknown_268@0;"},
    {"entityAvatarPinataBifTreeParams_s", 128, 1,
     "char[128] name@0;"},
    {"entityAvatarPinataBudParams_s", 256, 1,
     "char[128] squashAsset@0;"
     "char[128] wobbleAsset@128;"},
    {"entityAvatarPinataCompetitorParams_s", 560, 8,
     "runtime[8] avatar.objParams.objParamsAid@0;"
     "size avatar.objParams.size@8;"
     "char[64] avatar.objParams.tag@10;"
     "char[64] avatar.objParams.classId@74;"
     "zero[2] avatar.objParams.unknown_8A@138;"
     "runtime[4] avatar.objParams.scene@140;"
     "i32 avatar.objParams.idParams.useParams@144;"
     "i32 avatar.objParams.idParams.createdLocally@148;"
     "u16 avatar.objParams.idParams.id.id@152;"
     "u8 avatar.objParams.idParams.id.key@154;"
     "zero[1] avatar.objParams.idParams.id.unknown_03@155;"
     "u8 avatar.objParams.idParams.id.save@156;"
     "zero[1] avatar.objParams.idParams.id.unknown_05@157;"
     "zero[2] avatar.objParams.idParams.unknown_0E@158;"
     "u32 avatar.objParams.netSyncParams.properties@160;"
     "u32 avatar.objParams.netSyncParams.dirtyFlags@164;"
     "u32 avatar.objParams.netSyncParams.doProperties@168;"
     "f32 avatar.objParams.netSyncParams.updateDelayTimerDefault@172;"
     "f32 avatar.objParams.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] avatar.objParams.unknown_B4@180;"
     "f32 avatar.position.x@184;"
     "f32 avatar.position.y@188;"
     "f32 avatar.position.z@192;"
     "f32 avatar.rotation.p@196;"
     "f32 avatar.rotation.y@200;"
     "f32 avatar.rotation.r@204;"
     "f32 avatar.scale@208;"
     "f32 avatar.modelScale@212;"
     "aid avatar.modelAid@216;"
     "aid avatar.skeletonAid@224;"
     "aid avatar.animAid@232;"
     "u8[8] avatar.animName@240;"
     "aid avatar.animTableAid@248;"
     "aid avatar.calloutAid@256;"
     "aid avatar.emitterAid@264;"
     "u16 avatar.emitterJoint@272;"
     "zero[6] avatar.unknown_112@274;"
     "u16 avatar.markerUniqueId@280;"
     "u16 avatar.markerChildId@282;"
     "i32 avatar.shadowType@284;"
     "zero[4] avatar.unknown_120@288;"
     "u32 avatar.netSyncType@292;"
     "aid avatar.expressions[0].aid@296;"
     "f32 avatar.expressions[0].blendTime@304;"
     "aid avatar.expressions[1].aid@312;"
     "f32 avatar.expressions[1].blendTime@320;"
     "aid avatar.expressions[2].aid@328;"
     "f32 avatar.expressions[2].blendTime@336;"
     "aid avatar.expressions[3].aid@344;"
     "f32 avatar.expressions[3].blendTime@352;"
     "aid avatar.expressions[4].aid@360;"
     "f32 avatar.expressions[4].blendTime@368;"
     "aid avatar.expressions[5].aid@376;"
     "f32 avatar.expressions[5].blendTime@384;"
     "aid avatar.expressions[6].aid@392;"
     "f32 avatar.expressions[6].blendTime@400;"
     "aid avatar.expressions[7].aid@408;"
     "f32 avatar.expressions[7].blendTime@416;"
     "aid avatar.expressions[8].aid@424;"
     "f32 avatar.expressions[8].blendTime@432;"
     "aid avatar.expressions[9].aid@440;"
     "f32 avatar.expressions[9].blendTime@448;"
     "i32 race.tag@456;"
     "u32 race.mode@460;"
     "zero[4] race.padIndex@464;"
     "runtime[4] race.tuning@468;"
     "runtime[4] race.race@472;"
     "u32 race.laneParamA@476;"
     "u32 race.laneParamB@480;"
     "u8 race.user@484;"
     "zero[3] race.unknown_1E5@485;"
     "u32 race.slot@488;"
     "u32 race.role@492;"
     "runtime[4] race.animSpeeds@496;"
     "zero[4] unknown_1F4@500;"
     "aid iconAid@504;"
     "aid[6] emitterAids@512;"},
    {"entityAvatarPinataEggParams_s", 8, 1,
     "zero[8] unknown_268@0;"},
    {"entityAvatarPinataFlowerHeadParams_s", 256, 1,
     "char[128] squashAsset@0;"
     "char[128] wobbleAsset@128;"},
    {"entityAvatarPinataFruitParams_s", 256, 1,
     "char[128] squashAsset@0;"
     "char[128] wobbleAsset@128;"},
    {"entityAvatarPinataHouseBlockParams_s", 128, 1,
     "char[128] fxExplodeAid@0;"},
    {"entityAvatarPinataMoneyParams_s", 24, 8,
     "f32 tuning.collectRate@0;"
     "f32 tuning.collectDistance@4;"
     "f32 tuning.pickUpDistance@8;"
     "f32 tuning.disappearHeight@12;"
     "aid flareTexture@16;"},
    {"entityAvatarPinataProduceParams_s", 256, 1,
     "char[128] squashAsset@0;"
     "char[128] wobbleAsset@128;"},
    {"entityAvatarPinataPropParams_s", 344, 4,
     "f32[42] vibration@0;"
     "f32 moveRise@168;"
     "f32[42] moveSpline@172;"
     "zero[4] unknown_3BC@340;"},
    {"entityAvatarPinataSeedParams_s", 256, 1,
     "char[128] squashAsset@0;"
     "char[128] wobbleAsset@128;"},
    {"entityAvatarPinataSlotMachineParams_s", 464, 1,
     "aid textureDefault@0;"
     "aid textureBack@8;"
     "aid textureFrame@16;"
     "hex[8] unknown_280@24;"
     "aid textureSlotA@32;"
     "aid textureSlotB@40;"
     "aid textureSlotC@48;"
     "aid[4] aids@56;"
     "aid[45] kindAids@88;"
     "aid[2] aidsB@448;"},
    {"entityAvatarPinataSweetParams_s", 152, 4,
     "f32 init.velocity.x@0;"
     "f32 init.velocity.y@4;"
     "f32 init.velocity.z@8;"
     "f32 init.spin.p@12;"
     "f32 init.spin.y@16;"
     "f32 init.spin.r@20;"
     "char[128] init.squashAid@24;"},
    {"entityAvatarPinataToyParams_s", 256, 1,
     "char[128] squashAsset@0;"
     "char[128] wobbleAsset@128;"},
    {"entityAvatarPinataVegetableParams_s", 256, 1,
     "char[128] squashAsset@0;"
     "char[128] wobbleAsset@128;"},
    {"entityAvatarPinataWateringCanParams_s", 128, 1,
     "char[128] darkenGroundTexture@0;"},
    {"entityAvatarTestMoveDataParams_s", 8, 1,
     "aid aid@0;"},
    {"entityBodyPinataParams_s", 1016, 4,
     "runtime[8] pinataBody.actorBody.params.objParamsAid@0;"
     "size pinataBody.actorBody.params.size@8;"
     "char[64] pinataBody.actorBody.params.tag@10;"
     "char[64] pinataBody.actorBody.params.classId@74;"
     "zero[2] pinataBody.actorBody.params.unknown_8A@138;"
     "runtime[4] pinataBody.actorBody.params.scene@140;"
     "i32 pinataBody.actorBody.params.idParams.useParams@144;"
     "i32 pinataBody.actorBody.params.idParams.createdLocally@148;"
     "u16 pinataBody.actorBody.params.idParams.id.id@152;"
     "u8 pinataBody.actorBody.params.idParams.id.key@154;"
     "zero[1] pinataBody.actorBody.params.idParams.id.unknown_03@155;"
     "u8 pinataBody.actorBody.params.idParams.id.save@156;"
     "zero[1] pinataBody.actorBody.params.idParams.id.unknown_05@157;"
     "zero[2] pinataBody.actorBody.params.idParams.unknown_0E@158;"
     "u32 pinataBody.actorBody.params.netSyncParams.properties@160;"
     "u32 pinataBody.actorBody.params.netSyncParams.dirtyFlags@164;"
     "u32 pinataBody.actorBody.params.netSyncParams.doProperties@168;"
     "f32 pinataBody.actorBody.params.netSyncParams.updateDelayTimerDefault@172;"
     "f32 pinataBody.actorBody.params.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] pinataBody.actorBody.params.unknown_B4@180;"
     "char[128] pinataBody.actorBody.stateTableAid@184;"
     "zero[128] pinataBody.actorBody.unknown_138@312;"
     "char[64] pinataBody.actorBody.stateName@440;"
     "f32 pinataBody.actorBody.sizeVariation@504;"
     "f32 pinataBody.actorBody.height@508;"
     "f32 pinataBody.actorBody.radius@512;"
     "f32 pinataBody.actorBody.width@516;"
     "zero[4] pinataBody.actorBody.unknown_208@520;"
     "u8 pinataBody.actorBody.deflectPriority@524;"
     "char[67] pinataBody.actorBody.surfaceTag@525;"
     "runtime[4] pinataBody.actorBody.actor@592;"
     "u32 pinataBody.actorBody.surfaceAffectedBy@596;"
     "u32 pinataBody.actorBody.boundingVolumeMask@600;"
     "u32 pinataBody.actorBody.waterTests@604;"
     "f32 pinataBody.actorBody.testDist@608;"
     "f32 pinataBody.actorBody.hitDist@612;"
     "aid pinataBody.actorBody.breathEmitterAid@616;"
     "f32 pinataBody.sphereRadius@624;"
     "f32 pinataBody.stepHeight@628;"
     "char[128] effectAid[0]@632;"
     "char[128] effectAid[1]@760;"
     "char[128] effectAid[2]@888;"},
    {"entityBodyPincamParams_s", 648, 4,
     "runtime[8] pinataBody.actorBody.params.objParamsAid@0;"
     "size pinataBody.actorBody.params.size@8;"
     "char[64] pinataBody.actorBody.params.tag@10;"
     "char[64] pinataBody.actorBody.params.classId@74;"
     "zero[2] pinataBody.actorBody.params.unknown_8A@138;"
     "runtime[4] pinataBody.actorBody.params.scene@140;"
     "i32 pinataBody.actorBody.params.idParams.useParams@144;"
     "i32 pinataBody.actorBody.params.idParams.createdLocally@148;"
     "u16 pinataBody.actorBody.params.idParams.id.id@152;"
     "u8 pinataBody.actorBody.params.idParams.id.key@154;"
     "zero[1] pinataBody.actorBody.params.idParams.id.unknown_03@155;"
     "u8 pinataBody.actorBody.params.idParams.id.save@156;"
     "zero[1] pinataBody.actorBody.params.idParams.id.unknown_05@157;"
     "zero[2] pinataBody.actorBody.params.idParams.unknown_0E@158;"
     "u32 pinataBody.actorBody.params.netSyncParams.properties@160;"
     "u32 pinataBody.actorBody.params.netSyncParams.dirtyFlags@164;"
     "u32 pinataBody.actorBody.params.netSyncParams.doProperties@168;"
     "f32 pinataBody.actorBody.params.netSyncParams.updateDelayTimerDefault@172;"
     "f32 pinataBody.actorBody.params.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] pinataBody.actorBody.params.unknown_B4@180;"
     "char[128] pinataBody.actorBody.stateTableAid@184;"
     "zero[128] pinataBody.actorBody.unknown_138@312;"
     "char[64] pinataBody.actorBody.stateName@440;"
     "f32 pinataBody.actorBody.sizeVariation@504;"
     "f32 pinataBody.actorBody.height@508;"
     "f32 pinataBody.actorBody.radius@512;"
     "f32 pinataBody.actorBody.width@516;"
     "zero[4] pinataBody.actorBody.unknown_208@520;"
     "u8 pinataBody.actorBody.deflectPriority@524;"
     "char[67] pinataBody.actorBody.surfaceTag@525;"
     "runtime[4] pinataBody.actorBody.actor@592;"
     "u32 pinataBody.actorBody.surfaceAffectedBy@596;"
     "u32 pinataBody.actorBody.boundingVolumeMask@600;"
     "u32 pinataBody.actorBody.waterTests@604;"
     "f32 pinataBody.actorBody.testDist@608;"
     "f32 pinataBody.actorBody.hitDist@612;"
     "aid pinataBody.actorBody.breathEmitterAid@616;"
     "f32 pinataBody.sphereRadius@624;"
     "f32 pinataBody.stepHeight@628;"
     "hex[16] unknown_278@632;"},
    {"entityMindPinataAnimalParams_s", 488, 4,
     "runtime[8] mind.params.objParamsAid@0;"
     "size mind.params.size@8;"
     "char[64] mind.params.tag@10;"
     "char[64] mind.params.classId@74;"
     "zero[2] mind.params.unknown_8A@138;"
     "runtime[4] mind.params.scene@140;"
     "i32 mind.params.idParams.useParams@144;"
     "i32 mind.params.idParams.createdLocally@148;"
     "u16 mind.params.idParams.id.id@152;"
     "u8 mind.params.idParams.id.key@154;"
     "zero[1] mind.params.idParams.id.unknown_03@155;"
     "u8 mind.params.idParams.id.save@156;"
     "zero[1] mind.params.idParams.id.unknown_05@157;"
     "zero[2] mind.params.idParams.unknown_0E@158;"
     "u32 mind.params.netSyncParams.properties@160;"
     "u32 mind.params.netSyncParams.dirtyFlags@164;"
     "u32 mind.params.netSyncParams.doProperties@168;"
     "f32 mind.params.netSyncParams.updateDelayTimerDefault@172;"
     "f32 mind.params.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] mind.params.unknown_B4@180;"
     "char[128] mind.scriptTableAid@184;"
     "f32 mind.reactionTimeMin@312;"
     "f32 mind.reactionTimeMax@316;"
     "hex[12] mind.unknown_140@320;"
     "runtime[4] mind.actor@332;"
     "f32 alertDistanceMin@336;"
     "f32 alertDistanceMax@340;"
     "char[128] sfxDatabaseAid@344;"
     "f32 aStarNodesPerCellSide@472;"
     "f32 propagationCutoffValue@476;"
     "f32 falloffFood@480;"
     "f32 falloffFriendFoe@484;"},
    {"entityMovePinataParams_s", 200, 4,
     "runtime[8] move.params.objParamsAid@0;"
     "size move.params.size@8;"
     "char[64] move.params.tag@10;"
     "char[64] move.params.classId@74;"
     "zero[2] move.params.unknown_8A@138;"
     "runtime[4] move.params.scene@140;"
     "i32 move.params.idParams.useParams@144;"
     "i32 move.params.idParams.createdLocally@148;"
     "u16 move.params.idParams.id.id@152;"
     "u8 move.params.idParams.id.key@154;"
     "zero[1] move.params.idParams.id.unknown_03@155;"
     "u8 move.params.idParams.id.save@156;"
     "zero[1] move.params.idParams.id.unknown_05@157;"
     "zero[2] move.params.idParams.unknown_0E@158;"
     "u32 move.params.netSyncParams.properties@160;"
     "u32 move.params.netSyncParams.dirtyFlags@164;"
     "u32 move.params.netSyncParams.doProperties@168;"
     "f32 move.params.netSyncParams.updateDelayTimerDefault@172;"
     "f32 move.params.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] move.params.unknown_B4@180;"
     "runtime[4] move.body@184;"
     "zero[4] move.unknown_BC@188;"
     "u32 enableGravity@192;"
     "zero[4] unknown_C4@196;"},
    {"entitySceneControlBootSecParams_s", 848, 4,
     "runtime[8] base.__objParameters.objParamsAid@0;"
     "size base.__objParameters.size@8;"
     "char[64] base.__objParameters.tag@10;"
     "char[64] base.__objParameters.classId@74;"
     "zero[2] base.__objParameters.unknown_8A@138;"
     "runtime[4] base.__objParameters.scene@140;"
     "i32 base.__objParameters.idParams.useParams@144;"
     "i32 base.__objParameters.idParams.createdLocally@148;"
     "u16 base.__objParameters.idParams.id.id@152;"
     "u8 base.__objParameters.idParams.id.key@154;"
     "zero[1] base.__objParameters.idParams.id.unknown_03@155;"
     "u8 base.__objParameters.idParams.id.save@156;"
     "zero[1] base.__objParameters.idParams.id.unknown_05@157;"
     "zero[2] base.__objParameters.idParams.unknown_0E@158;"
     "u32 base.__objParameters.netSyncParams.properties@160;"
     "u32 base.__objParameters.netSyncParams.dirtyFlags@164;"
     "u32 base.__objParameters.netSyncParams.doProperties@168;"
     "f32 base.__objParameters.netSyncParams.updateDelayTimerDefault@172;"
     "f32 base.__objParameters.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] base.__objParameters.unknown_B4@180;"
     "u32 base.netsync@184;"
     "u32 base.disablePause@188;"
     "u32 base.disableNoControllerTest@192;"
     "zero[4] base.unknown_C4@196;"
     "u32 base.disableScreenSaver@200;"
     "zero[4] base.unknown_CC@204;"
     "char[128] bootToScene[0]@208;"
     "char[128] bootToScene[1]@336;"
     "char[128] bootToScene[2]@464;"
     "char[128] bootToScene[3]@592;"
     "char[128] logoTexture@720;"},
    {"entitySceneControlPinataAchievementsParams_s", 856, 4,
     "runtime[8] base.__objParameters.objParamsAid@0;"
     "size base.__objParameters.size@8;"
     "char[64] base.__objParameters.tag@10;"
     "char[64] base.__objParameters.classId@74;"
     "zero[2] base.__objParameters.unknown_8A@138;"
     "runtime[4] base.__objParameters.scene@140;"
     "i32 base.__objParameters.idParams.useParams@144;"
     "i32 base.__objParameters.idParams.createdLocally@148;"
     "u16 base.__objParameters.idParams.id.id@152;"
     "u8 base.__objParameters.idParams.id.key@154;"
     "zero[1] base.__objParameters.idParams.id.unknown_03@155;"
     "u8 base.__objParameters.idParams.id.save@156;"
     "zero[1] base.__objParameters.idParams.id.unknown_05@157;"
     "zero[2] base.__objParameters.idParams.unknown_0E@158;"
     "u32 base.__objParameters.netSyncParams.properties@160;"
     "u32 base.__objParameters.netSyncParams.dirtyFlags@164;"
     "u32 base.__objParameters.netSyncParams.doProperties@168;"
     "f32 base.__objParameters.netSyncParams.updateDelayTimerDefault@172;"
     "f32 base.__objParameters.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] base.__objParameters.unknown_B4@180;"
     "u32 base.netsync@184;"
     "u32 base.disablePause@188;"
     "u32 base.disableNoControllerTest@192;"
     "zero[4] base.unknown_C4@196;"
     "u32 base.disableScreenSaver@200;"
     "zero[4] base.unknown_CC@204;"
     "char[128] textureList[0]@208;"
     "char[128] textureList[1]@336;"
     "char[128] textureList[2]@464;"
     "char[128] textureList[3]@592;"
     "u32 achievementsCount@720;"
     "char[128] achievementsTable@724;"
     "zero[4] unknown_354@852;"},
    {"entitySceneControlPinataAmbientTuneParams_s", 2384, 4,
     "runtime[8] base.__objParameters.objParamsAid@0;"
     "size base.__objParameters.size@8;"
     "char[64] base.__objParameters.tag@10;"
     "char[64] base.__objParameters.classId@74;"
     "zero[2] base.__objParameters.unknown_8A@138;"
     "runtime[4] base.__objParameters.scene@140;"
     "i32 base.__objParameters.idParams.useParams@144;"
     "i32 base.__objParameters.idParams.createdLocally@148;"
     "u16 base.__objParameters.idParams.id.id@152;"
     "u8 base.__objParameters.idParams.id.key@154;"
     "zero[1] base.__objParameters.idParams.id.unknown_03@155;"
     "u8 base.__objParameters.idParams.id.save@156;"
     "zero[1] base.__objParameters.idParams.id.unknown_05@157;"
     "zero[2] base.__objParameters.idParams.unknown_0E@158;"
     "u32 base.__objParameters.netSyncParams.properties@160;"
     "u32 base.__objParameters.netSyncParams.dirtyFlags@164;"
     "u32 base.__objParameters.netSyncParams.doProperties@168;"
     "f32 base.__objParameters.netSyncParams.updateDelayTimerDefault@172;"
     "f32 base.__objParameters.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] base.__objParameters.unknown_B4@180;"
     "u32 base.netsync@184;"
     "u32 base.disablePause@188;"
     "u32 base.disableNoControllerTest@192;"
     "zero[4] base.unknown_C4@196;"
     "u32 base.disableScreenSaver@200;"
     "zero[4] base.unknown_CC@204;"
     "char[128] mainGarden.dayTunes@208;"
     "char[128] mainGarden.nightTunes@336;"
     "char[128] mainGarden.dayAmbience@464;"
     "char[128] mainGarden.nightAmbience@592;"
     "char[128] subGardens[0].dayTunes@720;"
     "char[128] subGardens[0].nightTunes@848;"
     "char[128] subGardens[0].dayAmbience@976;"
     "char[128] subGardens[0].nightAmbience@1104;"
     "char[128] subGardens[1].dayTunes@1232;"
     "char[128] subGardens[1].nightTunes@1360;"
     "char[128] subGardens[1].dayAmbience@1488;"
     "char[128] subGardens[1].nightAmbience@1616;"
     "char[128] creditsDayTunes@1744;"
     "char[128] creditsNightTunes@1872;"
     "f32 mainTuneVolume@2000;"
     "f32 flirtTuneVolume@2004;"
     "f32 fightTuneVolume@2008;"
     "f32 ambientVolume@2012;"
     "f32 dawnStart@2016;"
     "f32 dawnEnd@2020;"
     "f32 duskStart@2024;"
     "f32 duskEnd@2028;"
     "f32 fadeOutLength@2032;"
     "f32 minDelay@2036;"
     "f32 maxDelay@2040;"
     "f32 requiredTimeRemainingTune@2044;"
     "f32 requiredTimeRemainingAmbient@2048;"
     "char[128] fightTunes@2052;"
     "u32 fightMuteAmbient@2180;"
     "f32[4] fightFades@2184;"
     "char[128] flirtTunes@2200;"
     "u32 flirtMuteAmbient@2328;"
     "f32[4] flirtFades@2332;"
     "u32 modeCues[0].cue@2348;"
     "f32 modeCues[0].volume@2352;"
     "u32 modeCues[1].cue@2356;"
     "f32 modeCues[1].volume@2360;"
     "u32 modeCues[2].cue@2364;"
     "f32 modeCues[2].volume@2368;"
     "u32 modeCues[3].cue@2372;"
     "f32 modeCues[3].volume@2376;"
     "zero[4] unknown_94C@2380;"},
    {"entitySceneControlPinataAttackParams_s", 352, 4,
     "runtime[8] base.__objParameters.objParamsAid@0;"
     "size base.__objParameters.size@8;"
     "char[64] base.__objParameters.tag@10;"
     "char[64] base.__objParameters.classId@74;"
     "zero[2] base.__objParameters.unknown_8A@138;"
     "runtime[4] base.__objParameters.scene@140;"
     "i32 base.__objParameters.idParams.useParams@144;"
     "i32 base.__objParameters.idParams.createdLocally@148;"
     "u16 base.__objParameters.idParams.id.id@152;"
     "u8 base.__objParameters.idParams.id.key@154;"
     "zero[1] base.__objParameters.idParams.id.unknown_03@155;"
     "u8 base.__objParameters.idParams.id.save@156;"
     "zero[1] base.__objParameters.idParams.id.unknown_05@157;"
     "zero[2] base.__objParameters.idParams.unknown_0E@158;"
     "u32 base.__objParameters.netSyncParams.properties@160;"
     "u32 base.__objParameters.netSyncParams.dirtyFlags@164;"
     "u32 base.__objParameters.netSyncParams.doProperties@168;"
     "f32 base.__objParameters.netSyncParams.updateDelayTimerDefault@172;"
     "f32 base.__objParameters.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] base.__objParameters.unknown_B4@180;"
     "u32 base.netsync@184;"
     "u32 base.disablePause@188;"
     "u32 base.disableNoControllerTest@192;"
     "zero[4] base.unknown_C4@196;"
     "u32 base.disableScreenSaver@200;"
     "zero[4] base.unknown_CC@204;"
     "runtime[4] attacker@208;"
     "runtime[4] victim@212;"
     "char[128] name@216;"
     "u32 scripted@344;"
     "u32 nextStrategy@348;"},
    {"entitySceneControlPinataBuilderParams_s", 984, 4,
     "runtime[8] base.__objParameters.objParamsAid@0;"
     "size base.__objParameters.size@8;"
     "char[64] base.__objParameters.tag@10;"
     "char[64] base.__objParameters.classId@74;"
     "zero[2] base.__objParameters.unknown_8A@138;"
     "runtime[4] base.__objParameters.scene@140;"
     "i32 base.__objParameters.idParams.useParams@144;"
     "i32 base.__objParameters.idParams.createdLocally@148;"
     "u16 base.__objParameters.idParams.id.id@152;"
     "u8 base.__objParameters.idParams.id.key@154;"
     "zero[1] base.__objParameters.idParams.id.unknown_03@155;"
     "u8 base.__objParameters.idParams.id.save@156;"
     "zero[1] base.__objParameters.idParams.id.unknown_05@157;"
     "zero[2] base.__objParameters.idParams.unknown_0E@158;"
     "u32 base.__objParameters.netSyncParams.properties@160;"
     "u32 base.__objParameters.netSyncParams.dirtyFlags@164;"
     "u32 base.__objParameters.netSyncParams.doProperties@168;"
     "f32 base.__objParameters.netSyncParams.updateDelayTimerDefault@172;"
     "f32 base.__objParameters.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] base.__objParameters.unknown_B4@180;"
     "u32 base.netsync@184;"
     "u32 base.disablePause@188;"
     "u32 base.disableNoControllerTest@192;"
     "zero[4] base.unknown_C4@196;"
     "u32 base.disableScreenSaver@200;"
     "zero[4] base.unknown_CC@204;"
     "f32 fortyWinksMinutes@208;"
     "f32 smashHBMinutes@212;"
     "char[128] hitPhrases[0].text@216;"
     "char[128] hitPhrases[1].text@344;"
     "char[128] hitPhrases[2].text@472;"
     "char[128] waterPhrases[0].text@600;"
     "char[128] waterPhrases[1].text@728;"
     "char[128] waterPhrases[2].text@856;"},
    {"entitySceneControlPinataChallengesParams_s", 336, 4,
     "runtime[8] base.__objParameters.objParamsAid@0;"
     "size base.__objParameters.size@8;"
     "char[64] base.__objParameters.tag@10;"
     "char[64] base.__objParameters.classId@74;"
     "zero[2] base.__objParameters.unknown_8A@138;"
     "runtime[4] base.__objParameters.scene@140;"
     "i32 base.__objParameters.idParams.useParams@144;"
     "i32 base.__objParameters.idParams.createdLocally@148;"
     "u16 base.__objParameters.idParams.id.id@152;"
     "u8 base.__objParameters.idParams.id.key@154;"
     "zero[1] base.__objParameters.idParams.id.unknown_03@155;"
     "u8 base.__objParameters.idParams.id.save@156;"
     "zero[1] base.__objParameters.idParams.id.unknown_05@157;"
     "zero[2] base.__objParameters.idParams.unknown_0E@158;"
     "u32 base.__objParameters.netSyncParams.properties@160;"
     "u32 base.__objParameters.netSyncParams.dirtyFlags@164;"
     "u32 base.__objParameters.netSyncParams.doProperties@168;"
     "f32 base.__objParameters.netSyncParams.updateDelayTimerDefault@172;"
     "f32 base.__objParameters.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] base.__objParameters.unknown_B4@180;"
     "u32 base.netsync@184;"
     "u32 base.disablePause@188;"
     "u32 base.disableNoControllerTest@192;"
     "zero[4] base.unknown_C4@196;"
     "u32 base.disableScreenSaver@200;"
     "zero[4] base.unknown_CC@204;"
     "char[128] settingsAid@208;"},
    {"entitySceneControlPinataCompetitionLobby2Params_s", 216, 4,
     "runtime[8] base.__objParameters.objParamsAid@0;"
     "size base.__objParameters.size@8;"
     "char[64] base.__objParameters.tag@10;"
     "char[64] base.__objParameters.classId@74;"
     "zero[2] base.__objParameters.unknown_8A@138;"
     "runtime[4] base.__objParameters.scene@140;"
     "i32 base.__objParameters.idParams.useParams@144;"
     "i32 base.__objParameters.idParams.createdLocally@148;"
     "u16 base.__objParameters.idParams.id.id@152;"
     "u8 base.__objParameters.idParams.id.key@154;"
     "zero[1] base.__objParameters.idParams.id.unknown_03@155;"
     "u8 base.__objParameters.idParams.id.save@156;"
     "zero[1] base.__objParameters.idParams.id.unknown_05@157;"
     "zero[2] base.__objParameters.idParams.unknown_0E@158;"
     "u32 base.__objParameters.netSyncParams.properties@160;"
     "u32 base.__objParameters.netSyncParams.dirtyFlags@164;"
     "u32 base.__objParameters.netSyncParams.doProperties@168;"
     "f32 base.__objParameters.netSyncParams.updateDelayTimerDefault@172;"
     "f32 base.__objParameters.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] base.__objParameters.unknown_B4@180;"
     "u32 base.netsync@184;"
     "u32 base.disablePause@188;"
     "u32 base.disableNoControllerTest@192;"
     "zero[4] base.unknown_C4@196;"
     "u32 base.disableScreenSaver@200;"
     "zero[4] base.unknown_CC@204;"
     "u32 tune@208;"
     "zero[4] unknown_D4@212;"},
    {"entitySceneControlPinataCompetitionManagerParams_s", 360, 4,
     "runtime[8] base.__objParameters.objParamsAid@0;"
     "size base.__objParameters.size@8;"
     "char[64] base.__objParameters.tag@10;"
     "char[64] base.__objParameters.classId@74;"
     "zero[2] base.__objParameters.unknown_8A@138;"
     "runtime[4] base.__objParameters.scene@140;"
     "i32 base.__objParameters.idParams.useParams@144;"
     "i32 base.__objParameters.idParams.createdLocally@148;"
     "u16 base.__objParameters.idParams.id.id@152;"
     "u8 base.__objParameters.idParams.id.key@154;"
     "zero[1] base.__objParameters.idParams.id.unknown_03@155;"
     "u8 base.__objParameters.idParams.id.save@156;"
     "zero[1] base.__objParameters.idParams.id.unknown_05@157;"
     "zero[2] base.__objParameters.idParams.unknown_0E@158;"
     "u32 base.__objParameters.netSyncParams.properties@160;"
     "u32 base.__objParameters.netSyncParams.dirtyFlags@164;"
     "u32 base.__objParameters.netSyncParams.doProperties@168;"
     "f32 base.__objParameters.netSyncParams.updateDelayTimerDefault@172;"
     "f32 base.__objParameters.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] base.__objParameters.unknown_B4@180;"
     "u32 base.netsync@184;"
     "u32 base.disablePause@188;"
     "u32 base.disableNoControllerTest@192;"
     "hex[4] base.unknown_C4@196;"
     "u32 base.disableScreenSaver@200;"
     "zero[4] base.unknown_CC@204;"
     "char[128] controllerTag@208;"
     "u32 hosting@336;"
     "u32 joining@340;"
     "u32 invited@344;"
     "runtime[4] owner@348;"
     "u32 user@352;"
     "u32 parentScene@356;"},
    {"entitySceneControlPinataCompetitionRace2Params_s", 1480, 4,
     "runtime[8] base.__objParameters.objParamsAid@0;"
     "size base.__objParameters.size@8;"
     "char[64] base.__objParameters.tag@10;"
     "char[64] base.__objParameters.classId@74;"
     "zero[2] base.__objParameters.unknown_8A@138;"
     "runtime[4] base.__objParameters.scene@140;"
     "i32 base.__objParameters.idParams.useParams@144;"
     "i32 base.__objParameters.idParams.createdLocally@148;"
     "u16 base.__objParameters.idParams.id.id@152;"
     "u8 base.__objParameters.idParams.id.key@154;"
     "zero[1] base.__objParameters.idParams.id.unknown_03@155;"
     "u8 base.__objParameters.idParams.id.save@156;"
     "zero[1] base.__objParameters.idParams.id.unknown_05@157;"
     "zero[2] base.__objParameters.idParams.unknown_0E@158;"
     "u32 base.__objParameters.netSyncParams.properties@160;"
     "u32 base.__objParameters.netSyncParams.dirtyFlags@164;"
     "u32 base.__objParameters.netSyncParams.doProperties@168;"
     "f32 base.__objParameters.netSyncParams.updateDelayTimerDefault@172;"
     "f32 base.__objParameters.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] base.__objParameters.unknown_B4@180;"
     "u32 base.netsync@184;"
     "u32 base.disablePause@188;"
     "u32 base.disableNoControllerTest@192;"
     "zero[4] base.unknown_C4@196;"
     "u32 base.disableScreenSaver@200;"
     "zero[4] base.unknown_CC@204;"
     "aid[13] assetAids@208;"
     "f32 tuning.cameraAcrossMin@312;"
     "f32 tuning.cameraAcrossMax@316;"
     "f32 tuning.cameraPos.x@320;"
     "f32 tuning.cameraPos.y@324;"
     "f32 tuning.cameraPos.z@328;"
     "f32 tuning.cameraRot.p@332;"
     "f32 tuning.cameraRot.y@336;"
     "f32 tuning.cameraRot.r@340;"
     "f32 tuning.itemRows[0].lapFraction@344;"
     "hex[8] tuning.itemRows[0].unknown_04@348;"
     "f32 tuning.itemRows[1].lapFraction@356;"
     "hex[8] tuning.itemRows[1].unknown_04@360;"
     "f32 tuning.itemRows[2].lapFraction@368;"
     "zero[8] tuning.itemRows[2].unknown_04@372;"
     "f32 tuning.itemRows[3].lapFraction@380;"
     "zero[8] tuning.itemRows[3].unknown_04@384;"
     "f32 tuning.itemScale@392;"
     "hex[4] tuning.unknown_054@396;"
     "u32 tuning.cellsPerLap@400;"
     "u32 tuning.rows@404;"
     "u32 tuning.leadWindow@408;"
     "i32 tuning.wraps@412;"
     "f32 tuning.lightInterval@416;"
     "hex[4] tuning.unknown_06C@420;"
     "aid tuning.racerModelAid@424;"
     "f32[2] tuning.groundUv@432;"
     "f32[4] tuning.groundColour@440;"
     "f32 tuning.groundCell@456;"
     "f32 tuning.groundParam@460;"
     "f32[3] tuning.groundScale@464;"
     "f32 tuning.baseSpeed@476;"
     "f32 tuning.stepScale@480;"
     "i32 tuning.cellsAhead@484;"
     "f32[10] tuning.driveCurve@488;"
     "f32 tuning.runUp@528;"
     "f32[10] tuning.speedCurve@532;"
     "f32 tuning.topSpeed@572;"
     "f32[10] tuning.coastCurve@576;"
     "f32 tuning.coastScale@616;"
     "f32 tuning.boost@620;"
     "f32 tuning.coastRise@624;"
     "f32 tuning.coastFall@628;"
     "f32[10] tuning.fly.keys@632;"
     "f32 tuning.fly.scale@672;"
     "f32 tuning.fly.time@676;"
     "f32[10] tuning.swim.keys@680;"
     "f32 tuning.swim.scale@720;"
     "f32 tuning.swim.time@724;"
     "f32[10] tuning.walk.keys@728;"
     "f32 tuning.walk.scale@768;"
     "f32 tuning.walk.time@772;"
     "f32[10] tuning.knockSpeedCurve@776;"
     "f32 tuning.knockTime@816;"
     "f32 tuning.knockBounceStart@820;"
     "f32 tuning.knockBounceEnd@824;"
     "f32 tuning.knockBounceHeight@828;"
     "f32[10] tuning.laneSlowCurve@832;"
     "f32 tuning.laneSlowScale@872;"
     "f32[10] tuning.laneCurve@876;"
     "f32 tuning.laneTime@916;"
     "f32[10] tuning.hopLaneCurve@920;"
     "f32[10] tuning.hopCurve@960;"
     "f32 tuning.hopScale@1000;"
     "f32 tuning.hopRise@1004;"
     "f32 tuning.hopFall@1008;"
     "f32[10] tuning.slipCurve@1012;"
     "f32 tuning.slipScale@1052;"
     "f32 tuning.slipChargeRise@1056;"
     "f32 tuning.slipChargeFall@1060;"
     "f32 tuning.slipRange@1064;"
     "f32 tuning.closeRange@1068;"
     "f32 tuning.slipDelay@1072;"
     "f32 tuning.slipCooldown@1076;"
     "u32 tuning.coastAlways@1080;"
     "f32[10] tuning.windUpCurve@1084;"
     "f32 tuning.windUpTime@1124;"
     "f32[10] tuning.shoveCurve@1128;"
     "f32 tuning.shoveTime@1168;"
     "f32[10] tuning.recoverCurve@1172;"
     "f32 tuning.recoverTime@1212;"
     "f32[10] tuning.missCurve@1216;"
     "f32 tuning.missTime@1256;"
     "f32 tuning.shoveSlowScale@1260;"
     "u32 tuning.pointsPerCluster@1264;"
     "u32 tuning.clusterPasses@1268;"
     "f32 tuning.clusterBias@1272;"
     "i32 tuning.skillEasy.rankSlots@1276;"
     "i32 tuning.skillEasy.slotWeight@1280;"
     "i32 tuning.skillEasy.laneDistance@1284;"
     "f32 tuning.skillEasy.drift@1288;"
     "f32 tuning.skillEasy.behind@1292;"
     "f32 tuning.skillEasy.clear@1296;"
     "f32 tuning.skillEasy.ahead@1300;"
     "f32 tuning.skillEasy.hazard@1304;"
     "i32 tuning.skillHard.rankSlots@1308;"
     "i32 tuning.skillHard.slotWeight@1312;"
     "i32 tuning.skillHard.laneDistance@1316;"
     "f32 tuning.skillHard.drift@1320;"
     "f32 tuning.skillHard.behind@1324;"
     "f32 tuning.skillHard.clear@1328;"
     "f32 tuning.skillHard.ahead@1332;"
     "f32 tuning.skillHard.hazard@1336;"
     "f32 tuning.keepChoiceTime@1340;"
     "f32 tuning.keepChoiceScore@1344;"
     "f32 tuning.laneEasy.slipstream@1348;"
     "f32 tuning.laneEasy.slipstreamKeep@1352;"
     "i32 tuning.laneEasy.rivalReach@1356;"
     "f32 tuning.laneEasy.overtake@1360;"
     "i32 tuning.laneEasy.itemReach@1364;"
     "f32 tuning.laneEasy.item@1368;"
     "f32 tuning.laneEasy.shoveAvoid@1372;"
     "f32 tuning.laneEasy.shove@1376;"
     "f32 tuning.laneHard.slipstream@1380;"
     "f32 tuning.laneHard.slipstreamKeep@1384;"
     "i32 tuning.laneHard.rivalReach@1388;"
     "f32 tuning.laneHard.overtake@1392;"
     "i32 tuning.laneHard.itemReach@1396;"
     "f32 tuning.laneHard.item@1400;"
     "f32 tuning.laneHard.shoveAvoid@1404;"
     "f32 tuning.laneHard.shove@1408;"
     "zero[4] tuning.unknown_44C@1412;"
     "aid racerParamsAid@1416;"
     "aid trackAid@1424;"
     "aid cutsceneAid@1432;"
     "u32[6] tunes@1440;"
     "u32 lapSoundToken@1464;"
     "u32 startSoundToken@1468;"
     "f32 audioDistanceScale@1472;"
     "zero[4] unknown_5C4@1476;"},
    {"entitySceneControlPinataCompetitionShowParams_s", 960, 4,
     "runtime[8] base.__objParameters.objParamsAid@0;"
     "size base.__objParameters.size@8;"
     "char[64] base.__objParameters.tag@10;"
     "char[64] base.__objParameters.classId@74;"
     "zero[2] base.__objParameters.unknown_8A@138;"
     "runtime[4] base.__objParameters.scene@140;"
     "i32 base.__objParameters.idParams.useParams@144;"
     "i32 base.__objParameters.idParams.createdLocally@148;"
     "u16 base.__objParameters.idParams.id.id@152;"
     "u8 base.__objParameters.idParams.id.key@154;"
     "zero[1] base.__objParameters.idParams.id.unknown_03@155;"
     "u8 base.__objParameters.idParams.id.save@156;"
     "zero[1] base.__objParameters.idParams.id.unknown_05@157;"
     "zero[2] base.__objParameters.idParams.unknown_0E@158;"
     "u32 base.__objParameters.netSyncParams.properties@160;"
     "u32 base.__objParameters.netSyncParams.dirtyFlags@164;"
     "u32 base.__objParameters.netSyncParams.doProperties@168;"
     "f32 base.__objParameters.netSyncParams.updateDelayTimerDefault@172;"
     "f32 base.__objParameters.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] base.__objParameters.unknown_B4@180;"
     "u32 base.netsync@184;"
     "u32 base.disablePause@188;"
     "u32 base.disableNoControllerTest@192;"
     "hex[4] base.unknown_C4@196;"
     "u32 base.disableScreenSaver@200;"
     "zero[4] base.unknown_CC@204;"
     "zero[8] unknown_D0@208;"
     "i32 singlePlayer@216;"
     "zero[4] unknown_DC@220;"
     "aid competitorParamsAid@224;"
     "f32[5] modeTimes@232;"
     "hex[4] unknown_FC@252;"
     "char[128] cutscenes.opening@256;"
     "char[128] cutscenes.stage3@384;"
     "char[128] cutscenes.stage2@512;"
     "char[128] cutscenes.winner@640;"
     "char[128] cutscenes.finale@768;"
     "u32 showTune@896;"
     "u32 finaleTune@900;"
     "u32[9] soundTokens@904;"
     "u32 buzzToken@940;"
     "u32 stingToken@944;"
     "u32 commentToken@948;"
     "f32 audioDistanceScale@952;"
     "zero[4] unknown_3BC@956;"},
    {"entitySceneControlPinataCreditsParams_s", 640, 4,
     "runtime[8] base.__objParameters.objParamsAid@0;"
     "size base.__objParameters.size@8;"
     "char[64] base.__objParameters.tag@10;"
     "char[64] base.__objParameters.classId@74;"
     "zero[2] base.__objParameters.unknown_8A@138;"
     "runtime[4] base.__objParameters.scene@140;"
     "i32 base.__objParameters.idParams.useParams@144;"
     "i32 base.__objParameters.idParams.createdLocally@148;"
     "u16 base.__objParameters.idParams.id.id@152;"
     "u8 base.__objParameters.idParams.id.key@154;"
     "zero[1] base.__objParameters.idParams.id.unknown_03@155;"
     "u8 base.__objParameters.idParams.id.save@156;"
     "zero[1] base.__objParameters.idParams.id.unknown_05@157;"
     "zero[2] base.__objParameters.idParams.unknown_0E@158;"
     "u32 base.__objParameters.netSyncParams.properties@160;"
     "u32 base.__objParameters.netSyncParams.dirtyFlags@164;"
     "u32 base.__objParameters.netSyncParams.doProperties@168;"
     "f32 base.__objParameters.netSyncParams.updateDelayTimerDefault@172;"
     "f32 base.__objParameters.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] base.__objParameters.unknown_B4@180;"
     "u32 base.netsync@184;"
     "u32 base.disablePause@188;"
     "u32 base.disableNoControllerTest@192;"
     "zero[4] base.unknown_C4@196;"
     "u32 base.disableScreenSaver@200;"
     "zero[4] base.unknown_CC@204;"
     "aid animalRecordsAid@208;"
     "aid cardAid@216;"
     "hex[8] unknown_E0@224;"
     "aid musicCueListAid@232;"
     "aid fxAid@240;"
     "f32 musicLevel@248;"
     "i32 cameraPointId@252;"
     "hex[4] unknown_100@256;"
     "i32 animalsPerRound@260;"
     "f32 pauseMin@264;"
     "f32 pauseMax@268;"
     "f32 waitMin@272;"
     "f32 waitMax@276;"
     "f32 explodeSize@280;"
     "f32 cardTime@284;"
     "i32 pestLines[0].tag@288;"
     "u32 pestLines[0].line@292;"
     "i32 pestLines[1].tag@296;"
     "u32 pestLines[1].line@300;"
     "i32 pestLines[2].tag@304;"
     "u32 pestLines[2].line@308;"
     "i32 pestLines[3].tag@312;"
     "u32 pestLines[3].line@316;"
     "i32 pestLines[4].tag@320;"
     "u32 pestLines[4].line@324;"
     "i32 pestLines[5].tag@328;"
     "u32 pestLines[5].line@332;"
     "i32 pestLines[6].tag@336;"
     "u32 pestLines[6].line@340;"
     "i32 pestLines[7].tag@344;"
     "u32 pestLines[7].line@348;"
     "i32 pestLines[8].tag@352;"
     "u32 pestLines[8].line@356;"
     "i32 pestLines[9].tag@360;"
     "u32 pestLines[9].line@364;"
     "char[128] pestText@368;"
     "char[128] lastText@496;"
     "aid tagGroupAid@624;"
     "f32 chooseRadius@632;"
     "f32 fleeDistance@636;"},
    {"entitySceneControlPinataCursorControlParams_s", 336, 4,
     "runtime[8] base.__objParameters.objParamsAid@0;"
     "size base.__objParameters.size@8;"
     "char[64] base.__objParameters.tag@10;"
     "char[64] base.__objParameters.classId@74;"
     "zero[2] base.__objParameters.unknown_8A@138;"
     "runtime[4] base.__objParameters.scene@140;"
     "i32 base.__objParameters.idParams.useParams@144;"
     "i32 base.__objParameters.idParams.createdLocally@148;"
     "u16 base.__objParameters.idParams.id.id@152;"
     "u8 base.__objParameters.idParams.id.key@154;"
     "zero[1] base.__objParameters.idParams.id.unknown_03@155;"
     "u8 base.__objParameters.idParams.id.save@156;"
     "zero[1] base.__objParameters.idParams.id.unknown_05@157;"
     "zero[2] base.__objParameters.idParams.unknown_0E@158;"
     "u32 base.__objParameters.netSyncParams.properties@160;"
     "u32 base.__objParameters.netSyncParams.dirtyFlags@164;"
     "u32 base.__objParameters.netSyncParams.doProperties@168;"
     "f32 base.__objParameters.netSyncParams.updateDelayTimerDefault@172;"
     "f32 base.__objParameters.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] base.__objParameters.unknown_B4@180;"
     "u32 base.netsync@184;"
     "u32 base.disablePause@188;"
     "u32 base.disableNoControllerTest@192;"
     "zero[4] base.unknown_C4@196;"
     "u32 base.disableScreenSaver@200;"
     "zero[4] base.unknown_CC@204;"
     "char[128] cursorTag@208;"},
    {"entitySceneControlPinataDastardosParams_s", 416, 4,
     "runtime[8] base.__objParameters.objParamsAid@0;"
     "size base.__objParameters.size@8;"
     "char[64] base.__objParameters.tag@10;"
     "char[64] base.__objParameters.classId@74;"
     "zero[2] base.__objParameters.unknown_8A@138;"
     "runtime[4] base.__objParameters.scene@140;"
     "i32 base.__objParameters.idParams.useParams@144;"
     "i32 base.__objParameters.idParams.createdLocally@148;"
     "u16 base.__objParameters.idParams.id.id@152;"
     "u8 base.__objParameters.idParams.id.key@154;"
     "zero[1] base.__objParameters.idParams.id.unknown_03@155;"
     "u8 base.__objParameters.idParams.id.save@156;"
     "zero[1] base.__objParameters.idParams.id.unknown_05@157;"
     "zero[2] base.__objParameters.idParams.unknown_0E@158;"
     "u32 base.__objParameters.netSyncParams.properties@160;"
     "u32 base.__objParameters.netSyncParams.dirtyFlags@164;"
     "u32 base.__objParameters.netSyncParams.doProperties@168;"
     "f32 base.__objParameters.netSyncParams.updateDelayTimerDefault@172;"
     "f32 base.__objParameters.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] base.__objParameters.unknown_B4@180;"
     "u32 base.netsync@184;"
     "u32 base.disablePause@188;"
     "u32 base.disableNoControllerTest@192;"
     "zero[4] base.unknown_C4@196;"
     "u32 base.disableScreenSaver@200;"
     "zero[4] base.unknown_CC@204;"
     "f32 timing.enterGardenTime@208;"
     "f32 timing.leaveGardenTime@212;"
     "f32 timing.enterGardenRandomFactor@216;"
     "f32 timing.leaveGardenRandomFactor@220;"
     "f32 timeDelayBeforeCollectingSickPinata@224;"
     "f32 timeDelayBeforeCollectingPoisonedPinata@228;"
     "i32 maxLengthOfPathSegment@232;"
     "f32 stickHittingRange@236;"
     "f32 ruffianProximityRadius@240;"
     "f32 pestProximityRadius@244;"
     "f32 timeTilNextReward@248;"
     "f32 actorMoveAwayRadius@252;"
     "f32 doctorTriggerDistance@256;"
     "f32 seedosLeaveHouseTimeRemaining@260;"
     "i32 aStarSearchDepth@264;"
     "f32 lifespanOfHitOrWaterInterupt@268;"
     "f32 sweetAcceleration@272;"
     "f32 delayBeforeCollectingSweets@276;"
     "f32 ruffianTalkTime@280;"
     "char[128] collectSweetEmitterAid@284;"
     "zero[4] unknown_19C@412;"},
    {"entitySceneControlPinataDedosParams_s", 976, 4,
     "runtime[8] base.__objParameters.objParamsAid@0;"
     "size base.__objParameters.size@8;"
     "char[64] base.__objParameters.tag@10;"
     "char[64] base.__objParameters.classId@74;"
     "zero[2] base.__objParameters.unknown_8A@138;"
     "runtime[4] base.__objParameters.scene@140;"
     "i32 base.__objParameters.idParams.useParams@144;"
     "i32 base.__objParameters.idParams.createdLocally@148;"
     "u16 base.__objParameters.idParams.id.id@152;"
     "u8 base.__objParameters.idParams.id.key@154;"
     "zero[1] base.__objParameters.idParams.id.unknown_03@155;"
     "u8 base.__objParameters.idParams.id.save@156;"
     "zero[1] base.__objParameters.idParams.id.unknown_05@157;"
     "zero[2] base.__objParameters.idParams.unknown_0E@158;"
     "u32 base.__objParameters.netSyncParams.properties@160;"
     "u32 base.__objParameters.netSyncParams.dirtyFlags@164;"
     "u32 base.__objParameters.netSyncParams.doProperties@168;"
     "f32 base.__objParameters.netSyncParams.updateDelayTimerDefault@172;"
     "f32 base.__objParameters.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] base.__objParameters.unknown_B4@180;"
     "u32 base.netsync@184;"
     "u32 base.disablePause@188;"
     "u32 base.disableNoControllerTest@192;"
     "zero[4] base.unknown_C4@196;"
     "u32 base.disableScreenSaver@200;"
     "zero[4] base.unknown_CC@204;"
     "char[128] speech.speechAidWarnAboutConfiscateSpade.text@208;"
     "char[128] speech.speechAidConfiscateSpade.text@336;"
     "char[128] speech.speechAidWarnAboutDownGradeSpade.text@464;"
     "char[128] speech.speechAidDownGradeSpade.text@592;"
     "char[128] speech.speechAidWarnAboutConfiscateCan.text@720;"
     "char[128] speech.speechAidConfiscateCan.text@848;"},
    {"entitySceneControlPinataDoctorParams_s", 984, 4,
     "runtime[8] base.__objParameters.objParamsAid@0;"
     "size base.__objParameters.size@8;"
     "char[64] base.__objParameters.tag@10;"
     "char[64] base.__objParameters.classId@74;"
     "zero[2] base.__objParameters.unknown_8A@138;"
     "runtime[4] base.__objParameters.scene@140;"
     "i32 base.__objParameters.idParams.useParams@144;"
     "i32 base.__objParameters.idParams.createdLocally@148;"
     "u16 base.__objParameters.idParams.id.id@152;"
     "u8 base.__objParameters.idParams.id.key@154;"
     "zero[1] base.__objParameters.idParams.id.unknown_03@155;"
     "u8 base.__objParameters.idParams.id.save@156;"
     "zero[1] base.__objParameters.idParams.id.unknown_05@157;"
     "zero[2] base.__objParameters.idParams.unknown_0E@158;"
     "u32 base.__objParameters.netSyncParams.properties@160;"
     "u32 base.__objParameters.netSyncParams.dirtyFlags@164;"
     "u32 base.__objParameters.netSyncParams.doProperties@168;"
     "f32 base.__objParameters.netSyncParams.updateDelayTimerDefault@172;"
     "f32 base.__objParameters.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] base.__objParameters.unknown_B4@180;"
     "u32 base.netsync@184;"
     "u32 base.disablePause@188;"
     "u32 base.disableNoControllerTest@192;"
     "zero[4] base.unknown_C4@196;"
     "u32 base.disableScreenSaver@200;"
     "zero[4] base.unknown_CC@204;"
     "f32 giveUpOnPatientTime@208;"
     "char[128] hitPhrases[0].text@212;"
     "char[128] hitPhrases[1].text@340;"
     "char[128] hitPhrases[2].text@468;"
     "char[128] waterPhrases[0].text@596;"
     "char[128] waterPhrases[1].text@724;"
     "char[128] waterPhrases[2].text@852;"
     "zero[4] unknown_3D4@980;"},
    {"entitySceneControlPinataDummyPlayerParams_s", 216, 4,
     "runtime[8] base.__objParameters.objParamsAid@0;"
     "size base.__objParameters.size@8;"
     "char[64] base.__objParameters.tag@10;"
     "char[64] base.__objParameters.classId@74;"
     "zero[2] base.__objParameters.unknown_8A@138;"
     "runtime[4] base.__objParameters.scene@140;"
     "i32 base.__objParameters.idParams.useParams@144;"
     "i32 base.__objParameters.idParams.createdLocally@148;"
     "u16 base.__objParameters.idParams.id.id@152;"
     "u8 base.__objParameters.idParams.id.key@154;"
     "zero[1] base.__objParameters.idParams.id.unknown_03@155;"
     "u8 base.__objParameters.idParams.id.save@156;"
     "zero[1] base.__objParameters.idParams.id.unknown_05@157;"
     "zero[2] base.__objParameters.idParams.unknown_0E@158;"
     "u32 base.__objParameters.netSyncParams.properties@160;"
     "u32 base.__objParameters.netSyncParams.dirtyFlags@164;"
     "u32 base.__objParameters.netSyncParams.doProperties@168;"
     "f32 base.__objParameters.netSyncParams.updateDelayTimerDefault@172;"
     "f32 base.__objParameters.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] base.__objParameters.unknown_B4@180;"
     "u32 base.netsync@184;"
     "u32 base.disablePause@188;"
     "u32 base.disableNoControllerTest@192;"
     "zero[4] base.unknown_C4@196;"
     "u32 base.disableScreenSaver@200;"
     "zero[4] base.unknown_CC@204;"
     "f32 timeoutMinutes@208;"
     "zero[4] unknown_D4@212;"},
    {"entitySceneControlPinataFight2Params_s", 352, 4,
     "runtime[8] base.__objParameters.objParamsAid@0;"
     "size base.__objParameters.size@8;"
     "char[64] base.__objParameters.tag@10;"
     "char[64] base.__objParameters.classId@74;"
     "zero[2] base.__objParameters.unknown_8A@138;"
     "runtime[4] base.__objParameters.scene@140;"
     "i32 base.__objParameters.idParams.useParams@144;"
     "i32 base.__objParameters.idParams.createdLocally@148;"
     "u16 base.__objParameters.idParams.id.id@152;"
     "u8 base.__objParameters.idParams.id.key@154;"
     "zero[1] base.__objParameters.idParams.id.unknown_03@155;"
     "u8 base.__objParameters.idParams.id.save@156;"
     "zero[1] base.__objParameters.idParams.id.unknown_05@157;"
     "zero[2] base.__objParameters.idParams.unknown_0E@158;"
     "u32 base.__objParameters.netSyncParams.properties@160;"
     "u32 base.__objParameters.netSyncParams.dirtyFlags@164;"
     "u32 base.__objParameters.netSyncParams.doProperties@168;"
     "f32 base.__objParameters.netSyncParams.updateDelayTimerDefault@172;"
     "f32 base.__objParameters.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] base.__objParameters.unknown_B4@180;"
     "u32 base.netsync@184;"
     "u32 base.disablePause@188;"
     "u32 base.disableNoControllerTest@192;"
     "zero[4] base.unknown_C4@196;"
     "u32 base.disableScreenSaver@200;"
     "zero[4] base.unknown_CC@204;"
     "runtime[4] first@208;"
     "runtime[4] second@212;"
     "char[128] soundCue@216;"
     "i32 nextStrategy@344;"
     "zero[4] unknown_15C@348;"},
    {"entitySceneControlPinataFightAudienceParams_s", 216, 4,
     "runtime[8] base.__objParameters.objParamsAid@0;"
     "size base.__objParameters.size@8;"
     "char[64] base.__objParameters.tag@10;"
     "char[64] base.__objParameters.classId@74;"
     "zero[2] base.__objParameters.unknown_8A@138;"
     "runtime[4] base.__objParameters.scene@140;"
     "i32 base.__objParameters.idParams.useParams@144;"
     "i32 base.__objParameters.idParams.createdLocally@148;"
     "u16 base.__objParameters.idParams.id.id@152;"
     "u8 base.__objParameters.idParams.id.key@154;"
     "zero[1] base.__objParameters.idParams.id.unknown_03@155;"
     "u8 base.__objParameters.idParams.id.save@156;"
     "zero[1] base.__objParameters.idParams.id.unknown_05@157;"
     "zero[2] base.__objParameters.idParams.unknown_0E@158;"
     "u32 base.__objParameters.netSyncParams.properties@160;"
     "u32 base.__objParameters.netSyncParams.dirtyFlags@164;"
     "u32 base.__objParameters.netSyncParams.doProperties@168;"
     "f32 base.__objParameters.netSyncParams.updateDelayTimerDefault@172;"
     "f32 base.__objParameters.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] base.__objParameters.unknown_B4@180;"
     "u32 base.netsync@184;"
     "u32 base.disablePause@188;"
     "u32 base.disableNoControllerTest@192;"
     "zero[4] base.unknown_C4@196;"
     "u32 base.disableScreenSaver@200;"
     "zero[4] base.unknown_CC@204;"
     "runtime[4] fight@208;"
     "zero[4] unknown_D4@212;"},
    {"entitySceneControlPinataFrontendParams_s", 712, 4,
     "runtime[8] base.__objParameters.objParamsAid@0;"
     "size base.__objParameters.size@8;"
     "char[64] base.__objParameters.tag@10;"
     "char[64] base.__objParameters.classId@74;"
     "zero[2] base.__objParameters.unknown_8A@138;"
     "runtime[4] base.__objParameters.scene@140;"
     "i32 base.__objParameters.idParams.useParams@144;"
     "i32 base.__objParameters.idParams.createdLocally@148;"
     "u16 base.__objParameters.idParams.id.id@152;"
     "u8 base.__objParameters.idParams.id.key@154;"
     "zero[1] base.__objParameters.idParams.id.unknown_03@155;"
     "u8 base.__objParameters.idParams.id.save@156;"
     "zero[1] base.__objParameters.idParams.id.unknown_05@157;"
     "zero[2] base.__objParameters.idParams.unknown_0E@158;"
     "u32 base.__objParameters.netSyncParams.properties@160;"
     "u32 base.__objParameters.netSyncParams.dirtyFlags@164;"
     "u32 base.__objParameters.netSyncParams.doProperties@168;"
     "f32 base.__objParameters.netSyncParams.updateDelayTimerDefault@172;"
     "f32 base.__objParameters.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] base.__objParameters.unknown_B4@180;"
     "u32 base.netsync@184;"
     "u32 base.disablePause@188;"
     "u32 base.disableNoControllerTest@192;"
     "hex[4] base.unknown_C4@196;"
     "u32 base.disableScreenSaver@200;"
     "zero[4] base.unknown_CC@204;"
     "f32 cameraPos.x@208;"
     "f32 cameraPos.y@212;"
     "f32 cameraPos.z@216;"
     "f32 cameraPitch@220;"
     "f32 cameraYaw@224;"
     "f32 signpostCameraPos.x@228;"
     "f32 signpostCameraPos.y@232;"
     "f32 signpostCameraPos.z@236;"
     "f32 shadowFocus.x@240;"
     "f32 shadowFocus.y@244;"
     "f32 shadowFocus.z@248;"
     "f32 neighbourArcDegrees@252;"
     "f32 neighbourRange@256;"
     "char[128] textAid@260;"
     "char[128] cameraTag@388;"
     "hex[64] unknown_204@516;"
     "char[128] signpostTexture@580;"
     "zero[4] unknown_2C4@708;"},
    {"entitySceneControlPinataGardenFeatureEditorParams_s", 248, 4,
     "runtime[8] base.__objParameters.objParamsAid@0;"
     "size base.__objParameters.size@8;"
     "char[64] base.__objParameters.tag@10;"
     "char[64] base.__objParameters.classId@74;"
     "zero[2] base.__objParameters.unknown_8A@138;"
     "runtime[4] base.__objParameters.scene@140;"
     "i32 base.__objParameters.idParams.useParams@144;"
     "i32 base.__objParameters.idParams.createdLocally@148;"
     "u16 base.__objParameters.idParams.id.id@152;"
     "u8 base.__objParameters.idParams.id.key@154;"
     "zero[1] base.__objParameters.idParams.id.unknown_03@155;"
     "u8 base.__objParameters.idParams.id.save@156;"
     "zero[1] base.__objParameters.idParams.id.unknown_05@157;"
     "zero[2] base.__objParameters.idParams.unknown_0E@158;"
     "u32 base.__objParameters.netSyncParams.properties@160;"
     "u32 base.__objParameters.netSyncParams.dirtyFlags@164;"
     "u32 base.__objParameters.netSyncParams.doProperties@168;"
     "f32 base.__objParameters.netSyncParams.updateDelayTimerDefault@172;"
     "f32 base.__objParameters.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] base.__objParameters.unknown_B4@180;"
     "u32 base.netsync@184;"
     "u32 base.disablePause@188;"
     "u32 base.disableNoControllerTest@192;"
     "zero[4] base.unknown_C4@196;"
     "u32 base.disableScreenSaver@200;"
     "zero[4] base.unknown_CC@204;"
     "f32[10] values@208;"},
    {"entitySceneControlPinataGardenFeatureParams_s", 1216, 4,
     "runtime[8] base.__objParameters.objParamsAid@0;"
     "size base.__objParameters.size@8;"
     "char[64] base.__objParameters.tag@10;"
     "char[64] base.__objParameters.classId@74;"
     "zero[2] base.__objParameters.unknown_8A@138;"
     "runtime[4] base.__objParameters.scene@140;"
     "i32 base.__objParameters.idParams.useParams@144;"
     "i32 base.__objParameters.idParams.createdLocally@148;"
     "u16 base.__objParameters.idParams.id.id@152;"
     "u8 base.__objParameters.idParams.id.key@154;"
     "zero[1] base.__objParameters.idParams.id.unknown_03@155;"
     "u8 base.__objParameters.idParams.id.save@156;"
     "zero[1] base.__objParameters.idParams.id.unknown_05@157;"
     "zero[2] base.__objParameters.idParams.unknown_0E@158;"
     "u32 base.__objParameters.netSyncParams.properties@160;"
     "u32 base.__objParameters.netSyncParams.dirtyFlags@164;"
     "u32 base.__objParameters.netSyncParams.doProperties@168;"
     "f32 base.__objParameters.netSyncParams.updateDelayTimerDefault@172;"
     "f32 base.__objParameters.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] base.__objParameters.unknown_B4@180;"
     "u32 base.netsync@184;"
     "u32 base.disablePause@188;"
     "u32 base.disableNoControllerTest@192;"
     "zero[4] base.unknown_C4@196;"
     "u32 base.disableScreenSaver@200;"
     "zero[4] base.unknown_CC@204;"
     "char[128] classes[0].pattern@208;"
     "u32 classes[0].minCount@336;"
     "u32 classes[0].maxCount@340;"
     "u32 classes[0].pickOnce@344;"
     "u32 classes[0].snap@348;"
     "char[128] classes[1].pattern@352;"
     "u32 classes[1].minCount@480;"
     "u32 classes[1].maxCount@484;"
     "u32 classes[1].pickOnce@488;"
     "u32 classes[1].snap@492;"
     "char[128] classes[2].pattern@496;"
     "u32 classes[2].minCount@624;"
     "u32 classes[2].maxCount@628;"
     "u32 classes[2].pickOnce@632;"
     "u32 classes[2].snap@636;"
     "char[128] classes[3].pattern@640;"
     "u32 classes[3].minCount@768;"
     "u32 classes[3].maxCount@772;"
     "u32 classes[3].pickOnce@776;"
     "u32 classes[3].snap@780;"
     "char[128] classes[4].pattern@784;"
     "u32 classes[4].minCount@912;"
     "u32 classes[4].maxCount@916;"
     "u32 classes[4].pickOnce@920;"
     "u32 classes[4].snap@924;"
     "char[128] classes[5].pattern@928;"
     "u32 classes[5].minCount@1056;"
     "u32 classes[5].maxCount@1060;"
     "u32 classes[5].pickOnce@1064;"
     "u32 classes[5].snap@1068;"
     "char[128] classes[6].pattern@1072;"
     "u32 classes[6].minCount@1200;"
     "u32 classes[6].maxCount@1204;"
     "u32 classes[6].pickOnce@1208;"
     "u32 classes[6].snap@1212;"},
    {"entitySceneControlPinataGardenParams_s", 464, 4,
     "runtime[8] base.__objParameters.objParamsAid@0;"
     "size base.__objParameters.size@8;"
     "char[64] base.__objParameters.tag@10;"
     "char[64] base.__objParameters.classId@74;"
     "zero[2] base.__objParameters.unknown_8A@138;"
     "runtime[4] base.__objParameters.scene@140;"
     "i32 base.__objParameters.idParams.useParams@144;"
     "i32 base.__objParameters.idParams.createdLocally@148;"
     "u16 base.__objParameters.idParams.id.id@152;"
     "u8 base.__objParameters.idParams.id.key@154;"
     "zero[1] base.__objParameters.idParams.id.unknown_03@155;"
     "u8 base.__objParameters.idParams.id.save@156;"
     "zero[1] base.__objParameters.idParams.id.unknown_05@157;"
     "zero[2] base.__objParameters.idParams.unknown_0E@158;"
     "u32 base.__objParameters.netSyncParams.properties@160;"
     "u32 base.__objParameters.netSyncParams.dirtyFlags@164;"
     "u32 base.__objParameters.netSyncParams.doProperties@168;"
     "f32 base.__objParameters.netSyncParams.updateDelayTimerDefault@172;"
     "f32 base.__objParameters.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] base.__objParameters.unknown_B4@180;"
     "u32 base.netsync@184;"
     "u32 base.disablePause@188;"
     "u32 base.disableNoControllerTest@192;"
     "zero[4] base.unknown_C4@196;"
     "u32 base.disableScreenSaver@200;"
     "zero[4] base.unknown_CC@204;"
     "char[128] startOfTheGameScript@208;"
     "char[128] emptyGardenScript@336;"},
    {"entitySceneControlPinataGenerator2Params_s", 920, 4,
     "runtime[8] base.__objParameters.objParamsAid@0;"
     "size base.__objParameters.size@8;"
     "char[64] base.__objParameters.tag@10;"
     "char[64] base.__objParameters.classId@74;"
     "zero[2] base.__objParameters.unknown_8A@138;"
     "runtime[4] base.__objParameters.scene@140;"
     "i32 base.__objParameters.idParams.useParams@144;"
     "i32 base.__objParameters.idParams.createdLocally@148;"
     "u16 base.__objParameters.idParams.id.id@152;"
     "u8 base.__objParameters.idParams.id.key@154;"
     "zero[1] base.__objParameters.idParams.id.unknown_03@155;"
     "u8 base.__objParameters.idParams.id.save@156;"
     "zero[1] base.__objParameters.idParams.id.unknown_05@157;"
     "zero[2] base.__objParameters.idParams.unknown_0E@158;"
     "u32 base.__objParameters.netSyncParams.properties@160;"
     "u32 base.__objParameters.netSyncParams.dirtyFlags@164;"
     "u32 base.__objParameters.netSyncParams.doProperties@168;"
     "f32 base.__objParameters.netSyncParams.updateDelayTimerDefault@172;"
     "f32 base.__objParameters.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] base.__objParameters.unknown_B4@180;"
     "u32 base.netsync@184;"
     "u32 base.disablePause@188;"
     "u32 base.disableNoControllerTest@192;"
     "zero[4] base.unknown_C4@196;"
     "u32 base.disableScreenSaver@200;"
     "zero[4] base.unknown_CC@204;"
     "i32 settings.startingAnimals@208;"
     "i32 settings.maxSlotsPerDay@212;"
     "i32 settings.emptyMeanSlotTime@216;"
     "i32 settings.fullMeanSlotTime@220;"
     "i32 settings.fullNumAnimals@224;"
     "f32 settings.timeRandomFactor@228;"
     "f32 settings.nightSlotTimeScale@232;"
     "i32 settings.eatenBoostMinutes@236;"
     "i32 settings.diedPenaltyMinutes@240;"
     "f32 settings.tutorialWormSlotTime@244;"
     "f32 slotSettings.preferredShare@248;"
     "f32 slotSettings.increasedShare@252;"
     "f32 slotSettings.standardShare@256;"
     "i32 slotSettings.minAwakeMinutes@260;"
     "f32[6] slotSettings.chances@264;"
     "i32 slotSettings.standard[0].playerLevel@288;"
     "i32[11] slotSettings.standard[0].chances.chance@292;"
     "i32 slotSettings.standard[1].playerLevel@336;"
     "i32[11] slotSettings.standard[1].chances.chance@340;"
     "i32 slotSettings.standard[2].playerLevel@384;"
     "i32[11] slotSettings.standard[2].chances.chance@388;"
     "i32 slotSettings.standard[3].playerLevel@432;"
     "i32[11] slotSettings.standard[3].chances.chance@436;"
     "i32 slotSettings.standard[4].playerLevel@480;"
     "i32[11] slotSettings.standard[4].chances.chance@484;"
     "i32 slotSettings.standard[5].playerLevel@528;"
     "i32[11] slotSettings.standard[5].chances.chance@532;"
     "f32 peekSettings.peekChance@576;"
     "i32[10] peekSettings.levelChances@580;"
     "f32 historySettings.returningAnimalProbability@620;"
     "i32 historySettings.maxEntriesPerAnimalClass@624;"
     "f32 historySettings.fullClassReplacementProbability@628;"
     "i32 historySettings.days@632;"
     "i32 historySettings.hours@636;"
     "i32 visitSettings.emptyMeanSlotTime@640;"
     "i32 visitSettings.fullMeanSlotTime@644;"
     "i32 visitSettings.fullNumAnimals@648;"
     "f32 visitSettings.timeRandomFactor@652;"
     "f32 visitSettings.nightSlotTimeScale@656;"
     "i32 visitSettings.minAwakeMinutes@660;"
     "zero[256] unknown_298@664;"},
    {"entitySceneControlPinataHelpersParams_s", 264, 4,
     "runtime[8] base.__objParameters.objParamsAid@0;"
     "size base.__objParameters.size@8;"
     "char[64] base.__objParameters.tag@10;"
     "char[64] base.__objParameters.classId@74;"
     "zero[2] base.__objParameters.unknown_8A@138;"
     "runtime[4] base.__objParameters.scene@140;"
     "i32 base.__objParameters.idParams.useParams@144;"
     "i32 base.__objParameters.idParams.createdLocally@148;"
     "u16 base.__objParameters.idParams.id.id@152;"
     "u8 base.__objParameters.idParams.id.key@154;"
     "zero[1] base.__objParameters.idParams.id.unknown_03@155;"
     "u8 base.__objParameters.idParams.id.save@156;"
     "zero[1] base.__objParameters.idParams.id.unknown_05@157;"
     "zero[2] base.__objParameters.idParams.unknown_0E@158;"
     "u32 base.__objParameters.netSyncParams.properties@160;"
     "u32 base.__objParameters.netSyncParams.dirtyFlags@164;"
     "u32 base.__objParameters.netSyncParams.doProperties@168;"
     "f32 base.__objParameters.netSyncParams.updateDelayTimerDefault@172;"
     "f32 base.__objParameters.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] base.__objParameters.unknown_B4@180;"
     "u32 base.netsync@184;"
     "u32 base.disablePause@188;"
     "u32 base.disableNoControllerTest@192;"
     "zero[4] base.unknown_C4@196;"
     "u32 base.disableScreenSaver@200;"
     "zero[4] base.unknown_CC@204;"
     "i32 maxAllowed@208;"
     "hex[4] unknown_D4@212;"
     "i32 types[0].maxAllowed@216;"
     "hex[4] types[0].unknown_04@220;"
     "i32 types[1].maxAllowed@224;"
     "hex[4] types[1].unknown_04@228;"
     "i32 types[2].maxAllowed@232;"
     "hex[4] types[2].unknown_04@236;"
     "i32 types[3].maxAllowed@240;"
     "hex[4] types[3].unknown_04@244;"
     "i32 types[4].maxAllowed@248;"
     "hex[4] types[4].unknown_04@252;"
     "i32 types[5].maxAllowed@256;"
     "zero[4] types[5].unknown_04@260;"},
    {"entitySceneControlPinataHuntParams_s", 216, 4,
     "runtime[8] base.__objParameters.objParamsAid@0;"
     "size base.__objParameters.size@8;"
     "char[64] base.__objParameters.tag@10;"
     "char[64] base.__objParameters.classId@74;"
     "zero[2] base.__objParameters.unknown_8A@138;"
     "runtime[4] base.__objParameters.scene@140;"
     "i32 base.__objParameters.idParams.useParams@144;"
     "i32 base.__objParameters.idParams.createdLocally@148;"
     "u16 base.__objParameters.idParams.id.id@152;"
     "u8 base.__objParameters.idParams.id.key@154;"
     "zero[1] base.__objParameters.idParams.id.unknown_03@155;"
     "u8 base.__objParameters.idParams.id.save@156;"
     "zero[1] base.__objParameters.idParams.id.unknown_05@157;"
     "zero[2] base.__objParameters.idParams.unknown_0E@158;"
     "u32 base.__objParameters.netSyncParams.properties@160;"
     "u32 base.__objParameters.netSyncParams.dirtyFlags@164;"
     "u32 base.__objParameters.netSyncParams.doProperties@168;"
     "f32 base.__objParameters.netSyncParams.updateDelayTimerDefault@172;"
     "f32 base.__objParameters.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] base.__objParameters.unknown_B4@180;"
     "u32 base.netsync@184;"
     "u32 base.disablePause@188;"
     "u32 base.disableNoControllerTest@192;"
     "zero[4] base.unknown_C4@196;"
     "u32 base.disableScreenSaver@200;"
     "zero[4] base.unknown_CC@204;"
     "runtime[4] hunter@208;"
     "runtime[4] prey@212;"},
    {"entitySceneControlPinataHunterParams_s", 216, 4,
     "runtime[8] base.__objParameters.objParamsAid@0;"
     "size base.__objParameters.size@8;"
     "char[64] base.__objParameters.tag@10;"
     "char[64] base.__objParameters.classId@74;"
     "zero[2] base.__objParameters.unknown_8A@138;"
     "runtime[4] base.__objParameters.scene@140;"
     "i32 base.__objParameters.idParams.useParams@144;"
     "i32 base.__objParameters.idParams.createdLocally@148;"
     "u16 base.__objParameters.idParams.id.id@152;"
     "u8 base.__objParameters.idParams.id.key@154;"
     "zero[1] base.__objParameters.idParams.id.unknown_03@155;"
     "u8 base.__objParameters.idParams.id.save@156;"
     "zero[1] base.__objParameters.idParams.id.unknown_05@157;"
     "zero[2] base.__objParameters.idParams.unknown_0E@158;"
     "u32 base.__objParameters.netSyncParams.properties@160;"
     "u32 base.__objParameters.netSyncParams.dirtyFlags@164;"
     "u32 base.__objParameters.netSyncParams.doProperties@168;"
     "f32 base.__objParameters.netSyncParams.updateDelayTimerDefault@172;"
     "f32 base.__objParameters.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] base.__objParameters.unknown_B4@180;"
     "u32 base.netsync@184;"
     "u32 base.disablePause@188;"
     "u32 base.disableNoControllerTest@192;"
     "zero[4] base.unknown_C4@196;"
     "u32 base.disableScreenSaver@200;"
     "zero[4] base.unknown_CC@204;"
     "i32 repeatAlertNumberOfTimes@208;"
     "f32 repeatAlertInterval@212;"},
    {"entitySceneControlPinataIntroVideoParams_s", 608, 4,
     "runtime[8] base.__objParameters.objParamsAid@0;"
     "size base.__objParameters.size@8;"
     "char[64] base.__objParameters.tag@10;"
     "char[64] base.__objParameters.classId@74;"
     "zero[2] base.__objParameters.unknown_8A@138;"
     "runtime[4] base.__objParameters.scene@140;"
     "i32 base.__objParameters.idParams.useParams@144;"
     "i32 base.__objParameters.idParams.createdLocally@148;"
     "u16 base.__objParameters.idParams.id.id@152;"
     "u8 base.__objParameters.idParams.id.key@154;"
     "zero[1] base.__objParameters.idParams.id.unknown_03@155;"
     "u8 base.__objParameters.idParams.id.save@156;"
     "zero[1] base.__objParameters.idParams.id.unknown_05@157;"
     "zero[2] base.__objParameters.idParams.unknown_0E@158;"
     "u32 base.__objParameters.netSyncParams.properties@160;"
     "u32 base.__objParameters.netSyncParams.dirtyFlags@164;"
     "u32 base.__objParameters.netSyncParams.doProperties@168;"
     "f32 base.__objParameters.netSyncParams.updateDelayTimerDefault@172;"
     "f32 base.__objParameters.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] base.__objParameters.unknown_B4@180;"
     "u32 base.netsync@184;"
     "u32 base.disablePause@188;"
     "u32 base.disableNoControllerTest@192;"
     "hex[4] base.unknown_C4@196;"
     "u32 base.disableScreenSaver@200;"
     "zero[4] base.unknown_CC@204;"
     "i32 isCutscene@208;"
     "char[128] videos@212;"
     "char[128] pushAid@340;"
     "i32 pushNextScene@468;"
     "char[128] script@472;"
     "i32 nextScene@600;"
     "i32 skipScene@604;"},
    {"entitySceneControlPinataJournalParams_s", 336, 4,
     "runtime[8] base.__objParameters.objParamsAid@0;"
     "size base.__objParameters.size@8;"
     "char[64] base.__objParameters.tag@10;"
     "char[64] base.__objParameters.classId@74;"
     "zero[2] base.__objParameters.unknown_8A@138;"
     "runtime[4] base.__objParameters.scene@140;"
     "i32 base.__objParameters.idParams.useParams@144;"
     "i32 base.__objParameters.idParams.createdLocally@148;"
     "u16 base.__objParameters.idParams.id.id@152;"
     "u8 base.__objParameters.idParams.id.key@154;"
     "zero[1] base.__objParameters.idParams.id.unknown_03@155;"
     "u8 base.__objParameters.idParams.id.save@156;"
     "zero[1] base.__objParameters.idParams.id.unknown_05@157;"
     "zero[2] base.__objParameters.idParams.unknown_0E@158;"
     "u32 base.__objParameters.netSyncParams.properties@160;"
     "u32 base.__objParameters.netSyncParams.dirtyFlags@164;"
     "u32 base.__objParameters.netSyncParams.doProperties@168;"
     "f32 base.__objParameters.netSyncParams.updateDelayTimerDefault@172;"
     "f32 base.__objParameters.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] base.__objParameters.unknown_B4@180;"
     "u32 base.netsync@184;"
     "u32 base.disablePause@188;"
     "u32 base.disableNoControllerTest@192;"
     "hex[4] base.unknown_C4@196;"
     "u32 base.disableScreenSaver@200;"
     "zero[4] base.unknown_CC@204;"
     "f32 camPos.x@208;"
     "f32 camPos.y@212;"
     "f32 camPos.z@216;"
     "f32 camPitch@220;"
     "f32 camYaw@224;"
     "i32 avatarTag@228;"
     "f32 avatarPos.x@232;"
     "f32 avatarPos.y@236;"
     "f32 avatarPos.z@240;"
     "f32 avatarScale@244;"
     "f32 avatarRot.p@248;"
     "f32 avatarRot.y@252;"
     "f32 avatarRot.r@256;"
     "zero[4] unknown_104@260;"
     "aid journalAid@264;"
     "f32 time@272;"
     "hex[52] unknown_114@276;"
     "aid photosAid@328;"},
    {"entitySceneControlPinataMateMiniGameEditorParams_s", 216, 4,
     "runtime[8] base.__objParameters.objParamsAid@0;"
     "size base.__objParameters.size@8;"
     "char[64] base.__objParameters.tag@10;"
     "char[64] base.__objParameters.classId@74;"
     "zero[2] base.__objParameters.unknown_8A@138;"
     "runtime[4] base.__objParameters.scene@140;"
     "i32 base.__objParameters.idParams.useParams@144;"
     "i32 base.__objParameters.idParams.createdLocally@148;"
     "u16 base.__objParameters.idParams.id.id@152;"
     "u8 base.__objParameters.idParams.id.key@154;"
     "zero[1] base.__objParameters.idParams.id.unknown_03@155;"
     "u8 base.__objParameters.idParams.id.save@156;"
     "zero[1] base.__objParameters.idParams.id.unknown_05@157;"
     "zero[2] base.__objParameters.idParams.unknown_0E@158;"
     "u32 base.__objParameters.netSyncParams.properties@160;"
     "u32 base.__objParameters.netSyncParams.dirtyFlags@164;"
     "u32 base.__objParameters.netSyncParams.doProperties@168;"
     "f32 base.__objParameters.netSyncParams.updateDelayTimerDefault@172;"
     "f32 base.__objParameters.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] base.__objParameters.unknown_B4@180;"
     "u32 base.netsync@184;"
     "u32 base.disablePause@188;"
     "u32 base.disableNoControllerTest@192;"
     "hex[4] base.unknown_C4@196;"
     "u32 base.disableScreenSaver@200;"
     "zero[4] base.unknown_CC@204;"
     "aid aid@208;"},
    {"entitySceneControlPinataMateMiniGameParams_s", 280, 4,
     "runtime[8] base.__objParameters.objParamsAid@0;"
     "size base.__objParameters.size@8;"
     "char[64] base.__objParameters.tag@10;"
     "char[64] base.__objParameters.classId@74;"
     "zero[2] base.__objParameters.unknown_8A@138;"
     "runtime[4] base.__objParameters.scene@140;"
     "i32 base.__objParameters.idParams.useParams@144;"
     "i32 base.__objParameters.idParams.createdLocally@148;"
     "u16 base.__objParameters.idParams.id.id@152;"
     "u8 base.__objParameters.idParams.id.key@154;"
     "zero[1] base.__objParameters.idParams.id.unknown_03@155;"
     "u8 base.__objParameters.idParams.id.save@156;"
     "zero[1] base.__objParameters.idParams.id.unknown_05@157;"
     "zero[2] base.__objParameters.idParams.unknown_0E@158;"
     "u32 base.__objParameters.netSyncParams.properties@160;"
     "u32 base.__objParameters.netSyncParams.dirtyFlags@164;"
     "u32 base.__objParameters.netSyncParams.doProperties@168;"
     "f32 base.__objParameters.netSyncParams.updateDelayTimerDefault@172;"
     "f32 base.__objParameters.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] base.__objParameters.unknown_B4@180;"
     "u32 base.netsync@184;"
     "u32 base.disablePause@188;"
     "u32 base.disableNoControllerTest@192;"
     "hex[4] base.unknown_C4@196;"
     "u32 base.disableScreenSaver@200;"
     "zero[4] base.unknown_CC@204;"
     "aid settingsAid@208;"
     "u32 skipIntro@216;"
     "zero[4] unknown_0DC@220;"
     "aid meterFullText@224;"
     "aid hitText@232;"
     "aid slowText@240;"
     "aid helpText@248;"
     "aid commentaryText@256;"
     "aid mazeSceneId@264;"
     "u8[8] textTable@272;"},
    {"entitySceneControlPinataMateParams_s", 272, 4,
     "runtime[8] base.__objParameters.objParamsAid@0;"
     "size base.__objParameters.size@8;"
     "char[64] base.__objParameters.tag@10;"
     "char[64] base.__objParameters.classId@74;"
     "zero[2] base.__objParameters.unknown_8A@138;"
     "runtime[4] base.__objParameters.scene@140;"
     "i32 base.__objParameters.idParams.useParams@144;"
     "i32 base.__objParameters.idParams.createdLocally@148;"
     "u16 base.__objParameters.idParams.id.id@152;"
     "u8 base.__objParameters.idParams.id.key@154;"
     "zero[1] base.__objParameters.idParams.id.unknown_03@155;"
     "u8 base.__objParameters.idParams.id.save@156;"
     "zero[1] base.__objParameters.idParams.id.unknown_05@157;"
     "zero[2] base.__objParameters.idParams.unknown_0E@158;"
     "u32 base.__objParameters.netSyncParams.properties@160;"
     "u32 base.__objParameters.netSyncParams.dirtyFlags@164;"
     "u32 base.__objParameters.netSyncParams.doProperties@168;"
     "f32 base.__objParameters.netSyncParams.updateDelayTimerDefault@172;"
     "f32 base.__objParameters.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] base.__objParameters.unknown_B4@180;"
     "u32 base.netsync@184;"
     "u32 base.disablePause@188;"
     "u32 base.disableNoControllerTest@192;"
     "zero[4] base.unknown_C4@196;"
     "u32 base.disableScreenSaver@200;"
     "zero[4] base.unknown_CC@204;"
     "f32 timeOutTime@208;"
     "f32 alertTime@212;"
     "f32 postMateWaitTime@216;"
     "f32 probabilityOpportunityFromMinigame@220;"
     "f32 probabilityBothParentsWildcards@224;"
     "zero[4] unknown_E4@228;"
     "aid scriptAid@232;"
     "aid scriptAidArctic@240;"
     "aid scriptAidDesert@248;"
     "runtime[8] actors@256;"
     "u8 owner@264;"
     "zero[7] unknown_109@265;"},
    {"entitySceneControlPinataMeetParams_s", 216, 4,
     "runtime[8] base.__objParameters.objParamsAid@0;"
     "size base.__objParameters.size@8;"
     "char[64] base.__objParameters.tag@10;"
     "char[64] base.__objParameters.classId@74;"
     "zero[2] base.__objParameters.unknown_8A@138;"
     "runtime[4] base.__objParameters.scene@140;"
     "i32 base.__objParameters.idParams.useParams@144;"
     "i32 base.__objParameters.idParams.createdLocally@148;"
     "u16 base.__objParameters.idParams.id.id@152;"
     "u8 base.__objParameters.idParams.id.key@154;"
     "zero[1] base.__objParameters.idParams.id.unknown_03@155;"
     "u8 base.__objParameters.idParams.id.save@156;"
     "zero[1] base.__objParameters.idParams.id.unknown_05@157;"
     "zero[2] base.__objParameters.idParams.unknown_0E@158;"
     "u32 base.__objParameters.netSyncParams.properties@160;"
     "u32 base.__objParameters.netSyncParams.dirtyFlags@164;"
     "u32 base.__objParameters.netSyncParams.doProperties@168;"
     "f32 base.__objParameters.netSyncParams.updateDelayTimerDefault@172;"
     "f32 base.__objParameters.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] base.__objParameters.unknown_B4@180;"
     "u32 base.netsync@184;"
     "u32 base.disablePause@188;"
     "u32 base.disableNoControllerTest@192;"
     "zero[4] base.unknown_C4@196;"
     "u32 base.disableScreenSaver@200;"
     "zero[4] base.unknown_CC@204;"
     "runtime[8] actors@208;"},
    {"entitySceneControlPinataPestStartFightsParams_s", 216, 4,
     "runtime[8] base.__objParameters.objParamsAid@0;"
     "size base.__objParameters.size@8;"
     "char[64] base.__objParameters.tag@10;"
     "char[64] base.__objParameters.classId@74;"
     "zero[2] base.__objParameters.unknown_8A@138;"
     "runtime[4] base.__objParameters.scene@140;"
     "i32 base.__objParameters.idParams.useParams@144;"
     "i32 base.__objParameters.idParams.createdLocally@148;"
     "u16 base.__objParameters.idParams.id.id@152;"
     "u8 base.__objParameters.idParams.id.key@154;"
     "zero[1] base.__objParameters.idParams.id.unknown_03@155;"
     "u8 base.__objParameters.idParams.id.save@156;"
     "zero[1] base.__objParameters.idParams.id.unknown_05@157;"
     "zero[2] base.__objParameters.idParams.unknown_0E@158;"
     "u32 base.__objParameters.netSyncParams.properties@160;"
     "u32 base.__objParameters.netSyncParams.dirtyFlags@164;"
     "u32 base.__objParameters.netSyncParams.doProperties@168;"
     "f32 base.__objParameters.netSyncParams.updateDelayTimerDefault@172;"
     "f32 base.__objParameters.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] base.__objParameters.unknown_B4@180;"
     "u32 base.netsync@184;"
     "u32 base.disablePause@188;"
     "u32 base.disableNoControllerTest@192;"
     "zero[4] base.unknown_C4@196;"
     "u32 base.disableScreenSaver@200;"
     "zero[4] base.unknown_CC@204;"
     "runtime[4] pest@208;"
     "runtime[4] fighter@212;"},
    {"entitySceneControlPinataPlayParams_s", 216, 4,
     "runtime[8] base.__objParameters.objParamsAid@0;"
     "size base.__objParameters.size@8;"
     "char[64] base.__objParameters.tag@10;"
     "char[64] base.__objParameters.classId@74;"
     "zero[2] base.__objParameters.unknown_8A@138;"
     "runtime[4] base.__objParameters.scene@140;"
     "i32 base.__objParameters.idParams.useParams@144;"
     "i32 base.__objParameters.idParams.createdLocally@148;"
     "u16 base.__objParameters.idParams.id.id@152;"
     "u8 base.__objParameters.idParams.id.key@154;"
     "zero[1] base.__objParameters.idParams.id.unknown_03@155;"
     "u8 base.__objParameters.idParams.id.save@156;"
     "zero[1] base.__objParameters.idParams.id.unknown_05@157;"
     "zero[2] base.__objParameters.idParams.unknown_0E@158;"
     "u32 base.__objParameters.netSyncParams.properties@160;"
     "u32 base.__objParameters.netSyncParams.dirtyFlags@164;"
     "u32 base.__objParameters.netSyncParams.doProperties@168;"
     "f32 base.__objParameters.netSyncParams.updateDelayTimerDefault@172;"
     "f32 base.__objParameters.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] base.__objParameters.unknown_B4@180;"
     "u32 base.netsync@184;"
     "u32 base.disablePause@188;"
     "u32 base.disableNoControllerTest@192;"
     "zero[4] base.unknown_C4@196;"
     "u32 base.disableScreenSaver@200;"
     "zero[4] base.unknown_CC@204;"
     "hex[8] unknown_D0@208;"},
    {"entitySceneControlPinataRuffiansParams_s", 840, 4,
     "runtime[8] base.__objParameters.objParamsAid@0;"
     "size base.__objParameters.size@8;"
     "char[64] base.__objParameters.tag@10;"
     "char[64] base.__objParameters.classId@74;"
     "zero[2] base.__objParameters.unknown_8A@138;"
     "runtime[4] base.__objParameters.scene@140;"
     "i32 base.__objParameters.idParams.useParams@144;"
     "i32 base.__objParameters.idParams.createdLocally@148;"
     "u16 base.__objParameters.idParams.id.id@152;"
     "u8 base.__objParameters.idParams.id.key@154;"
     "zero[1] base.__objParameters.idParams.id.unknown_03@155;"
     "u8 base.__objParameters.idParams.id.save@156;"
     "zero[1] base.__objParameters.idParams.id.unknown_05@157;"
     "zero[2] base.__objParameters.idParams.unknown_0E@158;"
     "u32 base.__objParameters.netSyncParams.properties@160;"
     "u32 base.__objParameters.netSyncParams.dirtyFlags@164;"
     "u32 base.__objParameters.netSyncParams.doProperties@168;"
     "f32 base.__objParameters.netSyncParams.updateDelayTimerDefault@172;"
     "f32 base.__objParameters.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] base.__objParameters.unknown_B4@180;"
     "u32 base.netsync@184;"
     "u32 base.disablePause@188;"
     "u32 base.disableNoControllerTest@192;"
     "zero[4] base.unknown_C4@196;"
     "u32 base.disableScreenSaver@200;"
     "zero[4] base.unknown_CC@204;"
     "char[128] appearTableAid@208;"
     "f32 appearTime@336;"
     "f32 minProximityWhenCreating@340;"
     "f32 maxProximityWhenCreating@344;"
     "hex[4] unknown_15C@348;"
     "f32 durationOfPeacefulWandering@352;"
     "hex[4] unknown_164@356;"
     "f32 vandaliseTargetRange@360;"
     "i32 maxNumFirstAppearRuffians@364;"
     "i32 maxNumFirstAppearRuffiansInGarden@368;"
     "i32 maxNumRandomRuffians@372;"
     "i32 maxNumRandomRuffiansInGarden@376;"
     "i32 maxNumFreeingHelperRuffians@380;"
     "i32 maxNumFreeingHelperRuffiansInGarden@384;"
     "i32[3] activityChances[0].firstAppear@388;"
     "i32[3] activityChances[0].freeingHelper@400;"
     "i32[3] activityChances[0].random@412;"
     "i32[3] activityChances[1].firstAppear@424;"
     "i32[3] activityChances[1].freeingHelper@436;"
     "i32[3] activityChances[1].random@448;"
     "i32[3] activityChances[2].firstAppear@460;"
     "i32[3] activityChances[2].freeingHelper@472;"
     "i32[3] activityChances[2].random@484;"
     "i32[3] activityChances[3].firstAppear@496;"
     "i32[3] activityChances[3].freeingHelper@508;"
     "i32[3] activityChances[3].random@520;"
     "i32[5] tagSettings.leaveWithoutActivitiesChance@532;"
     "i32[5] tagSettings.bribePrice@552;"
     "i32[5] tagSettings.numActivities@572;"
     "hex[60] tagSettings.unknown_3C@592;"
     "i32[5] tagSettings.scareChance@652;"
     "hex[20] tagSettings.unknown_8C@672;"
     "i32[30] leaveAfterShovelHitChance@692;"
     "i32[6] laughAfterShovelHitChance@812;"
     "f32 coughUpDirtRadius@836;"},
    {"entitySceneControlPinataSeedosParams_s", 4672, 4,
     "runtime[8] base.__objParameters.objParamsAid@0;"
     "size base.__objParameters.size@8;"
     "char[64] base.__objParameters.tag@10;"
     "char[64] base.__objParameters.classId@74;"
     "zero[2] base.__objParameters.unknown_8A@138;"
     "runtime[4] base.__objParameters.scene@140;"
     "i32 base.__objParameters.idParams.useParams@144;"
     "i32 base.__objParameters.idParams.createdLocally@148;"
     "u16 base.__objParameters.idParams.id.id@152;"
     "u8 base.__objParameters.idParams.id.key@154;"
     "zero[1] base.__objParameters.idParams.id.unknown_03@155;"
     "u8 base.__objParameters.idParams.id.save@156;"
     "zero[1] base.__objParameters.idParams.id.unknown_05@157;"
     "zero[2] base.__objParameters.idParams.unknown_0E@158;"
     "u32 base.__objParameters.netSyncParams.properties@160;"
     "u32 base.__objParameters.netSyncParams.dirtyFlags@164;"
     "u32 base.__objParameters.netSyncParams.doProperties@168;"
     "f32 base.__objParameters.netSyncParams.updateDelayTimerDefault@172;"
     "f32 base.__objParameters.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] base.__objParameters.unknown_B4@180;"
     "u32 base.netsync@184;"
     "u32 base.disablePause@188;"
     "u32 base.disableNoControllerTest@192;"
     "zero[4] base.unknown_C4@196;"
     "u32 base.disableScreenSaver@200;"
     "zero[4] base.unknown_CC@204;"
     "f32 talkGiveSeedChance@208;"
     "i32 numTalksBeforeLeave@212;"
     "f32 enterGardenChance@216;"
     "i32[5] seedsWhenHit@220;"
     "f32[5] avoidSpadeChances@240;"
     "f32[5] runSpeeds@260;"
     "f32[5] seedAfterTalkChances@280;"
     "f32 stayHomeTimeMin@300;"
     "f32 stayHomeTimeMax@304;"
     "f32 damageHomeTime@308;"
     "i32 bankedTrigger@312;"
     "char[128] phrases.firstTalkPhrase@316;"
     "char[128] phrases.talkPhrases[0]@444;"
     "char[128] phrases.talkPhrases[1]@572;"
     "char[128] phrases.talkPhrases[2]@700;"
     "char[128] phrases.talkPhrases[3]@828;"
     "char[128] phrases.talkPhrases[4]@956;"
     "char[128] phrases.talkPhrases[5]@1084;"
     "char[128] phrases.talkPhrases[6]@1212;"
     "char[128] phrases.talkPhrases[7]@1340;"
     "char[128] phrases.talkPhrases[8]@1468;"
     "char[128] phrases.talkPhrases[9]@1596;"
     "char[128] phrases.talkPhrases[10]@1724;"
     "char[128] phrases.talkPhrases[11]@1852;"
     "char[128] phrases.talkPhrases[12]@1980;"
     "char[128] phrases.talkPhrases[13]@2108;"
     "char[128] phrases.talkPhrases[14]@2236;"
     "char[128] phrases.talkPhrases[15]@2364;"
     "char[128] phrases.talkPhrases[16]@2492;"
     "char[128] phrases.talkPhrases[17]@2620;"
     "char[128] phrases.talkPhrases[18]@2748;"
     "char[128] phrases.talkPhrases[19]@2876;"
     "char[128] phrases.talkPhrases[20]@3004;"
     "char[128] phrases.firstHitPhrase@3132;"
     "char[128] phrases.hitPhrases[0]@3260;"
     "char[128] phrases.hitPhrases[1]@3388;"
     "char[128] phrases.hitPhrases[2]@3516;"
     "char[128] phrases.hitPhrases[3]@3644;"
     "char[128] phrases.hitPhrases[4]@3772;"
     "char[128] phrases.hitPhrases[5]@3900;"
     "char[128] phrases.hitPhrases[6]@4028;"
     "char[128] phrases.hitPhrases[7]@4156;"
     "char[128] phrases.hitPhrases[8]@4284;"
     "char[128] phrases.hitPhrases[9]@4412;"
     "char[128] phrases.otherPhrase@4540;"
     "zero[4] unknown_123C@4668;"},
    {"entitySceneControlPinataSlotMachineParams_s", 576, 4,
     "runtime[8] base.__objParameters.objParamsAid@0;"
     "size base.__objParameters.size@8;"
     "char[64] base.__objParameters.tag@10;"
     "char[64] base.__objParameters.classId@74;"
     "zero[2] base.__objParameters.unknown_8A@138;"
     "runtime[4] base.__objParameters.scene@140;"
     "i32 base.__objParameters.idParams.useParams@144;"
     "i32 base.__objParameters.idParams.createdLocally@148;"
     "u16 base.__objParameters.idParams.id.id@152;"
     "u8 base.__objParameters.idParams.id.key@154;"
     "zero[1] base.__objParameters.idParams.id.unknown_03@155;"
     "u8 base.__objParameters.idParams.id.save@156;"
     "zero[1] base.__objParameters.idParams.id.unknown_05@157;"
     "zero[2] base.__objParameters.idParams.unknown_0E@158;"
     "u32 base.__objParameters.netSyncParams.properties@160;"
     "u32 base.__objParameters.netSyncParams.dirtyFlags@164;"
     "u32 base.__objParameters.netSyncParams.doProperties@168;"
     "f32 base.__objParameters.netSyncParams.updateDelayTimerDefault@172;"
     "f32 base.__objParameters.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] base.__objParameters.unknown_B4@180;"
     "u32 base.netsync@184;"
     "u32 base.disablePause@188;"
     "u32 base.disableNoControllerTest@192;"
     "hex[4] base.unknown_C4@196;"
     "u32 base.disableScreenSaver@200;"
     "zero[4] base.unknown_CC@204;"
     "f32[5] cameraSettings@208;"
     "i32 machineTag@228;"
     "f32 machinePos.x@232;"
     "f32 machinePos.y@236;"
     "f32 machinePos.z@240;"
     "f32 machineScale@244;"
     "f32 machineTurn@248;"
     "u32 machineSwitch@252;"
     "u32 machineColour@256;"
     "i32 lottieTag@260;"
     "f32 lottiePos.x@264;"
     "f32 lottiePos.y@268;"
     "f32 lottiePos.z@272;"
     "f32 lottieScale@276;"
     "f32 lottieTurn@280;"
     "char[128] speechAid@284;"
     "i32 propTag@412;"
     "f32 propPos.x@416;"
     "f32 propPos.y@420;"
     "f32 propPos.z@424;"
     "f32 propScale@428;"
     "f32 propTurn@432;"
     "i32 shop@436;"
     "f32 opens@440;"
     "f32 closes@444;"
     "char[128] musicAid@448;"},
    {"entitySceneControlPinataStatusBarParams_s", 464, 4,
     "runtime[8] base.__objParameters.objParamsAid@0;"
     "size base.__objParameters.size@8;"
     "char[64] base.__objParameters.tag@10;"
     "char[64] base.__objParameters.classId@74;"
     "zero[2] base.__objParameters.unknown_8A@138;"
     "runtime[4] base.__objParameters.scene@140;"
     "i32 base.__objParameters.idParams.useParams@144;"
     "i32 base.__objParameters.idParams.createdLocally@148;"
     "u16 base.__objParameters.idParams.id.id@152;"
     "u8 base.__objParameters.idParams.id.key@154;"
     "zero[1] base.__objParameters.idParams.id.unknown_03@155;"
     "u8 base.__objParameters.idParams.id.save@156;"
     "zero[1] base.__objParameters.idParams.id.unknown_05@157;"
     "zero[2] base.__objParameters.idParams.unknown_0E@158;"
     "u32 base.__objParameters.netSyncParams.properties@160;"
     "u32 base.__objParameters.netSyncParams.dirtyFlags@164;"
     "u32 base.__objParameters.netSyncParams.doProperties@168;"
     "f32 base.__objParameters.netSyncParams.updateDelayTimerDefault@172;"
     "f32 base.__objParameters.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] base.__objParameters.unknown_B4@180;"
     "u32 base.netsync@184;"
     "u32 base.disablePause@188;"
     "u32 base.disableNoControllerTest@192;"
     "zero[4] base.unknown_C4@196;"
     "u32 base.disableScreenSaver@200;"
     "zero[4] base.unknown_CC@204;"
     "char[256] text@208;"},
    {"entitySceneControlPinataTinkerParams_s", 984, 4,
     "runtime[8] base.__objParameters.objParamsAid@0;"
     "size base.__objParameters.size@8;"
     "char[64] base.__objParameters.tag@10;"
     "char[64] base.__objParameters.classId@74;"
     "zero[2] base.__objParameters.unknown_8A@138;"
     "runtime[4] base.__objParameters.scene@140;"
     "i32 base.__objParameters.idParams.useParams@144;"
     "i32 base.__objParameters.idParams.createdLocally@148;"
     "u16 base.__objParameters.idParams.id.id@152;"
     "u8 base.__objParameters.idParams.id.key@154;"
     "zero[1] base.__objParameters.idParams.id.unknown_03@155;"
     "u8 base.__objParameters.idParams.id.save@156;"
     "zero[1] base.__objParameters.idParams.id.unknown_05@157;"
     "zero[2] base.__objParameters.idParams.unknown_0E@158;"
     "u32 base.__objParameters.netSyncParams.properties@160;"
     "u32 base.__objParameters.netSyncParams.dirtyFlags@164;"
     "u32 base.__objParameters.netSyncParams.doProperties@168;"
     "f32 base.__objParameters.netSyncParams.updateDelayTimerDefault@172;"
     "f32 base.__objParameters.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] base.__objParameters.unknown_B4@180;"
     "u32 base.netsync@184;"
     "u32 base.disablePause@188;"
     "u32 base.disableNoControllerTest@192;"
     "zero[4] base.unknown_C4@196;"
     "u32 base.disableScreenSaver@200;"
     "zero[4] base.unknown_CC@204;"
     "f32 giveUpOnTinkerTime@208;"
     "char[128] hitPhrases[0].text@212;"
     "char[128] hitPhrases[1].text@340;"
     "char[128] hitPhrases[2].text@468;"
     "char[128] waterPhrases[0].text@596;"
     "char[128] waterPhrases[1].text@724;"
     "char[128] waterPhrases[2].text@852;"
     "zero[4] unknown_3D4@980;"},
    {"entitySceneControlPinataTitleGardenParams_s", 280, 4,
     "runtime[8] base.__objParameters.objParamsAid@0;"
     "size base.__objParameters.size@8;"
     "char[64] base.__objParameters.tag@10;"
     "char[64] base.__objParameters.classId@74;"
     "zero[2] base.__objParameters.unknown_8A@138;"
     "runtime[4] base.__objParameters.scene@140;"
     "i32 base.__objParameters.idParams.useParams@144;"
     "i32 base.__objParameters.idParams.createdLocally@148;"
     "u16 base.__objParameters.idParams.id.id@152;"
     "u8 base.__objParameters.idParams.id.key@154;"
     "zero[1] base.__objParameters.idParams.id.unknown_03@155;"
     "u8 base.__objParameters.idParams.id.save@156;"
     "zero[1] base.__objParameters.idParams.id.unknown_05@157;"
     "zero[2] base.__objParameters.idParams.unknown_0E@158;"
     "u32 base.__objParameters.netSyncParams.properties@160;"
     "u32 base.__objParameters.netSyncParams.dirtyFlags@164;"
     "u32 base.__objParameters.netSyncParams.doProperties@168;"
     "f32 base.__objParameters.netSyncParams.updateDelayTimerDefault@172;"
     "f32 base.__objParameters.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] base.__objParameters.unknown_B4@180;"
     "u32 base.netsync@184;"
     "u32 base.disablePause@188;"
     "u32 base.disableNoControllerTest@192;"
     "zero[4] base.unknown_C4@196;"
     "u32 base.disableScreenSaver@200;"
     "zero[4] base.unknown_CC@204;"
     "f32 tuning.leave.low@208;"
     "f32 tuning.leave.high@212;"
     "f32 tuning.cursor.low@216;"
     "f32 tuning.cursor.high@220;"
     "f32 tuning.cursorDelay@224;"
     "f32 tuning.wave.low@228;"
     "f32 tuning.wave.high@232;"
     "f32 tuning.climb.low@236;"
     "f32 tuning.climb.high@240;"
     "f32 tuning.perch.low@244;"
     "f32 tuning.perch.high@248;"
     "f32 tuning.spawnPos.x@252;"
     "f32 tuning.spawnPos.y@256;"
     "f32 tuning.spawnPos.z@260;"
     "f32[3] spawnAnglesDegrees@264;"
     "f32 spawnScale@276;"},
    {"entitySceneControlPinataWeatherControllerParams_s", 864, 4,
     "runtime[8] base.__objParameters.objParamsAid@0;"
     "size base.__objParameters.size@8;"
     "char[64] base.__objParameters.tag@10;"
     "char[64] base.__objParameters.classId@74;"
     "zero[2] base.__objParameters.unknown_8A@138;"
     "runtime[4] base.__objParameters.scene@140;"
     "i32 base.__objParameters.idParams.useParams@144;"
     "i32 base.__objParameters.idParams.createdLocally@148;"
     "u16 base.__objParameters.idParams.id.id@152;"
     "u8 base.__objParameters.idParams.id.key@154;"
     "zero[1] base.__objParameters.idParams.id.unknown_03@155;"
     "u8 base.__objParameters.idParams.id.save@156;"
     "zero[1] base.__objParameters.idParams.id.unknown_05@157;"
     "zero[2] base.__objParameters.idParams.unknown_0E@158;"
     "u32 base.__objParameters.netSyncParams.properties@160;"
     "u32 base.__objParameters.netSyncParams.dirtyFlags@164;"
     "u32 base.__objParameters.netSyncParams.doProperties@168;"
     "f32 base.__objParameters.netSyncParams.updateDelayTimerDefault@172;"
     "f32 base.__objParameters.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] base.__objParameters.unknown_B4@180;"
     "u32 base.netsync@184;"
     "u32 base.disablePause@188;"
     "u32 base.disableNoControllerTest@192;"
     "zero[4] base.unknown_C4@196;"
     "u32 base.disableScreenSaver@200;"
     "zero[4] base.unknown_CC@204;"
     "u16 state[0].probability@208;"
     "u8 state[0].minDuration@210;"
     "u8 state[0].maxDuration@211;"
     "u16 state[0].setting[0].probability@212;"
     "u8 state[0].setting[0].minDuration@214;"
     "u8 state[0].setting[0].maxDuration@215;"
     "f32 state[0].setting[0].cloudCoverage@216;"
     "f32 state[0].setting[0].precipitationLevel@220;"
     "f32 state[0].setting[0].fogginess@224;"
     "f32 state[0].setting[0].minWindSpeed@228;"
     "f32 state[0].setting[0].maxWindSpeed@232;"
     "f32 state[0].setting[0].mainWindDirection@236;"
     "f32 state[0].setting[0].varyWindDirection@240;"
     "u16 state[0].setting[1].probability@244;"
     "u8 state[0].setting[1].minDuration@246;"
     "u8 state[0].setting[1].maxDuration@247;"
     "f32 state[0].setting[1].cloudCoverage@248;"
     "f32 state[0].setting[1].precipitationLevel@252;"
     "f32 state[0].setting[1].fogginess@256;"
     "f32 state[0].setting[1].minWindSpeed@260;"
     "f32 state[0].setting[1].maxWindSpeed@264;"
     "f32 state[0].setting[1].mainWindDirection@268;"
     "f32 state[0].setting[1].varyWindDirection@272;"
     "u16 state[0].setting[2].probability@276;"
     "u8 state[0].setting[2].minDuration@278;"
     "u8 state[0].setting[2].maxDuration@279;"
     "f32 state[0].setting[2].cloudCoverage@280;"
     "f32 state[0].setting[2].precipitationLevel@284;"
     "f32 state[0].setting[2].fogginess@288;"
     "f32 state[0].setting[2].minWindSpeed@292;"
     "f32 state[0].setting[2].maxWindSpeed@296;"
     "f32 state[0].setting[2].mainWindDirection@300;"
     "f32 state[0].setting[2].varyWindDirection@304;"
     "u16 state[0].setting[3].probability@308;"
     "u8 state[0].setting[3].minDuration@310;"
     "u8 state[0].setting[3].maxDuration@311;"
     "f32 state[0].setting[3].cloudCoverage@312;"
     "f32 state[0].setting[3].precipitationLevel@316;"
     "f32 state[0].setting[3].fogginess@320;"
     "f32 state[0].setting[3].minWindSpeed@324;"
     "f32 state[0].setting[3].maxWindSpeed@328;"
     "f32 state[0].setting[3].mainWindDirection@332;"
     "f32 state[0].setting[3].varyWindDirection@336;"
     "u16 state[1].probability@340;"
     "u8 state[1].minDuration@342;"
     "u8 state[1].maxDuration@343;"
     "u16 state[1].setting[0].probability@344;"
     "u8 state[1].setting[0].minDuration@346;"
     "u8 state[1].setting[0].maxDuration@347;"
     "f32 state[1].setting[0].cloudCoverage@348;"
     "f32 state[1].setting[0].precipitationLevel@352;"
     "f32 state[1].setting[0].fogginess@356;"
     "f32 state[1].setting[0].minWindSpeed@360;"
     "f32 state[1].setting[0].maxWindSpeed@364;"
     "f32 state[1].setting[0].mainWindDirection@368;"
     "f32 state[1].setting[0].varyWindDirection@372;"
     "u16 state[1].setting[1].probability@376;"
     "u8 state[1].setting[1].minDuration@378;"
     "u8 state[1].setting[1].maxDuration@379;"
     "f32 state[1].setting[1].cloudCoverage@380;"
     "f32 state[1].setting[1].precipitationLevel@384;"
     "f32 state[1].setting[1].fogginess@388;"
     "f32 state[1].setting[1].minWindSpeed@392;"
     "f32 state[1].setting[1].maxWindSpeed@396;"
     "f32 state[1].setting[1].mainWindDirection@400;"
     "f32 state[1].setting[1].varyWindDirection@404;"
     "u16 state[1].setting[2].probability@408;"
     "u8 state[1].setting[2].minDuration@410;"
     "u8 state[1].setting[2].maxDuration@411;"
     "f32 state[1].setting[2].cloudCoverage@412;"
     "f32 state[1].setting[2].precipitationLevel@416;"
     "f32 state[1].setting[2].fogginess@420;"
     "f32 state[1].setting[2].minWindSpeed@424;"
     "f32 state[1].setting[2].maxWindSpeed@428;"
     "f32 state[1].setting[2].mainWindDirection@432;"
     "f32 state[1].setting[2].varyWindDirection@436;"
     "u16 state[1].setting[3].probability@440;"
     "u8 state[1].setting[3].minDuration@442;"
     "u8 state[1].setting[3].maxDuration@443;"
     "f32 state[1].setting[3].cloudCoverage@444;"
     "f32 state[1].setting[3].precipitationLevel@448;"
     "f32 state[1].setting[3].fogginess@452;"
     "f32 state[1].setting[3].minWindSpeed@456;"
     "f32 state[1].setting[3].maxWindSpeed@460;"
     "f32 state[1].setting[3].mainWindDirection@464;"
     "f32 state[1].setting[3].varyWindDirection@468;"
     "u16 state[2].probability@472;"
     "u8 state[2].minDuration@474;"
     "u8 state[2].maxDuration@475;"
     "u16 state[2].setting[0].probability@476;"
     "u8 state[2].setting[0].minDuration@478;"
     "u8 state[2].setting[0].maxDuration@479;"
     "f32 state[2].setting[0].cloudCoverage@480;"
     "f32 state[2].setting[0].precipitationLevel@484;"
     "f32 state[2].setting[0].fogginess@488;"
     "f32 state[2].setting[0].minWindSpeed@492;"
     "f32 state[2].setting[0].maxWindSpeed@496;"
     "f32 state[2].setting[0].mainWindDirection@500;"
     "f32 state[2].setting[0].varyWindDirection@504;"
     "u16 state[2].setting[1].probability@508;"
     "u8 state[2].setting[1].minDuration@510;"
     "u8 state[2].setting[1].maxDuration@511;"
     "f32 state[2].setting[1].cloudCoverage@512;"
     "f32 state[2].setting[1].precipitationLevel@516;"
     "f32 state[2].setting[1].fogginess@520;"
     "f32 state[2].setting[1].minWindSpeed@524;"
     "f32 state[2].setting[1].maxWindSpeed@528;"
     "f32 state[2].setting[1].mainWindDirection@532;"
     "f32 state[2].setting[1].varyWindDirection@536;"
     "u16 state[2].setting[2].probability@540;"
     "u8 state[2].setting[2].minDuration@542;"
     "u8 state[2].setting[2].maxDuration@543;"
     "f32 state[2].setting[2].cloudCoverage@544;"
     "f32 state[2].setting[2].precipitationLevel@548;"
     "f32 state[2].setting[2].fogginess@552;"
     "f32 state[2].setting[2].minWindSpeed@556;"
     "f32 state[2].setting[2].maxWindSpeed@560;"
     "f32 state[2].setting[2].mainWindDirection@564;"
     "f32 state[2].setting[2].varyWindDirection@568;"
     "u16 state[2].setting[3].probability@572;"
     "u8 state[2].setting[3].minDuration@574;"
     "u8 state[2].setting[3].maxDuration@575;"
     "f32 state[2].setting[3].cloudCoverage@576;"
     "f32 state[2].setting[3].precipitationLevel@580;"
     "f32 state[2].setting[3].fogginess@584;"
     "f32 state[2].setting[3].minWindSpeed@588;"
     "f32 state[2].setting[3].maxWindSpeed@592;"
     "f32 state[2].setting[3].mainWindDirection@596;"
     "f32 state[2].setting[3].varyWindDirection@600;"
     "u16 state[3].probability@604;"
     "u8 state[3].minDuration@606;"
     "u8 state[3].maxDuration@607;"
     "u16 state[3].setting[0].probability@608;"
     "u8 state[3].setting[0].minDuration@610;"
     "u8 state[3].setting[0].maxDuration@611;"
     "f32 state[3].setting[0].cloudCoverage@612;"
     "f32 state[3].setting[0].precipitationLevel@616;"
     "f32 state[3].setting[0].fogginess@620;"
     "f32 state[3].setting[0].minWindSpeed@624;"
     "f32 state[3].setting[0].maxWindSpeed@628;"
     "f32 state[3].setting[0].mainWindDirection@632;"
     "f32 state[3].setting[0].varyWindDirection@636;"
     "u16 state[3].setting[1].probability@640;"
     "u8 state[3].setting[1].minDuration@642;"
     "u8 state[3].setting[1].maxDuration@643;"
     "f32 state[3].setting[1].cloudCoverage@644;"
     "f32 state[3].setting[1].precipitationLevel@648;"
     "f32 state[3].setting[1].fogginess@652;"
     "f32 state[3].setting[1].minWindSpeed@656;"
     "f32 state[3].setting[1].maxWindSpeed@660;"
     "f32 state[3].setting[1].mainWindDirection@664;"
     "f32 state[3].setting[1].varyWindDirection@668;"
     "u16 state[3].setting[2].probability@672;"
     "u8 state[3].setting[2].minDuration@674;"
     "u8 state[3].setting[2].maxDuration@675;"
     "f32 state[3].setting[2].cloudCoverage@676;"
     "f32 state[3].setting[2].precipitationLevel@680;"
     "f32 state[3].setting[2].fogginess@684;"
     "f32 state[3].setting[2].minWindSpeed@688;"
     "f32 state[3].setting[2].maxWindSpeed@692;"
     "f32 state[3].setting[2].mainWindDirection@696;"
     "f32 state[3].setting[2].varyWindDirection@700;"
     "u16 state[3].setting[3].probability@704;"
     "u8 state[3].setting[3].minDuration@706;"
     "u8 state[3].setting[3].maxDuration@707;"
     "f32 state[3].setting[3].cloudCoverage@708;"
     "f32 state[3].setting[3].precipitationLevel@712;"
     "f32 state[3].setting[3].fogginess@716;"
     "f32 state[3].setting[3].minWindSpeed@720;"
     "f32 state[3].setting[3].maxWindSpeed@724;"
     "f32 state[3].setting[3].mainWindDirection@728;"
     "f32 state[3].setting[3].varyWindDirection@732;"
     "char[128] rainbowTextureAid@736;"},
    {"entitySceneControlUIParams_s", 344, 4,
     "runtime[8] base.__objParameters.objParamsAid@0;"
     "size base.__objParameters.size@8;"
     "char[64] base.__objParameters.tag@10;"
     "char[64] base.__objParameters.classId@74;"
     "zero[2] base.__objParameters.unknown_8A@138;"
     "runtime[4] base.__objParameters.scene@140;"
     "i32 base.__objParameters.idParams.useParams@144;"
     "i32 base.__objParameters.idParams.createdLocally@148;"
     "u16 base.__objParameters.idParams.id.id@152;"
     "u8 base.__objParameters.idParams.id.key@154;"
     "zero[1] base.__objParameters.idParams.id.unknown_03@155;"
     "u8 base.__objParameters.idParams.id.save@156;"
     "zero[1] base.__objParameters.idParams.id.unknown_05@157;"
     "zero[2] base.__objParameters.idParams.unknown_0E@158;"
     "u32 base.__objParameters.netSyncParams.properties@160;"
     "u32 base.__objParameters.netSyncParams.dirtyFlags@164;"
     "u32 base.__objParameters.netSyncParams.doProperties@168;"
     "f32 base.__objParameters.netSyncParams.updateDelayTimerDefault@172;"
     "f32 base.__objParameters.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] base.__objParameters.unknown_B4@180;"
     "u32 base.netsync@184;"
     "u32 base.disablePause@188;"
     "u32 base.disableNoControllerTest@192;"
     "hex[4] base.unknown_C4@196;"
     "u32 base.disableScreenSaver@200;"
     "zero[4] base.unknown_CC@204;"
     "char[128] uiAid@208;"
     "u32 useCamera@336;"
     "u32 useDefaultControl@340;"},
    {"entityStatePinataAnim2StandParams_s", 336, 4,
     "runtime[8] state.params.objParamsAid@0;"
     "size state.params.size@8;"
     "char[64] state.params.tag@10;"
     "char[64] state.params.classId@74;"
     "zero[2] state.params.unknown_8A@138;"
     "runtime[4] state.params.scene@140;"
     "i32 state.params.idParams.useParams@144;"
     "i32 state.params.idParams.createdLocally@148;"
     "u16 state.params.idParams.id.id@152;"
     "u8 state.params.idParams.id.key@154;"
     "zero[1] state.params.idParams.id.unknown_03@155;"
     "u8 state.params.idParams.id.save@156;"
     "zero[1] state.params.idParams.id.unknown_05@157;"
     "zero[2] state.params.idParams.unknown_0E@158;"
     "u32 state.params.netSyncParams.properties@160;"
     "u32 state.params.netSyncParams.dirtyFlags@164;"
     "u32 state.params.netSyncParams.doProperties@168;"
     "f32 state.params.netSyncParams.updateDelayTimerDefault@172;"
     "f32 state.params.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] state.params.unknown_B4@180;"
     "u32 state.netSyncCharacteristics@184;"
     "u32 state.netSyncUnknown_BC@188;"
     "runtime[4] state.body@192;"
     "zero[4] state.unknown_C4@196;"
     "char[32] animLabel@200;"
     "f32 loopTime@232;"
     "u32 useLoopTime@236;"
     "u32 noDeflection@240;"
     "u32 canMove@244;"
     "u32 canBeSquashed@248;"
     "i32 waitForButton@252;"
     "u32 waitForEnd@256;"
     "char[64] transitionDb.data@260;"
     "u32 standTransition.buttonState@324;"
     "u32 standQuickTransition.buttonState@328;"
     "u32 squashTransition.buttonState@332;"},
    {"entityStatePinataConcentrateParams_s", 320, 4,
     "runtime[8] state.params.objParamsAid@0;"
     "size state.params.size@8;"
     "char[64] state.params.tag@10;"
     "char[64] state.params.classId@74;"
     "zero[2] state.params.unknown_8A@138;"
     "runtime[4] state.params.scene@140;"
     "i32 state.params.idParams.useParams@144;"
     "i32 state.params.idParams.createdLocally@148;"
     "u16 state.params.idParams.id.id@152;"
     "u8 state.params.idParams.id.key@154;"
     "zero[1] state.params.idParams.id.unknown_03@155;"
     "u8 state.params.idParams.id.save@156;"
     "zero[1] state.params.idParams.id.unknown_05@157;"
     "zero[2] state.params.idParams.unknown_0E@158;"
     "u32 state.params.netSyncParams.properties@160;"
     "u32 state.params.netSyncParams.dirtyFlags@164;"
     "u32 state.params.netSyncParams.doProperties@168;"
     "f32 state.params.netSyncParams.updateDelayTimerDefault@172;"
     "f32 state.params.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] state.params.unknown_B4@180;"
     "u32 state.netSyncCharacteristics@184;"
     "u32 state.netSyncUnknown_BC@188;"
     "runtime[4] state.body@192;"
     "zero[4] state.unknown_C4@196;"
     "char[32] animLabel@200;"
     "f32 loopTime@232;"
     "u32 useLoopTime@236;"
     "i32 waitForButton@240;"
     "u32 waitForEnd@244;"
     "char[64] transitionDb.data@248;"
     "u32 standTransition.buttonState@312;"
     "hex[4] unknown_13C@316;"},
    {"entityStatePinataExplodeParams_s", 464, 4,
     "runtime[8] state.params.objParamsAid@0;"
     "size state.params.size@8;"
     "char[64] state.params.tag@10;"
     "char[64] state.params.classId@74;"
     "zero[2] state.params.unknown_8A@138;"
     "runtime[4] state.params.scene@140;"
     "i32 state.params.idParams.useParams@144;"
     "i32 state.params.idParams.createdLocally@148;"
     "u16 state.params.idParams.id.id@152;"
     "u8 state.params.idParams.id.key@154;"
     "zero[1] state.params.idParams.id.unknown_03@155;"
     "u8 state.params.idParams.id.save@156;"
     "zero[1] state.params.idParams.id.unknown_05@157;"
     "zero[2] state.params.idParams.unknown_0E@158;"
     "u32 state.params.netSyncParams.properties@160;"
     "u32 state.params.netSyncParams.dirtyFlags@164;"
     "u32 state.params.netSyncParams.doProperties@168;"
     "f32 state.params.netSyncParams.updateDelayTimerDefault@172;"
     "f32 state.params.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] state.params.unknown_B4@180;"
     "u32 state.netSyncCharacteristics@184;"
     "u32 state.netSyncUnknown_BC@188;"
     "runtime[4] state.body@192;"
     "zero[4] state.unknown_C4@196;"
     "hex[8] unknown_C8@200;"
     "char[128] reformShaftTexture@208;"
     "char[128] reformParticleTexture@336;"},
    {"entityStatePinataFightParams_s", 336, 4,
     "runtime[8] state.params.objParamsAid@0;"
     "size state.params.size@8;"
     "char[64] state.params.tag@10;"
     "char[64] state.params.classId@74;"
     "zero[2] state.params.unknown_8A@138;"
     "runtime[4] state.params.scene@140;"
     "i32 state.params.idParams.useParams@144;"
     "i32 state.params.idParams.createdLocally@148;"
     "u16 state.params.idParams.id.id@152;"
     "u8 state.params.idParams.id.key@154;"
     "zero[1] state.params.idParams.id.unknown_03@155;"
     "u8 state.params.idParams.id.save@156;"
     "zero[1] state.params.idParams.id.unknown_05@157;"
     "zero[2] state.params.idParams.unknown_0E@158;"
     "u32 state.params.netSyncParams.properties@160;"
     "u32 state.params.netSyncParams.dirtyFlags@164;"
     "u32 state.params.netSyncParams.doProperties@168;"
     "f32 state.params.netSyncParams.updateDelayTimerDefault@172;"
     "f32 state.params.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] state.params.unknown_B4@180;"
     "u32 state.netSyncCharacteristics@184;"
     "u32 state.netSyncUnknown_BC@188;"
     "runtime[4] state.body@192;"
     "zero[4] state.unknown_C4@196;"
     "u32 standTransition.buttonState@200;"
     "char[128] electricTexture@204;"
     "zero[4] unknown_14C@332;"},
    {"entityStatePinataFlyIntoParams_s", 240, 4,
     "runtime[8] state.params.objParamsAid@0;"
     "size state.params.size@8;"
     "char[64] state.params.tag@10;"
     "char[64] state.params.classId@74;"
     "zero[2] state.params.unknown_8A@138;"
     "runtime[4] state.params.scene@140;"
     "i32 state.params.idParams.useParams@144;"
     "i32 state.params.idParams.createdLocally@148;"
     "u16 state.params.idParams.id.id@152;"
     "u8 state.params.idParams.id.key@154;"
     "zero[1] state.params.idParams.id.unknown_03@155;"
     "u8 state.params.idParams.id.save@156;"
     "zero[1] state.params.idParams.id.unknown_05@157;"
     "zero[2] state.params.idParams.unknown_0E@158;"
     "u32 state.params.netSyncParams.properties@160;"
     "u32 state.params.netSyncParams.dirtyFlags@164;"
     "u32 state.params.netSyncParams.doProperties@168;"
     "f32 state.params.netSyncParams.updateDelayTimerDefault@172;"
     "f32 state.params.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] state.params.unknown_B4@180;"
     "u32 state.netSyncCharacteristics@184;"
     "u32 state.netSyncUnknown_BC@188;"
     "runtime[4] state.body@192;"
     "zero[4] state.unknown_C4@196;"
     "char[32] animLabel@200;"
     "u32 standTransition.buttonState@232;"
     "zero[4] unknown_EC@236;"},
    {"entityStatePinataFlyParams_s", 304, 4,
     "runtime[8] state.params.objParamsAid@0;"
     "size state.params.size@8;"
     "char[64] state.params.tag@10;"
     "char[64] state.params.classId@74;"
     "zero[2] state.params.unknown_8A@138;"
     "runtime[4] state.params.scene@140;"
     "i32 state.params.idParams.useParams@144;"
     "i32 state.params.idParams.createdLocally@148;"
     "u16 state.params.idParams.id.id@152;"
     "u8 state.params.idParams.id.key@154;"
     "zero[1] state.params.idParams.id.unknown_03@155;"
     "u8 state.params.idParams.id.save@156;"
     "zero[1] state.params.idParams.id.unknown_05@157;"
     "zero[2] state.params.idParams.unknown_0E@158;"
     "u32 state.params.netSyncParams.properties@160;"
     "u32 state.params.netSyncParams.dirtyFlags@164;"
     "u32 state.params.netSyncParams.doProperties@168;"
     "f32 state.params.netSyncParams.updateDelayTimerDefault@172;"
     "f32 state.params.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] state.params.unknown_B4@180;"
     "u32 state.netSyncCharacteristics@184;"
     "u32 state.netSyncUnknown_BC@188;"
     "runtime[4] state.body@192;"
     "zero[4] state.unknown_C4@196;"
     "char[32] animLabels[0]@200;"
     "char[32] animLabels[1]@232;"
     "char[32] animLabels[2]@264;"
     "u32 standTransition.buttonState@296;"
     "u32 standQuickTransition.buttonState@300;"},
    {"entityStatePinataGiveDrugsParams_s", 208, 4,
     "runtime[8] state.params.objParamsAid@0;"
     "size state.params.size@8;"
     "char[64] state.params.tag@10;"
     "char[64] state.params.classId@74;"
     "zero[2] state.params.unknown_8A@138;"
     "runtime[4] state.params.scene@140;"
     "i32 state.params.idParams.useParams@144;"
     "i32 state.params.idParams.createdLocally@148;"
     "u16 state.params.idParams.id.id@152;"
     "u8 state.params.idParams.id.key@154;"
     "zero[1] state.params.idParams.id.unknown_03@155;"
     "u8 state.params.idParams.id.save@156;"
     "zero[1] state.params.idParams.id.unknown_05@157;"
     "zero[2] state.params.idParams.unknown_0E@158;"
     "u32 state.params.netSyncParams.properties@160;"
     "u32 state.params.netSyncParams.dirtyFlags@164;"
     "u32 state.params.netSyncParams.doProperties@168;"
     "f32 state.params.netSyncParams.updateDelayTimerDefault@172;"
     "f32 state.params.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] state.params.unknown_B4@180;"
     "u32 state.netSyncCharacteristics@184;"
     "u32 state.netSyncUnknown_BC@188;"
     "runtime[4] state.body@192;"
     "zero[4] state.unknown_C4@196;"
     "u32 standTransition.buttonState@200;"
     "u32 standQuickTransition.buttonState@204;"},
    {"entityStatePinataGroomParams_s", 368, 4,
     "runtime[8] anim2Stand.state.params.objParamsAid@0;"
     "size anim2Stand.state.params.size@8;"
     "char[64] anim2Stand.state.params.tag@10;"
     "char[64] anim2Stand.state.params.classId@74;"
     "zero[2] anim2Stand.state.params.unknown_8A@138;"
     "runtime[4] anim2Stand.state.params.scene@140;"
     "i32 anim2Stand.state.params.idParams.useParams@144;"
     "i32 anim2Stand.state.params.idParams.createdLocally@148;"
     "u16 anim2Stand.state.params.idParams.id.id@152;"
     "u8 anim2Stand.state.params.idParams.id.key@154;"
     "zero[1] anim2Stand.state.params.idParams.id.unknown_03@155;"
     "u8 anim2Stand.state.params.idParams.id.save@156;"
     "zero[1] anim2Stand.state.params.idParams.id.unknown_05@157;"
     "zero[2] anim2Stand.state.params.idParams.unknown_0E@158;"
     "u32 anim2Stand.state.params.netSyncParams.properties@160;"
     "u32 anim2Stand.state.params.netSyncParams.dirtyFlags@164;"
     "u32 anim2Stand.state.params.netSyncParams.doProperties@168;"
     "f32 anim2Stand.state.params.netSyncParams.updateDelayTimerDefault@172;"
     "f32 anim2Stand.state.params.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] anim2Stand.state.params.unknown_B4@180;"
     "u32 anim2Stand.state.netSyncCharacteristics@184;"
     "u32 anim2Stand.state.netSyncUnknown_BC@188;"
     "runtime[4] anim2Stand.state.body@192;"
     "zero[4] anim2Stand.state.unknown_C4@196;"
     "char[32] anim2Stand.animLabel@200;"
     "f32 anim2Stand.loopTime@232;"
     "u32 anim2Stand.useLoopTime@236;"
     "u32 anim2Stand.noDeflection@240;"
     "u32 anim2Stand.canMove@244;"
     "u32 anim2Stand.canBeSquashed@248;"
     "i32 anim2Stand.waitForButton@252;"
     "u32 anim2Stand.waitForEnd@256;"
     "char[64] anim2Stand.transitionDb.data@260;"
     "u32 anim2Stand.standTransition.buttonState@324;"
     "u32 anim2Stand.standQuickTransition.buttonState@328;"
     "u32 anim2Stand.squashTransition.buttonState@332;"
     "char[32] altAnimLabel@336;"},
    {"entityStatePinataHelpParams_s", 536, 4,
     "runtime[8] state.params.objParamsAid@0;"
     "size state.params.size@8;"
     "char[64] state.params.tag@10;"
     "char[64] state.params.classId@74;"
     "zero[2] state.params.unknown_8A@138;"
     "runtime[4] state.params.scene@140;"
     "i32 state.params.idParams.useParams@144;"
     "i32 state.params.idParams.createdLocally@148;"
     "u16 state.params.idParams.id.id@152;"
     "u8 state.params.idParams.id.key@154;"
     "zero[1] state.params.idParams.id.unknown_03@155;"
     "u8 state.params.idParams.id.save@156;"
     "zero[1] state.params.idParams.id.unknown_05@157;"
     "zero[2] state.params.idParams.unknown_0E@158;"
     "u32 state.params.netSyncParams.properties@160;"
     "u32 state.params.netSyncParams.dirtyFlags@164;"
     "u32 state.params.netSyncParams.doProperties@168;"
     "f32 state.params.netSyncParams.updateDelayTimerDefault@172;"
     "f32 state.params.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] state.params.unknown_B4@180;"
     "u32 state.netSyncCharacteristics@184;"
     "u32 state.netSyncUnknown_BC@188;"
     "runtime[4] state.body@192;"
     "zero[4] state.unknown_C4@196;"
     "u32 standTransition.buttonState@200;"
     "u32 standQuickTransition.buttonState@204;"
     "char[64] intoAnimLabel@208;"
     "f32 middleAnimations.repeat@272;"
     "char[64] middleAnimations.middleAnim1Label@276;"
     "char[64] middleAnimations.middleAnim2Label@340;"
     "char[64] middleAnimations.middleAnim3Label@404;"
     "char[64] outofAnimLabel@468;"
     "zero[4] unknown_214@532;"},
    {"entityStatePinataHiddenParams_s", 264, 4,
     "runtime[8] state.params.objParamsAid@0;"
     "size state.params.size@8;"
     "char[64] state.params.tag@10;"
     "char[64] state.params.classId@74;"
     "zero[2] state.params.unknown_8A@138;"
     "runtime[4] state.params.scene@140;"
     "i32 state.params.idParams.useParams@144;"
     "i32 state.params.idParams.createdLocally@148;"
     "u16 state.params.idParams.id.id@152;"
     "u8 state.params.idParams.id.key@154;"
     "zero[1] state.params.idParams.id.unknown_03@155;"
     "u8 state.params.idParams.id.save@156;"
     "zero[1] state.params.idParams.id.unknown_05@157;"
     "zero[2] state.params.idParams.unknown_0E@158;"
     "u32 state.params.netSyncParams.properties@160;"
     "u32 state.params.netSyncParams.dirtyFlags@164;"
     "u32 state.params.netSyncParams.doProperties@168;"
     "f32 state.params.netSyncParams.updateDelayTimerDefault@172;"
     "f32 state.params.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] state.params.unknown_B4@180;"
     "u32 state.netSyncCharacteristics@184;"
     "u32 state.netSyncUnknown_BC@188;"
     "runtime[4] state.body@192;"
     "zero[4] state.unknown_C4@196;"
     "u32 hideTransition@200;"
     "char[32] unknown_CC@204;"
     "u32 buttons.stand.buttonState@236;"
     "f32 buttons.stand.stickTolerance@240;"
     "f32 buttons.stand.speedTolerance@244;"
     "u32 buttons.seek.buttonState@248;"
     "f32 buttons.seek.stickTolerance@252;"
     "hex[8] unknown_100@256;"},
    {"entityStatePinataHumanRocketParams_s", 232, 4,
     "runtime[8] state.params.objParamsAid@0;"
     "size state.params.size@8;"
     "char[64] state.params.tag@10;"
     "char[64] state.params.classId@74;"
     "zero[2] state.params.unknown_8A@138;"
     "runtime[4] state.params.scene@140;"
     "i32 state.params.idParams.useParams@144;"
     "i32 state.params.idParams.createdLocally@148;"
     "u16 state.params.idParams.id.id@152;"
     "u8 state.params.idParams.id.key@154;"
     "zero[1] state.params.idParams.id.unknown_03@155;"
     "u8 state.params.idParams.id.save@156;"
     "zero[1] state.params.idParams.id.unknown_05@157;"
     "zero[2] state.params.idParams.unknown_0E@158;"
     "u32 state.params.netSyncParams.properties@160;"
     "u32 state.params.netSyncParams.dirtyFlags@164;"
     "u32 state.params.netSyncParams.doProperties@168;"
     "f32 state.params.netSyncParams.updateDelayTimerDefault@172;"
     "f32 state.params.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] state.params.unknown_B4@180;"
     "u32 state.netSyncCharacteristics@184;"
     "u32 state.netSyncUnknown_BC@188;"
     "runtime[4] state.body@192;"
     "zero[4] state.unknown_C4@196;"
     "char[32] unknown_C8@200;"},
    {"entityStatePinataImpactParams_s", 368, 4,
     "runtime[8] state.params.objParamsAid@0;"
     "size state.params.size@8;"
     "char[64] state.params.tag@10;"
     "char[64] state.params.classId@74;"
     "zero[2] state.params.unknown_8A@138;"
     "runtime[4] state.params.scene@140;"
     "i32 state.params.idParams.useParams@144;"
     "i32 state.params.idParams.createdLocally@148;"
     "u16 state.params.idParams.id.id@152;"
     "u8 state.params.idParams.id.key@154;"
     "zero[1] state.params.idParams.id.unknown_03@155;"
     "u8 state.params.idParams.id.save@156;"
     "zero[1] state.params.idParams.id.unknown_05@157;"
     "zero[2] state.params.idParams.unknown_0E@158;"
     "u32 state.params.netSyncParams.properties@160;"
     "u32 state.params.netSyncParams.dirtyFlags@164;"
     "u32 state.params.netSyncParams.doProperties@168;"
     "f32 state.params.netSyncParams.updateDelayTimerDefault@172;"
     "f32 state.params.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] state.params.unknown_B4@180;"
     "u32 state.netSyncCharacteristics@184;"
     "u32 state.netSyncUnknown_BC@188;"
     "runtime[4] state.body@192;"
     "zero[4] state.unknown_C4@196;"
     "u32 own.standTransition.buttonState@200;"
     "f32 own.standTransition.stickTolerance@204;"
     "f32 own.standTransition.speedTolerance@208;"
     "f32[3] own.scaleYControlPoints@212;"
     "char[128] own.dustFXAid@224;"
     "i32 own.numEmitters@352;"
     "f32 durationMin@356;"
     "f32 durationMax@360;"
     "zero[4] unknown_16C@364;"},
    {"entityStatePinataParalysedParams_s", 208, 4,
     "runtime[8] state.params.objParamsAid@0;"
     "size state.params.size@8;"
     "char[64] state.params.tag@10;"
     "char[64] state.params.classId@74;"
     "zero[2] state.params.unknown_8A@138;"
     "runtime[4] state.params.scene@140;"
     "i32 state.params.idParams.useParams@144;"
     "i32 state.params.idParams.createdLocally@148;"
     "u16 state.params.idParams.id.id@152;"
     "u8 state.params.idParams.id.key@154;"
     "zero[1] state.params.idParams.id.unknown_03@155;"
     "u8 state.params.idParams.id.save@156;"
     "zero[1] state.params.idParams.id.unknown_05@157;"
     "zero[2] state.params.idParams.unknown_0E@158;"
     "u32 state.params.netSyncParams.properties@160;"
     "u32 state.params.netSyncParams.dirtyFlags@164;"
     "u32 state.params.netSyncParams.doProperties@168;"
     "f32 state.params.netSyncParams.updateDelayTimerDefault@172;"
     "f32 state.params.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] state.params.unknown_B4@180;"
     "u32 state.netSyncCharacteristics@184;"
     "u32 state.netSyncUnknown_BC@188;"
     "runtime[4] state.body@192;"
     "zero[4] state.unknown_C4@196;"
     "i32 ownParams.duration@200;"
     "i32 ownParams.swimTransition.location@204;"},
    {"entityStatePinataPathParams_s", 408, 4,
     "runtime[8] state.params.objParamsAid@0;"
     "size state.params.size@8;"
     "char[64] state.params.tag@10;"
     "char[64] state.params.classId@74;"
     "zero[2] state.params.unknown_8A@138;"
     "runtime[4] state.params.scene@140;"
     "i32 state.params.idParams.useParams@144;"
     "i32 state.params.idParams.createdLocally@148;"
     "u16 state.params.idParams.id.id@152;"
     "u8 state.params.idParams.id.key@154;"
     "zero[1] state.params.idParams.id.unknown_03@155;"
     "u8 state.params.idParams.id.save@156;"
     "zero[1] state.params.idParams.id.unknown_05@157;"
     "zero[2] state.params.idParams.unknown_0E@158;"
     "u32 state.params.netSyncParams.properties@160;"
     "u32 state.params.netSyncParams.dirtyFlags@164;"
     "u32 state.params.netSyncParams.doProperties@168;"
     "f32 state.params.netSyncParams.updateDelayTimerDefault@172;"
     "f32 state.params.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] state.params.unknown_B4@180;"
     "u32 state.netSyncCharacteristics@184;"
     "u32 state.netSyncUnknown_BC@188;"
     "runtime[4] state.body@192;"
     "zero[4] state.unknown_C4@196;"
     "char[32] walkAnim@200;"
     "char[32] tiptoeAnim@232;"
     "char[32] runAnim@264;"
     "char[32] standAnim@296;"
     "char[32] turnLeftAnim@328;"
     "char[32] turnRightAnim@360;"
     "u32 standTransition.buttonState@392;"
     "u32 standQuickTransition.buttonState@396;"
     "u32 movementType@400;"
     "zero[4] unknown_194@404;"},
    {"entityStatePinataPerchParams_s", 208, 4,
     "runtime[8] state.params.objParamsAid@0;"
     "size state.params.size@8;"
     "char[64] state.params.tag@10;"
     "char[64] state.params.classId@74;"
     "zero[2] state.params.unknown_8A@138;"
     "runtime[4] state.params.scene@140;"
     "i32 state.params.idParams.useParams@144;"
     "i32 state.params.idParams.createdLocally@148;"
     "u16 state.params.idParams.id.id@152;"
     "u8 state.params.idParams.id.key@154;"
     "zero[1] state.params.idParams.id.unknown_03@155;"
     "u8 state.params.idParams.id.save@156;"
     "zero[1] state.params.idParams.id.unknown_05@157;"
     "zero[2] state.params.idParams.unknown_0E@158;"
     "u32 state.params.netSyncParams.properties@160;"
     "u32 state.params.netSyncParams.dirtyFlags@164;"
     "u32 state.params.netSyncParams.doProperties@168;"
     "f32 state.params.netSyncParams.updateDelayTimerDefault@172;"
     "f32 state.params.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] state.params.unknown_B4@180;"
     "u32 state.netSyncCharacteristics@184;"
     "u32 state.netSyncUnknown_BC@188;"
     "runtime[4] state.body@192;"
     "zero[4] state.unknown_C4@196;"
     "hex[8] unknown_C8@200;"},
    {"entityStatePinataPerformTrickParams_s", 232, 4,
     "runtime[8] state.params.objParamsAid@0;"
     "size state.params.size@8;"
     "char[64] state.params.tag@10;"
     "char[64] state.params.classId@74;"
     "zero[2] state.params.unknown_8A@138;"
     "runtime[4] state.params.scene@140;"
     "i32 state.params.idParams.useParams@144;"
     "i32 state.params.idParams.createdLocally@148;"
     "u16 state.params.idParams.id.id@152;"
     "u8 state.params.idParams.id.key@154;"
     "zero[1] state.params.idParams.id.unknown_03@155;"
     "u8 state.params.idParams.id.save@156;"
     "zero[1] state.params.idParams.id.unknown_05@157;"
     "zero[2] state.params.idParams.unknown_0E@158;"
     "u32 state.params.netSyncParams.properties@160;"
     "u32 state.params.netSyncParams.dirtyFlags@164;"
     "u32 state.params.netSyncParams.doProperties@168;"
     "f32 state.params.netSyncParams.updateDelayTimerDefault@172;"
     "f32 state.params.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] state.params.unknown_B4@180;"
     "u32 state.netSyncCharacteristics@184;"
     "u32 state.netSyncUnknown_BC@188;"
     "runtime[4] state.body@192;"
     "zero[4] state.unknown_C4@196;"
     "char[32] unknown_C8@200;"},
    {"entityStatePinataSickParams_s", 472, 4,
     "runtime[8] anim2Stand.state.params.objParamsAid@0;"
     "size anim2Stand.state.params.size@8;"
     "char[64] anim2Stand.state.params.tag@10;"
     "char[64] anim2Stand.state.params.classId@74;"
     "zero[2] anim2Stand.state.params.unknown_8A@138;"
     "runtime[4] anim2Stand.state.params.scene@140;"
     "i32 anim2Stand.state.params.idParams.useParams@144;"
     "i32 anim2Stand.state.params.idParams.createdLocally@148;"
     "u16 anim2Stand.state.params.idParams.id.id@152;"
     "u8 anim2Stand.state.params.idParams.id.key@154;"
     "zero[1] anim2Stand.state.params.idParams.id.unknown_03@155;"
     "u8 anim2Stand.state.params.idParams.id.save@156;"
     "zero[1] anim2Stand.state.params.idParams.id.unknown_05@157;"
     "zero[2] anim2Stand.state.params.idParams.unknown_0E@158;"
     "u32 anim2Stand.state.params.netSyncParams.properties@160;"
     "u32 anim2Stand.state.params.netSyncParams.dirtyFlags@164;"
     "u32 anim2Stand.state.params.netSyncParams.doProperties@168;"
     "f32 anim2Stand.state.params.netSyncParams.updateDelayTimerDefault@172;"
     "f32 anim2Stand.state.params.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] anim2Stand.state.params.unknown_B4@180;"
     "u32 anim2Stand.state.netSyncCharacteristics@184;"
     "u32 anim2Stand.state.netSyncUnknown_BC@188;"
     "runtime[4] anim2Stand.state.body@192;"
     "zero[4] anim2Stand.state.unknown_C4@196;"
     "char[32] anim2Stand.animLabel@200;"
     "f32 anim2Stand.loopTime@232;"
     "u32 anim2Stand.useLoopTime@236;"
     "u32 anim2Stand.noDeflection@240;"
     "u32 anim2Stand.canMove@244;"
     "u32 anim2Stand.canBeSquashed@248;"
     "i32 anim2Stand.waitForButton@252;"
     "u32 anim2Stand.waitForEnd@256;"
     "char[64] anim2Stand.transitionDb.data@260;"
     "u32 anim2Stand.standTransition.buttonState@324;"
     "u32 anim2Stand.standQuickTransition.buttonState@328;"
     "u32 anim2Stand.squashTransition.buttonState@332;"
     "f32 twitchMinDelay@336;"
     "f32 twitchMaxDelay@340;"
     "char[128] deathFx@344;"},
    {"entityStatePinataSleepParams_s", 352, 4,
     "runtime[8] anim2Stand.state.params.objParamsAid@0;"
     "size anim2Stand.state.params.size@8;"
     "char[64] anim2Stand.state.params.tag@10;"
     "char[64] anim2Stand.state.params.classId@74;"
     "zero[2] anim2Stand.state.params.unknown_8A@138;"
     "runtime[4] anim2Stand.state.params.scene@140;"
     "i32 anim2Stand.state.params.idParams.useParams@144;"
     "i32 anim2Stand.state.params.idParams.createdLocally@148;"
     "u16 anim2Stand.state.params.idParams.id.id@152;"
     "u8 anim2Stand.state.params.idParams.id.key@154;"
     "zero[1] anim2Stand.state.params.idParams.id.unknown_03@155;"
     "u8 anim2Stand.state.params.idParams.id.save@156;"
     "zero[1] anim2Stand.state.params.idParams.id.unknown_05@157;"
     "zero[2] anim2Stand.state.params.idParams.unknown_0E@158;"
     "u32 anim2Stand.state.params.netSyncParams.properties@160;"
     "u32 anim2Stand.state.params.netSyncParams.dirtyFlags@164;"
     "u32 anim2Stand.state.params.netSyncParams.doProperties@168;"
     "f32 anim2Stand.state.params.netSyncParams.updateDelayTimerDefault@172;"
     "f32 anim2Stand.state.params.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] anim2Stand.state.params.unknown_B4@180;"
     "u32 anim2Stand.state.netSyncCharacteristics@184;"
     "u32 anim2Stand.state.netSyncUnknown_BC@188;"
     "runtime[4] anim2Stand.state.body@192;"
     "zero[4] anim2Stand.state.unknown_C4@196;"
     "char[32] anim2Stand.animLabel@200;"
     "f32 anim2Stand.loopTime@232;"
     "u32 anim2Stand.useLoopTime@236;"
     "u32 anim2Stand.noDeflection@240;"
     "u32 anim2Stand.canMove@244;"
     "u32 anim2Stand.canBeSquashed@248;"
     "i32 anim2Stand.waitForButton@252;"
     "u32 anim2Stand.waitForEnd@256;"
     "char[64] anim2Stand.transitionDb.data@260;"
     "u32 anim2Stand.standTransition.buttonState@324;"
     "u32 anim2Stand.standQuickTransition.buttonState@328;"
     "u32 anim2Stand.squashTransition.buttonState@332;"
     "f32 twitchMinDelay@336;"
     "f32 twitchMaxDelay@340;"
     "zero[8] unknown_158@344;"},
    {"entityStatePinataSquashParams_s", 648, 4,
     "runtime[8] state.params.objParamsAid@0;"
     "size state.params.size@8;"
     "char[64] state.params.tag@10;"
     "char[64] state.params.classId@74;"
     "zero[2] state.params.unknown_8A@138;"
     "runtime[4] state.params.scene@140;"
     "i32 state.params.idParams.useParams@144;"
     "i32 state.params.idParams.createdLocally@148;"
     "u16 state.params.idParams.id.id@152;"
     "u8 state.params.idParams.id.key@154;"
     "zero[1] state.params.idParams.id.unknown_03@155;"
     "u8 state.params.idParams.id.save@156;"
     "zero[1] state.params.idParams.id.unknown_05@157;"
     "zero[2] state.params.idParams.unknown_0E@158;"
     "u32 state.params.netSyncParams.properties@160;"
     "u32 state.params.netSyncParams.dirtyFlags@164;"
     "u32 state.params.netSyncParams.doProperties@168;"
     "f32 state.params.netSyncParams.updateDelayTimerDefault@172;"
     "f32 state.params.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] state.params.unknown_B4@180;"
     "u32 state.netSyncCharacteristics@184;"
     "u32 state.netSyncUnknown_BC@188;"
     "runtime[4] state.body@192;"
     "zero[4] state.unknown_C4@196;"
     "f32[4] params.intoScaleYControlPoints@200;"
     "f32 params.intoCore.scaleYControlPointsMax@216;"
     "f32 params.intoCore.duration@220;"
     "f32 params.intoCore.xzScaleMax@224;"
     "f32 params.loopScaleYControlPoints@228;"
     "f32 params.loopCore.scaleYControlPointsMax@232;"
     "f32 params.loopCore.duration@236;"
     "f32 params.loopCore.xzScaleMax@240;"
     "f32[60] params.outOfScaleYControlPoints@244;"
     "f32 params.outOfCore.scaleYControlPointsMax@484;"
     "f32 params.outOfCore.duration@488;"
     "f32 params.outOfCore.xzScaleMax@492;"
     "char[128] params.dustFXAid.text@496;"
     "u32 params.numEmitters@624;"
     "f32 params.stayDownTimeMin@628;"
     "u32 params.standTransition.buttonState@632;"
     "f32 params.standTransition.stickTolerance@636;"
     "f32 params.standTransition.speedTolerance@640;"
     "i32 params.swimTransition.location@644;"},
    {"entityStatePinataStandParams_s", 256, 4,
     "runtime[8] state.params.objParamsAid@0;"
     "size state.params.size@8;"
     "char[64] state.params.tag@10;"
     "char[64] state.params.classId@74;"
     "zero[2] state.params.unknown_8A@138;"
     "runtime[4] state.params.scene@140;"
     "i32 state.params.idParams.useParams@144;"
     "i32 state.params.idParams.createdLocally@148;"
     "u16 state.params.idParams.id.id@152;"
     "u8 state.params.idParams.id.key@154;"
     "zero[1] state.params.idParams.id.unknown_03@155;"
     "u8 state.params.idParams.id.save@156;"
     "zero[1] state.params.idParams.id.unknown_05@157;"
     "zero[2] state.params.idParams.unknown_0E@158;"
     "u32 state.params.netSyncParams.properties@160;"
     "u32 state.params.netSyncParams.dirtyFlags@164;"
     "u32 state.params.netSyncParams.doProperties@168;"
     "f32 state.params.netSyncParams.updateDelayTimerDefault@172;"
     "f32 state.params.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] state.params.unknown_B4@180;"
     "u32 state.netSyncCharacteristics@184;"
     "u32 state.netSyncUnknown_BC@188;"
     "runtime[4] state.body@192;"
     "zero[4] state.unknown_C4@196;"
     "u32 movementType@200;"
     "char[32] standAnim@204;"
     "u32 walkTransition.buttonState@236;"
     "f32 walkTransition.stickTolerance@240;"
     "hex[4] unknown_F4@244;"
     "f32 tiptoeTransition.speedTolerance@248;"
     "zero[4] unknown_FC@252;"},
    {"entityStatePinataStrafeParams_s", 208, 4,
     "runtime[8] state.params.objParamsAid@0;"
     "size state.params.size@8;"
     "char[64] state.params.tag@10;"
     "char[64] state.params.classId@74;"
     "zero[2] state.params.unknown_8A@138;"
     "runtime[4] state.params.scene@140;"
     "i32 state.params.idParams.useParams@144;"
     "i32 state.params.idParams.createdLocally@148;"
     "u16 state.params.idParams.id.id@152;"
     "u8 state.params.idParams.id.key@154;"
     "zero[1] state.params.idParams.id.unknown_03@155;"
     "u8 state.params.idParams.id.save@156;"
     "zero[1] state.params.idParams.id.unknown_05@157;"
     "zero[2] state.params.idParams.unknown_0E@158;"
     "u32 state.params.netSyncParams.properties@160;"
     "u32 state.params.netSyncParams.dirtyFlags@164;"
     "u32 state.params.netSyncParams.doProperties@168;"
     "f32 state.params.netSyncParams.updateDelayTimerDefault@172;"
     "f32 state.params.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] state.params.unknown_B4@180;"
     "u32 state.netSyncCharacteristics@184;"
     "u32 state.netSyncUnknown_BC@188;"
     "runtime[4] state.body@192;"
     "zero[4] state.unknown_C4@196;"
     "u32 standTransition.buttonState@200;"
     "zero[4] unknown_CC@204;"},
    {"entityStatePinataTestAnimParams_s", 216, 4,
     "runtime[8] state.params.objParamsAid@0;"
     "size state.params.size@8;"
     "char[64] state.params.tag@10;"
     "char[64] state.params.classId@74;"
     "zero[2] state.params.unknown_8A@138;"
     "runtime[4] state.params.scene@140;"
     "i32 state.params.idParams.useParams@144;"
     "i32 state.params.idParams.createdLocally@148;"
     "u16 state.params.idParams.id.id@152;"
     "u8 state.params.idParams.id.key@154;"
     "zero[1] state.params.idParams.id.unknown_03@155;"
     "u8 state.params.idParams.id.save@156;"
     "zero[1] state.params.idParams.id.unknown_05@157;"
     "zero[2] state.params.idParams.unknown_0E@158;"
     "u32 state.params.netSyncParams.properties@160;"
     "u32 state.params.netSyncParams.dirtyFlags@164;"
     "u32 state.params.netSyncParams.doProperties@168;"
     "f32 state.params.netSyncParams.updateDelayTimerDefault@172;"
     "f32 state.params.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] state.params.unknown_B4@180;"
     "u32 state.netSyncCharacteristics@184;"
     "u32 state.netSyncUnknown_BC@188;"
     "runtime[4] state.body@192;"
     "zero[4] state.unknown_C4@196;"
     "u32 standTransition.buttonState@200;"
     "f32 standTransition.stickTolerance@204;"
     "f32 standTransition.speedTolerance@208;"
     "zero[4] unknown_D4@212;"},
    {"entityStatePinataTiptoeParams_s", 256, 4,
     "runtime[8] state.params.objParamsAid@0;"
     "size state.params.size@8;"
     "char[64] state.params.tag@10;"
     "char[64] state.params.classId@74;"
     "zero[2] state.params.unknown_8A@138;"
     "runtime[4] state.params.scene@140;"
     "i32 state.params.idParams.useParams@144;"
     "i32 state.params.idParams.createdLocally@148;"
     "u16 state.params.idParams.id.id@152;"
     "u8 state.params.idParams.id.key@154;"
     "zero[1] state.params.idParams.id.unknown_03@155;"
     "u8 state.params.idParams.id.save@156;"
     "zero[1] state.params.idParams.id.unknown_05@157;"
     "zero[2] state.params.idParams.unknown_0E@158;"
     "u32 state.params.netSyncParams.properties@160;"
     "u32 state.params.netSyncParams.dirtyFlags@164;"
     "u32 state.params.netSyncParams.doProperties@168;"
     "f32 state.params.netSyncParams.updateDelayTimerDefault@172;"
     "f32 state.params.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] state.params.unknown_B4@180;"
     "u32 state.netSyncCharacteristics@184;"
     "u32 state.netSyncUnknown_BC@188;"
     "runtime[4] state.body@192;"
     "zero[4] state.unknown_C4@196;"
     "char[32] tiptoeAnim@200;"
     "u32 standTransition.buttonState@232;"
     "f32 standTransition.stickTolerance@236;"
     "f32 standTransition.speedTolerance@240;"
     "u32 walkTransition.buttonState@244;"
     "f32 walkTransition.stickTolerance@248;"
     "zero[4] unknown_FC@252;"},
    {"entityStatePinataTurnParams_s", 208, 4,
     "runtime[8] state.params.objParamsAid@0;"
     "size state.params.size@8;"
     "char[64] state.params.tag@10;"
     "char[64] state.params.classId@74;"
     "zero[2] state.params.unknown_8A@138;"
     "runtime[4] state.params.scene@140;"
     "i32 state.params.idParams.useParams@144;"
     "i32 state.params.idParams.createdLocally@148;"
     "u16 state.params.idParams.id.id@152;"
     "u8 state.params.idParams.id.key@154;"
     "zero[1] state.params.idParams.id.unknown_03@155;"
     "u8 state.params.idParams.id.save@156;"
     "zero[1] state.params.idParams.id.unknown_05@157;"
     "zero[2] state.params.idParams.unknown_0E@158;"
     "u32 state.params.netSyncParams.properties@160;"
     "u32 state.params.netSyncParams.dirtyFlags@164;"
     "u32 state.params.netSyncParams.doProperties@168;"
     "f32 state.params.netSyncParams.updateDelayTimerDefault@172;"
     "f32 state.params.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] state.params.unknown_B4@180;"
     "u32 state.netSyncCharacteristics@184;"
     "u32 state.netSyncUnknown_BC@188;"
     "runtime[4] state.body@192;"
     "zero[4] state.unknown_C4@196;"
     "u32 standTransition.buttonState@200;"
     "f32 turnTolerance@204;"},
    {"entityStatePinataWalkParams_s", 424, 4,
     "runtime[8] state.params.objParamsAid@0;"
     "size state.params.size@8;"
     "char[64] state.params.tag@10;"
     "char[64] state.params.classId@74;"
     "zero[2] state.params.unknown_8A@138;"
     "runtime[4] state.params.scene@140;"
     "i32 state.params.idParams.useParams@144;"
     "i32 state.params.idParams.createdLocally@148;"
     "u16 state.params.idParams.id.id@152;"
     "u8 state.params.idParams.id.key@154;"
     "zero[1] state.params.idParams.id.unknown_03@155;"
     "u8 state.params.idParams.id.save@156;"
     "zero[1] state.params.idParams.id.unknown_05@157;"
     "zero[2] state.params.idParams.unknown_0E@158;"
     "u32 state.params.netSyncParams.properties@160;"
     "u32 state.params.netSyncParams.dirtyFlags@164;"
     "u32 state.params.netSyncParams.doProperties@168;"
     "f32 state.params.netSyncParams.updateDelayTimerDefault@172;"
     "f32 state.params.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] state.params.unknown_B4@180;"
     "u32 state.netSyncCharacteristics@184;"
     "u32 state.netSyncUnknown_BC@188;"
     "runtime[4] state.body@192;"
     "zero[4] state.unknown_C4@196;"
     "char[32] walkAnim@200;"
     "char[32] runAnim@232;"
     "zero[128] unknown_108@264;"
     "u32 standTransition.buttonState@392;"
     "f32 standTransition.stickTolerance@396;"
     "f32 standTransition.speedTolerance@400;"
     "hex[4] unknown_194@404;"
     "f32 tiptoeTransition.speedTolerance@408;"
     "zero[4] unknown_19C@412;"
     "u32 moveUsingCurrentYaw@416;"
     "u32 movementType@420;"},
    {"entityStrategyPinataAnimalParams_s", 1096, 4,
     "runtime[8] _strategy.params.objParamsAid@0;"
     "size _strategy.params.size@8;"
     "char[64] _strategy.params.tag@10;"
     "char[64] _strategy.params.classId@74;"
     "zero[2] _strategy.params.unknown_8A@138;"
     "runtime[4] _strategy.params.scene@140;"
     "i32 _strategy.params.idParams.useParams@144;"
     "i32 _strategy.params.idParams.createdLocally@148;"
     "u16 _strategy.params.idParams.id.id@152;"
     "u8 _strategy.params.idParams.id.key@154;"
     "zero[1] _strategy.params.idParams.id.unknown_03@155;"
     "u8 _strategy.params.idParams.id.save@156;"
     "zero[1] _strategy.params.idParams.id.unknown_05@157;"
     "zero[2] _strategy.params.idParams.unknown_0E@158;"
     "u32 _strategy.params.netSyncParams.properties@160;"
     "u32 _strategy.params.netSyncParams.dirtyFlags@164;"
     "u32 _strategy.params.netSyncParams.doProperties@168;"
     "f32 _strategy.params.netSyncParams.updateDelayTimerDefault@172;"
     "f32 _strategy.params.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] _strategy.params.unknown_B4@180;"
     "runtime[4] _strategy.actor@184;"
     "char[64] _strategy.strategyName@188;"
     "char[64] _strategy.postCelebrateStrategyId@252;"
     "char[64] _strategy.postDroneActionId@316;"
     "char[64] _strategy.noTargetStrategyId@380;"
     "char[64] _strategy.noTargetInvisibleStrategyId@444;"
     "char[64] _strategy.actionResumedStrategyId@508;"
     "zero[4] _strategy.unknown_23C@572;"
     "char[128] tableAids[0]@576;"
     "char[128] tableAids[1]@704;"
     "char[128] tableAids[2]@832;"
     "char[128] tableAids[3]@960;"
     "f32 surfaceHappinessInterval@1088;"
     "zero[4] unknown_444@1092;"},
    {"pinataactorParams_s", 288, 4,
     "char[128] strategyAid@0;"
     "i32 juice.tag@128;"
     "f32 juice.creationPlayedTime@132;"
     "f32 juice.age@136;"
     "i32 juice.owner@140;"
     "runtime[4] juice.creator@144;"
     "runtime[4] juice.pickedUpBy@148;"
     "runtime[4] juice.pickingUp@152;"
     "f32 juice.gameScale@156;"
     "char[128] unknown_488@160;"},
    {"pinataavatarParams_s", 160, 4,
     "i32 juice.tag@0;"
     "f32 juice.creationPlayedTime@4;"
     "f32 juice.age@8;"
     "i32 juice.owner@12;"
     "runtime[4] juice.creator@16;"
     "runtime[4] juice.pickedUpBy@20;"
     "runtime[4] juice.pickingUp@24;"
     "f32 juice.gameScale@28;"
     "char[128] unknown_1E8@32;"},
    {"pinatabgParams_s", 1512, 4,
     "aid surfaceParams.textureAid@0;"
     "aid surfaceParams.layerAid@8;"
     "aid surfaceParams.grassFurAid@16;"
     "aid surfaceParams.grassTextureAid@24;"
     "aid surfaceParams.normalMapAid@32;"
     "aid surfaceParams.waterBumpTexture1Aid@40;"
     "aid surfaceParams.waterBumpTexture2Aid@48;"
     "aid surfaceParams.heightMapAid@56;"
     "aid surfaceParams.occMapAid@64;"
     "aid surfaceParams.grassTipTextureAid@72;"
     "aid surfaceParams.longGrassTextureAid@80;"
     "aid surfaceParams.sandTextureAid@88;"
     "aid surfaceParams.sandNormalMapAid@96;"
     "aid surfaceParams.snowTextureAid@104;"
     "aid surfaceParams.snowNormalMapAid@112;"
     "char[128] surfaceParams.dryGrassModelFilter@120;"
     "char[128] surfaceParams.secondaryTargetFilters@248;"
     "aid surfaceParams.ice.iceEarthTexture@376;"
     "aid surfaceParams.ice.iceEarthHeightMapTexture@384;"
     "aid surfaceParams.ice.iceSnowAlphaTexture@392;"
     "hex[56] surfaceParams.ice.unknown_18@400;"
     "i32 juice.tag@456;"
     "f32 juice.creationPlayedTime@460;"
     "f32 juice.age@464;"
     "i32 juice.owner@468;"
     "runtime[4] juice.creator@472;"
     "runtime[4] juice.pickedUpBy@476;"
     "runtime[4] juice.pickingUp@480;"
     "f32 juice.gameScale@484;"
     "char[128] reqFilter@488;"
     "char[128] iconFilter@616;"
     "char[128] modelFilter@744;"
     "char[128] actionFilter@872;"
     "char[128] actorTimelineFilter@1000;"
     "char[128] fxEmitterFilter@1128;"
     "char[128] fxParticleFilter@1256;"
     "char[128] fxTextureFactory@1384;"},
    {"sceneControlObjParams_s", 208, 4,
     "runtime[8] __objParameters.objParamsAid@0;"
     "size __objParameters.size@8;"
     "char[64] __objParameters.tag@10;"
     "char[64] __objParameters.classId@74;"
     "zero[2] __objParameters.unknown_8A@138;"
     "runtime[4] __objParameters.scene@140;"
     "i32 __objParameters.idParams.useParams@144;"
     "i32 __objParameters.idParams.createdLocally@148;"
     "u16 __objParameters.idParams.id.id@152;"
     "u8 __objParameters.idParams.id.key@154;"
     "zero[1] __objParameters.idParams.id.unknown_03@155;"
     "u8 __objParameters.idParams.id.save@156;"
     "zero[1] __objParameters.idParams.id.unknown_05@157;"
     "zero[2] __objParameters.idParams.unknown_0E@158;"
     "u32 __objParameters.netSyncParams.properties@160;"
     "u32 __objParameters.netSyncParams.dirtyFlags@164;"
     "u32 __objParameters.netSyncParams.doProperties@168;"
     "f32 __objParameters.netSyncParams.updateDelayTimerDefault@172;"
     "f32 __objParameters.netSyncParams.updateForcedTimerDefault@176;"
     "zero[4] __objParameters.unknown_B4@180;"
     "u32 netsync@184;"
     "u32 disablePause@188;"
     "u32 disableNoControllerTest@192;"
     "hex[4] unknown_C4@196;"
     "u32 disableScreenSaver@200;"
     "zero[4] unknown_CC@204;"},
};

constexpr KindText kKinds[] = {
    {"actor", "avatarParams_s actorParams_s"},
    {"actorBody", "actorBodyParams_s"},
    {"avatar", "avatarParams_s"},
    {"cursor", "cursorParams_s"},
    {"entityAvatarPinataBag", "avatarParams_s pinataavatarParams_s entityAvatarPinataBagParams_s"},
    {"entityAvatarPinataBifPlant", "avatarParams_s pinataavatarParams_s entityAvatarPinataBifPlantParams_s"},
    {"entityAvatarPinataBifTree", "avatarParams_s pinataavatarParams_s entityAvatarPinataBifTreeParams_s"},
    {"entityAvatarPinataBouncerBoard", "avatarParams_s pinataavatarParams_s"},
    {"entityAvatarPinataBud", "avatarParams_s pinataavatarParams_s entityAvatarPinataBudParams_s"},
    {"entityAvatarPinataBuilding", "avatarParams_s pinataavatarParams_s"},
    {"entityAvatarPinataCameraTarget", "avatarParams_s pinataavatarParams_s"},
    {"entityAvatarPinataCompetitor", "entityAvatarPinataCompetitorParams_s"},
    {"entityAvatarPinataContract", "avatarParams_s pinataavatarParams_s"},
    {"entityAvatarPinataCrate", "avatarParams_s pinataavatarParams_s"},
    {"entityAvatarPinataCursor", "avatarParams_s pinataavatarParams_s"},
    {"entityAvatarPinataEgg", "avatarParams_s pinataavatarParams_s entityAvatarPinataEggParams_s"},
    {"entityAvatarPinataFence", "avatarParams_s pinataavatarParams_s"},
    {"entityAvatarPinataFertiliser", "avatarParams_s pinataavatarParams_s"},
    {"entityAvatarPinataFertiliserPile", "avatarParams_s pinataavatarParams_s"},
    {"entityAvatarPinataFlowerHead", "avatarParams_s pinataavatarParams_s entityAvatarPinataFlowerHeadParams_s"},
    {"entityAvatarPinataFruit", "avatarParams_s pinataavatarParams_s entityAvatarPinataFruitParams_s"},
    {"entityAvatarPinataHome", "avatarParams_s pinataavatarParams_s"},
    {"entityAvatarPinataHouseBlock", "avatarParams_s pinataavatarParams_s entityAvatarPinataHouseBlockParams_s"},
    {"entityAvatarPinataJournal", "avatarParams_s pinataavatarParams_s"},
    {"entityAvatarPinataLifeSweet", "avatarParams_s pinataavatarParams_s entityAvatarPinataSweetParams_s"},
    {"entityAvatarPinataMoney", "avatarParams_s pinataavatarParams_s entityAvatarPinataMoneyParams_s"},
    {"entityAvatarPinataPacket", "avatarParams_s pinataavatarParams_s"},
    {"entityAvatarPinataPaving", "avatarParams_s pinataavatarParams_s"},
    {"entityAvatarPinataProduce", "avatarParams_s pinataavatarParams_s entityAvatarPinataProduceParams_s"},
    {"entityAvatarPinataProjectile", "avatarParams_s pinataavatarParams_s"},
    {"entityAvatarPinataProp", "avatarParams_s pinataavatarParams_s entityAvatarPinataPropParams_s"},
    {"entityAvatarPinataSeed", "avatarParams_s pinataavatarParams_s entityAvatarPinataSeedParams_s"},
    {"entityAvatarPinataSeedHole", "avatarParams_s pinataavatarParams_s"},
    {"entityAvatarPinataShopKeeper", "avatarParams_s pinataavatarParams_s"},
    {"entityAvatarPinataSignpost", "avatarParams_s pinataavatarParams_s"},
    {"entityAvatarPinataSlotMachine", "avatarParams_s pinataavatarParams_s entityAvatarPinataSlotMachineParams_s"},
    {"entityAvatarPinataSpade", "avatarParams_s pinataavatarParams_s"},
    {"entityAvatarPinataSpadePart", "avatarParams_s pinataavatarParams_s"},
    {"entityAvatarPinataStore", "avatarParams_s pinataavatarParams_s"},
    {"entityAvatarPinataSurface", "avatarParams_s pinataavatarParams_s"},
    {"entityAvatarPinataSweet", "avatarParams_s pinataavatarParams_s entityAvatarPinataSweetParams_s"},
    {"entityAvatarPinataToy", "avatarParams_s pinataavatarParams_s entityAvatarPinataToyParams_s"},
    {"entityAvatarPinataTrap", "avatarParams_s pinataavatarParams_s"},
    {"entityAvatarPinataTrickStick", "avatarParams_s pinataavatarParams_s"},
    {"entityAvatarPinataVegetable", "avatarParams_s pinataavatarParams_s entityAvatarPinataVegetableParams_s"},
    {"entityAvatarPinataWateringCan", "avatarParams_s pinataavatarParams_s entityAvatarPinataWateringCanParams_s"},
    {"entityAvatarTestMoveData", "avatarParams_s entityAvatarTestMoveDataParams_s"},
    {"entityBodyPinataAnimal", "entityBodyPinataParams_s"},
    {"entityBodyPincam", "entityBodyPincamParams_s"},
    {"entityMindPadControl", "actorMindParams_s"},
    {"entityMindPinataAnimal", "entityMindPinataAnimalParams_s"},
    {"entityMindPinataBasic", "actorMindParams_s"},
    {"entityMindPincam", "actorMindParams_s"},
    {"entityMovePinata", "entityMovePinataParams_s"},
    {"entityMoveXYZnoG", "actorMoveParams_s"},
    {"entityMoveXZGravity", "actorMoveParams_s"},
    {"entitySceneControlBootSec", "entitySceneControlBootSecParams_s"},
    {"entitySceneControlEditFxNextGenWizard", "sceneControlObjParams_s"},
    {"entitySceneControlEditPinataAnimal", "sceneControlObjParams_s"},
    {"entitySceneControlEditPinataHelper", "sceneControlObjParams_s"},
    {"entitySceneControlPinataAchievements", "entitySceneControlPinataAchievementsParams_s"},
    {"entitySceneControlPinataAmbientTune", "entitySceneControlPinataAmbientTuneParams_s"},
    {"entitySceneControlPinataAttack", "entitySceneControlPinataAttackParams_s"},
    {"entitySceneControlPinataBuilder", "entitySceneControlPinataBuilderParams_s"},
    {"entitySceneControlPinataCameraSystem", "sceneControlObjParams_s"},
    {"entitySceneControlPinataChallenges", "entitySceneControlPinataChallengesParams_s"},
    {"entitySceneControlPinataCompetitionLobby2", "entitySceneControlPinataCompetitionLobby2Params_s"},
    {"entitySceneControlPinataCompetitionManager", "entitySceneControlPinataCompetitionManagerParams_s"},
    {"entitySceneControlPinataCompetitionRace2", "entitySceneControlPinataCompetitionRace2Params_s"},
    {"entitySceneControlPinataCompetitionShow", "entitySceneControlPinataCompetitionShowParams_s"},
    {"entitySceneControlPinataCredits", "entitySceneControlPinataCreditsParams_s"},
    {"entitySceneControlPinataCursorControl", "entitySceneControlPinataCursorControlParams_s"},
    {"entitySceneControlPinataCutscenePlayer", "sceneControlObjParams_s"},
    {"entitySceneControlPinataDastardos", "entitySceneControlPinataDastardosParams_s"},
    {"entitySceneControlPinataDedos", "entitySceneControlPinataDedosParams_s"},
    {"entitySceneControlPinataDigitalObjects", "sceneControlObjParams_s"},
    {"entitySceneControlPinataDoctor", "entitySceneControlPinataDoctorParams_s"},
    {"entitySceneControlPinataDummyPlayer", "entitySceneControlPinataDummyPlayerParams_s"},
    {"entitySceneControlPinataEdit", "sceneControlObjParams_s"},
    {"entitySceneControlPinataFactory", "sceneControlObjParams_s"},
    {"entitySceneControlPinataFight2", "entitySceneControlPinataFight2Params_s"},
    {"entitySceneControlPinataFightAudience", "entitySceneControlPinataFightAudienceParams_s"},
    {"entitySceneControlPinataFrontend", "entitySceneControlPinataFrontendParams_s"},
    {"entitySceneControlPinataGarden", "entitySceneControlPinataGardenParams_s"},
    {"entitySceneControlPinataGardenFeature", "entitySceneControlPinataGardenFeatureParams_s"},
    {"entitySceneControlPinataGardenFeatureEditor", "entitySceneControlPinataGardenFeatureEditorParams_s"},
    {"entitySceneControlPinataGenerator2", "entitySceneControlPinataGenerator2Params_s"},
    {"entitySceneControlPinataHeadCamera", "sceneControlObjParams_s"},
    {"entitySceneControlPinataHelpers", "entitySceneControlPinataHelpersParams_s"},
    {"entitySceneControlPinataHouseInteriorBedroom", "sceneControlObjParams_s"},
    {"entitySceneControlPinataHouseInteriorMateRoom", "sceneControlObjParams_s"},
    {"entitySceneControlPinataHunt", "entitySceneControlPinataHuntParams_s"},
    {"entitySceneControlPinataHunter", "entitySceneControlPinataHunterParams_s"},
    {"entitySceneControlPinataIntroVideo", "entitySceneControlPinataIntroVideoParams_s"},
    {"entitySceneControlPinataJournal", "entitySceneControlPinataJournalParams_s"},
    {"entitySceneControlPinataLeaderboardsRead", "entitySceneControlPinataCursorControlParams_s"},
    {"entitySceneControlPinataLeaderboardsWrite", "entitySceneControlPinataPlayParams_s"},
    {"entitySceneControlPinataLive", "sceneControlObjParams_s"},
    {"entitySceneControlPinataMate", "entitySceneControlPinataMateParams_s"},
    {"entitySceneControlPinataMateMiniGame", "entitySceneControlPinataMateMiniGameParams_s"},
    {"entitySceneControlPinataMateMiniGameEditor", "entitySceneControlPinataMateMiniGameEditorParams_s"},
    {"entitySceneControlPinataMeet", "entitySceneControlPinataMeetParams_s"},
    {"entitySceneControlPinataMist", "sceneControlObjParams_s"},
    {"entitySceneControlPinataMonkeyPlayer", "sceneControlObjParams_s"},
    {"entitySceneControlPinataNetCorrect", "sceneControlObjParams_s"},
    {"entitySceneControlPinataPestStartFights", "entitySceneControlPinataPestStartFightsParams_s"},
    {"entitySceneControlPinataPlay", "entitySceneControlPinataPlayParams_s"},
    {"entitySceneControlPinataProfileShopLoad", "sceneControlObjParams_s"},
    {"entitySceneControlPinataRuffians", "entitySceneControlPinataRuffiansParams_s"},
    {"entitySceneControlPinataScript", "sceneControlObjParams_s"},
    {"entitySceneControlPinataSeedos", "entitySceneControlPinataSeedosParams_s"},
    {"entitySceneControlPinataSlotMachine", "entitySceneControlPinataSlotMachineParams_s"},
    {"entitySceneControlPinataStatusBar", "entitySceneControlPinataStatusBarParams_s"},
    {"entitySceneControlPinataStore", "sceneControlObjParams_s"},
    {"entitySceneControlPinataStork", "sceneControlObjParams_s"},
    {"entitySceneControlPinataSubGarden", "sceneControlObjParams_s"},
    {"entitySceneControlPinataTinker", "entitySceneControlPinataTinkerParams_s"},
    {"entitySceneControlPinataTitleGarden", "entitySceneControlPinataTitleGardenParams_s"},
    {"entitySceneControlPinataWeatherController", "entitySceneControlPinataWeatherControllerParams_s"},
    {"entitySceneControlPinataWind", "sceneControlObjParams_s"},
    {"entitySceneControlUI", "entitySceneControlUIParams_s"},
    {"entitySceneControlXeafController", "sceneControlObjParams_s"},
    {"entityStatePinataAnim2Stand", "entityStatePinataAnim2StandParams_s"},
    {"entityStatePinataClimb", "entityStatePinataPathParams_s"},
    {"entityStatePinataCocoon", "entityStatePinataAnim2StandParams_s"},
    {"entityStatePinataConcentrate", "entityStatePinataConcentrateParams_s"},
    {"entityStatePinataDizzy", "entityStatePinataAnim2StandParams_s"},
    {"entityStatePinataDrink", "entityStatePinataAnim2StandParams_s"},
    {"entityStatePinataEat", "entityStatePinataAnim2StandParams_s"},
    {"entityStatePinataExplode", "entityStatePinataExplodeParams_s"},
    {"entityStatePinataFight", "entityStatePinataFightParams_s"},
    {"entityStatePinataFly", "entityStatePinataFlyParams_s"},
    {"entityStatePinataFlyInto", "entityStatePinataFlyIntoParams_s"},
    {"entityStatePinataFlyPath", "entityStatePinataPathParams_s"},
    {"entityStatePinataGiveDrugs", "entityStatePinataGiveDrugsParams_s"},
    {"entityStatePinataGroom", "entityStatePinataGroomParams_s"},
    {"entityStatePinataHelp", "entityStatePinataHelpParams_s"},
    {"entityStatePinataHidden", "entityStatePinataHiddenParams_s"},
    {"entityStatePinataHumanRocket", "entityStatePinataHumanRocketParams_s"},
    {"entityStatePinataImpact", "entityStatePinataImpactParams_s"},
    {"entityStatePinataKnockBack", "entityStatePinataAnim2StandParams_s"},
    {"entityStatePinataParalysed", "entityStatePinataParalysedParams_s"},
    {"entityStatePinataPerch", "entityStatePinataPerchParams_s"},
    {"entityStatePinataPerformTrick", "entityStatePinataPerformTrickParams_s"},
    {"entityStatePinataProduceReady", "entityStatePinataAnim2StandParams_s"},
    {"entityStatePinataRest", "entityStatePinataAnim2StandParams_s"},
    {"entityStatePinataSick", "entityStatePinataSickParams_s"},
    {"entityStatePinataSleep", "entityStatePinataSleepParams_s"},
    {"entityStatePinataSpecialOnTarget", "entityStatePinataAnim2StandParams_s"},
    {"entityStatePinataSquash", "entityStatePinataSquashParams_s"},
    {"entityStatePinataStand", "entityStatePinataStandParams_s"},
    {"entityStatePinataStrafe", "entityStatePinataStrafeParams_s"},
    {"entityStatePinataTestAnim", "entityStatePinataTestAnimParams_s"},
    {"entityStatePinataTimeBomb", "entityStatePinataAnim2StandParams_s"},
    {"entityStatePinataTiptoe", "entityStatePinataTiptoeParams_s"},
    {"entityStatePinataTurn", "entityStatePinataTurnParams_s"},
    {"entityStatePinataWalk", "entityStatePinataWalkParams_s"},
    {"entityStatePinataWalkPath", "entityStatePinataPathParams_s"},
    {"entityStrategyPinataAnimal", "entityStrategyPinataAnimalParams_s"},
    {"entityStrategyPincam", "actorStrategyParams_s"},
    {"pinataactor", "avatarParams_s actorParams_s pinataactorParams_s"},
    {"pinatabg", "avatarParams_s backgroundParams_s pinatabgParams_s"},
};

constexpr NamedText kNamed[] = {
    {"aid_objparams_pinata_actorstate_animal_flypathcontinue", "entityStatePinataFlyPath"},
    {"aid_objparams_pinata_actorstate_animal_walkpathcontinue", "entityStatePinataWalkPath"},
    {"aid_objparams_pinata_avatar_test_astar", "avatar"},
    {"aid_objparams_pinata_mind_animal", "entityMindPinataAnimal"},
    {"aid_objparams_pinata_mind_helper", "entityMindPinataAnimal"},
};
// ---- generated: end ----
// clang-format on

// ---------------------------------------------------------------------------------------------------------------------
// The parts, parsed once
// ---------------------------------------------------------------------------------------------------------------------

enum class Scalar { kU8, kI8, kU16, kI16, kU32, kI32, kF32, kAid, kChar, kHex, kSize, kRuntime, kZero };

struct ScalarName {
  std::string_view name;
  Scalar scalar;
  uint32_t width;
};

constexpr ScalarName kScalars[] = {
    {"u8", Scalar::kU8, 1}, {"i8", Scalar::kI8, 1}, {"u16", Scalar::kU16, 2}, {"i16", Scalar::kI16, 2}, {"u32", Scalar::kU32, 4},
    {"i32", Scalar::kI32, 4}, {"f32", Scalar::kF32, 4}, {"aid", Scalar::kAid, 8}, {"char", Scalar::kChar, 1}, {"hex", Scalar::kHex, 1},
    {"size", Scalar::kSize, 2}, {"runtime", Scalar::kRuntime, 1}, {"zero", Scalar::kZero, 1},
};

struct Member {
  std::string path;
  const ScalarName* scalar = nullptr;
  uint32_t count = 1;  // values; characters for char; bytes for hex, runtime and zero
  uint32_t offset = 0;
  bool array = false;  // written as a json array
};

struct Part {
  std::string_view record;
  uint32_t size = 0;
  uint32_t align = 1;
  std::vector<Member> members;

  std::string_view JsonName() const { return record.substr(0, record.size() - std::string_view("Params_s").size()); }
};

struct Parts {
  std::map<std::string_view, Part> parts;
  std::map<std::string_view, std::vector<const Part*>> kinds;
  std::map<std::string_view, std::string_view> named;
  std::string problem;  // a part that does not parse: a bug of this file
};

// One item of a part's text into the part; false when it does not parse.
bool ParseItem(std::string_view item, Part& part) {
  const size_t space = item.find(' ');
  const size_t at = item.rfind('@');
  if (space == std::string_view::npos || at == std::string_view::npos || at < space) return false;
  std::string_view type = item.substr(0, space);
  Member member;
  member.path = std::string(item.substr(space + 1, at - space - 1));
  if (const size_t open = type.find('['); open != std::string_view::npos) {
    std::from_chars(type.data() + open + 1, type.data() + type.size() - 1, member.count);
    type = type.substr(0, open);
    member.array = type != "char" && type != "hex" && type != "runtime" && type != "zero";
  }
  for (const ScalarName& scalar : kScalars) {
    if (scalar.name == type) member.scalar = &scalar;
  }
  const std::string_view offset = item.substr(at + 1);
  std::from_chars(offset.data(), offset.data() + offset.size(), member.offset);
  if (member.scalar == nullptr || member.count == 0 || member.offset + uint64_t(member.scalar->width) * member.count > part.size) return false;
  part.members.push_back(std::move(member));
  return true;
}

const Parts& AllParts() {
  static const Parts parsed = [] {
    Parts out;
    for (const PartText& text : kParts) {
      Part part;
      part.record = text.record;
      part.size = text.size;
      part.align = text.align;
      for (size_t at = 0; at < text.items.size();) {
        const size_t end = std::min(text.items.find(';', at), text.items.size());
        const std::string_view item = text.items.substr(at, end - at);
        if (!item.empty() && !ParseItem(item, part) && out.problem.empty()) out.problem = std::format("the part {} does not parse at \"{}\"", text.record, item);
        at = end + 1;
      }
      out.parts.emplace(text.record, std::move(part));
    }
    for (const KindText& kind : kKinds) {
      std::vector<const Part*>& parts = out.kinds[kind.kind];
      for (size_t at = 0; at < kind.parts.size();) {
        const size_t end = std::min(kind.parts.find(' ', at), kind.parts.size());
        const auto found = out.parts.find(kind.parts.substr(at, end - at));
        if (found == out.parts.end() && out.problem.empty()) out.problem = std::format("the kind {} names a part there is none of", kind.kind);
        if (found != out.parts.end()) parts.push_back(&found->second);
        at = end + 1;
      }
    }
    for (const NamedText& named : kNamed) out.named.emplace(named.asset, named.kind);
    return out;
  }();
  return parsed;
}

// The kind of an asset: the one kNamed gives it, else its class.
std::string_view KindOf(std::string_view name, std::span<const uint8_t> data) {
  const Parts& parts = AllParts();
  if (const auto named = parts.named.find(name); named != parts.named.end()) return named->second;
  if (data.size() < kClassIdOffset + kClassIdSize) return {};
  const auto* text = reinterpret_cast<const char*>(data.data() + kClassIdOffset);
  std::string_view classId(text, std::find(text, text + kClassIdSize, '\0'));
  return classId.starts_with(kClassIdPrefix) ? classId.substr(kClassIdPrefix.size()) : classId;
}

// ---------------------------------------------------------------------------------------------------------------------
// Values
// ---------------------------------------------------------------------------------------------------------------------

using Json = nlohmann::ordered_json;

uint64_t LoadBigU64(const uint8_t* p) { return (uint64_t(LoadBigU32(p)) << 32) | LoadBigU32(p + 4); }

// An f32 as json: the shortest decimal that reads back to the same float, or a value that is not a finite number as
// the string of its bits.
Json FloatJson(uint32_t bits) {
  const float value = std::bit_cast<float>(bits);
  if (!std::isfinite(value)) return std::format("0x{:08x}", bits);
  char text[32];
  const auto end = std::to_chars(text, text + sizeof(text), value).ptr;
  return std::strtod(std::string(text, end).c_str(), nullptr);
}

std::string Hex(std::span<const uint8_t> bytes) {
  std::string text;
  text.reserve(bytes.size() * 2);
  for (const uint8_t b : bytes) text += std::format("{:02x}", b);
  return text;
}

// The json value a member's path leads to, made as it goes ("subGardens[1].dayTunes": the 2nd object of "subGardens").
Json& Slot(Json& object, std::string_view path) {
  Json* at = &object;
  while (true) {
    const size_t dot = path.find('.');
    std::string_view step = path.substr(0, dot);
    size_t index = SIZE_MAX;
    if (const size_t open = step.find('['); open != std::string_view::npos && step.back() == ']') {
      std::from_chars(step.data() + open + 1, step.data() + step.size() - 1, index);
      step = step.substr(0, open);
    }
    Json& next = (*at)[std::string(step)];
    if (index != SIZE_MAX) {
      while (next.size() <= index) next.push_back(Json::object());
      at = &next[index];
    } else {
      at = &next;
    }
    if (dot == std::string_view::npos) return *at;
    path.remove_prefix(dot + 1);
  }
}

class Writer {
 public:
  Writer(std::span<const uint8_t> data, const AidNames& aids) : data_(data), aids_(aids), covered_(data.size(), false) {}

  const std::string& problem() const { return problem_; }
  uint32_t members() const { return members_; }

  // A part at the asset's offset `at` into its json object.
  void Fill(const Part& part, uint32_t at, Json& object) {
    for (const Member& member : part.members) Value(part, member, at + member.offset, object);
  }

  // Every byte no member covers must be zero (a struct's padding).
  void CheckUncovered() {
    for (size_t at = 0; at < data_.size(); ++at) {
      if (!covered_[at] && data_[at] != 0) {
        Fail(std::format("+0x{:X} is in no member and is not zero", at));
        return;
      }
    }
  }

 private:
  void Fail(std::string why) {
    if (problem_.empty()) problem_ = std::move(why);
  }

  void Value(const Part& part, const Member& member, uint32_t at, Json& object) {
    const uint32_t bytes = member.scalar->width * member.count;
    if (at + uint64_t(bytes) > data_.size()) {
      Fail(std::format("{}.{}: the asset ends before it", part.record, member.path));
      return;
    }
    for (uint32_t i = 0; i < bytes; ++i) covered_[at + i] = true;
    const uint8_t* p = data_.data() + at;
    switch (member.scalar->scalar) {
      case Scalar::kSize:
        if (LoadBigU16(p) != data_.size()) Fail(std::format("{}.{}: the parameters' size is {}, the asset's {}", part.record, member.path, LoadBigU16(p), data_.size()));
        return;
      case Scalar::kRuntime:
      case Scalar::kZero:
        if (!std::all_of(p, p + bytes, [](uint8_t b) { return b == 0; })) Fail(std::format("{}.{}: not zero", part.record, member.path));
        return;
      case Scalar::kHex:
        ++members_;
        Slot(object, member.path) = Hex({p, bytes});
        return;
      case Scalar::kChar: {
        ++members_;
        const auto end = std::find(p, p + member.count, uint8_t(0));
        if (!std::all_of(end, p + member.count, [](uint8_t b) { return b == 0; }) || !std::all_of(p, end, [](uint8_t b) { return b >= 0x20 && b < 0x7F; })) {
          Fail(std::format("{}.{}: its bytes are not text", part.record, member.path));
        }
        Slot(object, member.path) = std::string(p, end);
        return;
      }
      default: break;
    }
    ++members_;
    Json& out = Slot(object, member.path);
    if (!member.array) {
      out = One(*member.scalar, p);
      return;
    }
    out = Json::array();
    for (uint32_t i = 0; i < member.count; ++i) out.push_back(One(*member.scalar, p + i * member.scalar->width));
  }

  Json One(const ScalarName& scalar, const uint8_t* p) const {
    switch (scalar.scalar) {
      case Scalar::kU8: return p[0];
      case Scalar::kI8: return int8_t(p[0]);
      case Scalar::kU16: return LoadBigU16(p);
      case Scalar::kI16: return int16_t(LoadBigU16(p));
      case Scalar::kU32: return LoadBigU32(p);
      case Scalar::kI32: return int32_t(LoadBigU32(p));
      case Scalar::kF32: return FloatJson(LoadBigU32(p));
      case Scalar::kAid: {
        const uint64_t aid = LoadBigU64(p);
        if (aid == 0) return "";
        const auto found = aids_.find(aid);
        return found != aids_.end() ? found->second : AidText(aid);
      }
      default: break;
    }
    return nullptr;
  }

  std::span<const uint8_t> data_;
  const AidNames& aids_;
  std::vector<bool> covered_;
  std::string problem_;
  uint32_t members_ = 0;
};

// ---------------------------------------------------------------------------------------------------------------------
// The converter
// ---------------------------------------------------------------------------------------------------------------------

std::string ParamsFile(const CaffOwner& owner) { return std::string(kFolder) + owner.name + ".json"; }

void Plan(const CaffContents& contents, const CaffOwner& owner, std::vector<PlannedFile>& files) {
  if (owner.type == kTypes[0]) files.push_back({ParamsFile(owner), owner.name});
}

uint32_t AlignUp(uint32_t size, uint32_t align) { return (size + align - 1) & ~(align - 1); }

void Convert(const CaffWork& work, std::vector<ConvertedFile>& files) {
  ConvertedFile file;
  file.file = ParamsFile(work.owner);
  file.asset = work.owner.name;
  const Parts& parts = AllParts();
  if (!parts.problem.empty()) {
    file.problem = parts.problem;
  } else if (work.caff.assets.size() != 1) {
    file.problem = std::format("an objparams caff holds {} assets, not one", work.caff.assets.size());
  }
  if (!file.problem.empty()) {
    files.push_back(std::move(file));
    return;
  }
  const AssetReader reader(work.caff, 0);
  const std::span<const uint8_t> data = reader.data();
  const std::string_view kind = KindOf(work.owner.name, data);
  const auto found = parts.kinds.find(kind);
  if (found == parts.kinds.end()) {
    file.problem = std::format("no objparams record is of the class \"{}\"", kind);
    files.push_back(std::move(file));
    return;
  }
  // The parts placed as the guest lays them out; together they must be the whole asset.
  uint32_t size = 0;
  std::vector<uint32_t> offsets;
  for (const Part* part : found->second) {
    size = AlignUp(size, part->align);
    offsets.push_back(size);
    size += part->size;
  }
  if (size != data.size()) {
    file.problem = std::format("class \"{}\": its parameters are {} bytes, the asset {}", kind, size, data.size());
    files.push_back(std::move(file));
    return;
  }
  Writer writer(data, work.aid_names);
  Json record = Json::object();
  for (size_t i = 0; i < found->second.size(); ++i) {
    // Every part an object, even one whose members are all left out of the json (the egg's own part).
    const Part& part = *found->second[i];
    Json& object = record[std::string(part.JsonName())] = Json::object();
    writer.Fill(part, offsets[i], object);
  }
  writer.CheckUncovered();
  if (!writer.problem().empty()) {
    file.problem = std::format("class \"{}\": {}", kind, writer.problem());
    files.push_back(std::move(file));
    return;
  }
  Json json = {{"asset", work.owner.name}, {"aid", work.owner.aid}, {"kind", kind}, {"size", data.size()}};
  json["record"] = std::move(record);
  const std::string text = json.dump(1) + "\n";
  file.bytes.assign(text.begin(), text.end());
  file.facts = {{"asset", work.owner.name}, {"aid", work.owner.aid}, {"kind", kind}, {"size", data.size()}, {"parts", found->second.size()}, {"members", writer.members()}};
  files.push_back(std::move(file));
}

std::vector<std::string> Columns() { return {"asset", "aid", "kind", "size", "parts", "members"}; }

std::vector<std::string> Row(const nlohmann::json& facts) {
  return {facts.value("asset", ""), facts.value("aid", ""), facts.value("kind", ""), std::to_string(facts.value("size", 0)), std::to_string(facts.value("parts", 0)), std::to_string(facts.value("members", 0))};
}

// The assets of each class.
void Summarise(std::span<const OutputRecord* const> outputs, ConverterSummary& summary) {
  if (outputs.empty()) return;
  std::map<std::string, uint32_t> kinds;
  uint64_t bytes = 0, members = 0;
  for (const OutputRecord* record : outputs) {
    ++kinds[record->facts.value("kind", "")];
    bytes += record->facts.value("size", 0);
    members += record->facts.value("members", 0);
  }
  summary.lines.push_back(std::format("Object parameters: {} assets of {} classes, {} bytes, {} members in the json", outputs.size(), kinds.size(), bytes, members));
  summary.notes_title = "objparams classes (assets)";
  for (const auto& [kind, count] : kinds) summary.notes.push_back(std::format("{}: {}", kind, count));
}

}  // namespace

extern const Converter kObjParamsConverter;
const Converter kObjParamsConverter{
    .name = "objparams",
    .option = "objparams",
    .version = kVersion,
    .types = kTypes,
    .plan = Plan,
    .convert = Convert,
    .facts_table = {"objparams.csv", Columns, Row},
    .summarise = Summarise,
};

}  // namespace detip::install
