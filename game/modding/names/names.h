#pragma once

// The names the old build of the game declared to its mods: its classes, components, worlds, kinds of map edit, asset
// kinds, structs and enums, with their fields and defaults as they were, so an old mod's asset files load unchanged
// whether or not this build uses them yet (docs/native_fabric.md, The game's names). Nothing here does anything by
// itself.
//
// A feature that gives one of these a meaning takes its declaration into its own folder (game/modding/<feature>) and out
// of here: a name is declared once.
//
// Everything here depends on the fabric alone, so the tests load the old mods with it.

namespace detip::native::modding::names {

// All of them, in an order that has each name after those it uses.
void Declare();

// How many of the loaded mods' assets are of a kind only named here, said once in the log. After the mods are read.
void ReportUnused();

// The parts of Declare, a file each.
void DeclareEnums();        // names_enums.cpp
void DeclareClasses();      // names_classes.cpp: the classes and what makes one in the world
void DeclareComponents();   // names_classes.cpp
void DeclareWorlds();       // names_worlds.cpp: the worlds, the kinds of map edit and what a patch can be for
void DeclareAssetTypes();   // names_assets.cpp

}  // namespace detip::native::modding::names
