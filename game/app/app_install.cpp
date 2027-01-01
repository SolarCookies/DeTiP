// app_install, native only: the tables the guest's image holds from its start, filled before the game's main runs.
//
// On the console every object class's function table getter sits in the class table (0x82BF02E8), and every
// serialiser and function address table is constant data. Natively each module hands its entries to the tables through
// an Install function (docs/native_consolidation.md, Install functions; docs/detip_native.md, Object classes), and a
// class whose module has none yet has its getter set here. appInstallNativeTables runs them all once, before
// main_ReleaseNotOptBuild, so the first object made or save loaded finds every class and serialiser in place.
//
// The functions are declared here rather than through their modules' headers, which do not all compile in one
// translation unit; each is declared in the header named beside its group.

#include "game/app/app_install.h"

#include "game/obj/obj.h"

namespace detip::native::actor {
void actorClassFuncGetInstall();  // game/actor/actor.h
void actorMindGoalSerialiseInstall();  // game/actor/actor_mind_goal.h
void actorMindSerialiseInstall();  // game/actor/actor_mind.h
void actorSerialiseInstall();  // game/actor/actor.h
}  // namespace detip::native::actor

namespace detip::native::avatar {
void avatarClassFuncGetInstall();  // game/avatar/avatar.h
}  // namespace detip::native::avatar

namespace detip::native::background {
void backgroundClassFuncGetInstall();  // game/background/background.h
}  // namespace detip::native::background

namespace detip::native::bif {
void bifClassFuncGetInstall();  // game/bif/bif.h
}  // namespace detip::native::bif

namespace detip::native::cursor {
void cursorInstall();  // game/cursor/cursor.h
}  // namespace detip::native::cursor

namespace detip::native::diggablesurface {
void diggableSurfaceSerialiseInstall();  // game/diggablesurface/diggablesurface.h
}  // namespace detip::native::diggablesurface

namespace detip::native::entity {
void entityAvatarFxExplodePartsInstall();  // game/entity/entity_avatar/entity_avatar_fx/entity_avatar_fx_explodeparts.h
void entityAvatarMiscAnimDeleteInstall();  // game/entity/entity_avatar/entity_avatar_misc/entity_avatar_misc_animdelete.h
void entityAvatarPinataBagInstall();  // game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bag/entity_avatar_pinata_bag.h
void entityAvatarPinataBifTreeInstall();  // game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_biftree/entity_avatar_pinata_biftree.h
void entityAvatarPinataBouncerBoardInstall();  // game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bud/entity_avatar_pinata_bud_bouncerboard.h
void entityAvatarPinataBudInstall();  // game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bud/entity_avatar_pinata_bud.h
void entityAvatarPinataCameraTargetInstall();  // game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_cameratarget/entity_avatar_pinata_cameratarget.h
void entityAvatarPinataCompetitorInstall();  // game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_cameratarget/entity_avatar_pinata_competitor.h
void entityAvatarPinataContractInstall();  // game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_contract/entity_avatar_pinata_contract.h
void entityAvatarPinataCursorInstall();  // game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_cursor/entity_avatar_pinata_cursor.h
void entityAvatarPinataFertiliserInstall();  // game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_fertiliser.h
void entityAvatarPinataFertiliserPileInstall();  // game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_fertiliserpile/entity_avatar_pinata_fertiliserpile.h
void entityAvatarPinataFlowerHeadInstall();  // game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_flowerhead/entity_avatar_pinata_flowerhead.h
void entityAvatarPinataFruitInstall();  // game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_fruit/entity_avatar_pinata_fruit.h
void entityAvatarPinataJournalInstall();  // game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_journal/entity_avatar_pinata_journal.h
void entityAvatarPinataLifeSweetInstall();  // game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_lifesweet/entity_avatar_pinata_lifesweet.h
void entityAvatarPinataMoneyInstall();  // game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_money/entity_avatar_pinata_money.h
void entityAvatarPinataPacketInstall();  // game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_packet/entity_avatar_pinata_packet.h
void entityAvatarPinataProduceInstall();  // game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_produce/entity_avatar_pinata_produce.h
void entityAvatarPinataProjectileInstall();  // game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_projectile/entity_avatar_pinata_projectile.h
void entityAvatarPinataPropInstall();  // game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_prop/entity_avatar_pinata_prop.h
void entityAvatarPinataSeedHoleInstall();  // game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_seedhole.h
void entityAvatarPinataSeedInstall();  // game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_seed/entity_avatar_pinata_seed.h
void entityAvatarPinataShopKeeperInstall();  // game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_shopkeeper/entity_avatar_pinata_shopkeeper.h
void entityAvatarPinataSlotMachineInstall();  // game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_slotmachine/entity_avatar_pinata_slotmachine.h
void entityAvatarPinataSweetInstall();  // game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_sweet/entity_avatar_pinata_sweet.h
void entityAvatarPinataTrickStickInstall();  // game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_trickstick/entity_avatar_pinata_trickstick.h
void entityAvatarPinataVegetableInstall();  // game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_vegetable/entity_avatar_pinata_vegetable.h
void entityAvatarPinataWateringCanInstall();  // game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_wateringcan.h
void entityBodyPinataAnimalSerialiseInstall();  // game/entity/entity_body/entity_body_pinata/entity_body_pinata_animal.h
void entityMindPinataAnimalTrappedFunctionAddressInstall();  // game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_trapped.h
void entityMoveSerialiseInstall();  // game/entity/entity_move/entity_move_pinata.h
void entityStatePinataExplodeSerialiseInstall();  // game/entity/entity_state/entity_state_pinata/entity_state_pinata_explode.h
void entityStatePinataFightSerialiseInstall();  // game/entity/entity_state/entity_state_pinata/entity_state_pinata_fight.h
void entityStatePinataFlyIntoSerialiseInstall();  // game/entity/entity_state/entity_state_pinata/entity_state_pinata_flyinto.h
void entityStatePinataFlySerialiseInstall();  // game/entity/entity_state/entity_state_pinata/entity_state_pinata_fly.h
void entityStatePinataImpactSerialiseInstall();  // game/entity/entity_state/entity_state_pinata/entity_state_pinata_impact.h
void entityStatePinataPathSerialiseInstall();  // game/entity/entity_state/entity_state_pinata/entity_state_pinata_path.h
void entityStatePinataStandSerialiseInstall();  // game/entity/entity_state/entity_state_pinata/entity_state_pinata_stand.h
void entityStatePinataStrafeSerialiseInstall();  // game/entity/entity_state/entity_state_pinata/entity_state_pinata_strafe.h
void entityStatePinataTiptoeSerialiseInstall();  // game/entity/entity_state/entity_state_pinata/entity_state_pinata_tiptoe.h
void entityStatePinataTurnSerialiseInstall();  // game/entity/entity_state/entity_state_pinata/entity_state_pinata_turn.h
void entityStatePinataWalkSerialiseInstall();  // game/entity/entity_state/entity_state_pinata/entity_state_pinata_walk.h
void entityStrategyPinataAnimalClassFuncGetInstall();  // game/entity/entity_strategy/entity_strategy_decl_animal.h
void entityStrategyPinataAnimalSerialiseInstall();  // game/entity/entity_strategy/entity_strategy_decl_animal.h
void entityStrategyPincamClassFuncGetInstall();  // game/entity/entity_strategy/entity_strategy_decl_eat.h
void entityStrategyPincamSerialiseInstall();  // game/entity/entity_strategy/entity_strategy_decl_eat.h
void entityAvatarPinataBifPlantFunctionAddressInstall();  // game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bifplant/entity_avatar_pinata_bifplant.h
obj::objFunc_s* entityAvatarPinataBifPlantClassFuncGet();  // game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bifplant/entity_avatar_pinata_bifplant.h
obj::objFunc_s* entityAvatarPinataCrateClassFuncGet();  // game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_crate/entity_avatar_pinata_crate.h
obj::objFunc_s* entityAvatarPinataEggClassFuncGet();  // game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_egg/entity_avatar_pinata_egg.h
obj::objFunc_s* entityAvatarPinataFenceClassFuncGet();  // game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_fence/entity_avatar_pinata_fence.h
obj::objFunc_s* entityAvatarPinataHomeClassFuncGet();  // game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_home/entity_avatar_pinata_home.h
obj::objFunc_s* entityAvatarPinataHouseBlockClassFuncGet();  // game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_houseblock/entity_avatar_pinata_houseblock.h
obj::objFunc_s* entityAvatarPinataPavingClassFuncGet();  // game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_paving/entity_avatar_pinata_paving.h
obj::objFunc_s* entityAvatarPinataSignpostClassFuncGet();  // game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_signpost/entity_avatar_pinata_signpost.h
obj::objFunc_s* entityAvatarPinataSpadeClassFuncGet();  // game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_spade/entity_avatar_pinata_spade.h
obj::objFunc_s* entityAvatarPinataSpadePartClassFuncGet();  // game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_spadepart/entity_avatar_pinata_spadepart.h
obj::objFunc_s* entityAvatarPinataStoreClassFuncGet();  // game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_store/entity_avatar_pinata_store.h
obj::objFunc_s* entityAvatarPinataSurfaceClassFuncGet();  // game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_store/entity_avatar_pinata_store.h
obj::objFunc_s* entityAvatarPinataToyClassFuncGet();  // game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_trap/entity_avatar_pinata_trap.h
obj::objFunc_s* entityAvatarPinataTrapClassFuncGet();  // game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_trap/entity_avatar_pinata_trap.h
obj::objFunc_s* entityBodyPinataAnimalClassFuncGet();  // game/entity/entity_body/entity_body_pinata/entity_body_pinata_animal.h
obj::objFunc_s* entityBodyPinataClassFuncGet();  // game/entity/entity_body/entity_body_pinata.h
obj::objFunc_s* entityBodyPincamClassFuncGet();  // game/entity/entity_body/entity_body_pincam.h
obj::objFunc_s* entityMindPadControlClassFuncGet();  // game/entity/entity_mind/entity_mind_padcontrol.h
obj::objFunc_s* entityMindPinataAnimalClassFuncGet();  // game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_class.h
obj::objFunc_s* entityMindPinataAnimalIMapCellFormatClassFuncGet();  // game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_imap/entity_mind_pinata_animal_imap_cellformat.h
obj::objFunc_s* entityMindPinataBasicClassFuncGet();  // game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_basic/entity_mind_pinata_basic_class.h
obj::objFunc_s* entityMindPincamClassFuncGet();  // game/entity/entity_mind/entity_mind_pincam.h
obj::objFunc_s* entityMovePinataClassFuncGet();  // game/entity/entity_move/entity_move_pinata.h
obj::objFunc_s* entityMoveXYZnoGClassFuncGet();  // game/entity/entity_move/entity_move_xyznog.h
obj::objFunc_s* entityMoveXZGravityClassFuncGet();  // game/entity/entity_move/entity_move_xzgravity.h
obj::objFunc_s* entityStatePinataAnim2StandClassFuncGet();  // game/entity/entity_state/entity_state_pinata/entity_state_pinata_anim2stand.h
obj::objFunc_s* entityStatePinataClimbClassFuncGet();  // game/entity/entity_state/entity_state_pinata/entity_state_pinata_climb.h
obj::objFunc_s* entityStatePinataCocoonClassFuncGet();  // game/entity/entity_state/entity_state_pinata/entity_state_pinata_cocoon.h
obj::objFunc_s* entityStatePinataConcentrateClassFuncGet();  // game/entity/entity_state/entity_state_pinata/entity_state_pinata_concentrate.h
obj::objFunc_s* entityStatePinataDizzyClassFuncGet();  // game/entity/entity_state/entity_state_pinata/entity_state_pinata_dizzy.h
obj::objFunc_s* entityStatePinataDrinkClassFuncGet();  // game/entity/entity_state/entity_state_pinata/entity_state_pinata_drink.h
obj::objFunc_s* entityStatePinataEatClassFuncGet();  // game/entity/entity_state/entity_state_pinata/entity_state_pinata_eat.h
obj::objFunc_s* entityStatePinataExplodeClassFuncGet();  // game/entity/entity_state/entity_state_pinata/entity_state_pinata_explode.h
obj::objFunc_s* entityStatePinataFightClassFuncGet();  // game/entity/entity_state/entity_state_pinata/entity_state_pinata_fight.h
obj::objFunc_s* entityStatePinataFlyClassFuncGet();  // game/entity/entity_state/entity_state_pinata/entity_state_pinata_fly.h
obj::objFunc_s* entityStatePinataFlyIntoClassFuncGet();  // game/entity/entity_state/entity_state_pinata/entity_state_pinata_flyinto.h
obj::objFunc_s* entityStatePinataFlyPathClassFuncGet();  // game/entity/entity_state/entity_state_pinata/entity_state_pinata_flypath.h
obj::objFunc_s* entityStatePinataGiveDrugsClassFuncGet();  // game/entity/entity_state/entity_state_pinata/entity_state_pinata_givedrugs.h
obj::objFunc_s* entityStatePinataGroomClassFuncGet();  // game/entity/entity_state/entity_state_pinata/entity_state_pinata_groom.h
obj::objFunc_s* entityStatePinataHelpClassFuncGet();  // game/entity/entity_state/entity_state_pinata/entity_state_pinata_help.h
obj::objFunc_s* entityStatePinataHiddenClassFuncGet();  // game/entity/entity_state/entity_state_pinata/entity_state_pinata_hidden.h
obj::objFunc_s* entityStatePinataHumanRocketClassFuncGet();  // game/entity/entity_state/entity_state_pinata/entity_state_pinata_humanrocket.h
obj::objFunc_s* entityStatePinataImpactClassFuncGet();  // game/entity/entity_state/entity_state_pinata/entity_state_pinata_impact.h
obj::objFunc_s* entityStatePinataKnockBackClassFuncGet();  // game/entity/entity_state/entity_state_pinata/entity_state_pinata_knockback.h
obj::objFunc_s* entityStatePinataParalysedClassFuncGet();  // game/entity/entity_state/entity_state_pinata/entity_state_pinata_paralysed.h
obj::objFunc_s* entityStatePinataPathClassFuncGet();  // game/entity/entity_state/entity_state_pinata/entity_state_pinata_path.h
obj::objFunc_s* entityStatePinataPerchClassFuncGet();  // game/entity/entity_state/entity_state_pinata/entity_state_pinata_perch.h
obj::objFunc_s* entityStatePinataPerformTrickClassFuncGet();  // game/entity/entity_state/entity_state_pinata/entity_state_pinata_performtrick.h
obj::objFunc_s* entityStatePinataProduceReadyClassFuncGet();  // game/entity/entity_state/entity_state_pinata/entity_state_pinata_produceready.h
obj::objFunc_s* entityStatePinataRestClassFuncGet();  // game/entity/entity_state/entity_state_pinata/entity_state_pinata_rest.h
obj::objFunc_s* entityStatePinataSickClassFuncGet();  // game/entity/entity_state/entity_state_pinata/entity_state_pinata_sick.h
obj::objFunc_s* entityStatePinataSleepClassFuncGet();  // game/entity/entity_state/entity_state_pinata/entity_state_pinata_sleep.h
obj::objFunc_s* entityStatePinataSpecialOnTargetClassFuncGet();  // game/entity/entity_state/entity_state_pinata/entity_state_pinata_specialontarget.h
obj::objFunc_s* entityStatePinataSquashClassFuncGet();  // game/entity/entity_state/entity_state_pinata/entity_state_pinata_squash.h
obj::objFunc_s* entityStatePinataStandClassFuncGet();  // game/entity/entity_state/entity_state_pinata/entity_state_pinata_stand.h
obj::objFunc_s* entityStatePinataStrafeClassFuncGet();  // game/entity/entity_state/entity_state_pinata/entity_state_pinata_strafe.h
obj::objFunc_s* entityStatePinataTestAnimClassFuncGet();  // game/entity/entity_state/entity_state_pinata/entity_state_pinata_testanim.h
obj::objFunc_s* entityStatePinataTimeBombClassFuncGet();  // game/entity/entity_state/entity_state_pinata/entity_state_pinata_timebomb.h
obj::objFunc_s* entityStatePinataTiptoeClassFuncGet();  // game/entity/entity_state/entity_state_pinata/entity_state_pinata_tiptoe.h
obj::objFunc_s* entityStatePinataTurnClassFuncGet();  // game/entity/entity_state/entity_state_pinata/entity_state_pinata_turn.h
obj::objFunc_s* entityStatePinataWalkClassFuncGet();  // game/entity/entity_state/entity_state_pinata/entity_state_pinata_walk.h
obj::objFunc_s* entityStatePinataWalkPathClassFuncGet();  // game/entity/entity_state/entity_state_pinata/entity_state_pinata_walkpath.h
}  // namespace detip::native::entity

namespace detip::native::entity::scenecontrol {
void entitySceneControlBootSecInstall();  // game/entity/entity_scenecontrol/entity_scenecontrol_bootsec.h
void entitySceneControlFxInstall();  // game/entity/entity_scenecontrol/entity_scenecontrol_fx.h
void entitySceneControlPinataAchievementsInstall();  // game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_achievements.h
void entitySceneControlPinataAmbientTuneInstall();  // game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_ambienttune.h
void entitySceneControlPinataAttackInstall();  // game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_attack.h
void entitySceneControlPinataBuilderInstall();  // game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_builder.h
void entitySceneControlPinataCameraSystemInstall();  // game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_camerasystem.h
void entitySceneControlPinataChallengesInstall();  // game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_challenges.h
void entitySceneControlPinataCompetitionLobby2Install();  // game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_competitionlobby2.h
void entitySceneControlPinataCompetitionManagerInstall();  // game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_competitionmanager.h
void entitySceneControlPinataCompetitionRace2Install();  // game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_competitionrace2.h
void entitySceneControlPinataCompetitionShowInstall();  // game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_competitionshow.h
void entitySceneControlPinataCreditsInstall();  // game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_credits.h
void entitySceneControlPinataCursorControlInstall();  // game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_cursorcontrol.h
void entitySceneControlPinataDastardosInstall();  // game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_dastardos.h
void entitySceneControlPinataDedosInstall();  // game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_dedos.h
void entitySceneControlPinataDigitalObjectsInstall();  // game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_digitalobjects.h
void entitySceneControlPinataDoctorInstall();  // game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_doctor.h
void entitySceneControlPinataDummyPlayerInstall();  // game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_dummyplayer.h
void entitySceneControlPinataFactoryInstall();  // game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_factory.h
void entitySceneControlPinataFight2Install();  // game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_fight2.h
void entitySceneControlPinataFightAudienceInstall();  // game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_fightaudience.h
void entitySceneControlPinataFrontendInstall();  // game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_frontend.h
void entitySceneControlPinataGardenFeatureInstall();  // game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_gardenfeature.h
void entitySceneControlPinataGardenInstall();  // game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_garden.h
void entitySceneControlPinataGenerator2Install();  // game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_generator2.h
void entitySceneControlPinataHeadCameraInstall();  // game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_headcamera.h
void entitySceneControlPinataHelpersInstall();  // game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_helpers.h
void entitySceneControlPinataHouseInteriorBedroomInstall();  // game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_houseinterior/entity_scenecontrol_pinata_houseinterior_bedroom.h
void entitySceneControlPinataHouseInteriorMateRoomInstall();  // game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_houseinterior/entity_scenecontrol_pinata_houseinterior_materoom.h
void entitySceneControlPinataHuntInstall();  // game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_hunt.h
void entitySceneControlPinataHunterInstall();  // game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_hunter.h
void entitySceneControlPinataIntroVideoInstall();  // game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_introvideo.h
void entitySceneControlPinataJournalInstall();  // game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_journal.h
void entitySceneControlPinataLeaderboardsReadInstall();  // game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_leaderboardsread.h
void entitySceneControlPinataLeaderboardsWriteInstall();  // game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_leaderboardswrite.h
void entitySceneControlPinataLiveInstall();  // game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_live.h
void entitySceneControlPinataMateInstall();  // game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_mate.h
void entitySceneControlPinataMateMiniGameInstall();  // game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_mateminigame.h
void entitySceneControlPinataMeetInstall();  // game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_meet.h
void entitySceneControlPinataNetCorrectInstall();  // game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_netcorrect.h
void entitySceneControlPinataPestStartFightsInstall();  // game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_peststartfights.h
void entitySceneControlPinataPlayInstall();  // game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_play.h
void entitySceneControlPinataRuffiansInstall();  // game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_ruffians.h
void entitySceneControlPinataScriptInstall();  // game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_script.h
void entitySceneControlPinataSeedosInstall();  // game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_seedos.h
void entitySceneControlPinataSlotMachineInstall();  // game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_slotmachine.h
void entitySceneControlPinataStatusBarInstall();  // game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_statusbar.h
void entitySceneControlPinataStoreInstall();  // game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_store.h
void entitySceneControlPinataStorkInstall();  // game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_stork.h
void entitySceneControlPinataSubGardenInstall();  // game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_subgarden.h
void entitySceneControlPinataTinkerInstall();  // game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_tinker.h
void entitySceneControlPinataTitleGardenInstall();  // game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_titlegarden.h
void entitySceneControlPinataWeatherControllerInstall();  // game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_weathercontroller.h
void entitySceneControlPinataWindInstall();  // game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_wind.h
void entitySceneControlTestPinataActorPadControlInstall();  // game/entity/entity_scenecontrol/entity_scenecontrol_test/entity_scenecontrol_test_pinata/entity_scenecontrol_test_pinata_actorpadcontrol.h
void entitySceneControlUIInstall();  // game/entity/entity_scenecontrol/entity_scenecontrol_ui.h
}  // namespace detip::native::entity::scenecontrol

namespace detip::native::generator {
void generatorSerialiseInstall();  // game/generator/generator.h
}  // namespace detip::native::generator

namespace detip::native::generator2 {
void generator2SerialiseInstall();  // game/generator2/generator2.h
}  // namespace detip::native::generator2

namespace detip::native::imap {
void imapClassFuncGetInstall();  // game/imap/imap.h
}  // namespace detip::native::imap

namespace detip::native::modding {
void Start();  // game/modding/modding.h
}  // namespace detip::native::modding

namespace detip::native::obj {
void objSerialiseFunctionsInstall();  // game/obj/obj.h
}  // namespace detip::native::obj

namespace detip::native::pinataactor {
void pinataactorClassFuncGetInstall();  // game/pinataactor/pinataactor.h
void pinataactorSerialiseInstall();  // game/pinataactor/pinataactor.h
}  // namespace detip::native::pinataactor

namespace detip::native::pinatabg {
void pinatabgClassFuncGetInstall();  // game/pinatabg/pinatabg.h
}  // namespace detip::native::pinatabg

namespace detip::native::scene {
void sceneControlObjClassFuncGetInstall();  // game/scene/scene_control.h
void sceneControlSerialiseInstall();  // game/scene/scene_control.h
void scenePinataAStarFunctionAddressInstall();  // game/scene/scene_pinata_astar.h
void scenePinataIMapClassFuncGetInstall();  // game/scene/scene_pinata_astar.h
}  // namespace detip::native::scene

namespace detip::native::support {
void supportPinataAStarSerialiseInstall();  // game/support/support_pinata_world.h
}  // namespace detip::native::support

namespace detip::native::ui {
void uiMakeOwnTextures();  // game/ui/ui_own_textures.h
void uiObjClassFuncGetInstall();  // game/ui/ui_obj/ui_obj.h
}  // namespace detip::native::ui

namespace detip::native::pinataavatar {
obj::objFunc_s* pinataavatarClassFuncGet();  // game/entity/entity_avatar/entity_avatar_pending.h
}  // namespace detip::native::pinataavatar

namespace detip::native::app {

namespace {

// A class whose module has no Install function yet: its id in the class table and its getter.
struct ClassGetter {
  int32_t defId;
  obj::objClassFuncGetFunc getter;
};

constexpr ClassGetter kClassGetters[] = {
    {14, entity::entityMoveXZGravityClassFuncGet},  // entityMoveXZGravity
    {15, entity::entityMoveXYZnoGClassFuncGet},  // entityMoveXYZnoG
    {22, pinataavatar::pinataavatarClassFuncGet},  // pinataavatar
    {29, entity::entityAvatarPinataEggClassFuncGet},  // entityAvatarPinataEgg
    {30, entity::entityAvatarPinataHomeClassFuncGet},  // entityAvatarPinataHome
    {34, entity::entityAvatarPinataFenceClassFuncGet},  // entityAvatarPinataFence
    {38, entity::entityAvatarPinataBifPlantClassFuncGet},  // entityAvatarPinataBifPlant
    {42, entity::entityAvatarPinataSpadeClassFuncGet},  // entityAvatarPinataSpade
    {43, entity::entityAvatarPinataSpadePartClassFuncGet},  // entityAvatarPinataSpadePart
    {45, entity::entityAvatarPinataCrateClassFuncGet},  // entityAvatarPinataCrate
    {48, entity::entityAvatarPinataPavingClassFuncGet},  // entityAvatarPinataPaving
    {49, entity::entityAvatarPinataHouseBlockClassFuncGet},  // entityAvatarPinataHouseBlock
    {52, entity::entityAvatarPinataTrapClassFuncGet},  // entityAvatarPinataTrap
    {57, entity::entityAvatarPinataSignpostClassFuncGet},  // entityAvatarPinataSignpost
    {59, entity::entityAvatarPinataSurfaceClassFuncGet},  // entityAvatarPinataSurface
    {61, entity::entityAvatarPinataStoreClassFuncGet},  // entityAvatarPinataStore
    {62, entity::entityAvatarPinataToyClassFuncGet},  // entityAvatarPinataToy
    {65, entity::entityBodyPinataClassFuncGet},  // entityBodyPinata
    {66, entity::entityBodyPinataAnimalClassFuncGet},  // entityBodyPinataAnimal
    {67, entity::entityBodyPincamClassFuncGet},  // entityBodyPincam
    {68, entity::entityMovePinataClassFuncGet},  // entityMovePinata
    {69, entity::entityMindPinataAnimalClassFuncGet},  // entityMindPinataAnimal
    {70, entity::entityMindPinataAnimalIMapCellFormatClassFuncGet},  // entityMindPinataAnimalIMapCellFormat
    {71, entity::entityMindPinataBasicClassFuncGet},  // entityMindPinataBasic
    {72, entity::entityMindPincamClassFuncGet},  // entityMindPincam
    {73, entity::entityMindPadControlClassFuncGet},  // entityMindPadControl
    {74, entity::entityStatePinataAnim2StandClassFuncGet},  // entityStatePinataAnim2Stand
    {75, entity::entityStatePinataClimbClassFuncGet},  // entityStatePinataClimb
    {76, entity::entityStatePinataConcentrateClassFuncGet},  // entityStatePinataConcentrate
    {77, entity::entityStatePinataEatClassFuncGet},  // entityStatePinataEat
    {78, entity::entityStatePinataDrinkClassFuncGet},  // entityStatePinataDrink
    {79, entity::entityStatePinataExplodeClassFuncGet},  // entityStatePinataExplode
    {80, entity::entityStatePinataFightClassFuncGet},  // entityStatePinataFight
    {81, entity::entityStatePinataFlyClassFuncGet},  // entityStatePinataFly
    {82, entity::entityStatePinataFlyIntoClassFuncGet},  // entityStatePinataFlyInto
    {83, entity::entityStatePinataFlyPathClassFuncGet},  // entityStatePinataFlyPath
    {84, entity::entityStatePinataGiveDrugsClassFuncGet},  // entityStatePinataGiveDrugs
    {85, entity::entityStatePinataHelpClassFuncGet},  // entityStatePinataHelp
    {86, entity::entityStatePinataHumanRocketClassFuncGet},  // entityStatePinataHumanRocket
    {87, entity::entityStatePinataImpactClassFuncGet},  // entityStatePinataImpact
    {88, entity::entityStatePinataKnockBackClassFuncGet},  // entityStatePinataKnockBack
    {89, entity::entityStatePinataPathClassFuncGet},  // entityStatePinataPath
    {90, entity::entityStatePinataPerchClassFuncGet},  // entityStatePinataPerch
    {91, entity::entityStatePinataRestClassFuncGet},  // entityStatePinataRest
    {92, entity::entityStatePinataSickClassFuncGet},  // entityStatePinataSick
    {93, entity::entityStatePinataSleepClassFuncGet},  // entityStatePinataSleep
    {94, entity::entityStatePinataStandClassFuncGet},  // entityStatePinataStand
    {95, entity::entityStatePinataStrafeClassFuncGet},  // entityStatePinataStrafe
    {96, entity::entityStatePinataTurnClassFuncGet},  // entityStatePinataTurn
    {97, entity::entityStatePinataWalkClassFuncGet},  // entityStatePinataWalk
    {98, entity::entityStatePinataWalkPathClassFuncGet},  // entityStatePinataWalkPath
    {99, entity::entityStatePinataDizzyClassFuncGet},  // entityStatePinataDizzy
    {100, entity::entityStatePinataTiptoeClassFuncGet},  // entityStatePinataTiptoe
    {101, entity::entityStatePinataGroomClassFuncGet},  // entityStatePinataGroom
    {102, entity::entityStatePinataSpecialOnTargetClassFuncGet},  // entityStatePinataSpecialOnTarget
    {103, entity::entityStatePinataSquashClassFuncGet},  // entityStatePinataSquash
    {104, entity::entityStatePinataCocoonClassFuncGet},  // entityStatePinataCocoon
    {105, entity::entityStatePinataHiddenClassFuncGet},  // entityStatePinataHidden
    {106, entity::entityStatePinataTestAnimClassFuncGet},  // entityStatePinataTestAnim
    {107, entity::entityStatePinataProduceReadyClassFuncGet},  // entityStatePinataProduceReady
    {108, entity::entityStatePinataTimeBombClassFuncGet},  // entityStatePinataTimeBomb
    {109, entity::entityStatePinataParalysedClassFuncGet},  // entityStatePinataParalysed
    {110, entity::entityStatePinataPerformTrickClassFuncGet},  // entityStatePinataPerformTrick
};

}  // namespace

// appInstallNativeTables(): every module's Install function, then the getters and serialisers of the classes without
// one.
void appInstallNativeTables() {
  actor::actorClassFuncGetInstall();
  actor::actorMindGoalSerialiseInstall();
  actor::actorMindSerialiseInstall();
  actor::actorSerialiseInstall();
  avatar::avatarClassFuncGetInstall();
  background::backgroundClassFuncGetInstall();
  bif::bifClassFuncGetInstall();
  cursor::cursorInstall();
  diggablesurface::diggableSurfaceSerialiseInstall();
  entity::entityAvatarFxExplodePartsInstall();
  entity::entityAvatarMiscAnimDeleteInstall();
  entity::entityAvatarPinataBagInstall();
  entity::entityAvatarPinataBifTreeInstall();
  entity::entityAvatarPinataBouncerBoardInstall();
  entity::entityAvatarPinataBudInstall();
  entity::entityAvatarPinataCameraTargetInstall();
  entity::entityAvatarPinataCompetitorInstall();
  entity::entityAvatarPinataContractInstall();
  entity::entityAvatarPinataCursorInstall();
  entity::entityAvatarPinataFertiliserInstall();
  entity::entityAvatarPinataFertiliserPileInstall();
  entity::entityAvatarPinataFlowerHeadInstall();
  entity::entityAvatarPinataFruitInstall();
  entity::entityAvatarPinataJournalInstall();
  entity::entityAvatarPinataBifPlantFunctionAddressInstall();
  entity::entityAvatarPinataLifeSweetInstall();
  entity::entityAvatarPinataMoneyInstall();
  entity::entityAvatarPinataPacketInstall();
  entity::entityAvatarPinataProduceInstall();
  entity::entityAvatarPinataProjectileInstall();
  entity::entityAvatarPinataPropInstall();
  entity::entityAvatarPinataSeedHoleInstall();
  entity::entityAvatarPinataSeedInstall();
  entity::entityAvatarPinataShopKeeperInstall();
  entity::entityAvatarPinataSlotMachineInstall();
  entity::entityAvatarPinataSweetInstall();
  entity::entityAvatarPinataTrickStickInstall();
  entity::entityAvatarPinataVegetableInstall();
  entity::entityAvatarPinataWateringCanInstall();
  entity::entityBodyPinataAnimalSerialiseInstall();
  entity::entityMindPinataAnimalTrappedFunctionAddressInstall();
  entity::entityMoveSerialiseInstall();
  entity::entityStatePinataExplodeSerialiseInstall();
  entity::entityStatePinataFightSerialiseInstall();
  entity::entityStatePinataFlyIntoSerialiseInstall();
  entity::entityStatePinataFlySerialiseInstall();
  entity::entityStatePinataImpactSerialiseInstall();
  entity::entityStatePinataPathSerialiseInstall();
  entity::entityStatePinataStandSerialiseInstall();
  entity::entityStatePinataStrafeSerialiseInstall();
  entity::entityStatePinataTiptoeSerialiseInstall();
  entity::entityStatePinataTurnSerialiseInstall();
  entity::entityStatePinataWalkSerialiseInstall();
  entity::entityStrategyPinataAnimalClassFuncGetInstall();
  entity::entityStrategyPinataAnimalSerialiseInstall();
  entity::entityStrategyPincamClassFuncGetInstall();
  entity::entityStrategyPincamSerialiseInstall();
  entity::scenecontrol::entitySceneControlBootSecInstall();
  entity::scenecontrol::entitySceneControlFxInstall();
  entity::scenecontrol::entitySceneControlPinataAchievementsInstall();
  entity::scenecontrol::entitySceneControlPinataAmbientTuneInstall();
  entity::scenecontrol::entitySceneControlPinataAttackInstall();
  entity::scenecontrol::entitySceneControlPinataBuilderInstall();
  entity::scenecontrol::entitySceneControlPinataCameraSystemInstall();
  entity::scenecontrol::entitySceneControlPinataChallengesInstall();
  entity::scenecontrol::entitySceneControlPinataCompetitionLobby2Install();
  entity::scenecontrol::entitySceneControlPinataCompetitionManagerInstall();
  entity::scenecontrol::entitySceneControlPinataCompetitionRace2Install();
  entity::scenecontrol::entitySceneControlPinataCompetitionShowInstall();
  entity::scenecontrol::entitySceneControlPinataCreditsInstall();
  entity::scenecontrol::entitySceneControlPinataCursorControlInstall();
  entity::scenecontrol::entitySceneControlPinataDastardosInstall();
  entity::scenecontrol::entitySceneControlPinataDedosInstall();
  entity::scenecontrol::entitySceneControlPinataDigitalObjectsInstall();
  entity::scenecontrol::entitySceneControlPinataDoctorInstall();
  entity::scenecontrol::entitySceneControlPinataDummyPlayerInstall();
  entity::scenecontrol::entitySceneControlPinataFactoryInstall();
  entity::scenecontrol::entitySceneControlPinataFight2Install();
  entity::scenecontrol::entitySceneControlPinataFightAudienceInstall();
  entity::scenecontrol::entitySceneControlPinataFrontendInstall();
  entity::scenecontrol::entitySceneControlPinataGardenFeatureInstall();
  entity::scenecontrol::entitySceneControlPinataGardenInstall();
  entity::scenecontrol::entitySceneControlPinataGenerator2Install();
  entity::scenecontrol::entitySceneControlPinataHeadCameraInstall();
  entity::scenecontrol::entitySceneControlPinataHelpersInstall();
  entity::scenecontrol::entitySceneControlPinataHouseInteriorBedroomInstall();
  entity::scenecontrol::entitySceneControlPinataHouseInteriorMateRoomInstall();
  entity::scenecontrol::entitySceneControlPinataHuntInstall();
  entity::scenecontrol::entitySceneControlPinataHunterInstall();
  entity::scenecontrol::entitySceneControlPinataIntroVideoInstall();
  entity::scenecontrol::entitySceneControlPinataJournalInstall();
  entity::scenecontrol::entitySceneControlPinataLeaderboardsReadInstall();
  entity::scenecontrol::entitySceneControlPinataLeaderboardsWriteInstall();
  entity::scenecontrol::entitySceneControlPinataLiveInstall();
  entity::scenecontrol::entitySceneControlPinataMateInstall();
  entity::scenecontrol::entitySceneControlPinataMateMiniGameInstall();
  entity::scenecontrol::entitySceneControlPinataMeetInstall();
  entity::scenecontrol::entitySceneControlPinataNetCorrectInstall();
  entity::scenecontrol::entitySceneControlPinataPestStartFightsInstall();
  entity::scenecontrol::entitySceneControlPinataPlayInstall();
  entity::scenecontrol::entitySceneControlPinataRuffiansInstall();
  entity::scenecontrol::entitySceneControlPinataScriptInstall();
  entity::scenecontrol::entitySceneControlPinataSeedosInstall();
  entity::scenecontrol::entitySceneControlPinataSlotMachineInstall();
  entity::scenecontrol::entitySceneControlPinataStatusBarInstall();
  entity::scenecontrol::entitySceneControlPinataStoreInstall();
  entity::scenecontrol::entitySceneControlPinataStorkInstall();
  entity::scenecontrol::entitySceneControlPinataSubGardenInstall();
  entity::scenecontrol::entitySceneControlPinataTinkerInstall();
  entity::scenecontrol::entitySceneControlPinataTitleGardenInstall();
  entity::scenecontrol::entitySceneControlPinataWeatherControllerInstall();
  entity::scenecontrol::entitySceneControlPinataWindInstall();
  entity::scenecontrol::entitySceneControlTestPinataActorPadControlInstall();
  entity::scenecontrol::entitySceneControlUIInstall();
  generator::generatorSerialiseInstall();
  generator2::generator2SerialiseInstall();
  imap::imapClassFuncGetInstall();
  obj::objSerialiseFunctionsInstall();
  pinataactor::pinataactorClassFuncGetInstall();
  pinataactor::pinataactorSerialiseInstall();
  pinatabg::pinatabgClassFuncGetInstall();
  scene::sceneControlObjClassFuncGetInstall();
  scene::sceneControlSerialiseInstall();
  scene::scenePinataAStarFunctionAddressInstall();
  scene::scenePinataIMapClassFuncGetInstall();
  support::supportPinataAStarSerialiseInstall();
  ui::uiObjClassFuncGetInstall();
  for (const ClassGetter& entry : kClassGetters) {
    obj::objDefSetClassFuncGet(entry.defId, entry.getter);
  }
  appInstallClassSerialisers();
  ui::uiMakeOwnTextures();
  modding::Start();
}

}  // namespace detip::native::app
