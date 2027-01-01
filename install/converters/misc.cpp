// The misc converter (docs/native_install.md 2.4, data): every asset of the game's catch all type "misc" (1,681 in the
// retail build) to one json file, content/misc/<name>.json. Misc assets are flat records the game's tools wrote out
// (asset references, parameters, tables, the romance mazes): each is the only asset of a plain caff, one .data section
// with no relocations, so it holds no pointers, only words, halfwords, bytes, strings and 8 byte aids, big endian.
// The game's modules read each kind through a native record of its own (docs/native_install.md 10.4, Misc as native
// records), which the misc loader fills from the json by field name: so the json must name every field a reader reads
// and give it its own width and kind (a word as a word, a byte as a byte, text as text, an aid by its asset's name).
// The data does not say either, so this converter knows the assets by kind.
//
// A kind is a set of assets by name (globs) and the layout of their records, written like a C struct in the table
// below and taken from the native readers' record structs (the "raw asset record" structs the modules keep for a loader
// to fill; their fields here carry the records' member names). The layout language:
//
//   u8 i8 u16 i16 u32 i32 f32   numbers of that width
//   char name[N]                a string of N bytes (a NUL ends it, the rest is zero)
//   bytes name[N]               bytes kept as they are, written as hex
//   rgba name                   a colour of four bytes, red first, written as "#RRGGBBAA"
//   aid name                    an 8 byte asset id in the guest's byte order, written as the asset's name
//   type name[N]                N of them; [*] as many as fit in the rest of the record or asset; [@field] as many as
//                               an earlier field says
//   group[N] { ... }            records of the fields inside, with the same counts; sized(field) after the count reads
//                               each record's size from that field of it (records of different lengths, as the
//                               record streams that end in a type 0 record are)
//   group[*] sized(size) switch(field) { 1 { ... } 2 { ... } }
//                               records whose fields depend on a field every case starts with (its value picks the
//                               case; a record of another value keeps only that field named)
//   loose name[N]               N bytes typed by their data (below), for what the readers leave unnamed
//
// Whatever a layout leaves over (all of an asset no kind names, the rest of a record after its named fields, the tail
// after a table) is typed by its data, the loose rule: an 8 byte value that is the aid of an asset in the index is an
// aid; a run of at least four printable characters that starts with a letter and ends in a NUL is a string, as long as
// the zero bytes after it allow up to 128; everything else goes by words, a word whose exponent makes it a plausible
// float as f32, a small negative number as i32, the rest as u32 (zero words join the run they are in). How a loose word
// is shown does not change its bytes; only a byte or halfword field the rule takes for a word would be wrong, which is
// why every kind a native reader reads with such fields has its layout here (the cursor colours, the interaction
// weights, the audio settings' stream counts, the romance maze's surface).
//
// The json is self describing: the loader (assets/loaders/misc.cpp) reads it into the generic record of named,
// typed fields, then fills the kind's record by the fields' names (a kind with no record keeps the generic one):
//
//   {"asset": "aid_misc_...", "aid": "14199b5e9f96b6c7", "kind": "asset references", "size": 384,
//    "fields": [{"name": "links[0].label", "type": "char[64]", "value": "watermarktexture"}, ...]}
//
// Every byte of the asset is in exactly one field, in order: a field's type is its width and count, its value the
// number (f32 as the shortest decimal that reads back to the same float, a value that is not a finite number as its
// bits in hex), string, hex or name. A field the loose rule typed is named by its offset in its record ("+0x1C",
// "records[2].+0x10") or in the loose item it is part of ("items[0].unknown_0C+0x0").

#include <algorithm>
#include <bit>
#include <cctype>
#include <charconv>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <format>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "install/asset_reader.h"
#include "install/caff.h"
#include "install/converters/converter.h"

namespace detip::install {

namespace {

// 6: the hunt strategy's chanceDrop and the fight settings' giveUpShare named, so the game reads them.
// 7: the competition lobby's ui params named (uiCompetitionLobbyData_s), and the wishing well's speech delay range,
// output reactions and random phrases, so the lobby and the well read them.
// 8: the race's anim overrides named (competitionRace2AnimOverrides_s), so the racers read their anim speeds.
// 10: the splash screen's and the vision card upload menu's ui params named (uiSplashScreenParams_s,
// uiPhotosUploadVisionCardMenuParams_s), so their scenes open their pictures and pips.
// 12: the pest poison animal strategy's dropModel named, so a sour pinata's bite finds its model.
constexpr uint32_t kVersion = 12;
constexpr std::string_view kTypes[] = {"misc"};
constexpr std::string_view kFolder = "misc/";
constexpr std::string_view kLooseKind = "typed by its data";

// ---------------------------------------------------------------------------------------------------------------------
// The kinds, first match wins. Each layout is the reader's record struct (named in the comment); an asset no kind names
// is typed by its data alone. docs/native_install.md 10.4 lists them with their asset counts.
// ---------------------------------------------------------------------------------------------------------------------

struct MiscKind {
  std::string_view name;
  std::string_view patterns;  // globs on the asset name, '|' between them
  std::string_view layout;
};

constexpr MiscKind kKinds[] = {
    // gameAssetRef_Link_Structure_s (game/game/game_types.h): label to aid text, sorted by gameAssetRefRegisterNewAssetRef.
    {"asset references", "aid_misc_*_gameassetref_*", "links[*] { char label[64]; char aid[128]; }"},
    // pinataactorSpeechPhraseAsset_s (game/pinataactor/pinataactor_accessory_types.h); the shops' bubbles read the name of
    // the phrase's text at +392 (shopTextName).
    {"speech phrase", "aid_misc_pinata_speechphrase_*", "char text[128]; char eventsTag[128]; char soundName[128]; loose unknown_180[8]; char shopTextName[64];"},
    // pinatajuiceSpeech_s (game/pinatajuice/pinatajuice_types.h): events linked by their size, type 0 ends them.
    {"speech events", "aid_misc_pinata_speechevents_*", "events[*] sized(size) { i32 type; f32 from; f32 to; u32 size; u32 anim; }"},
    // cursorAppearanceAsset_s (game/cursor/cursor_types.h): the wedge colours are copied byte by byte
    // (entityAvatarPinataCursorSetWedgeColours); the couch cookie cutter reads a player's as its cell colours.
    {"cursor appearance", "aid_misc_pinata_cursor_marker_appearance_*", "tokens[2] { rgba colours[8]; f32 goal; u32 style; i32 oneColour; } u32 ring;"},
    // cursorMarkerDesc_s (game/cursor/cursor_marker_types.h).
    {"cursor marker", "aid_misc_pinata_cursor_marker_default", "i32 helpMode; loose unknown_004[4]; f32 carryOffset; i32 tokenTags[2]; char selectCue[128]; char putDownCue[128]; rgba colours[2]; rgba playerColours[4];"},
    // cursorCameraParamsRecord_s and cursorCameraLimits_s (game/cursor/cursor_camera_types.h).
    {"cursor camera", "aid_misc_pinata_cursor_camera_default|aid_misc_pinata_misc_cameranew", "char avatarAid[128]; char limitsAid[128]; f32 tendScale; f32 tendRate; f32 paramsValue;"},
    {"cursor camera limits", "aid_misc_pinata_cursor_camera_limits_*", "f32 distanceMin; f32 distanceDefault; f32 distanceMax; f32 yawMin; f32 yawDefault; f32 yawMax; f32 heightMin; f32 heightDefault; f32 heightMax; f32 pitch;"},
    // cursorControlsSchemeRecord_s (game/cursor/cursor_controls.h) of cursorControlInput_s (game/cursor/cursor_types.h).
    {"cursor controls", "aid_misc_pinata_cursor_controls_*|aid_misc_pinata_misc_controlsnew", "inputs[6] { u32 kind; f32 sensitivity; u32 inverted; f32 value; f32 scale; }"},
    // cursorProjectedTextureParamsRecord_s (game/cursor/cursor_netsync_types.h).
    {"cursor projected texture", "aid_misc_pinata_cursor_projectedtexture_*", "char textureAid[128]; u32 mode; f32 frames; i32 kind; f32 nearDistance; f32 farDistance;"},
    // cursorCookieCutterShape_s (game/cursor/cursor_cookiecutter_types.h): records linked by their size.
    {"cursor shape", "aid_misc_pinata_cursor_shape_*", "records[*] sized(size) { u32 size; i32 kind; f32 x; f32 z; }"},
    // cursorTargetParamsRecord_s (game/cursor/cursor_types.h).
    {"cursor target", "aid_misc_pinata_cursor_target_*", "f32 radius;"},
    // cursorToolClassParamsRecord_s and cursorToolInstParamsRecord_s (game/cursor/cursor_tool_types.h) and the tools' own
    // records derived from them (game/cursor/cursor_tool/*_types.h, cursor_tool_bag_ida.h).
    {"cursor tool class watering can", "aid_misc_pinata_cursor_tool_wateringcan_common", "i32 targetMode; f32 refillRateScale;"},
    {"cursor tool class", "aid_misc_pinata_cursor_tool_*_common", "i32 targetMode;"},
    {"cursor tool fertiliser", "aid_misc_pinata_cursor_tool_fertiliser_*", "i32 skin; f32 scale;"},
    {"cursor tool packet", "aid_misc_pinata_cursor_tool_packet_*", "i32 skin; f32 smallScale; f32 smallGameScale; f32 bigScale; f32 bigGameScale;"},
    {"cursor tool watering can", "aid_misc_pinata_cursor_tool_wateringcan_*", "i32 skin; f32 scale;"},
    {"cursor tool camera", "aid_misc_pinata_cursor_tool_camera_*", "i32 skin; f32 fov; f32 farDist; char shutterCue[128]; char zoomCue[128]; u32 statNeeded; loose unknown_110[4]; u32 statChance; aid pipTextFull; aid pipTextNoDevice;"},
    {"cursor tool", "aid_misc_pinata_cursor_tool_*", "i32 skin;"},
    // entitySceneControlPinataStoreGlobals_s (game/entity/.../entity_scenecontrol_pinata_store_types.h): records linked by
    // their size.
    {"store globals", "aid_misc_pinata_store_aaaaglobals", "records[*] sized(size) { u32 type; u32 size; u32 value0; u32 value1; }"},
    // uiStarMenuItems_s and uiStarMenuItemRecord_s (game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_starmenu_types.h); the asset
    // ends 32 bytes into topText, the native struct's 128 being only how far the reader may look.
    {"star menu items", "aid_misc_pinata_ui_starmenu_*|aid_misc_pinata_ui_journal_*", "items[8] { u32 size; u32 kind; i32 item; loose unknown_0C[4]; aid texture; char label[32]; i32 colour; loose unknown_3C[4]; aid disabledTexture; char disabledLabel[32]; char description[32]; } char locText[128]; char topText[32];"},
    // audioMainSettings_s (game/audio/audio_types.h).
    {"audio settings", "aid_misc_pinata_audio_generalsettings", "f32 threeD[4]; u8 streams[3]; u8 pad_013; f32 releaseTime; loose ambientSfx[44]; char cueListAsset[128]; char muteTextureAsset[128]; char missingSoundCue[128]; char rainCue[128]; char thunderCue[128]; char speechCueListAsset[128]; f32 voxSoundCone[4]; char sfxTestCue[128]; char musicTestCue[128]; char speechTestCue[128];"},
    // dbAudioCueList_s (game/db/db_types.h): cue hashes, a 0 ends them.
    {"audio cue list", "aid_misc_common_audio_cuelist|aid_misc_pinata_audio_cuelist_*", "u32 cues[*];"},
    // entityBodyPinataHaloAsset_s (game/entity/entity_body_types.h).
    {"halo", "aid_misc_pinata_fx_halo_*", "char fxAid[128]; char cue[128]; char starsAid[128];"},
    // entityBodyPinataMeterModeTable_s and supportPinataHappyMeterSpeedTable_s (game/entity/entity_body_types.h,
    // game/support/support_pinata_sweet_types.h).
    {"meter zones", "aid_misc_pinata_happymeter_zone|aid_misc_pinata_sweetnsourmeter_zone", "modes[*] { i32 min; i32 max; i32 holdsEvents; }"},
    {"meter speeds", "aid_misc_pinata_happymeter_speed_*|aid_misc_pinata_sweetnsourmeter_speed_*", "entries[*] { i32 valid; i32 speed; i32 value; }"},
    // entityBodyPinataWildcardParams_s (game/entity/entity_body_types.h).
    {"wildcard params", "aid_misc_pinata_actor_animal_wildcard_params", "f32 sadEventTimeDivisor; f32 valueBonus;"},
    // supportPinataFightGlobal_s and supportPinataFightLevel_s (game/support/support_pinata_garden_types.h).
    {"fight global", "aid_misc_pinata_fight_fightglobal", "f32 winChances[41]; f32 audienceRange; f32 loserDisappointChance; loose unknown_AC[4]; f32 winnerFightChance; f32 giveUpShare; f32 swapRange; f32 standApartScale; f32 standApartBase; loose unknown_C4[4]; levels[*] { i32 wins; i32 ability; u32 accessory; }"},
    // entityStatePinataCocoonScaleSpline_s (game/entity/entity_state/entity_state_pinata/entity_state_pinata_cocoon_types.h).
    {"cocoon scale spline", "aid_misc_pinata_test_scalespline", "f32 x[25]; f32 y[25]; f32 z[25];"},
    // trapsManagerParams_s and trapsManagerAllowance_s (game/traps_manager/traps_manager_types.h).
    {"traps params", "aid_misc_pinata_traps_generalsettings", "allowance[5] { i32 level; u32 traps; } f32 scarabTimeOut; i32 trapChance; char escapeTableAid[128]; f32 expiryTimeMin; f32 expiryTimeMax; i32 expiryCatchChance; i32 baitBonus; char autoTrapTableAid[128];"},
    // supportPinataWishingWellParams_s (game/support/support_pinata_sweet_types.h).
    {"wishing well", "aid_misc_pinata_wishingwell_cointable", "tables[8] { u32 money; char pattern[128]; } rows[5] { i32 lowest; i32 highest; u32 weights[8]; } loose unknown_4E8[4]; u32 leastItems; u32 mostItems; f32 speechDelayMin; f32 speechDelayMax; loose unknown_4FC[768]; char bonusCue[128]; outputReactions[4] { char cue[128]; } randomPhrases[6] { char cue[128]; }"},
    // playerParams_s, playerLevelTable_s and playerAwardPoints_s (game/player/player_types.h).
    {"player params", "aid_misc_pinata_player_assetparams", "char levelTitles[128]; char levelPoints[128]; char awardPoints[128]; char experienceBar[128];"},
    {"player level points", "aid_misc_pinata_player_levelpoints", "levels[*] { u32 points; u32 category; }"},
    {"player award points", "aid_misc_pinata_player_awardspoints", "u32 byKind[7]; u32 hour; u32 day;"},
    // The experience bar's wedges a level (asset::assetMiscWords_s), the asset the player params name fourth.
    {"experience bar", "aid_misc_pinata_player_experiencebar", "u32 wedgesPerLevel;"},
    // gardenHiddenItemsParams_s (game/garden/garden_types.h).
    {"garden hidden items", "aid_misc_pinata_garden_hiddenitems", "i32 batchSize; f32 itemRadius; f32 chances[8]; u32 cashAmount[3]; char digSound[128];"},
    // gardenBudgetData_s and gardenBudgetCostTable_s (game/garden/garden_types.h).
    {"garden budget", "aid_misc_pinata_garden_budgetdata", "u32 costs[*];"},
    {"garden class budget", "aid_misc_pinata_garden_tagclassbudgetdata", "classes[*] { u32 limit; u32 cost; u32 memory; }"},
    // gardenPerimeterNumStones_s and gardenWidthLevel_s (game/garden/garden_types.h).
    {"garden perimeter stones", "aid_misc_pinata_garden_perimeterstones", "u32 counts[*];"},
    {"garden width", "aid_misc_pinata_garden_widthlevel*", "u32 width;"},
    // The garden's global effects (asset::assetMiscFloats_s) and gardenButterflyEvolveTable_s (game/garden/garden_types.h).
    {"garden global effects", "aid_misc_pinata_garden_globaleffects", "f32 effects[*];"},
    {"butterfly evolve table", "aid_misc_pinata_actor_animal_butterflyevolve_*", "evolutions[*] { aid requirement; i32 tag; loose unknown_0C[4]; }"},
    // The garden clock's curve over the day (asset::assetMiscFloats_s; supportPinataTimeTick reads 24 keys).
    {"day curve", "aid_misc_pinata_misc_timerate", "f32 keys[*];"},
    // pinatajuiceCommonParams_s (game/pinatajuice/pinatajuice_types.h).
    {"juice params", "aid_misc_pinata_juice_common", "f32 rotRate; f32 autoRotRate;"},
    // uiGameShopPricing_s (game/ui/ui_game/ui_game_shop_types.h).
    {"shop pricing", "aid_misc_pinata_shop_*", "f32 noChange; f32 noSale; f32 saleMin; f32 saleMax; f32 variance; f32 sellBack;"},
    // The shops' tables (game/ui/ui_game/ui_game_shop_types.h), copied whole by the ui system's init.
    {"shop callout cost", "aid_misc_pinata_ui_params_calloutcost", "i32 percentByLevel[11];"},
    {"shop hunter params", "aid_misc_pinata_ui_params_hunterservices", "char iconName[128]; services[2] { char iconName[128]; char locAid[128]; char name[32]; levels[11] { i32 price; i32 shortestDays; i32 shortestHours; i32 longestDays; i32 longestHours; } }"},
    {"shop pet shop params", "aid_misc_pinata_ui_params_petshopicons", "classIcons[13] { char name[128]; } colourIcons[14] { char name[128]; }"},
    {"shop tinker params", "aid_misc_pinata_ui_params_tinkertickets", "tickets[3] { i32 percentage; char statsName[128]; char locAid[128]; char appearance[128]; char name[32]; loose unknown_1A4[20]; }"},
    // uiGameAvatarParams_s (game/ui/ui_game_types.h) and uiSystemParams_s (game/ui/ui_system_types.h).
    {"ui avatar params", "aid_misc_pinata_ui_params_avatar", "f32 renameCheer;"},
    {"ui system params", "aid_misc_pinata_ui_params_system", "char introCue[128]; char lineCue[128]; f32 volume; f32 interval; f32 param2; f32 pressEffectOpacityKeys[10]; f32 pressEffectScaleKeys[10]; loose unknown_15C[4]; aid assetA; aid assetB;"},
    // The ui scenes' own params, each copied by its scene (game/ui/ui_xui).
    {"speech bubble params", "aid_misc_pinata_ui_params_speechbubble|aid_misc_pinata_ui_params_pip|aid_misc_pinata_ui_speechbubble_*", "f32 startShowTimeSecs; f32 endShowTimeSecs; f32 slowScrollSpeed; f32 fastScrollSpeed;"},
    {"ui alert params", "aid_misc_pinata_ui_params_alert", "f32 speed; f32 lifetime; f32 hiddenOpacity;"},
    {"alert subject line params", "aid_misc_pinata_ui_params_alertsubjectline", "f32 delays[2];"},
    {"attract sequence params", "aid_misc_pinata_ui_params_attractsequence", "u32 unknown_00; f32 idleTime; f32 attractLength;"},
    {"loading border params", "aid_misc_pinata_ui_params_loadingborder", "f32 tipSeconds; u32 tipGap;"},
    {"remote camera fight params", "aid_misc_pinata_ui_params_remotecamera_fight", "f32 unknown_00; f32 sideOnPitchLate; f32 sideOnPitchEarly; f32 overShoulderYawOffset; f32 overShoulderDistance; f32 overShoulderHeight; f32 fightShotEnds[4];"},
    {"how to pages", "aid_misc_pinata_ui_params_howtopages", "pages[39] { char locText[128]; char picture[32]; }"},
    {"ui avatar finder params", "aid_misc_pinata_ui_params_cached_ingameavatarfinder", "f32 closeDelay; char markerArt[128];"},
    {"ui judge selection params", "aid_misc_pinata_ui_params_cached_ingamecompetitionjudgeselection", "teams[4] { char image[128]; rgba colour; f32 time; } f32 finishDelay; f32 pickTime; f32 pickTime2; loose unknown_22C[4]; aid takenImage; aid defaultImage;"},
    // uiCompetitionLobbyData_s (game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_competition/ui_xui_ingame_competition_params_types.h).
    // competitionRace2AnimOverrides_s (game/entity/entity_scenecontrol/entity_scenecontrol_pinata/
    // entity_scenecontrol_pinata_competitionrace2_anim_types.h): a row of seven anim speeds for each tag from 3 on.
    {"race anim overrides", "aid_misc_pinata_competitions_animoverrides", "rows[166] { f32 speeds[7]; }"},
    {"ui competition lobby params", "aid_misc_pinata_ui_params_cached_ingamecompetitionlobby", "f32 wheelSeconds; loose unknown_004[4]; types[2] { u32 hasTweak; u32 tweakLowest; u32 tweakHighest; } aid images[9]; loose unknown_068[8]; char locText[128]; loose unknown_0F0[128]; f32 placePoints[4]; holders[4] { aid image; u32 rgba; f32 strokeWidth; } judges[47] { char textAid[128]; aid tagGroupAid; } randomConfig[1] { f32 valueLow; f32 valueHigh; f32 accessoryNoneChance[6]; loose unknown_20[32]; f32 variantNoneChance; i32 ranges[8]; }"},
    {"ui bag display params", "aid_misc_pinata_ui_params_cached_ingamebagdisplay", "f32 errorHoldSeconds;"},
    {"ui guide text params", "aid_misc_pinata_ui_params_cached_ingameguidetext", "u32 delayFrames;"},
    {"ui button menu params", "aid_misc_pinata_ui_params_cached_ingamebuttonmenu", "art[8] { aid buttonAid; aid leafAid; aid flashAid; rgba colour; loose unknown_1C[4]; } f32 fadeTime;"},
    {"ui photos slideshow params", "aid_misc_pinata_ui_params_cached_ingamephotosslideshow", "aid defaultAid; aid unusedAid; aid aids[6]; aid pipAids[4]; f32 stepInterval;"},
    {"ui upload vision card menu params", "aid_misc_pinata_ui_params_cached_ingamephotosuploadvisioncardmenu", "aid giftConfirm; aid shareConfirm; aid notEnoughMoney;"},
    {"ui splash screen params", "aid_misc_pinata_ui_params_cached_ingamesplashscreen", "aid pictures[7];"},
    // The interaction tables (table::tableInteractWeights_s and tableInteractResponses_s, game/table/table_types.h): five
    // weights a row read as bytes, and the response table's words.
    {"interact animal action", "aid_misc_pinata_table_interactanimalaction", "levels[10] { u8 weights[5]; } u8 pad[2];"},
    {"interact helper response", "aid_misc_pinata_table_interacthelperresponse", "moods[5] { u8 weights[5]; } u8 pad[3];"},
    {"interact animal response", "aid_misc_pinata_table_interactanimalresponse", "levels[*] { u32 responses[5]; }"},
    // The chance tables by aggression level the table code keeps open (asset::assetMiscFloats_s).
    {"anger weights", "aid_misc_pinata_actor_animal_angerprobability_sting", "f32 chances[*];"},
    {"taunt table", "aid_misc_pinata_tauntbasedonaggression_default", "f32 chances[*];"},
    {"fight watered", "aid_misc_pinata_fight_fightwatered", "f32 chances[*];"},
    // supportPinataLabelColourTable_s and supportPinataLabelGlobals_s (game/support/support_pinata_label_types.h):
    // 0xRRGGBB00 words; fifteen asset names (and a cue).
    {"tag colours", "aid_misc_pinata_tags_colours", "i32 count; u32 savedColours[11]; u32 colours[*];"},
    {"label globals", "aid_misc_pinata_tags_globals", "names[*] { char name[128]; }"},
    // supportPinataSpecialAbilityParams_s (game/support/support_pinata_animal_types.h): the id and duration, then by what
    // the ability reads the strength, its fx names or its fx locator.
    {"special ability strength", "aid_misc_pinata_actor_animal_specialability_distractdastardos|aid_misc_pinata_actor_animal_specialability_scareruffians", "u32 id; f32 duration; f32 strength;"},
    {"special ability fx pair", "aid_misc_pinata_actor_animal_specialability_crocodiletears", "u32 id; f32 duration; char firstFx[128]; char secondFx[128];"},
    {"special ability fx locator", "aid_misc_pinata_actor_animal_specialability_spraygas", "u32 id; f32 duration; char firstFx[128]; u16 locator; loose unknown_8A[2];"},
    {"special ability fx", "aid_misc_pinata_actor_animal_specialability_acidbreath|aid_misc_pinata_actor_animal_specialability_healinghorn", "u32 id; f32 duration; char firstFx[128];"},
    {"special ability", "aid_misc_pinata_actor_animal_specialability_*", "u32 id; f32 duration;"},
    // The romance maze (docs/re/mate_minigame.md 7; supportPinataMateMiniGameLayout_s in
    // game/support/support_pinata_sweet_types.h): the header, the objects with their circles, then the run length coded
    // surface, read byte by byte (supportPinataMateMiniGameSurfaceRead). The dig brushes (+152) would come before the
    // surface; no layout has any. The settings asset is entitySceneControlPinataMateMiniGameSettings_s
    // (game/entity/.../entity_scenecontrol_pinata_mateminigame_types.h).
    {"romance maze settings", "aid_misc_pinata_mateminigame_aaaaglobals",
     "loose unknown_000[4]; f32 chargePush; f32 endingTime; f32 endingClockRate; f32 timePenalty; f32 spinTime; f32 areaDepth; f32 stateWait; loose unknown_020[32]; f32 sizeRatio; loose unknown_044[60]; f32 chainReach; loose unknown_084[76]; "
     "aid mazeAid; aid mateUnitAids[3]; loose unknown_0F0[24]; aid mateUnitAids2[3]; aid ringAidA; aid ringAidB; char reachedCue[128]; loose unknown_1B0[256]; char lossCue[128]; loose unknown_330[8]; f32 cameraY; f32 cameraZ; f32 cameraPitch; "
     "f32 commentaryWait; f32 lineWait; f32 bubbleTime; loose unknown_350[24]; f32 turnLimit; f32 slowPush; u32 extraHeartCredit; u32 twinHeartCredit; f32 wildCardChance; loose unknown_37C[4]; f32 followHeight; f32 cameraDistance; "
     "f32 heartTimeBonus; f32 coinRate; f32 twinChance; loose unknown_394[4]; f32 distanceScalar; cueNames[12] { char name[128]; } f32 bubbleX; f32 bubbleY;"},
    {"romance maze", "aid_misc_pinata_mateminigame_*",
     "starts[5] { f32 x; f32 z; f32 yaw; } f32 mateX; f32 mateZ; f32 pointX; f32 pointY; loose unknown_4C[4]; f32 scale; f32 pickupReach; f32 chaseReach; f32 mateReach; f32 totalTime; f32 minimumTime; i32 baseLevel; "
     "f32 timePerLevel; i32 heartLevels[4]; f32 hurryTime; f32 nearMate; u32 noCharge; u32 canTurn; f32 animSpeed; i32 objectCount; i32 brushCount; i32 hasSurface; u32 levelOffset; u32 levelValues[5]; f32 fastTime; "
     "u32 optionalBase; u32 optionalTotal; i32 optionalPerLevel; f32 maxSpeed; u32 requiredLevel; "
     "objects[@objectCount] { u32 flags; f32 homeX; f32 homeZ; f32 speed; i32 circleCount; circles[@circleCount] { i32 setsSpeed; f32 speed; loose unknown_08[4]; f32 centreX; f32 centreZ; i32 kind; } } "
     "bytes surface[*];"},
    // The strategies' parameters (game/entity/entity_strategy/entity_strategy_types.h): the flag words; a strategy that
    // reads fields past them has its record in game/entity/entity_strategy/entity_strategy_params_types.h, whose
    // members these lines name in order.
    {"strategy params approachgarden", "aid_misc_pinata_actor_animal_strategyid_approachgarden", "u32 required[8]; u32 forbidden[8]; f32 waitMin; f32 waitMax;"},
    {"strategy params becomeresident", "aid_misc_pinata_actor_animal_strategyid_becomeresident", "u32 required[8]; u32 forbidden[8]; f32 investigateMin; f32 investigateMax; f32 waitTime; u8 cheersFirst; u8 cheersAgain; loose unknown_4E[2];"},
    {"strategy params burning", "aid_misc_pinata_actor_animal_strategyid_burning", "u32 required[8]; u32 forbidden[8]; char fireTag[128];"},
    {"strategy params evolve", "aid_misc_pinata_actor_animal_strategyid_evolve", "u32 required[8]; u32 forbidden[8]; char burnEmitter[128]; char trailParams[128];"},
    {"strategy params excludedsurfacepanic", "aid_misc_pinata_actor_animal_strategyid_excludedsurfacepanic", "u32 required[8]; u32 forbidden[8]; char explosion[128];"},
    {"strategy params exercise", "aid_misc_pinata_actor_animal_strategyid_exercise", "u32 required[8]; u32 forbidden[8]; f32 timeMin; f32 timeMax;"},
    {"strategy params exit", "aid_misc_pinata_actor_animal_strategyid_exit", "u32 required[8]; u32 forbidden[8]; f32 alertInterval; i32 alertCount;"},
    {"strategy params getcaught", "aid_misc_pinata_actor_animal_strategyid_getcaught", "u32 required[8]; u32 forbidden[8]; f32 shrinkTime; f32 regrowTime;"},
    {"strategy params getromancesweets", "aid_misc_pinata_actor_animal_strategyid_getromancesweets", "u32 required[8]; u32 forbidden[8]; f32 blockMinutes;"},
    {"strategy params gogym", "aid_misc_pinata_actor_animal_strategyid_gogym", "u32 required[8]; u32 forbidden[8]; char sceneLabel[128];"},
    {"strategy params gohome", "aid_misc_pinata_actor_animal_strategyid_gohome", "u32 required[8]; u32 forbidden[8]; f32 approachTime; f32 landTime;"},
    {"strategy params gomining", "aid_misc_pinata_actor_animal_strategyid_gomining", "u32 required[8]; u32 forbidden[8]; booty[4] { i32 weight; char statsName[128]; } bootyNearHome[4] { i32 weight; char statsName[128]; } f32 digTime; f32 bootyTime; f32 safeRadiusMin; f32 safeRadiusMax; f32 throwSpeedY; f32 gravity; u32 bootyStat; f32 bootyChance; char mudFlyFx[128]; char mudHitFx[128];"},
    {"strategy params groom", "aid_misc_pinata_actor_animal_strategyid_groom", "u32 required[8]; u32 forbidden[8]; f32 timeMin; f32 timeMax;"},
    {"strategy params guard", "aid_misc_pinata_actor_animal_strategyid_guard", "u32 required[8]; u32 forbidden[8]; f32 searchInterval; f32 cornerMargin; loose unknown_48[4]; f32 patrolChance; f32 patrolInterval; i32 scareRandomLevel; i32 scareLevel;"},
    {"strategy params harvest", "aid_misc_pinata_actor_animal_strategyid_harvest", "u32 required[8]; u32 forbidden[8]; f32 homeScale; f32 distance;"},
    {"strategy params hunt", "aid_misc_pinata_actor_animal_strategyid_hunt", "u32 required[8]; u32 forbidden[8]; f32 chanceDrop;"},
    {"strategy params helperentergarden", "aid_misc_pinata_actor_animal_strategyid_helperentergarden", "u32 required[8]; u32 forbidden[8]; loose unknown_40[8]; i32 contractTries; i32 retryWait;"},
    {"strategy params interactwithhelper", "aid_misc_pinata_actor_animal_strategyid_interactwithhelper", "u32 required[8]; u32 forbidden[8]; f32 approachTime;"},
    {"strategy params investigate", "aid_misc_pinata_actor_animal_strategyid_investigate", "u32 required[8]; u32 forbidden[8]; f32 hoverTime;"},
    {"strategy params lookingarden", "aid_misc_pinata_actor_animal_strategyid_lookingarden", "u32 required[8]; u32 forbidden[8]; f32 waitMin; f32 waitMax;"},
    {"strategy params nap", "aid_misc_pinata_actor_animal_strategyid_nap", "u32 required[8]; u32 forbidden[8]; f32 timeMin; f32 timeMax;"},
    {"strategy params peek", "aid_misc_pinata_actor_animal_strategyid_peek", "u32 required[8]; u32 forbidden[8]; f32 shortest; f32 longest;"},
    {"strategy params performtrick", "aid_misc_pinata_actor_animal_strategyid_performtrick", "u32 required[8]; u32 forbidden[8]; f32 performWait; f32 afterWait;"},
    {"strategy params pestblowup", "aid_misc_pinata_actor_animal_strategyid_pestblowup", "u32 required[8]; u32 forbidden[8]; u32 itemCount;"},
    {"strategy params pestkillthemood", "aid_misc_pinata_actor_animal_strategyid_pestkillthemood", "u32 required[8]; u32 forbidden[8]; f32 heartbreakMinutes; char fxTag[128]; u16 fxLocator; loose unknown_C6[2];"},
    {"strategy params pestpoisonanimal", "aid_misc_pinata_actor_animal_strategyid_pestpoisonanimal", "u32 required[8]; u32 forbidden[8]; char dropModel[128];"},
    {"strategy params playcopycat", "aid_misc_pinata_actor_animal_strategyid_playcopycat", "u32 required[8]; u32 forbidden[8]; i32 actionsToWin;"},
    {"strategy params playwaitforleader", "aid_misc_pinata_actor_animal_strategyid_playwaitforleader", "u32 required[8]; u32 forbidden[8]; f32 joinChance[5];"},
    {"strategy params reacttospadehit", "aid_misc_pinata_actor_animal_strategyid_reacttospadehit", "u32 required[8]; u32 forbidden[8]; f32 flagTime; f32 confiscateTime;"},
    {"strategy params reconstructing", "aid_misc_pinata_actor_animal_strategyid_reconstructing", "u32 required[8]; u32 forbidden[8]; char explode[128];"},
    {"strategy params rest", "aid_misc_pinata_actor_animal_strategyid_rest", "u32 required[8]; u32 forbidden[8]; f32 turnChance;"},
    {"strategy params roamsubgarden", "aid_misc_pinata_actor_animal_strategyid_roamsubgarden", "u32 required[8]; u32 forbidden[8]; i32 spotCount; f32 baitInterval; f32 spotClose; f32 spotFar;"},
    {"strategy params ruffianpickfight", "aid_misc_pinata_actor_animal_strategyid_ruffianpickfight", "u32 required[8]; u32 forbidden[8]; f32 animalShare;"},
    {"strategy params ruffiansteal", "aid_misc_pinata_actor_animal_strategyid_ruffiansteal", "u32 required[8]; u32 forbidden[8]; i32 sneakSteps; f32 sweetRadius; f32 approachDistance; char collectSweetEmitterAid[128]; f32 ticksToEat; i32 valuableChance;"},
    {"strategy params seedosinspectplants", "aid_misc_pinata_actor_animal_strategyid_seedosinspectplants", "u32 required[8]; u32 forbidden[8]; i32 plantsToInspect;"},
    {"strategy params seedoslookforseeds", "aid_misc_pinata_actor_animal_strategyid_seedoslookforseeds", "u32 required[8]; u32 forbidden[8]; f32 lookTimeMin; f32 lookTimeMax;"},
    {"strategy params seedoswaitforplayertalk", "aid_misc_pinata_actor_animal_strategyid_seedoswaitforplayertalk", "u32 required[8]; u32 forbidden[8]; f32 idleTimeMin; f32 idleTimeMax;"},
    {"strategy params sick", "aid_misc_pinata_actor_animal_strategyid_sick", "u32 required[8]; u32 forbidden[8]; f32 illnessTimeMin; f32 illnessTimeMax;"},
    {"strategy params sleep", "aid_misc_pinata_actor_animal_strategyid_sleep", "u32 required[8]; u32 forbidden[8]; loose unknown_40[4]; f32 groggyTime; f32 wakeTime;"},
    {"strategy params storkdeliveregg", "aid_misc_pinata_actor_animal_strategyid_storkdeliveregg", "u32 required[8]; u32 forbidden[8]; f32 arriveTime;"},
    {"strategy params tinker", "aid_misc_pinata_actor_animal_strategyid_tinker", "u32 required[8]; u32 forbidden[8]; outcomes[3] { i32 improve; i32 breakIt; i32 destroy; char effectAid[128]; }"},
    {"strategy params trampled", "aid_misc_pinata_actor_animal_strategyid_trampled", "u32 required[8]; u32 forbidden[8]; u8 avoidStep; loose unknown_41[3];"},
    {"strategy params trappedattract", "aid_misc_pinata_actor_animal_strategyid_trappedattract", "u32 required[8]; u32 forbidden[8]; f32 warningInterval; i32 maxWarnings;"},
    {"strategy params trappedbygate", "aid_misc_pinata_actor_animal_strategyid_trappedbygate", "u32 required[8]; u32 forbidden[8]; f32 alertTime; i32 alerts;"},
    {"strategy params turnanimalintocoins", "aid_misc_pinata_actor_animal_strategyid_turnanimalintocoins", "u32 required[8]; u32 forbidden[8]; f32 coinsWait;"},
    {"strategy params visit", "aid_misc_pinata_actor_animal_strategyid_visit", "u32 required[8]; u32 forbidden[8]; f32 waitLeast; f32 waitMost; f32 sweetRadius; f32 scaredDistance; f32 scaredSpread; f32 boldDistance; f32 boldSpread; u8 bravery; loose unknown_5D[3]; i32 visitChances[60]; i32 quickVisitChances[10]; f32 visitTimeLimit;"},
    {"strategy params wander", "aid_misc_pinata_actor_animal_strategyid_wander", "u32 required[8]; u32 forbidden[8]; f32 walkSpeedMin; f32 walkSpeedMax; f32 runSpeedMin; f32 runSpeedMax; f32 fixedSpeed;"},
    {"strategy params water", "aid_misc_pinata_actor_animal_strategyid_water", "u32 required[8]; u32 forbidden[8]; f32 wanderNear; f32 wanderFar; i32 rounds;"},
    {"strategy params weed", "aid_misc_pinata_actor_animal_strategyid_weed", "u32 required[8]; u32 forbidden[8]; f32 mistakeChance; f32 rowStepZ; f32 rowStepX; i32 maxWeeds;"},
    {"strategy params wretched", "aid_misc_pinata_actor_animal_strategyid_wretched", "u32 required[8]; u32 forbidden[8]; u32 leaveChance; u32 wretchedTimeAdded; f32 sulkHours; f32 sulkWaitLeast; f32 sulkWaitMost; f32 blockTime;"},
    {"strategy params", "aid_misc_pinata_actor_*_strategyid_*", "u32 required[8]; u32 forbidden[8];"},
    // escapeWaitTimesTable_s and entityStrategyPinataAnimalDirectedPriority_s (game/entity/entity_strategy/entity_strategy_types.h).
    {"escape wait times", "aid_misc_pinata_actor_animal_strategy_escapewaittimestable", "levels[*] { u32 tightest; u32 loosest; }"},
    // The strategy tables an animal strategy opens (entityStrategyPinataAnimalTable_s, game/entity/entity_strategy/
    // entity_strategy_types.h), each read as a plain run of values.
    {"strategy scout attempts", "aid_misc_pinata_actor_animal_strategy_scoutattemptstable", "u32 attempts[11];"},
    {"strategy investigate order", "aid_misc_pinata_actor_animal_strategy_investigateorder", "u32 order[10];"},
    {"strategy illness", "aid_misc_pinata_actor_animal_strategy_illness", "f32 chances[21];"},
    {"strategy aggression investigate", "aid_misc_pinata_actor_animal_strategy_aggressioninvestigate", "u32 reactions[11];"},
    {"directed priority", "aid_misc_pinata_actor_animal_strategy_directedprioritylist", "records[*] sized(size) { i32 directedId; u32 size; }"},
    // entitySceneControlPinataCreditsAnimals_s (game/entity/.../entity_scenecontrol_pinata_credits_types.h): records
    // linked by their size, a zero kind ends them; some names are three letters, too short for the loose rule.
    {"credits sequence", "aid_misc_pinata_credits_sequence", "records[*] sized(size) { u32 kind; u32 size; i32 tag; char name[32]; char text[32]; }"},
    // The achievements' requirement list (asset::assetMiscTexts_s) and accessory table
    // (entitySceneControlPinataAccessoryAchievementTable_s, game/entity/.../entity_scenecontrol_pinata_achievements_types.h).
    {"achievements list", "aid_misc_pinata_achievements_setup", "names[*] { char name[128]; }"},
    {"achievements table", "aid_misc_pinata_achievements_costumes", "achievements[*] { i32 requirements[3]; u32 sound; i32 bonus; }"},
    // The meets: the investigate masks by aggression level and the responses (asset::assetMiscWords_s).
    {"meet investigate", "aid_misc_pinata_meet_investigate", "u32 masks[*];"},
    // game_live_main.cpp and support_pinata_meet.cpp read these as words.
    {"search values", "aid_misc_pinata_search_values", "u32 values[*];"},
    {"meet responses", "aid_misc_pinata_meet_response", "u32 responses[*];"},
    // supportPinataObstacleRemovalLookup_s (game/support/support_pinata_msg_types.h).
    {"obstacle removal", "aid_misc_pinata_obstacles_removal", "u32 loaded; entries[4] { i32 tag; loose unknown_04[264]; }"},
    // supportPinataAvatarSquashAsset_s and supportPinataAvatarPosWobble_s (game/support/support_pinata_avatar_types.h).
    {"avatar squash", "aid_misc_pinata_avatar_squash", "f32 intoCorePoints[4]; intoCore[1] { f32 scale; f32 duration; f32 unknown_08; } f32 loopCorePoints[1]; loopCore[1] { f32 scale; f32 duration; f32 unknown_08; } f32 outOfCorePoints[60]; outOfCore[1] { f32 scale; f32 duration; f32 unknown_08; } char fxName[128];"},
    // bifCatalystItems_s (game/bif/bif_types.h): a plant's catalyst items, the stats' miscAid. The pattern also takes
    // aid_misc_pinata_avatar_bif_groundpatch (264 bytes, which nothing reads); its other bytes stay loose.
    {"plant catalysts", "aid_misc_pinata_avatar_bif_*", "u32 catalystMask;"},
    {"avatar wobble", "aid_misc_pinata_avatar_wobble", "f32 points[40]; f32 duration; f32 scale; f32 rise; f32 wobbleTimer; f32 originalWp[3];"},
    // challengeRequirementList_s (game/challenge/challenge_requirement_inst.h): records linked by their size, a country's
    // (kind 1) or a tutorial entry's (kind 2), a zero kind ends them.
    {"challenge requirements", "aid_misc_pinata_challenges_requirements|aid_misc_pinata_challenges_demorequirements|aid_misc_pinata_challenges_jffrequirements",
     "records[*] sized(size) switch(kind) { 1 { u32 size; i32 kind; u32 country; i32 continent; char aidsPattern[128]; char namesPattern[128]; u32 value; } "
     "2 { u32 size; i32 kind; aid aid; aid aid10; aid aid18; aid aid20; aid aid28; aid aid30; u32 word38; loose unknown_3C[4]; aid aid40; } }"},
    // entitySceneControlPinataChallengesSettings_s (game/entity/.../entity_scenecontrol_pinata_challenges_types.h): the
    // challenges' settings, which the controller copies whole.
    {"challenge settings", "aid_misc_pinata_challenges_setup", "u32 leastMinutes; u32 mostMinutes; f32 reward; u32 factoryOpens; u32 factoryLevel; f32 bonusResult13; f32 bonusResult2; u32 goal;"},
    // awardCategoryTable_s (game/award/award_types.h).
    {"award categories", "aid_misc_pinata_awards_categories", "categories[*] { aid texture; aid pip; char category[16]; char subcategory[24]; u32 kind; u32 rosette; }"},
    // The videos: pinatascriptLocVideos_s (game/pinatascript/pinatascript_types.h), sharedVideoAsset_s and
    // sharedVideoSubtitleAsset_s (game/ui/ui_xui/ui_xui_system_types.h).
    {"loc movie", "aid_misc_pinata_locmovie_*", "videos[*] { char name[128]; }"},
    {"movie descriptor", "aid_misc_pinata_moviedescriptor_*", "char movie[128]; aid subtitles; f32 volume;"},
    {"movie subtitles", "aid_misc_pinata_moviesubtitlelist_*", "aid textAid; entries[*] { char tag[60]; u32 frame; }"},
    // The weather's component definitions (game/weather/weather_types.h, the beta PDB's names), which the scene scripts'
    // Setup_AddWeatherComponent hands to weatherNewComponent: a kind per component type, each starting with the type.
    // Type 5 (the high and low cloud layers) has no reader in the retail build, so only its type is named.
    {"weather sky ramp", "aid_misc_*_weather_*_skyramp", "i32 type; char textureAssetId[128]; f32 width; f32 height; f32 distance; u8 align; u8 pad_091[3];"},
    {"weather sky glow", "aid_misc_*_weather_*glow", "i32 type; char textureAssetId[128]; f32 direction; f32 width; f32 baseY; f32 height; f32 distance; f32 fadeInTime; f32 fadeFullTime; f32 fadeOutTime; f32 colour[4];"},
    {"weather stars", "aid_misc_*_weather_*_stars", "i32 type; i32 numberOfStars; f32 planeRadius; f32 planeMinHeight; f32 planeMaxHeight; u8 planeBend; u8 pad_015[3]; f32 minRGBA[4]; f32 maxRGBA[4]; f32 onAM; f32 offAM; f32 offPM; f32 onPM;"},
    {"weather sun", "aid_misc_*_weather_*_sun|aid_misc_*_weather_*_moonphase*",
     "i32 type; i32 numberOfPhases; i32 phaseNumber; i32 dailyCyclesPerPhase; char textureAssetId[128]; char shadingTextureAssetId[128]; char lightingTextureAssetId[128]; char rainLightingTextureAssetId[128]; "
     "keytime[4] { f32 time; f32 direction; f32 elevation; f32 scale; f32 glowScale; }"},
    {"weather clouds", "aid_misc_*_weather_*_highcloud|aid_misc_*_weather_*_lowcloud", "i32 type;"},
    {"weather precipitation", "aid_misc_*_weather_*_rain*",
     "i32 type; char textureAssetId[128]; i32 numberOfParticles; f32 boxMinBounds[3]; f32 boxMaxBounds[3]; f32 fallVelocityMin; f32 fallVelocityMax; f32 dropletWidth; char spotPertAid[128]; char spotHlAid[128]; char rippleAid[128]; "
     "f32 camSpotFrequency; f32 rippleFrequency; f32 rippleSizeLand; f32 rippleSizeWater;"},
    {"weather desaturation", "aid_misc_*_weather_*_desaturate",
     "i32 type; clearSky[1] { char colourTex[128]; char desaturateScalarTex[128]; char gainScalarTex[128]; } cloudySky[1] { char colourTex[128]; char desaturateScalarTex[128]; char gainScalarTex[128]; }"},
    {"weather fog", "aid_misc_*_weather_*_fog", "i32 type; char fogTex[128];"},
    {"weather heat haze", "aid_misc_*_weather_*_heathaze", "i32 type; f32 noiseTileX; f32 noiseTileY; f32 scrollXPerSec; f32 scrollYPerSec; f32 maxAmount; f32 minClearTime; f32 startTime; f32 endTime;"},
    {"weather mist", "aid_misc_*_weather_*_mist", "i32 type; char textureAid[128]; f32 startTime; f32 endMin; f32 endMax;"},
    {"weather cloud textured", "aid_misc_*_weather_*_hightexturedcloud", "i32 type; char textureAid[128]; char normalAid[128]; f32 planeRadius; f32 planeHeight; f32 tiles; f32 scrollSpeed;"},
    {"weather horizon cloud", "aid_misc_*_weather_*_horizoncloud", "i32 type; char textureAid[128]; f32 distance; f32 height; i32 tileX; char lightingAid[128];"},
    {"weather single clouds", "aid_misc_*_weather_*_singleclouds", "i32 type; char lightingAid[128]; i32 maxClouds; textures[3] { char textureAid[128]; char normalMapAid[128]; }"},
    {"weather lightning", "aid_misc_*_weather_*_lightning", "i32 type; char textureAid[128];"},
    {"weather snow", "aid_misc_*_weather_*_snow", "i32 type; char textureAssetId[128]; i32 numberOfParticles; f32 boxMinBounds[3]; f32 boxMaxBounds[3]; f32 fallVelocity; f32 settings[6];"},
};

// ---------------------------------------------------------------------------------------------------------------------
// The layout language
// ---------------------------------------------------------------------------------------------------------------------

enum class Scalar { kU8, kI8, kU16, kI16, kU32, kI32, kF32, kAid, kRgba, kChar, kBytes };

struct ScalarName {
  std::string_view name;
  Scalar scalar;
  uint32_t width;
};

constexpr ScalarName kScalars[] = {
    {"u8", Scalar::kU8, 1},   {"i8", Scalar::kI8, 1},   {"u16", Scalar::kU16, 2}, {"i16", Scalar::kI16, 2},  {"u32", Scalar::kU32, 4},     {"i32", Scalar::kI32, 4},
    {"f32", Scalar::kF32, 4}, {"aid", Scalar::kAid, 8}, {"rgba", Scalar::kRgba, 4}, {"char", Scalar::kChar, 1}, {"bytes", Scalar::kBytes, 1},
};

const ScalarName* FindScalar(std::string_view name) {
  for (const ScalarName& scalar : kScalars) {
    if (scalar.name == name) return &scalar;
  }
  return nullptr;
}

struct Count {
  enum class Mode { kOne, kFixed, kRest, kField } mode = Mode::kOne;
  uint32_t fixed = 0;
  std::string field;
};

struct Item {
  enum class What { kField, kGroup, kLoose } what = What::kField;
  std::string name;
  const ScalarName* scalar = nullptr;  // a field's type
  Count count;
  std::string sized;  // a group whose records give their own size in this field
  std::vector<Item> items;
  std::string switchField;  // a group whose records' fields depend on this field's value
  std::vector<std::pair<int64_t, std::vector<Item>>> cases;
};

class LayoutParser {
 public:
  explicit LayoutParser(std::string_view text) : text_(text) {}

  // The items of the whole layout; empty with *why when it does not parse.
  std::vector<Item> Parse(std::string* why) {
    std::vector<Item> items = Items();
    if (error_.empty() && !Peek().empty()) error_ = "unexpected '" + std::string(Peek()) + "'";
    *why = error_;
    return items;
  }

 private:
  std::string_view Peek() {
    while (at_ < text_.size() && text_[at_] == ' ') ++at_;
    if (at_ >= text_.size()) return {};
    const char c = text_[at_];
    if (std::string_view("[]{}();*@").find(c) != std::string_view::npos) return text_.substr(at_, 1);
    size_t end = at_;
    while (end < text_.size() && (std::isalnum(static_cast<unsigned char>(text_[end])) || text_[end] == '_')) ++end;
    return end > at_ ? text_.substr(at_, end - at_) : text_.substr(at_, 1);
  }
  std::string_view Next() {
    const std::string_view token = Peek();
    at_ += token.size();
    return token;
  }
  bool Expect(std::string_view token) {
    if (Next() == token) return true;
    if (error_.empty()) error_ = "expected '" + std::string(token) + "' at " + std::to_string(at_);
    return false;
  }

  std::vector<Item> Items() {
    std::vector<Item> items;
    while (error_.empty() && !Peek().empty() && Peek() != "}") items.push_back(One());
    return items;
  }

  Count CountOf() {
    Count count;
    if (Peek() != "[") return count;
    Next();
    const std::string_view token = Next();
    if (token == "*") {
      count.mode = Count::Mode::kRest;
    } else if (token == "@") {
      count.mode = Count::Mode::kField;
      count.field = std::string(Next());
    } else {
      count.mode = Count::Mode::kFixed;
      std::from_chars(token.data(), token.data() + token.size(), count.fixed);
    }
    Expect("]");
    return count;
  }

  Item One() {
    Item item;
    const std::string_view first = Next();
    if (first == "loose") {
      item.what = Item::What::kLoose;
      item.name = std::string(Next());
      item.count = CountOf();
      Expect(";");
      return item;
    }
    if (const ScalarName* scalar = FindScalar(first)) {
      item.scalar = scalar;
      item.name = std::string(Next());
      item.count = CountOf();
      Expect(";");
      return item;
    }
    item.what = Item::What::kGroup;
    item.name = std::string(first);
    item.count = CountOf();
    if (Peek() == "sized") {
      Next();
      Expect("(");
      item.sized = std::string(Next());
      Expect(")");
    }
    if (Peek() == "switch") {
      Next();
      Expect("(");
      item.switchField = std::string(Next());
      Expect(")");
      Expect("{");
      while (error_.empty() && !Peek().empty() && Peek() != "}") {
        const std::string_view value = Next();
        int64_t number = 0;
        std::from_chars(value.data(), value.data() + value.size(), number);
        Expect("{");
        item.cases.emplace_back(number, Items());
        Expect("}");
      }
      Expect("}");
      if (error_.empty() && item.cases.empty()) error_ = "a switch without cases";
      item.items = item.cases.empty() ? std::vector<Item>{} : item.cases.front().second;
      return item;
    }
    Expect("{");
    item.items = Items();
    Expect("}");
    return item;
  }

  std::string_view text_;
  size_t at_ = 0;
  std::string error_;
};

// A kind with its layout parsed and its globs split.
struct Kind {
  const MiscKind* source = nullptr;
  std::vector<std::string_view> globs;
  std::vector<Item> items;
};

bool GlobMatch(std::string_view glob, std::string_view name) {
  // '*' matches any run of characters; everything else itself.
  size_t g = 0, n = 0, star = std::string_view::npos, mark = 0;
  while (n < name.size()) {
    if (g < glob.size() && glob[g] == '*') {
      star = g++;
      mark = n;
    } else if (g < glob.size() && glob[g] == name[n]) {
      ++g;
      ++n;
    } else if (star != std::string_view::npos) {
      g = star + 1;
      n = ++mark;
    } else {
      return false;
    }
  }
  while (g < glob.size() && glob[g] == '*') ++g;
  return g == glob.size();
}

// The kinds, parsed once (a layout that does not parse is a bug of this file, reported for every asset of the kind).
struct Kinds {
  std::vector<Kind> kinds;
  std::string problem;
};

const Kinds& AllKinds() {
  static const Kinds parsed = [] {
    Kinds out;
    for (const MiscKind& source : kKinds) {
      Kind kind;
      kind.source = &source;
      for (size_t at = 0; at <= source.patterns.size();) {
        const size_t bar = std::min(source.patterns.find('|', at), source.patterns.size());
        kind.globs.push_back(source.patterns.substr(at, bar - at));
        at = bar + 1;
      }
      std::string why;
      kind.items = LayoutParser(source.layout).Parse(&why);
      if (!why.empty() && out.problem.empty()) out.problem = std::format("the layout of kind \"{}\" does not parse: {}", source.name, why);
      out.kinds.push_back(std::move(kind));
    }
    return out;
  }();
  return parsed;
}

const Kind* KindOf(std::string_view name) {
  for (const Kind& kind : AllKinds().kinds) {
    for (const std::string_view glob : kind.globs) {
      if (GlobMatch(glob, name)) return &kind;
    }
  }
  return nullptr;
}

// ---------------------------------------------------------------------------------------------------------------------
// Values
// ---------------------------------------------------------------------------------------------------------------------

uint64_t LoadBigU64(const uint8_t* p) { return (uint64_t(LoadBigU32(p)) << 32) | LoadBigU32(p + 4); }

// An f32 as json: the shortest decimal that reads back to the same float (as a double it still rounds to it), or a
// value that is not a finite number as the string of its bits.
nlohmann::json FloatJson(uint32_t bits) {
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

// A string field's text, when its bytes are text: printable ASCII up to a NUL, zeros after it. None otherwise (it is
// then kept as bytes).
std::optional<std::string> CleanText(std::span<const uint8_t> bytes) {
  const auto nul = std::find(bytes.begin(), bytes.end(), uint8_t(0));
  if (!std::all_of(nul, bytes.end(), [](uint8_t b) { return b == 0; })) return std::nullopt;
  if (!std::all_of(bytes.begin(), nul, [](uint8_t b) { return b >= 0x20 && b < 0x7F; })) return std::nullopt;
  return std::string(bytes.begin(), nul);
}

// ---------------------------------------------------------------------------------------------------------------------
// The decoder: an asset's bytes to its fields
// ---------------------------------------------------------------------------------------------------------------------

// The values a layout's counts and sizes name, innermost record first.
struct Scope {
  const Scope* outer = nullptr;
  std::unordered_map<std::string, int64_t> values;
  std::optional<int64_t> Find(const std::string& name) const {
    for (const Scope* scope = this; scope != nullptr; scope = scope->outer) {
      if (const auto found = scope->values.find(name); found != scope->values.end()) return found->second;
    }
    return std::nullopt;
  }
};

class Decoder {
 public:
  Decoder(std::span<const uint8_t> data, const AidNames& aids) : data_(data), aids_(aids) {}

  nlohmann::json& fields() { return fields_; }
  const std::string& problem() const { return problem_; }
  uint32_t named() const { return named_; }
  uint32_t loose() const { return loose_; }

  // The layout's items from `at`, within [at, end); every byte past what they take up to `end` typed by its data.
  void Asset(const std::vector<Item>& items) {
    Scope scope;
    size_t at = 0;
    Items(items, at, data_.size(), 0, "", scope, false);
    Loose(at, data_.size(), 0, "");
  }

 private:
  // The fixed size of items, or none when a count depends on the data.
  static std::optional<size_t> FixedSize(const std::vector<Item>& items) {
    size_t size = 0;
    for (const Item& item : items) {
      if (item.count.mode == Count::Mode::kRest || item.count.mode == Count::Mode::kField || !item.sized.empty()) return std::nullopt;
      const size_t count = item.count.mode == Count::Mode::kFixed ? item.count.fixed : 1;
      if (item.what == Item::What::kGroup) {
        const std::optional<size_t> one = FixedSize(item.items);
        if (!one) return std::nullopt;
        size += *one * count;
      } else {
        size += (item.what == Item::What::kLoose ? 1 : item.scalar->width) * count;
      }
    }
    return size;
  }

  // Where a field lies in a record, when every item before it has a fixed size.
  static std::optional<size_t> FieldOffset(const std::vector<Item>& items, const std::string& name) {
    size_t at = 0;
    for (const Item& item : items) {
      if (item.what == Item::What::kField && item.name == name && item.count.mode == Count::Mode::kOne) return at;
      const std::optional<size_t> size = FixedSize({item});
      if (!size) return std::nullopt;
      at += *size;
    }
    return std::nullopt;
  }

  void Fail(std::string why) {
    if (problem_.empty()) problem_ = std::move(why);
  }

  // Items from `at` up to `end`. `fit`: in a record of a known size, stop at the first item that no longer fits (the
  // caller types the rest by its data) instead of failing.
  bool Items(const std::vector<Item>& items, size_t& at, size_t end, size_t base, const std::string& prefix, Scope& scope, bool fit) {
    for (const Item& item : items) {
      if (!problem_.empty()) return false;
      if (item.what == Item::What::kGroup) {
        if (!Group(item, at, end, prefix, scope, fit)) return false;
        continue;
      }
      const uint32_t width = item.what == Item::What::kLoose ? 1 : item.scalar->width;
      size_t count = 1;
      switch (item.count.mode) {
        case Count::Mode::kOne: break;
        case Count::Mode::kFixed: count = item.count.fixed; break;
        case Count::Mode::kRest: count = (end - at) / width; break;
        case Count::Mode::kField: {
          const std::optional<int64_t> value = scope.Find(item.count.field);
          if (!value || *value < 0) {
            Fail(std::format("{}{}: its count field {} is not set or negative", prefix, item.name, item.count.field));
            return false;
          }
          count = size_t(*value);
          break;
        }
      }
      if (count * width > end - at) {
        if (fit) return false;
        Fail(std::format("{}{}: the asset ends inside it (it needs {} bytes at +0x{:X}, {} are left)", prefix, item.name, count * width, at, end - at));
        return false;
      }
      if (item.what == Item::What::kLoose) {
        Loose(at, at + count, at, prefix + item.name);
      } else {
        Field(item, count, at, prefix, scope);
      }
      at += count * width;
    }
    return true;
  }

  bool Group(const Item& group, size_t& at, size_t end, const std::string& prefix, Scope& scope, bool fit) {
    size_t count = SIZE_MAX;
    if (group.count.mode == Count::Mode::kOne) count = 1;
    if (group.count.mode == Count::Mode::kFixed) count = group.count.fixed;
    if (group.count.mode == Count::Mode::kField) {
      const std::optional<int64_t> value = scope.Find(group.count.field);
      if (!value || *value < 0) {
        Fail(std::format("{}{}: its count field {} is not set or negative", prefix, group.name, group.count.field));
        return false;
      }
      count = size_t(*value);
    }
    const bool rest = group.count.mode == Count::Mode::kRest;
    const std::optional<size_t> record_size = FixedSize(group.items);
    std::optional<size_t> size_at;
    if (!group.sized.empty()) {
      size_at = FieldOffset(group.items, group.sized);
      if (!size_at) {
        Fail(std::format("{}{}: its size field {} is not at a fixed place", prefix, group.name, group.sized));
        return false;
      }
    }
    // A switched group: the switch field's place, and its item alone for a record of a value no case has.
    std::optional<size_t> switch_at;
    std::vector<Item> switch_only;
    if (!group.switchField.empty()) {
      switch_at = FieldOffset(group.items, group.switchField);
      if (!switch_at || !size_at) {
        Fail(std::format("{}{}: its switch field {} is not at a fixed place of a sized record", prefix, group.name, group.switchField));
        return false;
      }
      for (const Item& item : group.items) {
        if (item.name == group.switchField || item.name == group.sized) switch_only.push_back(item);
      }
    }
    for (size_t i = 0; i < count && at < end; ++i) {
      const std::string name = std::format("{}{}[{}].", prefix, group.name, i);
      Scope inner{&scope, {}};
      if (size_at) {
        // A record of its own size: its named items as far as they fit, the rest typed by its data.
        if (*size_at + 4 > end - at) break;
        const size_t size = LoadBigU32(data_.data() + at + *size_at);
        if (size == 0 || size > end - at) break;
        size_t inside = at;
        const std::vector<Item>* items = &group.items;
        if (switch_at) {
          items = &switch_only;
          if (*switch_at + 4 <= size) {
            const int64_t value = int32_t(LoadBigU32(data_.data() + at + *switch_at));
            for (const auto& [match, fields] : group.cases) {
              if (match == value) items = &fields;
            }
          }
        }
        Items(*items, inside, at + size, at, name, inner, true);
        if (!problem_.empty()) return false;
        Loose(inside, at + size, at, name);
        at += size;
        continue;
      }
      if (rest && record_size && *record_size > end - at) break;
      if (!Items(group.items, at, end, at, name, inner, fit)) return problem_.empty() && fit;
    }
    return true;
  }

  // A named field of `count` values (one without a count is a scalar).
  void Field(const Item& item, size_t count, size_t at, const std::string& prefix, Scope& scope) {
    const uint8_t* p = data_.data() + at;
    const ScalarName& type = *item.scalar;
    const bool array = item.count.mode != Count::Mode::kOne;
    nlohmann::json leaf = {{"name", prefix + item.name}};
    ++named_;
    if (type.scalar == Scalar::kChar) {
      const std::span<const uint8_t> bytes(p, count);
      if (const std::optional<std::string> text = CleanText(bytes)) {
        leaf["type"] = std::format("char[{}]", count);
        leaf["value"] = *text;
      } else {
        leaf["type"] = std::format("bytes[{}]", count);
        leaf["value"] = Hex(bytes);
      }
      fields_.push_back(std::move(leaf));
      return;
    }
    if (type.scalar == Scalar::kBytes) {
      leaf["type"] = std::format("bytes[{}]", count);
      leaf["value"] = Hex({p, count});
      fields_.push_back(std::move(leaf));
      return;
    }
    nlohmann::json values = nlohmann::json::array();
    for (size_t i = 0; i < count; ++i) {
      const uint8_t* v = p + i * type.width;
      nlohmann::json value;
      int64_t number = 0;
      switch (type.scalar) {
        case Scalar::kU8: number = v[0]; value = number; break;
        case Scalar::kI8: number = int8_t(v[0]); value = number; break;
        case Scalar::kU16: number = LoadBigU16(v); value = number; break;
        case Scalar::kI16: number = int16_t(LoadBigU16(v)); value = number; break;
        case Scalar::kU32: number = LoadBigU32(v); value = number; break;
        case Scalar::kI32: number = int32_t(LoadBigU32(v)); value = number; break;
        case Scalar::kF32: value = FloatJson(LoadBigU32(v)); break;
        case Scalar::kAid: value = AidValue(LoadBigU64(v)); break;
        case Scalar::kRgba: value = std::format("#{:02X}{:02X}{:02X}{:02X}", v[0], v[1], v[2], v[3]); break;
        default: break;
      }
      if (!array) scope.values[item.name] = number;
      values.push_back(std::move(value));
    }
    leaf["type"] = array ? std::format("{}[{}]", type.name, count) : std::string(type.name);
    leaf["value"] = array ? std::move(values) : std::move(values[0]);
    fields_.push_back(std::move(leaf));
  }

  nlohmann::json AidValue(uint64_t aid) const {
    if (aid != 0) {
      if (const auto found = aids_.find(aid); found != aids_.end()) return found->second;
    }
    return AidText(aid);
  }

  bool KnownAid(size_t at, size_t end) const {
    if (end - at < 8) return false;
    const uint64_t aid = LoadBigU64(data_.data() + at);
    return aid != 0 && aids_.contains(aid);
  }

  // The length of the text at `at` (its characters before the NUL), 0 when there is none by the loose rule.
  size_t TextAt(size_t at, size_t end) const {
    const auto letter = [](uint8_t c) { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'); };
    if (!letter(data_[at])) return 0;
    size_t length = 0;
    bool lower = false;
    while (at + length < end && data_[at + length] >= 0x20 && data_[at + length] < 0x7F) {
      lower = lower || (data_[at + length] >= 'a' && data_[at + length] <= 'z') || data_[at + length] == '_';
      ++length;
    }
    if (at + length >= end || data_[at + length] != 0 || length < 4) return 0;
    // A word of four letters and digits could be a float; text that short or all capitals needs more to go on.
    if (length < 8 && !lower) return 0;
    return length;
  }

  // The bytes a loose string takes: the largest of 128, 64, 32 and 16 whose bytes after the text are all zero and
  // within `end`, else its text and NUL up to the next whole word.
  size_t TextExtent(size_t at, size_t end, size_t length) const {
    const auto zero = [&](size_t from, size_t to) { return std::all_of(data_.begin() + from, data_.begin() + to, [](uint8_t b) { return b == 0; }); };
    for (const size_t size : {128u, 64u, 32u, 16u}) {
      if (size > length && at + size <= end && zero(at + length, at + size)) return size;
    }
    size_t size = length + 1;
    while (size % 4 != 0 && at + size < end && data_[at + size] == 0) ++size;
    return size;
  }

  enum class WordClass { kZero, kFloat, kNegative, kUnsigned };

  static WordClass ClassOf(uint32_t word) {
    if (word == 0) return WordClass::kZero;
    const uint32_t exponent = (word >> 23) & 0xFF;
    if (exponent >= 100 && exponent <= 160) return WordClass::kFloat;
    if (word >= 0xFFFF0000u) return WordClass::kNegative;
    return WordClass::kUnsigned;
  }

  // The loose rule over [at, end); fields named by their offset from `base` (their record's start).
  void Loose(size_t at, size_t end, size_t base, const std::string& prefix) {
    const auto name = [&](size_t offset) { return std::format("{}+0x{:X}", prefix, offset - base); };
    while (at < end) {
      if (at % 4 != 0 || end - at < 4) {
        // Bytes up to the next whole word: they belong to no word the record has.
        size_t stop = at + 1;
        while (stop < end && stop % 4 != 0) ++stop;
        nlohmann::json values = nlohmann::json::array();
        for (size_t i = at; i < stop; ++i) values.push_back(data_[i]);
        fields_.push_back({{"name", name(at)}, {"type", std::format("u8[{}]", stop - at)}, {"value", std::move(values)}});
        ++loose_;
        at = stop;
        continue;
      }
      if (KnownAid(at, end)) {
        fields_.push_back({{"name", name(at)}, {"type", "aid"}, {"value", AidValue(LoadBigU64(data_.data() + at))}});
        ++loose_;
        at += 8;
        continue;
      }
      if (const size_t length = TextAt(at, end)) {
        const size_t size = TextExtent(at, end, length);
        const std::span<const uint8_t> bytes(data_.data() + at, size);
        nlohmann::json leaf = {{"name", name(at)}};
        if (const std::optional<std::string> text = CleanText(bytes)) {
          leaf["type"] = std::format("char[{}]", size);
          leaf["value"] = *text;
        } else {
          leaf["type"] = std::format("bytes[{}]", size);
          leaf["value"] = Hex(bytes);
        }
        fields_.push_back(std::move(leaf));
        ++loose_;
        at += size;
        continue;
      }
      // A run of words of one class (zeros join it), up to an aid, a string or a word of another class.
      const size_t start = at;
      WordClass run = WordClass::kZero;
      while (at + 4 <= end && at % 4 == 0) {
        if (at > start && (KnownAid(at, end) || TextAt(at, end) != 0)) break;
        const WordClass word = ClassOf(LoadBigU32(data_.data() + at));
        if (word != WordClass::kZero && run != WordClass::kZero && word != run) break;
        if (word != WordClass::kZero) run = word;
        at += 4;
      }
      const size_t words = (at - start) / 4;
      const std::string_view type = run == WordClass::kFloat ? "f32" : run == WordClass::kNegative ? "i32" : "u32";
      nlohmann::json values = nlohmann::json::array();
      for (size_t i = 0; i < words; ++i) {
        const uint32_t word = LoadBigU32(data_.data() + start + 4 * i);
        values.push_back(run == WordClass::kFloat ? FloatJson(word) : run == WordClass::kNegative ? nlohmann::json(int32_t(word)) : nlohmann::json(word));
      }
      nlohmann::json leaf = {{"name", name(start)}, {"type", words == 1 ? std::string(type) : std::format("{}[{}]", type, words)}};
      leaf["value"] = words == 1 ? std::move(values[0]) : std::move(values);
      fields_.push_back(std::move(leaf));
      ++loose_;
    }
  }

  std::span<const uint8_t> data_;
  const AidNames& aids_;
  nlohmann::json fields_ = nlohmann::json::array();
  std::string problem_;
  uint32_t named_ = 0;
  uint32_t loose_ = 0;
};

// ---------------------------------------------------------------------------------------------------------------------
// The converter
// ---------------------------------------------------------------------------------------------------------------------

std::string MiscFile(const CaffOwner& owner) { return std::string(kFolder) + owner.name + ".json"; }

void Plan(const CaffContents& contents, const CaffOwner& owner, std::vector<PlannedFile>& files) {
  if (owner.type == kTypes[0]) files.push_back({MiscFile(owner), owner.name});
}

void Convert(const CaffWork& work, std::vector<ConvertedFile>& files) {
  ConvertedFile file;
  file.file = MiscFile(work.owner);
  file.asset = work.owner.name;
  if (!AllKinds().problem.empty()) {
    file.problem = AllKinds().problem;
    files.push_back(std::move(file));
    return;
  }
  if (work.caff.assets.size() != 1) {
    file.problem = std::format("a misc caff holds {} assets, not one", work.caff.assets.size());
    files.push_back(std::move(file));
    return;
  }
  const AssetReader reader(work.caff, 0);
  const std::span<const uint8_t> data = reader.data();
  const Kind* kind = KindOf(work.owner.name);
  Decoder decoder(data, work.aid_names);
  decoder.Asset(kind != nullptr ? kind->items : std::vector<Item>{});
  if (!decoder.problem().empty()) {
    file.problem = std::format("kind \"{}\": {}", kind->source->name, decoder.problem());
    files.push_back(std::move(file));
    return;
  }
  const std::string_view kind_name = kind != nullptr ? kind->source->name : kLooseKind;
  // The head, then a field a line.
  std::string text = std::format("{{\n \"asset\": {},\n \"aid\": {},\n \"kind\": {},\n \"size\": {},\n \"fields\": [", nlohmann::json(work.owner.name).dump(), nlohmann::json(work.owner.aid).dump(), nlohmann::json(std::string(kind_name)).dump(), data.size());
  const nlohmann::json& fields = decoder.fields();
  for (size_t i = 0; i < fields.size(); ++i) text += std::format("{}\n  {}", i == 0 ? "" : ",", fields[i].dump());
  text += fields.empty() ? "]\n}\n" : "\n ]\n}\n";
  file.bytes.assign(text.begin(), text.end());
  file.facts = {{"asset", work.owner.name}, {"aid", work.owner.aid}, {"kind", kind_name}, {"size", data.size()}, {"named", decoder.named()}, {"loose", decoder.loose()}};
  files.push_back(std::move(file));
}

std::vector<std::string> Columns() { return {"asset", "aid", "kind", "size", "named", "loose"}; }

std::vector<std::string> Row(const nlohmann::json& facts) {
  return {facts.value("asset", ""), facts.value("aid", ""), facts.value("kind", ""), std::to_string(facts.value("size", 0)), std::to_string(facts.value("named", 0)), std::to_string(facts.value("loose", 0))};
}

// The assets of each kind.
void Summarise(std::span<const OutputRecord* const> outputs, ConverterSummary& summary) {
  if (outputs.empty()) return;
  std::map<std::string, uint32_t> kinds;
  uint64_t named = 0, loose = 0;
  for (const OutputRecord* record : outputs) {
    ++kinds[record->facts.value("kind", "")];
    named += record->facts.value("named", 0);
    loose += record->facts.value("loose", 0);
  }
  summary.lines.push_back(std::format("Misc: {} assets in {} kinds, {} named fields and {} typed by their data", outputs.size(), kinds.size(), named, loose));
  summary.notes_title = "misc kinds (assets)";
  for (const auto& [kind, count] : kinds) summary.notes.push_back(std::format("{}: {}", kind, count));
}

}  // namespace

extern const Converter kMiscConverter;
const Converter kMiscConverter{
    .name = "misc",
    .option = "misc",
    .version = kVersion,
    .types = kTypes,
    .plan = Plan,
    .convert = Convert,
    .facts_table = {"misc.csv", Columns, Row},
    .summarise = Summarise,
};

}  // namespace detip::install
