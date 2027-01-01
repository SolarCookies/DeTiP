// entity_body_pinata_path_netsync, native: the pinata body's path message: what goes in it, its size, its unpacking and
// how a received one is applied, and which body states send their path's details.

#include <cstdint>

#include "core/native.h"
#include "game/app/app_access.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_path.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_path/entity_body_pinata_path_netsync.h"
#include "game/entity/entity_body/entity_body_pinata_netsync_pending.h"
#include "game/entity/entity_body/entity_body_pinata_support.h"
#include "game/scene/scene_types.h"

namespace detip::native::entity {

using namespace bodypinata;

namespace {


// The tag of a path avatar the message does not name (the receiver takes its scene's first background).
constexpr uint32_t kTagUnnamedPath = 9;

// The bits of the path avatar's game id after the details.
constexpr uint32_t kGameIdBits = 21;

constexpr int32_t kNoIndex = -1;
constexpr int32_t kDirectionUnspecified = 5;  // avatarVertexPathDirection_e

// What the original reads from guest address 0 for a body with no current path: taken here as a path of zeros.
constexpr entityBodyPinataPath_s kNoPath = {};

// The body's current path, or kNoPath when it has none.
const entityBodyPinataPath_s* CurrentPath(entityBodyPinataInst_s* body) {
  const entityBodyPinataPath_s* last = LastPath(body);
  return last != nullptr ? last : &kNoPath;
}

// Whether the message leaves the path avatar unnamed: none, or one of the unnamed tag.
uint32_t IsUnnamed(const avatar::avatarInst_s* pathAvatar) {
  return pathAvatar == nullptr || pathAvatar->objectInstance.tag == kTagUnnamedPath ? 1u : 0u;
}

}  // namespace

// entityBodyPinataPathNetSyncPack(body, buffer, offset): the path message packed at *offset, which moves past it:
// whether the path details follow (the states on a path send them), then the details: whether the current path has no
// avatar to name (none, or one of tag 9), the current node, the next node, the perch, the wanted direction, and the
// path avatar's game id when it is named.
void entityBodyPinataPathNetSyncPack(entityBodyPinataInst_s* body, uint8_t* buffer, uint32_t* offset) {
  live::netPackInst_s* pathPack = net::netPackGetEntityBodyPathPack();
  live::netPackInst_s* detailsPack = net::netPackGetEntityBodyPathDetailsPack();
  const entityBodyPinataPath_s* last = CurrentPath(body);
  const entityBodyPinataPathMovement_s& movement = body->_pathMovement;
  uint32_t flag = entityBodyPinataPathNetSync_meShouldPackPathDetails(body);
  net::netPackInstCompressTo(pathPack, buffer, &flag, 0, *offset);
  *offset += net::netPackInstGetBits(pathPack);
  if (flag == 0) {
    return;
  }
  flag = IsUnnamed(last->pathAvatar);
  net::netPackInstCompressTo(detailsPack, buffer, &flag, 0, *offset);
  net::netPackInstCompressTo(detailsPack, buffer, &last->currentNodeIdx, 1, *offset);
  net::netPackInstCompressTo(detailsPack, buffer, &movement.nextNodeIdx, 2, *offset);
  net::netPackInstCompressTo(detailsPack, buffer, &last->perchIdx, 3, *offset);
  net::netPackInstCompressTo(detailsPack, buffer, &movement.wantedDirection, 4, *offset);
  const uint32_t packed = *offset + net::netPackInstGetBits(detailsPack);
  *offset = packed;
  if (flag != 0) {
    return;
  }
  *offset += net::netPackCommonAvatarTo(buffer, &last->pathAvatar->objectInstance._id.complete, packed, 1);
}
DETIP_NATIVE(sub_82388318, entityBodyPinataPathNetSyncPack);

// entityBodyPinataPathNetSyncUnpack(params, buffer, offset): the path message unpacked from *offset, which moves past
// it, into the net sync parameters: the details flag, then the details and the path avatar's game id when it is
// named; without details the parameters say so (no nodes, perch or direction, an unknown avatar).
void entityBodyPinataPathNetSyncUnpack(entityBodyPinataPathNetSyncParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  live::netPackInst_s* pathPack = net::netPackGetEntityBodyPathPack();
  live::netPackInst_s* detailsPack = net::netPackGetEntityBodyPathDetailsPack();
  net::netPackInstCompressFrom(pathPack, buffer, &params->hasDetails, 0, *offset);
  *offset += net::netPackInstGetBits(pathPack);
  if (params->hasDetails == 0) {
    params->currentNode = kNoIndex;
    params->unnamed = 1;
    params->nextNode = kNoIndex;
    params->perch = kNoIndex;
    params->wantedDirection = kDirectionUnspecified;
    params->avatarId.key = 0xFF;
    params->avatarId.id = 0;
    params->avatarId.unknown_03 = 0;
    params->avatarId.save = 0;
    return;
  }
  int32_t* const details[] = {&params->unnamed, &params->currentNode, &params->nextNode, &params->perch, &params->wantedDirection};
  for (uint32_t field = 0; field < 5; ++field) {
    net::netPackInstCompressFrom(detailsPack, buffer, details[field], field, *offset);
  }
  const uint32_t unpacked = *offset + net::netPackInstGetBits(detailsPack);
  *offset = unpacked;
  if (params->unnamed != 0) {
    return;
  }
  *offset += net::netPackCommonAvatarFrom(buffer, &params->avatarId, unpacked, 1);
}
DETIP_NATIVE(sub_82388478, entityBodyPinataPathNetSyncUnpack);

// entityBodyPinataPathNetSyncGetSizeInBits(body): the bits of the body's path message: the path pack's, and when the
// path details go too the details pack's, plus a game id's for a current path whose avatar is named.
uint32_t entityBodyPinataPathNetSyncGetSizeInBits(entityBodyPinataInst_s* body) {
  const uint32_t bits = net::netPackInstGetBits(net::netPackGetEntityBodyPathPack());
  if (entityBodyPinataPathNetSync_meShouldPackPathDetails(body) == 0) {
    return bits;
  }
  const uint32_t total = net::netPackInstGetBits(net::netPackGetEntityBodyPathDetailsPack()) + bits;
  if (IsUnnamed(CurrentPath(body)->pathAvatar) != 0) {
    return total;
  }
  return total + kGameIdBits;
}
DETIP_NATIVE(sub_82388748, entityBodyPinataPathNetSyncGetSizeInBits);

// entityBodyPinataPathNetSyncExecute(params, body, sceneId): a received path message with details applied: the path
// avatar is the one its game id names, or for an unnamed one the first background of the body's scene (of the scene
// unit in state sceneId when the body has none); on the same path the nodes, perch and direction are taken over, else
// every path is popped and the new one pushed. The parameters are kept as the wanted ones.
void entityBodyPinataPathNetSyncExecute(const entityBodyPinataPathNetSyncParams_s* params, entityBodyPinataInst_s* body, int32_t sceneId) {
  if (params->hasDetails == 0) {
    return;
  }
  avatar::avatarInst_s* pathAvatar = nullptr;
  if (params->unnamed == 0) {
    pathAvatar = game::gameIdFindOwner(&params->avatarId, 1u, 1u);
  } else {
    app::appScene_s* scene = ActorOf(body)->scene;
    if (scene == nullptr) {
      if (sceneId == 0) {
        return;
      }
      scene = app::appSceneGetSceneInState(sceneId);
      if (scene == nullptr) {
        return;
      }
    }
    pathAvatar = app::appSceneGetFirstBackground(scene);
  }
  if (pathAvatar == nullptr) {
    return;
  }
  entityBodyPinataPath_s* last = LastPath(body);
  entityBodyPinataPathMovement_s& movement = body->_pathMovement;
  if (last->pathAvatar == pathAvatar) {
    last->currentNodeIdx = params->currentNode;
    last->perchIdx = params->perch;
    movement.nextNodeIdx = params->nextNode;
    movement.wantedDirection = params->wantedDirection;
  } else {
    while (entityBodyPinataPathPop(body, 1u) != 0) {
    }
    entityBodyPinataPathPushHardcore(body, pathAvatar, params->currentNode, params->perch, 1u);
    movement.nextNodeIdx = params->nextNode;
    movement.wantedDirection = params->wantedDirection;
  }
  if (params != &movement.wanted) {
    movement.wanted = *params;
  }
}
DETIP_NATIVE(sub_823885B8, entityBodyPinataPathNetSyncExecute);

// meEntityBodyPinataPathNetSyncShouldPackPathDetails(body): whether the body's current state follows a path (states 26,
// 53, 80, 81, 101 and 125, the beta's fly path, perch, perch on path, sleep perch and walk path), so its path details go
// in the path message.
uint32_t entityBodyPinataPathNetSync_meShouldPackPathDetails(const entityBodyPinataInst_s* body) {
  switch (body->pinataBody.actorBody._state.id) {
    case 26:
    case 53:
    case 80:
    case 81:
    case 101:
    case 125:
      return 1;
    default:
      return 0;
  }
}
DETIP_NATIVE(sub_823887D8, entityBodyPinataPathNetSync_meShouldPackPathDetails);

}  // namespace detip::native::entity
