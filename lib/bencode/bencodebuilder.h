#pragma once

// BEncodeBuilder, native: BEncode::CBEncodeBuilder, the writer of bencoded text (integers "i%de", strings "%d:text",
// dictionaries "d...e") into a buffer it grows through a callback. A stack of 16 states says what may come next.

#include <cstdint>

#include "core/native_ptr.h"

namespace detip::native::bencode {

// The grow callback: asked for room past the needed bytes emitted so far, it may move the buffer and set the bytes
// left; false when it could not.
using CBEncodeBuilderReAllocFunc = bool (*)(uint32_t needed, Ptr<char>* buffer, uint32_t* remaining);

// The depth of the state stack.
inline constexpr uint32_t kStateStackSize = 16;

// The states of the stack.
inline constexpr uint32_t kStateDictionaryKey = 2;
inline constexpr uint32_t kStateDictionaryElement = 3;
inline constexpr uint32_t kStateError = 4;

// CBEncodeBuilder: the builder (its fields from the offsets the original reads).
struct CBEncodeBuilder {
  uint32_t stateStack[kStateStackSize];
  uint32_t stackDepth;
  Ptr<char> buffer;    // the write position
  uint32_t remaining;  // bytes left in the buffer
  uint32_t length;     // bytes emitted so far
  Fn<CBEncodeBuilderReAllocFunc> reAlloc;
};

#if DETIP_NATIVE_POINTER_BITS == 32
// The guest's size: the offsets stage 1 lib/bencode/bencodebuilder.cpp names, up to +0x50.
static_assert(sizeof(CBEncodeBuilder) == 0x54);
#endif

CBEncodeBuilder* BEncode__CBEncodeBuilder__CBEncodeBuilder(CBEncodeBuilder* builder, char* buffer, uint32_t size, CBEncodeBuilderReAllocFunc reAlloc);
bool BEncode__CBEncodeBuilder__ReAllocBuffer(CBEncodeBuilder* builder);
bool BEncode__CBEncodeBuilder__NullTerminateBuffer(CBEncodeBuilder* builder);
bool BEncode__CBEncodeBuilder__SetErrorState(CBEncodeBuilder* builder);
bool BEncode__CBEncodeBuilder__Emit(CBEncodeBuilder* builder, const char* text);
bool BEncode__CBEncodeBuilder__AddInteger(CBEncodeBuilder* builder, int32_t value);
bool BEncode__CBEncodeBuilder__AddString(CBEncodeBuilder* builder, const char* text);
bool BEncode__CBEncodeBuilder__BeginDictionary(CBEncodeBuilder* builder);
bool BEncode__CBEncodeBuilder__AddKey(CBEncodeBuilder* builder, const char* key);
bool BEncode__CBEncodeBuilder__EndDictionary(CBEncodeBuilder* builder);
bool BEncode__CBEncodeBuilder__Finish(CBEncodeBuilder* builder);

}  // namespace detip::native::bencode
