#pragma once

// Made assets: what is added to the install's before the game starts, for mods (docs/native_fabric.md, Made assets). From
// then on the game finds one as it finds any other: by name, by aid, in a list by pattern (after every installed asset, in
// the order of their names) and by opening it, which hands its file to the loader of its type.
//
// The install's files stay as they are, and nothing here takes an installed asset's place: a name that is taken is refused.
// Only a line of an installed asset's texts can be changed.
//
// Everything is made on the game's thread between ServiceInit (assets.h) and CloseMade, which comes before the game's main.
// After it the calls that make something are refused, so any thread may read what there is.

#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "assets/asset_content.h"

namespace detip::native::assets {

// Whether an asset of that name is there, installed or made.
bool HasAsset(std::string_view name);
// The bytes of an asset's file, to start a made one from; empty with *why when it is not there or has no file.
ContentBytes ReadAsset(std::string_view name, std::string* why);

// An asset from the bytes of its file, in the form the installer writes its type ("aid_statspinata_..." a json). The name
// is of lower case letters, digits and '_', at most 86 of them, its type the word after "aid_". False with *why when the
// name is not one or is taken, or nothing loads its type. A file its loader cannot read ends the program when the game
// opens it, as a damaged install does: what makes it checks it.
bool MakeAsset(std::string_view name, std::vector<uint8_t> file, std::string* why);

// A second name for an installed asset, with an aid of its own and the same file: nothing is copied. Both are of one type.
bool MakeAlias(std::string_view name, std::string_view installed, std::string* why);

// A picture as a texture asset ("aid_texture_..."), one frame of `width` by `height` RGBA8 texels, row after row, with
// smaller levels made from it. False with *why as above, or when the texels are not that many.
bool MakeTexture(std::string_view name, uint32_t width, uint32_t height, std::span<const uint8_t> rgba, std::string* why);

// A line of a text asset: the key the game asks for it by, and its text in UTF-8.
struct TextLine {
  std::string key;
  std::string text;
};
// Fills in or changes the lines of a text asset in a language ("englishus", content/texts). Called on the game's thread each
// time the language's texts are loaded.
using TextsFill = std::function<void(std::string_view language, std::vector<TextLine>& lines)>;

// A text asset of every language ("aid_loctext_..."): it starts with the lines `like` has in that language (none when `like`
// is empty), and `fill` has the last word. False with *why as above, or when there is no `like`.
bool MakeTexts(std::string_view name, std::string_view like, TextsFill fill, std::string* why);
// Changes the lines of a text asset there is, installed or made before. The changes of one asset come in the order they
// were asked for.
void ChangeTexts(std::string_view name, TextsFill fill);

// One MakeTexts or ChangeTexts, as the texts loader is given it.
struct MadeText {
  std::string name;
  std::string like;
  TextsFill fill;
  bool added = false;  // MakeTexts
};

// Ends the making. Called once, by the modding module.
void CloseMade();

}  // namespace detip::native::assets
