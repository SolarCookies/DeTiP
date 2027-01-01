// support_pinata_challenges, native: the party map of the challenges opened from the garden.

#include <cstdint>

#include "core/native.h"
#include "game/challenge/challenge_requirement_inst.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_challenges_types.h"
#include "game/garden/garden_access.h"
#include "game/support/support_pinata_service_pending.h"
#include "game/support/support_pinata_shop.h"

namespace detip::native::support {

namespace {

// The types of the challenges' client destination (challengeDestination_s): none, a country's world challenge (its
// detail the country) and the special one a party opens.
constexpr int32_t kDestinationNone = 1;
constexpr int32_t kDestinationCountry = 2;
constexpr int32_t kDestinationParty = 3;

}  // namespace

// supportPinataChallengesOpenPartyMap(party, challenge, player): the party map opened on a party (party not -1), or on
// a challenge's requirements for a player, or closed when there is neither; the challenges' client destination says
// which.
void supportPinataChallengesOpenPartyMap(int32_t party, uint32_t challenge, uint32_t player) {
  garden::gardenMain_s* const garden = garden::gardenMainGetGarden();
  if (garden == nullptr) {
    return;
  }
  auto* const challenges = static_cast<entity::scenecontrol::entitySceneControlPinataChallengesRuntime_s*>(garden::gardenMainChallenges(garden).get());
  if (challenges == nullptr) {
    return;
  }
  entity::scenecontrol::challengeDestination_s& destination = challenges->clientDestination;
  if (party != -1) {
    destination.type = kDestinationParty;
    // Retail quirk: without a host the original opens the entry of the requirements at guest address 0; natively
    // nothing opens.
    challenge::challengeRequirementInst_s* const reqs = entity::scenecontrol::meGetChallengeReqs();
    if (reqs != nullptr) {
      challenge::challengeRequirementInstOpenEntry(reqs, static_cast<uint32_t>(party));
    }
    return;
  }
  if (static_cast<int32_t>(player) == -1) {
    destination.type = kDestinationNone;
    return;
  }
  destination.detail = static_cast<int32_t>(challenge);
  destination.type = kDestinationCountry;
  // Retail quirk: without a host the original reads the requirements from guest address 0 on; natively nothing opens.
  challenge::challengeRequirementInst_s* const reqs = entity::scenecontrol::meGetChallengeReqs();
  if (reqs == nullptr) {
    return;
  }
  challenge::challengeRequirementCountry_s* const country = &reqs->countries[challenge];
  if (country->inUse == 0) {
    return;
  }
  challenge::challengeRequirementCountryOpen(player, country);
}
DETIP_NATIVE(sub_82573740, supportPinataChallengesOpenPartyMap);

}  // namespace detip::native::support
