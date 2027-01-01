#pragma once

// loc, native: what the native localised text code calls that has no native version yet. Declared only, with the
// guest symbol each stands for; they get their definitions when the asset manager, the asset database, the loctext
// reader, the file system, XAPI and the C runtime go native. An aid is an assetId_s of 8 bytes.

#include <cstdint>

#include "game/asset/asset.h"  // the asset manager, database and id functions
#include "game/loc/loc_types.h"
#include "game/marker/marker.h"  // marker::locTextGetText, which the source file map puts in marker_avatar.cpp

namespace detip::native::fs {

// fsCheckFileExists(path) (sub_82214368): ERROR_DIRECTORY (267) for a directory, else what the file system answers.
uint32_t fsCheckFileExists(const char* path);

}  // namespace detip::native::fs

namespace detip::native::libcmt {

// strncpy_s(dst, size, src, count) (sub_82ADE340): at most count characters of src into dst of size bytes, terminated;
// an errno.
int32_t strncpy_s(char* dst, uint32_t size, const char* src, uint32_t count);

// strncat_s(dst, size, src, count) (sub_82ADE8C8): at most count characters of src after dst's in size bytes,
// terminated; an errno.
int32_t strncat_s(char* dst, uint32_t size, const char* src, uint32_t count);

// sprintf_s(buffer, size, format, ...) (sub_82ADE598): the guest CRT's printf into size bytes.
int32_t sprintf_s(char* buffer, uint32_t size, const char* format, ...);

// wcsncpy_s(dst, size, src, count) (sub_82ADE758): at most count characters of src into dst of size characters,
// terminated; an errno.
int32_t wcsncpy_s(char16_t* dst, uint32_t size, const char16_t* src, uint32_t count);

}  // namespace detip::native::libcmt
