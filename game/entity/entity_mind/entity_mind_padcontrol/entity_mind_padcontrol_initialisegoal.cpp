// entity_mind_padcontrol_initialisegoal, native: the pad control mind's goal initialisation.

#include "game/entity/entity_mind/entity_mind_padcontrol/entity_mind_padcontrol_initialisegoal.h"

#include "core/native.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_basic/entity_mind_pinata_basic_initialisegoal.h"
#include "game/entity/entity_mind_types.h"

namespace detip::native::entity {

// _entityMindPadControlInitialiseGoal(mind, goal): the basic pinata mind's initialisation; goal 39 (the interactive
// goal), once it is under way, sets four fields of the mind (unnamed in the beta) and reports 2.
uint32_t _entityMindPadControlInitialiseGoal(actor::actorMindInst_s* mind, actor::actorMindGoal_s* goal) {
  const uint32_t status = _entityMindPinataBasicInitialiseGoal(mind, goal);
  if (status != 1 || goal->id != actor::actorMindGoalId_Interactive) {
    return status;
  }
  entityMindPadControlInst_s* padControl = EntityPadControlMindOf(mind);
  padControl->unknown_18C = 0;
  padControl->unknown_190 = 0;
  padControl->unknown_188 = 1.5f;   // 820F5AA8
  padControl->unknown_184 = -0.3f;  // 820CC494 (0xBE99999A)
  return 2;
}
DETIP_NATIVE(sub_8238F6D8, _entityMindPadControlInitialiseGoal);

}  // namespace detip::native::entity
