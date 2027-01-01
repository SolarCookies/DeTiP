#pragma once

// loc, native: the localised text: the current language and its loctext folder, looking strings up by tag, and the
// lines of an open loctext asset (locText_s, loc_types.h). Guest strings are byte strings (char); localised strings
// are char16_t.

#include <cstdint>

#include "game/loc/loc_types.h"

namespace detip::native::loc {

// The language globals, shared by loc_main and loc_string.
locMainWorkspace& locMainGetWorkspace();

// The language in use (locMainWorkspace.language, the word at 0x82BF19D8), which the game also reads as its mode: the
// font the xui system registers, the date format, the subtitles' side and the title garden's pinata. Native only.
int32_t locGetLanguage();

void locMainInit();
int32_t locMainGetStringFromTag(const char* stringAssetName, const char* callingStructureName, const char* tagName, char16_t* localisedString, uint32_t length);
int32_t locMainGetStringFromTagById(const uint8_t* stringAssetId, const char* callingStructureName, const char* tagName, char16_t* localisedString, uint32_t length);
void locMainSetLanguage(uint32_t language, uint32_t locale, uint32_t region);
void meMangleTagName(const char* callingStructureName, const char* tagName, char* mangledTagName, int32_t maxMangledTagNameLength);
int32_t meGetStringFromTagInOpenAsset(const locText_s* loctext, const char* tagName, char16_t* localisedString, uint32_t length, int32_t allowFailure);

char* locMainGetBundlesPath();
int32_t locStringGetString(const locText_s* text, uint32_t uId, const char16_t** string);
uint32_t locTextGetTagId(const locText_s* text, const char* tag);

}  // namespace detip::native::loc
