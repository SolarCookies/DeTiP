#pragma once

// A stage: one of the game's models or effects drawn by the game's own renderer into a picture of its own, for a viewport
// (viewport.h) to show and turn (docs/native_fabric_ui.md, Viewports). The windows know only this interface; the program
// makes the stages (Program::make_stage). The world the player is in is not part of it and never changes for it.
//
// Places are in the model's own space: y is up and the model stands on the origin.

#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <imgui.h>

#include "fabric/content/content.h"
#include "fabric/ui/program.h"

namespace detip::native::fabric::ui {

struct Vec3 {
  float x = 0.0f;
  float y = 0.0f;
  float z = 0.0f;

  friend bool operator==(const Vec3&, const Vec3&) = default;
  friend Vec3 operator+(const Vec3& a, const Vec3& b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
  friend Vec3 operator-(const Vec3& a, const Vec3& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
  friend Vec3 operator*(const Vec3& a, float by) { return {a.x * by, a.y * by, a.z * by}; }
};

float Dot(const Vec3& a, const Vec3& b);
Vec3 Cross(const Vec3& a, const Vec3& b);
float LengthOf(const Vec3& a);

// How a stage is looked at: from where, how it's lit and what is around it. Angles are in radians.
struct StageLook {
  Vec3 target;
  float distance = 5.0f;
  float yaw = 0.6f;     // around the target, 0 in front of it
  float pitch = 0.25f;  // above it
  float light_yaw = 0.9f;  // where the light comes from, as the camera's
  float light_pitch = 0.9f;
  float light = 1.0f;  // how strong it is, 1 the game's own
  bool floor = true;

  friend bool operator==(const StageLook&, const StageLook&) = default;
};

// Looks at a box from where the camera is, all of it in a picture whose width is `aspect` of its height.
void LookAt(StageLook& look, const Vec3& low, const Vec3& high, float aspect);

// The camera a look makes. What is drawn over a picture is projected with the same one.
struct StageCamera {
  static constexpr float kFieldOfView = 40.0f;  // degrees, top to bottom

  explicit StageCamera(const StageLook& look);
  // A place on a picture of that size, from its top left; false for one behind the camera.
  bool Project(const Vec3& place, ImVec2 size, ImVec2* at) const;
  // How far a place moves for one step on a picture that high, at the target's distance.
  float StepAtTarget(float height) const;

  Vec3 eye, right, up, back;
  float distance, near_plane, far_plane;
};

// The direction from a target to something at those angles around it.
Vec3 DirectionOf(float yaw, float pitch);

// What a model has, known once it is ready.
struct StageModel {
  struct Part {
    std::string name;
    uint32_t triangles = 0;
    bool fur = false;
    bool shown = true;
    bool on = true;      // as the model's switches are now
    std::string needs;   // the switches that must be so for it, empty for a part that is always on
  };
  // A model turns parts of itself on and off by numbered switches: a grown pinata and a small far away one, a piece that breaks off.
  struct Switch {
    uint32_t id = 0;
    int state = 0;
    int most = 1;
  };
  struct Texture {
    std::string slot;  // the name the model binds it by
    std::string item;  // the library item it is, empty for one only this model has
    std::string shown;  // the library item put in its place, empty for its own
  };
  struct Weight {
    std::string name;
    float value = 0.0f;
  };

  Vec3 low, high;  // its box
  uint32_t joints = 0;
  std::vector<Part> parts;
  std::vector<Switch> switches;
  std::vector<Texture> textures;
  std::vector<std::string> colours;  // the variants its material has colours for
  std::vector<Weight> shapes;        // its blend shapes
};

// What is drawn over a model, where it is in the pose it was last drawn in.
struct StageBone {
  std::string name;
  int parent = -1;
  Vec3 place;
};

struct StageLocator {
  std::string name;
  int joint = -1;
  Vec3 place;
  std::array<Vec3, 3> axes;
};

// A sphere, or a cylinder from one end to the other.
struct StageVolume {
  std::string name;
  Vec3 from, to;
  float radius = 0.0f;
};

// The animation being played.
struct StageClip {
  std::string name;
  float seconds = 0.0f;  // its length
  uint32_t frames = 0;
  uint32_t joints = 0;
  float position = 0.0f;  // 0 to 1
  float speed = 1.0f;
  bool playing = true;
};

// An accessory the model has on: a model of its own that moves with it.
struct StageWorn {
  std::string model;                 // the library item
  std::vector<std::string> colours;  // those it comes in, known once it is on
  std::string colour;
  std::string why;                   // why it isn't on, empty while it is read and when it is
};

// Something hung on what a stage shows, as a mod's components are: where it stands or on one of its bones, and with it
// when that moves.
struct StagePiece {
  enum class Kind : uint8_t { kPlace, kBone, kModel, kEffect, kLight };

  std::string name;
  Kind kind = Kind::kPlace;
  int on = -1;            // the piece it hangs on, one before it in the list; -1 for the model itself
  content::Transform at;  // from there
  std::string item;       // the model's or the effect's library item, or the bone's name
  std::string clip;       // a model's animation, empty for none
  std::string material;   // a model's, by its asset's path, empty for its own looks
  bool turns = true;      // a bone's: whether what hangs on it turns with it
  Vec3 colour{1.0f, 1.0f, 1.0f};  // a light's
  float range = 0.0f;
  std::string note;  // what of it a stage doesn't show, or the game doesn't do, a sentence

  friend bool operator==(const StagePiece&, const StagePiece&) = default;
};

// Where a piece is now.
struct StagePlace {
  Vec3 place;
  std::array<Vec3, 3> axes;
  std::string why;  // why there is nothing to see of it, empty when there is, and for one that is only a place
};

struct StagePicture {
  ImTextureID texture = ImTextureID_Invalid;
  ImVec2 used{1.0f, 1.0f};  // the part of the texture the picture covers, from its top left
};

class Stage {
 public:
  enum class State : uint8_t { kEmpty, kReading, kReady, kFailed };

  virtual ~Stage() = default;

  // Puts a model or an effect of the game's on the stage by its name, in place of all that is there. Its files are
  // read on another thread, so it takes a few frames to be ready.
  virtual void ShowModel(std::string_view name) = 0;
  virtual void ShowEffect(std::string_view name) = 0;
  // Nothing but the pieces hung on it (SetPieces), which model() then has the box of.
  virtual void ShowPieces() = 0;
  virtual State state() const = 0;
  virtual const std::string& why() const = 0;  // of kFailed, and of an animation that does not fit

  // The model's; empty for an effect.
  virtual const StageModel& model() const = 0;
  virtual void ShowPart(size_t part, bool shown) = 0;
  virtual void SetSwitch(size_t which, int state) = 0;
  // Another of the game's textures in a slot, or its own again for an empty name. It is seen once it is read.
  virtual void SetTexture(size_t slot, std::string_view name) = 0;
  // How large the model is, 1 as it was made. Its box and all its places are as large.
  virtual void SetScale(float scale) = 0;
  // One of the ways a thing looks, in place of the last: its colour, its textures and what a mod paints over them.
  virtual void Dress(const ThingLook& look) = 0;
  // One of model().colours.
  virtual void SetColour(std::string_view name) = 0;
  virtual std::string_view colour() const = 0;
  // A blend shape's weight, for as long as no animation sets it.
  virtual void SetShape(size_t shape, float value) = 0;

  // Accessories made for the model's body, by their models. Each is known as worn from here on, and seen once it is read.
  virtual void Wear(std::string_view accessory) = 0;
  virtual void TakeOff(std::string_view accessory) = 0;
  virtual void SetWornColour(std::string_view accessory, std::string_view colour) = 0;
  virtual const std::vector<StageWorn>& worn() const = 0;

  // What hangs on it, in place of all that did. Those that are as they were go on as they are.
  virtual void SetPieces(std::vector<StagePiece> pieces) = 0;
  virtual const std::vector<StagePiece>& pieces() const = 0;
  virtual std::vector<StagePlace> Places() const = 0;  // of each of them

  // An animation by its name, over and over; an empty name stops it and leaves the model as it was made. It is read on
  // another thread first, so the one before plays on until it is there.
  virtual void Play(std::string_view clip) = 0;
  virtual const StageClip& clip() const = 0;
  virtual void SetPlaying(bool playing) = 0;
  virtual void SetSpeed(float speed) = 0;
  virtual void Seek(float position) = 0;

  virtual std::vector<StageBone> Bones() const = 0;  // known while an animation is played: the model does not name them
  virtual std::vector<StageLocator> Locators() const = 0;
  virtual std::vector<StageVolume> Volumes() const = 0;

  // The particles alive now, of an effect.
  virtual uint32_t Particles() const = 0;
  virtual void Restart() = 0;

  // The stage seen so, `size` pixels large. It is drawn again only when something of it moved or changed since the last
  // time, and the last picture is given otherwise. None while there is nothing to show.
  virtual StagePicture Draw(float seconds, ImVec2 size, const StageLook& look) = 0;
  // The picture as it was last drawn, larger than it was asked for, read back from the graphics card a few frames later.
  // `done` is called once, on another thread: with none when something of it was left out, as what draws it is still being
  // made ready, or when it can't be had. It is never called when the program ends first.
  virtual void Copy(std::function<void(std::optional<Image>)> done) = 0;
};

}  // namespace detip::native::fabric::ui
