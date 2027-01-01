#pragma once

// cursor camera, native (stage 2): the functions of cursor_camera.cpp (the camera half of stage 1
// game/cursor/cursor_camera.cpp; its area rasterizer is cursor_area_raster.cpp), and the accessors other modules reach
// the camera's fields through.

#include <cstdint>

#include "game/cursor/cursor_camera_types.h"
#include "ml/ml_types.h"

namespace detip::native::cursor {

void meLoadCameraLimits(cursorCamera_s* camera, const cursorCameraParamsRecord_s* params);
uint32_t cursorCameraFollowCursor(cursorMain_s* follow, uint32_t zoomed);
void cursorCameraWatchTargetWithDamping(cursorCamera_s* camera);
void cursorCameraSetTargetInfo(cursorCamera_s* camera, const float* pitch, const float* distance, const float* height, const float* yaw, uint32_t snap);
void meCreatePinataCameraWithTarget(cursorCamera_s* camera, const cursorCameraParamsRecord_s* params);
void cursorCameraConvertStickToCameraRelative(cursorInst_s* cursor, cursorCamera_s* camera, ml::mlVec2* move);
uint32_t cursorCameraResetDefaultCamera(cursorCamera_s* camera, uint32_t a, uint32_t b);

// Native only: the camera's fields as other modules' pending headers name them (each module's own spelling kept, so
// the distance and height have a value form and a pointer form). The view distance and height are the camera avatar's
// pincam body's fields the camera writes beside its own (+1700 and +1696 of the body).
avatar::avatarInst_s* cursorCameraGetAvatar(const cursorCamera_s* camera);
cursorInst_s* cursorCameraGetCursor(const cursorCamera_s* camera);
int32_t cursorCameraGetMode(const cursorCamera_s* camera);
float cursorCameraGetDistance(const cursorCamera_s* camera);
float cursorCameraGetHeight(const cursorCamera_s* camera);
float cursorCameraGetYaw(const cursorCamera_s* camera);
float cursorCameraGetPitch(const cursorCamera_s* camera);
float cursorCameraGetZoom(const cursorCamera_s* camera);
float cursorCameraGetDistanceDefault(const cursorCamera_s* camera);
float cursorCameraGetHeightDefault(const cursorCamera_s* camera);
float* cursorCameraGetDistance(cursorCamera_s* camera);
float* cursorCameraGetHeight(cursorCamera_s* camera);
float* cursorCameraGetDistanceTarget(cursorCamera_s* camera);
float* cursorCameraGetDistanceRest(cursorCamera_s* camera);
float* cursorCameraGetHeightRest(cursorCamera_s* camera);
float* cursorCameraGetHeightTarget(cursorCamera_s* camera);
float* cursorCameraGetHeightSaved(cursorCamera_s* camera);
float* cursorCameraGetViewDistance(cursorCamera_s* camera);
float* cursorCameraGetViewHeight(cursorCamera_s* camera);

}  // namespace detip::native::cursor
