// replay stream, native only (replay_stream.h).

#include "game/replay/replay_stream.h"

#include <algorithm>

#include <miniz.h>

namespace detip::native::replay {

void ByteWriter::Var(uint64_t value) {
  while (value >= 0x80) {
    bytes_.push_back(static_cast<uint8_t>(value | 0x80));
    value >>= 7;
  }
  bytes_.push_back(static_cast<uint8_t>(value));
}

void ByteWriter::Raw(const void* data, size_t size) {
  const uint8_t* bytes = static_cast<const uint8_t*>(data);
  bytes_.insert(bytes_.end(), bytes, bytes + size);
}

void ByteWriter::Text(std::string_view text) {
  Var(text.size());
  Raw(text.data(), text.size());
}

uint8_t ByteReader::U8() {
  uint8_t value = 0;
  Raw(&value, sizeof(value));
  return value;
}

uint16_t ByteReader::U16() {
  uint16_t value = 0;
  Raw(&value, sizeof(value));
  return value;
}

uint32_t ByteReader::U32() {
  uint32_t value = 0;
  Raw(&value, sizeof(value));
  return value;
}

uint64_t ByteReader::U64() {
  uint64_t value = 0;
  Raw(&value, sizeof(value));
  return value;
}

uint64_t ByteReader::Var() {
  uint64_t value = 0;
  for (uint32_t shift = 0; shift < 64; shift += 7) {
    if (at_ >= bytes_.size()) {
      failed_ = true;
      return 0;
    }
    const uint8_t byte = bytes_[at_++];
    value |= static_cast<uint64_t>(byte & 0x7F) << shift;
    if ((byte & 0x80) == 0) {
      return value;
    }
  }
  failed_ = true;
  return value;
}

bool ByteReader::Raw(void* data, size_t size) {
  if (size > bytes_.size() - std::min(at_, bytes_.size())) {
    std::memset(data, 0, size);
    at_ = bytes_.size();
    failed_ = true;
    return false;
  }
  std::memcpy(data, bytes_.data() + at_, size);
  at_ += size;
  return true;
}

bool ByteReader::Skip(size_t size) {
  if (size > bytes_.size() - std::min(at_, bytes_.size())) {
    at_ = bytes_.size();
    failed_ = true;
    return false;
  }
  at_ += size;
  return true;
}

std::string ByteReader::Text() {
  const uint64_t size = Var();
  if (failed_ || size > bytes_.size() - at_) {
    failed_ = true;
    return {};
  }
  std::string text(reinterpret_cast<const char*>(bytes_.data() + at_), size);
  at_ += size;
  return text;
}

void ByteDeltaWrite(ByteWriter& out, std::span<const uint8_t> before, std::span<const uint8_t> after) {
  const size_t size = after.size();
  size_t at = 0;
  for (;;) {
    size_t kept = 0;
    while (at + kept < size && before[at + kept] == after[at + kept]) {
      ++kept;
    }
    out.Var(kept);
    at += kept;
    if (at >= size) {
      return;
    }
    // A run of changed bytes ends at the first two kept ones in a row, so one kept byte inside it costs less than a
    // new run. A run that reaches the end is followed by a kept count of 0.
    size_t changed = 0;
    while (at + changed < size && (before[at + changed] != after[at + changed] || (at + changed + 1 < size && before[at + changed + 1] != after[at + changed + 1]))) {
      ++changed;
    }
    out.Var(changed);
    out.Raw(after.data() + at, changed);
    at += changed;
  }
}

bool ByteDeltaRead(ByteReader& in, std::span<uint8_t> state) {
  size_t at = 0;
  const size_t size = state.size();
  for (;;) {
    const uint64_t kept = in.Var();
    if (in.Failed() || kept > size - at) {
      return false;
    }
    at += kept;
    if (at >= size) {
      return true;
    }
    const uint64_t changed = in.Var();
    if (in.Failed() || changed == 0 || changed > size - at || !in.Raw(state.data() + at, changed)) {
      return false;
    }
    at += changed;
  }
}

std::vector<uint8_t> Deflate(std::span<const uint8_t> data, int level) {
  mz_ulong size = mz_compressBound(static_cast<mz_ulong>(data.size()));
  std::vector<uint8_t> out(size);
  if (mz_compress2(out.data(), &size, data.data(), static_cast<mz_ulong>(data.size()), level) != MZ_OK) {
    return {};
  }
  out.resize(size);
  return out;
}

bool Inflate(std::span<const uint8_t> data, size_t size, std::vector<uint8_t>& out) {
  out.resize(size);
  mz_ulong produced = static_cast<mz_ulong>(size);
  if (mz_uncompress(out.data(), &produced, data.data(), static_cast<mz_ulong>(data.size())) != MZ_OK || produced != size) {
    out.clear();
    return false;
  }
  return true;
}

std::vector<uint8_t> FramesHeader(std::string_view json) {
  ByteWriter out;
  out.Raw(kFramesMagic, sizeof(kFramesMagic));
  out.U32(kFramesVersion);
  out.U32(static_cast<uint32_t>(json.size()));
  out.Raw(json.data(), json.size());
  return std::move(out.Bytes());
}

void AppendChunk(std::vector<uint8_t>& out, uint8_t kind, std::span<const uint8_t> stored, uint32_t recordBytes) {
  ByteWriter header;
  header.U8(kind);
  header.U32(static_cast<uint32_t>(stored.size()));
  header.U32(recordBytes);
  out.insert(out.end(), header.Bytes().begin(), header.Bytes().end());
  out.insert(out.end(), stored.begin(), stored.end());
}

bool ReadFramesFile(std::span<const uint8_t> file, FramesFile& out) {
  out = {};
  ByteReader in(file);
  char magic[sizeof(kFramesMagic)] = {};
  in.Raw(magic, sizeof(magic));
  const uint32_t version = in.U32();
  const uint32_t jsonSize = in.U32();
  if (in.Failed() || std::memcmp(magic, kFramesMagic, sizeof(magic)) != 0 || version != kFramesVersion || jsonSize > file.size()) {
    return false;
  }
  out.headerJson.resize(jsonSize);
  if (!in.Raw(out.headerJson.data(), jsonSize)) {
    return false;
  }
  std::vector<uint8_t> inflated;
  while (!in.AtEnd()) {
    const uint8_t kind = in.U8();
    const uint32_t stored = in.U32();
    const uint32_t records = in.U32();
    if (in.Failed() || stored > file.size() - in.Position()) {
      out.truncated = true;
      break;
    }
    const std::span<const uint8_t> bytes = file.subspan(in.Position(), stored);
    in.Skip(stored);
    if (kind == kChunkRaw && records == stored) {
      out.records.insert(out.records.end(), bytes.begin(), bytes.end());
    } else if (kind == kChunkDeflate && Inflate(bytes, records, inflated)) {
      out.records.insert(out.records.end(), inflated.begin(), inflated.end());
    } else {
      out.truncated = true;
      break;
    }
    ++out.chunks;
  }
  return true;
}

}  // namespace detip::native::replay
