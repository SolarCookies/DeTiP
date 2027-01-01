#pragma once

// fontcache, native (stage 2): the structures of the font cache (stage 1 game/fontcache/fontcache_map.h and the two
// font cache files) on host data: the two std::maps it keeps (MSVC's red black tree), a font, the small block pools
// Game_Malloc hands out, the metrics the XUI renderer returns and a read's overlapped block.
//
// Same fields and order as the guest structures, little endian, with every guest address a Ptr (native_ptr.h), so in
// 32 bit pointer mode the sizes and offsets are the guest's (checked below). The structure names are proposed: the beta
// PDB names only the maps' owners.
//
// The two maps have one layout and one tree code, different only in their key and value:
//
//   g_mapFileNameHandle (0x83E9C268)            a font file's name (compared by address, unsigned) to its open handle
//   Xui_FontCache_Renderer::m_fontIdMap (0x83E9C274)  a font id (compared signed) to its font
//
// The head node (the nil node) has isNil set; its parent is the root, its left the smallest node and its right the
// largest.

#include <cstdint>

#include "core/native_ptr.h"

namespace detip::native::fontcache {

// The red black colours of a map node.
inline constexpr uint8_t kRed = 0;
inline constexpr uint8_t kBlack = 1;

// fontcacheMapNode_s: a node of a map (24 bytes).
template <typename Key, typename Value>
struct fontcacheMapNode_s {
  Ptr<fontcacheMapNode_s> left;    // +0x00
  Ptr<fontcacheMapNode_s> parent;  // +0x04
  Ptr<fontcacheMapNode_s> right;   // +0x08
  Key key;                         // +0x0C
  Value value;                     // +0x10
  uint8_t colour;                  // +0x14 kRed or kBlack
  uint8_t isNil;                   // +0x15 set for the head
  uint8_t unknown_16[2];           // +0x16
};

// A key and its value, as insert takes them (8 bytes).
template <typename Key, typename Value>
struct fontcacheMapValue_s {
  Key key;      // +0x00
  Value value;  // +0x04
};

// fontcacheMap_s: a map (12 bytes). The first word is the comparator and allocator, which hold nothing.
template <typename Key, typename Value>
struct fontcacheMap_s {
  using KeyType = Key;
  using ValueType = Value;
  using Node = fontcacheMapNode_s<Key, Value>;
  using Pair = fontcacheMapValue_s<Key, Value>;

  uint32_t unknown_00;  // +0x00
  Ptr<Node> head;       // +0x04
  uint32_t size;        // +0x08
};

// fontcacheMapIterator_s: a checked iterator (8 bytes): its map and its node. The guest passes one by value in a 64 bit
// register, the map in the high word.
template <typename Map>
struct fontcacheMapIterator_s {
  Ptr<Map> map;                  // +0x00
  Ptr<typename Map::Node> node;  // +0x04
};

// What insert returns (12 bytes): the iterator to the key's node and whether it was inserted.
template <typename Map>
struct fontcacheMapInsertResult_s {
  fontcacheMapIterator_s<Map> at;  // +0x00
  uint8_t inserted;                // +0x08
  uint8_t unknown_09[3];           // +0x09
};

// fontcacheFont_s: a font of the XUI renderer (16 bytes; fontRendererCreateFont, fontRendererGetFontMetrics).
struct fontcacheFont_s {
  uint32_t metaId;     // +0x00 its meta font's index in the low byte
  int32_t pointSize;   // +0x04 whole points
  float mainScale;     // +0x08 the font's scale
  float eaScale;       // +0x0C the East Asian font's scale
};

// The file map: a font file's name to its open file handle (a guest kernel handle).
using fontcacheFileMap_s = fontcacheMap_s<Ptr<const char>, uint32_t>;

// The font map: a font id to its font.
using fontcacheFontMap_s = fontcacheMap_s<int32_t, Ptr<fontcacheFont_s>>;

using fontcacheFileNode_s = fontcacheFileMap_s::Node;
using fontcacheFontNode_s = fontcacheFontMap_s::Node;
using fontcacheFileIterator_s = fontcacheMapIterator_s<fontcacheFileMap_s>;
using fontcacheFontIterator_s = fontcacheMapIterator_s<fontcacheFontMap_s>;

// fontcachePools_s: the pre cache buffers (0x83D28EE8, 28 bytes). appFontCachePreCache makes them, sized for every
// character of the pre cache file; Game_Malloc hands their 12 and 52 byte blocks out while enabled is set.
struct fontcachePools_s {
  int32_t enabled;            // +0x00
  Ptr<uint8_t> smallStart;    // +0x04 12 bytes a character
  Ptr<uint8_t> smallNext;     // +0x08
  Ptr<uint8_t> largeStart;    // +0x0C 52 bytes a character
  Ptr<uint8_t> largeNext;     // +0x10
  Ptr<uint8_t> smallEnd;      // +0x14
  Ptr<uint8_t> largeEnd;      // +0x18
};

// The block sizes of the two pools.
inline constexpr uint32_t kPoolSmallBlock = 12;
inline constexpr uint32_t kPoolLargeBlock = 52;

// fontcacheMetrics_s: the font or character metrics the XUI renderer hands back (24 bytes of floats), named by the
// offsets the character metrics give them.
struct fontcacheMetrics_s {
  float left;     // +0x00
  float top;      // +0x04
  float width;    // +0x08
  float height;   // +0x0C
  float advance;  // +0x10
  float descent;  // +0x14
};

// fontcacheOverlapped_s: an OVERLAPPED block of the font files' reads (20 bytes); the completion routine sets event.
struct fontcacheOverlapped_s {
  uint32_t internal;      // +0x00
  uint32_t internalHigh;  // +0x04
  uint32_t offset;        // +0x08
  uint32_t offsetHigh;    // +0x0C
  uint32_t event;         // +0x10
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(fontcacheFileNode_s) == 24 && sizeof(fontcacheFontNode_s) == 24 && sizeof(fontcacheFileMap_s) == 12 && sizeof(fontcacheFontMap_s) == 12);
static_assert(sizeof(fontcacheFileIterator_s) == 8 && sizeof(fontcacheMapInsertResult_s<fontcacheFontMap_s>) == 12 && sizeof(fontcacheFileMap_s::Pair) == 8);
static_assert(sizeof(fontcacheFont_s) == 16 && sizeof(fontcachePools_s) == 28 && sizeof(fontcacheMetrics_s) == 24 && sizeof(fontcacheOverlapped_s) == 20);
#endif

}  // namespace detip::native::fontcache
