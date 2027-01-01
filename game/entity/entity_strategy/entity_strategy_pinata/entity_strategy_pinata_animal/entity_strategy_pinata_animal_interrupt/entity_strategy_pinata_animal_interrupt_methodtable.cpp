// entity_strategy_pinata_animal_interrupt_methodtable, native: which interrupt handler table an actor uses. The
// special characters (tags 382 to 403) have their own tables in the scene's interrupt method tables; every other animal
// uses the default one.

#include <cstdint>
#include <iterator>

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_interrupt_support.h"
#include "game/entity/entity_strategy/entity_strategy_pending_interrupt.h"
#include "game/table/table_types.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

constexpr int32_t kFirstSpecialTag = 382;
constexpr uint32_t kDefaultTable = 0;

// The tables of the special tags (382 onwards), as the index of the table among the method tables (the original keeps
// byte offsets into the asset: 8 for the first table, then 59724 bytes a table); kDefaultTable for a tag without its
// own.
constexpr uint32_t kTables[] = {
    2,              // 382
    1,              // 383
    4,              // 384
    kDefaultTable,  // 385
    2,              // 386
    5,              // 387
    7,              // 388
    2,              // 389
    3,              // 390
    3,              // 391
    3,              // 392
    3,              // 393
    6,              // 394
    kDefaultTable,  // 395
    kDefaultTable,  // 396
    2,              // 397
    2,              // 398
    2,              // 399
    kDefaultTable,  // 400
    8,              // 401
    kDefaultTable,  // 402
    3,              // 403
};

}  // namespace

// entityStrategyPinataAnimalInterruptGetHandlerMethodTable(actor): the interrupt handler table of the actor's tag in its
// scene's interrupt method tables (the active garden's scene for an actor without one).
const table::interruptHandlerTableRow_s* entityStrategyPinataAnimalInterruptGetHandlerMethodTable(avatar::avatarInst_s* actor) {
  app::appScene_s* scene = actor->scene;
  if (scene == nullptr) {
    scene = garden::gardenMainGetScene(garden::gardenMainGetGarden());
  }
  const table::tableInterruptMethodHandlers_s* tables = entityScenePinataInterruptMethods(scene);
  const uint32_t index = static_cast<uint32_t>(Tag(actor) - kFirstSpecialTag);
  if (index >= std::size(kTables)) {
    return tables->tables[kDefaultTable];
  }
  return tables->tables[kTables[index]];
}
DETIP_NATIVE(sub_824A7070, entityStrategyPinataAnimalInterruptGetHandlerMethodTable);

}  // namespace detip::native::entity
