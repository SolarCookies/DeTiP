#pragma once

// fontcache, native: the functions of the font cache that have native versions, by the source file they mirror. Each
// is marked with its guest symbol where it is defined.
//
// The guest keeps the two maps, the next font id, Game_Malloc's pools and the font cache pointer in globals. Natively
// the maps and the pools are objects in the native arena (nodes and iterators point at them), made cleared on first
// use as the guest's start cleared; the maps are then built by their static initialisers, as the guest CRT runs them.
//
// The map functions take the map they work on, where the guest's read their one global map whatever map they are
// handed: every guest caller hands them that map. Increment, decrement and the subtree erase are one guest function for
// both maps, so natively they are templates over the map, instantiated for both.

#include <cstdint>

#include "game/fontcache/fontcache_types.h"

namespace detip::native::gpu {

struct D3DDevice;

}  // namespace detip::native::gpu

namespace detip::native::fontcache {

struct CFontCache;
struct fontcachePreCacheList_s;

// The file map (g_mapFileNameHandle, 0x83E9C268), the font map (Xui_FontCache_Renderer::m_fontIdMap, 0x83E9C274), the
// id the next new font gets (0x82BF1F24, 1 at start), the pre cache pools (0x83D28EE8) and the font cache
// (g_fontCache, 0x82C3A61C, null until fontRendererInit makes it).
fontcacheFileMap_s* fontcacheGetFileMap();
fontcacheFontMap_s* fontcacheGetFontMap();
int32_t& fontcacheNextFontId();
fontcachePools_s* fontcacheGetPools();
CFontCache*& fontcacheFontCache();

// fontcache_resource_interface.cpp
void XGetDiskSectorSize(uint32_t error, uint32_t bytes, fontcacheOverlapped_s* overlapped);
void* Game_Malloc(uint32_t size, const char* file, uint32_t line);
// Whether p is a block of the pre cache pools (while they are on), which Game_Free leaves alone: Game_Free's test,
// inlined on the guest (sub_8220F688).
bool fontcachePoolsContain(const void* p);
void TreeNodeDeallocate(void* self, void* p, uint32_t count);
template <typename Map>
void FileMapEraseSubtree(Map* self, typename Map::Node* node);
void FileMapClear(fontcacheFileMap_s* self);
void FileMapAtExit();
void FileMapDestroy(fontcacheFileMap_s* self);
int FileMapStaticInit();
fontcacheFileIterator_s* FileMapEraseRange(fontcacheFileIterator_s* result, fontcacheFileMap_s* self, fontcacheFileIterator_s first, fontcacheFileIterator_s last);
fontcacheMapInsertResult_s<fontcacheFileMap_s>* FileMapInsert(fontcacheMapInsertResult_s<fontcacheFileMap_s>* result, fontcacheFileMap_s* self, const fontcacheFileMap_s::Pair* value);
void FileMapRotateLeft(fontcacheFileMap_s* self, fontcacheFileNode_s* where);
void FileMapRotateRight(fontcacheFileMap_s* self, fontcacheFileNode_s* where);
fontcacheFileIterator_s* FileMapInsertNode(fontcacheFileIterator_s* result, fontcacheFileMap_s* self, bool addLeft, fontcacheFileNode_s* where, const fontcacheFileMap_s::Pair* value);
fontcacheFileIterator_s* FileMapEraseAt(fontcacheFileIterator_s* result, fontcacheFileMap_s* self, fontcacheFileIterator_s where);
void* TreeNodeConstruct(void* node, const uint8_t* key, const void* value);
void OptimizeFileAccessByKeepingFileHandle();
void Game_ResourceLoad(const char* name, void* buffer, uint32_t size, uint32_t offset, void (*completion)(uint32_t error, uint32_t bytes, void* overlapped));
uint32_t fontRendererInit();

// The XUI font renderer over the font cache (Xui_FontCache_Renderer, operator new(4)): its vtable (0x82118EF8), the
// IXuiFontRenderer entry points in the guest's order, each the renderer function of fontcache_xui_fontrenderer.cpp.
struct Xui_FontCache_RendererVtable {
  uint32_t (*init)(void* self, float dpi);
  void (*term)(void* self);
  uint32_t (*getCaps)(void* self, uint32_t* caps);
  uint32_t (*createFont)(void* self, uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t* id, float pointSize);
  void (*releaseFont)(void* self, uint32_t font);  // nullsub_1: fonts are never let go
  uint32_t (*getFontMetrics)(void* self, uint32_t font, fontcacheMetrics_s* metrics);
  uint32_t (*getCharMetrics)(void* self, uint32_t font, uint32_t ch, fontcacheMetrics_s* metrics);
  void (*unknown7)(void* self);                     // rex_Null
  uint32_t (*drawCharsToDevice)(void* self, gpu::D3DDevice* device, void* font, const char16_t* chars, uint32_t count, void* source, uint32_t flags);
};

struct Xui_FontCache_Renderer {
  const Xui_FontCache_RendererVtable* vtable;
};

// fontcache_xui_fontrenderer.cpp
Xui_FontCache_Renderer* fontcacheRendererNew();
uint32_t Xui_FontCache_Renderer__GetFontMetrics(void* self, uint32_t font, fontcacheMetrics_s* metrics);
uint32_t Xui_FontCache_Renderer__GetCharMetrics(void* self, uint32_t font, uint32_t ch, fontcacheMetrics_s* metrics);
uint32_t Xui_FontCache_Renderer__CreateFont(void* self, uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t* id, float pointSize);
uint32_t fontRendererGetCaps(void* self, uint32_t* caps);
void Xui_FontCache_Renderer__Term();
uint32_t fontRendererCreateFont(uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t* id, float pointSize);
template <typename Map>
void TreeIteratorIncrement(fontcacheMapIterator_s<Map>* it);
template <typename Map>
void TreeIteratorDecrement(fontcacheMapIterator_s<Map>* it);
void FontMapFind(fontcacheFontIterator_s* result, fontcacheFontMap_s* self, const int32_t* id);
fontcacheMapInsertResult_s<fontcacheFontMap_s>* FontMapInsert(fontcacheMapInsertResult_s<fontcacheFontMap_s>* result, fontcacheFontMap_s* self, const fontcacheFontMap_s::Pair* value);
void FontMapAtExit();
void FontMapDestroy(fontcacheFontMap_s* self);
int FontMapStaticInit();
fontcacheFontIterator_s* FontMapEraseRange(fontcacheFontIterator_s* result, fontcacheFontMap_s* self, fontcacheFontIterator_s first, fontcacheFontIterator_s last);
void FontMapRotateLeft(fontcacheFontMap_s* self, fontcacheFontNode_s* where);
void FontMapRotateRight(fontcacheFontMap_s* self, fontcacheFontNode_s* where);
uint32_t fontRendererGetFontMetrics(uint32_t font, fontcacheMetrics_s* metrics);
uint32_t fontRendererGetCharMetrics(uint32_t font, uint32_t ch, fontcacheMetrics_s* metrics);
const char* appGetFontcacheMetadataAsset(uint32_t language);
uint32_t j_fontRendererInit();
fontcacheFontIterator_s* FontMapInsertNode(fontcacheFontIterator_s* result, fontcacheFontMap_s* self, bool addLeft, fontcacheFontNode_s* where, const fontcacheFontMap_s::Pair* value);
fontcacheFontIterator_s* FontMapEraseAt(fontcacheFontIterator_s* result, fontcacheFontMap_s* self, fontcacheFontIterator_s where);
uint32_t fontRendererDrawCharsToDevice(void* self, gpu::D3DDevice* device, void* font, const char16_t* chars, uint32_t count, void* source, uint32_t flags);
uint32_t appFontCachePreCache(const fontcachePreCacheList_s* list);

}  // namespace detip::native::fontcache
