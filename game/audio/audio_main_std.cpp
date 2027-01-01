// audio_main_std, native (stage 1 game/audio/audio_main.cpp, its library part): the std::string and exception
// functions of the guest's MSVC library the linker placed in audio_main, shared by the whole game, on the guest's
// layouts (lib/fwaudio/fwaudio_std.h), and the unoptimised copies of other library code folded in with them.

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/audio/audio.h"
#include "lib/fwaudio/fwaudio_std.h"

namespace detip::native::msstd {

namespace {

// stdext::exception::what for the base and bad_alloc: the text, "unknown" without one.
const char* ExceptionWhat(const msException_s* self) {
  return self->text ? self->text.get() : kUnknownExceptionText;
}

// logic_error's what() and destructor through the vtable's exception types.
const char* LogicErrorWhat(const msException_s* self) {
  return std__logic_error__what(reinterpret_cast<const msLogicError_s*>(self));
}

msException_s* LogicErrorDeletingDtor(msException_s* self, uint32_t flags) {
  return &std__logic_error__vector_deleting_dtor(reinterpret_cast<msLogicError_s*>(self), flags)->base;
}

msException_s* LengthErrorDeletingDtor(msException_s* self, uint32_t flags) {
  return &std__length_error__vector_deleting_dtor(reinterpret_cast<msLogicError_s*>(self), flags)->base;
}

// _Doraise of the classes whose own is not in this file: the throw that _Raise makes next anyway.
void NoDoRaise(const msException_s* self) {
  (void)self;
}

// _Throw: the exception thrown. Nothing on the console catches what the containers raise, so the program stops.
[[noreturn]] void Throw(const msException_s* self) {
  const char* what = self->vtable && self->vtable->what ? self->vtable->what(self) : kUnknownExceptionText;
  std::fprintf(stderr, "detip native: unhandled guest library exception: %s\n", what);
  std::abort();
}

// The guest's _Raise_handler (0x82C32264): null in the retail game.
Fn<void (*)(const msException_s*)>& RaiseHandler() {
  static Fn<void (*)(const msException_s*)> handler = nullptr;
  return handler;
}

}  // namespace

const msExceptionFuncs_s* ExceptionFuncs() {
  static const msExceptionFuncs_s* const funcs = New<msExceptionFuncs_s>(msExceptionFuncs_s{stdext__exception__scalar_deleting_dtor, ExceptionWhat, NoDoRaise});
  return funcs;
}

const msExceptionFuncs_s* BadAllocFuncs() {
  static const msExceptionFuncs_s* const funcs = New<msExceptionFuncs_s>(msExceptionFuncs_s{stdext__exception__scalar_deleting_dtor, ExceptionWhat, stdext__bad_alloc___Doraise});
  return funcs;
}

const msExceptionFuncs_s* LogicErrorFuncs() {
  static const msExceptionFuncs_s* const funcs = New<msExceptionFuncs_s>(msExceptionFuncs_s{LogicErrorDeletingDtor, LogicErrorWhat, NoDoRaise});
  return funcs;
}

const msExceptionFuncs_s* LengthErrorFuncs() {
  static const msExceptionFuncs_s* const funcs = New<msExceptionFuncs_s>(msExceptionFuncs_s{LengthErrorDeletingDtor, LogicErrorWhat, NoDoRaise});
  return funcs;
}

// The std::length_error the containers raise: built from text and raised, which does not come back.
void RaiseLengthError(const char* text) {
  msString_s message;
  std__basic_string_char__basic_string(&message, text);
  msLogicError_s error;
  std__length_error__length_error(&error, &message);
  stdext__exception___Raise(&error.base);
}

// std::string::string(self, text): a copy of a C string. Returns self.
msString_s* std__basic_string_char__basic_string(msString_s* self, const char* text) {
  StringInitEmpty(self);
  return std__basic_string_char__assign_charPtr_uint(self, text, std__char_traits_char__length(text));
}
DETIP_NATIVE(sub_821DB4C8, std__basic_string_char__basic_string);

// std::string::assign(self, text, count): the string set to count characters of text (which may lie in the string
// itself). Returns self.
msString_s* std__basic_string_char__assign_charPtr_uint(msString_s* self, const char* text, uint32_t count) {
  const char* data = StringData(self);
  if (text >= data && data + self->size > text) {
    return std__basic_string_char__assign_basic_string_uint_uint(self, self, static_cast<uint32_t>(text - StringData(self)), count);
  }
  if (std__basic_string_char___Grow(self, count, false)) {
    std__Traits_helper__copy_s(StringData(self), self->reserved, text, count);
    self->size = count;
    StringData(self)[count] = 0;
  }
  return self;
}
DETIP_NATIVE(sub_821DBA98, std__basic_string_char__assign_charPtr_uint);

// std::swap<char>(a, b): two characters exchanged.
void std__swap_char(char* a, char* b) {
  const char second = *b;
  const char first = *a;
  *a = second;
  *b = first;
}
DETIP_NATIVE(sub_821DBBC0, std__swap_char);

// stdext::exception's scalar deleting destructor(self, flags): the base vtable back, freed when flags has bit 0.
msException_s* stdext__exception__scalar_deleting_dtor(msException_s* self, uint32_t flags) {
  self->vtable = ExceptionFuncs();
  if ((flags & 1) != 0) {
    Free(self);
  }
  return self;
}
DETIP_NATIVE(sub_821DBBD8, stdext__exception__scalar_deleting_dtor);

// stdext::bad_alloc::_Doraise(self): thrown.
void stdext__bad_alloc___Doraise(const msException_s* self) {
  Throw(self);
}
DETIP_NATIVE(sub_821DBC20, stdext__bad_alloc___Doraise);

// std::char_traits<char>::assign(dst, src): one character copied.
void std__char_traits_char__assign(char* dst, const char* src) {
  *dst = *src;
}
DETIP_NATIVE(sub_821DBC28, std__char_traits_char__assign);

// std::_Traits_helper::copy_s<char_traits<char>>(dst, dstSize, src, count): memcpy_s. Returns dst.
char* std__Traits_helper__copy_s(char* dst, uint32_t dstSize, const char* src, uint32_t count) {
  if (count != 0 && count <= dstSize) {
    std::memcpy(dst, src, count);
  }
  return dst;
}
DETIP_NATIVE(sub_821DBC38, std__Traits_helper__copy_s);

// std::string::_Grow(self, size, trim): room for size characters (a copy to a bigger buffer, or back into the string
// itself for a short trimmed one; an empty string terminated). Whether size is above zero.
bool std__basic_string_char___Grow(msString_s* self, uint32_t size, bool trim) {
  if (size > kStringMaxSize) {
    RaiseLengthError(kStringTooLongText);
  }
  if (self->reserved < size) {
    std__basic_string_char___Copy(self, size, self->size);
    return size != 0;
  }
  if (trim && size < kStringSmallBuffer) {
    std__basic_string_char___Tidy(self, true, std::min(self->size, size));
    return size != 0;
  }
  if (size == 0) {
    self->size = 0;
    StringData(self)[0] = 0;
  }
  return size != 0;
}
DETIP_NATIVE(sub_821DBC68, std__basic_string_char___Grow);

// std::string::_Copy(self, size, length): a new buffer for at least size characters (half as much again as the old one
// when that is more), the first length characters copied over, the old buffer freed.
void std__basic_string_char___Copy(msString_s* self, uint32_t size, uint32_t length) {
  uint32_t reserved = size | kStringSmallReserved;
  if (reserved > kStringMaxSize) {
    reserved = size;
  } else {
    const uint32_t old = self->reserved;
    const uint32_t half = old >> 1;
    if (reserved / 3 < half && !(old > kStringMaxSize - half)) {
      reserved = half + old;
    }
  }
  char* buffer = std__allocator_char__allocate(reserved + 1, nullptr);
  if (length != 0) {
    std__Traits_helper__copy_s(buffer, reserved + 1, StringData(self), length);
  }
  if (self->reserved >= kStringSmallBuffer) {
    Free(self->pointer.get());
  }
  self->buffer[0] = 0;
  self->pointer = buffer;
  self->reserved = reserved;
  self->size = length;
  StringData(self)[length] = 0;
}
DETIP_NATIVE(sub_821DBD48, std__basic_string_char___Copy);

// std::allocator<char>::allocate(count, hint): count bytes from operator new (bad_alloc past the address space, which a
// 32 bit count cannot reach).
char* std__allocator_char__allocate(uint32_t count, const void* hint) {
  (void)hint;
  if (count != 0 && 0xFFFFFFFFu / count < 1) {
    msException_s error;
    error.text = nullptr;
    error.vtable = BadAllocFuncs();
    stdext__exception___Raise(&error);
  }
  return static_cast<char*>(Allocate(count));
}
DETIP_NATIVE(sub_821DBE30, std__allocator_char__allocate);

// std::string::assign(self, other, offset, count): the string set to count characters of other from offset (an out of
// range error when offset is past its end). Returns self.
msString_s* std__basic_string_char__assign_basic_string_uint_uint(msString_s* self, const msString_s* other, uint32_t offset, uint32_t count) {
  if (other->size < offset) {
    RaiseLengthError(kStringOutOfRangeText);
  }
  uint32_t length = other->size - offset;
  length = std::min(length, count);
  if (self == other) {
    std__basic_string_char__erase_uint_uint(self, length + offset, kNpos);
    std__basic_string_char__erase_uint_uint(self, 0, offset);
    return self;
  }
  if (std__basic_string_char___Grow(self, length, false)) {
    std__Traits_helper__copy_s(StringData(self), self->reserved, StringData(other) + offset, length);
    self->size = length;
    StringData(self)[length] = 0;
  }
  return self;
}
DETIP_NATIVE(sub_821DBEA8, std__basic_string_char__assign_basic_string_uint_uint);

// std::string::erase(self, offset, count): count characters from offset taken out (an out of range error when offset
// is past the end). Returns self.
msString_s* std__basic_string_char__erase_uint_uint(msString_s* self, uint32_t offset, uint32_t count) {
  if (self->size < offset) {
    RaiseLengthError(kStringOutOfRangeText);
  }
  const uint32_t rest = self->size - offset;
  count = std::min(count, rest);
  if (count != 0) {
    char* data = StringData(self);
    std__Traits_helper__move_s(data + offset, self->reserved - offset, data + offset + count, rest - count);
    self->size -= count;
    StringData(self)[self->size] = 0;
  }
  return self;
}
DETIP_NATIVE(sub_821DBFA0, std__basic_string_char__erase_uint_uint);

// std::_Traits_helper::move_s<char_traits<char>>(dst, dstSize, src, count): memmove_s. Returns dst.
char* std__Traits_helper__move_s(char* dst, uint32_t dstSize, const char* src, uint32_t count) {
  if (count != 0 && count <= dstSize) {
    std::memmove(dst, src, count);
  }
  return dst;
}
DETIP_NATIVE(sub_821DC060, std__Traits_helper__move_s);

// std::char_traits<char>::length(text): strlen.
uint32_t std__char_traits_char__length(const char* text) {
  return static_cast<uint32_t>(std::strlen(text));
}
DETIP_NATIVE(sub_821DC090, std__char_traits_char__length);

// std::length_error::~length_error(self): its vtable, then the logic_error's destructor.
void std__length_error__dtor(msLogicError_s* self) {
  self->base.vtable = LengthErrorFuncs();
  std__logic_error__dtor(self);
}
DETIP_NATIVE(sub_821DC0C8, std__length_error__dtor);

// std::length_error's vector deleting destructor(self, flags): destroyed, freed when flags has bit 0. Returns self.
msLogicError_s* std__length_error__vector_deleting_dtor(msLogicError_s* self, uint32_t flags) {
  self->base.vtable = LengthErrorFuncs();
  std__logic_error__dtor(self);
  if ((flags & 1) != 0) {
    Free(self);
  }
  return self;
}
DETIP_NATIVE(sub_821DC0D8, std__length_error__vector_deleting_dtor);

// std::logic_error::what(self): the message's characters.
const char* std__logic_error__what(const msLogicError_s* self) {
  return StringData(&self->message);
}
DETIP_NATIVE(sub_821DC138, std__logic_error__what);

// std::logic_error::~logic_error(self): the message freed and emptied, the base vtable back.
void std__logic_error__dtor(msLogicError_s* self) {
  self->base.vtable = LogicErrorFuncs();
  if (self->message.reserved >= kStringSmallBuffer) {
    Free(self->message.pointer.get());
  }
  StringInitEmpty(&self->message);
  self->base.vtable = ExceptionFuncs();
}
DETIP_NATIVE(sub_821DC158, std__logic_error__dtor);

// std::logic_error's vector deleting destructor(self, flags): destroyed, freed when flags has bit 0. Returns self.
msLogicError_s* std__logic_error__vector_deleting_dtor(msLogicError_s* self, uint32_t flags) {
  std__logic_error__dtor(self);
  if ((flags & 1) != 0) {
    Free(self);
  }
  return self;
}
DETIP_NATIVE(sub_821DC1D0, std__logic_error__vector_deleting_dtor);

// std::logic_error::logic_error(self, message): what() "unknown" until raised, the message copied. Returns self.
msLogicError_s* std__logic_error__logic_error(msLogicError_s* self, const msString_s* message) {
  self->base.text = kUnknownExceptionText;
  self->base.vtable = LogicErrorFuncs();
  StringInitEmpty(&self->message);
  std__basic_string_char__assign_basic_string_uint_uint(&self->message, message, 0, kNpos);
  return self;
}
DETIP_NATIVE(sub_821DC220, std__logic_error__logic_error);

// std::string::string(self, other): a copy. Returns self.
msString_s* std__basic_string_char__basic_string_copy(msString_s* self, const msString_s* other) {
  StringInitEmpty(self);
  return std__basic_string_char__assign_basic_string_uint_uint(self, other, 0, kNpos);
}
DETIP_NATIVE(sub_821DC288, std__basic_string_char__basic_string_copy);

// std::string::_Tidy(self, built, length): a heap buffer given up (its first length characters moved back into the
// string) when built, then the string left with length characters in place.
void std__basic_string_char___Tidy(msString_s* self, bool built, uint32_t length) {
  if (built && self->reserved >= kStringSmallBuffer) {
    char* buffer = self->pointer;
    if (length != 0) {
      std::memcpy(self->buffer, buffer, length);
    }
    Free(buffer);
  }
  self->size = length;
  self->reserved = kStringSmallReserved;
  self->buffer[length] = 0;
}
DETIP_NATIVE(sub_821DC2D8, std__basic_string_char___Tidy);

// std::string::~string(self): the heap buffer freed, the string left empty.
void std__basic_string_char__dtor(msString_s* self) {
  if (self->reserved >= kStringSmallBuffer) {
    Free(self->pointer.get());
  }
  StringInitEmpty(self);
}
DETIP_NATIVE(sub_821DC350, std__basic_string_char__dtor);

// std::length_error::length_error(self, message) (IDA: std::out_of_range::out_of_range; it installs length_error's
// vtable). Returns self.
msLogicError_s* std__length_error__length_error(msLogicError_s* self, const msString_s* message) {
  std__logic_error__logic_error(self, message);
  self->base.vtable = LengthErrorFuncs();
  return self;
}
DETIP_NATIVE(sub_821DC3A0, std__length_error__length_error);

// stdext::exception::_Raise(self): the raise handler told when there is one, then _Doraise and the throw.
void stdext__exception___Raise(const msException_s* self) {
  if (RaiseHandler()) {
    RaiseHandler()(self);
  }
  self->vtable->doRaise(self);
  Throw(self);
}
DETIP_NATIVE(sub_821DC3E0, stdext__exception___Raise);

// std::string::_Myptr(self) (an unoptimised copy): the characters.
char* std__basic_string_char__Myptr(msString_s* self) {
  return StringData(self);
}
DETIP_NATIVE(sub_82A7FF88, std__basic_string_char__Myptr);

}  // namespace detip::native::msstd

namespace detip::native::audio {

// XtsAllocator<char>::max_size(self) (an unoptimised copy): -1, the larger of -1 and 1 as unsigned.
uint32_t XtsAllocator_char__max_size(const void* self) {
  (void)self;
  return 0xFFFFFFFFu;
}
DETIP_NATIVE(sub_82A807C0, XtsAllocator_char__max_size);

// _Tree::const_iterator::const_iterator(self, node, container) (an unoptimised copy): the node and its container.
// Returns self.
audioFilesIterator_s* std__Tree__const_iterator(audioFilesIterator_s* self, audioFilesNode_s* node, audioFilesMap_s* container) {
  self->node = node;
  if (container == nullptr) {
    msstd::IteratorTrap();
  }
  self->container = container;
  return self;
}
DETIP_NATIVE(sub_82A8FC20, std__Tree__const_iterator);

// std::list::_Iterator::_Iterator(self, node, container) (an unoptimised copy): the tree const_iterator's constructor,
// which it shares. Returns self.
audioFilesIterator_s* std__list__Iterator(audioFilesIterator_s* self, audioFilesNode_s* node, audioFilesMap_s* container) {
  std__Tree__const_iterator(self, node, container);
  return self;
}
DETIP_NATIVE(sub_82A8E6E8, std__list__Iterator);

// _Tree::end(result, tree) (an unoptimised copy): the head node's iterator. Returns result.
audioFilesIterator_s* std__Tree__end(audioFilesIterator_s* result, audioFilesMap_s* tree) {
  std__list__Iterator(result, tree->head, tree);
  return result;
}
DETIP_NATIVE(sub_82AADA00, std__Tree__end);

// Ref<T>::operator->(self) (an unoptimised copy): the object it holds.
void* Ref__operator_arrow(const audioRef_s* self) {
  return self->object;
}
DETIP_NATIVE(sub_82AB6020, Ref__operator_arrow);

// The std::string helpers' first word cleared (name proposed: an empty allocator's construct).
void std__allocator_construct_empty(uint32_t* self) {
  *self = 0;
}
DETIP_NATIVE(sub_821DC0B8, std__allocator_construct_empty);

}  // namespace detip::native::audio
