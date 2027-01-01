#pragma once

// entity body pincam, native: the pincam body class (stage 1 game/entity/entity_body/entity_body_pincam.cpp): its
// table, construction, messages, save and the line of sight fading of what stands between the camera and what it looks
// at. Each function is marked with its guest symbol where it is defined.
//
// The class plugs into the native obj module: entityBodyPincamClassFuncGet fills its function table (the actor body's
// with the pincam's slots over it) on its first call, and is handed to the class table for class 67.

#include <cstdint>

#include "game/entity/entity_pincam_types.h"
#include "game/obj/obj_types.h"
#include "ml/ml_types.h"

namespace detip::native::hit {

struct HitResult_s;

}  // namespace detip::native::hit

namespace detip::native::scene {

struct sceneObjHitWorkspace_s;

}  // namespace detip::native::scene

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::entity {

void entityBodyPincam_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* entityBodyPincamClassFuncGet();
int32_t entityBodyPincam_meInstConstruct(entityBodyPincamInst_s* body, const entityBodyPincamParams_s* params, int32_t fromStream);
void entityBodyPincam_meInstDestruct(entityBodyPincamInst_s* body);
uint32_t entityBodyPincam_meInstMessage(entityBodyPincamInst_s* body, obj::objMsg_s* msg);
void entityBodyPincam_meGetLineOfSightHitPointAgainstNearPlane(const ml::mlVec* camPos, const ml::mlVec* planeNormal, float planeDot, const ml::mlVec* point, ml::mlVec* hitPoint);
void entityBodyPincam_meSetEntryAlpha(lineOfSightEntry_s* entry, float alpha);
void entityBodyPincam_meDoLineOfSightPass(entityBodyPincamInst_s* pincam, scene::sceneObjHitWorkspace_s* hitWorkspace, avatar::avatarInst_s* camera, avatar::avatarInst_s* target, const ml::mlVec* start, const ml::mlVec* end, const ml::mlVec* cross, const ml::mlVec* position, const ml::mlVec* planeNormal, float planeDot);
void entityBodyPincamInstDoBoundingSphereTestOnObject(entityBodyPincamInst_s* pincam, avatar::avatarInst_s* avatar, const hit::HitResult_s* sphere, const ml::mlVec* position, float scale);
void entityBodyPincam_meDoBoundingSphereTest(entityBodyPincamInst_s* pincam, scene::sceneObjHitWorkspace_s* hitWorkspace, avatar::avatarInst_s* camera, avatar::avatarInst_s* target, const ml::mlVec* position);
void entityBodyPincam_meGetTargetLineOfSightPoint(ml::mlVec* out, const ml::mlVec* from, const avatar::avatarInst_s* target, int32_t point);
void entityBodyPincam_meDoLineOfSightTestsOnObject(entityBodyPincamInst_s* pincam, avatar::avatarInst_s* avatar, const hit::HitResult_s* sphere, const ml::mlVec* position, const ml::mlVec* cross, const ml::mlVec* planeNormal, float planeDot);
void entityBodyPincam_meCalculateLineOfSightStuff(entityBodyPincamInst_s* body, const ml::mlVec* position, const ml::mlRot_s* rotation);
int32_t lineOfSightEntry_Serialise(serialise::serialiseStream_s* stream, lineOfSightEntry_s* entry);
int32_t entityBodyPincamInst_Serialise(serialise::serialiseStream_s* stream, entityBodyPincamInst_s* body);

}  // namespace detip::native::entity
