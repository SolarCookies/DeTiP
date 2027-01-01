// BEncodeBuilder, native: BEncode::CBEncodeBuilder, the writer of bencoded text (integers "i%de", strings "%d:text",
// dictionaries "d...e") into a buffer it grows through a callback.
//
// The library was built unoptimised: its asserts (RaiseAssertPrivate) run in retail too, and are made here as the
// original makes them. Its stack cookie checks (__security_check_cookie) guard the guest stack and are left out.

#include "lib/bencode/bencodebuilder.h"

#include <algorithm>
#include <cstring>

#include "lib/bencode/bencode_pending.h"
#include "core/native.h"

namespace detip::native::bencode {

namespace {

// The assert texts and the source file they name.
constexpr const char* kTextFile = "G:\\BuildMeister\\Enlistments\\RDMGSLTNT25.ShipSpring07.Pinata2.88\\Platform\\Shared\\BEncode\\BEncodeBuilder.cpp";
constexpr const char* kTextAddNotElement = "Attempting to add element when next State!=DictionaryElement";
constexpr const char* kTextNotError = "!(m_rgStateStack[m_nStackDepth] == Error)";
constexpr const char* kTextBeginAtKey = "Attempting to begin dictionary when next State=DictionaryKey";
constexpr const char* kTextStackOverflow = "Stack overflow";
constexpr const char* kTextAddKeyNotKey = "Attempting to add key when next State!=DictionaryKey";
constexpr const char* kTextEndNotKey = "Attempting to end dictionary when next State!=DictionaryKey";
constexpr const char* kTextFinishNotEmpty = "Attempting to finish when state stack not empty";

// The texts it emits.
constexpr const char* kFormatInteger = "i%de";
constexpr const char* kFormatStringLength = "%d:";
constexpr const char* kTextDictionary = "d";
constexpr const char* kTextEnd = "e";
constexpr const char* kTextEmpty = "";

// The state on top of the stack. The depth stays within the stack: BeginDictionary stops at 15, and EndDictionary
// cannot pop the bottom state, which never expects a key.
uint32_t& State(CBEncodeBuilder* builder) {
  return builder->stateStack[builder->stackDepth];
}

void Assert(const char* message, int32_t line) {
  debug::RaiseAssertPrivate(message, kTextFile, line);
}

// A value added: its text printed into a buffer of the original's local size (32 or 16 bytes) and emitted.
template <uint32_t kSize>
bool EmitPrinted(CBEncodeBuilder* builder, const char* format, int32_t value) {
  char text[kSize];
  xdk::StringCbPrintfA(text, kSize, format, value);
  return BEncode__CBEncodeBuilder__Emit(builder, text);
}

// AddString and AddKey: the length prefix and the text emitted, with the state the stack moves to.
bool AddText(CBEncodeBuilder* builder, const char* text, uint32_t required, uint32_t next, const char* message, int32_t line, int32_t errorLine) {
  if (State(builder) != required) {
    Assert(message, line);
  }
  if (State(builder) != required) {
    BEncode__CBEncodeBuilder__SetErrorState(builder);
    return false;
  }
  State(builder) = next;
  const uint32_t length = static_cast<uint32_t>(std::strlen(text));
  if (!EmitPrinted<16>(builder, kFormatStringLength, static_cast<int32_t>(length))) {
    if (State(builder) != kStateError) {
      Assert(kTextNotError, errorLine);
    }
    return false;
  }
  return BEncode__CBEncodeBuilder__Emit(builder, text);
}

}  // namespace

// CBEncodeBuilder::CBEncodeBuilder(builder, buffer, size, reAlloc): an empty state stack writing into buffer. The
// builder.
CBEncodeBuilder* BEncode__CBEncodeBuilder__CBEncodeBuilder(CBEncodeBuilder* builder, char* buffer, uint32_t size, CBEncodeBuilderReAllocFunc reAlloc) {
  builder->stackDepth = 0;
  builder->buffer = buffer;
  builder->remaining = size;
  builder->length = 0;
  builder->reAlloc = reAlloc;
  builder->stateStack[0] = 0;
  return builder;
}
DETIP_NATIVE(sub_82B15718, BEncode__CBEncodeBuilder__CBEncodeBuilder);

// CBEncodeBuilder::ReAllocBuffer(builder): the grow callback asked for room past the bytes emitted so far; its result,
// or false without a callback.
bool BEncode__CBEncodeBuilder__ReAllocBuffer(CBEncodeBuilder* builder) {
  if (!builder->reAlloc) {
    return false;
  }
  return builder->reAlloc(builder->length, &builder->buffer, &builder->remaining);
}
DETIP_NATIVE(sub_82B15778, BEncode__CBEncodeBuilder__ReAllocBuffer);

// CBEncodeBuilder::NullTerminateBuffer(builder): a terminating zero written at the write position (the buffer grown
// first when it is full). False when it could not grow; true without a buffer.
bool BEncode__CBEncodeBuilder__NullTerminateBuffer(CBEncodeBuilder* builder) {
  if (builder->buffer) {
    if (builder->remaining == 0 && !BEncode__CBEncodeBuilder__ReAllocBuffer(builder)) {
      return false;
    }
    *builder->buffer = 0;
  }
  return true;
}
DETIP_NATIVE(sub_82B157D8, BEncode__CBEncodeBuilder__NullTerminateBuffer);

// CBEncodeBuilder::SetErrorState(builder): the top state set to Error and the buffer terminated. Hands back
// NullTerminateBuffer's result, as the original leaves it in r3.
bool BEncode__CBEncodeBuilder__SetErrorState(CBEncodeBuilder* builder) {
  State(builder) = kStateError;
  return BEncode__CBEncodeBuilder__NullTerminateBuffer(builder);
}
DETIP_NATIVE(sub_82B15848, BEncode__CBEncodeBuilder__SetErrorState);

// CBEncodeBuilder::Emit(builder, text): text copied to the buffer as far as it fits, growing it for the rest (without a
// buffer only the length is counted), then terminated. False once the builder is in its error state.
bool BEncode__CBEncodeBuilder__Emit(CBEncodeBuilder* builder, const char* text) {
  while (*text != 0 && State(builder) != kStateError) {
    const uint32_t length = static_cast<uint32_t>(std::strlen(text));
    const uint32_t remaining = builder->remaining;
    uint32_t count = std::min(remaining, length);
    if (builder->buffer) {
      std::memcpy(builder->buffer, text, count);
      builder->buffer += count;
      builder->remaining -= count;
    } else {
      count = length;
    }
    text += count;
    builder->length += count;
    if (*text != 0 && !BEncode__CBEncodeBuilder__ReAllocBuffer(builder)) {
      BEncode__CBEncodeBuilder__SetErrorState(builder);
      return false;
    }
  }
  if (!BEncode__CBEncodeBuilder__NullTerminateBuffer(builder)) {
    State(builder) = kStateError;
  }
  return State(builder) != kStateError;
}
DETIP_NATIVE(sub_82B15888, BEncode__CBEncodeBuilder__Emit);

// CBEncodeBuilder::AddInteger(builder, value): "i<value>e" as a dictionary element.
bool BEncode__CBEncodeBuilder__AddInteger(CBEncodeBuilder* builder, int32_t value) {
  if (State(builder) != kStateDictionaryElement) {
    Assert(kTextAddNotElement, 173);
  }
  if (State(builder) != kStateDictionaryElement) {
    BEncode__CBEncodeBuilder__SetErrorState(builder);
    return false;
  }
  State(builder) = kStateDictionaryKey;
  return EmitPrinted<32>(builder, kFormatInteger, value);
}
DETIP_NATIVE(sub_82B15A30, BEncode__CBEncodeBuilder__AddInteger);

// CBEncodeBuilder::AddString(builder, text): "<length>:<text>" as a dictionary element.
bool BEncode__CBEncodeBuilder__AddString(CBEncodeBuilder* builder, const char* text) {
  return AddText(builder, text, kStateDictionaryElement, kStateDictionaryKey, kTextAddNotElement, 206, 225);
}
DETIP_NATIVE(sub_82B15B38, BEncode__CBEncodeBuilder__AddString);

// CBEncodeBuilder::BeginDictionary(builder): "d", and a new state on the stack expecting a key. Not where a key is
// expected, nor past 16 levels.
bool BEncode__CBEncodeBuilder__BeginDictionary(CBEncodeBuilder* builder) {
  if (State(builder) == kStateDictionaryKey) {
    Assert(kTextBeginAtKey, 313);
  }
  if (builder->stackDepth + 1 >= kStateStackSize) {
    Assert(kTextStackOverflow, 314);
  }
  if (State(builder) == kStateDictionaryKey || builder->stackDepth + 1 >= kStateStackSize) {
    BEncode__CBEncodeBuilder__SetErrorState(builder);
    return false;
  }
  builder->stackDepth += 1;
  State(builder) = kStateDictionaryKey;
  return BEncode__CBEncodeBuilder__Emit(builder, kTextDictionary);
}
DETIP_NATIVE(sub_82B15CB8, BEncode__CBEncodeBuilder__BeginDictionary);

// CBEncodeBuilder::AddKey(builder, key): "<length>:<key>", after which an element is expected.
bool BEncode__CBEncodeBuilder__AddKey(CBEncodeBuilder* builder, const char* key) {
  return AddText(builder, key, kStateDictionaryKey, kStateDictionaryElement, kTextAddKeyNotKey, 345, 364);
}
DETIP_NATIVE(sub_82B15DE0, BEncode__CBEncodeBuilder__AddKey);

// CBEncodeBuilder::EndDictionary(builder): "e", and the dictionary's state popped; a dictionary that was an element
// leaves its parent expecting the next key.
bool BEncode__CBEncodeBuilder__EndDictionary(CBEncodeBuilder* builder) {
  if (State(builder) != kStateDictionaryKey) {
    Assert(kTextEndNotKey, 383);
  }
  if (State(builder) != kStateDictionaryKey) {
    BEncode__CBEncodeBuilder__SetErrorState(builder);
    return false;
  }
  builder->stackDepth -= 1;
  if (State(builder) == kStateDictionaryElement) {
    State(builder) = kStateDictionaryKey;
  }
  return BEncode__CBEncodeBuilder__Emit(builder, kTextEnd);
}
DETIP_NATIVE(sub_82B15F60, BEncode__CBEncodeBuilder__EndDictionary);

// CBEncodeBuilder::Finish(builder): the buffer terminated (by emitting nothing) once every dictionary is closed.
bool BEncode__CBEncodeBuilder__Finish(CBEncodeBuilder* builder) {
  if (builder->stackDepth != 0) {
    Assert(kTextFinishNotEmpty, 420);
  }
  if (builder->stackDepth != 0) {
    BEncode__CBEncodeBuilder__SetErrorState(builder);
    return false;
  }
  return BEncode__CBEncodeBuilder__Emit(builder, kTextEmpty);
}
DETIP_NATIVE(sub_82B16050, BEncode__CBEncodeBuilder__Finish);

}  // namespace detip::native::bencode
