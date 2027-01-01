#pragma once

// support_pinata_label, native: the functions of the pinata label files that have native versions, by the source file
// they mirror (stage 1 game/support/support_pinata): the label workspace and the label drawing, the journal's
// leaderboard reads (which retail placed in the label's file), the label's net packing with the Vision card reader the
// label printing pairs with, the impacts and their net sync, the ambient tune's net sync and the leaderboard writes.
// Each is marked with its guest symbol where it is defined.
//
// Not native: nothing of these files is left out. TickerClient::GetStats only spills its arguments to its caller's
// frame, which has no host meaning; its native version returns 0.

#include <cstdint>

#include "game/support/support_pinata_label_types.h"

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::gl {

struct glModelTexOverride_s;

}  // namespace detip::native::gl

namespace detip::native::leaderboard {

struct leaderboardRead_s;

}  // namespace detip::native::leaderboard

namespace detip::native::live {

struct liveMsg_s;

}  // namespace detip::native::live

namespace detip::native::pinatajuice {

struct pinatajuiceInst_s;

}  // namespace detip::native::pinatajuice

namespace detip::native::player {

struct playerInst_s;
struct playerMVPInst_s;  // a profile's most valuable lists, a row per leaderboard (game/player/player_types.h)

}  // namespace detip::native::player

namespace detip::native::cursor {

struct cursorInst_s;

}  // namespace detip::native::cursor

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::support {

// support_pinata_label.cpp: the label workspace and the labels.
supportPinataLabelWorkspace_s* supportPinataLabelWorkspaceConstruct();
void supportPinataLabelWorkspaceRequireTextureLists(supportPinataLabelWorkspace_s* workspace);
void supportPinataLabelWorkspaceReleaseTextureLists(supportPinataLabelWorkspace_s* workspace);

// A label texture override in `slot` let go, as the house rooms inline it: the model's texture put back, the override
// freed and the slot cleared; nothing for an empty slot. Native only.
void supportPinataLabelReleaseTextureOverride(Ptr<void>* slot);
void supportPinataLabelWorkspaceTick(supportPinataLabelWorkspace_s* workspace);
void supportPinataLabelTick(supportPinataLabel_s* label, supportPinataLabelWorkspace_s* workspace);
void supportPinataLabelDraw(supportPinataLabel_s* label, supportPinataLabelWorkspace_s* workspace, db::dbTexture_s* texture, db::dbTexture_s* background, db::dbTexture_s* border, db::dbTexture_s* centre);
void supportPinataLabelDrawElement(const supportPinataLabel_s* label, uint32_t element, db::dbTexture_s* texture, const supportPinataLabelWorkspace_s* workspace, const supportPinataLabelRect_s* rect, float alpha);
uint32_t supportPinataLabelRawDataIsValid(const supportPinataLabelRawData_s* rawData);
void supportPinataLabelDrawTexture(db::dbTexture_s* texture, const supportPinataLabelRect_s* rect, uint32_t tinted, uint32_t colourA, uint32_t colourB, float alpha);
supportPinataLabel_s* supportPinataLabelCreate(const supportPinataLabelRawData_s* rawData);
void supportPinataLabelSet(supportPinataLabelRawData_s* label, const supportPinataLabelRawData_s* rawData);
db::dbTexture_s* supportPinataLabelCreateTexture(db::dbTexture_s* texture, render::TextureId* d3dTexture, uint32_t width, uint32_t height);
gl::glModelTexOverride_s* supportPinataLabelCreateTextureOverride(avatar::avatarInst_s* inst, db::dbTexture_s* texture);
void supportPinataLabelApplyPlayersLabel(avatar::avatarInst_s* inst);
void supportPinataLabelApplyOriginalOwnersLabel(avatar::avatarInst_s* inst);
void supportPinataLabelSetOriginalOwnersLabel(avatar::avatarInst_s* inst, const supportPinataLabelRawData_s* rawData);
// Native only: whether the game has every picture and colour the label names, for one from someone unknown.
bool supportPinataLabelCanBeDrawn(const supportPinataLabelRawData_s* rawData);
db::dbTexture_s* supportPinataLabelCreateTextureFromRawData(render::TextureId* d3dTexture, const supportPinataLabelRawData_s* rawData, supportPinataLabelWorkspace_s* workspace);
supportPinataLabel_s* supportPinataLabelGetPlayersLabelTexture(uint32_t player);
db::dbTexture_s* gardenMainGetLabels(uint32_t player);
db::dbTexture_s* supportPinataLabelGetCurrentTexture(avatar::avatarInst_s* inst);
void supportPinataLabelClearTextureOverrides(pinatajuice::pinatajuiceInst_s* juice);
void supportPinataLabelSave(const supportPinataLabelRawData_s* rawData);
void meSupportPinataLabelTickPlayer(player::playerInst_s* player, supportPinataLabel_s* label);
int32_t supportPinataLabelElementData_Serialise(serialise::serialiseStream_s* stream, supportPinataLabelElementData_s* element);
int32_t supportPinataLabelRawData_Serialise(serialise::serialiseStream_s* stream, supportPinataLabelRawData_s* rawData);

// support_pinata_leaderboards_boards.cpp: the boards table (constant data of the original at 0x820D3940). Native only.
const supportPinataLeaderboardBoard_s* supportPinataLeaderboardsGetBoards();

// support_pinata_label.cpp: the journal's leaderboard reads (the reads workspace is native only, unmarked).
supportPinataLeaderboardReads_s* supportPinataLeaderboardsGetReads();
int32_t* supportPinataLeaderboardsReadGetState();
int32_t* supportPinataLeaderboardsReadGetUsers();
leaderboard::leaderboardRead_s* supportPinataLeaderboardsReadGetRead(uint32_t index);
const char16_t* supportPinataLeaderboardsFindRowText(uint32_t board, uint32_t rank, uint32_t column);
uint32_t supportPinataLeaderboardsFindRowXuid(uint32_t board, uint32_t rank, uint64_t* out);
uint32_t supportPinataLeaderboardsGetRowXuid(uint32_t request, uint32_t row, uint64_t* out);
uint32_t supportPinataLeaderboardsRequestRead(int32_t board, uint32_t count, const uint64_t* xuids);
uint32_t supportPinataLeaderboardsGetRankWindow(int32_t board, uint32_t unused, uint32_t rank, uint32_t* first, uint32_t* last);
uint32_t supportPinataLeaderboardsIsBoardAvailable(uint32_t board);
void supportPinataLeaderboardsTickRead();
void supportPinataLeaderboardsStartRead(uint32_t request);
const char16_t* supportPinataLeaderboardsGetReadColumnText(uint32_t request, uint32_t row, uint32_t column);
uint32_t TickerClientGetStats(uint32_t a, uint32_t b, uint32_t c, uint32_t d);

// support_pinata_label_donetsync.cpp
void supportPinataLabelDOV1NetSyncPack(const supportPinataLabelRawData_s* label, uint8_t* buffer, uint32_t* offset);
void supportPinataLabelDOV1NetSyncUnpack(supportPinataLabelReceived_s* label, const uint8_t* buffer, uint32_t* offset);

// support_pinata_label_netsync.cpp: the label's net packing.
void supportPinataLabelNetSyncPack(const supportPinataLabelRawData_s* label, uint8_t* buffer, uint32_t* offset);
void supportPinataLabelNetSyncUnpack(supportPinataLabelReceived_s* label, const uint8_t* buffer, uint32_t* offset);
uint32_t supportPinataLabelNetSyncGetSizePlayersLabel();
void supportPinataLabelNetSyncPackJuicesOriginalLabel(pinatajuice::pinatajuiceInst_s* juice, uint8_t* buffer, uint32_t* offset);
uint32_t supportPinataLabelNetSyncGetSizeJuicesOriginalLabel(pinatajuice::pinatajuiceInst_s* juice);
void supportPinataLabelNetSyncExecuteOrignalOwners();
char* supportPinataLabelGetWaitingCardCode();  // native only: the code waited on (0x83E9AAE8), its first byte the flag

// support_pinata_label_netsync.cpp: the Vision card code and its barcode columns.
void meVisionEncodeColumn(char** cursor, char* column);
uint32_t meVisionXorChecksum(const char* text, uint32_t chunk, uint32_t remaining);
void meVisionEncodeCardBits();
void meVisionDigitsToHex(const uint32_t* digits, uint32_t count, char* text);
uint32_t meVisionDecodeColumn(uint32_t* digits);
uint32_t visionSampleColumnProfile(visionCardReader_s* reader, const visionImage_s* image, const ml::mlVec2* origin, const ml::mlVec2* extent, float* samples, uint32_t mode);
uint32_t visionCountRuns(visionCardReader_s* reader, const float* threshold, const float* samples, float level);
uint32_t visionMeasureRunWidths(visionCardReader_s* reader, uint32_t unused, const float* samples, uint32_t* widths, float level);
uint32_t visionMatchRunsToDigits(visionCardReader_s* reader, const uint32_t* widths, uint32_t* digits, uint32_t count);
uint32_t visionFindRunThreshold(visionCardReader_s* reader, float* level, const float* samples, uint32_t runs, uint32_t* tooFew);
uint32_t visionDecodeColumn(visionCardReader_s* reader, const visionImage_s* image, const ml::mlVec2* origin, const ml::mlVec2* extent, uint32_t unused, char* text, uint32_t mode, uint32_t* tooFew);
void visionInitDigitPatterns();
uint32_t visionReadCardColumns(void* reader, visionCardReader_s* cardReader, visionColumnReader_s* columns);

// support_pinata_label_netsync.cpp: the camera, its frame buffers and the vision scene.
visionFrameBuffer_s* visionAcquireFrameBuffer(visionWorkspace_s* vision, visionFrameBuffers_s* buffers);
uint32_t visionFinishFrameRead(visionCameraRead_s* read);
void vcam_Initialize(visionWorkspace_s* vision, visionCamera_s* camera);
void visionCloseScene(visionCamera_s* camera);
void visionSetLight(visionCamera_s* camera, int32_t light);
void visionCameraTick(visionWorkspace_s* vision, visionCamera_s* camera);
void visionScaleToScreenMirrored(ml::mlVec2* point, uint32_t width, uint32_t height);
void visionTickScene(visionCamera_s* camera);
void visionCardReaderReleaseFrame(visionCardReader_s* reader);
uint32_t meVisionCanUseCards();

// support_pinata_label_netsync.cpp: the card reader's image access, its mapping and its edge search.
void visionImageGetYuv(const visionImage_s* image, const ml::mlVec2* position, uint8_t* y, uint8_t* u, uint8_t* v);
void visionImageGetChroma(const visionImage_s* image, const ml::mlVec2* position, uint8_t* u, uint8_t* v);
void visionImageSampleProbe4(const visionImage_s* image, const ml::mlVec2* origin, const ml::mlVec2* direction, uint8_t* luma, uint8_t* u, uint8_t* v);
void visionImageGetRgb(const visionImage_s* image, const ml::mlVec2* position, uint8_t* red, uint8_t* green, uint8_t* blue);
void visionRgbToYuv(uint32_t red, uint32_t green, uint32_t blue, uint8_t* y, uint8_t* u, uint8_t* v);
void visionQuadBilerp(const ml::mlVec2* p0, const ml::mlVec2* p1, const ml::mlVec2* p2, const ml::mlVec2* p3, ml::mlVec2* out, const ml::mlVec2* uv);
void visionQuadInverseBilerp(const ml::mlVec2* p0, const ml::mlVec2* p1, const ml::mlVec2* p2, const ml::mlVec2* p3, const ml::mlVec2* target, ml::mlVec2* uv);
uint32_t visionCardReaderProjectToImage(visionCardReader_s* reader, const ml::mlVec* position, ml::mlVec2* out, uint32_t* inFrame);
uint32_t visionCardReaderCardToImage(visionCardReader_s* reader, const ml::mlVec2* point, ml::mlVec2* out, uint32_t warp);
void visionBorderTracerInit(visionImage_s* image, const ml::mlVec2* start, uint32_t unused, uint32_t side, visionBorderTracer_s* tracer, float angle);
uint32_t meVisionOnCardRead(const void* records);
void VisionGlobal(visionWorkspace_s* vision);
void meVisionNetSendCardCode(const char* code, cursor::cursorInst_s* cursor, uint32_t player);
void meVisionNetSendCardResult(uint32_t member, uint32_t applied);
uint32_t meVisionNetSyncUnpack(uint32_t handler, live::liveMsg_s* msg, uint32_t offset);
void visionEdgeRayInit(visionImage_s* image, const ml::mlVec2* start, uint32_t unused, uint32_t backwards, visionEdgeRay_s* ray, float angle);
uint32_t visionEdgeRaySumBins(const visionEdgeRay_s* ray, uint32_t* misses, uint32_t* first, uint32_t* second);
uint32_t visionCardReaderSetSideEdge(visionCardReader_s* reader, const ml::mlVec2* a, const ml::mlVec2* b, uint32_t unused, int32_t score, int32_t count, int32_t limit, uint32_t side, float angle);
uint32_t visionEdgeRayStep(visionCardReader_s* reader, visionEdgeRay_s* ray);
uint32_t visionEdgeProbeStep(visionCardReader_s* reader, visionEdgeProbe_s* probe);
uint32_t visionEdgeAngleSweepStep(visionCardReader_s* reader, visionAngleSweep_s* sweep);
uint32_t visionBorderTracerStep(visionCardReader_s* reader, visionBorderTracer_s* tracer);
uint32_t visionCardReaderFindCorners(visionCardReader_s* reader);
void visionCardReaderSampleGrid(visionCardReader_s* reader);
uint32_t visionCardReaderProjectMarkers(visionCardReader_s* reader);
void visionCamUpdateCardOutline(visionCardOutline_s* outline);
uint32_t visionCardReaderRefineSide(visionCardReader_s* reader, uint32_t side);
uint32_t visionCardReaderFindSides(visionCardReader_s* reader, visionSideFinder_s* finder);
uint32_t visionCardReaderOrderSides(visionCardReader_s* reader);
uint32_t visionCardReaderFitPose(visionCardReader_s* reader, visionPoseFit_s* fit);

// support_pinata_impact.cpp
void supportPinataImpactNetSyncHandleImpactSfx(avatar::avatarInst_s* avatar, live::liveMsg_s* msg, uint32_t offset);
uint32_t supportPinataImpactHandleImpact(avatar::avatarInst_s* avatar, avatar::avatarInst_s* other, const ml::mlVec* pos, const ml::mlVec* dir, uint32_t b, uint32_t force, uint32_t threshold);
void supportPinataImpactDoExplodeByRemote(avatar::avatarInst_s* avatar);

// support_pinata_impact_netsync.cpp
void supportPinataImpactNetSyncSendExplode(avatar::avatarInst_s* avatar, const ml::mlVec* pos);
void supportPinataImpactNetSyncHandleExplode(avatar::avatarInst_s* avatar, live::liveMsg_s* msg, uint32_t offset);
void supportPinataImpactNetSyncSendHitPoints(avatar::avatarInst_s* avatar, uint32_t hitPoints);
uint32_t supportPinataImpactNetSyncHandleHitPoints(avatar::avatarInst_s* avatar, live::liveMsg_s* msg, uint32_t offset);
void supportPinataImpactNetSyncSendProduceTap(avatar::avatarInst_s* avatar);
void supportPinataImpactNetSyncSendImpactSfx(avatar::avatarInst_s* avatar, uint32_t sfx, uint32_t sessionKey);

// support_pinata_audio_netsync.cpp
void supportPinataAudioNetSyncSendAmbientTuneSet(uint32_t target, uint32_t tune);
uint32_t meAudioNetSyncMsgHandler(uint32_t unused, live::liveMsg_s* msg, uint32_t offset);

// support_pinata_leaderboards.cpp (the writes workspace is native only, unmarked)
supportPinataLeaderboardWrites_s* supportPinataLeaderboardsGetWrites();
int32_t* supportPinataLeaderboardsWriteGetUsers();
const char* supportPinataLeaderboardsGetTextAid();
void supportPinataLeaderboardsInit();
uint32_t supportPinataLeaderboardsSetReadMode(int32_t mode);
int32_t supportPinataLeaderboardsQueueInt(int32_t board, uint32_t value, int32_t tag);
void supportPinataLeaderboardsQueueTime(int32_t board, float seconds, int32_t tag);
void supportPinataLeaderboardsQueueAll();
void supportPinataLeaderboardsQueueSome();
uint32_t supportPinataLeaderboardsGetIntRow(uint32_t board, uint32_t* value, int32_t* tag);
uint32_t supportPinataLeaderboardsReadRow(player::playerMVPInst_s* rows, int32_t board, uint32_t* value, int32_t* tag);
uint32_t supportPinataLeaderboardsGetTimeRow(uint32_t board, float* seconds, int32_t* tag);
void supportPinataLeaderboardsTickWrite();
void supportPinataLeaderboardsSetWriteState(uint32_t state);
uint32_t supportPinataLeaderboardsSetWriteMode(int32_t mode);
void supportPinataLeaderboardsClearPending(uint32_t board);
void supportPinataLeaderboardsTick();
uint32_t supportPinataLeaderboardsCanShow();
uint32_t supportPinataLeaderboardsGetLeaderboardFromAnimal(int32_t tag);
uint32_t supportPinataLeaderboardsGetColumnCount(int32_t tag);
const char16_t* supportPinataLeaderboardsGetColumnName(uint32_t board, uint32_t column);
const char16_t* supportPinataLeaderboardsGetName(uint32_t board);
void supportPinataLeaderboardsWriteNextBatch();

}  // namespace detip::native::support
