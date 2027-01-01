// app_install_serialisers, native only: the instance serialisers of the object classes whose modules do not install
// their own yet, handed to the serialise module's node type table by class (node type 10000 + the class id), as the
// guest's constant table of them (0x82BE9D38) holds them.
//
// A class's serialiser reads and writes its own part of an instance: the obj factory calls it for every class of an
// instance's chain as a save is written (meSerialiseWrite) and as one is loaded (meCallConstructor). A class with none
// installed writes an empty structure and reads nothing, so a garden saved without these lost every avatar's place, a
// pinata avatar's juice (its garden among it), each prop's, fence's, home's and plant's own state, and a loaded one
// came back with those parts unset.
//
// Left out, as their absence changes nothing: the classes whose guest serialiser is ReturnOne (0x8237ACF8), and the
// ones whose serialiser only sets the structure's size (15, 17, 57, 61, 64, 71, 75, 83, 88, 91, 98, 99, 101, 108, 159,
// 160, 164, 165, 168), which the native stream only uses for pointers into a structure.
//
// The functions are declared here, as app_install.cpp declares the Install functions, rather than through their
// modules' headers, which do not all compile in one translation unit; each is defined in the file named beside it.

#include <cstdint>

#include "game/app/app_install.h"
#include "game/serialise/serialise.h"

namespace detip::native::avatar {
struct avatarInst_s;
int32_t avatarInst_Serialise(serialise::serialiseStream_s* stream, avatarInst_s* inst);  // game/avatar/avatar_inst.cpp
}  // namespace detip::native::avatar

namespace detip::native::background {
int32_t backgroundInst_Serialise(serialise::serialiseStream_s* stream, avatar::avatarInst_s* inst);  // game/background/background_inst.cpp
}  // namespace detip::native::background

namespace detip::native::bif {
struct bifPartInst_s;
struct bifPartGroupBranchInst_s;
struct bifPartGroupBudInst_s;
struct bifPartProdPointInst_s;
struct bifPartHeadInst_s;
struct bifPartVegBoostInst_s;
struct bifPartVegetableInst_s;
int32_t bifPartInst_Serialise(serialise::serialiseStream_s* stream, bifPartInst_s* part);  // game/bif/bif_part.cpp
int32_t bifPartGroupBranchInst_Serialise(serialise::serialiseStream_s* stream, bifPartGroupBranchInst_s* branch);  // game/bif/bif_part/bif_part_group/bif_part_group_branch.cpp
int32_t bifPartGroupBudInst_Serialise(serialise::serialiseStream_s* stream, bifPartGroupBudInst_s* bud);  // game/bif/bif_part/bif_part_group/bif_part_group_bud.cpp
int32_t bifPartProdPointInst_Serialise(serialise::serialiseStream_s* stream, bifPartProdPointInst_s* part);  // game/bif/bif_part/bif_part_prodpoint.cpp
int32_t bifPartHeadInst_Serialise(serialise::serialiseStream_s* stream, bifPartHeadInst_s* head);  // game/bif/bif_part/bif_part_head.cpp
int32_t bifPartVegBoostInst_Serialise(serialise::serialiseStream_s* stream, bifPartVegBoostInst_s* part);  // game/bif/bif_part/bif_part_vegboost.cpp
int32_t bifPartVegetableInst_Serialise(serialise::serialiseStream_s* stream, bifPartVegetableInst_s* part);  // game/bif/bif_part/bif_part_vegetable.cpp
}  // namespace detip::native::bif

namespace detip::native::entity {
struct entityBodyPinataInst_s;
struct entityBodyPincamInst_s;
struct entityMindPinataAnimalInst_s;
struct entityMindPincamInst_s;
struct entityStatePinataAnim2StandInst_s;
struct entityStatePinataConcentrateInst_s;
struct entityStatePinataEatInst_s;
struct entityStatePinataGiveDrugsInst_s;
struct entityStatePinataHelpInst_s;
struct entityStatePinataHumanRocketInst_s;
struct entityStatePinataPerchInst_s;
struct entityStatePinataSickInst_s;
struct entityStatePinataSleepInst_s;
struct entityStatePinataSpecialOnTargetInst_s;
struct entityStatePinataSquashInst_s;
struct entityStatePinataCocoonInst_s;
struct entityStatePinataHiddenInst_s;
struct entityStatePinataTestAnimInst_s;
struct entityStatePinataProduceReadyInst_s;
struct entityStatePinataParalysedInst_s;
struct entityStatePinataPerformTrickInst_s;
// game/entity/entity_avatar/entity_avatar_fx/entity_avatar_fx_explodeparts.cpp and entity_avatar_misc/entity_avatar_misc_animdelete.cpp
int32_t entityAvatarFxExplodePartsInst_Serialise(serialise::serialiseStream_s* stream, avatar::avatarInst_s* inst);
int32_t entityAvatarMiscAnimDeleteInst_Serialise(serialise::serialiseStream_s* stream, avatar::avatarInst_s* inst);
// game/entity/entity_avatar/entity_avatar_pinata/, each in the file (or the folder's file) of its name
int32_t entityAvatarPinataCameraTargetInst_Serialise(serialise::serialiseStream_s* stream, avatar::avatarInst_s* inst);
int32_t entityAvatarPinataCursorInst_Serialise(serialise::serialiseStream_s* stream, avatar::avatarInst_s* inst);
int32_t entityAvatarPinataEggInst_Serialise(serialise::serialiseStream_s* stream, avatar::avatarInst_s* egg);
int32_t entityAvatarPinataHomeInst_Serialise(serialise::serialiseStream_s* stream, avatar::avatarInst_s* home);
int32_t entityAvatarPinataPropInst_Serialise(serialise::serialiseStream_s* stream, avatar::avatarInst_s* prop);  // entity_avatar_pinata_prop_class.cpp
int32_t entityAvatarPinataSweetInst_Serialise(serialise::serialiseStream_s* stream, avatar::avatarInst_s* sweet);
int32_t entityAvatarPinataFenceInst_Serialise(serialise::serialiseStream_s* stream, avatar::avatarInst_s* inst);
int32_t entityAvatarPinataBifPlantInst_Serialise(serialise::serialiseStream_s* stream, avatar::avatarInst_s* inst);  // entity_avatar_pinata_bifplant_inst.cpp
int32_t entityAvatarPinataProjectileInst_Serialise(serialise::serialiseStream_s* stream, avatar::avatarInst_s* projectile);
int32_t entityAvatarPinataSpadeInst_Serialise(serialise::serialiseStream_s* stream, avatar::avatarInst_s* spade);  // entity_avatar_pinata_spade_inst.cpp
int32_t entityAvatarPinataSpadePartInst_Serialise(serialise::serialiseStream_s* stream, avatar::avatarInst_s* avatar);
int32_t entityAvatarPinataPacketInst_Serialise(serialise::serialiseStream_s* stream, avatar::avatarInst_s* packet);
int32_t entityAvatarPinataCrateInst_Serialise(serialise::serialiseStream_s* stream, avatar::avatarInst_s* inst);  // entity_avatar_pinata_crate_serialise.cpp
int32_t entityAvatarPinataMoneyInst_Serialise(serialise::serialiseStream_s* stream, avatar::avatarInst_s* money);
int32_t entityAvatarPinataPavingInst_Serialise(serialise::serialiseStream_s* stream, avatar::avatarInst_s* paving);
int32_t entityAvatarPinataHouseBlockInst_Serialise(serialise::serialiseStream_s* stream, avatar::avatarInst_s* block);
int32_t entityAvatarPinataLifeSweetInst_Serialise(serialise::serialiseStream_s* stream, avatar::avatarInst_s* sweet);
int32_t entityAvatarPinataContractInst_Serialise(serialise::serialiseStream_s* stream, avatar::avatarInst_s* inst);
int32_t entityAvatarPinataJournalInst_Serialise(serialise::serialiseStream_s* stream, avatar::avatarInst_s* journal);
int32_t entityAvatarPinataToyInst_Serialise(serialise::serialiseStream_s* stream, avatar::avatarInst_s* toy);  // entity_avatar_pinata_trap.cpp
// game/entity/entity_body, entity_mind and entity_state/entity_state_pinata, each in the file of its name
int32_t entityBodyPinataInst_Serialise(serialise::serialiseStream_s* stream, entityBodyPinataInst_s* body);
int32_t entityBodyPincamInst_Serialise(serialise::serialiseStream_s* stream, entityBodyPincamInst_s* body);
int32_t entityMindPinataAnimalInst_Serialise(serialise::serialiseStream_s* stream, entityMindPinataAnimalInst_s* mind);  // entity_mind_pinata_animal_inst.cpp
int32_t entityMindPincamInst_Serialise(serialise::serialiseStream_s* stream, entityMindPincamInst_s* mind);
int32_t entityStatePinataAnim2StandInst_Serialise(serialise::serialiseStream_s* stream, entityStatePinataAnim2StandInst_s* state);
int32_t entityStatePinataConcentrateInst_Serialise(serialise::serialiseStream_s* stream, entityStatePinataConcentrateInst_s* state);
int32_t entityStatePinataEatInst_Serialise(serialise::serialiseStream_s* stream, entityStatePinataEatInst_s* state);
int32_t entityStatePinataGiveDrugsInst_Serialise(serialise::serialiseStream_s* stream, entityStatePinataGiveDrugsInst_s* state);
int32_t entityStatePinataHelpInst_Serialise(serialise::serialiseStream_s* stream, entityStatePinataHelpInst_s* state);
int32_t entityStatePinataHumanRocketInst_Serialise(serialise::serialiseStream_s* stream, entityStatePinataHumanRocketInst_s* state);
int32_t entityStatePinataPerchInst_Serialise(serialise::serialiseStream_s* stream, entityStatePinataPerchInst_s* state);
int32_t entityStatePinataSickInst_Serialise(serialise::serialiseStream_s* stream, entityStatePinataSickInst_s* state);
int32_t entityStatePinataSleepInst_Serialise(serialise::serialiseStream_s* stream, entityStatePinataSleepInst_s* state);
int32_t entityStatePinataSpecialOnTargetInst_Serialise(serialise::serialiseStream_s* stream, entityStatePinataSpecialOnTargetInst_s* state);
int32_t entityStatePinataSquashInst_Serialise(serialise::serialiseStream_s* stream, entityStatePinataSquashInst_s* state);
int32_t entityStatePinataCocoonInst_Serialise(serialise::serialiseStream_s* stream, entityStatePinataCocoonInst_s* state);
int32_t entityStatePinataHiddenInst_Serialise(serialise::serialiseStream_s* stream, entityStatePinataHiddenInst_s* state);
int32_t entityStatePinataTestAnimInst_Serialise(serialise::serialiseStream_s* stream, entityStatePinataTestAnimInst_s* state);
int32_t entityStatePinataProduceReadyInst_Serialise(serialise::serialiseStream_s* stream, entityStatePinataProduceReadyInst_s* state);
int32_t entityStatePinataParalysedInst_Serialise(serialise::serialiseStream_s* stream, entityStatePinataParalysedInst_s* state);
int32_t entityStatePinataPerformTrickInst_Serialise(serialise::serialiseStream_s* stream, entityStatePinataPerformTrickInst_s* state);
}  // namespace detip::native::entity

namespace detip::native::imap {
struct imapCellFormatInst_s;
int32_t imapCellFormatInst_Serialise(serialise::serialiseStream_s* stream, imapCellFormatInst_s* inst);  // game/imap/imap_cellformat.cpp
}  // namespace detip::native::imap

namespace detip::native::pinataavatar {
int32_t pinataavatarInst_Serialise(serialise::serialiseStream_s* stream, avatar::avatarInst_s* avatar);  // game/pinataavatar/pinataavatar_inst.cpp
}  // namespace detip::native::pinataavatar

namespace detip::native::pinatabg {
int32_t pinatabgInst_Serialise(serialise::serialiseStream_s* stream, avatar::avatarInst_s* inst);  // game/pinatabg/pinatabg_inst.cpp
}  // namespace detip::native::pinatabg

namespace detip::native::app {

namespace {

// A class's instance serialiser: its id in the class table and its serialiser.
struct ClassSerialiser {
  uint16_t defId;
  serialise::serialiseFunc serialise;
};

template <typename T, int32_t (*Serialise)(serialise::serialiseStream_s*, T*)>
constexpr ClassSerialiser Of(uint16_t defId) {
  return {defId, serialise::SerialiseFuncOf<T, Serialise>};
}

using avatar::avatarInst_s;

constexpr ClassSerialiser kClassSerialisers[] = {
    Of<avatarInst_s, avatar::avatarInst_Serialise>(2),
    Of<avatarInst_s, background::backgroundInst_Serialise>(4),
    Of<avatarInst_s, entity::entityAvatarFxExplodePartsInst_Serialise>(12),
    Of<avatarInst_s, entity::entityAvatarMiscAnimDeleteInst_Serialise>(13),
    Of<avatarInst_s, pinataavatar::pinataavatarInst_Serialise>(22),
    Of<avatarInst_s, pinatabg::pinatabgInst_Serialise>(23),
    Of<avatarInst_s, entity::entityAvatarPinataCameraTargetInst_Serialise>(26),
    Of<avatarInst_s, entity::entityAvatarPinataCursorInst_Serialise>(27),
    Of<avatarInst_s, entity::entityAvatarPinataEggInst_Serialise>(29),
    Of<avatarInst_s, entity::entityAvatarPinataHomeInst_Serialise>(30),
    Of<avatarInst_s, entity::entityAvatarPinataPropInst_Serialise>(32),
    Of<avatarInst_s, entity::entityAvatarPinataSweetInst_Serialise>(33),
    Of<avatarInst_s, entity::entityAvatarPinataFenceInst_Serialise>(34),
    Of<avatarInst_s, entity::entityAvatarPinataBifPlantInst_Serialise>(38),
    Of<avatarInst_s, entity::entityAvatarPinataProjectileInst_Serialise>(39),
    Of<avatarInst_s, entity::entityAvatarPinataSpadeInst_Serialise>(42),
    Of<avatarInst_s, entity::entityAvatarPinataSpadePartInst_Serialise>(43),
    Of<avatarInst_s, entity::entityAvatarPinataPacketInst_Serialise>(44),
    Of<avatarInst_s, entity::entityAvatarPinataCrateInst_Serialise>(45),
    Of<avatarInst_s, entity::entityAvatarPinataMoneyInst_Serialise>(46),
    Of<avatarInst_s, entity::entityAvatarPinataPavingInst_Serialise>(48),
    Of<avatarInst_s, entity::entityAvatarPinataHouseBlockInst_Serialise>(49),
    Of<avatarInst_s, entity::entityAvatarPinataLifeSweetInst_Serialise>(54),
    Of<avatarInst_s, entity::entityAvatarPinataContractInst_Serialise>(56),
    Of<avatarInst_s, entity::entityAvatarPinataJournalInst_Serialise>(58),
    Of<avatarInst_s, entity::entityAvatarPinataToyInst_Serialise>(62),
    Of<entity::entityBodyPinataInst_s, entity::entityBodyPinataInst_Serialise>(65),
    Of<entity::entityBodyPincamInst_s, entity::entityBodyPincamInst_Serialise>(67),
    Of<entity::entityMindPinataAnimalInst_s, entity::entityMindPinataAnimalInst_Serialise>(69),
    Of<entity::entityMindPincamInst_s, entity::entityMindPincamInst_Serialise>(72),
    Of<entity::entityStatePinataAnim2StandInst_s, entity::entityStatePinataAnim2StandInst_Serialise>(74),
    Of<entity::entityStatePinataConcentrateInst_s, entity::entityStatePinataConcentrateInst_Serialise>(76),
    Of<entity::entityStatePinataEatInst_s, entity::entityStatePinataEatInst_Serialise>(77),
    Of<entity::entityStatePinataEatInst_s, entity::entityStatePinataEatInst_Serialise>(78),
    Of<entity::entityStatePinataGiveDrugsInst_s, entity::entityStatePinataGiveDrugsInst_Serialise>(84),
    Of<entity::entityStatePinataHelpInst_s, entity::entityStatePinataHelpInst_Serialise>(85),
    Of<entity::entityStatePinataHumanRocketInst_s, entity::entityStatePinataHumanRocketInst_Serialise>(86),
    Of<entity::entityStatePinataPerchInst_s, entity::entityStatePinataPerchInst_Serialise>(90),
    Of<entity::entityStatePinataSickInst_s, entity::entityStatePinataSickInst_Serialise>(92),
    Of<entity::entityStatePinataSleepInst_s, entity::entityStatePinataSleepInst_Serialise>(93),
    Of<entity::entityStatePinataSpecialOnTargetInst_s, entity::entityStatePinataSpecialOnTargetInst_Serialise>(102),
    Of<entity::entityStatePinataSquashInst_s, entity::entityStatePinataSquashInst_Serialise>(103),
    Of<entity::entityStatePinataCocoonInst_s, entity::entityStatePinataCocoonInst_Serialise>(104),
    Of<entity::entityStatePinataHiddenInst_s, entity::entityStatePinataHiddenInst_Serialise>(105),
    Of<entity::entityStatePinataTestAnimInst_s, entity::entityStatePinataTestAnimInst_Serialise>(106),
    Of<entity::entityStatePinataProduceReadyInst_s, entity::entityStatePinataProduceReadyInst_Serialise>(107),
    Of<entity::entityStatePinataParalysedInst_s, entity::entityStatePinataParalysedInst_Serialise>(109),
    Of<entity::entityStatePinataPerformTrickInst_s, entity::entityStatePinataPerformTrickInst_Serialise>(110),
    Of<bif::bifPartInst_s, bif::bifPartInst_Serialise>(167),
    Of<bif::bifPartGroupBranchInst_s, bif::bifPartGroupBranchInst_Serialise>(169),
    Of<bif::bifPartGroupBudInst_s, bif::bifPartGroupBudInst_Serialise>(170),
    Of<bif::bifPartProdPointInst_s, bif::bifPartProdPointInst_Serialise>(172),
    Of<bif::bifPartHeadInst_s, bif::bifPartHeadInst_Serialise>(173),
    Of<bif::bifPartVegBoostInst_s, bif::bifPartVegBoostInst_Serialise>(174),
    Of<bif::bifPartVegetableInst_s, bif::bifPartVegetableInst_Serialise>(175),
    Of<imap::imapCellFormatInst_s, imap::imapCellFormatInst_Serialise>(176),
};

// The node type of a class's instance structure.
constexpr uint16_t kClassNodeTypeBase = 10000;

}  // namespace

void appInstallClassSerialisers() {
  for (const ClassSerialiser& entry : kClassSerialisers) {
    const uint16_t type = static_cast<uint16_t>(kClassNodeTypeBase + entry.defId);
    if (serialise::serialiseTreeNodeTypeGetSerialiseFunction(type) == nullptr) {
      serialise::serialiseTreeNodeTypeSetSerialiseFunction(type, entry.serialise);
    }
  }
}

}  // namespace detip::native::app
