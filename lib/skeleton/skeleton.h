#pragma once

// skeleton, native: the functions of the R1Engine skeleton library that have native versions, by the source file they
// mirror. Each is marked with its guest symbol where it is defined.

#include <cstdint>

#include "lib/skeleton/skeleton_types.h"
#include "ml/ml_types.h"

namespace detip::native::skeleton {

// blend.cpp
void skeletonGetJointPtr(const skeleton* skel, uint32_t index, const skeletonJoint** out);
void SetExtraChannelBlendData(const skeleton* skel1, const skeleton* skel2, const skeleton* output, ExtraChannelBlendData* channelData);
void BlendAnimatedInfo(const skeleton* skel1, const skeleton* skel2, const skeleton* result);
void BlendExtraChannels(const skeleton* skel1, const skeleton* skel2, float blendValue1, float blendValue2, const skeleton* result);
void OverlayExtraChannels(const skeleton* skel, const skeleton* overlay, float blendValue, const skeleton* result);
void QuatBlendBuffers(const skeleton* skel1, const skeleton* skel2, float blendValue, const skeleton* result);
void QuatConcatBuffers(const skeleton* skel1, const skeleton* skel2, float blendValue, const skeleton* result);
void QuatOverlayAnimatedBuffers(const skeleton* skel, const skeleton* overlay, float blendValue, const skeleton* result);
void skeletonBlend(const skeleton* first, const skeletonMoveData* firstMove, const skeleton* second, const skeletonMoveData* secondMove, float blendValue, const skeleton* result, skeletonMoveData* resultMove);
void skeletonBlendConcat(const skeleton* first, const skeletonMoveData* firstMove, const skeleton* second, const skeletonMoveData* secondMove, float blendValue, const skeleton* result, skeletonMoveData* resultMove);
void skeletonBlendOverlayAnimated(const skeleton* skel, const skeleton* overlay, const skeleton* result, float blendValue);

// customchannel.cpp
uint16_t skeletonGetNumCustomChannels(const skeleton* skel);
void skeletonSetNumCustomChannels(skeleton* skel, uint16_t count);
uint32_t skeletonGetCustomChannelValue(const skeleton* skel, uint32_t channel, float* value);

// deltamatrix.cpp
void skeletonGetDeltaMatrixPtr(const skeleton* skel, uint32_t joint, ml::mlMtx44** out);
uint32_t skeletonHasDeltaMatrixBuffer(const skeleton* skel);

// lod.cpp
void skeletonSetLODTableBuffer(skeleton* skel, const uint16_t* table);
uint16_t skeletonGetLODByJoint(const skeleton* skel);
void skeletonSetLOD(skeleton* skel, uint32_t level);
void skeletonComputeLODMask(skeleton* skel);
uint32_t skeletonJointInCurrentLOD(const skeleton* skel, uint16_t joint);
uint16_t skeletonGetLODNumLevels(const skeleton* skel);

// mask.cpp
uint32_t skeletonIsJointMasked(const skeleton* skel, uint32_t joint);

// matrix.cpp
void skeletonSetMatrixBuffer(skeleton* skel, ml::mlMtx44* buffer);
void skeletonSetJointsParentScaleCompensate(skeleton* skel, const uint8_t* bits);
void skeletonSetJointCallbacks(skeleton* skel, const skeletonJointCallbackHandle* callbacks, void* data, const uint16_t* jointIndices);
void skeletonClearJointCallbacks(skeleton* skel);
void ParentScaleCompensate(float psx, float psy, float psz, ml::mlMtx44* scratchMtx);
void SetBlendShapeValues(const skeleton* skel);
void BuildMatricesFromJoints(skeleton* skel, uint32_t buildMode);
void BuildMatricesFromJointsVMX(skeleton* skel, uint32_t buildMode);
void BuildMatricesFromJointsVMXPostCallback(skeleton* skel, uint32_t buildMode);
void skeletonBuildMatrices(skeleton* skel);
void skeletonSubtractPivots(const skeleton* skel);

// movedata.cpp
void skeletonSetMoveMask(skeleton* skel, uint16_t mask);
void skeletonGetMoveDataRelativeBuffer(skeleton* skel, skeletonMoveData** out);
void skeletonGetMoveDataAbsoluteBuffer(skeleton* skel, skeletonMoveData** out);
void skeletonGetMoveDataTranslationRelative(const skeleton* skel, float* x, float* y, float* z);
void skeletonGetMoveDataTranslationAbsolute(const skeleton* skel, float* x, float* y, float* z);
void skeletonGetMoveDataRotationAbsolute(const skeleton* skel, float* x, float* y, float* z);
void skeletonBlendMoveData(const skeletonMoveData* firstMove, const skeletonMoveData* secondMove, float blendValue, skeletonMoveData* resultMove);
void skeletonBlendConcatMoveData(const skeletonMoveData* firstMove, const skeletonMoveData* secondMove, float blendValue, skeletonMoveData* resultMove);
void skeletonInitMoveData(skeleton* skel, uint8_t isQuat);

// skeleton.cpp
void skeletonGetJointRecordQuat(const skeleton* skel, uint16_t joint, float** out);
void skeletonSetPoseBuffer(skeleton* skel, float* buffer);
void skeletonGetPoseBuffer(const skeleton* skel, float** out);
uint32_t skeletonGetPoseBufferSize(const skeleton* skel);
void skeletonGetPoseAnimatedBuffer(const skeleton* skel, uint8_t** out);
void skeletonGetExtraAnimatedBuffer(const skeleton* skel, uint8_t** out);
void skeletonGetExtraChannelBuffer(const skeleton* skel, float** out);
void skeletonSetBlendShapeBuffer(skeleton* skel, Ptr<float>* buffer);
uint16_t skeletonGetNumBlendShapes(const skeleton* skel);
void skeletonSetNumBlendShapes(skeleton* skel, uint16_t count);
void skeletonMirror(skeleton* skel);
uint16_t skeletonGetNumJoints(const skeleton* skel);
void skeletonSetNumJoints(skeleton* skel, uint16_t count);
uint16_t skeletonGetParentIndex(const skeleton* skel, uint32_t joint);
void skeletonInitSkeleton(skeleton* skel, const poseBase* pose);
void skeletonGetNumLODJointsAndMask(skeleton* skel, uint16_t* numJoints, uint8_t** mask);

// texanim.cpp
uint16_t skeletonGetNumTexanimDrivers(const skeleton* skel);
void skeletonSetNumTexanimDrivers(skeleton* skel, uint16_t count);

}  // namespace detip::native::skeleton
