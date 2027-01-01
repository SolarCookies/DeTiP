#include "install/progress.h"

#include <algorithm>

#include "install/output.h"

namespace detip::install {

void Progress::Begin(std::string_view doing, double share) {
  before_ += share_;
  share_ = share;
  doing_ = doing;
  printed_ = -1;
  Print(0.0);
}

void Progress::Update(double done) {
  Print(done);
}

void Progress::PrintFinished(int exit_code) {
  Say("@finished %d\n", exit_code);
}

void Progress::Print(double done) {
  const int percent = std::clamp(int((before_ + share_ * std::clamp(done, 0.0, 1.0)) * 100.0), 0, 100);
  if (!on_ || percent == printed_) return;
  printed_ = percent;
  Say("@progress %d %s\n", percent, doing_.c_str());
}

}  // namespace detip::install
