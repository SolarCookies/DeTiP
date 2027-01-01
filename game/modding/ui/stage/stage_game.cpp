#include "game/modding/ui/stage/stage_game.h"

#include <algorithm>
#include <chrono>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "fabric/names.h"

#include "game/modding/ui/stage/stage_effect.h"
#include "game/modding/ui/stage/stage_files.h"
#include "game/modding/ui/stage/stage_model.h"
#include "game/modding/ui/stage/stage_picture.h"
#include "game/modding/ui/stage/stage_pieces.h"
#include "game/modding/ui/stage/stage_view.h"
#include "platform/platform_log.h"

namespace detip::native::modding::ui {

namespace {

using namespace fabric::ui;

constexpr float kSettles = 0.75f;        // a still model is drawn for this long after a change: its fur and its cloth come to rest
constexpr float kTexturesArrive = 4.0f;  // and for this long after it was opened, as its textures come in
constexpr float kLongestStep = 0.1f;
constexpr double kLongDraw = 50.0;       // milliseconds of a frame that are worth a line in the log
constexpr float kNarrowest = 0.1f;       // and a thing is taken to be at least this wide
constexpr float kFloorCells = 10.0f;     // the cells of the floor a thing is about as wide as, at least

// Something asked for that is done once its files are read; asked for again, the last counts.
template <typename What>
class Wanted {
 public:
  void Ask(What what, std::vector<std::string> files) {
    what_ = std::move(what);
    files_.Read(std::move(files));
  }
  void Forget() { what_.reset(); }
  // Once, when it can be done.
  std::optional<What> Take() { return what_ && files_.here() ? std::exchange(what_, std::nullopt) : std::nullopt; }

 private:
  std::optional<What> what_;
  FilesAhead files_;
};

// An accessory on the model, or on its way.
struct Accessory {
  std::unique_ptr<ModelOnStage> model;
  FilesAhead files;
  bool open = false;  // or can't be opened
};

// The side of a floor's cell for a thing that wide: a tenth of it, rounded to 1, 2 or 5 of its decimal place.
float CellFor(float width) {
  float cell = 0.01f;
  const float wanted = width / kFloorCells;
  constexpr float kSteps[] = {2.0f, 2.5f, 2.0f};
  for (size_t i = 0; cell < wanted; ++i) {
    cell *= kSteps[i % std::size(kSteps)];
  }
  return cell;
}

class GameStage final : public Stage {
 public:
  ~GameStage() override {
    const BorrowedGame borrowed;
    Clear();
  }

  void ShowModel(std::string_view name) override { Show(name, Shows::kModel); }
  void ShowEffect(std::string_view name) override { Show(name, Shows::kEffect); }
  void ShowPieces() override { Show({}, Shows::kPieces); }
  State state() const override { return state_; }
  const std::string& why() const override { return why_; }

  const StageModel& model() const override {
    static const StageModel kNone;
    return model_ ? model_->about() : effect_ ? effect_->about() : shows_ == Shows::kPieces ? around_ : kNone;
  }

  void ShowPart(size_t part, bool shown) override {
    if (model_) {
      model_->ShowPart(part, shown);
      Changed();
    }
  }

  void SetSwitch(size_t which, int state) override {
    if (model_) {
      model_->SetSwitch(which, state);
      Changed();
    }
  }

  void SetTexture(size_t slot, std::string_view name) override {
    if (slot >= textures_.size()) {
      textures_.resize(slot + 1);
    }
    textures_[slot].Ask(std::string(name), {std::string(name)});
  }

  void SetScale(float scale) override {
    scale_ = scale;
    if (model_) {
      model_->ScaleTo(scale);
      Changed();
    }
  }

  void Dress(const ThingLook& look) override {
    std::vector<std::string> files;
    for (const auto& [slot, texture] : look.textures) {
      files.push_back(texture);
    }
    look_as_.Ask(look, std::move(files));
  }

  void SetColour(std::string_view name) override {
    if (model_) {
      model_->SetColour(name);
      Changed();
    }
  }

  std::string_view colour() const override { return model_ ? std::string_view(model_->colour()) : std::string_view(); }

  void SetShape(size_t shape, float value) override {
    if (model_) {
      model_->SetShape(shape, value);
      Changed();
    }
  }

  void Wear(std::string_view accessory) override {
    if (WornAt(accessory) < worn_.size()) {
      return;
    }
    worn_.push_back({.model = std::string(accessory)});
    accessories_.emplace_back().files.Read({std::string(accessory)});
  }

  void TakeOff(std::string_view accessory) override {
    if (const size_t at = WornAt(accessory); at < worn_.size()) {
      const BorrowedGame borrowed;
      worn_.erase(worn_.begin() + static_cast<ptrdiff_t>(at));
      accessories_.erase(accessories_.begin() + static_cast<ptrdiff_t>(at));
      Changed();
    }
  }

  void SetWornColour(std::string_view accessory, std::string_view colour) override {
    if (const size_t at = WornAt(accessory); at < worn_.size() && accessories_[at].model != nullptr) {
      accessories_[at].model->SetColour(colour);
      worn_[at].colour = colour;
      Changed();
    }
  }

  const std::vector<StageWorn>& worn() const override { return worn_; }

  void SetPieces(std::vector<StagePiece> pieces) override {
    const BorrowedGame borrowed;
    pieces_.Set(std::move(pieces));
    Changed();
  }

  const std::vector<StagePiece>& pieces() const override { return pieces_.asked(); }
  std::vector<StagePlace> Places() const override { return pieces_.Places(); }

  void Play(std::string_view clip) override { clip_.Ask(std::string(clip), clip.empty() ? std::vector<std::string>() : std::vector<std::string>{std::string(clip)}); }

  const StageClip& clip() const override {
    static const StageClip kNone;
    return model_ ? model_->clip() : kNone;
  }

  void SetPlaying(bool playing) override {
    if (model_) {
      model_->clip().playing = playing;
      Changed();
    }
  }

  void SetSpeed(float speed) override {
    if (model_) {
      model_->clip().speed = speed;
    }
  }

  void Seek(float position) override {
    if (model_) {
      model_->Seek(position);
      Changed();
    }
  }

  std::vector<StageBone> Bones() const override { return model_ ? model_->Bones() : std::vector<StageBone>(); }
  std::vector<StageLocator> Locators() const override { return model_ ? model_->Locators() : std::vector<StageLocator>(); }
  std::vector<StageVolume> Volumes() const override { return model_ ? model_->Volumes() : std::vector<StageVolume>(); }
  uint32_t Particles() const override { return effect_ ? effect_->particles() : 0; }

  void Restart() override {
    if (effect_) {
      const BorrowedGame borrowed;
      effect_->Restart();
    }
  }

  fabric::ui::StagePicture Draw(float seconds, ImVec2 size, const StageLook& look) override {
    using Clock = std::chrono::steady_clock;
    const auto since = [](Clock::time_point start) { return std::chrono::duration<double, std::milli>(Clock::now() - start).count(); };
    const Clock::time_point start = Clock::now();
    seconds = std::min(seconds, kLongestStep);
    if (state_ == State::kReading) {
      Open();
    }
    if (state_ != State::kReady && shows_ != Shows::kPieces) {
      return {};
    }
    TakeWhatWasRead();
    const double opening = since(start);
    const bool moves = effect_ != nullptr || (model_ != nullptr && model_->Moves()) || pieces_.Moves();
    const bool still = !moves && settles_ <= 0.0f && look == look_ && size.x == size_.x && size.y == size_.y;
    if (still && picture_.drawn()) {
      return picture_.Shown();
    }
    settles_ = std::max(settles_ - seconds, 0.0f);
    uint32_t width = 0;
    uint32_t height = 0;
    if (!picture_.Fit(size, &width, &height)) {
      return {};
    }
    const double fitting = since(start) - opening;
    look_ = look;
    size_ = size;
    Record(StageView(look, width, height), seconds);
    if (const double all = since(start); all >= kLongDraw) {
      platform::LogInfo("mods: a stage took {:.0f} ms of a frame with {}: {:.0f} opening what was read, {:.0f} making its picture, {:.0f} drawing", all, name_, opening, fitting, all - opening - fitting);
    }
    return picture_.Shown();
  }

  void Copy(std::function<void(std::optional<Image>)> done) override { picture_.Copy(std::move(done)); }

 private:
  enum class Shows : uint8_t { kModel, kEffect, kPieces };

  void Clear() {
    model_.reset();
    effect_.reset();
    accessories_.clear();
    worn_.clear();
    pieces_.Set({});
  }

  void Show(std::string_view name, Shows shows) {
    {
      const BorrowedGame borrowed;
      Clear();
    }
    name_ = name;
    shows_ = shows;
    scale_ = 1.0f;
    around_ = {};
    clip_.Forget();
    look_as_.Forget();
    textures_.clear();
    why_.clear();
    state_ = State::kReading;
    if (shows != Shows::kPieces) {
      files_.Read({name_});
    }
  }

  // Once its files were read.
  void Open() {
    if (shows_ == Shows::kPieces) {
      OpenAround();
      return;
    }
    if (!files_.here()) {
      return;
    }
    const auto start = std::chrono::steady_clock::now();
    const BorrowedGame borrowed;
    if (shows_ == Shows::kEffect) {
      effect_ = EffectOnStage::Open(name_, &why_);
    } else {
      model_ = ModelOnStage::Open(name_, &why_);
    }
    state_ = model_ || effect_ ? State::kReady : State::kFailed;
    if (model_) {
      model_->ScaleTo(scale_);
    }
    platform::LogInfo("mods: a stage opened {} in {:.0f} ms", name_, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
    Changed(kTexturesArrive);
  }

  // The pieces alone: ready once each is there, so that they are looked at all together.
  void OpenAround() {
    if (!pieces_.ready()) {
      return;
    }
    const BorrowedGame borrowed;
    pieces_.Pose(nullptr, 0.0f);
    pieces_.Box(&around_.low, &around_.high);
    state_ = State::kReady;
    Changed(kTexturesArrive);
  }

  // What was asked for since the last picture and is read by now.
  void TakeWhatWasRead() {
    const BorrowedGame borrowed;
    if (pieces_.Open()) {
      Changed(kTexturesArrive);
    }
    if (model_ == nullptr) {
      return;
    }
    if (const std::optional<ThingLook> look = look_as_.Take()) {
      why_.clear();
      model_->Dress(*look, &why_);
      Changed(kTexturesArrive);
    }
    for (size_t slot = 0; slot < textures_.size(); ++slot) {
      if (const std::optional<std::string> texture = textures_[slot].Take(); texture && slot < model_->about().textures.size()) {
        why_.clear();
        model_->SetTexture(slot, *texture, &why_);
        Changed(kTexturesArrive);
      }
    }
    if (const std::optional<std::string> clip = clip_.Take()) {
      why_.clear();
      if (clip->empty()) {
        model_->Stop();
      } else {
        model_->Play(*clip, &why_);
      }
      Changed();
    }
    for (size_t i = 0; i < accessories_.size(); ++i) {
      if (!accessories_[i].open && accessories_[i].files.here()) {
        PutOn(accessories_[i], worn_[i]);
        Changed(kTexturesArrive);
      }
    }
  }

  void PutOn(Accessory& accessory, StageWorn& worn) {
    accessory.open = true;
    accessory.model = ModelOnStage::Open(worn.model, &worn.why);
    if (accessory.model != nullptr && !accessory.model->FitsOn(*model_)) {
      worn.why = worn.model + " is made for another skeleton";
      accessory.model.reset();
    }
    if (accessory.model != nullptr) {
      worn.colours = accessory.model->about().colours;
      worn.colour = accessory.model->colour();
    }
  }

  size_t WornAt(std::string_view accessory) const { return static_cast<size_t>(std::ranges::find_if(worn_, [accessory](const StageWorn& one) { return fabric::Same(one.model, accessory); }) - worn_.begin()); }

  void Changed(float settles = kSettles) { settles_ = std::max(settles_, settles); }

  void Record(const StageView& view, float seconds) {
    const BorrowedGame borrowed(&view);
    std::vector<ModelOnStage*> models;
    if (model_) {
      model_->Pose(seconds);
      models.push_back(model_.get());
      for (const Accessory& accessory : accessories_) {
        if (accessory.model != nullptr) {
          accessory.model->PoseAs(*model_, seconds);
          models.push_back(accessory.model.get());
        }
      }
    }
    if (effect_) {
      effect_->Tick(seconds);
    }
    pieces_.Pose(model_.get(), seconds);
    if (shows_ == Shows::kPieces) {
      pieces_.Box(&around_.low, &around_.high);
    }
    if (!picture_.Begin(view)) {
      return;
    }
    for (ModelOnStage* const model : models) {
      model->DrawOpaque(view);
    }
    pieces_.DrawOpaque(view);
    if (look_.floor) {
      const Vec3 size = model().high - model().low;
      DrawFloor(view, CellFor(std::max({size.x, size.z, kNarrowest})));
    }
    pieces_.DrawEffects(view, false);
    for (ModelOnStage* const model : models) {
      model->DrawTransparent();
    }
    pieces_.DrawTransparent();
    pieces_.DrawEffects(view, true);
    if (effect_) {
      effect_->Draw(view, false);
      effect_->Draw(view, true);
    }
    picture_.End();
  }

  State state_ = State::kEmpty;
  std::string name_;
  Shows shows_ = Shows::kModel;
  FilesAhead files_;
  std::string why_;
  float scale_ = 1.0f;
  float settles_ = 0.0f;
  std::unique_ptr<ModelOnStage> model_;
  std::unique_ptr<EffectOnStage> effect_;
  std::vector<Accessory> accessories_;
  std::vector<StageWorn> worn_;  // of each
  PiecesOnStage pieces_;
  StageModel around_;  // the pieces' box, when they are all there is
  Wanted<std::string> clip_;
  Wanted<ThingLook> look_as_;
  std::vector<Wanted<std::string>> textures_;  // by slot
  PictureTarget picture_;
  StageLook look_;  // the picture's
  ImVec2 size_;
};

}  // namespace

std::unique_ptr<fabric::ui::Stage> MakeStage() { return std::make_unique<GameStage>(); }

}  // namespace detip::native::modding::ui
