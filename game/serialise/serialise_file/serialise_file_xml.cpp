// serialise_file_xml, native: the XML save format, a readable dump of the tree: a tag per node, named by its type in
// hex, with the variable name's hash in hex and the value, and the reader that builds the tree back from it. The
// retail build registers the format and never uses it (a save is the tree's memory, serialise_savedata.h).
//
// Values are text, so the file has no byte order; the tree's values are host order on both sides. The guest prints
// through _vsnprintf_s with its arguments in 8 byte slots: a 64 bit int printed with %d shows its low word, as here.

#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "game/ds/ds_memorycontainer.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/serialise/serialise.h"
#include "game/serialise/serialise_file/serialise_file_write.h"
#include "game/serialise/serialise_savedata.h"
#include "core/native.h"
#include "core/native_alloc.h"

namespace detip::native::serialise {

namespace {

using namespace savedata;

constexpr int32_t kIndentMax = 128;
constexpr int32_t kAttributeValueSize = 112;  // serialiseFileXMLTagAttribute_s::valueString

// meWriteString's buffer (0x82C4FDD0, 20000 bytes), which the value reader and the block writer share. Both can write
// the terminator one past its 20000 bytes, where the guest's next static lies; natively the buffer has that byte.
constexpr uint32_t kEscapedStringSize = 20000;
char g_escapedString[kEscapedStringSize + 1];

// meCreateIndentString's buffer (0x83EA0638) and mePrintf's (0x83EB1AE0).
char g_indentString[kIndentMax + 1];
constexpr uint32_t kPrintBufferSize = 1024;
char g_printBuffer[kPrintBufferSize];

// The header's fields as text, written after the binary header (0x83E9ECB0, 2048 bytes).
constexpr uint32_t kHeaderInfoSize = 2048;
char g_headerInfo[kHeaderInfoSize];

// The escapes meWriteString writes and the value reader decodes.
struct Entity {
  const char* text;
  uint32_t length;
  char character;
};
constexpr Entity kEntities[] = {{"&amp;", 5, '&'}, {"&lt;", 4, '<'}, {"&gt;", 4, '>'}, {"&quot;", 6, '"'}, {"&#39;", 5, '\''}};

// The tags serialiseFileXMLWriteNodeStart writes: indent, type, name hash, then the value and the type again.
constexpr const char* kIntTagFormat = "%s<%s name=\"%s\">%d</%s>\n";
constexpr const char* kFloatTagFormat = "%s<%s name=\"%s\">%f</%s>\n";
constexpr const char* kStringTagFormat = "%s<%s name=\"%s\">%s</%s>\n";
constexpr const char* kBlockTagFormat = "%s<%s name=\"%s\" size=\"%d\">";
constexpr const char* kCloseTagFormat = "</%s>\n";
constexpr const char* kPointerRefTagFormat = "%s<%s name=\"%s\" pointerRef=\"%d\">\n";
constexpr const char* kOpenTagFormat = "%s<%s name=\"%s\">\n";
constexpr const char* kEndTagFormat = "%s</%s>\n";

// What _serialiseFileXMLWrite puts before the tree: the header's fields as text (counted in the header's size), the
// XML declaration with its terminator (78 bytes) and the root's opening tag.
constexpr const char* kHeaderInfoFormat = "\nserialiseFileHeader Info:\n-------------------------\nsizeOf = %d\nidTag = %d\nfileType = %d\nfileVersion = %d\nglobalDebugLevel = %d\nsaveFlags = %d\ndataMemorySize = %d\nnodeMemorySize = %d\nnameMemorySize = %d\npointerRefMax = %d\n";
constexpr char kXmlDeclaration[] = "<?xml version=\"1.0\" encoding=\"ISO-8859-1\"?>\n<!-- XML savegame for Pinata -->\n";
static_assert(sizeof(kXmlDeclaration) == 78);
constexpr const char* kRootTagFormat = "<%s name=\"GhouliesXML\">\n";

// What _serialiseFileXMLRead looks for in the text.
constexpr const char* kCommentStart = "<!--";
constexpr const char* kCommentEnd = "-->";
constexpr const char* kSkipTagFormat = "</%s>";
constexpr const char* kRootName = "GhouliesXML";
constexpr const char* kAttributeName = "name";
constexpr const char* kAttributeSize = "size";
constexpr const char* kAttributePointerRef = "pointerRef";

// A block's bytes go out as letters, 'A' plus each nibble, at most 20000 letters per write.
constexpr uint32_t kBlockLettersMax = 20000;

// The node types the tags name: 1 to 17 hold a value, 21 is the root, the rest are structures (pointerRef kept).
constexpr uint32_t kTypeUnknown = 0xFFFF;
constexpr uint32_t kTypeNone = 0;
constexpr uint32_t kTypeNameMax = 256;
constexpr uint32_t kHexDigits = 16;  // the name attribute: a hash of up to 16 hex digits

// The characters a name may hold.
bool StartsName(int32_t c) {
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '[' || c == ']';
}

char Peek(const serialiseFile_s* xmlFile) {
  return static_cast<char>(*xmlFile->currentChar);
}

void Advance(serialiseFile_s* xmlFile, uint32_t count = 1) {
  xmlFile->currentChar += count;
}

// _itoa_s(value, text, size, 16): value in lower case hex.
void ToHex(uint32_t value, char* text, uint32_t size) {
  std::snprintf(text, size, "%x", value);
}

// atol and _atoi64 as the guest's CRT has them: a 32 bit long, saturated on overflow.
int32_t Atol(const char* text) {
  const long long value = std::strtoll(text, nullptr, 10);
  if (value > INT32_MAX) {
    return INT32_MAX;
  }
  if (value < INT32_MIN) {
    return INT32_MIN;
  }
  return static_cast<int32_t>(value);
}

int64_t Atoi64(const char* text) {
  return std::strtoll(text, nullptr, 10);
}

// The tag name's type (its hex value; 0xFFFF and above wrap, as the guest keeps the low half).
uint32_t ParseHex(const char* text, uint32_t count) {
  if (text == nullptr) {
    return 0;  // the guest reads the hash text from address 0, which holds zeros
  }
  return gl::glStringSupportCharToHex(text, static_cast<int32_t>(count)) & 0xFFFFu;
}

// A new value of `size` bytes in the tree's data memory.
uint8_t* AllocValue(serialiseTree_s* tree, uint32_t size, int32_t alignment) {
  return serialiseTreeAllocNodeData(tree, size, alignment);
}

// The text of a value read up to the next tag into meWriteString's buffer, the entities decoded. Retail quirk: each
// entity is compared with strcmp against the whole rest of the text, so it only matches at the very end of it;
// anywhere else the text is skipped up to its ';' and the entity reads back as a '&'.
void ReadValueText(serialiseFile_s* xmlFile) {
  char* out = g_escapedString;
  int32_t count = 0;
  if (Peek(xmlFile) != 0) {
    while (count < static_cast<int32_t>(kEscapedStringSize)) {
      const uint8_t* const position = xmlFile->currentChar;
      char c = static_cast<char>(*position);
      if (c == '<') {
        char skipped = Peek(xmlFile);
        while (skipped != 0) {
          Advance(xmlFile);
          if (skipped == '>') {
            break;
          }
          skipped = Peek(xmlFile);
        }
        break;
      }
      if (c == '&') {
        bool matched = false;
        for (const Entity& entity : kEntities) {
          if (gl::glStringCompare(reinterpret_cast<const char*>(position), entity.text) == 0) {
            xmlFile->currentChar = position + entity.length;
            c = entity.character;
            matched = true;
            break;
          }
        }
        if (!matched) {
          for (;;) {
            const uint8_t* const at = xmlFile->currentChar;
            xmlFile->currentChar = at + 1;
            if (*at == ';' || at[1] == 0) {
              break;
            }
          }
        }
      } else {
        xmlFile->currentChar = position + 1;
      }
      *out = c;
      ++count;
      ++out;
      if (Peek(xmlFile) == 0) {
        break;
      }
    }
  }
  *out = 0;
}

// A block's bytes, read back from their letters ('A' plus each nibble, high first).
void ReadBlock(serialiseFile_s* xmlFile, serialiseTree_s* tree, serialiseTreeNode_s* node, const char* letters, uint32_t size) {
  uint8_t* const block = AllocValue(tree, size + 4, 4);
  node->data = block;
  std::memcpy(block, &size, sizeof(size));
  for (uint32_t i = 0; i < size; ++i) {
    const uint32_t high = static_cast<uint8_t>(letters[2 * i]);
    const uint32_t low = static_cast<uint8_t>(letters[2 * i + 1]);
    block[4 + i] = static_cast<uint8_t>(((high + 255u) << 4) + low + 191u);
  }
  xmlFile->currentChar += size << 1;
}

// A block's bytes written as letters, 'A' plus each nibble (high first), in pieces of at most 20000 letters through
// meWriteString's buffer.
void WriteBlockLetters(serialiseFileWriteMemory_s* writeFile, const uint8_t* bytes, uint32_t size) {
  uint32_t remaining = size;
  do {
    uint32_t letters = remaining << 1;
    letters = std::min(kBlockLettersMax, letters);
    for (uint32_t i = 0; i < letters; i += 2) {
      const uint8_t byte = bytes[i / 2];
      g_escapedString[i] = static_cast<char>((byte >> 4) + 65);
      g_escapedString[i + 1] = static_cast<char>((byte & 0x0F) + 65);
    }
    g_escapedString[letters] = 0;
    serialiseFileXML_meWriteBlock(writeFile, g_escapedString, static_cast<int32_t>(letters));
    const uint32_t piece = letters >> 1;
    remaining -= piece;
    bytes += piece;
  } while (remaining != 0);
}

// A value of a node's data, host order.
template <typename T>
T ValueOf(const serialiseTreeNode_s* node) {
  T value{};
  std::memcpy(&value, node->data.get(), sizeof(T));
  return value;
}

template <typename T>
void SetValue(serialiseTreeNode_s* node, T value) {
  std::memcpy(node->data.get(), &value, sizeof(T));
}

}  // namespace

// _serialiseFileXMLPrepareRead(fileHeader, fileSize): an XML file reader positioned after the header, or null when the
// header is not an XML header. As the BIN reader's, the guest's keeps no pointer to the header; the native one keeps
// it, so the read works.
serialiseFile_s* serialiseFileXMLPrepareRead(const uint8_t* fileHeader, uint64_t fileSize) {
  if (LoadBig32(fileHeader + kHeaderIdTag) != kIdTag || LoadBig32(fileHeader + kHeaderFileType) != kFileTypeXML) {
    return nullptr;
  }
  auto* file = New<serialiseFile_s>();
  file->header = fileHeader;
  file->fileData = fileHeader;
  file->fileSize = fileSize;
  file->currentChar = fileHeader + LoadBig32(fileHeader + kHeaderSizeOf);
  return file;
}
DETIP_NATIVE(sub_8227C640, serialiseFileXMLPrepareRead);

// serialiseFileXMLWriteNodeEnd(node, indentCount, writeFile): writes node and its next siblings, each followed by its
// children and, for a structure, its end tag (named by the type in hex) one indent level up. Returns 1.
int32_t serialiseFileXMLWriteNodeEnd(const serialiseTreeNode_s* node, int32_t* indentCount, serialiseFileWriteMemory_s* writeFile) {
  char typeName[80];
  for (; node != nullptr; node = node->nextSibling) {
    serialiseFileXMLWriteNodeStart(node, indentCount, writeFile);
    serialiseFileXMLWriteNodeEnd(node->firstChild, indentCount, writeFile);
    ToHex(node->type, typeName, 16);
    if (IsStructureType(node->type)) {
      --*indentCount;
      const char* const indent = meCreateIndentString(*indentCount);
      serialiseFileXML_mePrintf(writeFile, kEndTagFormat, indent, typeName);
    }
  }
  return 1;
}
DETIP_NATIVE(sub_8227CF78, serialiseFileXMLWriteNodeEnd);

// meSkipWhitespace(xmlFile): moves past spaces, tabs and line ends. Returns the character reached (signed).
int32_t meSkipWhitespace(serialiseFile_s* xmlFile) {
  char c = Peek(xmlFile);
  while (c != 0) {
    if (c != ' ' && c != '\t' && c != '\r' && c != '\n') {
      break;
    }
    Advance(xmlFile);
    c = Peek(xmlFile);
  }
  return static_cast<signed char>(c);
}
DETIP_NATIVE(sub_8227D3B0, meSkipWhitespace);

// meGetAttribute(xmlFile, attributeValueString): reads `= "value"` into attributeValueString (terminated). 0 without
// the = or the opening quote, or when the value does not fit 112 characters. The text may end before the closing
// quote.
int32_t meGetAttribute(serialiseFile_s* xmlFile, char* attributeValueString) {
  if (Peek(xmlFile) != '=') {
    return 0;
  }
  Advance(xmlFile);
  meSkipWhitespace(xmlFile);
  if (Peek(xmlFile) != '"') {
    return 0;
  }
  Advance(xmlFile);
  int32_t length = 0;
  if (Peek(xmlFile) != 0) {
    for (;;) {
      const char c = Peek(xmlFile);
      if (length >= kAttributeValueSize) {
        return 0;
      }
      if (c == '"') {
        Advance(xmlFile);
        break;
      }
      attributeValueString[length] = c;
      ++length;
      Advance(xmlFile);
      if (Peek(xmlFile) == 0) {
        break;
      }
    }
  }
  attributeValueString[length] = 0;
  return 1;
}
DETIP_NATIVE(sub_8227D668, meGetAttribute);

// meWriteBlock(writeFile, buffer, length) (serialiseFileXML_meWriteBlock): appends length bytes to the write buffer,
// deflating it each time it fills. After a flush the rest of the block is also copied to the buffer's start once in
// full (then copied again in buffer sized pieces), however long it is. Returns what is left to write: 0, or length
// when that is not positive.
int32_t serialiseFileXML_meWriteBlock(serialiseFileWriteMemory_s* writeFile, const void* buffer, int32_t length) {
  const auto* const source = static_cast<const uint8_t*>(buffer);
  uint32_t written = 0;
  int32_t remaining = length;
  while (remaining > 0) {
    uint8_t* const current = writeFile->zipFromBufferCurPtr;
    int32_t count = static_cast<int32_t>(writeFile->zipFromBufferBasePtr.get() - current + kZipBufferSize);
    count = std::min(remaining, count);
    if (count != 0 && current != source + written) {
      std::memcpy(current, source + written, static_cast<uint32_t>(count));
    }
    written += static_cast<uint32_t>(count);
    remaining -= count;
    uint8_t* const next = current + count;
    writeFile->zipFromBufferCurPtr = next;
    if (writeFile->zipFromBufferBasePtr.get() - next + kZipBufferSize == 0) {
      file_write::DeflateZipBuffer(writeFile);
      uint8_t* const base = writeFile->zipFromBufferBasePtr;
      writeFile->zipFromBufferCurPtr = base;
      if (remaining != 0 && base != source + written) {
        std::memcpy(base, source + written, static_cast<uint32_t>(remaining));
      }
    }
  }
  return remaining;
}
DETIP_NATIVE(sub_8227DF28, serialiseFileXML_meWriteBlock);

// meCreateIndentString(size): a string of size spaces (at most 128) in a static buffer.
const char* meCreateIndentString(int32_t size) {
  const int32_t count = std::min(size, kIndentMax);
  std::memset(g_indentString, ' ', static_cast<size_t>(std::max(0, count)));
  g_indentString[std::max(0, count)] = 0;
  return g_indentString;
}
DETIP_NATIVE(sub_8227E0C0, meCreateIndentString);

// meGetTag(xmlFile, tag): the tag at the reader's position read: whether it closes, its name and up to eight
// attributes, up to its '>'. 0 when the text is not a tag (the guest copies 50 bytes of it for a debug message it never
// prints), on an unexpected character, or when an attribute's value is bad.
int32_t meGetTag(serialiseFile_s* xmlFile, serialiseFileXMLTag_s* tag) {
  int32_t ok = 1;
  if (Peek(xmlFile) != '<') {
    return 0;
  }
  Advance(xmlFile);
  tag->attributeCount = 0;
  tag->name[0] = 0;
  if (Peek(xmlFile) == '/') {
    tag->isEnd = 1;
    Advance(xmlFile);
  } else {
    tag->isEnd = 0;
  }
  meGetTagName(xmlFile, tag->name);
  for (int32_t i = 0; i < kXmlTagAttributeMax; ++i) {
    meSkipWhitespace(xmlFile);
    const int32_t c = static_cast<signed char>(Peek(xmlFile));
    if (c == '>') {
      Advance(xmlFile);
      return ok;
    }
    if (!StartsName(c)) {
      return 0;  // the guest prints "serialiseFileXML : Unexpected character %c" through its empty debug print
    }
    ++tag->attributeCount;
    serialiseFileXMLTagAttribute_s& attribute = tag->attributes[i];
    meGetTagName(xmlFile, attribute.nameString);
    meSkipWhitespace(xmlFile);
    if (meGetAttribute(xmlFile, attribute.valueString) == 0) {
      ok = 0;
    }
  }
  return ok;
}
DETIP_NATIVE(sub_8227D750, meGetTag);

// meWriteString(node): the node's string with &, <, >, " and ' escaped, in meWriteString's static buffer. Retail
// quirk: one index walks both strings, so after each escape the source skips as many characters as the escape wrote.
const char* meWriteString(const serialiseTreeNode_s* node) {
  const char* const source = reinterpret_cast<const char*>(node->data.get());
  const uint32_t length = static_cast<uint32_t>(std::strlen(source));
  uint32_t i = 0;
  while (i < length) {
    const char byte = source[i];
    const Entity* escape = nullptr;
    for (const Entity& entity : kEntities) {
      if (entity.character == byte) {
        escape = &entity;
        break;
      }
    }
    if (escape == nullptr) {
      g_escapedString[i] = byte;
      ++i;
      continue;
    }
    // strncpy_s(buffer + i, 20000 - i, escape, 19999 - i): the escape and its terminator, when they fit.
    if (i + escape->length < kEscapedStringSize) {
      std::memcpy(g_escapedString + i, escape->text, escape->length + 1);
    }
    i += escape->length;
  }
  g_escapedString[std::min(kEscapedStringSize, i)] = 0;
  return g_escapedString;
}
DETIP_NATIVE(sub_8227D8F0, meWriteString);

// mePrintf(writeFile, format, ...): the text formatted into mePrintf's buffer (at most 1023 characters; -1, and nothing
// written, when it does not fit, as _vsnprintf_s answers) and appended to the write buffer. The formatted length.
int32_t serialiseFileXML_mePrintf(serialiseFileWriteMemory_s* writeFile, const char* format, ...) {
  va_list arguments;
  va_start(arguments, format);
  int32_t length = std::vsnprintf(g_printBuffer, kPrintBufferSize, format, arguments);
  va_end(arguments);
  if (length < 0 || length > static_cast<int32_t>(kPrintBufferSize - 1)) {
    length = -1;
  }
  serialiseFileXML_meWriteBlock(writeFile, g_printBuffer, length);
  return length;
}
DETIP_NATIVE(sub_8227DEB0, serialiseFileXML_mePrintf);

// meGetTagName(xmlFile, name): the name at the reader's position (letters, digits, '_', '[' and ']', at most 255)
// copied into name and terminated, then the whitespace after it skipped; the character reached. An attribute's name
// has 16 bytes, so a longer one runs on into its value, as on the guest.
int32_t meGetTagName(serialiseFile_s* xmlFile, char* name) {
  uint32_t length = 0;
  for (;;) {
    const char c = Peek(xmlFile);
    if (c == 0 || !StartsName(static_cast<signed char>(c))) {
      break;
    }
    name[length] = c;
    Advance(xmlFile);
    ++length;
    // The guest checks the length once per five characters (an unrolled loop); 255 is a multiple of five.
    if (length % 5 == 0 && !(static_cast<int32_t>(length) < 255)) {
      break;
    }
  }
  name[length] = 0;
  return meSkipWhitespace(xmlFile);
}
DETIP_NATIVE(sub_8227D410, meGetTagName);

// meReadDataFromString(xmlFile, tree, node, dataString, dataSize): the value of node read from the text up to the next
// tag (a block from its letters at dataString instead) into a new value in the tree's data memory, by the node's type.
void meReadDataFromString(serialiseFile_s* xmlFile, serialiseTree_s* tree, serialiseTreeNode_s* node, const char* dataString, uint32_t dataSize) {
  if (node->type != kNodeBlock) {
    ReadValueText(xmlFile);
  }
  switch (node->type) {
    case kNodeFloat:
      node->data = AllocValue(tree, 4, 4);
      SetValue(node, static_cast<float>(std::atof(g_escapedString)));
      break;
    case kNodeInt:
    case kNodeBool:
    case kNodePointerRef:
    case kNodeAddress:
      node->data = AllocValue(tree, 4, 4);
      SetValue(node, static_cast<uint32_t>(Atol(g_escapedString)));
      break;
    case kNodeString:
    case kNodeEnum:
    case kNodeEnumMask: {
      const uint32_t length = static_cast<uint32_t>(std::strlen(g_escapedString));
      node->data = static_cast<uint8_t*>(ds::serialiseTreeNodeWriteString(&tree->dataMemory, length + 1, 4, g_escapedString));
      break;
    }
    case kNodeDouble:
      node->data = AllocValue(tree, 8, 4);
      SetValue(node, std::atof(g_escapedString));
      break;
    case kNodeInt64:
      node->data = AllocValue(tree, 8, 4);
      SetValue(node, static_cast<uint64_t>(Atoi64(g_escapedString)));
      break;
    case kNodeByte:
      node->data = AllocValue(tree, 1, 0);
      SetValue(node, static_cast<uint8_t>(Atol(g_escapedString)));
      break;
    case kNodeShort:
      node->data = AllocValue(tree, 2, 4);
      SetValue(node, static_cast<uint16_t>(Atol(g_escapedString)));
      break;
    case kNodeBlock:
      ReadBlock(xmlFile, tree, node, dataString, dataSize);
      break;
    case kNodeBits:
      node->data = AllocValue(tree, 4, 4);
      SetValue(node, static_cast<uint32_t>(Atoi64(g_escapedString)));
      break;
    default:
      break;
  }
  if (node->type == kNodeBlock) {
    Advance(xmlFile, 4);
  }
}
DETIP_NATIVE(sub_8227DA58, meReadDataFromString);

// serialiseFileXMLWriteNodeStart(node, indentCount, writeFile): the node's tag written at the current indent, named by
// its type in hex with its name hash in hex: a value in one line, a block's bytes as letters, a structure's opening tag
// (with its pointer number when it has one), after which the indent grows. Returns 1.
int32_t serialiseFileXMLWriteNodeStart(const serialiseTreeNode_s* node, int32_t* indentCount, serialiseFileWriteMemory_s* writeFile) {
  char name[16];      // the name hash in hex
  char typeName[16];  // the type in hex
  const char* const indent = meCreateIndentString(*indentCount);
  ToHex(node->variableNameHash, name, 8);
  ToHex(node->type, typeName, 16);
  const uint32_t type = node->type;
  switch (type) {
    case kNodeFloat:
      serialiseFileXML_mePrintf(writeFile, kFloatTagFormat, indent, typeName, name, static_cast<double>(ValueOf<float>(node)), typeName);
      return 1;
    case kNodeInt:
    case kNodeBool:
    case kNodePointerRef:
    case kNodeBits:
    case kNodeAddress:
      serialiseFileXML_mePrintf(writeFile, kIntTagFormat, indent, typeName, name, static_cast<int32_t>(ValueOf<uint32_t>(node)), typeName);
      return 1;
    case kNodeString:
    case kNodeEnum:
    case kNodeEnumMask:
      serialiseFileXML_mePrintf(writeFile, kStringTagFormat, indent, typeName, name, meWriteString(node), typeName);
      return 1;
    case kNodePointer:
    case kNodeRoot:
      return 1;
    case kNodeDouble:
      serialiseFileXML_mePrintf(writeFile, kFloatTagFormat, indent, typeName, name, ValueOf<double>(node), typeName);
      return 1;
    case kNodeInt64:
      serialiseFileXML_mePrintf(writeFile, kIntTagFormat, indent, typeName, name, static_cast<int32_t>(static_cast<uint32_t>(ValueOf<uint64_t>(node))), typeName);
      return 1;
    case kNodeByte:
      serialiseFileXML_mePrintf(writeFile, kIntTagFormat, indent, typeName, name, static_cast<int32_t>(ValueOf<uint8_t>(node)), typeName);
      return 1;
    case kNodeShort:
      serialiseFileXML_mePrintf(writeFile, kIntTagFormat, indent, typeName, name, static_cast<int32_t>(ValueOf<int16_t>(node)), typeName);
      return 1;
    case kNodeBlock: {
      const uint32_t size = ValueOf<uint32_t>(node);
      serialiseFileXML_mePrintf(writeFile, kBlockTagFormat, indent, typeName, name, static_cast<int32_t>(size));
      WriteBlockLetters(writeFile, node->data.get() + 4, size);
      serialiseFileXML_mePrintf(writeFile, kCloseTagFormat, typeName);
      return 1;
    }
    default:
      break;
  }
  // A module's own structure (above 1000, below the 0xFFFF end marker): the indent grows before its tag.
  const bool ownStructure = type > 1000 && type < 0xFFFF;
  if (!ownStructure && !(type >= kNodeStructure && type < kNodeMaxBasic)) {
    return 1;
  }
  if (ownStructure) {
    ++*indentCount;
  }
  if (node->data != nullptr && ValueOf<uint32_t>(node) != 0) {
    serialiseFileXML_mePrintf(writeFile, kPointerRefTagFormat, indent, typeName, name, static_cast<int32_t>(ValueOf<uint32_t>(node)));
  } else {
    serialiseFileXML_mePrintf(writeFile, kOpenTagFormat, indent, typeName, name);
  }
  if (!ownStructure) {
    ++*indentCount;
  }
  return 1;
}
DETIP_NATIVE(sub_8227CB50, serialiseFileXMLWriteNodeStart);

// _serialiseFileXMLWrite(writeStream): the save written as XML through the stream's write file: the binary header (its
// size counting the text that follows), the header's fields as text with its terminator, the XML declaration, the
// root's tag around the tree one indent in, then the deflate finished and the uncompressed size stored after it.
// Returns 1.
int32_t serialiseFileXMLWrite(serialiseStreamWrite_s* writeStream) {
  const serialiseTree_s* tree = writeStream->tree;
  serialiseFileWriteMemory_s* writeFile = &writeStream->writeFile;
  const serialiseTreeNode_s* firstChild = tree->rootNode->firstChild;
  int32_t indentCount = 1;
  char rootType[16];
  uint8_t header[kFileHeaderBytes] = {};
  file_write::FillHeader(header, tree, kFileTypeXML);

  auto field = [&header](uint32_t offset) {
    return static_cast<int32_t>(LoadBig32(header + offset));
  };
  std::snprintf(g_headerInfo, kHeaderInfoSize, kHeaderInfoFormat, field(kHeaderSizeOf), field(kHeaderIdTag), field(kHeaderFileType), field(kHeaderFileVersion), field(kHeaderGlobalDebugLevel), field(kHeaderSaveFlags), field(kHeaderDataMemorySize), field(kHeaderNodeMemorySize), field(kHeaderNameMemorySize), field(kHeaderPointerRefMax));
  const uint32_t length = static_cast<uint32_t>(std::strlen(g_headerInfo));
  StoreBig32(header + kHeaderSizeOf, LoadBig32(header + kHeaderSizeOf) + length);
  serialiseFileXML_meWriteBlock(writeFile, header, static_cast<int32_t>(kFileHeaderBytes));
  serialiseFileXML_meWriteBlock(writeFile, g_headerInfo, static_cast<int32_t>(length + 1));
  serialiseFileXML_meWriteBlock(writeFile, kXmlDeclaration, static_cast<int32_t>(sizeof(kXmlDeclaration)));
  ToHex(kNodeRoot, rootType, 16);
  serialiseFileXML_mePrintf(writeFile, kRootTagFormat, rootType);
  serialiseFileXMLWriteNodeEnd(firstChild, &indentCount, writeFile);
  serialiseFileXML_mePrintf(writeFile, kCloseTagFormat, rootType);
  return file_write::FinishSave(writeFile);
}
DETIP_NATIVE(sub_8227D060, serialiseFileXMLWrite);

// _serialiseFileXMLRead(xmlFile): the tree read back from the XML text after the header: comments skipped, a tag of an
// unknown type skipped up to its close, each value tag a node with its data, each structure tag a node that the
// following tags go in until its close tag, the root tag the tree's root. Returns the tree, null (and the tree freed)
// when a tag fails to read or a close tag does not match its node.
serialiseTree_s* _serialiseFileXMLRead(serialiseFile_s* xmlFile) {
  serialiseFileXMLTag_s tag{};
  char closeName[16];
  char skipTag[256];
  uint32_t ok = 1;
  serialiseTreeNode_s* lastChild = nullptr;

  const uint8_t* const header = xmlFile->header;
  xmlFile->currentChar = serialiseFileHeaderProcess(header, xmlFile->currentChar);
  // The guest's tree also takes whether enums were saved as ints (save flag bit 0 clear); the native tree has no use
  // for it.
  serialiseTree_s* tree = serialiseTreeCreate(LoadBig32(header + kHeaderDataMemorySize), LoadBig32(header + kHeaderNodeMemorySize) / kNodeBytes, LoadBig32(header + kHeaderPointerRefMax));
  std::vector<serialiseTreeNode_s*> stack;  // the guest's dsList_s of 8 byte blocks, the open node at +4 of each

  // The open node: the top of the stack. Retail quirk: before the first structure the guest reads it from address 4;
  // natively there is none.
  auto openNode = [&stack]() -> serialiseTreeNode_s* {
    return stack.empty() ? nullptr : stack.back();
  };

  bool freeTree = true;
  do {
    meSkipWhitespace(xmlFile);
    if (std::strncmp(reinterpret_cast<const char*>(xmlFile->currentChar), kCommentStart, 4) == 0) {
      Advance(xmlFile, 4);
      bool closed = false;
      while (Peek(xmlFile) != 0) {
        if (std::strncmp(reinterpret_cast<const char*>(xmlFile->currentChar), kCommentEnd, 3) == 0) {
          Advance(xmlFile, 3);
          closed = true;
          break;
        }
        Advance(xmlFile);
      }
      if (closed) {
        continue;
      }
    }

    ok &= static_cast<uint32_t>(meGetTag(xmlFile, &tag));
    if (tag.isEnd != 0) {
      // A close tag: it has to be the open node's type, written in hex; the node is done.
      serialiseTreeNode_s* const open = openNode();
      if (open == nullptr) {
        break;
      }
      ToHex(open->type, closeName, 16);
      if (gl::glStringCompare(tag.name, closeName) != 0) {
        break;  // the guest prints "serialiseFileXML : Invalid tag close tag (%d)" through its empty debug print
      }
      lastChild = open;
      stack.pop_back();
      if (stack.empty()) {
        freeTree = ok == 0;
        break;
      }
      continue;
    }

    const uint32_t type = ParseHex(tag.name, kTypeNameMax);
    if (type == kTypeUnknown) {
      // A tag of no known type: skipped up to its close tag.
      std::snprintf(skipTag, sizeof(skipTag), kSkipTagFormat, tag.name);
      const size_t length = std::strlen(skipTag);
      while (Peek(xmlFile) != 0) {
        if (std::strncmp(reinterpret_cast<const char*>(xmlFile->currentChar), skipTag, length) == 0) {
          Advance(xmlFile, static_cast<uint32_t>(length));
          break;
        }
        Advance(xmlFile);
      }
      continue;
    }
    const char* nameHash = nullptr;
    uint32_t size = 0;
    uint32_t pointerRef = 0;
    for (int32_t i = 0; i < static_cast<int32_t>(tag.attributeCount); ++i) {
      const serialiseFileXMLTagAttribute_s& attribute = tag.attributes[i];
      if (gl::glStringCompare(attribute.nameString, kAttributeName) == 0) {
        nameHash = attribute.valueString;
      } else if (gl::glStringCompare(attribute.nameString, kAttributeSize) == 0) {
        size = static_cast<uint32_t>(Atol(attribute.valueString));
      } else if (gl::glStringCompare(attribute.nameString, kAttributePointerRef) == 0) {
        pointerRef = static_cast<uint32_t>(Atol(attribute.valueString));
      }
    }
    if (type == kTypeNone) {
      continue;  // the guest prints "XML : Tag %s has no type" through its empty debug print
    }
    if (type < kNodeStructure) {
      // A value: a node after the last one, its data read from the text.
      const uint16_t hash = static_cast<uint16_t>(ParseHex(nameHash, kHexDigits));
      lastChild = serialiseTreeCreateNodeFromHash(tree, openNode(), lastChild, hash, static_cast<uint16_t>(type));
      meReadDataFromString(xmlFile, tree, lastChild, reinterpret_cast<const char*>(xmlFile->currentChar), size);
      continue;
    }
    serialiseTreeNode_s* node = nullptr;
    if (type == kNodeRoot) {
      node = serialiseTreeCreateNode(tree, nullptr, nullptr, kRootName, kNodeRoot);
      tree->rootNode = node;
    } else {
      // A structure: a node whose data holds its pointer number.
      const uint16_t hash = static_cast<uint16_t>(ParseHex(nameHash, kHexDigits));
      node = serialiseTreeCreateNodeFromHash(tree, openNode(), lastChild, hash, static_cast<uint16_t>(type));
      uint8_t* const data = AllocValue(tree, 4, 4);
      node->data = data;
      SetValue(node, pointerRef);
    }
    stack.push_back(node);
    lastChild = nullptr;
  } while (ok != 0);

  if (freeTree) {
    serialiseTreeDestroy(tree);
    tree = nullptr;
  }
  return tree;
}
DETIP_NATIVE(sub_8227C6B0, _serialiseFileXMLRead);

}  // namespace detip::native::serialise
