#include <cstdint>
#include <format>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "fabric/content/content.h"
#include "fabric/game_api.h"
#include "game/modding/avatars/avatars.h"
#include "game/modding/names/names.h"
#include "game/modding/names/names_fields.h"

namespace detip::native::modding::names {

namespace {

using fabric::content::BackingRequest;
using fabric::content::Container;
using fabric::content::DeclareBacking;
using fabric::content::DeclareClass;
using fabric::content::DeclareComponent;
using fabric::content::DeclareStruct;
using fabric::content::PropertyDecl;
using fabric::content::PropertyType;
using fabric::content::Transform;

// The cursor's own colours, which its component starts with.
constexpr const char* kYellowTop = "#FF0000";
constexpr const char* kRedTop = "#000000";
constexpr const char* kWedgeBase = "#000600";
constexpr int kWedges = 8;

PropertyDecl Colour(std::string name, std::string colour, std::string help) {
  return {.name = std::move(name), .type = {.type = PropertyType::kString}, .value = std::move(colour), .help = std::move(help)};
}

// The two rings' wedges, each a top and a base of its own.
void AddWedges(std::vector<PropertyDecl>& properties, const std::string& ring, const std::string& top) {
  for (int wedge = 1; wedge <= kWedges; ++wedge) {
    properties.push_back(Colour(std::format("{}_wedge_{}_top", ring, wedge), top, std::format("Advanced: {} wedge {}'s top, \"#RRGGBB\"", ring, wedge)));
    properties.push_back(Colour(std::format("{}_wedge_{}_base", ring, wedge), kWedgeBase, std::format("Advanced: {} wedge {}'s base, \"#RRGGBB\"", ring, wedge)));
  }
}

std::vector<PropertyDecl> CursorColours() {
  std::vector<PropertyDecl> properties = {
      {.name = "applies", .type = {.type = PropertyType::kEnum, .of = "tip.CursorColourApplies"}, .value = std::string("EmptyCursor"), .help = "When it shows: EmptyCursor, only while the cursor holds no tool (a tool keeps its own colours); OverrideTools, over a tool's colours too"},
      {.name = "style", .type = {.type = PropertyType::kEnum, .of = "tip.CursorColourStyle"}, .value = std::string("Basic"), .help = "Basic: the three colours below. Advanced: each wedge's top and base its own, the 32 after them"},
      Colour("yellow_wedge_tops", kYellowTop, "Basic: the yellow wedges' tops, \"#RRGGBB\""),
      Colour("red_wedge_tops", kRedTop, "Basic: the red wedges' tops, \"#RRGGBB\""),
      Colour("every_base", kWedgeBase, "Basic: every wedge's base, \"#RRGGBB\""),
  };
  AddWedges(properties, "red", kRedTop);
  AddWedges(properties, "yellow", kYellowTop);
  return properties;
}

PropertyDecl Push(std::string name) {
  return {.name = std::move(name), .type = {.type = PropertyType::kFloat}, .value = 0.0, .help = "The push it's given as it's made, in units a second; set it from a graph (Set on the component) to push it again: a push that changed is given at once"};
}

// What makes one of the game's own objects for an avatar, which nothing does yet: spawning one is refused, saying so.
void DeclareUnmade(std::string path, std::string for_class, std::string help) {
  DeclareBacking({
      .path = path,
      .help = std::move(help),
      .for_class = std::move(for_class),
      .make = [path](const BackingRequest&) -> uint64_t { throw std::runtime_error(std::format("the game can't make a {} yet", path)); },
      .move = [](uint64_t, const Transform&) {},
      .remove = [](uint64_t) {},
  });
}

}  // namespace

// The game's classes, whose names and defaults a mod's classes take.
void DeclareClasses() {
  DeclareClass({
      .path = "TiP/Object",
      .help = "Any of the game's objects",
      .type = "tip.Object",
  });

  DeclareClass({
      .path = "TiP/Avatar",
      .parent = "TiP/Object",
      .help = "Anything placed in the garden: pinatas, characters, decor, items",
      .type = "tip.Avatar",
      .properties = {
          {.name = "interactable", .type = {.type = PropertyType::kBool}, .value = false, .help = "Whether the player's cursor targets it as it targets the game's own objects: the cursor snaps to it, On Hover Started and On Hover Ended fire, and each of its interact buttons shows its prompt"},
          {.name = "interact_buttons", .type = {.type = PropertyType::kText, .container = Container::kMap, .key = PropertyType::kEnum, .key_of = "tip.InteractButton"}, .help = "The buttons it's used with, each with the prompt shown beside it, as the game shows \"Pick Up\" or \"Talk\" (\"Use\" when empty). Pressing one fires On Interact with that button. With none it's still hovered and snapped to, with no prompts. A prompt shows only while the game has none of its own on that button for what the cursor is over"},
          {.name = "interact_cursor_size", .type = {.type = PropertyType::kFloat}, .value = 0.0, .help = "How wide the cursor's ring opens round it while it's hovered, as the game opens it round its own objects. 0: its interact_radius. Only for an avatar with no game object of its own (a TiP/Place); one with a game object gets the game's"},
          {.name = "interact_radius", .type = {.type = PropertyType::kFloat}, .value = 4.0, .help = "How near the cursor comes, on the ground, to target an avatar with no game object of its own (a TiP/Place). One with a game object is targeted through it, as the game targets it"},
      },
      .events = {{.event = "tip.avatar_hover_started", .title = "On Hover Started"}, {.event = "tip.avatar_hover_ended", .title = "On Hover Ended"}, {.event = "tip.avatar_interacted", .title = "On Interact"}},
  });

  DeclareClass({
      .path = "TiP/Pinata",
      .parent = "TiP/Avatar",
      .help = "A pinata animal, wild or resident",
  });

  DeclareClass({
      .path = "TiP/Item",
      .parent = "TiP/Avatar",
      .help = "One of the game's own items, of the tag a mod's class below it names: fruit, a prop, a sweet. It's a real item in the garden, which the cursor targets and the tinker can mark",
      .properties = {
          {.name = "tag", .type = {.type = PropertyType::kString, .of = "TiP/Tags"}, .value = std::string("Fruit_apple"), .help = "The item's tag by name, as tip.tag takes it (\"apple\" or its full name, from TiP/Tags), or its number"},
          {.name = "hide_item", .type = {.type = PropertyType::kBool}, .value = false, .help = "Draws its components alone: the game's item isn't drawn, though it's still there (the cursor targets it, pinatas see it, the game saves it). For a class whose look is a mesh or a model of its own"},
      },
  });

  DeclareClass({
      .path = "TiP/Signpost",
      .parent = "TiP/Avatar",
      .help = "One of the title screen's signposts: what it says, shows and does",
      .properties = {
          {.name = "text", .type = {.type = PropertyType::kText}, .value = std::string("Signpost"), .help = "The name the cursor shows over it, 35 characters at most; empty for its colour's sign's"},
          {.name = "colour", .type = {.type = PropertyType::kEnum, .of = "tip.SignpostColour"}, .value = std::string("Green"), .help = "The menu signpost it's built on, which gives it its colour"},
          {.name = "image", .type = {.type = PropertyType::kEnum, .of = "tip.SignpostImage"}, .value = std::string("Same"), .help = "The picture on its board: another sign's, or Same for its own"},
          {.name = "image_asset", .type = {.type = PropertyType::kString}, .value = std::string(), .help = "A texture asset of the game's to show instead (\"aid_texture_...\"), when set"},
          {.name = "texture", .type = {.type = PropertyType::kAsset, .of = "Texture"}, .help = "A picture of the mod's own, imported in the content browser, to show over the others, when set"},
          {.name = "action", .type = {.type = PropertyType::kEnum, .of = "tip.SignpostAction"}, .value = std::string("Event"), .help = "What choosing it does: one of the menu's actions, Event (tip.signpost_chosen fires), LoadWorld (a new garden starts with its world as the main map) or None"},
          {.name = "material", .type = {.type = PropertyType::kAsset, .of = "Material"}, .help = "A mod's TiP/ModelMaterial it wears over its board and post: a tint, a colour it's multiplied by, textures by slot; none for its own looks"},
          {.name = "world", .type = {.type = PropertyType::kAsset, .of = "World"}, .help = "With a menu action, a mod's world built on TiP/Garden that the garden its action leads to (Play a Garden) is entered as: the garden with that world's map edits too. With LoadWorld, the world a new garden starts as: built on or made from TiP/Garden, TiP/Arctic or TiP/Desert. None for the garden as it is"},
      },
  });

  DeclareStruct({
      .path = "TiP/TagRequirement",
      .help = "One requirement of one tag, as tip.requirement_text and the rest take them",
      .fields = {
          {.name = "tag", .type = {.type = PropertyType::kInt}, .help = "The tag, as tip.tag gives it"},
          {.name = "requirement", .type = {.type = PropertyType::kEnum, .of = "tip.Requirement"}, .value = std::string("Approach"), .help = "Which of its requirements"},
      },
  });

  DeclareBacking({
      .path = "TiP/Place",
      .help = "An avatar of the game's own with nothing to see of itself: its components are all there is to see",
      .for_class = "TiP/Avatar",
      .make = avatars::MakePlace,
      .move = avatars::MovePlace,
      .remove = avatars::RemovePlace,
      .object = avatars::ObjectOfPlace,
      .apply = avatars::ShowPlace,
  });
  DeclareBacking({
      .path = "TiP/GameItem",
      .help = "One of the game's own items, of its class's tag, which the game saves with the garden as it does its own",
      .for_class = "TiP/Item",
      .make = avatars::MakeItem,
      .move = avatars::MoveItem,
      .remove = avatars::RemoveItem,
      .object = avatars::ObjectOfItem,
      .apply = avatars::ShowItem,
      .of_the_game = true,
  });
  DeclareUnmade("TiP/GameSignpost", "TiP/Signpost", "One of the title screen's signposts");
}

// What can be put on an avatar.
void DeclareComponents() {
  DeclareComponent({
      .path = "TiP/FxEmitter",
      .help = "Plays an effect where it is (a mod's FX Emitter asset or one of the game's fx emitters): once when its avatar is spawned, and again every so often after it's done while it loops; it follows the avatar and stops when it goes. Its scale scales the effect as the game scales one (its particles' sizes, speeds, gravity and spawn shapes), by the mean of its three axes",
      .properties = {
          {.name = "active", .type = {.type = PropertyType::kBool}, .value = true, .help = "Whether it plays at all. Set it off from a graph (Get Component, then Set active) to stop the effect, and on to play it again"},
          {.name = "emitter", .type = {.type = PropertyType::kString, .of = "TiP/AnyEffect"}, .value = std::string("pinata_misc_candleflame"), .help = "The effect, picked from the loaded FX Emitter assets (by path) and the game's effects (TiP/Effects); or \"aid_fxemitter_...\", or the part after it, as tip.spawn_fx takes it"},
          {.name = "looping", .type = {.type = PropertyType::kBool}, .value = true, .help = "Whether it plays again while its avatar is there"},
          {.name = "every", .type = {.type = PropertyType::kFloat}, .value = 1.0, .help = "The seconds between plays when it loops, at least a tenth"},
          {.name = "ramp", .type = {.type = PropertyType::kBool}, .value = true, .help = "Whether it comes in with the pinata's look: put on a pinata by the pattern it wears (an avatar patch of the pattern kind), its effect releases particles from almost none up to its own rate as the pinata's variant fades in. Off, or on anything else, it releases at its own rate at once. An effect that bursts isn't ramped"},
      },
      .attach = avatars::AttachEmitter,
      .detach = avatars::RemovePart,
      .apply = avatars::ApplyEmitter,
  });

  DeclareComponent({
      .path = "TiP/Bone",
      .help = "Sits on one of the model's bones as it's animated, the components under it following: a fire on a pinata's tail, a light in its mouth. The model is the avatar's, or the TiP/Model it is put under. Its own place is an offset from the bone. On an avatar without that bone, or with no skeleton, it sits where the avatar is",
      .for_class = "TiP/Avatar",
      .properties = {
          {.name = "bone", .type = {.type = PropertyType::kString, .of = "TiP/BoneNames"}, .value = std::string("HEAD"), .help = "The bone, by its name in the model (TAIL, HEAD, JAW...), picked from the bones of the garden's pinatas; or by its number, \"#12\". pinata:bones() in the Lua console lists a pinata's with where each is"},
          {.name = "turns", .type = {.type = PropertyType::kBool}, .value = true, .help = "Whether it turns with the bone as well as moving with it. Off, it keeps the world's axes, so a fire on it still burns upwards"},
      },
      .attach = avatars::AttachBone,
      .detach = avatars::RemovePart,
      .apply = avatars::ApplyBone,
      .socket = avatars::PlaceOfBone,
  });

  DeclareComponent({
      .path = "TiP/CursorColour",
      .help = "The cursor's colours while it targets this avatar: Basic's three or Advanced's 32, on the plain cursor or over a tool's too. On the game's own objects through an avatar patch; a component class below it gives a kind of object its own",
      .transform = false,
      .properties = CursorColours(),
      .attach = avatars::ShowCursorColour,
      .detach = avatars::HideCursorColour,
      .apply = avatars::ShowCursorColour,
  });

  DeclareComponent({
      .path = "TiP/Light",
      .help = "A light where it is: it lights the models around it, by day and by night, and with glow on it makes the soft pool the game's lanterns make in the dark. A spot shines down, tipped by its pitch and turned by its yaw",
      .properties = {
          {.name = "kind", .type = {.type = PropertyType::kEnum, .of = "tip.LightKind"}, .value = std::string("Point"), .help = "Point: all round; Spot: a cone"},
          {.name = "colour", .type = {.type = PropertyType::kString}, .value = std::string("#FFD9A0"), .help = "Its colour, \"#RRGGBB\""},
          {.name = "intensity", .type = {.type = PropertyType::kFloat}, .value = 1.5, .help = "How bright it is; 1 is about the sun's strength close to it"},
          {.name = "range", .type = {.type = PropertyType::kFloat}, .value = 60.0, .help = "How far its light reaches before it has faded to nothing (a pinata is about 10 to 30)"},
          {.name = "cone", .type = {.type = PropertyType::kFloat}, .value = 45.0, .help = "Spot: how wide its cone is, in degrees"},
          {.name = "softness", .type = {.type = PropertyType::kFloat}, .value = 0.25, .help = "Spot: how much of its cone fades at the edge, 0 a hard edge to 1 fading from the middle"},
          {.name = "glow", .type = {.type = PropertyType::kBool}, .value = true, .help = "Whether it also makes the game's night glow: a soft pool lifting the darkness around it, as the game's lanterns have"},
          {.name = "ramp", .type = {.type = PropertyType::kBool}, .value = true, .help = "Whether it comes in with the pinata's look: put on a pinata by the pattern it wears (an avatar patch of the pattern kind), its intensity rises from nothing, and its night glow's pool spreads from nothing, as the pinata's variant fades in. Off, or on anything else, it's at full at once"},
      },
      .attach = avatars::AttachLight,
      .detach = avatars::RemovePart,
      .apply = avatars::ApplyLight,
  });

  DeclareComponent({
      .path = "TiP/Mesh",
      .help = "Shows a mod's mesh (imported in the content browser) where it is: lit and shadowed as the game's models are, turned and scaled with the component",
      .transform = true,
      .properties = {
          MeshShown(),
          CastsShadow(),
          IsSolid(),
      },
  });

  DeclareComponent({
      .path = "TiP/Model",
      .help = "Shows one of the game's models where it is, drawn by the game as its own avatars are: lit, shadowed, turned and scaled with the component",
      .transform = true,
      .properties = {
          {.name = "model", .type = {.type = PropertyType::kString, .of = "TiP/Models"}, .value = std::string("pinata_avatar_prop_barrel_default"), .help = "The model, picked from the game's (TiP/Models); or \"aid_model_...\", or the part after it"},
          {.name = "shadow", .type = {.type = PropertyType::kBool}, .value = true, .help = "Whether it casts a shadow"},
          {.name = "material", .type = {.type = PropertyType::kAsset, .of = "Material"}, .help = "How it looks: a mod's material (TiP/ModelMaterial), its textures and colours in place of the model's own; none for the model as it is"},
          {.name = "animation", .type = {.type = PropertyType::kString}, .help = "One of the game's animations played on it, over and over: \"aid_anim_...\", or the part after it. It must be made for the model's skeleton (the game library's Animations, under the model's own folder). None for the model standing still"},
      },
      .attach = avatars::ShowModel,
      .detach = avatars::RemovePart,
  });

  DeclareComponent({
      .path = "TiP/Physics",
      .help = "Makes an item fall, bounce off the ground and what it hits, slide to a stop and keep inside the garden, as the game's own fruit falls from its tree. Only on a class below TiP/Item whose tag is a bud, flower head, fruit, produce, seed, sweet or vegetable",
      .for_class = "TiP/Item",
      .transform = false,
      .properties = {
          {.name = "gravity", .type = {.type = PropertyType::kFloat}, .value = -250.0, .help = "How fast it falls, in units a second each second, down negative: the game's fruit falls at -250"},
          {.name = "bounce", .type = {.type = PropertyType::kFloat}, .value = 0.4, .help = "How much of its speed it keeps as it bounces off the ground or what it hits: 0 none, 1 all"},
          {.name = "friction", .type = {.type = PropertyType::kFloat}, .value = 20.0, .help = "How fast it slows as it slides along the ground, in units a second each second: 0 never"},
          {.name = "rolls", .type = {.type = PropertyType::kBool}, .value = true, .help = "Whether it tips over as it rolls, as the game's fruit does"},
          Push("push_x"),
          Push("push_y"),
          Push("push_z"),
      },
      .attach = avatars::AttachPhysics,
      .tick = avatars::TickPhysics,
      .detach = avatars::DetachPhysics,
      .apply = avatars::ApplyPhysics,
  });
}

}  // namespace detip::native::modding::names
