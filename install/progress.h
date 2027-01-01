#pragma once

// How far a run is, for a program that started the installer and shows it (--progress; the game's launcher, app/launcher). On
// top of what the run prints for a person it then writes lines of its own:
//
//   @progress <percent> <what it is doing>     whenever either has changed
//   @finished <exit code>                      last; a run that ends without it was stopped or failed on the way
//
// A run is a row of stages, each with its share of the time a whole install takes.

#include <string>
#include <string_view>

namespace detip::install {

class Progress {
 public:
  explicit Progress(bool on) : on_(on) {}

  // The next stage: what it does, for the player, and the share of the run it takes. The one before is done.
  void Begin(std::string_view doing, double share);
  // How much of the stage is done, 0 to 1.
  void Update(double done);
  bool on() const { return on_; }

  static void PrintFinished(int exit_code);

 private:
  void Print(double done);

  bool on_ = false;
  std::string doing_;
  double before_ = 0.0;  // the shares of the stages done
  double share_ = 0.0;   // this stage's
  int printed_ = -1;     // the percentage written last for this stage
};

}  // namespace detip::install
