#include "game/modding/ui/stage/stage_pieces.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <numbers>
#include <optional>
#include <utility>

#include "ml/ml_d3dx.h"

namespace detip::native::modding::ui {

namespace {

using fabric::content::MatrixOf;
using fabric::ui::StagePiece;
using fabric::ui::Vec3;
using Kind = StagePiece::Kind;

constexpr float kSmallestScale = 0.001f;
constexpr ml::mlMtx44 kIdentity{{{1.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 1.0f}}};

ml::mlMtx44 GameMatrixOf(const fabric::content::Transform& transform) {
  const std::array<float, 16> matrix = MatrixOf(transform);
  ml::mlMtx44 out;
  static_assert(sizeof(out) == sizeof(matrix));
  std::memcpy(&out, matrix.data(), sizeof(out));
  return out;
}

ml::mlRot_s RotationOf(const ml::mlMtx44& matrix) {
  std::array<float, 16> values;
  std::memcpy(values.data(), &matrix, sizeof(matrix));
  const fabric::content::Transform transform = fabric::content::TransformOf(values);
  constexpr double kRadians = std::numbers::pi / 180.0;
  return {static_cast<float>(transform.rotation[0] * kRadians), static_cast<float>(transform.rotation[1] * kRadians), static_cast<float>(transform.rotation[2] * kRadians)};
}

// An effect is scaled by the mean of the three, as the game's component scales one (emitter_component.cpp).
float MeanScale(const ml::mlMtx44& matrix) { return std::max((LengthOf(matrix, 0) + LengthOf(matrix, 1) + LengthOf(matrix, 2)) / 3.0f, kSmallestScale); }

// Whether what is shown of one is what is to be shown of the other, wherever each is.
bool ShowsAs(const StagePiece& a, const StagePiece& b) { return a.kind == b.kind && a.item == b.item && a.clip == b.clip && a.material == b.material; }

void Grow(Vec3* low, Vec3* high, const Vec3& place, bool first) {
  *low = first ? place : Vec3{std::min(low->x, place.x), std::min(low->y, place.y), std::min(low->z, place.z)};
  *high = first ? place : Vec3{std::max(high->x, place.x), std::max(high->y, place.y), std::max(high->z, place.z)};
}

}  // namespace

void PiecesOnStage::Set(std::vector<StagePiece> pieces) {
  std::vector<Shown> shown(pieces.size());
  for (size_t i = 0; i < pieces.size(); ++i) {
    if (i < asked_.size() && ShowsAs(pieces[i], asked_[i])) {
      shown[i] = std::move(shown_[i]);
      continue;
    }
    shown[i].place = kIdentity;
    const bool has_files = pieces[i].kind == Kind::kModel || pieces[i].kind == Kind::kEffect;
    shown[i].open = !has_files;
    if (has_files) {
      std::vector<std::string> files{pieces[i].item};
      if (!pieces[i].clip.empty()) {
        files.push_back(pieces[i].clip);
      }
      shown[i].files.Read(std::move(files));
    }
  }
  shown_ = std::move(shown);
  asked_ = std::move(pieces);
}

bool PiecesOnStage::Open() {
  bool any = false;
  for (size_t i = 0; i < asked_.size(); ++i) {
    if (!shown_[i].open && shown_[i].files.here()) {
      Open(asked_[i], shown_[i]);
      any = true;
    }
  }
  return any;
}

void PiecesOnStage::Open(const StagePiece& piece, Shown& shown) {
  shown.open = true;
  if (piece.kind == Kind::kEffect) {
    shown.effect = EffectOnStage::Open(piece.item, &shown.why);
    return;
  }
  shown.model = ModelOnStage::Open(piece.item, &shown.why);
  if (shown.model != nullptr) {
    shown.model->PutOn(piece.material, &shown.why);
    if (!piece.clip.empty()) {
      shown.model->Play(piece.clip, &shown.why);
    }
  }
}

bool PiecesOnStage::ready() const { return std::ranges::all_of(shown_, &Shown::open); }

bool PiecesOnStage::Moves() const {
  return std::ranges::any_of(shown_, [](const Shown& shown) { return shown.effect != nullptr || (shown.model != nullptr && shown.model->Moves()); });
}

bool PiecesOnStage::OnBone(size_t piece) const {
  int at = static_cast<int>(piece);
  while (at >= 0 && asked_[static_cast<size_t>(at)].kind != Kind::kBone) {
    at = asked_[static_cast<size_t>(at)].on;
  }
  return at >= 0;
}

// The model a bone is of is the one its piece hangs on when that is one with an animation, else the stage's own; without the
// bone the piece is where it would be on none (bone_component.cpp).
ml::mlMtx44 PiecesOnStage::PlaceOn(const StagePiece& piece, const ModelOnStage* model) const {
  const Shown* const above = piece.on >= 0 ? &shown_[static_cast<size_t>(piece.on)] : nullptr;
  ml::mlMtx44 parent = above != nullptr ? above->place : kIdentity;
  if (piece.kind == Kind::kBone) {
    const bool of_piece = above != nullptr && above->model != nullptr;
    const ModelOnStage* const boned = of_piece ? above->model.get() : model;
    if (const std::optional<ml::mlMtx44> bone = boned != nullptr ? boned->PlaceOfBone(piece.item) : std::nullopt) {
      const std::array<Vec3, 3> axes = AxesOf(*bone);
      for (int axis = 0; axis < 3; ++axis) {
        // The scale a species is drawn at is no part of what hangs on it; that of a mod's own model is.
        const float length = of_piece ? LengthOf(*bone, axis) : 1.0f;
        const Vec3 along = (piece.turns ? axes[static_cast<size_t>(axis)] : Vec3{kIdentity.m[axis][0], kIdentity.m[axis][1], kIdentity.m[axis][2]}) * length;
        parent.m[axis][0] = along.x;
        parent.m[axis][1] = along.y;
        parent.m[axis][2] = along.z;
      }
      std::memcpy(parent.m[3], bone->m[3], sizeof(parent.m[3]));
    }
  }
  ml::mlMtx44 place = GameMatrixOf(piece.at);
  return *d3dx::D3DXMatrixMultiply(&place, &place, &parent);
}

void PiecesOnStage::Pose(const ModelOnStage* on, float seconds) {
  for (size_t i = 0; i < asked_.size(); ++i) {
    Shown& shown = shown_[i];
    shown.place = PlaceOn(asked_[i], on);
    if (shown.model != nullptr) {
      shown.model->PutAt(shown.place);
      shown.model->Pose(seconds);
    }
    if (shown.effect != nullptr) {
      // Another way is another start, so one that follows a bone plays the way that was turned at first.
      if (!std::exchange(shown.turned, true) || !OnBone(i)) {
        shown.effect->Turn(RotationOf(shown.place));
      }
      shown.effect->Tick(seconds);
    }
  }
}

void PiecesOnStage::DrawOpaque(const StageView& view) {
  for (Shown& shown : shown_) {
    if (shown.model != nullptr) {
      shown.model->DrawOpaque(view);
    }
  }
}

void PiecesOnStage::DrawTransparent() {
  for (Shown& shown : shown_) {
    if (shown.model != nullptr) {
      shown.model->DrawTransparent();
    }
  }
}

void PiecesOnStage::DrawEffects(const StageView& view, bool after) {
  for (Shown& shown : shown_) {
    if (shown.effect != nullptr) {
      const StageView from = view.From(PlaceOf(shown.place), MeanScale(shown.place));
      const BorrowedGame borrowed(&from);
      shown.effect->Draw(from, after);
    }
  }
}

std::vector<fabric::ui::StagePlace> PiecesOnStage::Places() const {
  std::vector<fabric::ui::StagePlace> places;
  places.reserve(shown_.size());
  for (const Shown& shown : shown_) {
    places.push_back({.place = PlaceOf(shown.place), .axes = AxesOf(shown.place), .why = shown.why});
  }
  return places;
}

bool PiecesOnStage::Box(Vec3* low, Vec3* high) const {
  bool any = false;
  const auto add = [&](const Vec3& place) {
    Grow(low, high, place, !any);
    any = true;
  };
  // A light is only a place beside something, and as far as it reaches when there is nothing else to look at.
  const bool lights_alone = std::ranges::none_of(shown_, [](const Shown& shown) { return shown.model != nullptr || shown.effect != nullptr; });
  for (size_t i = 0; i < shown_.size(); ++i) {
    const Shown& shown = shown_[i];
    if (asked_[i].kind == Kind::kLight) {
      const float side = lights_alone ? asked_[i].range : 0.0f;
      add(PlaceOf(shown.place) - Vec3{side, side, side});
      add(PlaceOf(shown.place) + Vec3{side, side, side});
    }
    const fabric::ui::StageModel* const about = shown.model != nullptr ? &shown.model->about() : shown.effect != nullptr ? &shown.effect->about() : nullptr;
    for (int corner = 0; about != nullptr && corner < 8; ++corner) {
      add(Moved(shown.place, {corner & 1 ? about->high.x : about->low.x, corner & 2 ? about->high.y : about->low.y, corner & 4 ? about->high.z : about->low.z}));
    }
  }
  return any;
}

}  // namespace detip::native::modding::ui
