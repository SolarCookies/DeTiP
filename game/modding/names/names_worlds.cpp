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

using fabric::content::DeclareMapEditKind;
using fabric::content::DeclarePatchTarget;
using fabric::content::DeclareWorld;
using fabric::content::PropertyDecl;
using fabric::content::PropertyType;
using fabric::content::Transform;

// The kinds of map edit nothing makes yet: an edit of one is refused as its world's level is made, saying so, and the
// level's other edits go on. The rest are the level's own (game/modding/worlds/level_kinds.h).
void DeclareMapEdits() {
  DeclareMapEditKind({
      .path = "TiP/BackgroundPart",
      .help = "A piece of the world's backdrop (a barrel, a mountain, a rock, a fence post, a flower: an island of its model with the islands of other materials layered on it), shown where it's put. A world with any shows only the pieces it has",
      .transform = true,
      .properties = {
          {.name = "part", .type = {.type = PropertyType::kString}, .value = std::string(), .help = "Which piece, by its id: the geometry node and first triangle of its first island"},
      },
  });

  DeclareMapEditKind({
      .path = "TiP/GroundPart",
      .help = "A piece of the ground around the garden (the land past the plot, a long grass patch, a water mesh), kept where the game puts it. A world with any, or that removed them all, keeps only the pieces it has",
      .transform = false,
      .properties = {
          {.name = "part", .type = {.type = PropertyType::kString}, .value = std::string(), .help = "Which piece: perimeter_<n>, grass_<n> or water_<n>, the garden layout unit's mesh of that list"},
      },
  });

  DeclareMapEditKind({
      .path = "TiP/ReplaceBackdrop",
      .help = "The garden's backdrop, the far scenery round it, shown as a mod's mesh instead: placed, turned and scaled by its transform, its own scenery gone. In a mod's world built on TiP/Garden it makes a copy of the garden with scenery of its own",
      .transform = true,
      .properties = {
          {.name = "mesh", .type = {.type = PropertyType::kAsset, .of = "Mesh"}, .help = "The mod's mesh shown in the backdrop's place"},
          IsSolid(),
      },
  });

  DeclareMapEditKind({
      .path = "TiP/ShowMesh",
      .help = "A mod's mesh shown where it's placed, turned and scaled: scenery of the mod's own, lit and shadowed as the game's models are",
      .transform = true,
      .properties = {
          MeshShown(),
          CastsShadow(),
          IsSolid(),
      },
  });
}

// What a mod's avatar patch can be put on, and what of the object itself it can change (avatars/object_patches.h). A pinata
// in a pattern has the variant's material and size already, so there a patch only adds.
void DeclarePatchTargets() {
  DeclarePatchTarget({
      .kind = "tag",
      .help = "The game's objects of a tag, by the tag's full name (\"Fruit_apple\") or a mod's item by its asset (\"MyMod/Moonberry\")",
      .for_class = "TiP/Avatar",
      .keys = avatars::TagNames,
      .where = avatars::PlaceOfPatched,
      .properties = {
          {.name = "material", .type = {.type = PropertyType::kAsset, .of = "Material"}, .help = "How its own model looks: a mod's material (TiP/ModelMaterial), its textures and colours in place of the model's own; none for the model as it is"},
          {.name = "hide_object", .type = {.type = PropertyType::kBool}, .value = false, .help = "Draws the patches' components alone: the game's object isn't drawn, though it's still there. With a TiP/Model component it looks like another thing"},
      },
      .apply = avatars::ShowPatched,
  });
  DeclarePatchTarget({
      .kind = "pattern",
      .help = "Pinatas by the pattern they wear, by the Pinata Pattern's path (\"MyMod/FireBunny\")",
      .for_class = "TiP/Avatar",
      .keys = avatars::PatternPaths,
      .where = avatars::PlaceOfPatched,
  });
}

}  // namespace

void DeclareWorlds() {
  DeclareWorld({.path = "TiP/TitleScreen", .help = "The title screen's garden, behind the main menu and its signposts"});
  DeclareWorld({.path = "TiP/Garden", .help = "The player's garden, whichever save it was loaded from: a map edit of it changes every garden"});
  DeclareWorld({.path = "TiP/Arctic", .help = "Pinarctic, the snowy sub garden past the garden's Arctic signpost"});
  DeclareWorld({.path = "TiP/Desert", .help = "Dessert Desert, the sandy sub garden past the garden's Desert signpost"});
  DeclareMapEdits();
  DeclarePatchTargets();
}

}  // namespace detip::native::modding::names
