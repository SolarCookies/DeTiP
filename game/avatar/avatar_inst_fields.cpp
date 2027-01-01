// avatar_inst_fields, native only: the fields of an avatar other modules read and write inline on the guest (no guest
// function of their own, so none is marked). Their pending headers declare them too (pinatajuice_pending.h,
// bif_pending.h and the others); they are defined here, on the avatar's own structure (avatar_types.h).

#include <cstddef>

#include "game/actor/actor_support.h"
#include "game/astar/astar_types.h"
#include "game/avatar/avatar.h"
#include "game/db/db_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bifplant/entity_avatar_pinata_bifplant_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_biftree/entity_avatar_pinata_biftree_types.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"
#include "game/entity/entity_avatar/entity_avatar_types_pending.h"
#include "game/entity/entity_body_types.h"
#include "game/entity/entity_mind_types.h"
#include "game/gl/gl_model.h"
#include "game/gl/gl_model_types.h"
#include "game/pinataactor/pinataactor_support.h"
#include "game/pinataavatar/pinataavatar_support.h"
#include "game/scene/scene_region_types.h"

namespace detip::native::avatar {

// The object def id (objectInstance.defId, +4).
int32_t avatarInstGetDefId(const avatarInst_s* avatar) {
  return static_cast<int32_t>(avatar->objectInstance.defId);
}

// The step of the avatar's current tick (_timer.secs, +124).
float avatarInstGetTimerSecs(const avatarInst_s* avatar) {
  return avatar->_timer.secs;
}

// The pinata fields (_pinata, +132): its tag, its type (the tag's class) and its age.
int32_t avatarInstGetTag(const avatarInst_s* avatar) {
  return avatar->_pinata.tag;
}

uint32_t avatarInstGetType(const avatarInst_s* avatar) {
  return avatar->_pinata.tagClass;
}

void avatarInstSetTag(avatarInst_s* avatar, int32_t tag) {
  avatar->_pinata.tag = tag;
}

void avatarInstSetType(avatarInst_s* avatar, uint32_t type) {
  avatar->_pinata.tagClass = type;
}

void avatarInstSetAge(avatarInst_s* avatar, float age) {
  avatar->_pinata.age = age;
}

// The scene it is in (+248), its drawn model (_model.draw, +596) and its world matrix (_mtx.basis, +656).
app::appScene_s* avatarInstGetScene(const avatarInst_s* avatar) {
  return avatar->scene;
}

model::modelInst_s* avatarInstGetModel(const avatarInst_s* avatar) {
  return avatar->_model.draw;
}

const ml::mlMtx44* avatarInstGetMtx(const avatarInst_s* avatar) {
  return &avatar->_mtx.basis;
}

// Its game id (objectInstance._id.complete, +20): the 6 bytes the game module's gameIdComplete_s lays out as well.
const game::gameIdComplete_s* avatarInstGetGameId(const avatarInst_s* avatar) {
  return reinterpret_cast<const game::gameIdComplete_s*>(&avatar->objectInstance._id.complete);
}

// Its juice or other subclass data (_teamData, +120).
pinatajuice::pinatajuiceInst_s* avatarInstGetJuice(const avatarInst_s* avatar) {
  return static_cast<pinatajuice::pinatajuiceInst_s*>(avatar->_teamData.get());
}

// The juice pointer set (the pinata actor's own juice, as it is made).
void avatarInstSetJuice(avatarInst_s* avatar, pinatajuice::pinatajuiceInst_s* juice) {
  avatar->_teamData = juice;
}

// The juice a pinata avatar keeps in itself (its pinata avatar part's, guest +2420, what its _teamData points at): the
// plant and tree code reads its tag, garden and stats unit straight from the avatar.
pinatajuice::pinatajuiceInst_s* avatarInstGetOwnJuice(avatarInst_s* avatar) {
  return &entity::avatar_support::PinataAvatarOf(avatar)->juice;
}

// The requirements unit of the avatar's tag (+2772 on the guest, which the requirements code reads from a pinata
// actor: its juice's requirementsUnit, the juice at +0xAA0 being what _teamData points at).
requirements::requirementsManagerUnit_s* avatarInstGetRequirementsUnit(const avatarInst_s* avatar) {
  return avatarInstGetJuice(avatar)->requirementsUnit;
}

// Whether the avatar its juice belongs to is grown (guest +2780, the juice's avatar, then its _pinata.isMature at +144):
// the requirements code gives a young pinata the default romance requirement.
uint32_t avatarInstGetJuiceOwnerIsMature(const avatarInst_s* avatar) {
  return avatarInstGetJuice(avatar)->avatar->_pinata.isMature;
}

// The hit mask the actor sets aside and puts back for its hit states (_hit.hitMask, +564), the unique id of the marker
// it was made from (_marker.uniqueId, +580), its path object slot (_pathObject.pathObject, +908), its animated
// cylinder's height above and below its base (+524, +528), its private flag (+0xE8: a private avatar keeps its scene
// when removed) and its partition entry (_partition.instance, +0x318).
uint32_t* avatarInstGetHitIgnore(avatarInst_s* avatar) {
  return &avatar->_hit.hitMask;
}

uint16_t avatarInstGetMarkerUniqueId(const avatarInst_s* avatar) {
  return avatar->_marker.uniqueId;
}

Ptr<scene::scenePathObject_s>* avatarInstGetPathObject(avatarInst_s* avatar) {
  return &avatar->_pathObject.pathObject;
}

float avatarInstGetExtentHeight(const avatarInst_s* avatar) {
  return avatar->_extent.animatedCylinder.above;
}

float avatarInstGetExtentBelow(const avatarInst_s* avatar) {
  return avatar->_extent.animatedCylinder.below;
}

int32_t avatarInstGetPrivateFlag(const avatarInst_s* avatar) {
  return avatar->privateFlag;
}

scene::scenePartitionInst_s* avatarInstGetPartitionInst(avatarInst_s* avatar) {
  return &avatar->_partition.instance;
}

// Its pinata state (+136, _pinata.tagClass, which the generator reads as the state) and maturity (+144), its timer
// scale (+128), whether the diggable surface monitors it (+236), its look at list's sentinel (+572), its expression
// count (+2288, _expression.numberOfValues) and its age and tick count (+2312, +2316, _lifetime).
int32_t avatarInstGetState(const avatarInst_s* avatar) {
  return static_cast<int32_t>(avatar->_pinata.tagClass);
}

uint32_t avatarInstGetIsMature(const avatarInst_s* avatar) {
  return avatar->_pinata.isMature;
}

float* avatarInstGetTimerScalar(avatarInst_s* avatar) {
  return &avatar->_timer.scalar;
}

uint32_t* avatarInstGetMonitoredByGround(avatarInst_s* avatar) {
  return reinterpret_cast<uint32_t*>(&avatar->isMonitored);
}

ds::dsLinkedListNode_s* avatarInstGetLookAtList(avatarInst_s* avatar) {
  return &avatar->_lookat.listSentinel;
}

int32_t avatarInstGetExpressionCount(const avatarInst_s* avatar) {
  return avatar->_expression.numberOfValues;
}

float* avatarInstGetAge(avatarInst_s* avatar) {
  return &avatar->_lifetime.secs;
}

uint32_t* avatarInstGetTicks(avatarInst_s* avatar) {
  return reinterpret_cast<uint32_t*>(&avatar->_lifetime.ticks);
}

// The words other modules write in place: the net sync dirty flags (+88), the scale (+176), the deflect mask (+368),
// priority (+380) and remote flag (+388), and whether the matrix is valid (+648).
uint32_t* avatarInstGetNetSyncDirtyFlags(avatarInst_s* avatar) {
  return &avatar->objectInstance._netsync.actualDirtyFlags;
}

ml::mlVec* avatarInstGetScale(avatarInst_s* avatar) {
  return &avatar->scale;
}

uint32_t* avatarInstGetDeflectMask(avatarInst_s* avatar) {
  return &avatar->_deflect.surfaceMask;
}

uint32_t* avatarInstGetDeflectPriority(avatarInst_s* avatar) {
  return &avatar->_deflect.priority;
}

int32_t* avatarInstGetDeflectRemoteAvatarSoIgnoreHits(avatarInst_s* avatar) {
  return &avatar->_deflect.remoteAvatarSoIgnoreHits;
}

uint32_t* avatarInstGetMtxIsValid(avatarInst_s* avatar) {
  return reinterpret_cast<uint32_t*>(&avatar->_mtx.isValid);
}

// Its velocity (+212), anim table (+264) and mixer (+272), callouts (+344) and model asset (+600; nonzero while the
// avatar occupies space).
const ml::mlVec* avatarInstGetVelocity(const avatarInst_s* avatar) {
  return &avatar->velocity;
}

anim::animTable_s* avatarInstGetAnimTable(const avatarInst_s* avatar) {
  return avatar->_anim.table;
}

anim::animMixer_s* avatarInstGetAnimMixer(const avatarInst_s* avatar) {
  return avatar->_anim.mixer;
}

avatarCallout_s* avatarInstGetCallouts(avatarInst_s* avatar) {
  return &avatar->_callout;
}

db::dbModel_s* avatarInstGetDbModel(const avatarInst_s* avatar) {
  return const_cast<db::dbModel_s*>(avatar->_model.model.get());
}

// The scene's list nodes (avatarListNode +0x910, deleteListNode +0x920, dynamicListNode +0x928, tickTreeNode +0x938)
// and the avatar a node is in.
ds::dsLinkedListNode_s* avatarInstGetAvatarListNode(avatarInst_s* avatar) {
  return &avatar->avatarListNode;
}

ds::dsLinkedListNode_s* avatarInstGetDynamicListNode(avatarInst_s* avatar) {
  return &avatar->dynamicListNode;
}

ds::dsTreeNode_s* avatarInstGetTickTreeNode(avatarInst_s* avatar) {
  return &avatar->tickTreeNode;
}

avatarInst_s* avatarInstFromAvatarListNode(ds::dsLinkedListNode_s* node) {
  return reinterpret_cast<avatarInst_s*>(reinterpret_cast<uint8_t*>(node) - offsetof(avatarInst_s, avatarListNode));
}

avatarInst_s* avatarInstFromDeleteListNode(ds::dsLinkedListNode_s* node) {
  return reinterpret_cast<avatarInst_s*>(reinterpret_cast<uint8_t*>(node) - offsetof(avatarInst_s, deleteListNode));
}

avatarInst_s* avatarInstFromDynamicListNode(ds::dsLinkedListNode_s* node) {
  return reinterpret_cast<avatarInst_s*>(reinterpret_cast<uint8_t*>(node) - offsetof(avatarInst_s, dynamicListNode));
}

avatarInst_s* avatarInstFromTickTreeNode(ds::dsTreeNode_s* node) {
  return reinterpret_cast<avatarInst_s*>(reinterpret_cast<uint8_t*>(node) - offsetof(avatarInst_s, tickTreeNode));
}

// The avatar whose subclass list node is node: the node that starts the part after avatarInst_s (an actor's
// actorListNode in the scene's actor list, a background's node in the background list; guest +0x960, which the
// original subtracts). The part sits at avatarInst_s's size rounded up to the node's alignment, as the subclasses'
// part offsets place it.
avatarInst_s* avatarInstFromSceneListNode(ds::dsLinkedListNode_s* node) {
  constexpr size_t align = alignof(ds::dsLinkedListNode_s);
  constexpr size_t offset = (sizeof(avatarInst_s) + align - 1) & ~(align - 1);
  return reinterpret_cast<avatarInst_s*>(reinterpret_cast<uint8_t*>(node) - offset);
}

// The next avatar of the scene's subclass list (the actor list for a pinata) after this one: its list node (guest +2400)
// and that node's next (+2404), null at the list's end. Read inline by the generators' counts.
avatarInst_s* avatarInstGetNextPinata(const avatarInst_s* avatar) {
  constexpr size_t align = alignof(ds::dsLinkedListNode_s);
  constexpr size_t offset = (sizeof(avatarInst_s) + align - 1) & ~(align - 1);
  const auto* node = reinterpret_cast<const ds::dsLinkedListNode_s*>(reinterpret_cast<const uint8_t*>(avatar) + offset);
  ds::dsLinkedListNode_s* next = node->nextPtr;
  return next != nullptr ? avatarInstFromSceneListNode(next) : nullptr;
}

// The avatar's scene (+248, set as it is inserted and cleared as it goes) and the step of its tick (+124).
void avatarInstSetScene(avatarInst_s* avatar, app::appScene_s* scene) {
  avatar->scene = scene;
}

void avatarInstSetTimerSecs(avatarInst_s* avatar, float secs) {
  avatar->_timer.secs = secs;
}

float* avatarInstGetTimerSecsSlot(avatarInst_s* avatar) {
  return &avatar->_timer.secs;
}

float avatarInstGetTimerScalar(const avatarInst_s* avatar) {
  return avatar->_timer.scalar;
}

// Its going: the tick it may be deleted on (+224), whether the scene was told (+240), and whether it is on the scene's
// delete list (+2336, the delete node linked).
uint32_t avatarInstGetThreadRef(const avatarInst_s* avatar) {
  return avatar->threadRef;
}

int32_t avatarInstGetHaveProcessedRemoveMessage(const avatarInst_s* avatar) {
  return avatar->haveProcessedRemoveMessage;
}

uint32_t avatarInstGetUnknownF0(const avatarInst_s* avatar) {
  return static_cast<uint32_t>(avatar->haveProcessedRemoveMessage);
}

const ds::dsLinkedListNode_s* avatarInstGetDeleteListNode(const avatarInst_s* avatar) {
  return &avatar->deleteListNode;
}

uint32_t avatarInstGetIsRemoved(const avatarInst_s* avatar) {
  return avatar->deleteListNode.prevPtr != nullptr ? 1u : 0u;
}

// What a marker made of it: whether a marker did (+0x958), and that it stays out of the tick tree (+232).
int32_t* avatarInstGetCreatedFromMarker(avatarInst_s* avatar) {
  return &avatar->createdFromMarker;
}

int32_t* avatarInstGetNotAddedToTickTree(avatarInst_s* avatar) {
  return &avatar->notAddedToTickTree;
}

// The class tick (avatarFunc_s.tickX) called.
void avatarInstCallTickX(avatarInst_s* avatar) {
  reinterpret_cast<const avatarFunc_s*>(avatar->objectInstance.func.get())->tickX(avatar);
}

// Its attach (+116) and the avatar it is attached under: the one it waits to be inserted under (+12 of the attach), else
// its parent in the tick tree. Null without an attach.
avatarAttach_s* avatarInstGetAttach(const avatarInst_s* avatar) {
  return avatar->_attach;
}

avatarInst_s* avatarInstGetAttachParent(const avatarInst_s* avatar) {
  const avatarAttach_s* attach = avatar->_attach;
  if (attach == nullptr) {
    return nullptr;
  }
  if (attach->wantedParent != nullptr) {
    return attach->wantedParent;
  }
  ds::dsTreeNode_s* parent = avatar->tickTreeNode.parentPtr;
  return parent != nullptr ? avatarInstFromTickTreeNode(parent) : nullptr;
}

// The maturity (+144), the class by its other name (+136) and the id in its game id (+20).
void avatarInstSetIsMature(avatarInst_s* avatar, uint32_t mature) {
  avatar->_pinata.isMature = mature;
}

uint32_t avatarInstGetClass(const avatarInst_s* avatar) {
  return avatar->_pinata.tagClass;
}

uint16_t avatarInstGetUniqueId(const avatarInst_s* avatar) {
  return avatar->objectInstance._id.complete.id;
}

// The animation (_anim, +264): its table and whether it is an opened asset, and its flags.
avatarAnim_s* avatarInstGetAnim(avatarInst_s* avatar) {
  return &avatar->_anim;
}

void avatarInstSetAnimTable(avatarInst_s* avatar, anim::animTable_s* table) {
  avatar->_anim.table = table;
}

uint32_t* avatarInstGetAnimTableIsAsset(avatarInst_s* avatar) {
  return reinterpret_cast<uint32_t*>(&avatar->_anim.tableIsAsset);
}

uint32_t* avatarInstGetAnimApplyMoveData(avatarInst_s* avatar) {
  return reinterpret_cast<uint32_t*>(&avatar->_anim.applyMoveData);
}

int32_t* avatarInstGetDontAnimateWhenCulled(avatarInst_s* avatar) {
  return &avatar->_anim.dontAnimateWhenCulled;
}

// The deflection's and the hits' backup masks (+372, +568), and the avatars it passes through (+384, which the kill code
// reads as the objects it owns).
uint32_t* avatarInstGetDeflectBackupMask(avatarInst_s* avatar) {
  return &avatar->_deflect.backupSurfaceMask;
}

uint32_t* avatarInstGetBackupHitMask(avatarInst_s* avatar) {
  return &avatar->_hit.backupHitMask;
}

ds::dsList_s* avatarInstGetChildren(avatarInst_s* avatar) {
  return avatar->_deflect.ignoreList;
}

// The drawing (_draw, +392): the avatar of a view's draw list node and the squared distance the node keeps, the bit per
// view that sees it (+432), its flags (+436), its colour (+444, the alpha its last byte), its tint (+448) and whether it
// is tinted (+452).
avatarInst_s* avatarInstFromDrawCameraNode(ds::dsLinkedListNode_s* node, uint32_t view) {
  return reinterpret_cast<avatarInst_s*>(reinterpret_cast<uint8_t*>(node) - offsetof(avatarInst_s, _draw) - view * sizeof(avatarDrawCamera_s));
}

float* avatarDrawCameraNodeGetDistanceSqr(ds::dsLinkedListNode_s* node) {
  return &reinterpret_cast<avatarDrawCamera_s*>(node)->distanceSqr;
}

uint32_t* avatarInstGetDrawVisibilityFlags(avatarInst_s* avatar) {
  return &avatar->_draw.visibilityFlags;
}

uint32_t* avatarInstGetDrawFlags(avatarInst_s* avatar) {
  return &avatar->_draw.flags;
}

ml::mlColour_s* avatarInstGetDrawColour(avatarInst_s* avatar) {
  return &avatar->_draw.colour;
}

uint8_t* avatarInstGetDrawAlpha(avatarInst_s* avatar) {
  return reinterpret_cast<uint8_t*>(&avatar->_draw.colour) + 3;
}

uint8_t* avatarInstGetDrawTint(avatarInst_s* avatar) {
  return reinterpret_cast<uint8_t*>(&avatar->_draw.blend);
}

uint32_t* avatarInstGetDrawTinted(avatarInst_s* avatar) {
  return reinterpret_cast<uint32_t*>(&avatar->_draw.useOpaqueDithering);
}

// The extent (_extent, +488): the proximity sphere, the animated cylinder's base and radius, its cached base and whether
// that is set, and the bounding sphere.
float avatarInstGetProximitySphereRadius(const avatarInst_s* avatar) {
  return avatar->_extent.proximitySphereRadius;
}

const ml::mlVec* avatarInstGetExtentBase(const avatarInst_s* avatar) {
  return &avatar->_extent.animatedCylinder.base;
}

const ml::mlVec* avatarInstGetExtentCylinderBase(const avatarInst_s* avatar) {
  return &avatar->_extent.animatedCylinder.base;
}

float avatarInstGetExtentRadius(const avatarInst_s* avatar) {
  return avatar->_extent.animatedCylinder.radius;
}

ml::mlVec* avatarInstGetExtentCachedBase(avatarInst_s* avatar) {
  return &avatar->_extent.animatedCylinder.cachedObjectSpace.base;
}

uint32_t* avatarInstGetExtentCachedIsValid(avatarInst_s* avatar) {
  return reinterpret_cast<uint32_t*>(&avatar->_extent.animatedCylinder.cachedObjectSpace.isValid);
}

float avatarInstGetBoundingSphereRadius(const avatarInst_s* avatar) {
  return avatar->_extent.animatedCylinder.boundingSphereRadius;
}

// The sentinels of its look at list (+572) and timer list (+1752).
ds::dsLinkedListNode_s* avatarInstGetLookAtSentinel(avatarInst_s* avatar) {
  return &avatar->_lookat.listSentinel;
}

ds::dsLinkedListNode_s* avatarInstGetTargetSentinel(avatarInst_s* avatar) {
  return &avatar->_target.listSentinel;
}

// The model (_model, +584): its scale, the aid it is an instance of (null without a model), its locators, the frame it was
// last drawn in (+628), and the surfaces of one of its volumes; and its inverse matrix (+720).
const ml::mlVec* avatarInstGetModelScaleVec(const avatarInst_s* avatar) {
  return &avatar->_model.scale;
}

float avatarInstGetModelScale(const avatarInst_s* avatar) {
  return avatar->_model.scale.z;
}

float avatarInstGetModelScaleZ(const avatarInst_s* avatar) {
  return avatar->_model.scale.z;
}

const uint8_t* avatarInstGetModelAid(const avatarInst_s* avatar) {
  return avatar->_model.draw != nullptr ? avatar->_model.draw->modelAid : nullptr;
}

db::dbLocator_s* avatarInstGetLocators(const avatarInst_s* avatar) {
  return const_cast<db::dbLocator_s*>(avatar->_model.locators.get());
}

uint32_t avatarInstGetDrawFrame(const avatarInst_s* avatar) {
  return avatar->_model.lastTickOfMembraneConstruction;
}

uint32_t avatarInstGetModelJointSurfaceMask(const avatarInst_s* avatar, int32_t joint) {
  return gl::glModelGetSwitchSurfaces(avatar->_model.draw, joint);
}

const ml::mlMtx44* avatarInstGetInvMtx(const avatarInst_s* avatar) {
  return &avatar->_mtx.invBasis;
}

// The partition entry's list mask (+852) and static flag (+856).
uint32_t* avatarInstGetPartitionListMask(avatarInst_s* avatar) {
  return &avatar->_partition.instance.listMask;
}

int32_t avatarInstGetPartitionStaticObject(const avatarInst_s* avatar) {
  return avatar->_partition.instance.staticObject;
}

// The sound unit its speech plays on (+1012, the second channel's).
scene::sceneSfxUnit_s* avatarInstGetSfxUnit(avatarInst_s* avatar) {
  return &avatar->_sfx.channelData[1].sfxUnit;
}

// The expressions (_expression, +2164): the speech's mouth (+2292) and expression (+2296), and whether it talks (+2308).
uint32_t* avatarInstGetMouthAnim(avatarInst_s* avatar) {
  return reinterpret_cast<uint32_t*>(&avatar->_expression.id[0]);
}

uint32_t* avatarInstGetExpressionAnim(avatarInst_s* avatar) {
  return reinterpret_cast<uint32_t*>(&avatar->_expression.id[1]);
}

uint32_t* avatarInstGetTalking(avatarInst_s* avatar) {
  return reinterpret_cast<uint32_t*>(&avatar->_expression.forced);
}

// An actor's mind (+2408) and body (+2416), its type (+0xA84), and bytes of its body by their offset there: the resident
// flag (+1120, null without a body) and the flags the deflect test reads (+1092, +1096).
entity::entityMind_s* avatarInstGetMind(const avatarInst_s* avatar) {
  return reinterpret_cast<entity::entityMind_s*>(actor::ActorOf(avatar)->mind.get());
}

entity::entityBodyPinataInst_s* avatarInstGetBody(const avatarInst_s* avatar) {
  return reinterpret_cast<entity::entityBodyPinataInst_s*>(actor::ActorOf(avatar)->body.get());
}

uint32_t avatarInstGetActorType(const avatarInst_s* avatar) {
  return actor::ActorOf(avatar)->type;
}

const uint8_t* avatarInstGetResidentFlag(const avatarInst_s* avatar) {
  const entity::entityBodyPinataInst_s* body = avatarInstGetBody(avatar);
  return body != nullptr ? &body->pinataBody.flags[pinataactor::kFlagWantResident] : nullptr;
}

uint8_t avatarInstGetBodyByte(const avatarInst_s* avatar, uint32_t offset) {
  constexpr uint32_t kGuestBodyFlags = 0x410;
  return avatarInstGetBody(avatar)->pinataBody.flags[offset - kGuestBodyFlags];
}

int32_t avatarInstGetStrategyId(const avatarInst_s* avatar) {
  return static_cast<int32_t>(actor::ActorOf(avatar)->strategy->strategyId);
}

// The stats unit of a pinata that is no actor (+2468, its own juice's) and of an actor (+2768).
stats::statsManagerUnit_s* avatarInstGetObjectStatsUnit(const avatarInst_s* object) {
  return entity::avatar_support::PinataAvatarOf(object)->juice.statsUnit;
}

stats::statsManagerUnit_s* avatarInstGetActorStatsUnit(const avatarInst_s* object) {
  return pinataactor::PinataActorOf(object)->juice.statsUnit;
}

// The word at +796 of a pinata's juice, cleared once the avatar's bundle aid is known, and the one at +28 (its owner).
uint32_t* avatarTeamDataGetBundleKnown(void* teamData) {
  return &static_cast<pinatajuice::pinatajuiceInst_s*>(teamData)->speechevents.statusLocked;
}

int32_t avatarTeamDataGetState(const void* teamData) {
  return static_cast<const pinatajuice::pinatajuiceInst_s*>(teamData)->owner;
}

// The placement in an avatar's params (+0xB8): its position, rotation and scale.
ml::mlVec* avatarParamsGetPosition(avatarParams_s* params) {
  return &params->position;
}

ml::mlRot_s* avatarParamsGetRotation(avatarParams_s* params) {
  return &params->rotation;
}

float* avatarParamsGetScale(avatarParams_s* params) {
  return &params->scale;
}

// The merged body volumes placed in the world: a pole's centre and radius, a box's centre, half extents and axes.
const ml::mlVec* avatarVolumePoleGetCentre(const avatarVolumePole_s* pole) {
  return &pole->centre;
}

float avatarVolumePoleGetRadius(const avatarVolumePole_s* pole) {
  return pole->radius;
}

const ml::mlVec* avatarVolumeBoxGetCentre(const avatarVolumeBox_s* box) {
  return &box->centre;
}

const ml::mlVec* avatarVolumeBoxGetExtents(const avatarVolumeBox_s* box) {
  return &box->extents;
}

const ml::mlVec* avatarVolumeBoxGetAxes(const avatarVolumeBox_s* box) {
  return &box->xAxis;
}

// The attach's basis (+16 of it), the parent space its avatar lives in.
const ml::mlMtx44* avatarAttachGetBasis(const avatarAttach_s* attach) {
  return &attach->basis;
}

// The scene by its other name, the expression anims' block (+312, a database and its blend per expression) and a
// params' model scale.
app::appScene_s* avatarGetScene(const avatarInst_s* avatar) {
  return avatar->scene;
}

// The animal's perception range: its mind's (+2412) eyesight range (+312). Only pinata animals have one.
float avatarGetPerceptionRange(const avatarInst_s* avatar) {
  return reinterpret_cast<const entity::entityMindPinataAnimalInst_s*>(actor::ActorOf(avatar)->mind.get())->_eyesight.range;
}

// The surfaces the A* instance of the avatar's path object (_pathObject.pathObject, +908, its aStarInstance, +32) may
// walk on (+52).
const astar::aStarSurfaceTable_s* avatarGetPathObjectSurfaces(avatarInst_s* avatar) {
  return &avatar->_pathObject.pathObject->aStarInstance->surfaces;
}

float* avatarParamsGetModelScale(avatarParams_s* params) {
  return &params->modelScale;
}

// A hit volume record: whether it is unusable (its type, 0 a sphere), its bytes, its type as the volume list's users
// name it (its switch), its joint, and a sphere's radius.
uint8_t avatarVolumeUnitGetUnusable(const avatarVolumeUnit_s* unit) {
  return unit->type;
}

uint8_t avatarVolumeUnitGetSize(const avatarVolumeUnit_s* unit) {
  return unit->size;
}

int16_t avatarVolumeUnitGetType(const avatarVolumeUnit_s* unit) {
  return unit->switchId;
}

uint16_t avatarVolumeUnitGetJoint(const avatarVolumeUnit_s* unit) {
  return static_cast<uint16_t>(unit->joint);
}

float avatarVolumeUnitGetRadius(const avatarVolumeUnit_s* unit) {
  return reinterpret_cast<const avatarVolumeUnitSphere_s*>(unit)->radius;
}

// A pinata's class tag (+2420) and stats unit (+2468), its own juice's.
int32_t pinataActorGetClassTag(const avatarInst_s* pinata) {
  return entity::avatar_support::PinataAvatarOf(pinata)->juice.tag;
}

stats::statsManagerUnit_s* pinataActorGetStatsUnit(const avatarInst_s* pinata) {
  return entity::avatar_support::PinataAvatarOf(pinata)->juice.statsUnit;
}

// The first avatar attached to it, the word its removal hands to meRecursiveRemove (+2364, a tick tree node as it is).
avatarInst_s* avatarInstGetSceneParent(const avatarInst_s* avatar) {
  return reinterpret_cast<avatarInst_s*>(avatar->tickTreeNode.childPtr.get());
}

// A locator's position in its model (its matrix's fourth column: the floats at +16, +32 and +48).
ml::mlVec avatarLocatorGetBindPosition(const db::dbLocatorUnit_s* locator) {
  return {locator->mtx[0][3], locator->mtx[1][3], locator->mtx[2][3]};
}

// A pinata avatar's target group handle (+2400).
void* avatarInstGetPinataTargetHandle(avatarInst_s* avatar) {
  return pinataavatar::TargetGroupOf(avatar);
}

// The one exclusion sphere a plant keeps (+4436 and +4448): where on the diggable surface it stands.
ml::mlVec* avatarInstGetExclusionCentre(avatarInst_s* avatar) {
  return &entity::BifPlantOf(avatar)->diggableSurfaceWp;
}

float* avatarInstGetExclusionRadius(avatarInst_s* avatar) {
  return &entity::BifPlantOf(avatar)->diggableSurfaceRadius;
}

// A plant's stunted alert (its timer +4316 and xui handle +4320), a tree's (+4372 and +4376), and a weed's special
// abilities (+4400, a bit each).
float* avatarInstGetBifPlantAlertTimer(avatarInst_s* avatar) {
  return &entity::BifPlantOf(avatar)->stuntedAlertTimer;
}

uint32_t* avatarInstGetBifPlantAlertHandle(avatarInst_s* avatar) {
  return &entity::BifPlantOf(avatar)->stuntedAlertHandle;
}

float* avatarInstGetBifTreeAlertTimer(avatarInst_s* avatar) {
  return &entity::BifTreeOf(avatar)->stuntedAlertTimer;
}

uint32_t* avatarInstGetBifTreeAlertHandle(avatarInst_s* avatar) {
  return &entity::BifTreeOf(avatar)->stuntedAlertHandle;
}

uint32_t* avatarInstGetBifPlantSpecialAbility(avatarInst_s* avatar) {
  return reinterpret_cast<uint32_t*>(&entity::BifPlantOf(avatar)->specialAbility);
}

}  // namespace detip::native::avatar
