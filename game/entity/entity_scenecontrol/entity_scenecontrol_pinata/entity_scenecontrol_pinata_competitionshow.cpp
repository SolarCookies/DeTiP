// entity_scenecontrol_pinata_competitionshow, native: the pinata competition show scene controller (the judged show:
// its stages and cutscenes, the judges' rounds and their scenes, the competitors' ranks and prizes, the crowd, its
// looping sounds and its results over the session), and the two race helpers the original keeps in the same file.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <iterator>

#include <cstdio>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/audio/audio.h"
#include "game/cam/cam.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_cameratarget/entity_avatar_pinata_competitor_fields.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_common.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_competitionshow.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_competitionshow_lighting.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_credits.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_show_pending.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_show_support.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_support.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/marker/marker.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/obj/obj.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/stats/stats.h"
#include "game/support/support_pinata_competition.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_competition/ui_xui_ingame_competition_lobby_data.h"
#include "lib/anim/anim.h"
#include "lib/crt/crt.h"
#include "ml/ml_fpu.h"
#include "ml/ml_spline.h"
#include "platform/platform_time.h"
#include "platform/platform_win32.h"

namespace detip::native::entity::scenecontrol {

namespace fpu = ml::fpu;

namespace {

// The contender sort's own seed (the word at 0x83DBDBEC, beside the ui system's, which only the show touches): set to
// the player's id as the judges open and advanced by each coin toss of the sort.
uint32_t g_contenderSeed = 0;

using Show = entitySceneControlPinataCompetitionShowInst_s;
using ShowParams = entitySceneControlPinataCompetitionShowParams_s;
using Sound = competitionShowSound_s;

constexpr float kFadeMax = 0.75f;     // 0x8212BF74
constexpr float kAtOnce = 0.001f;     // 0x8204A4A0 (0x3A83126F)

// The race's looping sounds.
constexpr uint32_t kRaceSoundCount = 3;

// The judges' random numbers (the C runtime's LCG).
constexpr uint32_t kSeedMultiplier = 0x19660D;
constexpr uint32_t kSeedIncrement = 0x3C6EF35F;

// The prompts of the hud and the message its choice goes in.
constexpr uint32_t kPromptRace = 22528;
constexpr uint32_t kPromptChoice = 22531;
constexpr uint32_t kPromptDone = 22549;
constexpr uint32_t kMsgHudChoice = 295;
constexpr uint32_t kMsgResult = 454;

// The judge random seed stepped on and turned into [0, 1).
float NextJudgeUnit(Show* show) {
  const uint32_t seed = show->judgeSeed * kSeedMultiplier + kSeedIncrement;
  show->judgeSeed = seed;
  return ml::RandomUnit(seed);
}

// The lobby's slot `index`.
ui::uiCompetitionLobbySlot_s* LobbySlot(ui::uiCompetitionLobby_s* lobby, uint32_t index) {
  return ui::CompetitionLobbyGetSlot(lobby, index);
}

// CompetitionHud__SetButtonPrompt on the prompt of `slot` (its button and its visual).
void SetHudPrompt(ui::uiCompetitionHud_s* hud, uint32_t slot, uint32_t shown, uint32_t key, uint32_t label) {
  ui::CompetitionHud__SetButtonPrompt(hud, ui::CompetitionHudSlotButton(hud, slot), ui::CompetitionHudSlotVisual(hud, slot), shown, key, label);
}

// The three effect references of a judged competitor released.
void ReleaseJudgeEffects(avatar::avatarInst_s* avatar) {
  uint32_t* const refs = entity::entityAvatarPinataCompetitorGetReactionEmitters(avatar);
  for (uint32_t i = 0; i < 3; ++i) {
    const uint32_t ref = refs[i];
    if (ref != 0) {
      avatar::avatarEmitterReleaseFromRef(avatar, ref);
      refs[i] = 0;
    }
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// The looping sounds (stage 1 entity_scenecontrol_pinata_competition_sounds.h, which the race shares)
// ---------------------------------------------------------------------------------------------------------------------

// A looping sound's sfx unit released.
void ReleaseSound(app::appScene_s* scene, Sound* sound) {
  scene::sceneSfxUnitRelease(app::appSceneGetSfxWorkspace(scene), &sound->unit);
}

bool IsPlaying(const Sound* sound) {
  return audio::audioCueGetPlayingStatus(sound->unit.sfxRef) != 0;
}

// Each playing sound of the table whose fade ran out (0 or less) is released; one with more than 0.75 seconds of fade
// left is cut to 0.75.
void EndOrShortenFades(app::appScene_s* scene, Sound* sounds, uint32_t count) {
  for (uint32_t i = 0; i < count; ++i) {
    Sound* const sound = &sounds[i];
    if (!IsPlaying(sound)) {
      continue;
    }
    const float left = sound->fadeLeft;
    if (!(left > 0.0f)) {
      ReleaseSound(scene, sound);
      sound->fadeLeft = 0.0f;
    } else if (!(left <= kFadeMax)) {
      sound->fadeLeft = kFadeMax;
    }
  }
}

// Looping sound `index` of the table starts again: a playing one is released first, the others' fades end or are
// shortened, then the sound is requested at its volume and its fade starts over.
void PlaySound(app::appScene_s* scene, Sound* sounds, uint32_t count, uint32_t index) {
  Sound* const sound = &sounds[index];
  if (IsPlaying(sound)) {
    ReleaseSound(scene, sound);
    sound->fadeLeft = 0.0f;
  }
  EndOrShortenFades(scene, sounds, count);
  const float volume = sound->volume;
  scene::sceneSfxUnitRequestHash(app::appSceneGetSfxWorkspace(scene), &sound->unit, 0, nullptr, &sound->token, 4, nullptr, 0, volume);
  sound->fadeLeft = sound->fadeLength;
}

// Each playing sound's fade runs down by the scene's step (none while its time stands still or is NaN); a sound whose
// fade ran out is released, the others take the fade curve's volume times their own, at most 1.
void TickSounds(app::appScene_s* scene, Sound* sounds, uint32_t count) {
  static constexpr float kFadeCurve[6] = {1.0f, 1.0f, 1.0f, 0.95f, 0.7f, 0.0f};  // 0x821302A0
  const float step = SceneStepWhileRunning(scene);
  for (uint32_t i = 0; i < count; ++i) {
    Sound* const sound = &sounds[i];
    if (!IsPlaying(sound)) {
      continue;
    }
    const float left = sound->fadeLeft - step;
    sound->fadeLeft = left;
    if (!(left > 0.0f)) {
      if (IsPlaying(sound)) {
        ReleaseSound(scene, sound);
        sound->fadeLeft = 0.0f;
      }
      continue;
    }
    const float curve = ml::mlSplineCatmullRom(6, 1.0f - left / sound->fadeLength, kFadeCurve, 0);
    float volume = curve * sound->volume;
    volume = std::min(1.0f, volume);
    sound->unit.runTimeVolumeScale = volume;
  }
}

// The hud's choice message (295): a choice of 2 for 22531 or 1 for 22528 by the player, its other fields 0, 1, 1.
void SendHudChoice(ui::uiXuiObject_s* target, uint32_t prompt, uint32_t player) {
  ui::uiHudChoice_s choice;
  ui::uiMsgHudChoice_s msg;
  obj::objMsgInit(&msg.header, kMsgHudChoice);
  msg.player = static_cast<uint8_t>(player);
  choice.unknown_04 = 0;
  choice.choice = prompt == kPromptChoice ? 2u : 1u;
  choice.unknown_08 = 1;
  choice.unknown_0C = 1;
  msg.choice = &choice;
  msg.unknown_08 = 0;
  msg.unknown_0C = 0;
  ui::uiXuiObjectSendMessage(target, &msg.header);
}

}  // namespace

// meGetSize(sizeInfo): an instance is 2264 bytes on the guest, its parameters 960.
void entitySceneControlPinataCompetitionShow_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  SetClassSizes<Show, ShowParams>(sizeInfo);
}
DETIP_NATIVE(sub_823B7698, entitySceneControlPinataCompetitionShow_meGetSize);

// entitySceneControlPinataCompetitionShowClassFuncGet(): the class table, filled on the first call: the scene
// controller's functions, then the class's own (its scene pass at +0xB4 the pre tiling draw of its spot lights' shadows).
obj::objFunc_s* entitySceneControlPinataCompetitionShowClassFuncGet() {
  static SceneControlClassTable table = MakeClassTable();
  return SceneControlClassFuncGet(table, [](scene::sceneControlObjFunc_s& funcs) {
    funcs.__objFunc.getSize = entitySceneControlPinataCompetitionShow_meGetSize;
    funcs.__objFunc.constructor = ConstructSlot<entitySceneControlPinataCompetitionShow_meInstConstruct>;
    funcs.__objFunc.destructor = DestructSlot<entitySceneControlPinataCompetitionShow_meInstDestruct>;
    funcs.__objFunc.message = MessageSlot<entitySceneControlPinataCompetitionShow_meInstMessage>;
    funcs.tick = TickSlot<entitySceneControlPinataCompetitionShow_meInstTick>;
    funcs.draw = NullDraw;
    funcs.unknown_B4 = entitySceneControlPinataCompetitionShow_meInstPreTilingDraw;
  });
}
DETIP_NATIVE(sub_823B76B0, entitySceneControlPinataCompetitionShowClassFuncGet);

// competitionRace2Finish(race): the race ends (mode 7), its sounds stop or fade out shortly, the border goes to sub
// state 6 and the hud's button prompts are reset.
void competitionRace2Finish(entitySceneControlPinataCompetitionRace2Inst_s* race) {
  meSetRaceMode(race, 7);
  EndOrShortenFades(entitySceneControlPinataCompetitionRace2GetScene(race), entitySceneControlPinataCompetitionRace2GetSounds(race), kRaceSoundCount);
  creditsBorderSetSubState6();
  ui::CompetitionHud__ResetButtonPrompts(entitySceneControlPinataCompetitionRace2GetHud(race));
}
DETIP_NATIVE(sub_823B75F0, competitionRace2Finish);

// competitionRace2ButtonPromptCallback(race, prompt, player): the hud's button prompts: 22531 and 22528 send the hud
// message 295 for the player (a choice of 2 or 1); 22549 from the local player finishes the race and, on the host,
// tells the session (message 439 with the player's session key, -1 without one). (The original hands back what its
// last call left in r3.)
void competitionRace2ButtonPromptCallback(entitySceneControlPinataCompetitionRace2Inst_s* race, uint32_t prompt, uint32_t player) {
  constexpr uint32_t kMsgRaceFinished = 439;
  if (prompt == kPromptChoice || prompt == kPromptRace) {
    SendHudChoice(entitySceneControlPinataCompetitionRace2GetResults(race), prompt, player);
    return;
  }
  if (prompt != kPromptDone || ui::uiSystemInstGetUserIndex() != player) {
    return;
  }
  competitionRace2Finish(race);
  if (live::liveSessionInstIsClient(1) != 0) {
    return;
  }
  const uint32_t local = ui::uiSystemInstGetUserIndex();
  const uint32_t key = live::liveUserGroupIsSignedIn(local) != 0 ? live::liveUserGroupGetSessionKey(local, 1) : 0xFFFFFFFFu;
  uint8_t data[4] = {};
  data[0] = static_cast<uint8_t>(key);
  live::liveSessionSendMessage(1, 2, 0xFFFFFFFFu, 1, kMsgRaceFinished, 4, data, nullptr, 0);
}
DETIP_NATIVE(sub_823B7470, competitionRace2ButtonPromptCallback);

// competitionShowSoundPlay(show, index): looping sound `index` of the show starts again.
void competitionShowSoundPlay(Show* show, uint32_t index) {
  PlaySound(show->base.scene, show->sounds, kShowSoundCount, index);
}
DETIP_NATIVE(sub_823B8E38, competitionShowSoundPlay);

// competitionShowSoundsTick(show): the show's looping sounds fade.
void competitionShowSoundsTick(Show* show) {
  TickSounds(show->base.scene, show->sounds, kShowSoundCount);
}
DETIP_NATIVE(sub_823B8F28, competitionShowSoundsTick);

// competitionShowSendResult(show): the show's result (its round and mode) sent as message 454 (channel 4) to each
// connected member of the running session (in state 2, 3 or 4).
void competitionShowSendResult(Show* show) {
  competitionShowResult_s data;
  data.round = static_cast<int32_t>(show->round);
  data.mode = static_cast<int32_t>(show->mode);
  live::liveSession_s* const session = live::liveSessionsGetShow();
  if (session == nullptr) {
    return;
  }
  const int32_t state = live::liveSessionGetState(session);
  if (state != 2 && state != 4 && state != 3) {
    return;
  }
  const int32_t count = live::liveSessionGetMemberCount(session);
  live::liveSessionGroup_s* const members = live::liveSessionGetMembers(session);
  for (int32_t i = 0; i < count; ++i) {
    const uint8_t member = live::liveSessionGetMemberSlot(session, static_cast<uint32_t>(i));
    if (live::liveSessionGroupIsConnected(members, static_cast<int8_t>(member)) == 0) {
      continue;
    }
    auto* const address = reinterpret_cast<live::liveMsgAddress_s*>(live::liveSessionGroupGetAddress(members, member));  // the outbox's view of the address
    if (address == nullptr) {
      continue;
    }
    // The member's address is game/live's network address (live_access.cpp hands it out under this module's name).
    live::liveMsgsOutboxSendEx(nullptr, 101, 1, kMsgResult, 4, &data, nullptr, 0, reinterpret_cast<const live::liveNetworkAddress_s*>(address), 0, 1, 0, 0);
  }
}
DETIP_NATIVE(sub_823B9D60, competitionShowSendResult);

// competitionShowLiveMessageHandler(sender, msg, size, address, show): message 454 brings a result (8 bytes), kept at the end of
// the show's result list. Returns 0.
uint32_t competitionShowLiveMessageHandler([[maybe_unused]] live::liveSessionUser_s* sender, const uint8_t* msg, uint32_t size, [[maybe_unused]] const live::liveNetworkAddress_s* address, void* context) {
  auto* const show = static_cast<Show*>(context);
  competitionShowResult_s result;
  live::netPackInstCompressFrom(live::liveMsgsGetNetPack(), msg, &result, 0, size);
  if ((static_cast<uint32_t>(result.round) & 0xFFFFu) != kMsgResult) {
    return 0;
  }
  live::liveMsgsInstUnpackUsingStaticBufferForEx(msg, &result, nullptr, nullptr, size);
  void* const block = ds::dsList2Insert(&show->results);
  if (block != &result) {
    std::memcpy(block, &result, sizeof(result));
  }
  return 0;
}
DETIP_NATIVE(sub_823B9E58, competitionShowLiveMessageHandler);

// competitionShowPickFromList(list, out): a random name of an asset list (up to 128) copied to out (128 characters).
void competitionShowPickFromList(const char* list, char* out) {
  asset::assetIdArray_s* const names = asset::assetIdArrayAllocX(128, 0);
  asset::assetDbGetList(names, list);
  const int32_t count = static_cast<int32_t>(names->aidList.listSize);
  const float unit = ml::mlRndInstStepOneToTwo(ml::mlRndGetGlobalPtr()) - 1.0f;
  const float scale = static_cast<float>(count);
  const uint32_t pick = static_cast<uint32_t>(fpu::ConvertToInt32TowardZero(static_cast<double>(unit * scale)));
  const char* const name = reinterpret_cast<const char*>(names->aidList.base.get() + pick * names->aidList.blockSize);
  std::size_t i = 0;
  for (; i < 127 && name[i] != '\0'; ++i) {
    out[i] = name[i];
  }
  out[i] = '\0';
  asset::assetIdArrayFree(names);
}
DETIP_NATIVE(sub_823BA7C0, competitionShowPickFromList);

// competitionShowTickCutscene(show): the show's cutscene runs on by the scene's step; once it reached its end the show
// moves to its next stage, plays its stage again unless that is stage 5, or after stage 5 goes to mode 8 once no ui
// scene is up.
void competitionShowTickCutscene(Show* show) {
  const float step = SceneStep(show->base.scene);
  cutscene::cutsceneStackNode_s* const cutscene = show->cutscene;
  if (cutscene != nullptr) {
    cutscene::cutsceneInstTick(cutscene, &show->camera, step);
  }
  cutscene::cutsceneStackNode_s* const current = show->cutscene;
  if (cutscene::cutsceneInstGetTime(current) < cutscene::cutsceneInstGetLength(current)) {
    return;
  }
  const uint32_t next = show->nextStage;
  const uint32_t stage = show->stage;
  if (next != stage) {
    competitionShowSetStage(show, next);
    return;
  }
  if (static_cast<int32_t>(stage) != 5) {
    competitionShowSetStage(show, stage);
    return;
  }
  if (*game::gameLiveSessionPropertiesMode() == 0 && ui::uiXuiSystemGetActiveScene(ui::uiSystemInstGetXuiSystem()) == -1) {
    meSetShowMode(show, 8);
  }
}
DETIP_NATIVE(sub_823BA898, competitionShowTickCutscene);

namespace {

// The contender sort's coin toss: its own seed advanced, a random 0 or 1 from it (0 is "not above").
bool ContenderCoinToss() {
  const uint32_t seed = g_contenderSeed * 1664525u + 1013904223u;
  g_contenderSeed = seed;
  return static_cast<int32_t>(ml::RandomUnit(seed) * 2.0f) > 0;
}

const competitionShowEntry_s* EntryOf(const void* slot) {
  return static_cast<const Ptr<competitionShowEntry_s>*>(slot)->get();
}

}  // namespace

// entitySceneControlPinataCompetitionShow_meSortContenderList_GreatestComparisonValue(a, b): the contenders' sort,
// highest value (unsigned) first; on a tie the one with no tag match first, a coin toss between two alike.
int32_t entitySceneControlPinataCompetitionShow_meSortContenderList_GreatestComparisonValue(const void* a, const void* b) {
  const competitionShowEntry_s* const first = EntryOf(a);
  const competitionShowEntry_s* const second = EntryOf(b);
  if (first->value != second->value) {
    return first->value < second->value ? 1 : -1;
  }
  const bool firstFlagged = first->tagMatch != 0;
  const bool secondFlagged = second->tagMatch != 0;
  if (firstFlagged != secondFlagged) {
    return firstFlagged ? 1 : -1;
  }
  return ContenderCoinToss() ? 1 : -1;
}
DETIP_NATIVE(sub_823BB478, entitySceneControlPinataCompetitionShow_meSortContenderList_GreatestComparisonValue);

// entitySceneControlPinataCompetitionShow_meSortContenderList_LeastComparisonValue(a, b): as the greatest sort, lowest
// value first and the one with a tag match first on a tie.
int32_t entitySceneControlPinataCompetitionShow_meSortContenderList_LeastComparisonValue(const void* a, const void* b) {
  const competitionShowEntry_s* const first = EntryOf(a);
  const competitionShowEntry_s* const second = EntryOf(b);
  if (first->value != second->value) {
    return first->value < second->value ? -1 : 1;
  }
  const bool firstFlagged = first->tagMatch != 0;
  const bool secondFlagged = second->tagMatch != 0;
  if (firstFlagged != secondFlagged) {
    return firstFlagged ? -1 : 1;
  }
  return ContenderCoinToss() ? 1 : -1;
}
DETIP_NATIVE(sub_823BB530, entitySceneControlPinataCompetitionShow_meSortContenderList_LeastComparisonValue);

namespace {

// The first marker of a type in a list (the first one when it is one), null when the list is empty.
marker::marker_Common_Structure_s* FirstMarkerOfType(marker::markerList_s* markers, uint32_t type) {
  if (markers->numMarkers == 0) {
    return nullptr;
  }
  marker::marker_Common_Structure_s* const first = marker::markerListGetFirst(markers);
  return first->markerId == type ? first : marker::markerListGetNextOfType(markers, first, type);
}

// The scene's marker list.
marker::markerList_s* SceneMarkers(app::appScene_s* scene) {
  return scene::sceneMarkerWorkspaceGetList(app::appSceneGetMarkers(scene));
}

}  // namespace

// meAddContender(show, markers): every marker of type 39 in the list becomes a contender spot of the show: its
// position and direction, its name and its rank.
void meAddContender(Show* show, marker::markerList_s* markers) {
  constexpr uint32_t kMarkerContender = 39;
  if (markers->numMarkers == 0) {
    return;
  }
  auto* marker = reinterpret_cast<competitionShowContenderMarker_s*>(FirstMarkerOfType(markers, kMarkerContender));
  while (marker != nullptr) {
    auto* const spot = static_cast<competitionShowContender_s*>(List2AddBlock(&show->contenders));
    spot->pos = marker->common.pos;
    spot->dir = {marker->common.pyr.p, marker->common.pyr.y, marker->common.pyr.r};
    char name[128];
    asset::assetIdGetNameCopy(name, marker->nameAid);
    CopyName(spot->name, name);
    spot->rank = marker->rank;
    marker = reinterpret_cast<competitionShowContenderMarker_s*>(marker::markerListGetNextOfType(markers, &marker->common, kMarkerContender));
  }
}
DETIP_NATIVE(sub_823BB0B0, meAddContender);

namespace {

// glModelTexOverrideFree, inlined: the model's texture mapping gets its own texture back, the override is freed.
void FreeTexOverrides(ds::dsList2_s& list) {
  uint8_t* const top = list.top;
  if (top == list.base.get()) {
    return;
  }
  for (uint8_t* entry = list.base; entry < top; entry += sizeof(Ptr<gl::glModelTexOverride_s>)) {
    Ptr<gl::glModelTexOverride_s>& slot = *reinterpret_cast<Ptr<gl::glModelTexOverride_s>*>(entry);
    RestoreAndFreeTexOverride(slot);
    slot = nullptr;
  }
}

}  // namespace

// entitySceneControlPinataCompetitionShow_meInstDestruct(inst): the contender list and the live message handler go,
// the show's camera is disconnected and the audio distance goes back to the weather's. The result lists go; each
// texture override of the crowd is put back and freed, and the four icon assets are closed.
void entitySceneControlPinataCompetitionShow_meInstDestruct(Show* inst) {
  ds::dsList2Destruct(&inst->contenders);
  live::liveMsgsInboxUnregisterHandler(inst->liveHandler);
  inst->liveHandler = 0;
  cam::camManDisconnect(&inst->camera);
  audio::audioWorkspaceSetDistanceScalar(0, audio::audioMainGetDistanceScalar());
  ds::dsList2Destruct(&inst->results);
  ds::dsList2Destruct(&inst->lobbyTextures);
  FreeTexOverrides(inst->textures);
  ds::dsList2Destruct(&inst->textures);
  for (Ptr<void>& icon : inst->statsIcons) {
    if (icon != nullptr) {
      asset::assetManCloseData(icon);
      icon = nullptr;
    }
  }
}
DETIP_NATIVE(sub_823B7FC8, entitySceneControlPinataCompetitionShow_meInstDestruct);

// entitySceneControlPinataCompetitionShow_meInstMessage(inst, msg): the controller starting (163) creates the
// competitors, contender spots and crowd from the scene's markers, starts at stage 1 and clears the darkness tint; a
// lobby slot's label changing (128, for a player) frees that slot's texture overrides; the scene ending (167) pops the
// show's tune, releases its playing sounds and restores the textures; 711 frees every lobby texture override; and 181
// closes the show's four scenes and the results scene. Every message then goes to the scene controller.
void entitySceneControlPinataCompetitionShow_meInstMessage(Show* inst, obj::objMsg_s* msg) {
  constexpr uint32_t kMsgLobbyLabel = 128;
  constexpr uint32_t kMsgStarted = 163;
  constexpr uint32_t kMsgEnded = 167;
  constexpr uint32_t kMsgCloseScenes = 181;
  constexpr uint32_t kMsgFreeLobbyTextures = 711;
  switch (static_cast<int32_t>(msg->id)) {
    case kMsgStarted: {
      marker::markerList_s* const markers = SceneMarkers(inst->base.scene);
      competitionShowCreateCompetitors(inst, markers);
      meAddContender(inst, markers);
      competitionShowCreateCrowd(inst, markers);
      competitionShowSetStage(inst, 1);
      post::postSetDarknessTint(0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0);
      break;
    }
    case kMsgLobbyLabel: {
      const auto* const label = AsMsg<ui::uiMsgLobbyLabel_s>(msg);
      if (label->forPlayer != 1) {
        break;
      }
      ui::uiCompetitionLobby_s* const lobby = support::supportPinataCompetitionGetLobby();
      if (lobby == nullptr) {
        break;
      }
      const void* const texture = ui::CompetitionLobby_meSlotLabelTexture(lobby, static_cast<int32_t>(static_cast<int8_t>(label->slot)));
      if (texture == nullptr) {
        break;
      }
      ds::dsList2_s* const list = &inst->lobbyTextures;
      uint8_t* top = inst->lobbyTextures.top;
      app::appScene_s* const scene = inst->base.scene;
      for (uint8_t* entry = inst->lobbyTextures.base; entry < top; entry += sizeof(Ptr<gl::glModelTexOverride_s>)) {
        gl::glModelTexOverride_s* const texOverride = *reinterpret_cast<Ptr<gl::glModelTexOverride_s>*>(entry);
        if (texture != texOverride->texture.get()) {
          continue;
        }
        scene::sceneMainPinataStallUntilGraphicsThreadIdle(scene);
        gl::glModelTexOverrideReplaceTexture(texOverride, nullptr, 0);
        gl::glMemFree(texOverride);
        ds::dsList2RemoveBlock(list, entry);
        entry -= sizeof(Ptr<gl::glModelTexOverride_s>);
        top -= sizeof(Ptr<gl::glModelTexOverride_s>);
      }
      break;
    }
    case kMsgEnded: {
      app::appScene_s* const scene = inst->base.scene;
      scene::sceneStreamWorkspace_s* const streams = app::appSceneGetStreams(scene);
      if (scene::sceneStreamGetTuneCount(streams) != 0) {
        scene::mePopRefAtHeadOfStack(streams, scene::sceneStreamGetTuneStack(streams));
      }
      inst->tuneRef = -1;
      for (Sound& sound : inst->sounds) {
        if (IsPlaying(&sound)) {
          ReleaseSound(scene, &sound);
          sound.fadeLeft = 0.0f;
        }
      }
      creditsRestoreTextures(inst);
      break;
    }
    case kMsgFreeLobbyTextures: {
      ds::dsList2_s& list = inst->lobbyTextures;
      if (list.top.get() == list.base.get()) {
        break;
      }
      scene::sceneMainPinataStallUntilGraphicsThreadIdle(inst->base.scene);
      uint8_t* const top = list.top;
      for (uint8_t* entry = list.base; entry < top; entry += sizeof(Ptr<gl::glModelTexOverride_s>)) {
        Ptr<gl::glModelTexOverride_s>& slot = *reinterpret_cast<Ptr<gl::glModelTexOverride_s>*>(entry);
        gl::glModelTexOverrideReplaceTexture(slot, nullptr, 0);
        gl::glMemFree(slot);
        slot = nullptr;
      }
      list.listSize = 0;
      list.top = list.base.get();
      break;
    }
    case kMsgCloseScenes: {
      // Each scene closed and forgotten.
      ui::uiXuiSceneClose(reinterpret_cast<ui::uiXuiObject_s*>(inst->judgePanel.get()), 0);
      inst->judgePanel = nullptr;
      ui::uiXuiSceneClose(reinterpret_cast<ui::uiXuiObject_s*>(inst->judgeQueue.get()), 0);
      inst->judgeQueue = nullptr;
      ui::uiXuiSceneClose(reinterpret_cast<ui::uiXuiObject_s*>(inst->scores.get()), 0);
      inst->scores = nullptr;
      ui::uiXuiSceneClose(reinterpret_cast<ui::uiXuiObject_s*>(inst->hud.get()), 0);
      inst->hud = nullptr;
      ui::uiXuiObject_s* const hud = inst->hudScene;
      if (hud == nullptr) {
        break;
      }
      ui::XuiClass_Scene___MeCloseFromHandle(reinterpret_cast<ui::uiXuiScene_s*>(hud));  // the hud object is its scene
      const uint32_t object = ui::uiXuiObjectGetSceneObject(hud);
      if (object != 0) {
        ui::uiXuiSceneInterruptTransitions(object);
        ui::uiXuiDestroyObject(object);
      }
      inst->hudScene = nullptr;
      break;
    }
    default:
      break;
  }
  scene::_sceneControlObjMessageHandler(&inst->base, msg);
}
DETIP_NATIVE(sub_823B8100, entitySceneControlPinataCompetitionShow_meInstMessage);

// entitySceneControlPinataCompetitionShow_meInstTick(inst): the cutscene runs on; the results the host sent are
// consumed (an older one dropped, the current one ending this mode's wait at once); then the mode waits for its timer:
// the show's start (3, once judging is on), the judge queue (4), the panel's even states (5 and 6) and each round's end
// (7), which clears the round's button prompt and starts the next round or, after the fifth, awards the results. Then
// the sounds tick and the clock steps on.
void entitySceneControlPinataCompetitionShow_meInstTick(Show* inst) {
  competitionShowTickCutscene(inst);
  ds::dsList2_s* const results = &inst->results;
  uint8_t* entry = inst->results.base;
  while (entry < inst->results.top.get()) {
    const auto* const result = reinterpret_cast<const competitionShowResult_s*>(entry);
    const int32_t round = result->round;
    bool drop = false;
    if (round == static_cast<int32_t>(inst->round)) {
      const int32_t mode = result->mode;
      if (mode == static_cast<int32_t>(inst->mode)) {
        inst->timer = kAtOnce;
        drop = true;
      } else {
        drop = mode < static_cast<int32_t>(inst->mode);
      }
    } else {
      drop = round < static_cast<int32_t>(inst->round);
    }
    if (drop) {
      ds::dsList2RemoveBlockQuick(results, entry);
      entry -= inst->results.blockSize;
    }
    entry += inst->results.blockSize;
  }
  player::playerTickPresenceOfActivePlayer();
  const auto timerDone = [&] { return scene::sceneTimerCountDown(app::appSceneGetTime(inst->base.scene), &inst->timer) != 0; };
  const auto panelEven = [&] { return ui::ShowJudge__MeIsStateEven(inst->judgePanel) != 0; };
  switch (inst->mode) {
    case 3:
      if (inst->judgingOn != 0 && timerDone()) {
        meSetShowMode(inst, 4);
      }
      break;
    case 4:
      if (ui::uiShowJudgeQueueGetState(inst->judgeQueue) == 2 && timerDone()) {
        meSetShowMode(inst, 5);
      }
      break;
    case 5:
      if (panelEven() && timerDone()) {
        meSetShowMode(inst, 6);
      }
      break;
    case 6:
      if (panelEven() && timerDone()) {
        meSetShowMode(inst, 7);
      }
      break;
    case 7: {
      if (!panelEven() || !timerDone()) {
        break;
      }
      const int32_t round = static_cast<int32_t>(inst->round);
      if (round < 4) {
        SetHudPrompt(inst->hud, static_cast<uint32_t>(round), 0, kPromptRace, 0);
      }
      const int32_t next = static_cast<int32_t>(inst->round) + 1;
      inst->round = static_cast<uint32_t>(next);
      uint32_t stage = 5;
      if (next < 5) {
        meSetShowMode(inst, 4);
        stage = 3;
      } else {
        ui::ShowJudgeQueue__MeNextJudge(inst->judgeQueue);
        competitionShowAwardResults(inst);
      }
      competitionShowSetStage(inst, stage);
      break;
    }
    default:
      break;
  }
  competitionShowSoundsTick(inst);
  SceneControlTick(&inst->base, SceneStep(inst->base.scene));
}
DETIP_NATIVE(sub_823B83F8, entitySceneControlPinataCompetitionShow_meInstTick);

// meSetShowMode(show, mode): a new mode clears the current round's button prompt, then starts: the show (3, its time
// set, the judges' seed drawn unless fixed, the judge selection opened and the contender seed taken from the session's
// user), the next judge (4, stage 3), the judging (5: the judge queue's visuals, the panel's judge and the competitors'
// cheers), the scores (6: the panel steps on and the competitors are disappointed), the result (7: the contenders
// sorted, each competitor cheering or disappointed by its rank, a random judge's pick shown, stage 4 and the effect over
// the chosen contender spots) and the results (8: the local player's prompt to go on).
void meSetShowMode(Show* show, uint32_t mode) {
  if (mode == show->mode) {
    return;
  }
  ui::uiCompetitionHud_s* const hud = show->hud;
  if (hud != nullptr && static_cast<int32_t>(show->round) < 4) {
    SetHudPrompt(hud, show->round, 0, kPromptRace, 0);
  }
  show->mode = mode;
  switch (mode) {
    case 3: {
      show->timer = show->modeTimes[0];
      uint32_t seed = support::supportPinataCompetitionGetWorkspace()->shared[support::kCompetitionSharedJudgeSeed];
      if (seed == 0) {
        // The low word of the performance counter less the one taken at start up.
        seed = static_cast<uint32_t>(platform::PerformanceCounterSinceStart());
      }
      show->judgeSeed = seed;
      competitionShowOpenJudgeSelection(show);
      const uint32_t user = live::liveSessionGetLocalUserKey(live::liveSessionsGetShow());
      if (live::liveSessionGroupUserIsSet(1, user) != 0) {
        // The original sets no r4 for the second call: it is still the user key passed to IsSet, a leaf that leaves r4
        // alone.
        g_contenderSeed = static_cast<uint32_t>(live::liveSessionGroupUserGetId(1, user));
      }
      return;
    }
    case 4:
      show->timer = show->modeTimes[1];
      ui::ShowJudgeQueue__MeNextJudge(show->judgeQueue);
      show->nextStage = 3;
      return;
    case 5: {
      ui::uiShowJudgeQueue_s* const judge = show->judgeQueue;
      show->timer = show->modeTimes[2];
      ui::uiShowJudgeQueueSetState(judge, 3);
      char16_t from[20];
      char16_t to[20];
      const int32_t number = ui::uiShowJudgeQueueGetJudge(judge);
      gl::glStringUnicodePrintf(from, 20, u"Judge%iGo", number);  // 0x82BA1428
      gl::glStringUnicodePrintf(to, 20, u"EndJudge%iGo", number);
      ui::uiXuiControlPlayVisualRangeEx(ui::uiShowJudgeQueueGetControl(judge), from, nullptr, to, 1);
      ui::ShowJudge__SetJudge(ui::uiShowJudgeQueueGetPanel(judge), ui::uiShowJudgeQueueGetCharacters(judge)[number]);
      for (competitionShowEntry_s& entry : show->entries) {
        avatar::avatarInst_s* const avatar = entry.avatar;
        ReleaseJudgeEffects(avatar);
        entity::entityAvatarPinataCompetitorSetState(avatar, 7);
        entity::entityAvatarPinataCompetitor_mePlayRandomCheer(avatar);
      }
      return;
    }
    case 6: {
      show->timer = show->modeTimes[4];
      ui::uiShowJudge_s* const panel = show->judgePanel;
      if (ui::ShowJudge__MeIsStateEven(panel) != 0) {
        ui::ShowJudge__SetState(panel, ui::uiShowJudgeGetState(panel) + 1);
      }
      for (competitionShowEntry_s& entry : show->entries) {
        avatar::avatarInst_s* const avatar = entry.avatar;
        ReleaseJudgeEffects(avatar);
        entity::entityAvatarPinataCompetitorSetState(avatar, 9);
        entity::entityAvatarPinataCompetitor_mePlayRandomDisappointment(avatar);
      }
      return;
    }
    case 7: {
      show->timer = show->modeTimes[3];
      entitySceneControlPinataCompetitionShow_meSortContenderList(show);
      for (competitionShowEntry_s& entry : show->entries) {
        const uint32_t rank = entry.rank;
        avatar::avatarInst_s* const avatar = entry.avatar;
        ReleaseJudgeEffects(avatar);
        if (rank == 1) {
          entity::entityAvatarPinataCompetitorSetState(avatar, 10);
          entity::entityAvatarPinataCompetitor_meCheer(avatar);
        } else if (rank == 4) {
          entity::entityAvatarPinataCompetitorSetState(avatar, 11);
          entity::entityAvatarPinataCompetitor_meDisappoint(avatar);
        } else {
          entity::entityAvatarPinataCompetitorSetState(avatar, 7);
          entity::entityAvatarPinataCompetitor_mePlayRandomCheer(avatar);
        }
      }
      const uint32_t pick = static_cast<uint32_t>(static_cast<int32_t>(NextJudgeUnit(show) * 3.0f));
      if (pick < 1) {
        show->winner = 0;
      } else if (pick == 1) {
        show->winner = static_cast<uint32_t>(static_cast<int32_t>(NextJudgeUnit(show) * 2.0f + 1.0f));
      } else if (pick < 3) {
        show->winner = 3;
      }
      const uint32_t rank = show->entries[show->winner].rank;
      const uint32_t state = rank == 1 ? 5u : rank == 4 ? 9u : 7u;
      ui::ShowJudge__SetState(show->judgePanel, state);
      competitionShowSetStage(show, 4);
      show->rank = show->winner;
      uint8_t aid[8];
      for (uint8_t* at = show->contenders.base; at < show->contenders.top.get(); at += show->contenders.blockSize) {
        const auto* const spot = reinterpret_cast<const competitionShowContender_s*>(at);
        if (spot->rank != static_cast<int32_t>(show->rank)) {
          continue;
        }
        asset::statsCommonGetStatsAidFromTag(spot->name, aid);
        support::supportFxNextGenQuickPosRotScale(show->base.scene, aid, &spot->pos, reinterpret_cast<const ml::mlRot_s*>(&spot->dir), 1.0f);
      }
      return;
    }
    case 8: {
      ui::uiCompetitionLobby_s* const lobby = support::supportPinataCompetitionGetLobby();
      competitionShowShowResults(show);
      if (lobby == nullptr) {
        return;
      }
      const uint32_t user = ui::uiSystemInstGetUserIndex();
      for (uint32_t i = 0; i < 4; ++i) {
        if (ui::CompetitionLobbySlotGetUser(LobbySlot(lobby, i)) != user) {
          continue;
        }
        ui::uiCompetitionLobbySlot_s* const slot = LobbySlot(support::supportPinataCompetitionGetLobby(), i);
        const uint32_t shown = ui::CompetitionLobbySlotGetPlayer(slot) > -1 ? 1u : 0u;
        SetHudPrompt(show->hud, i, shown, kPromptDone, 8);
        return;
      }
      return;
    }
    default:
      return;
  }
}
DETIP_NATIVE(sub_823B9030, meSetShowMode);

// competitionShowJudgeStateCallback(show, judge, state): the panel's states show on the scores' judge talk (2 the
// judge's line, 4 to 10 the round's group), the local round's button prompt is set (shown on those states while its slot
// has a player) and from state 6 on each competitor's slider moves on by its points.
void competitionShowJudgeStateCallback(void* context, uint32_t judge, uint32_t state) {
  auto* const show = static_cast<Show*>(context);
  const uint32_t round = show->round;
  uint32_t text = judge;
  uint32_t kind = 0;
  bool prompt = true;
  bool sliders = false;
  switch (state) {
    case 2:
      kind = 1;
      text = static_cast<uint32_t>(show->roundCharacters[round]) + 382;
      break;
    case 4:
    case 6:
    case 8:
    case 10:
      kind = state / 2;
      sliders = state != 4;
      text = show->resolvedCharacters[round];
      break;
    default:
      prompt = false;
      break;
  }
  ui::JudgeTalk__SetText(show->scores, text, kind);
  ui::uiCompetitionLobby_s* const lobby = support::supportPinataCompetitionGetLobby();
  uint32_t slot = show->round;
  if (static_cast<int32_t>(slot) >= 4 || !(ui::CompetitionLobbySlotGetPlayer(LobbySlot(lobby, slot)) > -1)) {
    slot = 0;
  }
  ui::uiCompetitionHud_s* const hud = show->hud;
  uint32_t shown = 0;
  if (prompt) {
    shown = ui::CompetitionLobbySlotGetPlayer(LobbySlot(lobby, slot)) > -1 ? 1u : 0u;
  }
  SetHudPrompt(hud, slot, shown, kPromptRace, 5);
  if (!sliders) {
    return;
  }
  // Retail quirk: the slider's value starts from a frame word that is never set when the first slider is not found, and
  // carries on from the last slider found; natively it starts from 0.
  uint32_t value = 0;
  for (const competitionShowEntry_s& entry : show->entries) {
    uint32_t* const slider = ui::CompetitionHudSlotMeter(show->hud, entry.slider);
    const uint32_t points = entry.points;
    const uint32_t handle = *slider;
    if (handle != 0) {
      const uint32_t found = ui::uiXuiSliderValueOf(handle);
      if (found != 0xFFFFFFFFu) {
        value = found;
      }
    }
    value += points;
    ui::CXuiSlider__SetValue(slider, value);
  }
}
DETIP_NATIVE(sub_823B9698, competitionShowJudgeStateCallback);

// competitionShowJudgeEventCallback(show, value, event): the judges' events: a buzz for 0 to 4, the verdict's music (6:
// the ruffian's for an animal in states 390 to 393, 402, 403 or 420, else the normal one), the drum roll (8), the three
// results with their sting (10, 12 and 14), and a random comment (15, one in nine).
void competitionShowJudgeEventCallback(void* context, uint32_t value, uint32_t event) {
  constexpr float kCommentVolume = 0.7f;  // 0x8204E438 (0x3F333333)
  auto* const show = static_cast<Show*>(context);
  const auto oneShot = [&](const uint32_t* token, float volume) { scene::sceneSfxOneShotHash(show->base.scene, token, nullptr, nullptr, volume); };
  switch (event) {
    case 0:
    case 1:
    case 2:
    case 3:
    case 4:
      oneShot(&show->buzzToken, 1.0f);
      return;
    case 6: {
      const int32_t state = static_cast<int32_t>(value);
      const bool ruffian = (state >= 390 && state <= 393) || state == 403 || state == 420 || state == 402;
      competitionShowSoundPlay(show, ruffian ? 6u : 5u);
      return;
    }
    case 8:
      competitionShowSoundPlay(show, 1);
      return;
    case 10:
    case 12:
    case 14:
      competitionShowSoundPlay(show, event == 10 ? 2u : event == 12 ? 4u : 3u);
      oneShot(&show->stingToken, 1.0f);
      return;
    case 15: {
      const float unit = NextJudgeUnit(show);
      if (static_cast<int32_t>(unit * 9.0f + 1.0f) == 1) {
        oneShot(&show->commentToken, kCommentVolume);
      }
      return;
    }
    default:
      return;
  }
}
DETIP_NATIVE(sub_823B98C0, competitionShowJudgeEventCallback);

// competitionShowButtonPromptCallback(show, prompt, player): a player's press while the show runs: in the judge
// selection (3) its slot's list takes the press; while judging (4 to 7) its prompt clears, the show waits no more and the
// result is sent; at the results (8) 22531 and 22528 tell the results scene the choice (message 295: 2 or 1) and 22549
// ends the show's sounds and the border and resets the prompts. Each taken press plays the menu's select sound.
void competitionShowButtonPromptCallback(void* context, uint32_t prompt, uint32_t player) {
  auto* const show = static_cast<Show*>(context);
  ui::uiCompetitionLobby_s* const lobby = support::supportPinataCompetitionGetLobby();
  bool found = false;
  int32_t index = -1;
  if (lobby != nullptr) {
    for (index = 0; index < 4; ++index) {
      if (ui::CompetitionLobbySlotGetUser(LobbySlot(lobby, static_cast<uint32_t>(index))) == player) {
        found = true;
        break;
      }
    }
  }
  switch (show->mode) {
    case 3:
      if (!found) {
        return;
      }
      ui::XuiClassPinataScrollyList__SelectPressed(ui::JudgeSelectionGetList(reinterpret_cast<ui::uiJudgeSelection_s*>(show->lists.get()), static_cast<uint32_t>(index)));
      break;
    case 4:
    case 5:
    case 6:
    case 7: {
      ui::uiCompetitionHud_s* const hud = show->hud;
      show->timer = kAtOnce;
      SetHudPrompt(hud, static_cast<uint32_t>(index), 0, prompt, 0);
      competitionShowSendResult(show);
      break;
    }
    case 8: {
      if (prompt == kPromptChoice || prompt == kPromptRace) {
        SendHudChoice(show->hudScene, prompt, player);
        break;
      }
      if (prompt != kPromptDone) {
        return;
      }
      EndOrShortenFades(show->base.scene, show->sounds, kShowSoundCount);
      creditsBorderSetSubState6();
      ui::CompetitionHud__ResetButtonPrompts(show->hud);
      break;
    }
    default:
      return;
  }
  char cue[128] = "XACT_CUE_MENUTOOLS_SELECTITEM";  // 0x82127CAC, then cleared to 128
  app::appScene_s* const scene = ui::uiXuiSystemGetSceneWorkspace(ui::uiSystemInstGetXuiSystem(), 0);
  const uint32_t token = audio::audioCueIdGetToken(cue);
  scene::sceneSfxOneShotHash(scene, &token, nullptr, nullptr, 1.0f);
}
DETIP_NATIVE(sub_823B9AA8, competitionShowButtonPromptCallback);

namespace {

// The scene ids of the show's scenes.
constexpr uint32_t kSceneJudge = 99;
constexpr uint32_t kSceneJudgePanel = 100;
constexpr uint32_t kSceneJudgeSelection = 101;
constexpr uint32_t kSceneScores = 102;
constexpr uint32_t kSceneResults = 105;
constexpr uint32_t kSceneHud = 106;

// One of the show's scenes created in the ui system (`user` its byte of the init), shown first, and its scene object
// found (null when it has none).
ui::uiXuiObject_s* OpenShowScene(ui::uiXuiSystem_s* system, uint32_t sceneId, ui::uiXuiSceneCreateInit_s* init, uint32_t user, const char16_t* className) {
  uint32_t created = 0;
  init->user = static_cast<uint8_t>(user);
  const uint32_t handle = ui::uiXuiSystemCreateScene(system, sceneId, &created, init, 0, 0);
  ui::uiXuiSceneNavigateFirst(ui::uiXuiSystemGetRoot(system), created, init->user);
  const uint32_t object = ui::uiXuiSystemHandleToObject(system, handle);
  if (object == 0) {
    return nullptr;
  }
  return ui::uiXuiObjectFromHandleOfClass(object, className, u"XuiScene");
}

// The init block's fields every show scene sets: no parent, the show, the callback block, +12 clear.
void SetSceneInit(Show* show, ui::uiXuiSceneCreateInit_s* init, void* callbacks) {
  init->owner = reinterpret_cast<obj::objInst_s*>(show);
  init->parent = -1;
  init->data = callbacks;
  init->rendersToTexture = 0;
}

// The show's eight looping sounds set up: cleared, no volume given yet (-1), first frame, the token and fade length from
// the params (15 seconds for the first and last, three quarters of the judging time for the second, 6 for the next
// three, 3 for the two after), no fade left and full volume.
void InitShowSounds(Show* show, const ShowParams* params) {
  constexpr float kLong = 15.0f;   // 0x82109684
  constexpr float kMedium = 6.0f;  // 0x821319B0
  constexpr float kShort = 3.0f;   // 0x8212B3DC
  struct SoundSetup {
    uint32_t token;  // the params' token, from +904
    float fade;
  };
  static constexpr SoundSetup kSetups[] = {{2, kLong}, {3, 0.0f}, {5, kMedium}, {7, kMedium}, {6, kMedium}, {0, kShort}, {1, kShort}, {8, kLong}};
  for (uint32_t i = 0; i < kShowSoundCount; ++i) {
    Sound* const sound = &show->sounds[i];
    std::memset(&sound->unit, 0, sizeof(sound->unit));
    sound->unit.sfxRef = 0;
    sound->unit.rpc.value = -1.0f;  // the volume the sound was last given, none yet
    sound->unit.isFirstFrame = 1;
    sound->unit.rpc.variable[0] = 0;
    sound->fadeLeft = 0.0f;
    sound->volume = 1.0f;
    if (i == 1) {
      sound->token = params->soundTokens[kSetups[i].token];
      sound->fadeLength = show->modeTimes[2] * kFadeMax;
      continue;
    }
    sound->fadeLength = kSetups[i].fade;
    sound->token = params->soundTokens[kSetups[i].token];
  }
}

// The round kinds' comparisons, by the character's index from 382 (0x82BD458C, a compare and a name each; the picks
// and the spares have none).
using ContenderCompare = int32_t (*)(const void* a, const void* b);
constexpr ContenderCompare kGreatest = entitySceneControlPinataCompetitionShow_meSortContenderList_GreatestComparisonValue;
constexpr ContenderCompare kLeast = entitySceneControlPinataCompetitionShow_meSortContenderList_LeastComparisonValue;
constexpr ContenderCompare kRoundCompares[39] = {
    kLeast, kLeast, kLeast, kGreatest, kGreatest, kGreatest, kGreatest, kLeast, nullptr, nullptr, nullptr, kGreatest, kGreatest,
    kGreatest, nullptr, kGreatest, kLeast, kGreatest, kGreatest, kGreatest, kLeast, kGreatest, kLeast, kLeast, kLeast, kGreatest,
    kGreatest, nullptr, nullptr, kGreatest, kGreatest, kGreatest, kGreatest, kLeast, kLeast, kLeast, kGreatest, kLeast, kLeast,
};

// The points of each rank (0x82BD4700).
constexpr uint32_t kRankPoints[4] = {5, 3, 2, 1};

// The judge selection's characters from 382, by name (0x82BF7F58): the portraits' file names.
constexpr const char* kCharacterNames[47] = {
    "weedling", "leafos", "ivor", "storkos", "sprinkling", "seedos", "bart", "diggerling", "ruffian3", "ruffian1", "ruffian2", "ruffian4",
    "doc", "petula", "", "gatherling", "watchling", "nightwatchling", "jardiniero", "willy", "dastardos", "pester", "arfur", "costalot",
    "fannie", "gretchum", "langston", "", "", "chewdini", "sahari", "sparcticus", "maxime", "nanaurf", "jeffe", "babochka", "eddie",
    "bamaracus", "loather", "intro", "nay", "shrug", "think", "wait", "yay", "black", "",
};

// The characters 390 to 392 of a round stand for a pick: 390 any character of the lobby that is free, 391 a
// neighbouring round's character, 392 one of the other rounds' characters.
bool IsPickCharacter(uint32_t character) {
  return static_cast<int32_t>(character) >= 390 && static_cast<int32_t>(character) <= 392;
}

}  // namespace

// entitySceneControlPinataCompetitionShow_meSortContenderList(show): with a lobby, the competitors are ranked for this
// round: each takes its lobby value for the round's character, whether its tag is in the round's tag group, and the
// round's comparison sorts them; then each gets the round's points for its rank added to its total, and its rank.
void entitySceneControlPinataCompetitionShow_meSortContenderList(Show* show) {
  ui::uiCompetitionLobby_s* const lobby = support::supportPinataCompetitionGetLobby();
  if (lobby == nullptr) {
    return;
  }
  ds::dsList2_s list{};
  ds::dsList2ConstructX(&list, static_cast<int32_t>(sizeof(Ptr<competitionShowEntry_s>)), 4, 0);
  uint8_t group[8];
  std::memcpy(group, ui::CompetitionLobbyGetRoundJudgeTagGroupAid(lobby, show->roundCharacters[show->round]), sizeof(group));
  support::supportPinataTagGroup_Unit_s* const tags = support::supportPinataTagGroupOpenAssetEx(group, 1);
  uint32_t blockSize = list.blockSize;
  uint8_t* top = list.top;
  ds::dsList2_s* const tagList = &tags->tagGroup;
  for (uint32_t i = 0; i < 4; ++i) {
    competitionShowEntry_s* const entry = &show->entries[i];
    const uint32_t value = creditsLobbyPlayerValue(show, show->resolvedCharacters[show->round], i);
    avatar::avatarInst_s* const avatar = entry->avatar;
    entry->value = value;
    support::supportPinataTagGroupKey_s key{};
    key.tag = entity::entityAvatarPinataCompetitorGetTag(avatar);
    key.flags = 0xFFFFFFFFu;
    uint32_t match = 0;
    uint8_t* const last = tagList->top;
    uint8_t* const first = tagList->base;
    if (last > first) {
      match = ds::dsList2BinarySearch(tagList, first, last - tagList->blockSize, support::meFindTagMatch, &key) != nullptr ? 1u : 0u;
    }
    entry->tagMatch = match;
    // dsList2Insert, inlined.
    if (top == list.max.get()) {
      ds::meRealloc(&list, list.allocSize);
      blockSize = list.blockSize;
      top = list.top;
    }
    *reinterpret_cast<Ptr<competitionShowEntry_s>*>(top) = entry;
    top += blockSize;
    list.top = top;
    list.listSize = static_cast<uint16_t>(list.listSize + 1);
  }
  --tags->referenceCount;
  uint8_t* const base = list.base;
  if (top > base) {
    crt::qsort(base, list.listSize, blockSize, kRoundCompares[show->characterIndices[show->round]]);
  }
  show->rank = 0;
  for (uint8_t* at = base; at < top; at += blockSize) {
    competitionShowEntry_s* const entry = *reinterpret_cast<Ptr<competitionShowEntry_s>*>(at);
    const uint32_t points = kRankPoints[show->rank];
    entry->total += points;
    entry->points = points;
    const uint32_t rank = show->rank + 1;
    show->rank = rank;
    entry->rank = rank;
  }
  if (base != nullptr && reinterpret_cast<uintptr_t>(base) != static_cast<uintptr_t>(-1) && ds::meKeepSpareList(&list) == 0) {
    gl::glMemFree(base);
  }
}
DETIP_NATIVE(sub_823B9F20, entitySceneControlPinataCompetitionShow_meSortContenderList);

// entitySceneControlPinataCompetitionShow_meDisplayResults(show, round, character): the round's character and its index
// from 382. A pick is resolved with the judges' seed: 390 draws one of the free characters 382 to 428 (but the picks),
// 391 the nearest round in a random direction (then the other) that has a real character, 392 one of the rounds whose
// character is real; when none is found the last character looked at stays.
void entitySceneControlPinataCompetitionShow_meDisplayResults(Show* show, uint32_t round, uint32_t character) {
  const auto roundCharacter = [&](uint32_t index) { return static_cast<uint32_t>(show->roundCharacters[index]) + 382; };
  if (character == 392) {
    int32_t picks = 0;
    for (uint32_t i = 0; i < 5; ++i) {
      if (IsPickCharacter(roundCharacter(i))) {
        ++picks;
      }
    }
    const float others = static_cast<float>(5 - picks);
    int32_t pick = static_cast<int32_t>(NextJudgeUnit(show) * others);
    for (uint32_t i = 0; i < 5; ++i) {
      character = roundCharacter(i);
      if (IsPickCharacter(character)) {
        continue;
      }
      if (pick == 0) {
        break;
      }
      --pick;
    }
  } else if (character == 391) {
    const int32_t direction = static_cast<int32_t>(NextJudgeUnit(show) * 2.0f) > 0 ? 1 : -1;
    bool found = false;
    for (int32_t distance = 1; distance < 5 && !found; ++distance) {
      for (const int32_t side : {1, -1}) {
        if (found) {
          break;
        }
        const int32_t index = static_cast<int32_t>(round) + side * direction * distance;
        if (index >= 0 && index < 5) {
          character = roundCharacter(static_cast<uint32_t>(index));
          found = !IsPickCharacter(character);
        }
      }
    }
  } else if (character == 390) {
    ui::uiCompetitionLobby_s* const lobby = support::supportPinataCompetitionGetLobby();
    if (lobby != nullptr) {
      ds::dsList2_s list{};
      ds::dsList2ConstructX(&list, static_cast<int32_t>(sizeof(uint32_t)), 50, 0);
      for (uint32_t candidate = 382; candidate < 429; ++candidate) {
        if (IsPickCharacter(candidate) || ui::CompetitionLobby___MeIsCharacterUnavailable(lobby, candidate) != 0) {
          continue;
        }
        *static_cast<uint32_t*>(ds::dsList2Insert(&list)) = candidate;
      }
      const uint32_t count = list.listSize;
      const uint32_t blockSize = list.blockSize;
      uint8_t* const base = list.base;
      const uint32_t pick = static_cast<uint32_t>(static_cast<int32_t>(NextJudgeUnit(show) * static_cast<float>(count)));
      character = *reinterpret_cast<const uint32_t*>(base + pick * blockSize);
      ds::dsList2Destruct(&list);
    }
  }
  show->resolvedCharacters[round] = character;
  show->characterIndices[round] = character - 382;
}
DETIP_NATIVE(sub_823BA188, entitySceneControlPinataCompetitionShow_meDisplayResults);

// competitionShowSetStage(show, stage): unless the show is at its end (stage 5), the textures come back, the opening
// stage hands over to the show (mode 3), and the stage's cutscene is picked: the opening (1, with the show's tune and
// first sound), two in between (2 and 3), the winner's (4, by the winning judge) and the finale (5, the contenders
// reacting, the finale's tune and sound). Its cutscene starts on the show's camera; the finale's signs show each placed
// competitor's lobby label.
void competitionShowSetStage(Show* show, uint32_t stage) {
  constexpr const char* kBig = "big";  // 0x821302B8
  if (static_cast<int32_t>(show->stage) == 5) {
    return;
  }
  app::appScene_s* const scene = show->base.scene;
  char name[128];
  uint8_t aid[8];
  name[0] = '\0';
  creditsRestoreTextures(show);
  if (static_cast<int32_t>(show->stage) == 1) {
    meSetShowMode(show, 3);
  }
  show->stage = stage;
  show->nextStage = stage;
  switch (stage) {
    case 1:
      competitionShowPickFromList(show->cutscenes.opening, name);
      show->nextStage = 2;
      show->tuneRef = scene::sceneStreamStackPushTune(app::appSceneGetStreams(show->base.scene), &show->showTune, 1.0f, 0);
      competitionShowSoundPlay(show, 0);
      break;
    case 2:
      competitionShowPickFromList(show->cutscenes.stage2, name);
      break;
    case 3:
      competitionShowPickFromList(show->cutscenes.stage3, name);
      break;
    case 4:
      asset::assetIdPrintf(name, show->cutscenes.winner, show->winner + 1, kBig);
      competitionShowPickFromList(name, name);
      break;
    case 5: {
      asset::assetIdPrintf(name, show->cutscenes.finale, kBig);
      competitionShowPickFromList(name, name);
      competitionShowContendersReactToResults(show);
      scene::sceneStreamWorkspace_s* const tunes = app::appSceneGetStreams(show->base.scene);
      if (scene::sceneStreamGetTuneCount(tunes) != 0) {
        scene::mePopRefAtHeadOfStack(tunes, scene::sceneStreamGetTuneStack(tunes));
      }
      show->tuneRef = -1;
      show->tuneRef = scene::sceneStreamStackPushTune(app::appSceneGetStreams(show->base.scene), &show->finaleTune, 1.0f, 0);
      EndOrShortenFades(show->base.scene, show->sounds, kShowSoundCount);
      competitionShowSoundPlay(show, 7);
      break;
    }
    default:
      break;
  }
  if (!IsAid(name)) {
    return;
  }
  asset::statsCommonGetStatsAidFromTag(name, aid);
  cutscene::cutsceneStackNode_s* const cutscene = cutscene::cutsceneInstCreate(app::appSceneGetCutscenes(scene), aid, 0, 1.0f, &show->camera, nullptr, 1);
  show->cutscene = cutscene;
  if (static_cast<int32_t>(show->stage) != 5) {
    return;
  }
  constexpr int32_t kPodiumActor = 3;  // the results cutscene's podium, the labels' model
  model::modelInst_s* const model = cutscene::cutsceneInstGetActor(cutscene, kPodiumActor)->_model.draw;
  ui::uiCompetitionLobby_s* const lobby = support::supportPinataCompetitionGetLobby();
  if (lobby == nullptr) {
    return;
  }
  for (uint32_t i = 0; i < 4; ++i) {
    const uint32_t rank = show->entries[i].rank;
    if (rank > 3) {
      continue;
    }
    char sign[2048];  // the shared name buffer at 0x83E9ECB0
    std::snprintf(sign, sizeof(sign), "tagsign%i", static_cast<int32_t>(rank));
    gl::glModelTexOverride_s* const texOverride = gl::glModelTexOverrideAlloc(model, sign);
    *static_cast<Ptr<gl::glModelTexOverride_s>*>(ds::dsList2Insert(&show->lobbyTextures)) = texOverride;
    const void* const texture = ui::CompetitionLobby_meSlotLabelTexture(lobby, static_cast<int32_t>(i));
    gl::glModelTexOverrideReplaceTexture(texOverride, const_cast<void*>(texture), 0);  // the override only points at the label texture
    gl::glModelTexOverrideUpdate(texOverride, 0.0f);
  }
}
DETIP_NATIVE(sub_823BA4C0, competitionShowSetStage);

// competitionShowJudgeSelectionClosedCallback(show, selection): the judge selection closed with five choices (-1 for
// none): each round's character kept and counted, its result displayed, the judge queue given the five characters, and
// each queue image shows its character's portrait texture (or nothing without one).
void competitionShowJudgeSelectionClosedCallback(void* context, ui::uiJudgeSelection_s* selection) {
  auto* const show = static_cast<Show*>(context);
  show->choices = 0;
  show->judgingOn = 1;
  show->lists = nullptr;
  for (uint32_t i = 0; i < 5; ++i) {
    const int32_t character = ui::JudgeSelectionGetFinalJudge(selection, i);
    show->roundCharacters[i] = character;
    show->choices = show->choices + (character != -1 ? 1u : 0u);
  }
  for (uint32_t i = 0; i < 5; ++i) {
    entitySceneControlPinataCompetitionShow_meDisplayResults(show, i, static_cast<uint32_t>(show->roundCharacters[i]) + 382);
  }
  ui::uiShowJudgeQueue_s* const judge = show->judgeQueue;
  uint32_t* const characters = ui::uiShowJudgeQueueGetCharacters(judge);
  for (uint32_t i = 0; i < 5; ++i) {
    characters[i] = static_cast<uint32_t>(show->roundCharacters[i]) + 382;
  }
  ui::uiShowJudgeQueueSetJudge(judge, -1);
  char name[128];
  for (uint32_t i = 0; i < 5; ++i) {
    // A round no judge took (-1) reads the null word before the table in the original, so its portrait never opens.
    const uint32_t character = characters[i] - 382;
    void* data = nullptr;
    if (character < std::size(kCharacterNames)) {
      asset::assetIdPrintf(name, "aid_texture_pinata_competition_%s_%s", kCharacterNames[character], "black");  // 0x821524FC, the portrait set 0x82BF7FF4 +24
      data = asset::assetManOpen(name);
    }
    const uint32_t image = ui::uiShowJudgeQueueGetImages(judge)[i];
    ui::uiShowJudgeQueueGetPortraits(judge)[i] = data;
    // The url as the original printed it ("dbtexture://%X#"), with the whole address: %X kept only its low 32 bits on
    // 64 bit, so the judge queue's portraits read a wild pointer.
    char16_t path[2048];  // the shared text buffer at 0x83E9F4B0
    path[0] = u'\0';
    if (data != nullptr) {
      ui::uiXuiTextureUrlWrite(path, 2048, data);
    }
    ui::uiXuiImageElementSetImagePath(image, path);
  }
}
DETIP_NATIVE(sub_823BA980, competitionShowJudgeSelectionClosedCallback);

// competitionShowOpenJudgeSelection(show): the judge selection scene (101) opens with the closed callback and the
// show's comment token, and each lobby slot's button prompt is set to the A button with the start message, enabled and
// shown while the slot has a player whose button is not 255.
void competitionShowOpenJudgeSelection(Show* show) {
  ui::uiJudgeSelectionData_s data;
  data.owner = show;
  data.context = show;
  show->judgingOn = 0;
  data.closed = competitionShowJudgeSelectionClosedCallback;
  ui::uiXuiSystem_s* const system = ui::uiSystemInstGetXuiSystem();
  data.commentToken = show->commentToken;
  const uint32_t handle = ui::uiXuiSystemOpenScene(system, kSceneJudgeSelection, &data, 255, show, 0, 0xFFFFFFFFu, 0, 0, 0, 0);
  show->lists = ui::uiXuiSystemGetXuiInstance(ui::uiXuiSystemGetHandleManager(system), handle);
  for (uint32_t i = 0; i < 4; ++i) {
    ui::uiCompetitionHud_s* const hud = show->hud;
    const bool present = ui::CompetitionLobbySlotGetPlayer(LobbySlot(support::supportPinataCompetitionGetLobby(), i)) > -1;
    ui::uiXuiButton_s* const button = ui::CompetitionHudSlotButton(hud, i);
    const uint32_t enabled = present && ui::uiXuiButtonGetPlayerButton(button) != 255 ? 1u : 0u;
    if (ui::uiXuiButtonGetPressKey(button) != kPromptRace) {
      ui::XuiClass_Button_c__SetPressKey(button, kPromptRace);
      ui::CompetitionHud___MeSetVisual(hud, ui::CompetitionHudSlotVisual(hud, i), u"comp_button_a");
    }
    char16_t text[2048];  // the shared text buffer at 0x83E9F4B0
    ui::CompetitionHud__SetStartMessage(hud, 4, text, 2048);
    ui::uiSetText(ui::uiXuiButtonGetHandle(button), text);
    ui::uiXuiControlSetEnable(ui::uiXuiButtonGetHandle(button), enabled);
    ui::uiXuiElementSetShow(ui::uiXuiButtonGetHandle(button), enabled);
  }
}
DETIP_NATIVE(sub_823BABA0, competitionShowOpenJudgeSelection);

// competitionShowContendersReactToResults(show): each competitor reacts to its rank: the winner cheers (4), the last is
// disappointed (6), the others are let down (5), its effects and its six effect slots ended first. Its lap marker is
// hidden (its hide count one up, while not above 0), its colour goes white with the default glow, and it moves to its rank's result spot.
void competitionShowContendersReactToResults(Show* show) {
  constexpr ml::mlColour_s kDefaultGlow = {255, 255, 255, 255};  // 0x820E8FF8
  for (competitionShowEntry_s& entry : show->entries) {
    avatar::avatarInst_s* const avatar = entry.avatar;
    const uint32_t rank = entry.rank;
    ReleaseJudgeEffects(avatar);
    const uint32_t state = rank == 1 ? 4u : rank == 4 ? 6u : 5u;
    entity::entityAvatarPinataCompetitorSetState(avatar, static_cast<int32_t>(state));
    for (uint32_t slot = 0; slot < 6; ++slot) {
      entity::entityAvatarPinataCompetitor_meKillEffect(avatar, slot);
    }
    if (rank == 1) {
      entity::entityAvatarPinataCompetitor_meCheer(avatar);
    } else if (rank == 4) {
      entity::entityAvatarPinataCompetitor_meDisappoint(avatar);
    } else {
      entity::entityAvatarPinataCompetitor_mePlayRandomDisappointment(avatar);
    }
    entity::entityAvatarPinataCompetitorHideLapMarker(avatar);
    avatar->_draw.blend.r = 255;
    avatar->_draw.blend.g = 255;
    avatar->_draw.blend.b = 255;
    avatar->_draw.colour = kDefaultGlow;
    avatar->_draw.useOpaqueDithering = 0;
    const competitionShowSpot_s& spot = show->resultSpots[entry.rank - 1];
    avatar::avatarPosSet(entry.avatar, &spot.pos);
    avatar::avatarRotSetPYR(entry.avatar, &spot.rot);
  }
}
DETIP_NATIVE(sub_823BAD00, competitionShowContendersReactToResults);

// competitionShowCreateCompetitors(show, markers): for the first four competitor markers (type 21, kind 0 to 4) a
// competitor is made from the show's params (filled for its index, mode 2, in the show's scene), given its lobby slot's
// avatar data and placed at the marker; a marker of kind 101 and on gives the result spot of rank kind less 100.
void competitionShowCreateCompetitors(Show* show, marker::markerList_s* markers) {
  constexpr uint32_t kMarkerCompetitor = 21;
  marker::marker_Common_Structure_s* marker = nullptr;
  if (markers->numMarkers != 0) {
    marker = FirstMarkerOfType(markers, kMarkerCompetitor);
  }
  obj::objParams_s* const params = obj::objParamsAssetOpenDuplicate(show->competitorParamsAid);
  if (marker != nullptr) {
    uint32_t index = 0;
    competitionShowEntry_s* entry = show->entries;
    uint32_t slot = 0;
    while (slot < 4) {
      const uint32_t kind = marker->uniqueId;
      if (kind > 4) {
        competitionShowSpot_s& spot = show->resultSpots[kind - 101];
        spot.pos = marker->pos;
        spot.rot = marker->pyr;
      } else {
        support::supportPinataCompetitionFillParams(index, params);
        entity::entityAvatarPinataCompetitorParamsSetRole(params, 2);
        params->scene = show->base.scene;
        const uint32_t definition = obj::objDefGetIdFromClassName(params->classId + obj::kClassIdPrefixLength);
        obj::objInst_s* created = nullptr;
        if (definition != 0) {
          obj::objFactoryCreate(definition, params, &created, nullptr);
        }
        avatar::avatarInst_s* const avatar = reinterpret_cast<avatar::avatarInst_s*>(created);
        entry->avatar = avatar;
        ui::XuiCompetitionLobbySlot__ApplyAvatarData(LobbySlot(support::supportPinataCompetitionGetLobby(), slot), avatar);
        avatar::avatarPosSet(entry->avatar, &marker->pos);
        avatar::avatarRotSetPYR(entry->avatar, &marker->pyr);
        ++index;
        ++entry;
        ++slot;
      }
      marker = marker::markerListGetNextOfType(markers, marker, kMarkerCompetitor);
      if (marker == nullptr) {
        break;
      }
    }
  }
  gl::glMemFree(params);
}
DETIP_NATIVE(sub_823BAF20, competitionShowCreateCompetitors);

// competitionShowCreateCrowd(show, markers): each crowd marker (type 46) runs as an avatar marker (as type 3) in the
// show's scene. The avatar's placard shows the icon of the competitor the marker follows (its icon asset opened on first
// use) through a texture override kept in the show's list, and its animation starts at a random point (the thread's own
// random seed).
void competitionShowCreateCrowd(Show* show, marker::markerList_s* markers) {
  constexpr uint32_t kMarkerCrowd = 46;
  constexpr uint32_t kMarkerAvatar = 3;
  app::appScene_s* const scene = show->base.scene;
  if (markers->numMarkers == 0) {
    return;
  }
  auto* marker = reinterpret_cast<competitionShowCrowdMarker_s*>(FirstMarkerOfType(markers, kMarkerCrowd));
  if (marker == nullptr) {
    return;
  }
  ds::dsList2_s* const textures = &show->textures;
  do {
    competitionShowCrowdMarker_s copy;
    std::memcpy(&copy, marker, offsetof(competitionShowCrowdMarker_s, competitor));
    copy.avatar.common.markerId = kMarkerAvatar;
    avatar::avatarInst_s* const avatar = marker::markerAvatarExecute(&copy.avatar, scene);
    if (avatar != nullptr) {
      const int32_t competitor = marker->competitor;
      Ptr<void>& icon = show->statsIcons[competitor];
      if (icon == nullptr) {
        stats::statsManagerUnit_s* const stats = stats::meLoadStats(entity::entityAvatarPinataCompetitorGetTag(show->entries[competitor].avatar));
        uint8_t iconAid[8];
        stats::statsCommonGetIconAid(stats != nullptr ? stats->common.get() : nullptr, iconAid);
        show->statsIcons[competitor] = asset::assetManOpen_821D1CD0(iconAid);
        // Retail quirk: the unit's count is let go also with no stats, at guest address 8; natively only with stats.
        if (stats != nullptr) {
          --stats->refCount;
        }
      }
      gl::glModelTexOverride_s* const texOverride = gl::glModelTexOverrideAlloc(avatar->_model.draw.get(), "placardtemp");
      // dsList2Insert, inlined.
      if (textures->top.get() == textures->max.get()) {
        ds::meRealloc(textures, textures->allocSize);
      }
      uint8_t* const block = textures->top;
      textures->listSize = static_cast<uint16_t>(textures->listSize + 1);
      textures->top = block + textures->blockSize;
      *reinterpret_cast<Ptr<gl::glModelTexOverride_s>*>(block) = texOverride;
      gl::glModelTexOverrideReplaceTexture(texOverride, show->statsIcons[competitor], 0);
      gl::glModelTexOverrideUpdate(texOverride, 0.0f);
      uint32_t* const seedSlot = ml::mlRndGetGlobalPtr();
      const uint32_t seed = *seedSlot * kSeedMultiplier + kSeedIncrement;
      *seedSlot = seed;
      anim::animMixer_s* const mixer = avatar->_anim.mixer;
      const float start = ml::RandomUnit(seed);
      if (mixer != nullptr) {
        anim::animCtrl_s* const state = mixer->streamUnits->anCtrl;
        if (state != nullptr) {
          anim::animSetPosition(&state->state.header, start);
          state->lastCycle = start;
        }
        mixer->dirty = 1;
      }
    }
    marker = reinterpret_cast<competitionShowCrowdMarker_s*>(marker::markerListGetNextOfType(markers, &marker->avatar.common, kMarkerCrowd));
  } while (marker != nullptr);
}
DETIP_NATIVE(sub_823BB208, competitionShowCreateCrowd);

// competitionShowAwardResults(show): the show's last stat set, the competitors ranked by their totals (the greatest
// first), and each one's lobby player gets its rank's prize added to its value (on the box that owns it, telling its
// relations); the local player whose competitor won gets the winning stat.
void competitionShowAwardResults(Show* show) {
  ui::uiCompetitionLobby_s* const lobby = support::supportPinataCompetitionGetLobby();
  support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(9260);
  ds::dsList2_s list{};
  ds::dsList2ConstructX(&list, static_cast<int32_t>(sizeof(Ptr<competitionShowEntry_s>)), 4, 0);
  for (competitionShowEntry_s& entry : show->entries) {
    entry.value = entry.total;
    *static_cast<Ptr<competitionShowEntry_s>*>(List2AddBlock(&list)) = &entry;
  }
  uint8_t* const base = list.base;
  uint8_t* const top = list.top;
  const uint32_t blockSize = list.blockSize;
  if (top > base) {
    crt::qsort(base, list.listSize, blockSize, entitySceneControlPinataCompetitionShow_meSortContenderList_GreatestComparisonValue);
  }
  show->rank = 0;
  for (uint8_t* at = base; at < top; at += blockSize) {
    competitionShowEntry_s* const entry = *reinterpret_cast<Ptr<competitionShowEntry_s>*>(at);
    const uint32_t rank = show->rank + 1;
    show->rank = rank;
    entry->rank = rank;
  }
  if (base != nullptr && reinterpret_cast<uintptr_t>(base) != static_cast<uintptr_t>(-1) && ds::meKeepSpareList(&list) == 0) {
    gl::glMemFree(base);
  }
  for (uint32_t i = 0; i < 4; ++i) {
    const uint32_t* const rankField = &show->entries[i].rank;
    avatar::avatarInst_s* const player = ui::CompetitionLobbySlotGetAvatar(LobbySlot(support::supportPinataCompetitionGetLobby(), i));
    if (player != nullptr) {
      auto* const juice = static_cast<pinatajuice::pinatajuiceInst_s*>(player->_teamData.get());
      const uint32_t rank = *rankField;
      const float* const placePoints = ui::CompetitionLobbyGetPlacePoints(support::supportPinataCompetitionGetLobby());
      avatar::avatarInst_s* const avatar = juice->avatar;
      // The competition's multiplier of the value (the sixth multiplier, +636 of the juice).
      float& valueField = juice->extraValueBreakdown.multiply[6];
      const float value = valueField;
      const float awarded = placePoints[rank - 1] + value;  // the guest reads its params' +364 + 4 * rank
      // The original inlines objIdIsLocal: -1 when the avatar's session member is on this box.
      const obj::gameIdComplete_s& id = reinterpret_cast<const obj::objInst_s*>(avatar)->_id.complete;
      const int8_t owner = static_cast<int8_t>(obj::objIdIsLocal(id.key, id.save));
      if (owner == -1 && value != awarded) {
        valueField = awarded;
        support::supportPinataMsg_Send_ValueChanged(avatar);
        pinatajuice::pinatajuice_meSyncDirtyRelations(juice);
      }
    }
    if (lobby != nullptr && *rankField == 1) {
      const int8_t key = static_cast<int8_t>(ui::uiSystemGetDefaultUserSessionKey(1));
      if (key == ui::CompetitionLobbySlotGetPlayer(LobbySlot(lobby, i))) {
        support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(9261);
      }
    }
  }
}
DETIP_NATIVE(sub_823BB5E8, competitionShowAwardResults);

namespace {

// The results scene's callbacks for the show.
void ResultsCallback([[maybe_unused]] void* context) {
  creditsBorderSetSubState6();
}

void ResultsClosed(void* context, uint32_t unused, uint64_t xuid) {
  creditsSetPlayerPrompt(static_cast<Show*>(context), unused, xuid);
}

}  // namespace

// competitionShowShowResults(show): the results scene (105) opens for the local player with the four competitors' rows
// (their rank, their lobby slot's value and xuid, sorted) and the results callbacks, and its scene object becomes the
// results scene.
void competitionShowShowResults(Show* show) {
  ui::uiCompetitionResultsCallbacks_s callbacks;
  ds::dsList2_s list{};
  callbacks.context = show;
  callbacks.border = ResultsCallback;
  callbacks.closed = ResultsClosed;
  callbacks.unknown_0C = 0;
  ds::dsList2ConstructX(&list, static_cast<int32_t>(sizeof(ui::uiCompetitionResultsRow_s)), 4, 0);
  for (uint32_t i = 0; i < 4; ++i) {
    auto* const row = static_cast<ui::uiCompetitionResultsRow_s*>(List2AddBlock(&list));
    ui::uiCompetitionLobbySlot_s* const slot = LobbySlot(support::supportPinataCompetitionGetLobby(), i);
    row->name = ui::CompetitionLobbySlotGetPlayerName(slot);
    row->xuid = ui::CompetitionLobbySlotGetXuid(slot);
    row->rank = static_cast<int32_t>(show->entries[i].rank);
  }
  if (list.top.get() > list.base.get()) {
    crt::qsort(list.base, list.listSize, list.blockSize, creditsCompareWords);
  }
  ui::uiXuiSceneCreateInit_s init{};
  uint32_t created = 0;
  init.owner = reinterpret_cast<obj::objInst_s*>(show);
  init.rendersToTexture = 0;
  callbacks.rows = &list;
  init.parent = -1;
  init.data = &callbacks;
  ui::uiXuiSystem_s* const system = ui::uiSystemInstGetXuiSystem();
  init.user = static_cast<uint8_t>(ui::uiSystemInstGetUserIndex());
  const uint32_t handle = ui::uiXuiSystemCreateScene(system, kSceneResults, &created, &init, 0, 0);
  ui::uiXuiSceneNavigateFirst(ui::uiXuiSystemGetRoot(system), created, init.user);
  uint8_t* const base = list.base;
  if (base != nullptr && reinterpret_cast<uintptr_t>(base) != static_cast<uintptr_t>(-1) && ds::meKeepSpareList(&list) == 0) {
    gl::glMemFree(list.base);
  }
  list.max = nullptr;
  list.base = nullptr;
  list.top = nullptr;
  list.listSize = 0;
  list.blockSize = 0;
  list.allocSize = 0;
  const uint32_t object = ui::uiXuiSystemHandleToObject(system, handle);
  show->hudScene = object != 0 ? ui::uiXuiObjectFromHandleOfClass(object, u"XuiClass_Scene", u"XuiScene") : nullptr;
}
DETIP_NATIVE(sub_823BB890, competitionShowShowResults);

// entitySceneControlPinataCompetitionShow_meInstConstruct(inst, params): the show's camera ("scenecontroller")
// connected and viewed, its judges, contender slots and settings taken from the params, its eight sounds set up, the
// contender list made and the random seeds drawn, the params' cutscene names copied; then its four scenes opened (the
// judge 99 and judge panel 100 with their callbacks wired to each other, the scores 102 and the hud 106 with the button
// prompt callback), the show set to mode 2, the audio distance scaled by the weather, its three lists made and its live
// message handler (423 to 456) registered. 1.
int32_t entitySceneControlPinataCompetitionShow_meInstConstruct(Show* inst, const ShowParams* params, [[maybe_unused]] int32_t isSerialising) {
  constexpr const char* kCameraName = "scenecontroller";  // 0x82130070
  constexpr uint32_t kCameraType = 8;
  cam::camVirt_s* const camera = &inst->camera;
  cam::camVirtInit(camera, kCameraName, kCameraType);
  cam::camManConnect(0, camera);
  cam::camManSetCameraViewX(0, kCameraName);
  inst->unknown_5AC = params->unknown_FC;
  for (uint32_t i = 0; i < 4; ++i) {
    competitionShowEntry_s& entry = inst->entries[i];
    entry.slider = i;
    entry.judgeSeed = &inst->judgeSeed;
    entry.avatar = nullptr;
    entry.total = 0;
    inst->statsIcons[i] = nullptr;
  }
  for (int32_t& character : inst->roundCharacters) {
    character = -1;
  }
  inst->judgingOn = 0;
  inst->singlePlayer = params->singlePlayer == 1 ? 1u : 0u;
  CopyAssetId(inst->competitorParamsAid, params->competitorParamsAid);
  inst->showTune = params->showTune;
  inst->finaleTune = params->finaleTune;
  inst->buzzToken = params->buzzToken;
  inst->stingToken = params->stingToken;
  inst->commentToken = params->commentToken;
  for (uint32_t i = 0; i < 5; ++i) {
    inst->modeTimes[i] = params->modeTimes[i];
  }
  inst->tuneRef = -1;
  inst->round = 0;
  inst->cutscene = nullptr;
  InitShowSounds(inst, params);
  ds::dsList2ConstructX(&inst->contenders, static_cast<int32_t>(sizeof(competitionShowContender_s)), 1, 0);
  // The original hands every member the seeds value 1 (support's definition still takes it by address).
  uint32_t seeds = 1;
  support::supportPinataCompetitionGetRandomNumberSeeds(0xFFFFFFFFu, &seeds);
  inst->cutscenes = params->cutscenes;
  ui::uiXuiSceneCreateInit_s init{};
  SetSceneInit(inst, &init, nullptr);
  ui::uiXuiSystem_s* const system = ui::uiSystemInstGetXuiSystem();
  auto* const judge = reinterpret_cast<ui::uiShowJudgeQueue_s*>(OpenShowScene(system, kSceneJudge, &init, ui::uiSystemInstGetUserIndex(), u"XuiClass_Scene"));
  inst->judgeQueue = judge;
  SetSceneInit(inst, &init, nullptr);
  ui::uiShowJudgeQueueSetEventCallback(judge, competitionShowJudgeEventCallback);
  auto* const panel = reinterpret_cast<ui::uiShowJudge_s*>(OpenShowScene(system, kSceneJudgePanel, &init, ui::uiSystemInstGetUserIndex(), u"XuiClass_Scene"));
  inst->judgePanel = panel;
  SetSceneInit(inst, &init, nullptr);
  ui::uiShowJudgeSetQueue(panel, inst->judgeQueue);
  ui::uiShowJudgeSetEventCallback(inst->judgePanel, competitionShowJudgeEventCallback);
  ui::uiShowJudgeSetStateCallback(inst->judgePanel, competitionShowJudgeStateCallback);
  ui::uiShowJudgeQueueSetPanel(inst->judgeQueue, inst->judgePanel);
  inst->scores = reinterpret_cast<ui::uiJudgeTalk_s*>(OpenShowScene(system, kSceneScores, &init, ui::uiSystemInstGetUserIndex(), u"XuiClass_Scene"));
  inst->lists = nullptr;
  inst->hudScene = nullptr;
  // The hud's callback block: its +4 clear, the button prompt callback (its +0 is left as the frame holds it).
  ui::uiCompetitionHudCallbacks_s callbacks{};
  callbacks.unknown_04 = 0;
  callbacks.prompt = competitionShowButtonPromptCallback;
  SetSceneInit(inst, &init, &callbacks);
  ui::uiXuiSystem_s* const hudSystem = ui::uiSystemInstGetXuiSystem();
  uint32_t created = 0;
  init.user = 0xFF;
  const uint32_t hudHandle = ui::uiXuiSystemCreateScene(hudSystem, kSceneHud, &created, &init, 0, 0);
  ui::uiXuiSceneNavigateFirst(ui::uiXuiSystemGetRoot(hudSystem), created, init.user);
  const uint32_t hudObject = ui::uiXuiSystemHandleToObject(hudSystem, hudHandle);
  inst->hud = reinterpret_cast<ui::uiCompetitionHud_s*>(hudObject != 0 ? ui::uiXuiObjectFromHandleOfClass(hudObject, u"CompetitionHud", u"XuiScene") : nullptr);
  meSetShowMode(inst, 2);
  audio::audioWorkspaceSetDistanceScalar(0, params->audioDistanceScale * audio::audioMainGetDistanceScalar());
  ds::dsList2ConstructX(&inst->results, static_cast<int32_t>(sizeof(competitionShowResult_s)), 1, 0);
  ds::dsList2ConstructX(&inst->textures, static_cast<int32_t>(sizeof(Ptr<gl::glModelTexOverride_s>)), 10, 0);
  ds::dsList2ConstructX(&inst->lobbyTextures, static_cast<int32_t>(sizeof(Ptr<gl::glModelTexOverride_s>)), 3, 0);
  inst->liveHandler = live::liveMsgsInboxRegisterHandler(competitionShowLiveMessageHandler, 423, 456, 0, inst);
  return 1;
}
DETIP_NATIVE(sub_823B7750, entitySceneControlPinataCompetitionShow_meInstConstruct);

// The show's getter handed to the class table (native only). The show saves nothing of its own.
void entitySceneControlPinataCompetitionShowInstall() {
  obj::objDefSetClassFuncGet(kDefIdPinataCompetitionShow, entitySceneControlPinataCompetitionShowClassFuncGet);
}

}  // namespace detip::native::entity::scenecontrol
