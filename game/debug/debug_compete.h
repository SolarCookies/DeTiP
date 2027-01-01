#pragma once

// debug compete, native only: the --compete test option (app/main.cpp). From a second of the run the resident of a tag
// nearest the shown cursor is entered in a competition as the star menu's Compete button enters it offline (item 30,
// MeCompete: supportPinataCompetitionSetup hosting, for the menu's user, with the invite word set), so a hidden test run
// reaches the compete options without steering the star menu's ring. An input script then picks a race or a show and
// goes on through the game's own lobby. Not part of the original game.
//
// The seconds are the game clock's (platform_time.h, GameNow), as --romance's.

#include <string_view>

namespace detip::native::garden {

struct gardenMain_s;

}  // namespace detip::native::garden

namespace detip::native::debug {

// The competitions to enter, from a list such as "120:19": the second of the run (fractions allowed), a colon and the
// resident's tag. False when the list does not read; then none is entered.
bool debugCompeteConfigure(std::string_view list);

// Called each frame of the garden being played (beside debugDisintegrateTick): each entry whose second has come is made
// once a resident of its tag is in the garden.
void debugCompeteTick(garden::gardenMain_s* gardenMain);

}  // namespace detip::native::debug
