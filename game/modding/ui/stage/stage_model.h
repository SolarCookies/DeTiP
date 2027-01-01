#pragma once

// A model of the game's on a stage: an instance of its own, posed by an animation of the game's, drawn by the game's model
// draws in the journal's three passes. The game thread.

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "fabric/ui/stage.h"
#include "game/anim/anim_types.h"
#include "game/avatar/avatar_types.h"
#include "game/db/db_types.h"
#include "game/gl/gl_model_types.h"
#include "game/modding/ui/stage/stage_view.h"
#include "game/modding/variants/variant_look_maker.h"
#include "game/rendermanager/rendermanager.h"

namespace detip::native::modding::ui {

class ModelOnStage {
 public:
  // An asset of the game's by its name. None with why when it can't be opened.
  static std::unique_ptr<ModelOnStage> Open(const std::string& name, std::string* why);
  ~ModelOnStage();
  ModelOnStage(const ModelOnStage&) = delete;
  ModelOnStage& operator=(const ModelOnStage&) = delete;

  const fabric::ui::StageModel& about() const { return about_; }
  // Where it stands, turned and scaled; as it was made until then. Its bones, locators and volumes are there too.
  void PutAt(const ml::mlMtx44& place);
  // At the origin and that large, its box in what is known of it too.
  void ScaleTo(float scale);
  const ml::mlMtx44& place() const { return place_; }
  void ShowPart(size_t part, bool shown) { about_.parts[part].shown = shown; }
  void SetSwitch(size_t which, int state);
  bool SetTexture(size_t slot, const std::string& name, std::string* why);
  void SetColour(std::string_view name);
  const std::string& colour() const { return colour_; }
  // One of the ways a thing looks, whose textures are opened here. What of it can't be had is said in why.
  void Dress(const fabric::ui::ThingLook& look, std::string* why);
  // A mod's material by its path, or its own looks for an empty one. False with why.
  bool PutOn(const std::string& material, std::string* why);
  void SetShape(size_t shape, float value);

  // An animation in place of the one it plays. False with why for one that isn't there or isn't for this model.
  bool Play(const std::string& clip, std::string* why);
  void Stop();
  fabric::ui::StageClip& clip() { return clip_; }
  const fabric::ui::StageClip& clip() const { return clip_; }
  void Seek(float position);

  // Whether it moves by itself.
  bool Moves() const { return clip_.playing && mixer_ != nullptr; }
  // Poses it, `seconds` on from the last time, then draws the opaque part of it and the rest, between which a stage draws
  // what lies behind glass and fur. Within a picture's pass and borrowed workspaces.
  void Pose(float seconds);
  // Another's pose as its own, and where that one stands, which was posed before it: how an accessory is worn. Only for one
  // that fits, which has the other's skeleton.
  void PoseAs(const ModelOnStage& wearer, float seconds);
  bool FitsOn(const ModelOnStage& wearer) const;
  void DrawOpaque(const StageView& view);
  void DrawTransparent();

  std::vector<fabric::ui::StageBone> Bones() const;
  std::vector<fabric::ui::StageLocator> Locators() const;
  std::vector<fabric::ui::StageVolume> Volumes() const;
  // Where a bone is, by its name whatever its case, or its number ("#12"); none without it or without an animation, which
  // is what names the bones.
  std::optional<ml::mlMtx44> PlaceOfBone(std::string_view bone) const;

 private:
  explicit ModelOnStage(model::modelInst_s* draw);
  void Describe(const std::string& name);
  void AddParts();
  void AddSwitches();
  // What its switches are now, which an animation may have set, and the parts they leave on.
  void ReadSwitches();
  void AddTextures(const std::string& name);
  std::string UsualColour() const;
  // What follows its pose: its cloth, and the clock its draws go by.
  void Settle(float seconds);
  const skeleton::skeleton* Skeleton() const;
  void FillState(const StageView& view);
  void DrawPass(uint32_t pass);
  const db::dbModelRuntime_s& runtime() const;
  // The matrices it was last posed with, one a joint; null for a model that has none.
  const ml::mlMtx44* Matrices() const;
  const anim::animPose_s* Posed() const;

  model::modelInst_s* draw_;
  fabric::ui::StageModel about_;
  fabric::ui::Vec3 low_, high_;  // its box as it was made
  std::vector<uint16_t> part_nodes_;  // the draw node of each part
  std::string colour_;
  std::vector<std::string> usual_textures_;  // what the game puts in each slot, empty for the model's own
  std::shared_ptr<const variants::MadeLook> painted_;  // a mod's look over its textures, null for none
  ml::mlMtx44 place_;
  ml::mlMtx44 inverse_;
  ml::mlVec scale_{1.0f, 1.0f, 1.0f};

  anim::animMixer_s* mixer_ = nullptr;
  fabric::ui::StageClip clip_;
  avatar::avatarModelMembrane_s membranes_{};

  // What its draws are recorded with. It stays where it is: the renderer knows a tick's lights by it.
  std::unique_ptr<rendermanager::rendermanagerGlobalState_s> state_;
  uint32_t pose_ = 0;  // the buffer it was last posed in
};

}  // namespace detip::native::modding::ui
