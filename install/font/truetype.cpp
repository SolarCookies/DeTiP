#include "install/font/truetype.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cstring>
#include <format>
#include <limits>
#include <string_view>

namespace detip::install::font {

namespace {

constexpr uint32_t kMagic = 0x5F0F3CF5;
constexpr uint32_t kChecksumTarget = 0xB1B0AFBA;
constexpr int64_t kDate = 3850070400;  // 2026-01-01 in seconds from 1904, as LONGDATETIME counts
constexpr uint16_t kHeadFlags = 0x0003; // the baseline at y = 0, the left side bearing point at x = 0
constexpr uint16_t kWeightRegular = 400;
constexpr uint16_t kWidthNormal = 5;
constexpr uint16_t kSelectionRegular = 0x0040;
constexpr uint16_t kSelectionTypoMetrics = 0x0080;
constexpr uint32_t kMaxGlyphs = 65535;

// The simple glyph flags.
constexpr uint8_t kOnCurve = 0x01;
constexpr uint8_t kXShort = 0x02;
constexpr uint8_t kYShort = 0x04;
constexpr uint8_t kRepeat = 0x08;
constexpr uint8_t kXSame = 0x10;  // with kXShort: positive
constexpr uint8_t kYSame = 0x20;

// A table being written, big endian.
class Bytes {
 public:
  void U8(uint32_t v) { data_.push_back(uint8_t(v)); }
  void U16(uint32_t v) {
    U8(v >> 8);
    U8(v);
  }
  void I16(int32_t v) { U16(uint16_t(int16_t(v))); }
  void U32(uint32_t v) {
    U16(v >> 16);
    U16(v);
  }
  void I64(int64_t v) {
    U32(uint32_t(uint64_t(v) >> 32));
    U32(uint32_t(uint64_t(v)));
  }
  void Tag(std::string_view tag) {
    for (char c : tag) U8(uint8_t(c));
  }
  void Append(const std::vector<uint8_t>& more) { data_.insert(data_.end(), more.begin(), more.end()); }
  void PadTo4() {
    while (data_.size() % 4 != 0) U8(0);
  }
  void PutU32(size_t at, uint32_t v) {
    for (int k = 0; k < 4; ++k) data_[at + size_t(k)] = uint8_t(v >> (24 - 8 * k));
  }
  size_t size() const { return data_.size(); }
  std::vector<uint8_t>& data() { return data_; }

 private:
  std::vector<uint8_t> data_;
};

uint32_t Checksum(const std::vector<uint8_t>& data) {
  uint32_t sum = 0;
  for (size_t at = 0; at < data.size(); at += 4) {
    uint32_t word = 0;
    for (size_t k = 0; k < 4; ++k) word = word << 8 | (at + k < data.size() ? data[at + k] : 0u);
    sum += word;
  }
  return sum;
}

struct Box {
  int32_t xMin = 0, yMin = 0, xMax = 0, yMax = 0;
  bool empty = true;

  void Add(int32_t x, int32_t y) {
    if (empty) {
      xMin = xMax = x;
      yMin = yMax = y;
      empty = false;
      return;
    }
    xMin = std::min(xMin, x);
    xMax = std::max(xMax, x);
    yMin = std::min(yMin, y);
    yMax = std::max(yMax, y);
  }
  void Add(const Box& other) {
    if (other.empty) return;
    Add(other.xMin, other.yMin);
    Add(other.xMax, other.yMax);
  }
};

Box BoxOf(const Outline& outline) {
  Box box;
  for (const Contour& contour : outline.contours) {
    for (const OutlinePoint& p : contour) box.Add(p.x, p.y);
  }
  return box;
}

// A simple glyph's glyf entry, padded to 4 bytes; empty for a glyph without contours.
std::vector<uint8_t> GlyphData(const Outline& outline, const Box& box) {
  Bytes out;
  if (outline.contours.empty()) return {};
  out.I16(int32_t(outline.contours.size()));
  out.I16(box.xMin);
  out.I16(box.yMin);
  out.I16(box.xMax);
  out.I16(box.yMax);
  uint32_t end = 0;
  for (const Contour& contour : outline.contours) {
    end += uint32_t(contour.size());
    out.U16(end - 1);
  }
  out.U16(0);  // no instructions
  std::vector<uint8_t> flags;
  Bytes xs, ys;
  int32_t x = 0, y = 0;
  for (const Contour& contour : outline.contours) {
    for (const OutlinePoint& p : contour) {
      uint8_t flag = p.onCurve ? kOnCurve : 0;
      const int32_t dx = p.x - x, dy = p.y - y;
      x = p.x;
      y = p.y;
      if (dx == 0) {
        flag |= kXSame;
      } else if (dx > -256 && dx < 256) {
        flag |= kXShort | (dx > 0 ? kXSame : 0);
        xs.U8(uint32_t(std::abs(dx)));
      } else {
        xs.I16(dx);
      }
      if (dy == 0) {
        flag |= kYSame;
      } else if (dy > -256 && dy < 256) {
        flag |= kYShort | (dy > 0 ? kYSame : 0);
        ys.U8(uint32_t(std::abs(dy)));
      } else {
        ys.I16(dy);
      }
      flags.push_back(flag);
    }
  }
  // The flags, runs of one flag written once with a repeat count.
  for (size_t k = 0; k < flags.size();) {
    size_t run = 1;
    while (k + run < flags.size() && flags[k + run] == flags[k] && run < 256) ++run;
    if (run > 1) {
      out.U8(flags[k] | kRepeat);
      out.U8(uint32_t(run - 1));
    } else {
      out.U8(flags[k]);
    }
    k += run;
  }
  out.Append(xs.data());
  out.Append(ys.data());
  out.PadTo4();
  return std::move(out.data());
}

// A name record's string: UTF-16 big endian, from ASCII.
std::vector<uint8_t> Utf16(std::string_view text) {
  std::vector<uint8_t> out;
  for (char c : text) {
    out.push_back(0);
    out.push_back(uint8_t(c));
  }
  return out;
}

std::vector<uint8_t> NameTable(const TrueTypeFont& font) {
  std::string postscript;
  for (char c : font.family) {
    if (c != ' ') postscript += c;
  }
  postscript += "-Regular";
  const std::array<std::pair<uint16_t, std::string>, 7> names = {{
      {1, font.family},
      {2, "Regular"},
      {3, font.family + " Regular traced"},
      {4, font.family + " Regular"},
      {5, "Version 1.000"},
      {6, postscript},
      {10, font.description},
  }};
  Bytes out;
  out.U16(0);
  out.U16(uint32_t(names.size()));
  out.U16(uint32_t(6 + 12 * names.size()));
  std::vector<uint8_t> strings;
  for (const auto& [id, text] : names) {
    const std::vector<uint8_t> encoded = Utf16(text);
    out.U16(3);       // Windows
    out.U16(1);       // Unicode BMP
    out.U16(0x0409);  // English (United States)
    out.U16(id);
    out.U16(uint32_t(encoded.size()));
    out.U16(uint32_t(strings.size()));
    strings.insert(strings.end(), encoded.begin(), encoded.end());
  }
  out.Append(strings);
  return std::move(out.data());
}

// cmap with one format 4 subtable, for the Unicode and Windows platforms: glyph k + 1 draws glyphs[k].character, so a
// run of consecutive characters is one segment with one delta.
std::vector<uint8_t> CmapTable(const TrueTypeFont& font) {
  struct Segment {
    uint16_t start = 0, end = 0;
    int32_t delta = 0;
  };
  std::vector<Segment> segments;
  for (size_t k = 0; k < font.glyphs.size(); ++k) {
    const uint16_t ch = font.glyphs[k].character;
    const int32_t delta = int32_t(k + 1) - int32_t(ch);
    if (!segments.empty() && segments.back().end + 1 == ch && segments.back().delta == delta) {
      segments.back().end = ch;
    } else {
      segments.push_back({ch, ch, delta});
    }
  }
  segments.push_back({0xFFFF, 0xFFFF, 1});
  const uint32_t count = uint32_t(segments.size());
  const uint32_t power = std::bit_floor(count);
  Bytes sub;
  sub.U16(4);
  sub.U16(16 + 8 * count);
  sub.U16(0);
  sub.U16(2 * count);
  sub.U16(2 * power);
  sub.U16(uint32_t(std::countr_zero(power)));
  sub.U16(2 * count - 2 * power);
  for (const Segment& s : segments) sub.U16(s.end);
  sub.U16(0);
  for (const Segment& s : segments) sub.U16(s.start);
  for (const Segment& s : segments) sub.U16(uint32_t(s.delta) & 0xFFFF);
  for (size_t k = 0; k < segments.size(); ++k) sub.U16(0);
  Bytes out;
  out.U16(0);
  out.U16(2);
  out.U16(0);  // Unicode, BMP
  out.U16(3);
  out.U32(20);
  out.U16(3);  // Windows, Unicode BMP
  out.U16(1);
  out.U32(20);
  out.Append(sub.data());
  return std::move(out.data());
}

}  // namespace

std::vector<uint8_t> WriteTrueType(const TrueTypeFont& font, std::string* why) {
  if (font.glyphs.size() + 1 > kMaxGlyphs) {
    *why = std::format("{} glyphs are more than a TrueType font holds", font.glyphs.size());
    return {};
  }
  for (size_t k = 1; k < font.glyphs.size(); ++k) {
    if (font.glyphs[k].character <= font.glyphs[k - 1].character) {
      *why = std::format("character U+{:04X} is not after U+{:04X}", font.glyphs[k].character, font.glyphs[k - 1].character);
      return {};
    }
  }
  const uint32_t glyphCount = uint32_t(font.glyphs.size() + 1);

  // glyf, loca and hmtx, with what maxp, head and hhea sum up.
  Bytes glyf, loca, hmtx;
  Box all;
  uint32_t maxPoints = 0, maxContours = 0;
  uint32_t advanceMax = 0;
  int32_t minLsb = std::numeric_limits<int32_t>::max(), minRsb = std::numeric_limits<int32_t>::max(), maxExtent = std::numeric_limits<int32_t>::min();
  uint64_t advanceSum = 0;
  uint32_t advanceCount = 0;
  const auto add = [&](const Outline& outline, uint16_t advance) {
    loca.U32(uint32_t(glyf.size()));
    const Box box = BoxOf(outline);
    glyf.Append(GlyphData(outline, box));
    const int32_t lsb = box.empty ? 0 : box.xMin;
    hmtx.U16(advance);
    hmtx.I16(lsb);
    advanceMax = std::max<uint32_t>(advanceMax, advance);
    if (advance > 0) {
      advanceSum += advance;
      ++advanceCount;
    }
    if (box.empty) return;
    all.Add(box);
    minLsb = std::min(minLsb, box.xMin);
    minRsb = std::min(minRsb, int32_t(advance) - box.xMax);
    maxExtent = std::max(maxExtent, box.xMax);
    uint32_t points = 0;
    for (const Contour& contour : outline.contours) points += uint32_t(contour.size());
    maxPoints = std::max(maxPoints, points);
    maxContours = std::max(maxContours, uint32_t(outline.contours.size()));
  };
  add(font.notdef.outline, font.notdef.advance);
  for (const TrueTypeGlyph& glyph : font.glyphs) add(glyph.outline, glyph.advance);
  loca.U32(uint32_t(glyf.size()));
  if (all.empty) all.Add(0, 0);
  if (minLsb == std::numeric_limits<int32_t>::max()) minLsb = minRsb = maxExtent = 0;

  Bytes head;
  head.U32(0x00010000);
  head.U32(0x00010000);
  head.U32(0);  // checkSumAdjustment, set last
  head.U32(kMagic);
  head.U16(kHeadFlags);
  head.U16(font.unitsPerEm);
  head.I64(kDate);
  head.I64(kDate);
  head.I16(all.xMin);
  head.I16(all.yMin);
  head.I16(all.xMax);
  head.I16(all.yMax);
  head.U16(0);  // macStyle
  head.U16(8);  // lowestRecPPEM
  head.I16(2);  // fontDirectionHint
  head.I16(1);  // indexToLocFormat: long
  head.I16(0);

  Bytes hhea;
  hhea.U32(0x00010000);
  hhea.I16(font.ascender);
  hhea.I16(font.descender);
  hhea.I16(font.lineGap);
  hhea.U16(advanceMax);
  hhea.I16(minLsb);
  hhea.I16(minRsb);
  hhea.I16(maxExtent);
  hhea.I16(1);  // caretSlopeRise
  hhea.I16(0);
  hhea.I16(0);
  for (int k = 0; k < 4; ++k) hhea.I16(0);
  hhea.I16(0);  // metricDataFormat
  hhea.U16(glyphCount);

  Bytes maxp;
  maxp.U32(0x00010000);
  maxp.U16(glyphCount);
  maxp.U16(maxPoints);
  maxp.U16(maxContours);
  maxp.U16(0);
  maxp.U16(0);
  maxp.U16(2);  // maxZones
  for (int k = 0; k < 8; ++k) maxp.U16(0);

  const uint16_t firstChar = font.glyphs.empty() ? 0 : font.glyphs.front().character;
  const uint16_t lastChar = font.glyphs.empty() ? 0 : font.glyphs.back().character;
  const int32_t em = font.unitsPerEm;
  Bytes os2;
  os2.U16(4);
  os2.I16(advanceCount > 0 ? int32_t(advanceSum / advanceCount) : 0);
  os2.U16(kWeightRegular);
  os2.U16(kWidthNormal);
  os2.U16(0);  // fsType: installable
  os2.I16(em * 65 / 100);  // subscript size, offset
  os2.I16(em * 60 / 100);
  os2.I16(0);
  os2.I16(em * 7 / 100);
  os2.I16(em * 65 / 100);  // superscript
  os2.I16(em * 60 / 100);
  os2.I16(0);
  os2.I16(em * 35 / 100);
  os2.I16(em * 5 / 100);   // strikeout size, position
  os2.I16(em * 26 / 100);
  os2.I16(0);              // sFamilyClass
  for (int k = 0; k < 10; ++k) os2.U8(0);  // panose: any
  for (int k = 0; k < 4; ++k) os2.U32(0);  // unicode ranges: not claimed
  os2.Tag("NONE");
  os2.U16(kSelectionRegular | kSelectionTypoMetrics);
  os2.U16(firstChar);
  os2.U16(lastChar);
  os2.I16(font.ascender);
  os2.I16(font.descender);
  os2.I16(font.lineGap);
  os2.U16(uint32_t(std::max<int32_t>(font.ascender, all.yMax)));
  os2.U16(uint32_t(std::max<int32_t>(-font.descender, -all.yMin)));
  os2.U32(1);  // code pages: Latin 1
  os2.U32(0);
  os2.I16(0);  // sxHeight, sCapHeight: not measured
  os2.I16(0);
  os2.U16(0);
  os2.U16(' ');
  os2.U16(1);

  Bytes post;
  post.U32(0x00030000);
  post.U32(0);
  post.I16(-em / 10);
  post.I16(em / 20);
  for (int k = 0; k < 5; ++k) post.U32(0);

  // The tables by tag, as the directory lists them.
  std::vector<std::pair<std::string_view, std::vector<uint8_t>>> tables = {
      {"OS/2", std::move(os2.data())}, {"cmap", CmapTable(font)}, {"glyf", std::move(glyf.data())}, {"head", std::move(head.data())}, {"hhea", std::move(hhea.data())},
      {"hmtx", std::move(hmtx.data())}, {"loca", std::move(loca.data())}, {"maxp", std::move(maxp.data())}, {"name", NameTable(font)}, {"post", std::move(post.data())},
  };
  std::sort(tables.begin(), tables.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
  const uint32_t count = uint32_t(tables.size());
  const uint32_t power = std::bit_floor(count);
  Bytes file;
  file.U32(0x00010000);
  file.U16(count);
  file.U16(power * 16);
  file.U16(uint32_t(std::countr_zero(power)));
  file.U16(count * 16 - power * 16);
  uint32_t offset = 12 + 16 * count;
  size_t headAt = 0;
  for (const auto& [tag, data] : tables) {
    file.Tag(tag);
    file.U32(Checksum(data));
    file.U32(offset);
    file.U32(uint32_t(data.size()));
    if (tag == "head") headAt = offset;
    offset += (uint32_t(data.size()) + 3) & ~3u;
  }
  for (const auto& [tag, data] : tables) {
    file.Append(data);
    file.PadTo4();
  }
  file.PutU32(headAt + 8, kChecksumTarget - Checksum(file.data()));
  return std::move(file.data());
}

}  // namespace detip::install::font
