#pragma once

// avatar, native (stage 2): the structures of the avatar class (stage 1 game/avatar/avatar_types.h) on host data.
//
// avatarInst_s is every object with a model. The names and the order are the beta PDB's (avatarInst_s and its
// components); the retail build keeps that order with three changes the retail code pins: an assetId_s is 8 bytes
// aligned to 8 (the beta's are 128 bytes), so the callout, the skeleton and the bundle aid moved and the structure
// gained alignment padding; avatarAnim_s gained dontAnimateWhenCulled; and _lifetime and wasRemovedFromVisibleLists
// moved (the first between _expression and the list nodes, the second between _volume and _skeleton), with the bundle
// aid an assetId_s in place of the beta's hashes. The beta's reserved double underscore names (__objectInstance,
// __position, __rotation, __orientation, __scale, __pivot) drop their underscores. Every guest address is a Ptr, every
// guest function pointer an Fn, so in 32 bit pointer mode every structure has the guest's size and offsets (checked
// at the end of the file).
//
// A few structures of other modules that an avatar holds by value (the scene's sound unit, the support module's blend
// shape mapping) are laid out here until their modules lay them out; the scene's partition entry comes from the native
// scene module.

#include <cstddef>
#include <cstdint>
#include <vector>

#include "core/native_ptr.h"
#include "game/anim/anim_event_types.h"
#include "game/anim/anim_types.h"
#include "game/ds/ds_types.h"
#include "game/marker/marker_types.h"  // audio::audioCueHash_s
#include "game/ml/ml_types.h"
#include "game/obj/obj_types.h"
#include "game/prim/prim_types.h"
#include "game/scene/scene_partition_types.h"  // scene::scenePartitionInst_s
#include "game/scene/scene_sfx_unit_types.h"   // scene::sceneSfxUnit_s
#include "game/skeleton/skeleton_types.h"
#include "ml/ml_types.h"

namespace detip::native::model {

struct modelInst_s;  // a drawn model (glModel_s, stage 1 game/gl)

}  // namespace detip::native::model

namespace detip::native::db {

struct dbModel_s;                  // a model asset
struct dbLocator_s;                // a model asset's locators
struct dbLocatorUnit_s;            // one locator of a model asset
struct dbCallout_CommonAndSize_s;  // a record of a callout asset
struct dbVertexPath_s;             // a vertex path asset

}  // namespace detip::native::db

namespace detip::native::scene {

struct scenePathObject_s;     // an object of the scene's path system
struct sceneLookAt_s;         // a look at point of the scene
struct sceneObjDrawParams_s;  // what an object is drawn with

}  // namespace detip::native::scene

namespace detip::native::support {

struct supportBlendShapeIndividualMapping_s;  // one blend shape's LOD mapping

// supportBlendShapeBaseLODMapping_s: a model's base blend shapes mapped to its LODs (stage 1 game/support).
struct supportBlendShapeBaseLODMapping_s {
  Ptr<supportBlendShapeIndividualMapping_s> mapping;
  int32_t numBaseBlendShapes;
  int32_t numLodLevels;
};

}  // namespace detip::native::support

namespace detip::native::avatar {

using ml::mlMtx44;
using ml::mlQuat;
using ml::mlRot_s;
using ml::mlVec;

// The bytes of an assetId_s; an avatar's are aligned to 8 as on the guest.
inline constexpr uint32_t kAidSize = 8;

struct avatarInst_s;
struct avatarAnimManagerWorkspace_s;
struct avatarExpressionDatabase_s;       // one blend shape pair of an expression database asset
struct avatarExpressionDatabaseAsset_s;  // an expression database asset: its pairs
struct avatarExpressionRuntime_s;   // a blend shape an expression drives
struct avatarThreadState_s;         // what a tick thread captured of the avatar
struct avatarVertexPathBranch_s;
struct avatarVertexPathNode_s;
struct avatarVertexPathPerch_s;
struct avatarVolumeUnit_s;          // one of an avatar's collision volumes

// The locator stand in the bud (game/entity) still names: a model's locator unit, as avatarModelLocatorGetFirst gives it.
using avatarLocator_s = const db::dbLocatorUnit_s;

// The attach's data (two words, saved as one block): the joint index (mode 2) or the parent's locator (modes 3 and 4),
// then the avatar's own locator (mode 4).
struct avatarAttachData_s {
  union {
    uint32_t joint;
    Ptr<const db::dbLocatorUnit_s> parentLocator;
  };
  Ptr<const db::dbLocatorUnit_s> avatarLocator;
};

// avatarAttach_s: how an avatar hangs on its parent (meAllocAttachStructure 821DF630 allocates it, 144 bytes on the
// guest; avatarAttach_Serialise 821DEDB8, avatarAttachBuildBasisMtx 821DF3F8). Not in the beta PDB.
struct avatarAttach_s {
  uint8_t mode;        // avatarAttachMode: 1 parent's basis, 2 a joint, 3 a parent locator, 4 locator to locator
  uint8_t wantedMode;  // the mode it takes when inserted in the scene
  uint8_t flags;       // kAttachFlag*
  uint8_t unknown_03;
  avatarAttachData_s data;
  Ptr<avatarInst_s> wantedParent;  // until the avatar is inserted under it
  mlMtx44 basis;                   // the parent space the avatar lives in
  mlMtx44 invBasis;
};

// avatarAttach_s.mode and .flags.
inline constexpr uint8_t kAttachModeParentBasis = 1;
inline constexpr uint8_t kAttachModeJoint = 2;
inline constexpr uint8_t kAttachModeParentLocator = 3;
inline constexpr uint8_t kAttachModeLocatorToLocator = 4;
inline constexpr uint8_t kAttachFlagKeepScale = 0x1;

// The avatar's step timer (the beta's avatarInst_s unnamed _timer; name proposed).
struct avatarTimer_s {
  float secs;    // the step of the current tick
  float scalar;
};

// The pinata fields every avatar has (the beta's unsigned char _pinata[16]; the names are the ones avatarInst_Serialise
// saves them under).
struct avatarPinata_s {
  int32_t tag;        // supportPinataTag
  uint32_t tagClass;  // supportPinataTagClass_e
  float age;
  uint32_t isMature;
};

// The animation's joint tweak as the avatar holds it (animJointTweak_s, 40 bytes on the guest): the part the anim
// module lays out, then the first cell's scale and rotation, which only the anim module touches.
struct avatarAnimJointTweak_s {
  anim::animJointTweak_s tweak;  // jointMap, firstCell.maskTransform, firstCell.idJoint
  uint8_t firstCellRest[0x1C];   // firstCell.scale (fracEffect, magnitude) and firstCell.rotate
};

// avatarAnim_s: the avatar's animation (avatarAnim_Serialise 821DDD20 gives it 0x4C bytes; avatarAnimFreeAll
// 821DDF80, avatarAnimAllocMixer 821DE008). Retail adds dontAnimateWhenCulled.
struct avatarAnim_s {
  Ptr<anim::animTable_s> table;
  int32_t tableIsAsset;  // the table is an opened asset, closed with the avatar
  Ptr<anim::animMixer_s> mixer;
  Ptr<anim::animJointMap_s> jointMap;
  Fn<anim::animEventCallback> eventHandler;  // (event, id, cycle, avatar, flush)
  avatarAnimJointTweak_s jointTweak;
  int32_t forceKeepCycle;
  int32_t forceNoTween;
  int32_t applyMoveData;          // the animation's move data moves the avatar
  int32_t dontAnimateWhenCulled;  // meUpdateAnim skips the mixer while set
};

// avatarCallout_s: the avatar's callout asset (avatarCalloutInstSetCallout). The aid is aligned to 8.
struct avatarCallout_s {
  Ptr<db::dbCallout_CommonAndSize_s> head;
  alignas(8) uint8_t aid[kAidSize];
  int32_t padPort;  // the pad a rumble plays on, -1 for none
};

// avatarDeflect_s: how the avatar is pushed off others (avatarDeflect_Serialise 821E0A70 gives it 0x18 bytes;
// avatarDeflectConstruct 821E0860).
struct avatarDeflect_s {
  uint32_t surfaceMask;  // SurfaceMask_e
  uint32_t backupSurfaceMask;
  Ptr<avatarInst_s> stickyAvatar;
  uint32_t priority;              // avatarDeflect_Priority_e, 50 by default
  Ptr<ds::dsList_s> ignoreList;   // of the avatarInst_s pointers it passes through
  int32_t remoteAvatarSoIgnoreHits;  // the avatar belongs to another box
};

// avatarDeflect_Priority_e.
inline constexpr uint32_t kDeflectPriorityDefault = 50;

// avatarDrawCamera_s: the avatar's place in one view's draw list (avatarDrawCamera_Serialise 821E1408).
struct avatarDrawCamera_s {
  ds::dsLinkedListNode_s listNode;  // prevPtr is null while not in the list
  float distanceSqr;
};

// The callbacks the avatar's draw runs before and after it (the beta's avatarDraw_s unnamed callbacks).
using avatarDrawCallback = void (*)(avatarInst_s* avatar, const scene::sceneObjDrawParams_s* params, void* data);

struct avatarDrawCallbacks_s {
  Fn<avatarDrawCallback> preDraw;
  Fn<avatarDrawCallback> postDraw;
  Ptr<void> data;
};

// The views an avatar can be drawn in.
inline constexpr uint32_t kDrawViews = 3;

// avatarDraw_s: how the avatar is drawn (avatarDraw_Serialise 821E1068 gives it 0x4C bytes; _avatarInstConstruct
// 821E50C0 sets its defaults).
struct avatarDraw_s {
  avatarDrawCamera_s camera[kDrawViews];  // the beta's camera[3][1]: a node per view
  uint8_t cullPlaneIndex[kDrawViews];     // the frustum plane that culled it last, per view
  uint8_t unknown_27;
  uint32_t visibilityFlags;  // a bit per view that sees the avatar
  uint32_t flags;            // kDrawFlag*
  int32_t hide;
  ml::mlColour_s colour;
  ml::mlColour_s blend;
  int32_t useOpaqueDithering;
  avatarDrawCallbacks_s callbacks;
};

// avatarDraw_s.flags.
inline constexpr uint32_t kDrawFlagAlwaysVisible = 0x2;

// avatarEmitter_s: the effects the avatar carries.
struct avatarEmitter_s {
  ds::dsLinkedListNode_s activeList;  // the sentinel of the created units
  ds::dsLinkedListNode_s insertList;  // the units waiting for their effect
  uint16_t uniqueId;                  // the last unit's id
  uint16_t PAD;
};

// The animated cylinder's cache in object space (the beta's unnamed cachedObjectSpace).
struct avatarExtentCache_s {
  mlVec base;
  int32_t isValid;
  uint8_t loadBalanceKey;
  uint8_t unknown_11[3];
};

// The cylinder the animation sweeps (the beta's unnamed animatedCylinder).
struct avatarExtentCylinder_s {
  mlVec base;
  mlVec offset;
  float radius;
  float above;
  float below;
  avatarExtentCache_s cachedObjectSpace;
  float boundingSphereRadius;
};

// avatarExtent_s: the avatar's size (avatarExtent_Serialise 821E3600 gives it 0x44 bytes).
struct avatarExtent_s {
  float proximitySphereScaler;
  float proximitySphereRadius;
  avatarExtentCylinder_s animatedCylinder;
};

// avatarFx_s.
struct avatarFx_s {
  float blurTimer;
  int32_t didExplosionLeadToItsRemoval;
};

// avatarHit_s: the surfaces of every hit unit and volume of the model.
struct avatarHit_s {
  uint32_t hitMask;  // SurfaceMask_e
  uint32_t backupHitMask;
};

// avatarLookAt_s: the scene look ats of the avatar, linked at +4 of each.
struct avatarLookAt_s {
  ds::dsLinkedListNode_s listSentinel;
};

// avatarMarker_s: the marker the avatar was made from.
struct avatarMarker_s {
  uint16_t uniqueId;
  uint16_t childId;
};

// avatarModelMembrane_s: the model's membranes (verlet skins).
struct avatarModelMembrane_s {
  Ptr<ds::dsList_s> unitList;
  mlVec appliedForce;
  uint32_t cachedMembraneTypeMask;
};

// avatarModel_s: the avatar's model.
struct avatarModel_s {
  mlVec scale;
  Ptr<model::modelInst_s> draw;      // glModel_s
  Ptr<const db::dbModel_s> model;
  Ptr<const db::dbLocator_s> locators;
  avatarModelMembrane_s membraneList;
  uint32_t lastTickOfMembraneConstruction;  // the view frame the membranes were last built for
  int32_t shadowVisibilityCountdown;
  support::supportBlendShapeBaseLODMapping_s blendShapeMapping;
};

// avatarMtx_s: object to world and back.
struct avatarMtx_s {
  int32_t isValid;
  uint32_t lastTickBuilt;
  mlMtx44 basis;
  mlMtx44 invBasis;
};

// avatarNetSync_s.
struct avatarNetSync_s {
  int32_t still;
  uint32_t type;  // avatarNetSyncUpdateType_e, 0 for no updates
};

// avatarNetSyncUpdateType_e.
inline constexpr uint32_t kNetSyncUpdateNone = 0;
inline constexpr uint32_t kNetSyncUpdateSimple = 1;
inline constexpr uint32_t kNetSyncUpdatePos = 2;
inline constexpr uint32_t kNetSyncUpdatePosAndRot = 3;
inline constexpr uint32_t kNetSyncUpdateRot = 4;
inline constexpr uint32_t kNetSyncUpdateYaw = 5;
inline constexpr uint32_t kNetSyncUpdatePosAndYaw = 6;

// avatarPartition_s: the avatar's place in the scene's partition.
struct avatarPartition_s {
  scene::scenePartitionInst_s instance;
  int32_t spatiallyIrrelevant;
  prim::PrimCylinder_s lastValidCylinder;
};

// avatarPathObject_s.
struct avatarPathObject_s {
  Ptr<scene::scenePathObject_s> pathObject;
  int32_t deflected;
};

// avatarShadow_s.
struct avatarShadow_s {
  int32_t type;
};

// avatarSfxChannel_s: one of the avatar's sound channels.
struct avatarSfxChannel_s {
  scene::sceneSfxUnit_s sfxUnit;
  int8_t updatePosition;
  int8_t updateDirection;
  int16_t jointIndex;
  Ptr<const db::dbLocatorUnit_s> locator;
};

// The avatar's sound channels.
inline constexpr uint32_t kSfxChannels = 9;

// avatarSfx_s.
struct avatarSfx_s {
  avatarSfxChannel_s channelData[kSfxChannels];
  float volumeScale;
};

// avatarTarget_s: the targets on the avatar, linked at +4 of each.
struct avatarTarget_s {
  ds::dsLinkedListNode_s listSentinel;
};

// avatarVolume_s: the avatar's collision volumes.
struct avatarVolume_s {
  ds::dsList2_s volumeList;  // the hit volumes
  Ptr<ds::dsList_s> boundingVolumeList;
  Ptr<void> volumeData;
  mlVec boxCentre;
  mlVec boxExtents;
  int32_t boxJoint;
  uint32_t lastTickUpdated;
  uint32_t allUnitsMask;
};

// avatarSkeletonLookAt_s: a look at the skeleton's head follows.
struct avatarSkeletonLookAt_s {
  Ptr<scene::sceneLookAt_s> lookAt;
  uint32_t priority;  // avatarSkeletonLookAtPriority_e
  float timer;
  int32_t doHitTest;
};

// The look at slots of an avatar's skeleton.
inline constexpr uint32_t kSkeletonLookAts = 4;

// avatarSkeleton_s. The aid is aligned to 8.
struct avatarSkeleton_s {
  skeleton::skeletonBuild_s build;
  Ptr<skeleton::skeletonInst_s> skeleton;
  uint32_t wantedEffectsMask;  // dbSkeletonEffect_e
  uint32_t animValidEffects;   // dbSkeletonEffect_e
  float effectsMaskTimer;
  avatarSkeletonLookAt_s head[kSkeletonLookAts];
  alignas(8) uint8_t skeletonAid[kAidSize];
};

// avatarVertexPath_s: the avatar's vertex path (the branches a plant grows along).
struct avatarVertexPath_s {
  Ptr<const db::dbVertexPath_s> vertexPath;
  Ptr<avatarVertexPathBranch_s> branch;
  int32_t maxBranchId;
  Ptr<avatarVertexPathNode_s> node;
  Ptr<ds::dsList_s> perchList;
};

// avatarThreadStateContainer_s.
struct avatarThreadStateContainer_s {
  Ptr<avatarThreadState_s> state;
};

// One expression asset of the avatar (the beta's avatarExpression_s unnamed data): the expression database asset
// (on the console its first pair), how many pairs it has, and its blend time.
struct avatarExpressionData_s {
  Ptr<const avatarExpressionDatabaseAsset_s> db;
  int32_t count;
  float blendTime;
};

// The expressions an avatar has, and the ones active at once.
inline constexpr uint32_t kExpressions = 10;
inline constexpr uint32_t kExpressionsActive = 4;

// avatarExpression_s: the avatar's facial expressions.
struct avatarExpression_s {
  avatarExpressionData_s data[kExpressions];
  Ptr<avatarExpressionRuntime_s> values;
  int32_t numberOfValues;
  int32_t id[kExpressionsActive];
  int32_t forced;
};

// The avatar's life so far (the retail _lifetime; avatarInst_Serialise saves secs and ticks).
struct avatarLifetime_s {
  float secs;
  int32_t ticks;
};

// avatarInst_s: an avatar (avatar_meGetSize 821E00E8 reports 0x960 bytes on the guest; the component offsets from
// avatarInst_Serialise 821E5A20 and _avatarInstConstruct 821E50C0).
struct avatarInst_s {
  obj::objInst_s objectInstance;  // its _netsync.actualDirtyFlags take kDirty*
  mlVec position;
  Ptr<avatarAttach_s> _attach;
  Ptr<void> _teamData;  // the subclass's own data (a pinata's juice, an entity's strategy)
  avatarTimer_s _timer;
  avatarPinata_s _pinata;
  mlRot_s rotation;
  mlQuat orientation;
  mlVec scale;
  mlVec pivot;
  mlVec prevPosition;
  mlVec velocity;
  uint32_t threadRef;  // the tick the avatar may be deleted on, once in the delete list
  uint32_t fence;
  int32_t notAddedToTickTree;
  int32_t isMonitored;  // the diggable surface monitors the avatar
  int32_t haveProcessedRemoveMessage;
  int32_t privateFlag;  // a private avatar keeps its scene when removed
  Ptr<app::appScene_s> scene;  // sceneMainWorkspace_s
  Ptr<avatarAnimManagerWorkspace_s> avatarAnimManager;
  int32_t animManagerList;  // the anim manager list it is registered in, -1 for none
  float animDurationScale;
  avatarAnim_s _anim;
  avatarCallout_s _callout;
  avatarDeflect_s _deflect;
  avatarDraw_s _draw;
  avatarEmitter_s _emitter;
  avatarExtent_s _extent;
  avatarFx_s _fx;
  avatarHit_s _hit;
  avatarLookAt_s _lookat;
  avatarMarker_s _marker;
  avatarModel_s _model;
  avatarMtx_s _mtx;
  avatarNetSync_s _netsync;
  avatarPartition_s _partition;
  avatarPathObject_s _pathObject;
  avatarShadow_s _shadow;
  avatarSfx_s _sfx;
  avatarTarget_s _target;
  avatarVolume_s _volume;
  int32_t wasRemovedFromVisibleLists;  // retail moved it here
  avatarSkeleton_s _skeleton;
  Ptr<ds::dsHandleUnit_s> _handle;  // the avatar's dsHandle: its unit in the scene's handle page list
  avatarVertexPath_s _vertexPath;
  avatarThreadStateContainer_s _threadStateContainer;
  avatarExpression_s _expression;
  avatarLifetime_s _lifetime;  // retail moved it here
  ds::dsLinkedListNode_s avatarListNode;         // in the scene's avatar list
  ds::dsLinkedListNode_s avatarRemoteListNode;   // in the scene's list of other boxes' avatars
  ds::dsLinkedListNode_s deleteListNode;         // in the scene's delete list once the avatar is to be deleted
  ds::dsLinkedListNode_s dynamicListNode;
  ds::dsLinkedListNode_s netsyncUpdateListNode;  // in the scene's list of avatars that may sync
  ds::dsTreeNode_s tickTreeNode;  // in the scene's tick tree; an attached avatar is its parent's child
  int32_t loadedBundleUsingAid;   // set while rootEntityAid's package is open
  alignas(8) uint8_t rootEntityAid[kAidSize];  // the package the avatar opened (the beta's rootEntityAidHash)
  int32_t createdFromMarker;      // set when a marker made the avatar (not in the beta)
};

// The objInst_s dirty flags an avatar sets when its transform changes (objNetSyncInst_s.actualDirtyFlags).
inline constexpr uint32_t kDirtyModel = 0x8;
inline constexpr uint32_t kDirtyModelScale = 0x10;
inline constexpr uint32_t kDirtyPosition = 0x40;
inline constexpr uint32_t kDirtyRotation = 0x80;
inline constexpr uint32_t kDirtyScale = 0x100;
inline constexpr uint32_t kDirtyVelocity = 0x20000;

// avatarExpressionParams_s: an expression the avatar may show: its expression database asset and the time it blends in
// over. The expression params assets hold nine of them (pinatajuice). The aid is the beta's dataAid (an assetId_s); the
// member keeps the name the objparams records and their installed json give it (expressions[i].aid).
struct avatarExpressionParams_s {
  alignas(8) uint8_t aid[kAidSize];
  float blendTime;
};

// avatarParams_s: what an avatar is built from (avatarParamsInit 821EB3A0; avatar_meGetSize reports 0x1C8 bytes).
// Names proposed where the beta has none.

struct avatarParams_s {
  obj::objParams_s objParams;
  mlVec position;
  mlRot_s rotation;
  float scale;       // one value for all three axes
  float modelScale;  // the same for the model's scale
  alignas(8) uint8_t modelAid[kAidSize];
  uint8_t skeletonAid[kAidSize];
  uint8_t animAid[kAidSize];
  uint8_t animName[kAidSize];     // the default animation's events (the markers' animEventsAid)
  uint8_t animTableAid[kAidSize];
  uint8_t calloutAid[kAidSize];
  uint8_t emitterAid[kAidSize];
  uint16_t emitterJoint;          // -1 for none
  uint8_t unknown_112[6];
  uint16_t markerUniqueId;
  uint16_t markerChildId;
  int32_t shadowType;             // _shadow.type (the markers' modelOverride)
  uint32_t unknown_120;
  uint32_t netSyncType;           // avatarNetSyncUpdateType_e
  avatarExpressionParams_s expressions[kExpressions];
};

// avatarFunc_s: the avatar class's function table, the object functions first.
using avatarTickFunc = void (*)(avatarInst_s* avatar);
using avatarDrawFunc = int32_t (*)(avatarInst_s* avatar, const scene::sceneObjDrawParams_s* params);
using avatarPrePostDrawFunc = void (*)(avatarInst_s* avatar, int32_t view);
using avatarTeamDataDestructFunc = void (*)(avatarInst_s* avatar);
using avatarThreadStateCaptureFunc = void (*)(const avatarInst_s* avatar, avatarThreadState_s* state);
using avatarThreadStateSizeFunc = int32_t (*)();

struct avatarFunc_s {
  obj::objFunc_s objFunctions;  // the beta's __objFunctions
  Fn<avatarTickFunc> tickX;
  Fn<avatarDrawFunc> draw;
  Fn<avatarPrePostDrawFunc> preDraw;
  Fn<avatarPrePostDrawFunc> postDraw;
  Fn<avatarTeamDataDestructFunc> teamDataDestruct;  // run first by _avatarInstDestruct
  Fn<avatarThreadStateCaptureFunc> threadStateCapture;
  Fn<avatarThreadStateSizeFunc> threadStateSize;
};

// avatarAnimManagerWorkspace_s: the avatars whose animation the manager ticks, spread over two lists ticked on
// alternate frames (meTickAnim 821DD570, avatarAnimManagerUnRegister 821DD460).
struct avatarAnimManagerWorkspace_s {
  Ptr<ds::dsList2_s> newlyRegisteredList;  // of avatarInst_s pointers, moved to a list on the next tick
  Ptr<ds::dsList2_s> avatarLists[2];       // of avatarInst_s pointers
  int32_t totalNumAvatars;
  int32_t curTickList;
  int32_t curInsertList;  // the shorter list, which the next avatar joins
};

// dbOpCodeRunTime_s: what an effect's or callout's op codes are run with: each field counts only when its flag is
// set (meGetOpCodeRuntime 821DCEB8, avatarCalloutExecRumble 821DFB38). Its size is not pinned.
struct dbOpCodeRunTime_s {
  uint32_t flags;  // kRunTime*
  mlVec wp;        // kRunTimeHasWp
  mlRot_s pyr;     // kRunTimeHasPYR
  uint8_t unknown_1C[0x10];
  float scale;        // kRunTimeHasScale
  uint32_t pad;       // kRunTimeHasPad: the pad a rumble plays on
  Ptr<void> userData;  // kRunTimeHasUserData: an address (an emitter's volume data)
};

// dbOpCodeRunTime_s.flags.
inline constexpr uint32_t kRunTimeHasWp = 0x1;
inline constexpr uint32_t kRunTimeHasPYR = 0x4;
inline constexpr uint32_t kRunTimeHasUserData = 0x8;
inline constexpr uint32_t kRunTimeHasScale = 0x40;
inline constexpr uint32_t kRunTimeHasPad = 0x80;

// avatarEmitterUnit_s: an effect an avatar carries (avatarEmitter_meInsertUnitJoint 821E1CC8 allocates 80 bytes on the
// guest; avatarEmitterUnit_Serialise 821E2210). The beta's 128 byte aid is 8 bytes here.
struct avatarEmitterUnit_s {
  ds::dsLinkedListNode_s listNode;  // in the avatar's insert list until created, then its active list
  int32_t emitterRef;               // the scene effect's handle: table << 8 | slot, -1 for none
  int16_t jointRef;                 // the locator's reference, -1 for none
  uint8_t unknown_0E[2];
  Ptr<const db::dbLocatorUnit_s> locator;
  uint32_t volMask;   // the volume it plays in
  uint16_t uniqueId;  // from avatarEmitter_s.uniqueId
  uint8_t unknown_1A[2];
  uint32_t type;   // kEmitterUnit*
  uint32_t flags;  // kEmitterFlag*
  uint8_t unknown_24[4];
  alignas(8) uint8_t aid[kAidSize];
  uint8_t hasWp;   // runtime: wp is set
  uint8_t hasPyr;  // runtime: pyr is set
  uint8_t unknown_32[2];
  mlVec wp;        // runtime
  mlRot_s pyr;     // runtime
  float scale;     // runtime
};

// avatarEmitterUnit_s.type.
inline constexpr uint32_t kEmitterUnitJoint = 0;
inline constexpr uint32_t kEmitterUnitLocator = 1;
inline constexpr uint32_t kEmitterUnitVolume = 2;

// avatarEmitterUnit_s.flags.
inline constexpr uint32_t kEmitterFlagFollowPosition = 0x1;
inline constexpr uint32_t kEmitterFlagFollowRotation = 0x2;
inline constexpr uint32_t kEmitterFlagOneShot = 0x8;
inline constexpr uint32_t kEmitterFlagScaleBySize = 0x10;

// The structures of the module's parts, each added by the files that use it.

// Part: anim, expression, skeleton, look at.

// The message the avatar's mixer callbacks send it for an animation event (objMsg_e 11, meHandleAnimationEvent
// 821DEC78; 12 for an event flushed with its stream, which has no phase): the stream's cycle, the stream's id, the
// event and the phase (kAnimEventPhase*). Name proposed.
struct avatarAnimEventMsg_s {
  obj::objMsg_s head;
  float cycle;
  uint32_t id;
  Ptr<const anim::animEvent_Common_Structure_s> event;
  uint32_t phase;
};

// avatarAnimEventMsg_s.phase.
inline constexpr uint32_t kAnimEventPhaseStart = 0;
inline constexpr uint32_t kAnimEventPhaseEnd = 1;
inline constexpr uint32_t kAnimEventPhaseRunning = 2;

// The events of an avatar's event tables as avatarAnimEventHandler 821DC440 reads them: the records of the anim events
// asset (game/anim/anim_event_types.h), each read through its type's structure.
using avatarAnimEventHead_s = anim::animEventUnit_s;
using avatarAnimEventModelMask_s = anim::animEvent_DisableVolume_Structure_s;  // 4: a mask cleared while it runs
using avatarAnimEventEffect_s = anim::animEvent_FxNextGen_CreateEmitter_Structure_s;  // 12, 17, 38, 39: an effect
using avatarAnimEventCamShake_s = anim::animEvent_InsertCameraShake_Structure_s;  // 22
using avatarAnimEventSound_s = anim::animEvent_PlayCue_Structure_s;  // 28 to 33 (31 its channel only), 47, 48
using avatarAnimEventRumble_s = anim::animEvent_InsertRumble_Structure_s;  // 41
using avatarAnimEventCallout_s = anim::animEvent_TriggerCallout_Structure_s;  // 62

// Event 37 (animEvent_InsertMotionBlur, which no retail event table holds): the blink (the fx blur timer reset on its
// start) and a switch held while it runs.
struct avatarAnimEventSwitchBlink_s {
  avatarAnimEventHead_s head;
  uint8_t unknown_10[4];
  int32_t hasSwitch;
  uint8_t switchIndex;
  uint8_t switchState;
};

// The user data an effect event's op codes get (the static at 0x82C3AEE8): the event's kind (0, 1 for event 17, 2
// for event 39), the avatar and the event's id. Name proposed.
struct avatarAnimEffectUserData_s {
  uint32_t kind;
  Ptr<avatarInst_s> avatar;
  union {
    uint32_t id;
    uint16_t idHalf;  // kind 1 writes only this half word
  };
};

// avatarExpressionDatabase_s: one pair of an expression database asset: a morph target (blend shape) and its weight.
struct avatarExpressionDatabase_s {
  int32_t blendShapeId;  // an index of the morph target names (avatar_expression.cpp)
  float value;
};

// An expression database asset (aid_expression_pinata_database_<name>), the data assetManOpen gives for it: its pairs
// in order. Built by the expression loader (assets/loaders/expression.cpp) from content/expression/<name>.json,
// written by the installer's expression converter (docs/native_install.md 10.4): the json's "values", each blendShapeId
// and value. On the console the asset was the pairs themselves, counted by its size.
struct avatarExpressionDatabaseAsset_s {
  std::vector<avatarExpressionDatabase_s> values;
};

// avatarExpressionRuntime_s: the blend of one morph target the avatar's expressions use.
struct avatarExpressionRuntime_s {
  int32_t morphTarget;
  float weight;
  float wanted;  // the weight the active expressions ask for this tick
  float speed;   // the most the weight moves a second
};

static_assert(offsetof(avatarAnimEventSwitchBlink_s, switchState) == 25);
static_assert(sizeof(avatarExpressionDatabase_s) == 8 && sizeof(avatarExpressionRuntime_s) == 16);
#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(avatarAnimEventMsg_s) == 20 && sizeof(avatarAnimEffectUserData_s) == 12);
#endif

// Part: model, locators, membranes, draw.

// A pose joint that carries a fixed membrane joint, and its weight (8 bytes on the guest).
struct avatarModelMembraneInfluence_s {
  uint16_t joint;
  uint8_t unknown_02[2];
  float weight;
};

// A membrane joint held to (or pulled toward) a point of the model (32 bytes on the guest; names proposed).
struct avatarModelMembraneFixedJoint_s {
  uint32_t index;        // the spring system joint it drives
  mlVec pos;             // its rest position in model space
  float stiffness;       // how hard it pulls a free joint there
  float maxDistance;     // how far the joint may stray, in model scale x units
  int32_t influenceCount;
  Ptr<avatarModelMembraneInfluence_s> influences;  // the pose joints that carry it, none for an unskinned one
};

// avatarModelMembraneUnit_s: one membrane of the model, a verlet skin (avatarModelMembraneUnit_Serialise 821E95C8
// gives it 112 bytes on the guest).
struct avatarModelMembraneUnit_s {
  int32_t type;  // kMembraneType*
  int32_t isEnabled;
  ml::mlInfSprSystem_s system;
  mlVec aabbMin;  // object space
  mlVec aabbMax;
  Ptr<ml::mlInfSprJoint_s> jointBuffer;
  Ptr<ml::mlInfSprConstraint_s> constraintBuffer;
  Ptr<mlVec> triangleNormalList;
  Ptr<mlVec> vertexNormalList;
  Ptr<avatarModelMembraneFixedJoint_s> fixedJointList;  // the fixed joints, then their influences
  int32_t fixedJointCount;
  uint32_t fixedJointListSize;  // the list's bytes as the guest lays it out (the size its save block takes)
  mlVec appliedForce;           // the point a reaching membrane reaches for
  Ptr<uint8_t> blockAllocation;  // the one allocation behind the buffers
};

// avatarModelMembraneUnit_s.type: the falling types are 0, 2 and 4; a reaching membrane follows its applied force and
// starts disabled; a scaled only membrane's skinned joints take the model scale as their basis.
inline constexpr int32_t kMembraneTypeHanging = 2;
inline constexpr int32_t kMembraneTypeScaledOnly = 3;
inline constexpr int32_t kMembraneTypeReaching = 4;
inline constexpr int32_t kMembraneTypeCount = 5;

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(avatarModelMembraneInfluence_s) == 8 && sizeof(avatarModelMembraneFixedJoint_s) == 32 && sizeof(avatarModelMembraneUnit_s) == 112);
static_assert(offsetof(avatarModelMembraneUnit_s, aabbMin) == 44 && offsetof(avatarModelMembraneUnit_s, fixedJointList) == 84 && offsetof(avatarModelMembraneUnit_s, appliedForce) == 96);
#endif

// Part: volumes, hits, deflection, extent, partition, path object.

// avatarVolumeUnit_s: a volume record of a model asset (the model's runtime +52, dbVolume_s, holds a count and a cull
// radius, then the records), as the avatar code reads them: records follow each other by their own size, the last one
// of size 0. A native loader fills them from the installed model in this layout.
struct avatarVolumeUnit_s {
  uint8_t type;          // 0 a sphere, 1 a cylinder
  uint8_t size;          // the bytes to the next record, 0 for the last
  int16_t switchId;      // the model switch the volume belongs to, -1 for any
  uint32_t surfaceMask;  // SurfaceMask_e
  int16_t joint;         // -1 for none
  uint16_t surfaceFlags;
  uint8_t surfaceType;   // SurfaceType_e
  uint8_t unknown_0D[3];
};

// A sphere volume record: the record, its radius and centre.
struct avatarVolumeUnitSphere_s {
  avatarVolumeUnit_s unit;
  float radius;
  mlVec centre;
};

// avatarVolumeUnit_s.type, and the surface of a pinata's body spheres.
inline constexpr uint8_t kVolumeUnitSphere = 0;
inline constexpr uint8_t kVolumeUnitCylinder = 1;
inline constexpr uint32_t kSurfaceMaskBodySphere = 0x4;

// avatarVolumePole_s: a sphere volume placed in the world (16 bytes of the avatar's volume data): its centre and radius,
// which a deflect test also takes as its half height.
struct avatarVolumePole_s {
  mlVec centre;
  float radius;
};

// avatarVolumeBox_s: the box the merged body spheres of a pinata make, placed in the world (60 bytes of the volume
// data): its centre, its half extents along its three unit axes.
struct avatarVolumeBox_s {
  mlVec centre;
  mlVec extents;
  mlVec xAxis;
  mlVec yAxis;
  mlVec zAxis;
};

// An entry of avatarVolume_s.volumeList (20 bytes on the guest; name proposed): a volume the hit and deflect tests use,
// and the record it was made from.
struct avatarVolumeListUnit_s {
  uint8_t type;          // kVolumeListPole or kVolumeListBox
  uint8_t surfaceType;   // the record's
  int16_t switchId;      // the record's (a hit result's label)
  uint32_t surfaceMask;  // the record's
  uint16_t surfaceFlags; // the record's
  uint8_t unknown_0A[2];
  Ptr<const avatarVolumeUnit_s> unit;  // the record (a pole's)
  Ptr<void> data;                      // its avatarVolumePole_s or avatarVolumeBox_s in the volume data
};

// avatarVolumeListUnit_s.type.
inline constexpr uint8_t kVolumeListPole = 0;
inline constexpr uint8_t kVolumeListBox = 1;

// Message 19 (objMsg_e, name proposed): the avatar pushed another off, sent to itself by _avatarDeflectTest.
struct avatarMsgDeflected_s {
  obj::objMsg_s msg;
  Ptr<avatarInst_s> other;  // the avatar it pushed
  mlVec push;
  mlVec normal;     // the deflect hit's normal
  uint16_t id;      // the last volume's switch id
  uint8_t unknown_22[2];
  uint32_t answer;  // set by a handler that refuses the push
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(avatarVolumeUnit_s) == 0x10 && sizeof(avatarVolumeUnitSphere_s) == 0x20 && sizeof(avatarVolumePole_s) == 0x10 && sizeof(avatarVolumeBox_s) == 0x3C);
static_assert(sizeof(avatarVolumeListUnit_s) == 0x14 && sizeof(avatarMsgDeflected_s) == 0x28 && offsetof(avatarMsgDeflected_s, id) == 0x20);
#endif

// Part: net sync, attach.

// Part: emitters, callouts, sounds, vertex path.

// What a volume emitter unit's effect is given as its op code runtime's user data (the guest's static at 0x82C3AEE8;
// name proposed).
struct avatarEmitterVolumeData_s {
  uint32_t unknown_00;  // always 0
  Ptr<avatarInst_s> avatar;
  uint32_t volMask;
};

// avatarVertexPathBranch_s: a runtime branch of the vertex path (avatarVertexPathBranch_Serialise 821ED920 gives it
// 40 bytes on the guest; the names are the ones it saves the fields under, proposed for the first three).
struct avatarVertexPathBranch_s {
  int32_t mayaPathId;   // the record's path's (db::dbVertexPathInfo_s)
  int32_t type;         // the record's path's pathType (db::dbVertexPathType_e); some types take one occupant
  uint32_t pathSize;    // the record's path's (db::dbVertexPathSize_e)
  int32_t isDisabled;
  int32_t allowNewOccupants;
  int32_t maxFreeCount;
  int32_t freeCount;
  Ptr<ds::dsList_s> occupiedList;  // of Ptr<avatarInst_s>, the actors on it
  uint32_t id;                     // the record's path's numPerchPoints (the PDB names it so here too)
  int32_t currentDirection;        // kVertexPathDirection*
};

// avatarVertexPathBranch_s.currentDirection: the two ways along the branch, two more that count as forward, and
// either.
inline constexpr int32_t kVertexPathDirectionForward = 0;
inline constexpr int32_t kVertexPathDirectionBackward = 1;
inline constexpr int32_t kVertexPathDirectionForwardA = 3;
inline constexpr int32_t kVertexPathDirectionForwardB = 4;
inline constexpr int32_t kVertexPathDirectionAny = 5;

// avatarVertexPathNode_s: the world state of a node of the vertex path, rebuilt once a tick
// (avatarVertexPathGetNodePosPtr, 28 bytes on the guest).
struct avatarVertexPathNode_s {
  mlVec position;
  mlVec direction;
  int32_t tick;  // the matrix tick it was built on, -1 before the first
};

// avatarVertexPathPerch_s: a perch of the vertex path (a block of avatarVertexPath_s.perchList, 24 bytes on the guest;
// avatarVertexPathPerch_Serialise 821EE448 names the last two).
struct avatarVertexPathPerch_s {
  Ptr<const db::dbLocatorUnit_s> locator;  // the locator unit it sits at; its position at the unit's +16, +32, +48
  int32_t node;                            // the data node nearest it, -1 for none
  uint32_t kind;
  uint32_t value;
  int32_t isDisabled;
  Ptr<avatarInst_s> occupiedBy;
};

// A visit of an actor to a vertex path (a block of the actor body's dsList2_s at +2332 of the body; name proposed).
struct avatarVertexPathVisit_s {
  Ptr<avatarInst_s> avatar;  // the vertex path avatar
  int32_t node;              // the data node it is at, -1 for none
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(avatarEmitterVolumeData_s) == 12 && sizeof(avatarVertexPathBranch_s) == 40 && sizeof(avatarVertexPathNode_s) == 28 && sizeof(avatarVertexPathPerch_s) == 24 && sizeof(avatarVertexPathVisit_s) == 8);
#endif

// Part: instance, class, messages, tick, transform.

// avatarThreadState_s: what the graphics thread is given of an avatar each frame (_avatarThreadStateCapture 821ECF08;
// _avatarThreadStateSize 821ECFD8 gives 124 bytes on the guest). Names proposed.
struct avatarThreadState_s {
  Ptr<const avatarInst_s> avatar;
  mlMtx44 basis;
  mlVec position;
  mlRot_s rotation;
  mlVec scale;
  ml::mlColour_s colour;
  int32_t useOpaqueDithering;
  float secs;
  float proximitySphereRadius;
  uint32_t modelWord;  // the model's scene graph disableDesaturation (glModel_s +592), 0 without a model
};

// The messages (objMsg_e) the avatar class answers, as _avatarMessageHandler 821E6DE0 reads them (names proposed).
// Every one starts with the obj module's header.

// 6 (the scene asked for) and 44 (inserted into a scene).
struct avatarMsgScene_s {
  obj::objMsg_s msg;
  Ptr<app::appScene_s> scene;
};

// 16: an animation started on a stream of the avatar's mixer, with the parameters' own animation (their +0x28) or else
// the aid.
struct avatarMsgStartStream_s {
  obj::objMsg_s msg;
  uint32_t stream;
  anim::animMixerStreamParams_s params;
  alignas(8) uint8_t aid[kAidSize];
};

// 17 (set the position) and 18 (set the rotation).
struct avatarMsgPosition_s {
  obj::objMsg_s msg;
  mlVec position;
};

struct avatarMsgRotation_s {
  obj::objMsg_s msg;
  mlRot_s rotation;
};

// 40: back to the physical world with these masks.
struct avatarMsgMasks_s {
  obj::objMsg_s msg;
  uint32_t hitMask;
  uint32_t surfaceMask;
};

// 42: the animated cylinder asked for, written to `cylinder` and answered with 1.
struct avatarMsgGetCylinder_s {
  obj::objMsg_s msg;
  uint32_t answered;
  Ptr<prim::PrimCylinder_s> cylinder;
};

// 48: the package aid an avatar is asked for, answered at +8.
struct avatarMsgBundleAid_s {
  obj::objMsg_s msg;
  uint8_t unknown_04[4];
  alignas(8) uint8_t aid[kAidSize];
};

// 159 (the vertex paths moved from one avatar to another) and 160 (an avatar leaves the scene).
struct avatarMsgAvatars_s {
  obj::objMsg_s msg;
  Ptr<avatarInst_s> avatar;
  Ptr<avatarInst_s> other;
};

// 162 (an A* node removed), 172 (a look at removed), 175 (a path object removed) and 179 (a sound unit to follow the
// avatar): one value or one thing.
struct avatarMsgNode_s {
  obj::objMsg_s msg;
  uint32_t node;
};

struct avatarMsgPointer_s {
  obj::objMsg_s msg;
  Ptr<void> pointer;
};

// A message the handler builds on its frame (37 and 48 to itself, 21 to another avatar): room for the largest, which
// objMsgInit clears to its id's size.
union avatarMsgBuffer_u {
  obj::objMsg_s msg;
  avatarMsgBundleAid_s bundleAid;
  avatarMsgDeflected_s deflected;
  uint8_t bytes[0x80];
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(avatarThreadState_s) == 124 && offsetof(avatarThreadState_s, colour) == 104 && offsetof(avatarThreadState_s, modelWord) == 120);
static_assert(offsetof(avatarMsgStartStream_s, params) == 8 && offsetof(avatarMsgStartStream_s, aid) == 64 && offsetof(avatarMsgBundleAid_s, aid) == 8 && offsetof(avatarMsgGetCylinder_s, cylinder) == 8);
#endif

#if DETIP_NATIVE_POINTER_BITS == 32
// The guest's sizes and offsets.
static_assert(sizeof(avatarAttach_s) == 0x90 && sizeof(avatarAnim_s) == 0x4C && sizeof(avatarCallout_s) == 0x18 && sizeof(avatarDeflect_s) == 0x18);
static_assert(sizeof(avatarDrawCamera_s) == 0xC && sizeof(avatarDraw_s) == 0x4C && sizeof(avatarEmitter_s) == 0x14 && sizeof(avatarExtent_s) == 0x44);
static_assert(sizeof(avatarModel_s) == 0x40 && sizeof(avatarMtx_s) == 0x88 && sizeof(avatarPartition_s) == 0x74 && sizeof(avatarSfx_s) == 0x340);
static_assert(sizeof(scene::sceneSfxUnit_s) == 0x54 && sizeof(avatarSfxChannel_s) == 0x5C && sizeof(avatarVolume_s) == 0x40 && sizeof(avatarSkeleton_s) == 0x130);
static_assert(sizeof(avatarVertexPath_s) == 0x14 && sizeof(avatarExpression_s) == 0x94 && sizeof(avatarEmitterUnit_s) == 0x50 && sizeof(avatarFunc_s) == 0xC0);
static_assert(sizeof(avatarParams_s) == 0x1C8 && offsetof(avatarParams_s, modelAid) == 0xD8 && offsetof(avatarParams_s, markerUniqueId) == 0x118 && offsetof(avatarParams_s, netSyncType) == 0x124);
static_assert(offsetof(avatarInst_s, position) == 0x68 && offsetof(avatarInst_s, _timer) == 0x7C && offsetof(avatarInst_s, _pinata) == 0x84 && offsetof(avatarInst_s, rotation) == 0x94);
static_assert(offsetof(avatarInst_s, threadRef) == 0xE0 && offsetof(avatarInst_s, isMonitored) == 0xEC && offsetof(avatarInst_s, scene) == 0xF8 && offsetof(avatarInst_s, _anim) == 0x108);
static_assert(offsetof(avatarInst_s, _callout) == 0x158 && offsetof(avatarInst_s, _deflect) == 0x170 && offsetof(avatarInst_s, _draw) == 0x188 && offsetof(avatarInst_s, _emitter) == 0x1D4);
static_assert(offsetof(avatarInst_s, _extent) == 0x1E8 && offsetof(avatarInst_s, _fx) == 0x22C && offsetof(avatarInst_s, _hit) == 0x234 && offsetof(avatarInst_s, _lookat) == 0x23C);
static_assert(offsetof(avatarInst_s, _marker) == 0x244 && offsetof(avatarInst_s, _model) == 0x248 && offsetof(avatarInst_s, _mtx) == 0x288 && offsetof(avatarInst_s, _netsync) == 0x310);
static_assert(offsetof(avatarInst_s, _partition) == 0x318 && offsetof(avatarInst_s, _pathObject) == 0x38C && offsetof(avatarInst_s, _shadow) == 0x394 && offsetof(avatarInst_s, _sfx) == 0x398);
static_assert(offsetof(avatarInst_s, _target) == 0x6D8 && offsetof(avatarInst_s, _volume) == 0x6E0 && offsetof(avatarInst_s, wasRemovedFromVisibleLists) == 0x720 && offsetof(avatarInst_s, _skeleton) == 0x728);
static_assert(offsetof(avatarInst_s, _handle) == 0x858 && offsetof(avatarInst_s, _vertexPath) == 0x85C && offsetof(avatarInst_s, _threadStateContainer) == 0x870 && offsetof(avatarInst_s, _expression) == 0x874);
static_assert(offsetof(avatarInst_s, _lifetime) == 0x908 && offsetof(avatarInst_s, avatarListNode) == 0x910 && offsetof(avatarInst_s, netsyncUpdateListNode) == 0x930 && offsetof(avatarInst_s, tickTreeNode) == 0x938);
static_assert(offsetof(avatarInst_s, loadedBundleUsingAid) == 0x948 && offsetof(avatarInst_s, rootEntityAid) == 0x950 && offsetof(avatarInst_s, createdFromMarker) == 0x958 && sizeof(avatarInst_s) == 0x960);
#endif

}  // namespace detip::native::avatar
