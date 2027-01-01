// cursor_projectedtexture, native: the texture the cursor projects on the ground: its set up from its parameters asset
// (stage 1 game/cursor/cursor_projectedtexture.cpp). The retail build also places two of the cursor's net sync senders
// here: the sparkle or close tool message and the area action message.

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar_types.h"
#include "game/cursor/cursor_netsync.h"
#include "game/cursor/cursor_netsync_pending.h"
#include "game/cursor/cursor_netsync_support.h"
#include "game/cursor/cursor_netsync_types.h"
#include "game/cursor/cursor_support.h"
#include "game/cursor/cursor_types.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "ml/ml_fpu.h"

namespace detip::native::cursor {

namespace {

namespace fpu = ml::fpu;
using namespace netsync;

constexpr uint32_t kMsgSparkleOrCloseTool = 305;
constexpr uint32_t kMsgAreaAction = 306;

// A word or a float written into the projected texture's unknown bytes.
void PutWord(uint8_t* bytes, uint32_t value) {
  std::memcpy(bytes, &value, sizeof(value));
}

void PutFloat(uint8_t* bytes, float value) {
  std::memcpy(bytes, &value, sizeof(value));
}

// The cursor's session key packed at bit 0 through `word`. Returns the bits it took.
uint32_t PackSessionKey(uint8_t* buffer, const cursorInst_s* cursor, uint32_t* word) {
  *word = KeyWord(cursor->sessionKey);
  CompressTo(KeyPack(), buffer, word, 0u, 0u);
  return FirstEntryBits(KeyPack());
}

}  // namespace

// cursorProjectedTextureInit(cursor, texture, aid): a projected texture made from the parameters asset of aid (opened
// and closed again), kept in *texture: its cursor, the texture the parameters name, the mode, the frame count, the
// kind, two scales of one and the two distances; it shows from the start.
void cursorProjectedTextureInit(cursorInst_s* cursor, Ptr<cursorProjectedTexture_s>* texture, const uint8_t* aid) {
  cursorProjectedTextureInst_s* made = static_cast<cursorProjectedTextureInst_s*>(gl::glMemAlloc(sizeof(cursorProjectedTextureInst_s)));
  *texture = &made->texture;
  gl::glMemClear1(made, 0, sizeof(cursorProjectedTextureInst_s));
  cursorProjectedTextureInst_s* inst = reinterpret_cast<cursorProjectedTextureInst_s*>(texture->get());
  const cursorProjectedTextureParamsRecord_s* params = static_cast<const cursorProjectedTextureParamsRecord_s*>(asset::assetManOpen_821D1CD0(aid));
  const float frames = params->frames;
  const int32_t kind = params->kind;
  const float farDistance = params->farDistance;
  const uint32_t mode = params->mode;
  const float nearDistance = params->nearDistance;
  inst->texture.cursor = cursor;
  inst->texture.data = asset::assetManOpen(params->textureAid.c_str());
  PutFloat(inst->texture.unknown_0C + kProjectedTextureScaleByte, 1.0f);
  PutWord(inst->texture.unknown_0C + kProjectedTextureModeByte, mode);
  const int32_t frameCount = fpu::ConvertToInt32TowardZero(static_cast<double>(frames));
  inst->texture.size = static_cast<float>(frameCount);
  inst->kind = kind;
  PutFloat(inst->texture.unknown_18 + kProjectedTextureSecondScaleByte, 1.0f);
  inst->texture.shown = 1;
  inst->nearDistance = nearDistance;
  inst->farDistance = farDistance;
  asset::assetManCloseUnitX(asset::meFindUnitByData(params));
}
DETIP_NATIVE(sub_822E4558, cursorProjectedTextureInit);

// cursorNetSyncSendSparkleOrCloseTool(cursor, avatar, mode): the cursor, the flag (set: close the tool; clear: spawn
// the cookie cutter's cells round the avatar) and, when there is one, the avatar's game id sent to every member (305).
void cursorNetSyncSendSparkleOrCloseTool(cursorInst_s* cursor, avatar::avatarInst_s* avatar, uint32_t mode) {
  uint32_t word = 0;
  uint8_t* buffer = GetDataBuffer(1u);
  const uint32_t keyBits = PackSessionKey(buffer, cursor, &word);
  word = mode != 0 ? 1u : 0u;
  CompressTo(PinataPack(kBoolPack), buffer, &word, 0u, keyBits);
  uint32_t bits = FirstEntryBits(PinataPack(kBoolPack)) + keyBits;
  if (avatar != nullptr) {
    PackGameId(buffer, &avatar->objectInstance._id.complete, bits);
    bits += kGameIdBits;
  }
  SendToMembers(kMsgSparkleOrCloseTool, buffer, bits);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_822E41D0, cursorNetSyncSendSparkleOrCloseTool);

// cursorNetSyncSendAreaAction(cursor, action): the cursor and an area action (with a flag that is always 1) sent to
// every member (306).
void cursorNetSyncSendAreaAction(cursorInst_s* cursor, uint32_t action) {
  uint32_t word = 0;
  uint8_t* buffer = GetDataBuffer(1u);
  const uint32_t keyBits = PackSessionKey(buffer, cursor, &word);
  const netPackInst_s* actionPack = PinataPack(kAreaActionPack);
  word = action;
  CompressTo(actionPack, buffer, &word, 0u, keyBits);
  word = 1u;
  const uint32_t actionBits = PackBits(actionPack);
  CompressTo(PinataPack(kBoolPack), buffer, &word, 0u, actionBits + keyBits);
  const uint32_t bits = FirstEntryBits(PinataPack(kBoolPack)) + actionBits + keyBits;
  SendToMembers(kMsgAreaAction, buffer, bits);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_822E4398, cursorNetSyncSendAreaAction);

}  // namespace detip::native::cursor
