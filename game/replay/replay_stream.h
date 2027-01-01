#pragma once

// replay stream, native only: the bytes a recording is made of (docs/native_replay.md, The format). A segment's frames
// file is a header and then chunks: each chunk a run of records, compressed with deflate (miniz), or kept raw when the
// crash handler wrote it (no allocation is safe then). A record is a tag byte and what the tag says follows. Numbers
// are little endian varints (zigzag for signed ones); a frame's input is the bytes that changed since the frame before
// (ByteDelta).

#include <cstdint>
#include <cstring>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace detip::native::replay {

// The frames file's header: its magic and format version, then the length of a JSON text (the segment's start, as
// replay_store.h's segment) and the text.
inline constexpr char kFramesMagic[8] = {'D', 'T', 'R', 'E', 'C', 'O', 'R', 'D'};
inline constexpr uint32_t kFramesVersion = 1;

// A chunk's kind byte.
inline constexpr uint8_t kChunkDeflate = 1;  // compressed records
inline constexpr uint8_t kChunkRaw = 2;      // records as they are (written by the crash handler)

// Bytes written in order.
class ByteWriter {
 public:
  void U8(uint8_t value) { bytes_.push_back(value); }
  void U16(uint16_t value) { Raw(&value, sizeof(value)); }
  void U32(uint32_t value) { Raw(&value, sizeof(value)); }
  void U64(uint64_t value) { Raw(&value, sizeof(value)); }
  void Var(uint64_t value);
  void SignedVar(int64_t value) { Var((static_cast<uint64_t>(value) << 1) ^ static_cast<uint64_t>(value >> 63)); }
  void Raw(const void* data, size_t size);
  void Text(std::string_view text);  // its length (a varint) and its bytes

  std::vector<uint8_t>& Bytes() { return bytes_; }
  const std::vector<uint8_t>& Bytes() const { return bytes_; }
  size_t Size() const { return bytes_.size(); }
  void Clear() { bytes_.clear(); }

 private:
  std::vector<uint8_t> bytes_;
};

// Bytes read in order. A read past the end gives zeroes and marks the reader failed.
class ByteReader {
 public:
  ByteReader() = default;
  explicit ByteReader(std::span<const uint8_t> bytes) : bytes_(bytes) {}

  uint8_t U8();
  uint16_t U16();
  uint32_t U32();
  uint64_t U64();
  uint64_t Var();
  int64_t SignedVar() {
    const uint64_t value = Var();
    return static_cast<int64_t>(value >> 1) ^ -static_cast<int64_t>(value & 1);
  }
  bool Raw(void* data, size_t size);
  bool Skip(size_t size);
  std::string Text();

  bool AtEnd() const { return at_ >= bytes_.size(); }
  bool Failed() const { return failed_; }
  size_t Position() const { return at_; }

 private:
  std::span<const uint8_t> bytes_;
  size_t at_ = 0;
  bool failed_ = false;
};

// The bytes that changed from `before` to `after` (both the same size), as runs: a varint of the bytes kept, a varint
// of the bytes changed and those bytes, ending with a kept count that reaches the end. Nothing changed is one varint.
void ByteDeltaWrite(ByteWriter& out, std::span<const uint8_t> before, std::span<const uint8_t> after);
// `state` brought from the bytes before to the bytes after. False when the delta does not fit it.
bool ByteDeltaRead(ByteReader& in, std::span<uint8_t> state);

// Deflate and inflate whole buffers (zlib streams, the best compression unless a level from 1, the fastest, to 9 is
// given). False when the data does not inflate to `size` bytes.
std::vector<uint8_t> Deflate(std::span<const uint8_t> data, int level = 9);
bool Inflate(std::span<const uint8_t> data, size_t size, std::vector<uint8_t>& out);

// A frames file read whole: the header's JSON text and every chunk's records joined in order. False (with what was
// read) when the file is missing or broken; a broken last chunk (a crash in the middle of writing it) is left out.
struct FramesFile {
  std::string headerJson;
  std::vector<uint8_t> records;
  uint32_t chunks = 0;
  bool truncated = false;  // the end was cut short or broken
};
bool ReadFramesFile(std::span<const uint8_t> file, FramesFile& out);

// The header a frames file starts with.
std::vector<uint8_t> FramesHeader(std::string_view json);
// One chunk of records: its kind, the stored and the record sizes, then the stored bytes.
void AppendChunk(std::vector<uint8_t>& out, uint8_t kind, std::span<const uint8_t> stored, uint32_t recordBytes);
inline constexpr size_t kChunkHeaderBytes = 9;

// A 32 bit FNV-1a hash, fed piece by piece.
class Hash32 {
 public:
  void Add(const void* data, size_t size) {
    const uint8_t* bytes = static_cast<const uint8_t*>(data);
    for (size_t i = 0; i < size; ++i) {
      value_ = (value_ ^ bytes[i]) * 16777619u;
    }
  }
  template <typename T>
  void Add(const T& value) {
    Add(&value, sizeof(value));
  }
  uint32_t Value() const { return value_; }

 private:
  uint32_t value_ = 2166136261u;
};

}  // namespace detip::native::replay
