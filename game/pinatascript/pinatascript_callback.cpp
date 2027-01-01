// pinatascript_callback, native: the commands a pinata script runs, one handler per command. Each takes the command's
// record and the script and returns its status: done (3, or true for a check), not yet (4, or false), or wait (1) to
// be run again on the next tick.


#include "core/native.h"
#include "game/actor/actor.h"
#include "game/actor/actor_body.h"
#include "game/actor/actor_mind.h"
#include "game/actor/actor_support.h"
#include "game/app/app_scene.h"
#include "game/app/app_scene_types.h"
#include "game/asset/asset.h"
#include "game/audio/audio.h"
#include "game/avatar/avatar.h"
#include "game/cam/cam.h"
#include "game/cheats/cheats_cutscenes.h"
#include "game/cheats/cheats_ui.h"
#include "game/cursor/cursor.h"
#include "game/cursor/cursor_camera.h"
#include "game/cursor/cursor_marker.h"
#include "game/cursor/cursor_marker_types.h"
#include "game/ds/ds_list.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_seed/entity_avatar_pinata_seed.h"
#include "game/entity/entity_pincam_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_ambienttune.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_builder_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_dedos_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_seedos_types.h"
#include "game/entity/entity_strategy/entity_strategy_decl_animal.h"
#include "game/entity/entity_strategy/entity_strategy_decl_id06.h"
#include "game/entity/entity_strategy/entity_strategy_types.h"
#include "game/game/game.h"
#include "game/game_event/game_event_send.h"
#include "game/garden/garden.h"
#include "game/garden/garden_types.h"
#include "game/loc/loc.h"
#include "game/marker/marker.h"
#include "game/marker/marker_types.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/obj/obj.h"
#include "game/pinataactor/pinataactor_accessory.h"
#include "game/pinataactor/pinataactor_body_types.h"
#include "game/pinataactor/pinataactor_types.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/pinatascript/pinatascript_callback.h"
#include "game/pinatascript/pinatascript_callback/pinatascript_callback_support.h"
#include "game/pinatascript/pinatascript_callback_types.h"
#include "game/pinatascript/pinatascript_inst.h"
#include "game/pinatascript/pinatascript_opcodes.h"
#include "game/pinatascript/pinatascript_pending.h"
#include "game/pinatascript/pinatascript_reflist/pinatascript_reflist_inst.h"
#include "game/player/player.h"
#include "game/requirements/requirements.h"
#include "game/scene/scene_control.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/scene/scene_pinata_foodsource_types.h"
#include "game/scene/scene_obj.h"
#include "game/scene/scene_pinata_saving.h"
#include "game/scene/scene_pinata_saving_types.h"
#include "game/scene/scene_region.h"
#include "game/scene/scene_sfx.h"
#include "game/scene/scene_types.h"
#include "game/stats/stats.h"
#include "game/support/support_pinata/support_pinata_create_ida.h"
#include "game/support/support_pinata_actor.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_garden_types.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_types.h"
#include "game/support/support_pinata_sweet.h"
#include "game/ui/ui_game.h"
#include "game/ui/ui_loctext.h"
#include "game/ui/ui_system.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_alert.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_alert_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_buttonmenu.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_experiencebar.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_remotecamera_types.h"
#include "game/ui/ui_xui/ui_xui_pending.h"
#include "game/ui/ui_xui/ui_xui_system.h"
#include "game/ui/ui_xui/ui_xui_types.h"
#include "ml/ml_fpu.h"
#include "ml/ml_types.h"
#include <cstring>

namespace detip::native::pinatascript {

using namespace callback;

namespace {

// The avatar of a script's reference.
avatar::avatarInst_s* GetAvatar(pinatascriptInst_s* inst, const pinatascriptLabel_s* name) {
  return pinatascriptInstGetAvatar(inst, name);
}

// An actor's own part, body, strategy and pinata actor part.
actor::actorBodyInst_s* BodyOf(avatar::avatarInst_s* actor) {
  return actor::ActorOf(actor)->body;
}

pinataactor::pinataactorBodyInst_s* PinataBodyOf(avatar::avatarInst_s* actor) {
  return reinterpret_cast<pinataactor::pinataactorBodyInst_s*>(BodyOf(actor));
}

actor::actorStrategyInst_s* StrategyOf(avatar::avatarInst_s* actor) {
  return actor::ActorOf(actor)->strategy;
}

pinataactor::pinataactorInst_s* PinataActorOf(avatar::avatarInst_s* actor) {
  return reinterpret_cast<pinataactor::pinataactorInst_s*>(reinterpret_cast<uint8_t*>(actor::ActorOf(actor)) + sizeof(actor::actorInst_s));
}

// The animal strategy's next strategy (the selector's priority one, the strategy's +156).
int32_t* NextStrategyOf(avatar::avatarInst_s* actor) {
  return &reinterpret_cast<entity::entityStrategyPinataAnimalInst_s*>(StrategyOf(actor))->_selector.priorityNextStrategy;
}

// The object type of an avatar's tag class (0 for no class).
int32_t ObjTypeOf(const avatar::avatarInst_s* avatar) {
  const int32_t tagClass = static_cast<int32_t>(avatar->_pinata.tagClass);
  return tagClass == kTagClassNone ? 0 : support::supportPinataTagClassObjType(static_cast<uint32_t>(tagClass));
}

}  // namespace

// pinatascriptCallback_Garden_SetWidth(op, inst): the garden widened to the width asset's (compared as floats, so a
// NaN never widens it).
uint32_t pinatascriptCallback_Garden_SetWidth(pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  garden::gardenMain_s* garden = GardenOf(inst);
  const auto* data = static_cast<const garden::gardenWidthLevel_s*>(asset::assetManOpen_821D1CD0(CommandOf<pinatascriptCmdAidOnly_s>(op)->aid.bytes));
  const float current = static_cast<float>(garden->gardenWidth);
  const float wanted = static_cast<float>(data->width);
  if (wanted > current) {
    garden::gardenMainUpdateGardenWidth(garden, data->width);
  }
  asset::assetManCloseData(data);
  return kOpResultDone;
}
DETIP_NATIVE(sub_82524288, pinatascriptCallback_Garden_SetWidth);

// pinatascriptCallback_Scene_CheckCondition(op, inst) (name proposed): done while a mate controller runs for the
// command's species tag (1 any).
uint32_t pinatascriptCallback_Scene_CheckCondition(pinatascriptOp_s* op, [[maybe_unused]] pinatascriptInst_s* inst) {
  return support::supportPinataSceneIsMateControllerRunning(0u, static_cast<int32_t>(CommandOf<pinatascriptCmdWord_s>(op)->value)) == 0 ? kOpResultNotYet : kOpResultDone;
}
DETIP_NATIVE(sub_82524320, pinatascriptCallback_Scene_CheckCondition);

// pinatascriptCallback_Avatar_CheckExists(op, inst): done when the referenced avatar exists.
uint32_t pinatascriptCallback_Avatar_CheckExists(pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  return GetAvatar(inst, &CommandOf<pinatascriptCmdName_s>(op)->name) == nullptr ? kOpResultNotYet : kOpResultDone;
}
DETIP_NATIVE(sub_82524358, pinatascriptCallback_Avatar_CheckExists);

// pinatascriptCallback_Avatar_Place(op, inst): a pinata of the command's tag made at its position (its height cleared)
// and yaw, with its age and owner (a seed of class 28 starts in mode 4, a sweet of class 35 rests on the floor), added
// to the script by its reference and unlocked in the journal. The stats aid of the tag is looked up first and not used.
uint32_t pinatascriptCallback_Avatar_Place(pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  constexpr int32_t kClassSeed = 28;
  constexpr int32_t kClassSweet = 35;
  constexpr int32_t kSeedModePlaced = 4;
  auto* cmd = CommandOf<pinatascriptCmdAvatarPlace_s>(op);
  const int32_t tag = cmd->tag;
  char statsAid[obj::kAidSize];
  stats::statsCommonGetStatsAidFromTag(tag, statsAid);
  cmd->position.y = 0.0f;
  const ml::mlRot_s rot = YawRotation(cmd->yaw);
  avatar::avatarInst_s* avatar = spawn::spawn_supportPinataCreateGeneralEx(inst->scene, &cmd->position, &rot, tag, nullptr, cmd->owner, 1.0f, cmd->age);
  const int32_t tagClass = static_cast<int32_t>(avatar->_pinata.tagClass);
  if (tagClass == kClassSeed) {
    *entity::entityAvatarPinataSeedGetMode(avatar) = kSeedModePlaced;
    *entity::entityAvatarPinataSeedGetShouldNotifyAnimalsOnRest(avatar) = 0;
  } else if (tagClass == kClassSweet) {
    support::supportPinataAvatarSweetSetInitialActionRestOnFloor(avatar, entity::entityAvatarPinataSweetGetSweetData(avatar), nullptr, 0u, 0u);
  }
  pinatascriptInstAddAvatarById(inst, avatar, &cmd->name, cmd->value);
  support::supportPinataMsg_Send_JournalEntryUnlock(tag);
  return kOpResultDone;
}
DETIP_NATIVE(sub_82524390, pinatascriptCallback_Avatar_Place);

// pinatascriptCallback_Avatar_SetSaveRef(op, inst): the reference's item gets the command's save reference.
uint32_t pinatascriptCallback_Avatar_SetSaveRef(pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  const auto* cmd = CommandOf<pinatascriptCmdNameWords_s>(op);
  const uint32_t saveRef = cmd->first;
  auto* item = static_cast<pinatascriptRefItem_s*>(pinatascriptReflistInstGetItem(inst->avatars, &cmd->name));
  if (item != nullptr) {
    item->value = saveRef;
  }
  return kOpResultDone;
}
DETIP_NATIVE(sub_82524480, pinatascriptCallback_Avatar_SetSaveRef);

// pinatascriptCallback_Avatar_SetPosition(op, inst): the referenced avatar moved (an actor warped) and turned to the
// command's yaw (an actor's wanted rotation cleared), its matrix rebuilt; not yet when it does not exist.
uint32_t pinatascriptCallback_Avatar_SetPosition(pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  const auto* cmd = CommandOf<pinatascriptCmdAvatarSetPosition_s>(op);
  avatar::avatarInst_s* avatar = GetAvatar(inst, &cmd->name);
  if (avatar == nullptr) {
    return kOpResultNotYet;
  }
  const bool isActor = ObjTypeOf(avatar) == kObjTypeActor;
  if (isActor) {
    support::supportPinataActorPosWarp(avatar, &cmd->position);
  } else {
    avatar::avatarPosSet(avatar, &cmd->position);
  }
  const ml::mlRot_s rot = YawRotation(cmd->yaw);
  avatar::avatarRotSetPYR(avatar, &rot);
  if (isActor) {
    actor::actorBodyInst_s* body = BodyOf(avatar);
    if (body != nullptr) {
      actor::actorBodyRotationClearWantedRotation(body);
    }
  }
  avatar::avatarMtxBuild(avatar);
  return kOpResultDone;
}
DETIP_NATIVE(sub_825244C8, pinatascriptCallback_Avatar_SetPosition);

// pinatascriptCallback_Actor_SetClearBodyFlag(op, inst): one of the referenced actor's pinata body flags set or cleared.
uint32_t pinatascriptCallback_Actor_SetClearBodyFlag(pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  const auto* cmd = CommandOf<pinatascriptCmdNameWords_s>(op);
  avatar::avatarInst_s* actor = GetAvatar(inst, &cmd->name);
  if (actor != nullptr) {
    PinataBodyOf(actor)->flags[cmd->second] = cmd->first != 0 ? 1 : 0;
  }
  return kOpResultDone;
}
DETIP_NATIVE(sub_825245D0, pinatascriptCallback_Actor_SetClearBodyFlag);

// pinatascriptCallback_Actor_ModifyAbility(op, inst): one of the referenced actor's abilities set.
uint32_t pinatascriptCallback_Actor_ModifyAbility(pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  const auto* cmd = CommandOf<pinatascriptCmdNameWords_s>(op);
  avatar::avatarInst_s* actor = GetAvatar(inst, &cmd->name);
  if (actor != nullptr) {
    support::supportPinataMsg_Send_AbilityModify(actor, cmd->first, cmd->second);
  }
  return kOpResultDone;
}
DETIP_NATIVE(sub_82524668, pinatascriptCallback_Actor_ModifyAbility);

// pinatascriptCallback_Actor_ResetSpeechEvents(op, inst): the referenced actor's running speech events stopped.
uint32_t pinatascriptCallback_Actor_ResetSpeechEvents(pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  avatar::avatarInst_s* actor = GetAvatar(inst, &CommandOf<pinatascriptCmdName_s>(op)->name);
  if (actor != nullptr) {
    pinatajuice::pinatajuiceInst_s* juice = pinatajuice::JuiceOf(actor);
    if (juice->speechevents.talking != 0) {
      pinatajuice::pinatajuiceSpeechEventsStop(juice);
    }
  }
  return kOpResultDone;
}
DETIP_NATIVE(sub_825246B8, pinatascriptCallback_Actor_ResetSpeechEvents);

// pinatascriptCallback_Actor_ClearSpeechbank(op, inst): one priority of the referenced actor's speech bank cleared, or
// all three.
uint32_t pinatascriptCallback_Actor_ClearSpeechbank(pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  constexpr uint32_t kPriorities = 3;
  const auto* cmd = CommandOf<pinatascriptCmdNameWords_s>(op);
  avatar::avatarInst_s* actor = GetAvatar(inst, &cmd->name);
  if (actor == nullptr) {
    return kOpResultDone;
  }
  pinataactor::pinataactorSpeechbankInst_s* bank = PinataActorOf(actor)->speechbank;
  if (cmd->first != 0) {
    for (uint32_t priority = 0; priority < kPriorities; ++priority) {
      pinataactor::pinataactorSpeechbankInstClearPriority(bank, priority);
    }
  } else {
    pinataactor::pinataactorSpeechbankInstClearPriority(bank, cmd->second);
  }
  return kOpResultDone;
}
DETIP_NATIVE(sub_82524708, pinatascriptCallback_Actor_ClearSpeechbank);

// pinatascriptCallback_Actor_EnableRandomGossip(op, inst): whether the referenced actor's speech bank may gossip.
uint32_t pinatascriptCallback_Actor_EnableRandomGossip(pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  const auto* cmd = CommandOf<pinatascriptCmdNameWords_s>(op);
  avatar::avatarInst_s* actor = GetAvatar(inst, &cmd->name);
  if (actor != nullptr) {
    PinataActorOf(actor)->speechbank->randomGossipEnabled = cmd->first;
  }
  return kOpResultDone;
}
DETIP_NATIVE(sub_82524790, pinatascriptCallback_Actor_EnableRandomGossip);

// pinatascriptCallback_Actor_SetStrategy(op, inst): the referenced actor's strategy set by name (straight into its
// initial strategy while the actor has no scene).
uint32_t pinatascriptCallback_Actor_SetStrategy(pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  const auto* cmd = CommandOf<pinatascriptCmdStrategy_s>(op);
  avatar::avatarInst_s* actor = GetAvatar(inst, &cmd->name);
  if (actor == nullptr) {
    return kOpResultDone;
  }
  actor::actorStrategyInst_s* strategy = StrategyOf(actor);
  const uint32_t id = actor::actorStrategyIdGetIdFromDb(cmd->strategy);
  if (strategy->actor->scene != nullptr) {
    actor::actorStrategyInstSetStrategyId(strategy, id);
  } else {
    strategy->initialStrategyId = id;
  }
  return kOpResultDone;
}
DETIP_NATIVE(sub_825247E0, pinatascriptCallback_Actor_SetStrategy);

// pinatascriptCallback_Actor_SetNextStrategy(op, inst): the referenced actor's next strategy, by name.
uint32_t pinatascriptCallback_Actor_SetNextStrategy(pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  const auto* cmd = CommandOf<pinatascriptCmdStrategy_s>(op);
  avatar::avatarInst_s* actor = GetAvatar(inst, &cmd->name);
  if (actor != nullptr) {
    *NextStrategyOf(actor) = static_cast<int32_t>(actor::actorStrategyIdGetIdFromDb(cmd->strategy));
  }
  return kOpResultDone;
}
DETIP_NATIVE(sub_82524858, pinatascriptCallback_Actor_SetNextStrategy);

// pinatascriptCallback_Actor_SetHelperGivePropStrategyProp(op, inst): the prop the helpers' give prop strategy gives.
uint32_t pinatascriptCallback_Actor_SetHelperGivePropStrategyProp(pinatascriptOp_s* op, [[maybe_unused]] pinatascriptInst_s* inst) {
  entity::entityStrategyPinataAnimalIdHelperGivePropIndex() = CommandOf<pinatascriptCmdWord_s>(op)->value;
  return kOpResultDone;
}
DETIP_NATIVE(sub_825248B0, pinatascriptCallback_Actor_SetHelperGivePropStrategyProp);

// pinatascriptCallback_Actor_CheckBodyFlag(op, inst): done when one of the referenced actor's pinata body flags is set.
uint32_t pinatascriptCallback_Actor_CheckBodyFlag(pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  const auto* cmd = CommandOf<pinatascriptCmdNameWords_s>(op);
  avatar::avatarInst_s* actor = GetAvatar(inst, &cmd->name);
  if (actor == nullptr) {
    return kOpResultNotYet;
  }
  return PinataBodyOf(actor)->flags[cmd->first] != 0 ? kOpResultDone : kOpResultNotYet;
}
DETIP_NATIVE(sub_825248C8, pinatascriptCallback_Actor_CheckBodyFlag);

// pinatascriptCallback_Actor_TalkToPlayer(op, inst): the referenced actor comes up to talk to the player: its next
// strategy set (unless the command keeps it, or names 1000), its scene's cursor told it is the new target and targeting
// it, then the talk started with the command's speech (when the strategy is not kept). Not yet when the actor is
// missing or the talk could not start.
uint32_t pinatascriptCallback_Actor_TalkToPlayer(pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  constexpr uint32_t kStrategyNone = 1000;
  constexpr uint32_t kTalkKind = 98;
  constexpr uint32_t kCalloutTalk = 3;
  const auto* cmd = CommandOf<pinatascriptCmdTalkToPlayer_s>(op);
  avatar::avatarInst_s* actor = GetAvatar(inst, &cmd->name);
  if (actor == nullptr) {
    return kOpResultNotYet;
  }
  const char* speech = nullptr;
  if (cmd->keepStrategy == 0) {
    if (actor::actorStrategyIdGetIdFromDb(cmd->strategy) != kStrategyNone) {
      *NextStrategyOf(actor) = static_cast<int32_t>(actor::actorStrategyIdGetIdFromDb(cmd->strategy));
    }
    speech = cmd->speech;
  }
  cursor::cursorInst_s* cursor = SceneCursor(actor->scene);
  support::supportPinataMsg_Send_CursorHasNewTargetEx(cursor, actor, nullptr, kCalloutTalk, 1u);
  cursor::meFillTargetInfoStructureEx(cursor->target, actor, nullptr, 1u, 0u);
  return support::supportPinataMsg_Send_TalkToPlayerStart(actor, speech, cmd->first, kTalkKind, cmd->second, cursor) != 0 ? kOpResultDone : kOpResultNotYet;
}
DETIP_NATIVE(sub_82524928, pinatascriptCallback_Actor_TalkToPlayer);

// pinatascriptCallback_Bundles_ReleaseLoadUnit(op, inst): the script's loaded bundles let go.
uint32_t pinatascriptCallback_Bundles_ReleaseLoadUnit([[maybe_unused]] pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&inst->loadUnit);
  inst->bundlesLoading = 0;
  return kOpResultDone;
}
DETIP_NATIVE(sub_82524A18, pinatascriptCallback_Bundles_ReleaseLoadUnit);

// pinatascriptCallback_Builder_CheckOnCall(op, inst): not yet while the garden's builder is in state 1, else done.
uint32_t pinatascriptCallback_Builder_CheckOnCall([[maybe_unused]] pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  constexpr int32_t kBuilderBusy = 1;
  const auto* builder = reinterpret_cast<const entity::scenecontrol::entitySceneControlPinataBuilderInst_s*>(GardenOf(inst)->builder.get());
  return builder->state == kBuilderBusy ? kOpResultNotYet : kOpResultDone;
}
DETIP_NATIVE(sub_82524A58, pinatascriptCallback_Builder_CheckOnCall);

// pinatascriptCallback_UI_SetGuideText(op, inst) (name proposed): the guide text scene shows the command's text.
uint32_t pinatascriptCallback_UI_SetGuideText(pinatascriptOp_s* op, [[maybe_unused]] pinatascriptInst_s* inst) {
  auto* scene = static_cast<ui::GuideText_s*>(ui::uiSystemPinataGetGuideTextScene());
  if (scene != nullptr) {
    ui::GuideText__SetGuideText(scene, reinterpret_cast<const char*>(CommandOf<pinatascriptCmdName_s>(op)->name.bytes), 1u);
  }
  return kOpResultDone;
}
DETIP_NATIVE(sub_82524B00, pinatascriptCallback_UI_SetGuideText);

// pinatascriptCallback_UI_ClearAllButtonFlashes(op, inst): the button menu's story actions emptied.
uint32_t pinatascriptCallback_UI_ClearAllButtonFlashes([[maybe_unused]] pinatascriptOp_s* op, [[maybe_unused]] pinatascriptInst_s* inst) {
  ui::XuiButtonMenuProxy_s* proxy = ui::uiGameGetButtonMenuProxy();
  if (proxy != nullptr) {
    const uint32_t object = ui::uiXuiHandleManagerGetObj(proxy->system->handleManager, proxy->menu);
    ui::uiButtonMenu_s* menu = ui::ButtonMenu__GetObjectFromHandle(object);
    ds::dsList2_s* actions = menu->storyActions;
    actions->listSize = 0;
    actions->top = actions->base.get();
  }
  return kOpResultDone;
}
DETIP_NATIVE(sub_82524B48, pinatascriptCallback_UI_ClearAllButtonFlashes);

// pinatascriptCallback_UI_CheckVideoFinished(op, inst): done when the video scene is gone or in its state 3 to 5. The
// original looks the attract sequence class and its XuiScene base up once (into the frontend's class statics at
// 0x83D1F8C0 and 0x83D1F8BC; natively kept here) and does not use them.
uint32_t pinatascriptCallback_UI_CheckVideoFinished([[maybe_unused]] pinatascriptOp_s* op, [[maybe_unused]] pinatascriptInst_s* inst) {
  static ui::uiXuiClass_s* attractClass = nullptr;
  [[maybe_unused]] static ui::uiXuiClass_s* attractBaseClass = nullptr;
  ui::uiXuiSystem_s* system = ui::uiSystemInstGetXuiSystem();
  if (system == nullptr) {
    return kOpResultNotYet;
  }
  ui::uiXuiHandleManager_s* manager = system->handleManager;
  const ui::uiXuiHandleList_s* holder = manager->lists[kSceneVideo];
  if (holder == nullptr) {
    return kOpResultDone;
  }
  const int32_t handle = FirstHandle(holder);
  if (handle == -1) {
    return kOpResultDone;
  }
  const uint32_t object = ui::uiXuiHandleManagerGetObj(manager, static_cast<uint32_t>(handle));
  if (attractClass == nullptr) {
    attractClass = ui::uiXuiFindClass(u"AttractSequence");
    attractBaseClass = ui::uiXuiFindClass(u"XuiScene");
  }
  void* found = nullptr;
  ui::uiXuiObjectFromHandle(object, &found);
  const int32_t state = static_cast<const ui::uiXuiScene_s*>(found)->state;
  return (state >= 3 && state <= 5) ? kOpResultDone : kOpResultNotYet;
}
DETIP_NATIVE(sub_82524BA0, pinatascriptCallback_UI_CheckVideoFinished);

// pinatascriptCallback_UI_PlayVideo(op, inst) (IDA calls it UI_PlayLocVideo; it plays the command's video by name,
// UI_PlayLocVideo the localised one): the video scene opened for the UI's user, skippable; not yet without the UI.
uint32_t pinatascriptCallback_UI_PlayVideo(pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  ui::uiXuiSystem_s* system = ui::uiSystemInstGetXuiSystem();
  if (system == nullptr) {
    return kOpResultNotYet;
  }
  pinatascriptVideoSceneData_s data{};
  data.unknown_80 = 0;
  data.skippable = 1;
  data.owner = nullptr;
  libcmt::strncpy_s(data.name, kPinataScriptVideoNameSize, CommandOf<pinatascriptCmdPlayVideo_s>(op)->name, kPinataScriptVideoNameSize - 1);
  ui::uiXuiSystemOpenScene(system, kSceneVideo, &data, ui::uiSystemInstGetUserIndex(), inst->owner, 0u, kNoHandle, 0u, 0u, 0u, 0u);
  return kOpResultDone;
}
DETIP_NATIVE(sub_82524C90, pinatascriptCallback_UI_PlayVideo);

// pinatascriptCallback_UI_MakeButtonFlash(op, inst): a button (not 103) made to flash, cleared by hand or not.
uint32_t pinatascriptCallback_UI_MakeButtonFlash(pinatascriptOp_s* op, [[maybe_unused]] pinatascriptInst_s* inst) {
  constexpr uint32_t kButtonNever = 103;
  const auto* cmd = CommandOf<pinatascriptCmdWord_s>(op);
  if (cmd->value != kButtonNever) {
    ui::uiGameFlashButton(cmd->value, cmd->second);
  }
  return kOpResultDone;
}
DETIP_NATIVE(sub_82524E80, pinatascriptCallback_UI_MakeButtonFlash);

// pinatascriptCallback_UI_StopButtonFlash(op, inst): a button stops flashing.
uint32_t pinatascriptCallback_UI_StopButtonFlash(pinatascriptOp_s* op, [[maybe_unused]] pinatascriptInst_s* inst) {
  ui::uiGameFlashButtonStop(CommandOf<pinatascriptCmdWord_s>(op)->value);
  return kOpResultDone;
}
DETIP_NATIVE(sub_82524EB8, pinatascriptCallback_UI_StopButtonFlash);

// pinatascriptCallback_UI_EnableStarMenuItemCloud(op, inst): a star menu item gets a guide cloud (the pinata ui
// system's cloud list).
uint32_t pinatascriptCallback_UI_EnableStarMenuItemCloud(pinatascriptOp_s* op, [[maybe_unused]] pinatascriptInst_s* inst) {
  const int32_t item = static_cast<int32_t>(CommandOf<pinatascriptCmdWord_s>(op)->value);
  ds::dsList2InsertAndSetBlock(&ui::uiSystemPinataGetState()->guideClouds, &item);
  return kOpResultDone;
}
DETIP_NATIVE(sub_82524EE0, pinatascriptCallback_UI_EnableStarMenuItemCloud);

// pinatascriptCallback_UI_SetStarMenuCloudsEnabled(op, inst): the star menu's guide clouds switched on, or off and
// their list emptied.
uint32_t pinatascriptCallback_UI_SetStarMenuCloudsEnabled(pinatascriptOp_s* op, [[maybe_unused]] pinatascriptInst_s* inst) {
  ui::uiSystemPinataState_s* state = ui::uiSystemPinataGetState();
  const uint32_t enabled = CommandOf<pinatascriptCmdWord_s>(op)->value;
  state->guideFlag = enabled;
  if (enabled == 0) {
    state->guideClouds.listSize = 0;
    state->guideClouds.top = state->guideClouds.base.get();
  }
  return kOpResultDone;
}
DETIP_NATIVE(sub_82524F20, pinatascriptCallback_UI_SetStarMenuCloudsEnabled);

// pinatascriptCallback_UI_SetInterface(op, inst): the three button menus shown or hidden, and the cursor's marker
// hidden or shown; not yet without a cursor.
uint32_t pinatascriptCallback_UI_SetInterface(pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  constexpr uint32_t kMenu136 = 136;
  constexpr uint32_t kMenu125 = 125;
  constexpr uint32_t kMenu126 = 126;
  const auto* cmd = CommandOf<pinatascriptCmdSetInterface_s>(op);
  ui::uiGameShowButtonMenu(kMenu136, cmd->showMenu136);
  ui::uiGameShowButtonMenu(kMenu125, cmd->showMenu125);
  ui::uiGameShowButtonMenu(kMenu126, cmd->showMenu126);
  cursor::cursorInst_s* cursor = Cursor(inst);
  if (cursor == nullptr) {
    return kOpResultNotYet;
  }
  cursor::cursorMarkerHide(cursor->marker, cmd->showMarker == 0 ? 1u : 0u, 1u, 1u);
  return kOpResultDone;
}
DETIP_NATIVE(sub_82524F50, pinatascriptCallback_UI_SetInterface);

// pinatascriptCallback_UI_ShowPip(op, inst): a picture in picture shown for the script's owner.
uint32_t pinatascriptCallback_UI_ShowPip(pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  const auto* cmd = CommandOf<pinatascriptCmdShowPip_s>(op);
  const cheats::PipPopup popup(cheats::PipPopupSource::kScript);  // native only: the cheat No Pip Popups (game/cheats)
  ui::uiGameShowPipEx(inst->owner, cmd->speaker, cmd->keepOpen, cmd->cancelOpen, cmd->pip.bytes, nullptr, nullptr, nullptr, 0u, 0u, 0u, kNoHandle, 0u);
  return kOpResultDone;
}
DETIP_NATIVE(sub_82525008, pinatascriptCallback_UI_ShowPip);

// pinatascriptCallback_UI_ShowClosestPinataInfo(op, inst) (name proposed): the pinata of a tag or class closest to the
// cursor found (with the command's attribute flags, ignore flags 5 and the script's search filter) and its remote
// camera opened for the UI's user. Not yet when there is none. (The original passes the cursor's position, guest
// address 0xF54 without a cursor; natively the origin then.)
uint32_t pinatascriptCallback_UI_ShowClosestPinataInfo(pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  constexpr uint32_t kSearchIgnore = 5;
  constexpr uint32_t kAttributeA = 0x00400000u;
  constexpr uint32_t kAttributeB = 0x00800000u;
  auto* cmd = CommandOf<pinatascriptCmdShowClosestPinataInfo_s>(op);
  scene::scenePinataSearchFlags_s flags{};
  flags.locations = 0;
  flags.ignore = kSearchIgnore;
  flags.attributes = 0;
  app::appScene_s* scene = inst->scene;
  cursor::cursorInst_s* cursor = Cursor(inst);
  uint32_t attributes = 0;
  if (cmd->attributeA != 0) {
    attributes = kAttributeA;
    flags.attributes = attributes;
  }
  if (cmd->attributeB != 0) {
    flags.attributes = attributes | kAttributeB;
  }
  pinatascriptSearchFilter_s filter = cmd->filter;
  const ml::mlVec origin{};
  const ml::mlVec* pos = cursor != nullptr ? &cursor->position : &origin;
  avatar::avatarInst_s* found = nullptr;
  if (cmd->byClass != 0) {
    found = scene::scenePinataSearchFindClosestInClassCustom(scene, nullptr, pos, cmd->tagClass, 0u, nullptr, &flags, pinatascriptSearchFilter, 0.0f, &filter);
  } else {
    found = scene::scenePinataSearchFindClosestPinataTagCustom(scene, nullptr, pos, cmd->tag, 0u, nullptr, &flags, pinatascriptSearchFilter, 0.0f, &filter);
  }
  if (found == nullptr) {
    return kOpResultNotYet;
  }
  ui::uiXuiSystem_s* system = ui::uiSystemInstGetXuiSystem();
  if (system != nullptr) {
    ui::uiIngameRemoteCameraAnimalInit_s data{};
    data.animal = found;
    data.faceOnExit = 1;
    ui::uiXuiSystemOpenScene(system, kSceneAnimalCamera, &data, ui::uiSystemInstGetUserIndex(), found, 0u, kNoHandle, 0u, 0u, 0u, 0u);
  }
  return kOpResultDone;
}
DETIP_NATIVE(sub_82525080, pinatascriptCallback_UI_ShowClosestPinataInfo);

// pinatascriptCallback_UI_CloseScene(op, inst) (name proposed): the UI's open scene of id 32 (the first of its handle
// list) closed; not yet when there is none.
uint32_t pinatascriptCallback_UI_CloseScene([[maybe_unused]] pinatascriptOp_s* op, [[maybe_unused]] pinatascriptInst_s* inst) {
  ui::uiXuiSystem_s* system = ui::uiSystemInstGetXuiSystem();
  if (system == nullptr) {
    return kOpResultNotYet;
  }
  ui::uiXuiHandleManager_s* manager = system->handleManager;
  const ui::uiXuiHandleList_s* holder = manager->lists[kSceneClosed];
  if (holder == nullptr) {
    return kOpResultNotYet;
  }
  const int32_t handle = FirstHandle(holder);
  if (handle == -1) {
    return kOpResultNotYet;
  }
  ui::uiXuiScene_s* scene = ui::XuiSystem_c__GetInstance(manager, static_cast<uint32_t>(handle));
  if (scene == nullptr) {
    return kOpResultNotYet;
  }
  ui::XuiClass_Scene__Close(scene);
  return kOpResultDone;
}
DETIP_NATIVE(sub_82525208, pinatascriptCallback_UI_CloseScene);

// pinatascriptCallback_UI_ShowCutsceneRemoteCamera(op, inst): the command's bundles loaded (once; again until they
// are), then the cutscene's remote camera shown for the script's owner, with its caption when that is an aid_ name. The
// guest reads its arguments past the volume from r8 on: it may not be left, has no done callback, no binoculars, and
// closes by itself casting tag kind 1 and cast tag 1.
uint32_t pinatascriptCallback_UI_ShowCutsceneRemoteCamera(pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  auto* cmd = CommandOf<pinatascriptCmdCutsceneCamera_s>(op);
  if (inst->bundlesLoading == 0) {
    asset::assetDbPackageManagerLoadBundlesX(cmd->cutscene.bytes, &inst->loadUnit, 0u, 0);
    inst->bundlesLoading = 1;
  }
  if (asset::assetDbPackageManagerIsUnitLoaded(&inst->loadUnit) == 0) {
    return kOpResultWait;
  }
  const char16_t* caption = nullptr;
  if (std::memcmp(cmd->caption, kAidPrefix, kAidPrefixSize) == 0) {
    caption = ui::uiLocTextGetText(cmd->caption, "cutscene", "overlay");
  }
  ui::uiGameShowCutsceneRemoteCamera(inst->scene, inst->owner, cmd->cutscene.bytes, cmd->cue, cmd->volume, 0u, nullptr, nullptr, 0u, 1u, caption, 1u, 1, 1u);
  return kOpResultDone;
}
DETIP_NATIVE(sub_825252A0, pinatascriptCallback_UI_ShowCutsceneRemoteCamera);

// pinatascriptCallback_Cursor_SetClearLocks(op, inst): cursor locks set or cleared.
uint32_t pinatascriptCallback_Cursor_SetClearLocks(pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  cursor::cursorInst_s* cursor = Cursor(inst);
  if (cursor == nullptr) {
    return kOpResultNotYet;
  }
  const auto* cmd = CommandOf<pinatascriptCmdWord_s>(op);
  const uint32_t mask = cmd->value;
  const uint32_t locks = cursor->lockMask;
  cursor->lockMask = cmd->second != 0 ? (mask | locks) : (locks & ~mask);
  return kOpResultDone;
}
DETIP_NATIVE(sub_82525380, pinatascriptCallback_Cursor_SetClearLocks);

// pinatascriptCallback_Cursor_SetCameraParams(op, inst): the cursor camera's target pitch, distance, height and yaw,
// each when the command sets it (on the partner's camera for a couch cursor).
uint32_t pinatascriptCallback_Cursor_SetCameraParams(pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  cursor::cursorInst_s* cursor = Cursor(inst);
  if (cursor == nullptr) {
    return kOpResultNotYet;
  }
  if (cursor->couch != 0) {
    cursor = cursor::cursorInstGetPartnerCursor(cursor);
  }
  const auto* cmd = CommandOf<pinatascriptCmdCameraParams_s>(op);
  const float* pitch = cmd->setPitch != 0 ? &cmd->pitch : nullptr;
  const float* height = cmd->setHeight != 0 ? &cmd->height : nullptr;
  const float* distance = cmd->setDistance != 0 ? &cmd->distance : nullptr;
  const float* yaw = cmd->setYaw != 0 ? &cmd->yaw : nullptr;
  cursor::cursorCameraSetTargetInfo(cursor->camera, pitch, distance, height, yaw, 0u);
  return kOpResultDone;
}
DETIP_NATIVE(sub_825253D8, pinatascriptCallback_Cursor_SetCameraParams);

// pinatascriptCallback_Cursor_PushLocks(op, inst): the cursor's locks pushed on its lock stack.
uint32_t pinatascriptCallback_Cursor_PushLocks([[maybe_unused]] pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  cursor::cursorInst_s* cursor = Cursor(inst);
  if (cursor == nullptr) {
    return kOpResultNotYet;
  }
  ds::dsList2InsertAndSetBlock(&cursor->lockList, &cursor->lockMask);
  return kOpResultDone;
}
DETIP_NATIVE(sub_825254B0, pinatascriptCallback_Cursor_PushLocks);

// pinatascriptCallback_Cursor_PopLocks(op, inst): the cursor's locks popped from its lock stack (when it has any).
uint32_t pinatascriptCallback_Cursor_PopLocks([[maybe_unused]] pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  cursor::cursorInst_s* cursor = Cursor(inst);
  if (cursor == nullptr) {
    return kOpResultNotYet;
  }
  ds::dsList2_s& stack = cursor->lockList;
  if (stack.top.get() != stack.base.get()) {
    uint8_t* last = stack.top.get() - stack.blockSize;
    if (last != nullptr) {
      cursor->lockMask = *reinterpret_cast<const uint32_t*>(last);
      ds::dsList2RemoveBlock(&stack, last);
    }
  }
  return kOpResultDone;
}
DETIP_NATIVE(sub_82525518, pinatascriptCallback_Cursor_PopLocks);

// pinatascriptCallback_Cursor_ResetSimpleCamera(op, inst): a cursor with the simple controls (type 1) has its camera
// put back to its limits' defaults: free, its +0x20 from the default distance and its +0x24 from the default height,
// which the camera avatar's pincam body takes as its wanted pitch and wanted distance (the original's offsets, +1700
// and +1696).
uint32_t pinatascriptCallback_Cursor_ResetSimpleCamera([[maybe_unused]] pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  constexpr uint32_t kControlsSimple = 1;
  cursor::cursorInst_s* cursor = Cursor(inst);
  if (cursor == nullptr) {
    return kOpResultNotYet;
  }
  if (cursor->controls->type != kControlsSimple) {
    return kOpResultDone;
  }
  if (cursor->couch != 0) {
    cursor = cursor::cursorInstGetPartnerCursor(cursor);
  }
  cursor::cursorCamera_s* camera = cursor->camera;
  camera->free = 1;
  const float distance = camera->limits.distanceDefault;
  camera->distance = distance;
  entity::EntityPincamBodyOf(BodyOf(camera->avatar))->wantedPitch = distance;
  const float height = camera->limits.heightDefault;
  camera->height = height;
  entity::EntityPincamBodyOf(BodyOf(camera->avatar))->wantedDistance = height;
  return kOpResultDone;
}
DETIP_NATIVE(sub_825255A8, pinatascriptCallback_Cursor_ResetSimpleCamera);

// pinatascriptCallback_Cursor_SetPosition(op, inst): the cursor placed at the command's position (its height cleared)
// and turned to its yaw.
uint32_t pinatascriptCallback_Cursor_SetPosition(pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  cursor::cursorInst_s* cursor = Cursor(inst);
  if (cursor == nullptr) {
    return kOpResultNotYet;
  }
  auto* cmd = CommandOf<pinatascriptCmdCursorSetPosition_s>(op);
  const int32_t yaw = cmd->yaw;
  cmd->position.y = 0.0f;
  const ml::mlRot_s rot = YawRotation(yaw);
  cursor::cursorInstSetPosAndRot(cursor, &cmd->position, &rot, 0u);
  return kOpResultDone;
}
DETIP_NATIVE(sub_82525670, pinatascriptCallback_Cursor_SetPosition);

namespace {

// The type of the cursor's tool (8 without one) and its level (0 without one).
constexpr int32_t kToolNone = 8;

int32_t ToolType(const cursor::cursorTool_s* tool) {
  return tool != nullptr ? tool->type : kToolNone;
}

int32_t ToolLevel(const cursor::cursorTool_s* tool) {
  return tool != nullptr ? tool->level : 0;
}

}  // namespace

// pinatascriptCallback_Cursor_OpenTool(op, inst): the cursor switched to the command's tool type and level (the old
// tool killed and the cursor's mode reset first) unless it already holds it.
uint32_t pinatascriptCallback_Cursor_OpenTool(pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  constexpr uint32_t kModeNone = 0;
  constexpr uint32_t kModeTool = 2;
  cursor::cursorInst_s* cursor = Cursor(inst);
  if (cursor == nullptr) {
    return kOpResultNotYet;
  }
  const auto* cmd = CommandOf<pinatascriptCmdWord_s>(op);
  const int32_t level = static_cast<int32_t>(cmd->second);
  const int32_t type = static_cast<int32_t>(cmd->value);
  cursor::cursorTool_s* tool = cursor->tool;
  if (type == ToolType(tool) && level == ToolLevel(tool)) {
    return kOpResultDone;
  }
  cursor->nextSub = level;
  cursor->nextKind = type;
  if (tool != nullptr) {
    cursor::cursorToolKill(&cursor->tool, 1u);
    cursor::cursor_meSetCursorMode(cursor, kModeNone, 0u);
  }
  cursor::cursor_meSetCursorMode(cursor, kModeTool, 0u);
  return kOpResultDone;
}
DETIP_NATIVE(sub_82525720, pinatascriptCallback_Cursor_OpenTool);

// pinatascriptCallback_Cursor_CheckTool(op, inst): done when the cursor holds a tool of the command's type.
uint32_t pinatascriptCallback_Cursor_CheckTool(pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  cursor::cursorInst_s* cursor = Cursor(inst);
  if (cursor == nullptr) {
    return kOpResultNotYet;
  }
  return ToolType(cursor->tool) == static_cast<int32_t>(CommandOf<pinatascriptCmdWord_s>(op)->value) ? kOpResultDone : kOpResultNotYet;
}
DETIP_NATIVE(sub_82525810, pinatascriptCallback_Cursor_CheckTool);

// pinatascriptCallback_Cursor_CheckToolVariant(op, inst) (name proposed): done when the cursor's tool is of the
// command's level.
uint32_t pinatascriptCallback_Cursor_CheckToolVariant(pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  cursor::cursorInst_s* cursor = Cursor(inst);
  if (cursor == nullptr) {
    return kOpResultNotYet;
  }
  return ToolLevel(cursor->tool) == static_cast<int32_t>(CommandOf<pinatascriptCmdWord_s>(op)->value) ? kOpResultDone : kOpResultNotYet;
}
DETIP_NATIVE(sub_82525868, pinatascriptCallback_Cursor_CheckToolVariant);

// pinatascriptCallback_Cursor_HotSwapTool(op, inst): the scene's cursor told to swap to a tool (message 302, level 60
// to cycle the type's tools).
uint32_t pinatascriptCallback_Cursor_HotSwapTool(pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  constexpr uint32_t kMsgHotSwapTool = 302;
  constexpr uint32_t kLevelCycle = 60;
  support::supportPinataMsgCursorHotSwapTool_s msg{};
  const uint32_t tool = CommandOf<pinatascriptCmdWord_s>(op)->value;
  app::appScene_s* scene = inst->scene;
  obj::objMsgInit(&msg.head, kMsgHotSwapTool);
  msg.tool = tool;
  msg.answer = 0;
  msg.level = kLevelCycle;
  cursor::cursorInst_s* cursor = SceneCursor(scene);
  if (cursor != nullptr) {
    obj::objInstSendMsg(&cursor->base.objInstance, &msg.head);
  }
  return kOpResultDone;
}
DETIP_NATIVE(sub_825258C0, pinatascriptCallback_Cursor_HotSwapTool);

// pinatascriptCallback_Cutscene_Play(op, inst): the script's virtual camera connected and made the view, the cutscene
// created in the scene's cutscenes (the cutscenes running counted, the first one blending the cutscene mode in),
// whether the cursor camera is set up after it kept, and its one shot cue played when it has one.
uint32_t pinatascriptCallback_Cutscene_Play(pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  constexpr const char* kCameraName = "cutscene";  // 0x82116428
  constexpr uint32_t kCameraFlags = 8;
  const auto* cmd = CommandOf<pinatascriptCmdCutscenePlay_s>(op);
  cam::camVirt_s* camera = &inst->camera;
  const uint32_t setupCamera = cmd->setupCamera;
  cam::camVirtInit(camera, kCameraName, kCameraFlags);
  cam::camManConnect(0, camera);
  cam::camManSetCameraViewX(0, kCameraName);
  cutscene::cutsceneMainWorkspace_s* cutscenes = &inst->scene->cutscene;
  const uint32_t flags = support::supportPinataCutsceneGetFlags(cmd->cutscene.bytes);
  inst->cutscene = cutscene::cutsceneInstCreate(cutscenes, cmd->cutscene.bytes, flags, 1.0f, camera, nullptr, 1u);
  int32_t* const running = ui::uiGameGetHoldCount();
  if (*running == 0) {
    scene::sceneCutsceneBlendIn();
  }
  ++*running;
  inst->cutsceneSetupCam = setupCamera;
  if (cheats::cheatsScriptCutscenePlayed(inst)) {  // native only: the cheat No Cutscenes ends it at once (game/cheats)
    return kOpResultDone;
  }
  if (cmd->cue[0] != 0) {
    app::appScene_s* scene = inst->scene;
    const float volume = cmd->volume;
    const uint32_t token = audio::audioCueIdGetToken(cmd->cue);
    scene::sceneSfxOneShotHash(scene, &token, nullptr, nullptr, volume);
  }
  return kOpResultDone;
}
DETIP_NATIVE(sub_82525958, pinatascriptCallback_Cutscene_Play);

// pinatascriptCallback_Cutscene_CheckIsComplete(op, inst): done when there is no cutscene or its time reached its
// length.
uint32_t pinatascriptCallback_Cutscene_CheckIsComplete([[maybe_unused]] pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  const cutscene::cutsceneStackNode_s* cutscene = inst->cutscene;
  if (cutscene == nullptr) {
    return kOpResultDone;
  }
  return cutscene::cutsceneInstGetTime(cutscene) < cutscene::cutsceneInstGetLength(cutscene) ? kOpResultNotYet : kOpResultDone;
}
DETIP_NATIVE(sub_82525A68, pinatascriptCallback_Cutscene_CheckIsComplete);

// pinatascriptCallback_Cursor_CheckCursorInGarden(op, inst): done when the cursor may open its tools (it is in the
// garden).
uint32_t pinatascriptCallback_Cursor_CheckCursorInGarden([[maybe_unused]] pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  cursor::cursorInst_s* cursor = Cursor(inst);
  if (cursor == nullptr) {
    return kOpResultNotYet;
  }
  return cursor::cursorInstCanOpenTools(cursor) == 0 ? kOpResultNotYet : kOpResultDone;
}
DETIP_NATIVE(sub_82525A98, pinatascriptCallback_Cursor_CheckCursorInGarden);

// pinatascriptCallback_Actor_AddPhrase(op, inst): a phrase added to the referenced actor's speech bank at the
// command's priority (pinataactorSpeechbankInstAddPhrase, inlined).
uint32_t pinatascriptCallback_Actor_AddPhrase(pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  const auto* cmd = CommandOf<pinatascriptCmdAddPhrase_s>(op);
  avatar::avatarInst_s* actor = GetAvatar(inst, &cmd->name);
  if (actor == nullptr) {
    return kOpResultDone;
  }
  pinataactor::pinataactorSpeechbankInst_s* bank = PinataActorOf(actor)->speechbank;
  pinataactor::speechbankEntry_s entry{};
  const int32_t type = static_cast<int32_t>(cmd->type);
  const uint32_t next = actor::actorStrategyIdGetIdFromDb(cmd->strategy);
  const uint32_t priority = cmd->priority;
  const int32_t repetitions = static_cast<int32_t>(cmd->repetitions);
  libcmt::strncpy_s(entry.phrase, static_cast<uint32_t>(sizeof(entry.phrase)), cmd->phrase, static_cast<uint32_t>(sizeof(entry.phrase)) - 1);
  entry.repetitions = repetitions;
  entry.nextStrategy = next;
  entry.type = type;
  ds::dsListInsertAndSetBlock(&bank->list[priority], &entry);
  return kOpResultDone;
}
DETIP_NATIVE(sub_82525B00, pinatascriptCallback_Actor_AddPhrase);

// pinatascriptCallback_Actor_AddLabelForDedos(op, inst): Dedos (the garden's labelling helper) added to the script by
// the command's reference; not yet without him.
uint32_t pinatascriptCallback_Actor_AddLabelForDedos(pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  const auto* dedos = reinterpret_cast<const entity::scenecontrol::entitySceneControlPinataDedosInst_s*>(GardenOf(inst)->dedos.get());
  if (dedos == nullptr || dedos->dedosActor == nullptr) {
    return kOpResultNotYet;
  }
  const auto* cmd = CommandOf<pinatascriptCmdNameWords_s>(op);
  pinatascriptInstAddAvatarById(inst, dedos->dedosActor, &cmd->name, cmd->first);
  return kOpResultDone;
}
DETIP_NATIVE(sub_82525B88, pinatascriptCallback_Actor_AddLabelForDedos);

// pinatascriptCallback_Actor_ActivateSeedos(op, inst): the garden's Seedos wanted active.
uint32_t pinatascriptCallback_Actor_ActivateSeedos([[maybe_unused]] pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  auto* seedos = reinterpret_cast<entity::scenecontrol::entitySceneControlPinataSeedosInst_s*>(GardenOf(inst)->seedos.get());
  if (seedos != nullptr) {
    seedos->runtime.wantedActivate = 1;
  }
  return kOpResultDone;
}
DETIP_NATIVE(sub_82525BF8, pinatascriptCallback_Actor_ActivateSeedos);

// pinatascriptCallback_Alert_TriggerCharacter(op, inst): a character's line sent as an event, said by the speaker
// reference about the subject reference, with the command's alert parameters; the alert it opens is remembered by the
// command's name when it has one. The original points the parameters' answer (the command's +76) at a word of its frame;
// natively the parameters are copied and point at a local word, which the alert the event makes sets to its id (-1
// when it makes none, and then nothing is remembered).
uint32_t pinatascriptCallback_Alert_TriggerCharacter(pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  const auto* cmd = CommandOf<pinatascriptCmdTriggerCharacter_s>(op);
  uint32_t alert = 0xFFFFFFFFu;
  game::gameEventAlertParams_s params{};
  params.automatic = cmd->automatic;
  params.keepOpen = cmd->keepOpen;
  params.timed = cmd->timed;
  params.dismissable = cmd->dismissable;
  params.viewedCancelled = cmd->viewedCancelled;
  params.answer = &alert;
  params.returnMode = cmd->returnMode;
  params.unknown_1C = cmd->unknown_54;
  const uint32_t character = cmd->character;
  avatar::avatarInst_s* subject = GetAvatar(inst, &cmd->subject);
  avatar::avatarInst_s* speaker = GetAvatar(inst, &cmd->speaker);
  game::gameEventSendCharacter(character, cmd->line.bytes, speaker, reinterpret_cast<game::gameEventCharacterParams_s*>(&params), subject, nullptr, 0u, -1, 0u, -1, 0u);
  if (cmd->name.bytes[0] != 0 && static_cast<int32_t>(alert) != -1) {
    const uint32_t item = alert;
    pinatascriptReflistInstAddItem(inst->alerts, &cmd->name, &item);
  }
  return kOpResultDone;
}
DETIP_NATIVE(sub_82525C20, pinatascriptCallback_Alert_TriggerCharacter);

namespace {

// The alert remembered by a command's name, -1 for none.
int32_t AlertHandle(pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  const auto* item = static_cast<const uint32_t*>(pinatascriptReflistInstGetItem(inst->alerts, &CommandOf<pinatascriptCmdName_s>(op)->name));
  return item != nullptr ? static_cast<int32_t>(*item) : -1;
}

// The alert scene of a handle, null for none.
ui::IngameAlert_s* AlertOf(int32_t handle) {
  const uint32_t object = ui::uiXuiHandleManagerGetObj(ui::uiSystemInstGetXuiSystem()->handleManager, static_cast<uint32_t>(handle));
  if (object == 0) {
    return nullptr;
  }
  return ui::IngameAlert__GetObjectFromHandle(object);
}

}  // namespace

// pinatascriptCallback_Alert_CheckOpened(op, inst): done when the remembered alert was opened (or there is none).
uint32_t pinatascriptCallback_Alert_CheckOpened(pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  const int32_t handle = AlertHandle(op, inst);
  if (handle == -1) {
    return kOpResultDone;
  }
  return ui::uiGameAlertCheckOpened(static_cast<uint32_t>(handle)) == 0 ? kOpResultNotYet : kOpResultDone;
}
DETIP_NATIVE(sub_82525CF8, pinatascriptCallback_Alert_CheckOpened);

// pinatascriptCallback_Alert_CheckViewed(op, inst): done when the remembered alert was viewed (or there is none).
uint32_t pinatascriptCallback_Alert_CheckViewed(pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  const int32_t handle = AlertHandle(op, inst);
  if (handle == -1) {
    return kOpResultDone;
  }
  return ui::uiGameAlertCheckViewed(static_cast<uint32_t>(handle)) == 0 ? kOpResultNotYet : kOpResultDone;
}
DETIP_NATIVE(sub_82525D60, pinatascriptCallback_Alert_CheckViewed);

// pinatascriptCallback_Alert_CheckClosed(op, inst) (name proposed): done when the remembered alert is busy (selected
// on the bar, its +488).
uint32_t pinatascriptCallback_Alert_CheckClosed(pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  const int32_t handle = AlertHandle(op, inst);
  if (handle == -1) {
    return kOpResultNotYet;
  }
  const ui::IngameAlert_s* alert = AlertOf(handle);
  if (alert == nullptr) {
    return kOpResultNotYet;
  }
  return alert->busy != 0 ? kOpResultDone : kOpResultNotYet;
}
DETIP_NATIVE(sub_82525DC8, pinatascriptCallback_Alert_CheckClosed);

// pinatascriptCallback_Alert_CheckGuideDone(op, inst) (name proposed): done when the remembered alert was shown (its
// +1008).
uint32_t pinatascriptCallback_Alert_CheckGuideDone(pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  const int32_t handle = AlertHandle(op, inst);
  if (handle == -1) {
    return kOpResultNotYet;
  }
  const ui::IngameAlert_s* alert = AlertOf(handle);
  if (alert == nullptr) {
    return kOpResultNotYet;
  }
  return alert->shown != 0 ? kOpResultDone : kOpResultNotYet;
}
DETIP_NATIVE(sub_82525E40, pinatascriptCallback_Alert_CheckGuideDone);

// pinatascriptCallback_Alert_ShowGuide(op, inst) (name proposed): the remembered alert shows its guide (the command's
// +40). Always not yet: the script waits on another command.
uint32_t pinatascriptCallback_Alert_ShowGuide(pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  const int32_t handle = AlertHandle(op, inst);
  if (handle != -1) {
    ui::IngameAlert_s* alert = AlertOf(handle);
    if (alert != nullptr) {
      ui::IngameAlert__ShowGuide(alert, CommandOf<pinatascriptCmdNameWords_s>(op)->first, 1u);
    }
  }
  return kOpResultNotYet;
}
DETIP_NATIVE(sub_82525EB8, pinatascriptCallback_Alert_ShowGuide);

namespace {

// The player a stat command reads: the local player when the command asks for it, else the current one.
player::playerInst_s* StatPlayer(uint32_t useLocal) {
  return useLocal != 0 ? player::playerGetWorkspace()->localPlayer.get() : player::playerInstGetCurrentPlayer();
}

uint32_t QueryStat(uint32_t stat, player::playerInst_s* player) {
  return support::supportPinataMsg_Send_QueryPlayerStatForPlayer(stat, player);
}

void SetStat(uint32_t stat, uint32_t value) {
  support::supportPinataMsg_Send_CheekilySetPlayerStat(stat, value);
}

// A count against a wanted count by its comparison: 0 equal, 1 more than, 2 fewer than (unsigned), any other never.
uint32_t CompareCount(uint32_t compare, uint32_t wanted, uint32_t count) {
  bool pass = false;
  if (compare == 0) {
    pass = wanted == count;
  } else if (compare == 1) {
    pass = wanted < count;
  } else if (compare == 2) {
    pass = count < wanted;
  }
  return pass ? kOpResultDone : kOpResultNotYet;
}

}  // namespace

// pinatascriptCallback_Player_CheckStatValue(op, inst): done when the player's stat equals (0), is above (1) or is
// below (2) the command's value, unsigned; other comparisons are never true.
uint32_t pinatascriptCallback_Player_CheckStatValue(pinatascriptOp_s* op, [[maybe_unused]] pinatascriptInst_s* inst) {
  const auto* cmd = CommandOf<pinatascriptCmdCheckStatValue_s>(op);
  const uint32_t value = QueryStat(cmd->stat, StatPlayer(cmd->useLocal));
  const uint32_t wanted = cmd->value;
  bool holds = false;
  switch (cmd->compare) {
    case 0:
      holds = wanted == value;
      break;
    case 1:
      holds = wanted < value;
      break;
    case 2:
      holds = value < wanted;
      break;
    default:
      return kOpResultNotYet;
  }
  return holds ? kOpResultDone : kOpResultNotYet;
}
DETIP_NATIVE(sub_82525F38, pinatascriptCallback_Player_CheckStatValue);

// pinatascriptCallback_Player_CopyStatValue(op, inst): one stat of the current player copied into another. Returns
// not yet (4), as the original does.
uint32_t pinatascriptCallback_Player_CopyStatValue(pinatascriptOp_s* op, [[maybe_unused]] pinatascriptInst_s* inst) {
  const auto* cmd = CommandOf<pinatascriptCmdWord_s>(op);
  SetStat(cmd->value, QueryStat(cmd->second, player::playerInstGetCurrentPlayer()));
  return kOpResultNotYet;
}
DETIP_NATIVE(sub_82526010, pinatascriptCallback_Player_CopyStatValue);

// pinatascriptCallback_Player_GenerateRandomStatValue(op, inst): a stat set to a random value from the command's low
// to its high.
uint32_t pinatascriptCallback_Player_GenerateRandomStatValue(pinatascriptOp_s* op, [[maybe_unused]] pinatascriptInst_s* inst) {
  const auto* cmd = CommandOf<pinatascriptCmdRandomStat_s>(op);
  uint32_t* seed = ml::mlRndGetGlobalPtr();
  const uint32_t low = cmd->low;
  const uint32_t span = cmd->high + 1u - low;
  const float range = static_cast<float>(static_cast<int32_t>(span));
  const float start = static_cast<float>(static_cast<int32_t>(low));
  const float random = ml::mlRndInstStepOneToTwo(seed);
  const int32_t value = ml::fpu::ConvertToInt32TowardZero(start + range * (random - 1.0f));
  SetStat(cmd->stat, static_cast<uint32_t>(value));
  return kOpResultDone;
}
DETIP_NATIVE(sub_82526080, pinatascriptCallback_Player_GenerateRandomStatValue);

// pinatascriptCallback_Player_ModifyStatValue(op, inst): the player told to raise (0, 2) or lower (1, 3) a stat
// (messages 645 and 647).
uint32_t pinatascriptCallback_Player_ModifyStatValue(pinatascriptOp_s* op, [[maybe_unused]] pinatascriptInst_s* inst) {
  struct Modify {
    uint32_t message;
    uint32_t up;
  };
  constexpr Modify kModifies[] = {{645, 1}, {645, 0}, {647, 1}, {647, 0}};
  const auto* cmd = CommandOf<pinatascriptCmdModifyStat_s>(op);
  player::playerInst_s* player = StatPlayer(cmd->useLocal);
  const uint32_t operation = cmd->operation;
  const uint32_t stat = cmd->stat;
  if (operation > 3 || player == nullptr) {
    return kOpResultDone;
  }
  const Modify& modify = kModifies[operation];
  player::playerMsgStat_s msg{};
  obj::objMsgInit(&msg.header, modify.message);
  msg.stat = stat;
  msg.value = modify.up;
  player::playerInstSendMessage(player, &msg);
  return kOpResultDone;
}
DETIP_NATIVE(sub_82526150, pinatascriptCallback_Player_ModifyStatValue);

// pinatascriptCallback_Player_MaskStatValue(op, inst): a stat anded with (0), ored with (1) or set to (2) the
// command's value; set back as it was for other operations.
uint32_t pinatascriptCallback_Player_MaskStatValue(pinatascriptOp_s* op, [[maybe_unused]] pinatascriptInst_s* inst) {
  const auto* cmd = CommandOf<pinatascriptCmdMaskStat_s>(op);
  const uint32_t stat = cmd->stat;
  uint32_t value = QueryStat(stat, player::playerInstGetCurrentPlayer());
  const uint32_t operation = cmd->operation;
  if (operation == 0) {
    value &= cmd->value;
  } else if (operation == 1) {
    value |= cmd->value;
  } else if (operation == 2) {
    value = cmd->value;
  }
  SetStat(stat, value);
  return kOpResultDone;
}
DETIP_NATIVE(sub_825262A8, pinatascriptCallback_Player_MaskStatValue);

// pinatascriptCallback_Player_CheckStatMask(op, inst) (name proposed): done when the current player's stat has any bit
// of the command's mask.
uint32_t pinatascriptCallback_Player_CheckStatMask(pinatascriptOp_s* op, [[maybe_unused]] pinatascriptInst_s* inst) {
  const auto* cmd = CommandOf<pinatascriptCmdWord_s>(op);
  const uint32_t value = QueryStat(cmd->value, player::playerInstGetCurrentPlayer());
  return (cmd->second & value) == 0 ? kOpResultNotYet : kOpResultDone;
}
DETIP_NATIVE(sub_82526358, pinatascriptCallback_Player_CheckStatMask);

// pinatascriptCallback_Player_ModifyExperiencePoints(op, inst): experience points added (0) or taken away (1, not
// below 0): through meSetPlayerPoints while the player's points are valid, else to its pending points. (The original
// passes meSetPlayerPoints a fourth word it does not read.)
uint32_t pinatascriptCallback_Player_ModifyExperiencePoints(pinatascriptOp_s* op, [[maybe_unused]] pinatascriptInst_s* inst) {
  const auto* cmd = CommandOf<pinatascriptCmdWord_s>(op);
  player::playerInst_s* player = player::playerInstGetCurrentPlayer();
  const uint32_t operation = cmd->value;
  const uint32_t points = cmd->second;
  if (operation > 1 || points == 0) {
    return kOpResultDone;
  }
  if (operation == 0) {
    if (player->pointsValid != 0) {
      player::meSetPlayerPoints(player, player->points + points, 0u);
    } else {
      player->pendingPoints += points;
    }
    return kOpResultDone;
  }
  const uint32_t current = player->points;
  if (points > current) {
    if (player->pointsValid != 0) {
      player::meSetPlayerPoints(player, 0u, 1u);
    } else {
      player->pendingPoints = 0;
    }
    return kOpResultDone;
  }
  if (player->pointsValid != 0) {
    player::meSetPlayerPoints(player, current - points, 0u);
  } else {
    player->pendingPoints -= points;
  }
  return kOpResultDone;
}
DETIP_NATIVE(sub_825263D0, pinatascriptCallback_Player_ModifyExperiencePoints);

// pinatascriptCallback_Player_WipeProfile(op, inst): the current player's credits cleared (the tutorial's player in
// just for fun mode keeps them) and its points, its profile wiped and journal entry 383 unlocked.
uint32_t pinatascriptCallback_Player_WipeProfile([[maybe_unused]] pinatascriptOp_s* op, [[maybe_unused]] pinatascriptInst_s* inst) {
  constexpr int32_t kJournalWiped = 383;
  const player::playerInstWorkspace_s* workspace = player::playerGetWorkspace();
  const player::playerInst_s* tutorialPlayer = workspace->tutorialPlayer;
  const uint32_t justForFun = workspace->justForFunFlag;
  player::playerInst_s* player = player::playerInstGetCurrentPlayer();
  const bool hadCredits = player->credits != 0;
  player::profileInst_s* profile = player->profile;
  if (justForFun == 0 || player != tutorialPlayer) {
    player->credits = 0;
    if (hadCredits) {
      player::playerMainUpdateHighestAndLowestCredits(player);
    }
  }
  if (player->pointsValid != 0) {
    player::meSetPlayerPoints(player, 0u, 1u);
  } else {
    player->pendingPoints = 0;
  }
  player::playerProfileWipe(profile, 0u);
  support::supportPinataMsg_Send_JournalEntryUnlock(kJournalWiped);
  return kOpResultDone;
}
DETIP_NATIVE(sub_82526520, pinatascriptCallback_Player_WipeProfile);

namespace {

// The attribute flags a search command's two words ask for.
constexpr uint32_t kAttributeA = 0x00400000u;
constexpr uint32_t kAttributeB = 0x00800000u;

// The requirement memories the filters ask about: the event's kind, the tag and its class (46: any).
constexpr int32_t kMemoryEvent = 9;
constexpr int32_t kMemoryTag = 1615;

// The pinata body flag the target filters want clear.
constexpr uint32_t kBodyFlagFiltered = 24;

bool HasMemory(avatar::avatarInst_s* avatar) {
  return requirements::requirementsMemoryGetMemoryCount(pinatajuice::JuiceOf(avatar)->memoryRequirements, kMemoryEvent, nullptr, kMemoryTag, kTagClassNone, 0, 0, 0, 1, 0, 0u) >= 1;
}

}  // namespace

// pinatascriptCallback_Flagging_SetAvatarFlagged(op, inst): the pinata of a tag or class closest to the cursor found
// (with the command's attribute flags and the script's search filter) and its juice flagged or unflagged. Not yet when
// there is none. (The original passes the cursor's position, guest address 0xF54 without a cursor; natively the origin
// then.)
uint32_t pinatascriptCallback_Flagging_SetAvatarFlagged(pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  auto* cmd = CommandOf<pinatascriptCmdSetAvatarFlagged_s>(op);
  app::appScene_s* scene = inst->scene;
  scene::scenePinataSearchFlags_s flags{};
  cursor::cursorInst_s* cursor = Cursor(inst);
  uint32_t attributes = 0;
  if (cmd->attributeA != 0) {
    attributes = kAttributeA;
    flags.attributes = attributes;
  }
  if (cmd->attributeB != 0) {
    flags.attributes = attributes | kAttributeB;
  }
  const uint32_t byClass = cmd->byClass;
  pinatascriptSearchFilter_s filter = cmd->filter;
  const ml::mlVec origin{};
  const ml::mlVec* pos = cursor != nullptr ? &cursor->position : &origin;
  avatar::avatarInst_s* found = nullptr;
  if (byClass != 0) {
    found = scene::scenePinataSearchFindClosestInClassCustom(scene, nullptr, pos, cmd->tagClass, 0u, nullptr, &flags, pinatascriptSearchFilter, 0.0f, &filter);
  } else {
    found = scene::scenePinataSearchFindClosestPinataTagCustom(scene, nullptr, pos, cmd->tag, 0u, nullptr, &flags, pinatascriptSearchFilter, 0.0f, &filter);
  }
  if (found == nullptr) {
    return kOpResultNotYet;
  }
  pinatajuice::pinatajuiceSetIsFlagged(pinatajuice::JuiceOf(found), cmd->flagged);
  return kOpResultDone;
}
DETIP_NATIVE(sub_82526600, pinatascriptCallback_Flagging_SetAvatarFlagged);

// pinatascriptSearchFilter(filter, avatar) (name proposed): whether a found pinata passes a script's search filter:
// its maturity (0 and 1 for any), its can mate word (a class 0 pinata: 1 wants it set, others clear) and a mode (1 and
// 2 need or forbid a memory of requirement 1615, 3 needs an actor's pinata body flag 24 clear). Returns the last test's
// value.
int32_t pinatascriptSearchFilter(void* filter, avatar::avatarInst_s* avatar) {
  const auto* search = static_cast<const pinatascriptSearchFilter_s*>(filter);
  int32_t result = 1;
  const int32_t maturity = search->maturity;
  if (maturity != 0 && maturity != 1) {
    result = support::supportPinataObjGetMaturity(avatar) == static_cast<uint32_t>(maturity) ? 1 : 0;
    if (result == 0) {
      return 0;
    }
  }
  const int32_t mating = search->mating;
  if (mating != 0 && avatar->_pinata.tagClass == 0) {
    result = static_cast<int32_t>(PinataActorOf(avatar)->canMate);
    if (mating != 1) {
      result = result == 0 ? 1 : 0;
    }
  }
  if (result == 0) {
    return 0;
  }
  const int32_t mode = search->mode;
  if (mode <= 0) {
    return result;
  }
  if (mode <= 2) {
    result = HasMemory(avatar) ? 1 : 0;
    if (mode == 2) {
      result = result == 0 ? 1 : 0;
    }
    return result;
  }
  if (mode != 3) {
    return result;
  }
  if (ObjTypeOf(avatar) != kObjTypeActor) {
    return result;
  }
  return PinataBodyOf(avatar)->flags[kBodyFlagFiltered] == 0 ? 1 : 0;
}
DETIP_NATIVE(sub_82526720, pinatascriptSearchFilter);

// meSearchFilterTargetInGroup1083(group, avatar) (name proposed): whether the animal follows strategy 1083 and its
// target's tag is in the group (a tag group's tags).
int32_t meSearchFilterTargetInGroup1083(void* group, avatar::avatarInst_s* avatar) {
  constexpr uint32_t kStrategy = 1083;
  const auto* strategy = reinterpret_cast<const entity::entityStrategyPinataAnimalInst_s*>(StrategyOf(avatar));
  if (strategy->_strategy.strategyId != kStrategy) {
    return 0;
  }
  const avatar::avatarInst_s* target = strategy->_now.target;
  if (target == nullptr) {
    return 0;
  }
  return support::supportPinataTagGroupIsTagInGroup(target->_pinata.tag, static_cast<const ds::dsList2_s*>(group), 0xFFFFFFFFu) != 0 ? 1 : 0;
}
DETIP_NATIVE(sub_82526878, meSearchFilterTargetInGroup1083);

// meSearchFilterTargetInGroup1105(group, avatar) (name proposed): whether the animal follows strategy 1105 and the
// avatar of the food source it eats has a tag in the group.
int32_t meSearchFilterTargetInGroup1105(void* group, avatar::avatarInst_s* avatar) {
  constexpr uint32_t kStrategy = 1105;
  const auto* strategy = reinterpret_cast<const entity::entityStrategyPinataAnimalInst_s*>(StrategyOf(avatar));
  if (strategy->_strategy.strategyId != kStrategy) {
    return 0;
  }
  const scene::scenePinataFoodSource_s* source = strategy->_eat.foodSource;
  if (source == nullptr || source->avatar == nullptr) {
    return 0;
  }
  return support::supportPinataTagGroupIsTagInGroup(source->avatar->_pinata.tag, static_cast<const ds::dsList2_s*>(group), 0xFFFFFFFFu) != 0 ? 1 : 0;
}
DETIP_NATIVE(sub_825268D8, meSearchFilterTargetInGroup1105);

// pinatascriptCallback_Flagging_ClearAllFlags(op, inst): every pinata of the scene found from the origin (a search of
// any tag and class with attribute 0x02000000) and its juice unflagged; the search's list let go (dsList2Destruct,
// inlined).
uint32_t pinatascriptCallback_Flagging_ClearAllFlags([[maybe_unused]] pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  constexpr uint32_t kAttributeAll = 0x02000000u;
  const ml::mlVec origin{};  // mlVecConstOrigin (0x820EB760)
  app::appScene_s* scene = inst->scene;
  ds::dsList2_s list{};
  scene::scenePinataSearchFlags_s flags{};
  flags.locations = 0;
  flags.ignore = 0;
  flags.attributes = kAttributeAll;
  ds::dsList2ConstructX(&list, static_cast<int32_t>(sizeof(Ptr<avatar::avatarInst_s>)), 0, 0);
  scene::meFindClose(scene, nullptr, &origin, 0u, nullptr, nullptr, &flags, 0u, 0.0f, nullptr, 1u, nullptr, nullptr, &list);
  const auto* end = reinterpret_cast<const Ptr<avatar::avatarInst_s>*>(list.top.get());
  for (const auto* entry = reinterpret_cast<const Ptr<avatar::avatarInst_s>*>(list.base.get()); entry < end; ++entry) {
    pinatajuice::pinatajuiceSetIsFlagged(pinatajuice::JuiceOf(*entry), 0u);
  }
  ds::dsList2Destruct(&list);
  return kOpResultDone;
}
DETIP_NATIVE(sub_82526940, pinatascriptCallback_Flagging_ClearAllFlags);

namespace {

// The command a label of the running code's labels names, null for none.
pinatascriptOp_s* LabelOp(pinatascriptInst_s* inst, const pinatascriptLabel_s* label) {
  const auto* item = static_cast<const Ptr<pinatascriptOp_s>*>(pinatascriptReflistInstGetItem(inst->taskLabels, label));
  return item != nullptr ? item->get() : nullptr;
}

// The wait time for a command: a command other than the one timing sees 0; otherwise the command becomes the timing
// one and the time is returned.
float WaitTime(pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  pinatascriptOp_s* timing = inst->waitCommand;
  if (timing != nullptr && op != timing) {
    return 0.0f;
  }
  const float time = inst->waitTime;
  inst->waitCommand = op;
  return time;
}

// The wait time released by the command that holds it.
void ReleaseWaitTime(pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  if (op == inst->waitCommand) {
    inst->waitTime = 0.0f;
    inst->waitCommand = nullptr;
  }
}

// The first command of a code after op.
pinatascriptOp_s* FindAfter(pinatascriptOp_s* op, uint32_t code) {
  pinatascriptOp_s* end = pinatascriptOpNext(op);
  while (end->code != code) {
    end = pinatascriptOpNext(end);
  }
  return end;
}

}  // namespace

// pinatascriptCallback_FlowControl_Goto(op, inst): the script continues at the label of the command's name.
uint32_t pinatascriptCallback_FlowControl_Goto(pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  pinatascriptOp_s* target = LabelOp(inst, &CommandOf<pinatascriptCmdName_s>(op)->name);
  if (target != nullptr) {
    inst->current = target;
  }
  return kOpResultDone;
}
DETIP_NATIVE(sub_82526AC8, pinatascriptCallback_FlowControl_Goto);

// pinatascriptCallback_FlowControl_WaitStart(op, inst): the commands up to the wait's end (67) run as its condition;
// when it holds, or a timed wait ran out, the script continues after the end (the wait time let go). Else again.
uint32_t pinatascriptCallback_FlowControl_WaitStart(pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  const auto* cmd = CommandOf<pinatascriptCmdWaitStart_s>(op);
  pinatascriptOp_s* end = FindAfter(op, kOpWaitEnd);
  if (pinatascriptInstExecuteConditional(inst, op, end) == kOpResultDone) {
    inst->current = end;
    if (cmd->timed != 0 && inst->waitCommand == op) {
      inst->waitCommand = nullptr;
      inst->waitTime = 0.0f;
    }
    return kOpResultDone;
  }
  if (cmd->timed == 0) {
    return kOpResultWait;
  }
  if (WaitTime(op, inst) < cmd->time) {
    return kOpResultWait;
  }
  pinatascriptOp_s* timing = inst->waitCommand;
  inst->current = end;
  if (op == timing) {
    inst->waitTime = 0.0f;
    inst->waitCommand = nullptr;
  }
  return kOpResultDone;
}
DETIP_NATIVE(sub_82526B30, pinatascriptCallback_FlowControl_WaitStart);

// pinatascriptCallback_FlowControl_Sleep(op, inst): again until the script's wait time reaches the sleep's time.
uint32_t pinatascriptCallback_FlowControl_Sleep(pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  if (WaitTime(op, inst) < CommandOf<pinatascriptCmdFloat_s>(op)->value) {
    return kOpResultWait;
  }
  ReleaseWaitTime(op, inst);
  return kOpResultDone;
}
DETIP_NATIVE(sub_82526C68, pinatascriptCallback_FlowControl_Sleep);

// pinatascriptCallback_FlowControl_IfStart(op, inst): the commands up to the if's end (61) run as its condition; the
// script continues at the end, or after it when the condition failed. Returns 2 (the script moved).
uint32_t pinatascriptCallback_FlowControl_IfStart(pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  pinatascriptOp_s* end = FindAfter(op, kOpIfEnd);
  const uint32_t result = pinatascriptInstExecuteConditional(inst, op, end);
  inst->current = end;
  if (result == kOpResultNotYet) {
    inst->current = pinatascriptOpNext(end);
  }
  return kOpResultMoved;
}
DETIP_NATIVE(sub_82526CC8, pinatascriptCallback_FlowControl_IfStart);

// pinatascriptCallback_FlowControl_IfEnd(op, inst): the end of an if: calls a subroutine (0, returning 2), jumps to a
// label (1) or pops the current task (2, returning 5 when there was none, else 2).
uint32_t pinatascriptCallback_FlowControl_IfEnd(pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  const auto* cmd = CommandOf<pinatascriptCmdIfEnd_s>(op);
  const uint32_t action = cmd->action;
  if (action == 0) {
    pinatascriptInstCallSubroutine(inst, cmd->subroutine.bytes);
    return kOpResultMoved;
  }
  if (action == 1) {
    pinatascriptOp_s* target = LabelOp(inst, &cmd->label);
    if (target != nullptr) {
      inst->current = target;
    }
    return kOpResultDone;
  }
  if (action == 2) {
    return mePopCurrentTask(inst) == 0 ? kOpResultEnd : kOpResultMoved;
  }
  return kOpResultDone;
}
DETIP_NATIVE(sub_82526D88, pinatascriptCallback_FlowControl_IfEnd);

// pinatascriptCallback_Player_CheckActivity(op, inst): done when the player's activity is the command's. (The original
// passes the query the command, which it does not read.)
uint32_t pinatascriptCallback_Player_CheckActivity(pinatascriptOp_s* op, [[maybe_unused]] pinatascriptInst_s* inst) {
  const int32_t activity = support::supportPinataMsg_Send_QueryPlayerActivity();
  return static_cast<int32_t>(CommandOf<pinatascriptCmdWord_s>(op)->value) != activity ? kOpResultNotYet : kOpResultDone;
}
DETIP_NATIVE(sub_82526E40, pinatascriptCallback_Player_CheckActivity);

// pinatascriptCallback_Player_CheckJustForFun(op, inst) (name proposed): done in just for fun mode.
uint32_t pinatascriptCallback_Player_CheckJustForFun([[maybe_unused]] pinatascriptOp_s* op, [[maybe_unused]] pinatascriptInst_s* inst) {
  return player::playerGetWorkspace()->justForFunFlag == 0 ? kOpResultNotYet : kOpResultDone;
}
DETIP_NATIVE(sub_82526E88, pinatascriptCallback_Player_CheckJustForFun);

// pinatascriptCallback_Player_GiveCredits(op, inst) (name proposed): the current player credited the command's
// amount. (The original passes a third word playerCreditsCredit does not read.)
uint32_t pinatascriptCallback_Player_GiveCredits(pinatascriptOp_s* op, [[maybe_unused]] pinatascriptInst_s* inst) {
  player::playerInst_s* player = player::playerInstGetCurrentPlayer();
  if (player != nullptr) {
    player::playerCreditsCredit(player, CommandOf<pinatascriptCmdWord_s>(op)->value);
  }
  return kOpResultDone;
}
DETIP_NATIVE(sub_82526EA8, pinatascriptCallback_Player_GiveCredits);

// pinatascriptCallback_Player_SetPointsValid(op, inst): whether the current player's points count; switching them on
// adds the points held back meanwhile.
uint32_t pinatascriptCallback_Player_SetPointsValid(pinatascriptOp_s* op, [[maybe_unused]] pinatascriptInst_s* inst) {
  player::playerInst_s* player = player::playerInstGetCurrentPlayer();
  const uint32_t valid = CommandOf<pinatascriptCmdWord_s>(op)->value;
  player->pointsValid = valid;
  if (valid != 0 && player->pendingPoints != 0) {
    player::meSetPlayerPoints(player, player->points + player->pendingPoints, 0u);
    player->pendingPoints = 0;
  }
  return kOpResultDone;
}
DETIP_NATIVE(sub_82526F18, pinatascriptCallback_Player_SetPointsValid);

// pinatascriptCallback_FlowControl_WaitOneTick(op, inst): the script moved to the next command, to run on the next
// tick.
uint32_t pinatascriptCallback_FlowControl_WaitOneTick([[maybe_unused]] pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  inst->current = pinatascriptOpNext(inst->current);
  return kOpResultWait;
}
DETIP_NATIVE(sub_82526FB0, pinatascriptCallback_FlowControl_WaitOneTick);

// pinatascriptCallback_FlowControl_NestScript(op, inst): a nested script started in the same scene, for the same owner
// and avatars; this one waits on it.
uint32_t pinatascriptCallback_FlowControl_NestScript(pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  inst->child = pinatascriptInstInitEx(CommandOf<pinatascriptCmdAidOnly_s>(op)->aid.bytes, inst->scene, inst->owner, inst->avatars, 1u, nullptr, nullptr);
  return kOpResultWait;
}
DETIP_NATIVE(sub_82526FF0, pinatascriptCallback_FlowControl_NestScript);

// pinatascriptCallback_FlowControl_CallSubroutine(op, inst): the subroutine of the command's asset called.
uint32_t pinatascriptCallback_FlowControl_CallSubroutine(pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  pinatascriptInstCallSubroutine(inst, CommandOf<pinatascriptCmdAidOnly_s>(op)->aid.bytes);
  return kOpResultMoved;
}
DETIP_NATIVE(sub_82527040, pinatascriptCallback_FlowControl_CallSubroutine);

// pinatascriptCallback_Cursor_CheckCameraBlending(op, inst): done while the cursor camera's pincam body blends a goal
// in (the partner's camera for a couch cursor).
uint32_t pinatascriptCallback_Cursor_CheckCameraBlending([[maybe_unused]] pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  cursor::cursorInst_s* cursor = Cursor(inst);
  if (cursor == nullptr) {
    return kOpResultNotYet;
  }
  if (cursor->couch != 0) {
    cursor = cursor::cursorInstGetPartnerCursor(cursor);
  }
  return entity::EntityPincamBodyOf(BodyOf(cursor->camera->avatar))->blending != 0 ? kOpResultDone : kOpResultNotYet;
}
DETIP_NATIVE(sub_82527070, pinatascriptCallback_Cursor_CheckCameraBlending);

// pinatascriptCallback_Cursor_ClearAllLocks(op, inst): every cursor lock cleared.
uint32_t pinatascriptCallback_Cursor_ClearAllLocks([[maybe_unused]] pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  cursor::cursorInst_s* cursor = Cursor(inst);
  if (cursor == nullptr) {
    return kOpResultNotYet;
  }
  cursor->lockMask = 0;
  return kOpResultDone;
}
DETIP_NATIVE(sub_825271A8, pinatascriptCallback_Cursor_ClearAllLocks);

// pinatascriptCallback_Cursor_CheckBusy(op, inst): done while the cursor is busy.
uint32_t pinatascriptCallback_Cursor_CheckBusy([[maybe_unused]] pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  cursor::cursorInst_s* cursor = Cursor(inst);
  if (cursor == nullptr) {
    return kOpResultNotYet;
  }
  return cursor::cursorInstIsBusy(cursor) != 0 ? kOpResultDone : kOpResultNotYet;
}
DETIP_NATIVE(sub_825272B0, pinatascriptCallback_Cursor_CheckBusy);

namespace {

constexpr float kSecondsPerHour = 3600.0f;   // 0x8216144C
constexpr float kSecondsPerMinute = 60.0f;   // 0x821611C0
constexpr float kSecondsPerDay = 86400.0f;   // 0x821611B0

float SignedToFloat(int32_t value) {
  return static_cast<float>(value);
}

// A time of day in seconds from a command's hours, minutes and seconds.
float TimeOfDay(const pinatascriptCmdTime_s* cmd) {
  const float minutes = SignedToFloat(cmd->minutes);
  const float seconds = SignedToFloat(cmd->seconds);
  const float hours = SignedToFloat(cmd->hours);
  return minutes * kSecondsPerMinute + hours * kSecondsPerHour + seconds;
}

// The garden's clock (the main garden's; the original passes gardenMainGetGarden the command, which it does not read).
pinata::pinataClockState_s* GardenClock() {
  return garden::gardenMainGetGarden()->time;
}

}  // namespace

// pinatascriptCallback_Time_EnableRealTime(op, inst): the garden's clock runs, or not.
uint32_t pinatascriptCallback_Time_EnableRealTime(pinatascriptOp_s* op, [[maybe_unused]] pinatascriptInst_s* inst) {
  GardenClock()->enableTime = CommandOf<pinatascriptCmdWord_s>(op)->value != 0 ? 1u : 0u;
  return kOpResultDone;
}
DETIP_NATIVE(sub_82527AA0, pinatascriptCallback_Time_EnableRealTime);

// pinatascriptCallback_Time_CheckTime(op, inst): done once the garden's time of day is past the command's (counting
// the days passed, of the script's garden, when the command gives a day).
uint32_t pinatascriptCallback_Time_CheckTime(pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  const auto* cmd = CommandOf<pinatascriptCmdTime_s>(op);
  const pinata::pinataClockState_s* clock = GardenClock();
  float wanted = TimeOfDay(cmd);
  float now = clock->time;
  if (cmd->useDay != 0) {
    wanted += static_cast<float>(cmd->day) * kSecondsPerDay;
    const uint32_t days = static_cast<uint32_t>(GardenOf(inst)->time->daysPassed);
    now += static_cast<float>(days) * kSecondsPerDay;
  }
  return now > wanted ? kOpResultDone : kOpResultNotYet;
}
DETIP_NATIVE(sub_82527AE8, pinatascriptCallback_Time_CheckTime);

// pinatascriptCallback_Time_CheckDaysPassed(op, inst): done once the script's garden has run the command's days.
uint32_t pinatascriptCallback_Time_CheckDaysPassed(pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  const uint32_t days = static_cast<uint32_t>(GardenOf(inst)->time->daysPassed);
  return days < CommandOf<pinatascriptCmdWord_s>(op)->value ? kOpResultNotYet : kOpResultDone;
}
DETIP_NATIVE(sub_82527BE0, pinatascriptCallback_Time_CheckDaysPassed);

// pinatascriptCallback_Time_ForceTime(op, inst): the garden's time of day set to the command's.
uint32_t pinatascriptCallback_Time_ForceTime(pinatascriptOp_s* op, [[maybe_unused]] pinatascriptInst_s* inst) {
  const float time = TimeOfDay(CommandOf<pinatascriptCmdTime_s>(op));
  GardenClock()->time = time;
  return kOpResultDone;
}
DETIP_NATIVE(sub_82527C10, pinatascriptCallback_Time_ForceTime);

// pinatascriptCallback_Time_SetScale(op, inst): the garden's clock runs at the command's scale (times 120).
uint32_t pinatascriptCallback_Time_SetScale(pinatascriptOp_s* op, [[maybe_unused]] pinatascriptInst_s* inst) {
  constexpr float kScaleUnit = 120.0f;  // 0x821613FC
  const float scale = CommandOf<pinatascriptCmdFloat_s>(op)->value * kScaleUnit;
  GardenClock()->timeScale = scale;
  return kOpResultDone;
}
DETIP_NATIVE(sub_82527CA0, pinatascriptCallback_Time_SetScale);

// pinatascriptCallback_Timer_Set(op, inst): the script's timer set.
uint32_t pinatascriptCallback_Timer_Set(pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  inst->timer = CommandOf<pinatascriptCmdFloat_s>(op)->value;
  return kOpResultDone;
}
DETIP_NATIVE(sub_82527CE0, pinatascriptCallback_Timer_Set);

// pinatascriptCallback_Timer_CheckExpired(op, inst): done once the script's timer is not above 0.
uint32_t pinatascriptCallback_Timer_CheckExpired([[maybe_unused]] pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  return !(inst->timer > 0.0f) ? kOpResultDone : kOpResultNotYet;
}
DETIP_NATIVE(sub_82527CF0, pinatascriptCallback_Timer_CheckExpired);

// pinatascriptCallback_Tinker_MarkForTinkering(op, inst): the referenced avatar looked up; nothing more is done with
// it in this build.
uint32_t pinatascriptCallback_Tinker_MarkForTinkering(pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  GetAvatar(inst, &CommandOf<pinatascriptCmdName_s>(op)->name);
  return kOpResultDone;
}
DETIP_NATIVE(sub_82527D10, pinatascriptCallback_Tinker_MarkForTinkering);

// pinatascriptCallback_Tag_CheckTag73Unusable(op, inst) (name proposed): done while pinata tag 73 is not usable.
uint32_t pinatascriptCallback_Tag_CheckTag73Unusable([[maybe_unused]] pinatascriptOp_s* op, [[maybe_unused]] pinatascriptInst_s* inst) {
  return support::supportPinataTagIsUsable(kTag73) != 0 ? kOpResultNotYet : kOpResultDone;
}
DETIP_NATIVE(sub_82527D40, pinatascriptCallback_Tag_CheckTag73Unusable);

// pinatascriptCallback_Audio_PlayOneShot(op, inst): a one shot cue played in the script's scene.
uint32_t pinatascriptCallback_Audio_PlayOneShot(pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  const auto* cmd = CommandOf<pinatascriptCmdPlayOneShot_s>(op);
  app::appScene_s* scene = inst->scene;
  const float volume = cmd->volume;
  const uint32_t token = audio::audioCueIdGetToken(cmd->cue);
  scene::sceneSfxOneShotHash(scene, &token, nullptr, nullptr, volume);
  return kOpResultDone;
}
DETIP_NATIVE(sub_82527D78, pinatascriptCallback_Audio_PlayOneShot);

// pinatascriptCallback_Audio_SetAmbient(op, inst): the ambient tune's event set, while the music player has a tune.
uint32_t pinatascriptCallback_Audio_SetAmbient(pinatascriptOp_s* op, [[maybe_unused]] pinatascriptInst_s* inst) {
  const entity::scenecontrol::entitySceneControlPinataAmbientTuneMusicPlayer_s& player = entity::scenecontrol::entitySceneControlPinataAmbientTuneGetMusicPlayer();
  if (player.pushed != nullptr || player.base != nullptr) {
    entity::scenecontrol::entitySceneControlPinataAmbientTuneSetEvent(CommandOf<pinatascriptCmdWord_s>(op)->value);
  }
  return kOpResultDone;
}
DETIP_NATIVE(sub_82527DD8, pinatascriptCallback_Audio_SetAmbient);

namespace {

constexpr uint32_t kMarkerCutsceneAnimal = 26;

// The scene's first marker of the cutscene animal type, null for none.
marker::marker_Common_Structure_s* FirstCutsceneMarker(marker::markerList_s* markers) {
  if (markers->numMarkers == 0) {
    return nullptr;
  }
  auto* first = marker::markerListFirstRecord(markers);
  if (first->markerId == kMarkerCutsceneAnimal) {
    return first;
  }
  return marker::markerListGetNextOfType(markers, first, kMarkerCutsceneAnimal);
}

// A cutscene animal marker's cut scene (its +72), as the commands compare it.
uint32_t CutsceneMarkerId(const support::supportPinataMarkerCutsceneAnimal_s* marker) {
  return marker->cutsceneNum;
}

}  // namespace

// pinatascriptCallback_Cutscene_AddAnimals(op, inst): the animals of the scene's cutscene markers of the command's id
// added.
uint32_t pinatascriptCallback_Cutscene_AddAnimals(pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  app::appScene_s* scene = inst->scene;
  const uint32_t id = CommandOf<pinatascriptCmdWord_s>(op)->value;
  marker::markerList_s* markers = scene->marker.list;
  for (marker::marker_Common_Structure_s* marker = FirstCutsceneMarker(markers); marker != nullptr; marker = marker::markerListGetNextOfType(markers, marker, kMarkerCutsceneAnimal)) {
    auto* animal = reinterpret_cast<support::supportPinataMarkerCutsceneAnimal_s*>(marker);
    if (id == CutsceneMarkerId(animal)) {
      support::meAddCutsceneAnimal(scene, animal);
    }
  }
  return kOpResultDone;
}
DETIP_NATIVE(sub_82527E20, pinatascriptCallback_Cutscene_AddAnimals);

// pinatascriptCallback_Cutscene_RemoveAnimals(op, inst): the animals of the scene's cutscene markers of the command's
// id taken out of the scene with their children (unless already going).
uint32_t pinatascriptCallback_Cutscene_RemoveAnimals(pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  const uint32_t id = CommandOf<pinatascriptCmdWord_s>(op)->value;
  marker::markerList_s* markers = inst->scene->marker.list;
  for (marker::marker_Common_Structure_s* marker = FirstCutsceneMarker(markers); marker != nullptr; marker = marker::markerListGetNextOfType(markers, marker, kMarkerCutsceneAnimal)) {
    auto* animal = reinterpret_cast<support::supportPinataMarkerCutsceneAnimal_s*>(marker);
    if (id != CutsceneMarkerId(animal)) {
      continue;
    }
    auto* avatar = reinterpret_cast<avatar::avatarInst_s*>(animal->inst.get());
    if (avatar->deleteListNode.prevPtr == nullptr) {
      scene::meRecursiveRemove(avatar->tickTreeNode.childPtr, avatar);
      scene::meRemoveInst(avatar);
    }
  }
  return kOpResultDone;
}
DETIP_NATIVE(sub_82527EC0, pinatascriptCallback_Cutscene_RemoveAnimals);

// pinatascriptCallback_Save_Autosave(op, inst): the game saved to its default spot once the script's owner has ticked
// and both the garden and the profile save units have content; again while the UI holds a modal scene or the save
// could not start, not yet before that.
uint32_t pinatascriptCallback_Save_Autosave([[maybe_unused]] pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  const scene::scenePinataSavingWorkspace_s* saving = scene::scenePinataSavingGetWorkspace();
  if (entity::scenecontrol::entitySceneControlPinataScriptOwnerGetTicked(inst->owner) == 0 || saving->units[scene::kSavingUnitGarden].hasContent == 0 || saving->units[scene::kSavingUnitProfile].hasContent == 0) {
    return kOpResultNotYet;
  }
  ui::uiXuiSystem_s* system = ui::uiSystemInstGetXuiSystem();
  if (system != nullptr) {
    const ui::uiXuiFocusManager_s* focus = system->focusManager;
    if (focus != nullptr && focus->modalMode != 0) {
      return kOpResultWait;
    }
  }
  return support::supportPinataSaveGameAutoSaveToDefaultSpot(1u, 1u, 0u, 0u) != 0 ? kOpResultDone : kOpResultWait;
}
DETIP_NATIVE(sub_82527F78, pinatascriptCallback_Save_Autosave);

// pinatascriptCallback_Save_Checkpoint(op, inst): the command's 32 byte checkpoint name kept by the script's owner
// (the script controller resumes there after a load).
uint32_t pinatascriptCallback_Save_Checkpoint(pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  pinatascriptLabel_s* dst = entity::scenecontrol::entitySceneControlPinataScriptOwnerGetCheckpoint(inst->owner);
  const pinatascriptLabel_s* src = &CommandOf<pinatascriptCmdName_s>(op)->name;
  *dst = *src;
  return kOpResultDone;
}
DETIP_NATIVE(sub_82528030, pinatascriptCallback_Save_Checkpoint);

namespace {

// A search for the closest pinata of the command's tag from the origin that passes one of the target filters, with
// the tags of the command's tag group (ignore flags 5 and the attributes given); the group's use let go after. Whether
// one was found.
bool SearchWithTargetFilter(pinatascriptOp_s* op, pinatascriptInst_s* inst, scene::scenePinataSearchExtraFunc filter, uint32_t attributes) {
  constexpr uint32_t kSearchIgnore = 5;
  const auto* cmd = CommandOf<pinatascriptCmdTargetInGroup_s>(op);
  const ml::mlVec origin{};  // mlVecConstOrigin (0x820EB760)
  scene::scenePinataSearchFlags_s flags{};
  flags.ignore = kSearchIgnore;
  flags.attributes = attributes;
  support::supportPinataTagGroup_Unit_s* group = support::supportPinataTagGroupOpenAssetEx(cmd->group.bytes, 1u);
  avatar::avatarInst_s* found = scene::scenePinataSearchFindClosestPinataTagCustom(inst->scene, nullptr, &origin, cmd->tag, 0u, nullptr, &flags, filter, 0.0f, &group->tagGroup);
  --group->referenceCount;
  return found != nullptr;
}

}  // namespace

// pinatascriptCallback_Search_CheckTargetInGroup1083(op, inst) (name proposed): done when a pinata of the command's
// tag in strategy 1083 targets one of the group's tags.
uint32_t pinatascriptCallback_Search_CheckTargetInGroup1083(pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  return SearchWithTargetFilter(op, inst, meSearchFilterTargetInGroup1083, 0u) ? kOpResultDone : kOpResultNotYet;
}
DETIP_NATIVE(sub_82528098, pinatascriptCallback_Search_CheckTargetInGroup1083);

// pinatascriptCallback_Search_CheckTargetInGroup1105(op, inst) (name proposed): as the 1083 search for strategy 1105
// (the food it eats), the search given attribute 0x00400000 when the command is flagged.
uint32_t pinatascriptCallback_Search_CheckTargetInGroup1105(pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  const uint32_t attributes = CommandOf<pinatascriptCmdTargetInGroup_s>(op)->flagged != 0 ? kAttributeA : 0u;
  return SearchWithTargetFilter(op, inst, meSearchFilterTargetInGroup1105, attributes) ? kOpResultDone : kOpResultNotYet;
}
DETIP_NATIVE(sub_82528138, pinatascriptCallback_Search_CheckTargetInGroup1105);

// pinatascriptCallback_Scene_CheckActiveSceneId(op, inst): done when the active scene's id (its unit's, 29 for a scene
// with no unit; appSceneGetThreadId inlined) is the command's.
uint32_t pinatascriptCallback_Scene_CheckActiveSceneId(pinatascriptOp_s* op, [[maybe_unused]] pinatascriptInst_s* inst) {
  const app::appSceneUnit_s* active = app::appSceneGetWorkspace()->activeScene;
  if (active == nullptr) {
    return kOpResultNotYet;
  }
  const app::appScene_s* scene = active->scene;
  if (scene == nullptr) {
    return kOpResultNotYet;
  }
  const int32_t id = app::appSceneGetThreadId(scene);
  return id == static_cast<int32_t>(CommandOf<pinatascriptCmdWord_s>(op)->value) ? kOpResultDone : kOpResultNotYet;
}
DETIP_NATIVE(sub_825281F0, pinatascriptCallback_Scene_CheckActiveSceneId);

// pinatascriptCallback_Scene_GoToFrontend(op, inst): the loading border opened; while tag 73 is not usable the bad
// profile state is cleared. (The original passes the loading border the command, which it does not read.)
uint32_t pinatascriptCallback_Scene_GoToFrontend([[maybe_unused]] pinatascriptOp_s* op, [[maybe_unused]] pinatascriptInst_s* inst) {
  ui::uiGameOpenLoadingBorder();
  if (support::supportPinataTagIsUsable(kTag73) == 0) {
    *ui::uiGameGetBadProfile() = 0;
  }
  return kOpResultDone;
}
DETIP_NATIVE(sub_82528258, pinatascriptCallback_Scene_GoToFrontend);

namespace {

// The flag of the residency an avatar wants (its pinata body's flag 80).
constexpr uint32_t kBodyFlagWantResident = 80;

// The marker mode in which its first token holds what a tool picked up.
constexpr int32_t kMarkerModeHeld = 4;

// A cursor command with no cursor or nothing to test: true when it asks for any class (46) or for tag 1.
uint32_t NoTargetResult(uint32_t byClass, int32_t tag, int32_t tagClass) {
  const bool any = byClass != 0 ? tagClass == kTagClassNone : tag == 1;
  return any ? kOpResultDone : kOpResultNotYet;
}

// Whether an avatar is of the command's tag (or, by class, of its tag class).
bool MatchesTagOrClass(uint32_t byClass, const avatar::avatarInst_s* avatar, int32_t tag, int32_t tagClass) {
  const int32_t avatarTag = avatar->_pinata.tag;
  if (byClass != 0) {
    return support::supportPinataTagClassify(avatarTag) == tagClass;
  }
  return avatarTag == tag;
}

// The cursor commands' tests of an avatar (pinatascriptCmdAvatarChecks_s); kind3 lets memories 3 test the pinata body
// flag 24 of an actor.
bool AvatarPassesChecks(const pinatascriptCmdAvatarChecks_s& checks, avatar::avatarInst_s* avatar, bool kind3) {
  if (checks.testResidency != 0) {
    const int32_t tagClass = static_cast<int32_t>(avatar->_pinata.tagClass);
    uint32_t resident = 1;
    if ((tagClass == 0 || tagClass == 2) && BodyOf(avatar) != nullptr) {
      resident = PinataBodyOf(avatar)->flags[kBodyFlagWantResident];
    }
    if (resident != checks.residency) {
      return false;
    }
  }
  const int32_t maturity = checks.maturity;
  if (maturity != 0 && maturity != 1 && support::supportPinataObjGetMaturity(avatar) != static_cast<uint32_t>(maturity)) {
    return false;
  }
  const int32_t canMate = checks.canMate;
  if (canMate != 0 && avatar->_pinata.tagClass == 0) {
    const uint32_t word = PinataActorOf(avatar)->canMate;
    if (canMate == 1 ? word == 0 : word != 0) {
      return false;
    }
  }
  const int32_t memories = checks.memories;
  if (memories > 0 && memories <= 2) {
    const bool has = HasMemory(avatar);
    return memories == 2 ? !has : has;
  }
  if (kind3 && memories == 3) {
    if (ObjTypeOf(avatar) == kObjTypeActor) {
      return PinataBodyOf(avatar)->flags[kBodyFlagFiltered] == 0;
    }
  }
  return true;
}

// A count command's filter (the scene search flags the count takes): the location flags of its three words, and the
// ignore flags given.
scene::scenePinataSearchFlags_s CountFilter(const uint32_t* locations, uint32_t ignore) {
  scene::scenePinataSearchFlags_s filter{};
  if (ignore != 0) {
    filter.ignore |= ignore;
  }
  uint32_t flags = filter.locations;
  if (locations[0] != 0) {
    flags |= 1;
    filter.locations = flags;
  }
  if (locations[1] != 0) {
    flags |= 2;
    filter.locations = flags;
  }
  if (locations[2] != 0) {
    flags |= 4;
    filter.locations = flags;
  }
  return filter;
}

// scenePinataCount_meCountSceneObjects as the count commands call it: the three values as the size, residency and
// maturity, any value, size and kind (10), the accessory test off (1), each counted once.
uint32_t CountSceneObjects(int32_t sceneId, int32_t tag, int32_t tagClass, const scene::scenePinataSearchFlags_s& filter, const uint32_t* values) {
  constexpr uint32_t kKindAny = 10;
  constexpr uint32_t kAccessoryAny = 1;
  return static_cast<uint32_t>(scene::scenePinataCount_meCountSceneObjects(sceneId, tag, tagClass, &filter, values[0], values[1], values[2], 0u, 0u, 0u, kKindAny, kAccessoryAny, 0u, 0u));
}

}  // namespace

// pinatascriptCallback_Cursor_CheckCarrying(op, inst) (name proposed): done when one of the avatars the cursor's marker
// moved out of its way is of the command's tag (or class); with no cursor or none moved, when it asks for any.
uint32_t pinatascriptCallback_Cursor_CheckCarrying(pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  const auto* cmd = CommandOf<pinatascriptCmdCursorCheck_s>(op);
  const int32_t tag = cmd->tag;
  const int32_t tagClass = cmd->tagClass;
  cursor::cursorInst_s* cursor = SceneCursor(inst->scene);
  if (cursor == nullptr) {
    return NoTargetResult(cmd->byClass, tag, tagClass);
  }
  const ds::dsList2_s& list = cursor->marker->lifted;
  const uint8_t* end = list.top;
  const uint8_t* entry = list.base;
  if (entry == end) {
    return NoTargetResult(cmd->byClass, tag, tagClass);
  }
  for (; entry < end; entry += list.blockSize) {
    if (MatchesTagOrClass(cmd->byClass, *reinterpret_cast<const Ptr<avatar::avatarInst_s>*>(entry), tag, tagClass)) {
      return kOpResultDone;
    }
  }
  return kOpResultNotYet;
}
DETIP_NATIVE(sub_825279B0, pinatascriptCallback_Cursor_CheckCarrying);

// pinatascriptCallback_Cursor_CheckPickedUp(op, inst) (name proposed): done when the cursor's marker picked up an
// avatar of the tag (or class) that passes the command's tests; with none, when it asks for any.
uint32_t pinatascriptCallback_Cursor_CheckPickedUp(pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  const auto* cmd = CommandOf<pinatascriptCmdCursorCheck_s>(op);
  const int32_t tag = cmd->tag;
  const int32_t tagClass = cmd->tagClass;
  cursor::cursorInst_s* cursor = SceneCursor(inst->scene);
  avatar::avatarInst_s* avatar = cursor != nullptr ? cursor::cursorMarkerGetPickedUp(cursor->marker) : nullptr;
  if (avatar == nullptr) {
    return NoTargetResult(cmd->byClass, tag, tagClass);
  }
  return MatchesTagOrClass(cmd->byClass, avatar, tag, tagClass) && AvatarPassesChecks(cmd->checks, avatar, false) ? kOpResultDone : kOpResultNotYet;
}
DETIP_NATIVE(sub_825275A8, pinatascriptCallback_Cursor_CheckPickedUp);

// pinatascriptCallback_Cursor_CheckHeld(op, inst) (name proposed): as the picked up check, for the avatar the marker's
// first token holds in its mode 4 (the token's juice's picked up avatar).
uint32_t pinatascriptCallback_Cursor_CheckHeld(pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  const auto* cmd = CommandOf<pinatascriptCmdCursorCheck_s>(op);
  const int32_t tag = cmd->tag;
  const int32_t tagClass = cmd->tagClass;
  cursor::cursorInst_s* cursor = SceneCursor(inst->scene);
  avatar::avatarInst_s* avatar = nullptr;
  if (cursor != nullptr) {
    cursor::cursorMarker_s* marker = cursor->marker;
    if (marker->mode == kMarkerModeHeld) {
      avatar = pinatajuice::pinatajuiceGetPickedUp(pinatajuice::JuiceOf(marker->tokens[0]));
    }
  }
  if (avatar == nullptr) {
    return NoTargetResult(cmd->byClass, tag, tagClass);
  }
  return MatchesTagOrClass(cmd->byClass, avatar, tag, tagClass) && AvatarPassesChecks(cmd->checks, avatar, false) ? kOpResultDone : kOpResultNotYet;
}
DETIP_NATIVE(sub_825277A0, pinatascriptCallback_Cursor_CheckHeld);

// pinatascriptCallback_Cursor_CheckTarget(op, inst): done when the cursor's target avatar is of the tag (or class),
// the cursor holds a tool of the command's type (when asked; 8 is none) and the avatar passes the command's tests;
// with no target, when it asks for any.
uint32_t pinatascriptCallback_Cursor_CheckTarget(pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  const auto* cmd = CommandOf<pinatascriptCmdCursorCheckTarget_s>(op);
  const int32_t tag = cmd->tag;
  const int32_t tagClass = cmd->tagClass;
  app::appScene_s* scene = inst->scene;
  cursor::cursorInst_s* cursor = SceneCursor(scene);
  const cursor::cursorTarget_s* target = cursor != nullptr ? cursor->target.get() : nullptr;
  avatar::avatarInst_s* avatar = target != nullptr ? target->info.avatar.get() : nullptr;
  if (avatar == nullptr) {
    return NoTargetResult(cmd->byClass, tag, tagClass);
  }
  if (!MatchesTagOrClass(cmd->byClass, avatar, tag, tagClass)) {
    return kOpResultNotYet;
  }
  if (cmd->testTool != 0) {
    if (static_cast<int32_t>(cmd->tool) != ToolType(SceneCursor(scene)->tool)) {
      return kOpResultNotYet;
    }
  }
  return AvatarPassesChecks(cmd->checks, avatar, true) ? kOpResultDone : kOpResultNotYet;
}
DETIP_NATIVE(sub_82527308, pinatascriptCallback_Cursor_CheckTarget);

// pinatascriptCallback_Garden_CheckTagClassCount(op, inst): done when the count of the class in the top garden scene,
// with the command's filter, compares with the wanted count as asked.
uint32_t pinatascriptCallback_Garden_CheckTagClassCount(pinatascriptOp_s* op, [[maybe_unused]] pinatascriptInst_s* inst) {
  constexpr int32_t kTagAny = 1;
  const auto* cmd = CommandOf<pinatascriptCmdTagClassCount_s>(op);
  const scene::scenePinataSearchFlags_s filter = CountFilter(cmd->locations, 0u);
  const int32_t sceneId = app::appSceneGetThreadId(garden::gardenMainGetTopMostGardenScene());
  const uint32_t count = CountSceneObjects(sceneId, kTagAny, cmd->tagClass, filter, cmd->values);
  return CompareCount(cmd->compare.compare, cmd->compare.wanted, count);
}
DETIP_NATIVE(sub_82523D20, pinatascriptCallback_Garden_CheckTagClassCount);

// pinatascriptCallback_Garden_CheckTagCount(op, inst): done when the count of the tag (any class) in the top garden
// scene, with the command's filter (ignore flags 5, attribute 0x00800000 when asked, and one of two attributes for each
// of its two kinds), compares with the wanted count as asked.
uint32_t pinatascriptCallback_Garden_CheckTagCount(pinatascriptOp_s* op, [[maybe_unused]] pinatascriptInst_s* inst) {
  constexpr uint32_t kSearchIgnore = 5;
  const auto* cmd = CommandOf<pinatascriptCmdTagCount_s>(op);
  scene::scenePinataSearchFlags_s filter = CountFilter(cmd->locations, kSearchIgnore);
  uint32_t flags = filter.attributes;
  if (cmd->attributeA != 0) {
    flags |= kAttributeB;
    filter.attributes = flags;
  }
  if (cmd->kindB == 1) {
    flags |= 0x10000000u;
    filter.attributes = flags;
  } else if (cmd->kindB == 2) {
    flags |= 0x20000000u;
    filter.attributes = flags;
  }
  if (cmd->kindC == 1) {
    filter.attributes = flags | 0x40000000u;
  } else if (cmd->kindC == 2) {
    filter.attributes = flags | 0x80000000u;
  }
  const int32_t sceneId = app::appSceneGetThreadId(garden::gardenMainGetTopMostGardenScene());
  const uint32_t count = CountSceneObjects(sceneId, cmd->tag, kTagClassNone, filter, cmd->values);
  return CompareCount(cmd->compare.compare, cmd->compare.wanted, count);
}
DETIP_NATIVE(sub_82523E70, pinatascriptCallback_Garden_CheckTagCount);

// pinatascriptCallback_Garden_CheckTagGroupCount(op, inst): done when the count over every tag of the command's tag
// group in the top garden scene, with its filter (ignore flags 5), compares with the wanted count as asked. The group's
// use is let go after.
uint32_t pinatascriptCallback_Garden_CheckTagGroupCount(pinatascriptOp_s* op, [[maybe_unused]] pinatascriptInst_s* inst) {
  constexpr uint32_t kSearchIgnore = 5;
  const auto* cmd = CommandOf<pinatascriptCmdTagGroupCount_s>(op);
  const scene::scenePinataSearchFlags_s filter = CountFilter(cmd->locations, kSearchIgnore);
  support::supportPinataTagGroup_Unit_s* group = support::supportPinataTagGroupOpenAssetEx(cmd->group.bytes, 1u);
  const ds::dsList2_s& tags = group->tagGroup;
  const uint32_t count = tags.listSize;
  uint32_t total = 0;
  for (uint32_t index = 0; index < count; ++index) {
    const int32_t tag = reinterpret_cast<const support::supportPinataTagGroupEntry_s*>(tags.base.get() + tags.blockSize * index)->value;
    const int32_t sceneId = app::appSceneGetThreadId(garden::gardenMainGetTopMostGardenScene());
    total += CountSceneObjects(sceneId, tag, kTagClassNone, filter, cmd->values);
  }
  --group->referenceCount;
  return CompareCount(cmd->compare.compare, cmd->compare.wanted, total);
}
DETIP_NATIVE(sub_82524030, pinatascriptCallback_Garden_CheckTagGroupCount);

}  // namespace detip::native::pinatascript
