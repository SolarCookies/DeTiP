#pragma once

// anim, native: the functions of the R1Engine animation library that have native versions, by the source file they
// mirror. Each is marked with its guest symbol where it is defined.

#include <cstdint>

#include "lib/anim/anim_types.h"
#include "ml/ml_types.h"

namespace detip::native::anim {

// anim.cpp
void animSetSkeleton(animState* anim, skeleton::skeleton* skel);
void animUpdateState(animState* anim, float elapsedTime);
void animSetWorkSpaceBuffer(animState* anim, uint8_t* buffer);
void animSetPlayMode(animState* anim, uint32_t mode);
uint32_t animGetPlayMode(const animState* anim);
void animSetPlayDirection(animState* anim, uint32_t direction);
uint32_t animGetPlayDirection(const animState* anim);
void animSetInterpMethod(animState* anim, uint32_t method);
void animSetPosition(animState* anim, float position);
float animGetPosition(const animState* anim);
int32_t animGetPlayCount(const animState* anim);
float animGetLength(const animState* anim);
uint16_t animGetNumFrames(const animState* anim);
uint16_t animGetNumJoints(const animState* anim);
uint32_t animGetMirrorMode(const animState* anim);
void animGetMoveDataRelativeBuffer(const animState* anim, skeleton::skeletonMoveData** buffer);
void animGetMoveDataAbsoluteBuffer(const animState* anim, skeleton::skeletonMoveData** buffer);
void animSetOutputBuffer(const animState* anim, float* buffer);
void animGetOutputBuffer(const animState* anim, float** buffer);
uint32_t animGetOutputBufferSize(const animState* anim);
void animSetMatrixBuffer(const animState* anim, ml::mlMtx44* buffer);
void animSetBlendShapeBuffer(const animState* anim, Ptr<float>* buffer);
void animSetJointCallbacks(const animState* anim, const skeleton::skeletonJointCallbackHandle* jointCallbacks, void* animCallbackDataArray, const uint16_t* jointIndices);
void animClearJointCallbacks(const animState* anim);
void animInitState(animState* anim, const animBase* asset);
void animSetSpeed(animState* anim, float speed);
void animSetSpeedAsDuration(animState* anim, float duration);
float animGetSpeedAsDuration(const animState* anim);

// asset.cpp
uint32_t animInitCallback(const char* name, animBase* asset);

// blend.cpp
void animBlend(const animState* first, const skeleton::skeletonMoveData* firstMove, const animState* second, const skeleton::skeletonMoveData* secondMove, float blendValue, const animState* result, skeleton::skeletonMoveData* resultMove);
void animBlendConcat(const animState* first, const skeleton::skeletonMoveData* firstMove, const animState* second, const skeleton::skeletonMoveData* secondMove, float blendValue, const animState* result, skeleton::skeletonMoveData* resultMove);
void animBlendOverlayAnimated(const animState* anim, const animState* overlay, const animState* result, float blendValue);

// blendshape.cpp
uint16_t animGetNumBlendShapes(const animState* anim);
uint32_t animGetBlendShapeNameAtIndex(const animState* anim, uint32_t index, const char** name);
uint32_t animIsBlendShapePresent(const animState* anim, const char* name);

// customchannel.cpp
uint32_t animGetCustomChannelValue(const animState* anim, uint32_t index, float* value);
uint16_t animGetNumCustomChannels(const animState* anim);
uint32_t animGetCustomChannelNames(const animState* anim, const char** names);

// bitstream.cpp (with the plain bitstream codecs' workspace layout, 82929178, native only)
void animQuatBitstreamDecompressor(const animState* anim, float interpPosition, const void* data, float* outputBuffer, uint8_t* animatedBuffer, const uint32_t* frames, const uint8_t* lodMask, uint16_t numChannelsToDecompress, uint16_t numComponentsPerChannel, uint8_t* workSpace);
void animBitstreamDecompressor(const animState* anim, float interpPosition, const void* data, float* outputBuffer, uint8_t* animatedBuffer, const uint32_t* frames, const uint8_t* lodMask, uint16_t numChannelsToDecompress, uint16_t numComponentsPerChannel, uint8_t* workSpace);
void animBitstreamInitPlainBuffer(uint8_t* buffer, const timeVaryingData* tvd);

// vkf.cpp (with the variable key frame codecs' workspace size and layout, 82928440 and 82928458, native only)
void animVariableKeysDecompressor(const animState* anim, float interpPosition, const void* data, float* outputBuffer, uint8_t* animatedBuffer, const uint32_t* frames, const uint8_t* lodMask, uint16_t numChannelsToDecompress, uint16_t numComponentsPerChannel, uint8_t* workSpacePtr);
void animQuatVariableKeysDecompressor(const animState* anim, float interpPosition, const void* data, float* outputBuffer, uint8_t* animatedBuffer, const uint32_t* frames, const uint8_t* lodMask, uint16_t numChannelsToDecompress, uint16_t numComponentsPerChannel, uint8_t* workSpacePtr);
uint32_t animVariableKeysGetWorkspaceSize(const timeVaryingData* tvd);
void animVariableKeysInitWorkspace(uint8_t* buffer, const timeVaryingData* tvd);

// decompress.cpp
uint32_t animGetDecompressWorkspaceSize(const timeVaryingData* tvd);
void animInitWorkSpaceBuffer(uint8_t* workspace, const timeVaryingData* tvd);
uint16_t animGetDecompressorIndex(const char* formatName);
void animDecompressStream(const animState* anim, float interpPosition, const timeVaryingData* tvd, float* outputBuffer, uint8_t* animatedBuffer, const uint32_t* frames, const uint8_t* lodMask, uint16_t numChannels, uint16_t numComponents, uint8_t* workSpace);
void animDecompress(const animState* anim);

// symbol.cpp
uint32_t animGetSymbolByType(const animState* anim, uint32_t type, const char* symbolShortName, uint32_t* value);
uint32_t animGetSymbolByIndexByType(const animState* anim, uint32_t type, uint32_t idx, const char** name, uint32_t* value);

// interpolate.cpp
float interpNone(float position, float value0, float value1, float value2, float value3);
void interpQuatNone(ml::mlQuat* outputBuffer);
float interpLinear(float position, float value0, float value1, float value2, float value3);
float interpCatmullrom(float position, float value0, float value1, float value2, float value3);
void interpNullFromQuat(ml::mlQuat* outputBuffer, const ml::mlQuat* secondBuffer, float position, uint32_t jointChannel, uint16_t* outIndex);
void interpFromQuat(ml::mlQuat* outputBuffer, const ml::mlQuat* secondBuffer, float position, uint32_t jointChannel, uint16_t* outIndex);
void interpCalculateInterpolationFrames(const animState* anim, float* interpPosition, uint32_t* frames, int32_t type);

// matrix.cpp
void animBuildMatrices(const animState* anim);

// movedata.cpp
uint16_t animGetNumMoves(const animState* anim);
void animGetMoveDataTranslationBase(const animState* anim, float* transx, float* transy, float* transz);
void animGetMoveDataTranslationRelative(const animState* anim, float* transx, float* transy, float* transz);
void animGetMoveDataTranslationAbsolute(const animState* anim, float* transx, float* transy, float* transz);
void animGetMoveDataRotationAbsolute(const animState* anim, float* rotx, float* roty, float* rotz);
uint8_t animGetMoveDataIsQuat(const animState* anim);
uint32_t GetMoveDataRecordSize(const animState* anim);
void UpdateRelativeRotationMoveData(ml::mlQuat* relativeRot, const ml::mlQuat* thisRotAbs, const ml::mlQuat* prevRotAbs, const ml::mlQuat* moveRange, uint16_t numWrap, uint8_t mirror);
void animInitMoveRange(animState* anim);
void animUpdateMoveData(animState* anim);

// skeleton.cpp
void animGetSkeleton(const animState* anim, skeleton::skeleton** skel);

// uncompressed.cpp
void animUncompressedDecompressor(const animState* anim, float interpPosition, const void* data, float* outputBuffer, uint8_t* animatedBuffer, const uint32_t* frames, const uint8_t* lodMask, uint16_t numChannelsToDecompress, uint16_t numComponentsPerChannel, uint8_t* workSpace);
void animQuatUncompressedNoneVMX(const UncompressedStream* data, float* outputBuffer, const uint32_t* frames, uint16_t numJoints, uint32_t stride);
void animQuatUncompressedLinearVMX(const UncompressedStream* data, float* outputBuffer, const uint32_t* frames, float interpPosition, uint32_t numJoints, uint32_t stride);
void animQuatUncompressedCatmullRomVMX(const UncompressedStream* data, float* outputBuffer, const uint32_t* frames, float interpPosition, uint32_t numJoints, uint32_t stride);
void animQuatUncompressedDecompressor(const animState* anim, float interpPosition, const void* data, float* outputBuffer, uint8_t* animatedBuffer, const uint32_t* frames, const uint8_t* lodMask, uint16_t numChannels, uint16_t numComponents, uint8_t* workSpace);

}  // namespace detip::native::anim
