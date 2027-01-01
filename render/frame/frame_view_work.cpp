#include "render/frame/frame_view_work.h"

#include "render/frame/frame_context.h"

namespace detip::native::render::frame {

// The records after this one see its view; the pass's own view is set again for the next producer's records.
bool ViewWork::Record(FrameContext& context) const {
  context.view = &view_;
  return true;
}

}  // namespace detip::native::render::frame
