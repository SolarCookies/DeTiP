// vkf, native: the anim library's VARIABLE and QUAT_VARIABLE codecs: a variable key frame decoder set up on the stack
// for one decode, and their workspace (a word per keyed component).

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "lib/anim/anim.h"
#include "lib/variablekeyframe/vkf.h"

namespace detip::native::anim {

namespace {

using variablekeyframe::VKFDecompressor;
using variablekeyframe::VKFHeader;

// The identity joint record QUAT_VARIABLE defaults to (0x82B94960).
constexpr float kQuatDefaults[12] = {0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f, 0.0f};
constexpr uint32_t kQuatRecordFloats = 12;

// The decoder's interpolation from the state's: none for 0, linear for 1 and 2; any other is left as set.
void SetInterpMethod(const animState* anim, VKFDecompressor* decoder) {
  const uint32_t method = anim->interpMethod;  // animStateGetInterpMethod, folded
  if (method < 1) {
    variablekeyframe::vkfSetInterpMethod(decoder, variablekeyframe::kInterpNone);
  } else if (method < 3) {
    variablekeyframe::vkfSetInterpMethod(decoder, variablekeyframe::kInterpLinear);
  }
}

const VKFHeader* HeaderOf(const timeVaryingData* tvd) {
  return static_cast<const VKFHeader*>(tvd->data.get());
}

}  // namespace

// animVariableKeysDecompressor(anim, interpPosition, data, outputBuffer, animatedBuffer, frames, lodMask,
// numChannelsToDecompress, numComponentsPerChannel, workSpacePtr): decodes a VARIABLE stream, then one animated bit per
// component. lodMask is not read.
void animVariableKeysDecompressor(const animState* anim, float interpPosition, const void* data, float* outputBuffer, uint8_t* animatedBuffer, const uint32_t* frames, [[maybe_unused]] const uint8_t* lodMask, uint16_t numChannelsToDecompress, uint16_t numComponentsPerChannel, uint8_t* workSpacePtr) {
  const VKFHeader* const header = static_cast<const VKFHeader*>(data);
  VKFDecompressor decoder;
  variablekeyframe::vkfInit(&decoder);
  variablekeyframe::vkfSetNumChannels(&decoder, numChannelsToDecompress);
  variablekeyframe::vkfSetInterpPosition(&decoder, interpPosition);
  variablekeyframe::vkfSetWorkspace(&decoder, reinterpret_cast<uint32_t*>(workSpacePtr));
  variablekeyframe::vkfSetOutputBufferSize(&decoder, numComponentsPerChannel);
  SetInterpMethod(anim, &decoder);
  variablekeyframe::vkfDecompress(&decoder, header, outputBuffer, frames);
  variablekeyframe::vkfDecompressAnimatedInfo(&decoder, header, animatedBuffer, 0);
}
DETIP_NATIVE(sub_82928480, animVariableKeysDecompressor);

// animQuatVariableKeysDecompressor(anim, interpPosition, data, outputBuffer, animatedBuffer, frames, lodMask,
// numChannelsToDecompress, numComponentsPerChannel, workSpacePtr): decodes a QUAT_VARIABLE stream into 12 float joint
// records (identity where not decoded), through the state's joint map and the LOD mask, then one animated bit per
// channel.
void animQuatVariableKeysDecompressor(const animState* anim, float interpPosition, const void* data, float* outputBuffer, uint8_t* animatedBuffer, const uint32_t* frames, const uint8_t* lodMask, uint16_t numChannelsToDecompress, [[maybe_unused]] uint16_t numComponentsPerChannel, uint8_t* workSpacePtr) {
  const VKFHeader* const header = static_cast<const VKFHeader*>(data);
  VKFDecompressor decoder;
  variablekeyframe::vkfInit(&decoder);
  variablekeyframe::vkfSetNumChannels(&decoder, numChannelsToDecompress);
  variablekeyframe::vkfSetInterpPosition(&decoder, interpPosition);
  variablekeyframe::vkfSetDefaultOutput(&decoder, kQuatDefaults);
  variablekeyframe::vkfSetWorkspace(&decoder, reinterpret_cast<uint32_t*>(workSpacePtr));
  variablekeyframe::vkfSetChannelMask(&decoder, lodMask);
  variablekeyframe::vkfSetDecompressMode(&decoder, variablekeyframe::kDecompressQuat);
  variablekeyframe::vkfSetOutputBufferSize(&decoder, kQuatRecordFloats);
  variablekeyframe::vkfSetJointMap(&decoder, anim->jointMap);
  SetInterpMethod(anim, &decoder);
  variablekeyframe::vkfDecompress(&decoder, header, outputBuffer, frames);
  variablekeyframe::vkfDecompressAnimatedInfo(&decoder, header, animatedBuffer, 1);
}
DETIP_NATIVE(sub_82928548, animQuatVariableKeysDecompressor);

// The variable key frame codecs' workspace size (82928440, no stage 1 version): a word per keyed component (the header's
// workspaceCount), 0 without a header.
uint32_t animVariableKeysGetWorkspaceSize(const timeVaryingData* tvd) {
  const VKFHeader* const header = HeaderOf(tvd);
  return header != nullptr ? header->workspaceCount << 2 : 0u;
}

// Their workspace layout (82928458, no stage 1 version): every word cleared. Nothing happens without a header or a
// buffer.
void animVariableKeysInitWorkspace(uint8_t* buffer, const timeVaryingData* tvd) {
  const VKFHeader* const header = HeaderOf(tvd);
  if (header == nullptr || buffer == nullptr) {
    return;
  }
  const uint32_t bytes = header->workspaceCount << 2;
  if (bytes != 0) {
    std::memset(buffer, 0, bytes);
  }
}

}  // namespace detip::native::anim
