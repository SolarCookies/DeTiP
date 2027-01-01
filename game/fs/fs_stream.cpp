// fs_stream, native: write streams: a buffer written out to its file on a flush.

#include <cstring>

#include "core/native.h"
#include "game/fs/fs.h"
#include "game/fs/fs_support.h"

namespace detip::native::fs {

namespace {

constexpr const char* kNameFlushStream = "fsFlushStream";
constexpr int32_t kPadding = ' ';

}  // namespace

// The first stream of the list (the guest's word at 0x82C3AE7C).
Ptr<fsStream_s>& fsStreamGetList() {
  static Ptr<fsStream_s> list = nullptr;
  return list;
}

// fsFlushStream(stream, unused): a dirty stream's whole buffer (padded with spaces past what was written) written at
// the file's offset, which is then put back. Returns the error, 0 for a closed file or a read only stream.
int32_t fsFlushStream(fsStream_s* stream, uint32_t unused) {
  FSObject_s* file = stream->file;
  if (file->handle == platform::kInvalidHandle || stream->readOnly != 0) {
    return 0;
  }
  int32_t error = 0;
  if (stream->dirty != 0) {
    error = fsSyncIO(file, 1);
    const uint32_t offset = stream->file->overlapped.offset;
    if (error == 0) {
      const uint32_t used = stream->used;
      std::memset(stream->buffer + used, kPadding, stream->size - used);
      error = fsWriteFile(stream->file, stream->buffer, stream->size);
      if (error == 0) {
        error = fsSyncIO(stream->file, 1);
        if (error == 0) {
          error = fsSetFileOffset(stream->file, static_cast<int32_t>(offset));
          if (error == 0) {
            stream->dirty = 0;
          }
        }
      }
    }
  }
  return fsErrorTrapEx(kNameFlushStream, stream->file->filename, error);
}
DETIP_NATIVE(sub_822135B0, fsFlushStream);

}  // namespace detip::native::fs
