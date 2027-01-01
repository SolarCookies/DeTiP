#pragma once

// cursor_area, native (stage 2): the functions of the area a cursor marks out on the ground (stage 1
// game/cursor/cursor_area.cpp) and of its rasterizer and surface clamp (stage 1 game/cursor/cursor_camera.cpp, where the
// retail link order puts them), so other native modules call them directly. The native versions are in
// cursor_area.cpp and cursor_area_raster.cpp.

#include <cstdint>

#include "game/cursor/cursor_area_types.h"
#include "game/cursor/cursor_types.h"
#include "ml/ml_types.h"

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::diggablesurface {

struct diggablesurfaceInst_s;

}  // namespace detip::native::diggablesurface

namespace detip::native::ds {

struct dsList2_s;

}  // namespace detip::native::ds

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::challenge {

struct challengeRequirementInst_s;  // a player's challenge requirements (stage 1 game/challenge)

// cursor_area.cpp: the challenge requirements' serialiser, which the retail link order puts among the area's functions
// (declared by the player module in this namespace).
int32_t meReqsInst_Serialise(serialise::serialiseStream_s* stream, challengeRequirementInst_s* reqs);

}  // namespace detip::native::challenge

namespace detip::native::cursor {

// cursor_area.cpp
void cursorAreaClear(cursorArea_s* area);
uint32_t cursorAreaPushVertex(cursorArea_s* area, const ml::mlVec* pos, float yaw);
uint32_t cursorAreaPopVertex(cursorArea_s* area);
void cursorAreaRasterizeAndApplyAction(const void* area, app::appScene_s* scene, float value, uint32_t action, const ml::mlVec* pos, const ml::mlRot_s* rot, float scale, uint32_t kind, uint32_t user);
void cursorAreaApplyRemoteAction(const cursorArea_s* area, uint32_t action);
void cursorAreaAvatarRemoved(cursorArea_s* area, avatar::avatarInst_s* avatar);
void cursorAreaUpdateBeams(cursorArea_s* area);
int32_t cursorAreaIsPointInside(const cursorArea_s* area, const ml::mlVec* point);
int32_t cursorAreaCompareX(const void* a, const void* b);
void cursorAreaSetVertex(cursorAreaVertex_s* vertex, const ml::mlVec* pos, float yaw);
uint32_t cursorAreaCreateVertexSpade(cursorArea_s* area, cursorAreaVertex_s* vertex);
void cursorAreaRemoveVertexSpade(cursorAreaVertex_s* vertex);
void cursorAreaGetBounds(const cursorAreaVertex_s* vertices, int32_t count, const ml::mlVec* pos, const ml::mlRot_s* rot, cursorAreaBounds_s* bounds);
float cursorAreaGetSize(cursorArea_s* area, const ml::mlVec* extra, uint32_t* measured);

// cursor_area_raster.cpp
void cursorCameraClampRectToSurface(diggablesurface::diggablesurfaceInst_s* surface, const cursorAreaBounds_s* rect, int32_t border);
void cursorAreaBuildEdges(const cursorAreaVertex_s* vertices, uint32_t count, float scale, const ml::mlVec* pos, const ml::mlRot_s* rot, ds::dsList2_s* edges);
void cursorAreaBrushAtPoint(int32_t action, diggablesurface::diggablesurfaceInst_s* surface, const ml::mlVec* pos, int32_t kind, uint32_t user, float radius);
void cursorAreaRasterizeEdges(const cursorAreaBounds_s* bounds, float cell, ds::dsList2_s* edges, ds::dsList2_s* active, ml::mlVec* cells, uint32_t* count);
float cursorAreaMeasure(const cursorAreaVertex_s* vertices, uint32_t count, ds::dsList2_s* edges, ds::dsList2_s* active, uint32_t* measured);
void cursorAreaApplyActionToCells(int32_t action, float cell, float count, int32_t kind, const ml::mlVec* cells, const cursorAreaBounds_s* bounds, diggablesurface::diggablesurfaceInst_s* surface, uint32_t user);

}  // namespace detip::native::cursor
