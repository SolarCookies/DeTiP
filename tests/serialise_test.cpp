// DeTiP native: a self test of the native serialise stream, the save data codec (game/serialise) and the native
// serialisers built on them.
//
// It writes a small structure through a native write stream and checks every byte of the save data against what the
// stage 1 algorithm (game/serialise in stage 1) lays out for the same calls, worked out by hand below; reads the save
// back through a read stream; and checks that reading save data and writing it again gives the same bytes. It does the
// same for the ds list serialisers (a dsList, a dsList2, a bit array, a linked list node) and a few module structures
// (a prim sphere, an imap coordinate, an A* path, a matrix, a float blend), their expected bytes laid out from the
// calls the stage 1 serialisers make. Given save files (a content file's save.txt, which it only reads), it does the
// round trip on each, reads every structure of a type it links a native serialiser for (vectors, rotations,
// quaternions, float blends, linked list nodes and the prim shapes) and writes them again, comparing the nodes, and
// reads its first sections.
//
// The native project builds it and ctest runs it in the preset's pointer mode (tests/CMakeLists.txt). To build
// it by hand with the sources it links against, in either pointer mode:
//
//   C:\LLVM\bin\clang++.exe -std=c++23 -O1 -I native -fuse-ld=lld -o serialise_test.exe
//     tests\serialise_test.cpp core\native_arena.cpp core\native_ptr.cpp
//     game\gl\gl_mem\gl_mem_support.cpp game\ds\*.cpp
//     game\ml\ml_serialise.cpp game\ml\ml_mtx.cpp game\ml\ml_rnd\ml_rnd.cpp
//     game\ml\ml_vec\ml_vec_angle.cpp ml\ml_vec_b3.cpp ml\ml_rsqrt.cpp
//     game\prim\*.cpp game\imap\imap_coord.cpp game\astar\astar_path.cpp
//     game\serialise\*.cpp game\serialise\serialise_stream\*.cpp
//     game\serialise\serialise_file\*.cpp game\serialise\serialise_stream\serialise_stream_read\*.cpp
//   (add -DDETIP_NATIVE_POINTER_BITS=32 for the 32 bit mode)
//
//   serialise_test.exe [paths of save.txt files]
//
// It prints every failed check and exits 1 when any failed.

#include <algorithm>
#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <vector>

#include "game/astar/astar.h"
#include "game/ds/ds_bitarray.h"
#include "game/ds/ds_list.h"
#include "game/ds/ds_list2.h"
#include "game/ds/ds_serialise.h"
#include "game/imap/imap.h"
#include "game/ml/ml_serialise.h"
#include "game/prim/prim.h"
#include "game/prim/prim_support.h"
#include "game/serialise/serialise.h"
#include "game/serialise/serialise_pending.h"
#include "game/serialise/serialise_savedata.h"
#include "game/skeleton/skeleton.h"
#include "core/native_alloc.h"
#include "core/native_ptr.h"

namespace {

using namespace detip::native;
using namespace detip::native::serialise;

int g_failures = 0;

void Check(bool ok, const char* what, int line) {
  if (!ok) {
    std::printf("FAILED line %d: %s\n", line, what);
    ++g_failures;
  }
}

#define CHECK(condition) Check((condition), #condition, __LINE__)

// The structures the test saves.
using Callback = void (*)();

struct thing_s {
  uint32_t count;
  float speed;
  uint16_t flags;
  uint8_t level;
  uint32_t alive;
  char name[8];
  uint8_t raw[3];
  Ptr<thing_s> next;
  Fn<Callback> callback;
  double extra;
  uint64_t big;
  Ptr<thing_s> other;
};

struct inner_s {
  uint32_t value;
};

struct holder_s {
  uint32_t first;
  inner_s inner;
};

struct other_s {
  uint32_t v;
};

void TestCallback() {}

constexpr uint32_t kThingType = 1234;
constexpr uint32_t kHolderType = 1236;
constexpr uint32_t kInnerType = 1237;
constexpr uint32_t kOtherType = 1238;

int32_t inner_Serialise(serialiseStream_s* stream, inner_s* inner) {
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(inner_s));
  RWInt(stream, &inner->value, "value");
  return 1;
}

int32_t other_Serialise(serialiseStream_s* stream, other_s* other) {
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(other_s));
  RWInt(stream, &other->v, "v");
  return 1;
}

int32_t holder_Serialise(serialiseStream_s* stream, holder_s* holder) {
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(holder_s));
  RWStructure(stream, &holder->inner, "inner", kInnerType, 1, inner_Serialise);  // inside an unregistered holder: not registered
  return 1;
}

int32_t thing_Serialise(serialiseStream_s* stream, thing_s* thing) {
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(thing_s));
  RWInt(stream, &thing->count, "count");
  RWFloat(stream, &thing->speed, "speed");
  RWShort(stream, &thing->flags, "flags");
  RWByte(stream, &thing->level, "level");
  RWBool(stream, &thing->alive, "alive");
  RWString(stream, thing->name, sizeof(thing->name), "name");
  RWBlock(stream, thing->raw, sizeof(thing->raw), "raw");
  RWPointer(stream, &thing->next, "next");
  RWFunction(stream, &thing->callback, "callback");
  RWDouble(stream, &thing->extra, "extraValue");
  RWInt64(stream, &thing->big, "big");
  RWPointer(stream, &thing->other, "other");
  serialiseStreamRW_AddressX(stream, &thing->count, "countAddress");  // the thing's own address: its number again
  return 1;
}

// What meSaveBegin writes first, then one push holding the test's structures.
void SerialiseAll(serialiseStream_s* stream, thing_s* thing, holder_s* holder, other_s* other) {
  serialiseFunctionAddress_Serialise(stream);
  if (serialiseStreamRW_Push(stream) == 0) {
    return;
  }
  RWStructure(stream, thing, "thing", kThingType, 1, thing_Serialise);
  RWStructure(stream, holder, "holder", kHolderType, 0, holder_Serialise);
  RWStructure(stream, other, "other", kOtherType, 1, other_Serialise);
  serialiseStreamRW_EndStructureX2(stream);
}

// The save data the stage 1 code leaves for SerialiseAll, laid out by hand from serialiseStreamWriteCreate,
// serialiseTreeCreateNode, the serialiseStreamWrite...X functions, serialiseStreamRW_* and
// serialiseStreamWriteRetrieveSaveData, with the guest's addresses swapped for the native pointer numbers (the thing
// 0x10000000, the other 0x10000004) and the default heap words.
class ExpectedSaveData {
 public:
  ExpectedSaveData() : bytes_(savedata::kSaveDataBytes, 0) {}

  void Word(uint32_t offset, uint32_t value) {
    for (int i = 0; i < 4; ++i) {
      bytes_[offset + i] = static_cast<uint8_t>(value >> (24 - 8 * i));
    }
  }

  void Half(uint32_t offset, uint16_t value) {
    bytes_[offset] = static_cast<uint8_t>(value >> 8);
    bytes_[offset + 1] = static_cast<uint8_t>(value);
  }

  void Bytes(uint32_t offset, std::initializer_list<uint8_t> values) {
    for (uint8_t value : values) {
      bytes_[offset++] = value;
    }
  }

  void Copy(uint32_t offset, const std::vector<uint8_t>& values) {
    std::copy(values.begin(), values.end(), bytes_.begin() + offset);
  }

  const std::vector<uint8_t>& bytes() const { return bytes_; }

 private:
  std::vector<uint8_t> bytes_;
};

constexpr uint32_t kNodeBase = 0x82C54E08;
constexpr uint32_t kDataBase = kNodeBase + 0x900000;
constexpr uint32_t kTree = 0x132264B0;
constexpr uint32_t kStack = 0x11DC0600;
constexpr uint32_t kPages = 0x141DE110;
constexpr uint32_t kNodeStart = 0x118;
constexpr uint32_t kDataStart = kNodeStart + 0x900000;
constexpr int kNone = -1;

struct ExpectedNode {
  int firstChild;
  int nextSibling;
  uint16_t type;
  uint16_t hash;
  int dataOffset;
};

// The nodes in the order they are made: the root, the eleven function addresses, the push, the thing and its values,
// the holder (unregistered), its inner structure (not registered inside it) and value, the other and its value.
constexpr ExpectedNode kExpectedNodes[] = {
    {1, kNone, 21, 0x0B31, kNone},     // 0 root "GhouliesXML"
    {kNone, 2, 17, 0x2AB8, 0},         // 1 address InvalidPointerFFFFFFFF
    {kNone, 3, 17, 0x6E79, 4},         // 2
    {kNone, 4, 17, 0x0538, 8},         // 3
    {kNone, 5, 17, 0x6DE5, 12},        // 4
    {kNone, 6, 17, 0x9BCB, 16},        // 5
    {kNone, 7, 17, 0x38DB, 20},        // 6
    {kNone, 8, 17, 0x262F, 24},        // 7
    {kNone, 9, 17, 0xB28F, 28},        // 8
    {kNone, 10, 17, 0x2DC7, 32},       // 9
    {kNone, 11, 17, 0xB0CE, 36},       // 10
    {kNone, 12, 17, 0x6E4E, 40},       // 11
    {13, kNone, 20, 0x0000, kNone},    // 12 push
    {14, 27, 1234, 0xEF1A, 44},        // 13 thing, registered
    {kNone, 15, 2, 0x5849, 48},        // 14 count
    {kNone, 16, 1, 0x2771, 52},        // 15 speed
    {kNone, 17, 13, 0xA6AD, 56},       // 16 flags
    {kNone, 18, 12, 0xBC18, 58},       // 17 level
    {kNone, 19, 4, 0x5011, 60},        // 18 alive
    {kNone, 20, 5, 0xFCC1, 64},        // 19 name
    {kNone, 21, 15, 0xF1EA, 72},       // 20 raw
    {kNone, 22, 8, 0x0F3F, 80},        // 21 next
    {kNone, 23, 8, 0x396D, 84},        // 22 callback
    {kNone, 24, 10, 0x6A61, 88},       // 23 extraValue
    {kNone, 25, 11, 0xAED2, 96},       // 24 big
    {kNone, 26, 8, 0x03C2, 104},       // 25 other
    {kNone, kNone, 17, 0x2A8F, 108},   // 26 countAddress
    {28, 30, 1236, 0x111E, kNone},     // 27 holder
    {29, kNone, 1237, 0x3FFC, kNone},  // 28 inner
    {kNone, kNone, 2, 0x571D, 112},    // 29 value
    {31, kNone, 1238, 0x03C2, 116},    // 30 other, registered
    {kNone, kNone, 2, 0x0076, 120},    // 31 v
};
constexpr uint32_t kExpectedNodeCount = sizeof(kExpectedNodes) / sizeof(kExpectedNodes[0]);
constexpr uint32_t kExpectedDataUsed = 124;

// The header and memory description of a save holding nodeCount nodes and dataUsed data bytes, as
// serialiseStreamWriteRetrieveSaveData lays them out with the default heap words.
void ExpectedHeader(ExpectedSaveData& e, uint32_t nodeCount, uint32_t dataUsed) {
  const uint32_t nodeUsed = nodeCount * 16;
  // serialiseFileHeader_s
  e.Word(0x00, 40);
  e.Word(0x04, 1234);
  e.Word(0x08, 1);
  e.Word(0x0C, 1);
  e.Word(0x18, dataUsed);
  e.Word(0x1C, nodeUsed);
  e.Word(0x24, 1);
  // serialiseSaveDataMemory_s
  e.Word(0x28, kNodeBase);
  e.Word(0x2C, 0x900000);
  e.Word(0x30, kDataBase);
  e.Word(0x34, dataUsed);
  e.Word(0x38, kTree);
  e.Word(0x3C, 0xF0);
  // the tree copy at +0x48: root, node memory, data memory, name memory
  const uint32_t t = 0x48;
  e.Word(t + 0x00, kNodeBase);
  e.Word(t + 0x0C, 0x900000);
  e.Word(t + 0x10, kNodeBase);
  e.Word(t + 0x14, kNodeBase + nodeUsed);
  e.Word(t + 0x18, kTree + 0x04);
  e.Word(t + 0x1C, 0x40000);
  e.Word(t + 0x20, 1);
  e.Word(t + 0x2C, 0x500000);
  e.Word(t + 0x30, kDataBase);
  e.Word(t + 0x34, kDataBase + dataUsed);
  e.Word(t + 0x38, kTree + 0x24);
  e.Word(t + 0x3C, 0x40000);
  e.Word(t + 0x40, 1);
  e.Word(t + 0x58, kTree + 0x44);
  e.Word(t + 0x5C, 0x40000);
  e.Word(t + 0x60, 1);
  // the pointer lookup: its node stack (dsList2_s), its page list, maxRef; the shadow buffer
  e.Word(t + 0x68, kStack);
  e.Word(t + 0x6C, kStack);
  e.Word(t + 0x70, kStack + 0x400);
  e.Half(t + 0x74, 4);
  e.Half(t + 0x76, 30);
  e.Word(t + 0x7C, 16);
  e.Word(t + 0x8C, 0x40000);
  e.Word(t + 0x90, kPages);
  e.Word(t + 0x94, kPages);
  e.Word(t + 0x98, kTree + 0x84);
  e.Word(t + 0x9C, 0x40000);
  e.Word(t + 0xAC, 1);
  e.Word(t + 0xB0, kNodeBase);
  e.Word(t + 0xB4, 0xE00000);
}

std::vector<uint8_t> ExpectedTestSaveData() {
  ExpectedSaveData e;
  ExpectedHeader(e, kExpectedNodeCount, kExpectedDataUsed);
  // the nodes
  for (uint32_t i = 0; i < kExpectedNodeCount; ++i) {
    const ExpectedNode& node = kExpectedNodes[i];
    const uint32_t at = kNodeStart + i * 16;
    e.Word(at + 0, node.firstChild == kNone ? 0u : kNodeBase + static_cast<uint32_t>(node.firstChild) * 16);
    e.Word(at + 4, node.nextSibling == kNone ? 0u : kNodeBase + static_cast<uint32_t>(node.nextSibling) * 16);
    e.Half(at + 8, node.type);
    e.Half(at + 10, node.hash);
    e.Word(at + 12, node.dataOffset == kNone ? 0u : kDataBase + static_cast<uint32_t>(node.dataOffset));
  }
  // the data: the function addresses, then the values in order, padding zero
  const uint32_t functions[] = {0xFFFFFFFF, 0x8253D108, 0x8253D130, 0x8255FBD8, 0x82399DA8, 0x824F5BB0, 0x824F5C80, 0x82312078, 0x8235F050, 0x8236F1A8, 0x8234DAF0};
  for (uint32_t i = 0; i < 11; ++i) {
    e.Word(kDataStart + i * 4, functions[i]);
  }
  const uint32_t d = kDataStart;
  e.Word(d + 44, 0x10000000);                                    // thing's number
  e.Word(d + 48, 7);                                             // count
  e.Word(d + 52, 0x3FC00000);                                    // speed 1.5
  e.Half(d + 56, 0x1234);                                        // flags
  e.Bytes(d + 58, {0xAB});                                       // level
  e.Word(d + 60, 1);                                             // alive
  e.Bytes(d + 64, {'a', 'b', 'c', 0, 0});                        // name: length + 2 bytes
  e.Bytes(d + 72, {0, 0, 0, 3, 1, 2, 3});                        // raw: size, bytes
  e.Word(d + 80, 0x10000000);                                    // next: the thing
  e.Word(d + 84, 0x8253D108);                                    // callback
  e.Bytes(d + 88, {0x40, 0, 0, 0, 0, 0, 0, 0});                  // extra 2.0
  e.Bytes(d + 96, {1, 2, 3, 4, 5, 6, 7, 8});                     // big
  e.Word(d + 104, 0x10000004);                                   // other
  e.Word(d + 108, 0x10000000);                                   // countAddress: the thing's address
  e.Word(d + 112, 5);                                            // inner value
  e.Word(d + 116, 0x10000004);                                   // other's number
  e.Word(d + 120, 9);                                            // v
  return e.bytes();
}

// The first differing offset of two buffers, or -1.
int64_t FirstDifference(const uint8_t* a, const uint8_t* b, uint64_t size) {
  for (uint64_t i = 0; i < size; ++i) {
    if (a[i] != b[i]) {
      return static_cast<int64_t>(i);
    }
  }
  return -1;
}

void TestWriteReadRoundTrip() {
  serialiseFunctionAddressInstall(0x8253D108, &TestCallback);

  auto* thing = New<thing_s>();
  auto* holder = New<holder_s>();
  auto* other = New<other_s>();
  thing->count = 7;
  thing->speed = 1.5f;
  thing->flags = 0x1234;
  thing->level = 0xAB;
  thing->alive = 1;
  std::memcpy(thing->name, "abc", 4);
  thing->raw[0] = 1;
  thing->raw[1] = 2;
  thing->raw[2] = 3;
  thing->next = thing;
  thing->callback = &TestCallback;
  thing->extra = 2.0;
  thing->big = 0x0102030405060708ull;
  thing->other = reinterpret_cast<thing_s*>(other);
  holder->inner.value = 5;
  other->v = 9;

  serialiseStreamWrite_s* writeStream = serialiseStreamWriteCreate();
  SerialiseAll(&writeStream->stream, thing, holder, other);
  std::vector<uint8_t> saveData(savedata::kSaveDataBytes);
  CHECK(serialiseStreamWriteRetrieveSaveData(&writeStream->stream, saveData.data()) == 1);
  serialiseStreamWriteDestroy(writeStream);

  const std::vector<uint8_t> expected = ExpectedTestSaveData();
  const int64_t difference = FirstDifference(saveData.data(), expected.data(), savedata::kSaveDataBytes);
  if (difference >= 0) {
    std::printf("  save data differs at +0x%llX: 0x%02X, expected 0x%02X\n", static_cast<unsigned long long>(difference), saveData[difference], expected[difference]);
  }
  CHECK(difference < 0);

  // Read it back into new structures.
  serialiseTree_s* tree = meLoadSaveData(saveData.data(), saveData.size());
  CHECK(tree != nullptr);
  if (tree == nullptr) {
    return;
  }
  std::vector<uint8_t> again(savedata::kSaveDataBytes);
  CHECK(serialiseTreeWriteSaveData(tree, again.data()) == savedata::kSaveDataBytes);
  CHECK(again == saveData);

  auto* thing2 = New<thing_s>();
  auto* holder2 = New<holder_s>();
  auto* other2 = New<other_s>();
  serialiseStreamRead_s* readStream = serialiseStreamReadCreate(tree);
  SerialiseAll(&readStream->stream, thing2, holder2, other2);
  CHECK(thing2->count == 7);
  CHECK(thing2->speed == 1.5f);
  CHECK(thing2->flags == 0x1234);
  CHECK(thing2->level == 0xAB);
  CHECK(thing2->alive == 1);
  CHECK(std::strcmp(thing2->name, "abc") == 0);
  CHECK(thing2->raw[0] == 1 && thing2->raw[1] == 2 && thing2->raw[2] == 3);
  CHECK(thing2->next == thing2);
  CHECK(thing2->callback.get() == &TestCallback);
  CHECK(thing2->extra == 2.0);
  CHECK(thing2->big == 0x0102030405060708ull);
  CHECK(holder2->inner.value == 5);
  CHECK(other2->v == 9);
  CHECK(thing2->other.get() == reinterpret_cast<thing_s*>(other2));  // read before the other: patched when it was read
  CHECK(readStream->stream.success == 1);
  serialiseStreamReadDestroy(readStream);
  serialiseTreeDestroy(tree);

  // A field the save lacks reads as zero; a stub stream reads nothing.
  serialiseTree_s* tree2 = meLoadSaveData(saveData.data(), saveData.size());
  serialiseStreamRead_s* readStream2 = serialiseStreamReadCreate(tree2);
  uint32_t missing = 99;
  CHECK(RWInt(&readStream2->stream, &missing, "missing") == 0 && missing == 0);
  serialiseStreamSetStubMode(&readStream2->stream, 1);
  uint32_t untouched = 99;
  CHECK(RWInt(&readStream2->stream, &untouched, "count") == 0 && untouched == 99);
  serialiseStreamReadDestroy(readStream2);
  serialiseTreeDestroy(tree2);

  Delete(thing);
  Delete(holder);
  Delete(other);
  Delete(thing2);
  Delete(holder2);
  Delete(other2);
}

// A block of numbers saved big endian.
void TestBlockArray() {
  uint32_t values[2] = {0x11223344, 0xAABBCCDD};
  serialiseStreamWrite_s* writeStream = serialiseStreamWriteCreate();
  RWBlockArray(&writeStream->stream, values, 2, "values");
  CHECK(values[0] == 0x11223344 && values[1] == 0xAABBCCDD);
  std::vector<uint8_t> saveData(savedata::kSaveDataBytes);
  CHECK(serialiseStreamWriteRetrieveSaveData(&writeStream->stream, saveData.data()) == 1);
  serialiseStreamWriteDestroy(writeStream);
  const uint8_t expected[] = {0, 0, 0, 8, 0x11, 0x22, 0x33, 0x44, 0xAA, 0xBB, 0xCC, 0xDD};
  CHECK(std::memcmp(saveData.data() + kDataStart, expected, sizeof(expected)) == 0);

  serialiseTree_s* tree = meLoadSaveData(saveData.data(), saveData.size());
  serialiseStreamRead_s* readStream = serialiseStreamReadCreate(tree);
  uint32_t read[2] = {};
  RWBlockArray(&readStream->stream, read, 2, "values");
  CHECK(read[0] == 0x11223344 && read[1] == 0xAABBCCDD);
  serialiseStreamReadDestroy(readStream);
  serialiseTreeDestroy(tree);
}

// A save as the stage 1 write stream builds it, from the calls a stage 1 serialiser makes (each test lists them, worked
// out by hand from the stage 1 source): the nodes in the order they are made, each linked after the last child of the
// structure it is in, every value at its guest alignment in the data memory, big endian. Save() lays the tree out as
// serialiseStreamWriteRetrieveSaveData does, with the native pointer numbers for the guest's addresses.
class ExpectedTree {
 public:
  ExpectedTree() {
    nodes_.push_back(Node{.type = kNodeRoot, .hash = kRootHash});
    open_.push_back(0);
  }

  // A structure node the next values go into until End: registered with its pointer number, or not (0).
  void Begin(uint16_t type, const char* name, uint32_t pointerNumber) {
    const int node = AddNode(type, name);
    if (pointerNumber != 0) {
      nodes_[node].data = AddWord(pointerNumber);
    }
    open_.push_back(node);
  }

  void Push() { Begin(kNodeStructurePush, "", 0); }
  void End() { open_.pop_back(); }

  void Int(const char* name, uint32_t value) { nodes_[AddNode(kNodeInt, name)].data = AddWord(value); }
  void Bool(const char* name, uint32_t value) { nodes_[AddNode(kNodeBool, name)].data = AddWord(value); }
  void Float(const char* name, float value) { nodes_[AddNode(kNodeFloat, name)].data = AddWord(std::bit_cast<uint32_t>(value)); }
  void PointerRef(const char* name, uint32_t value) { nodes_[AddNode(kNodePointerRef, name)].data = AddWord(value); }

  void Short(const char* name, uint16_t value) {
    const int node = AddNode(kNodeShort, name);
    nodes_[node].data = AddData(2, 2);
    savedata::Store16(&data_[nodes_[node].data], value);
  }

  void Byte(const char* name, uint8_t value) {
    const int node = AddNode(kNodeByte, name);
    nodes_[node].data = AddData(1, 1);
    data_[nodes_[node].data] = value;
  }

  // A block: its size word, then its bytes as given.
  void Block(const char* name, const std::vector<uint8_t>& bytes) {
    const int node = AddNode(kNodeBlock, name);
    const int at = AddData(4 + static_cast<uint32_t>(bytes.size()), 4);
    StoreBig32(&data_[at], static_cast<uint32_t>(bytes.size()));
    std::copy(bytes.begin(), bytes.end(), data_.begin() + at + 4);
    nodes_[node].data = at;
  }

  std::vector<uint8_t> Save() const {
    ExpectedSaveData e;
    ExpectedHeader(e, static_cast<uint32_t>(nodes_.size()), static_cast<uint32_t>(data_.size()));
    for (uint32_t i = 0; i < nodes_.size(); ++i) {
      const Node& node = nodes_[i];
      const uint32_t at = kNodeStart + i * 16;
      e.Word(at + 0, node.firstChild == kNone ? 0u : kNodeBase + static_cast<uint32_t>(node.firstChild) * 16);
      e.Word(at + 4, node.nextSibling == kNone ? 0u : kNodeBase + static_cast<uint32_t>(node.nextSibling) * 16);
      e.Half(at + 8, node.type);
      e.Half(at + 10, node.hash);
      e.Word(at + 12, node.data == kNone ? 0u : kDataBase + static_cast<uint32_t>(node.data));
    }
    e.Copy(kDataStart, data_);
    return e.bytes();
  }

 private:
  static constexpr uint16_t kRootHash = 0x0B31;  // "GhouliesXML"

  struct Node {
    int firstChild = kNone;
    int nextSibling = kNone;
    int lastChild = kNone;
    uint16_t type = 0;
    uint16_t hash = 0;
    int data = kNone;
  };

  // A node after the last child of the open structure (serialiseTreeCreateNode after the stream's current node).
  int AddNode(uint16_t type, const char* name) {
    const int index = static_cast<int>(nodes_.size());
    nodes_.push_back(Node{.type = type, .hash = static_cast<uint16_t>(skeleton::meGetVariableNameHash(name))});
    Node& parent = nodes_[open_.back()];
    if (parent.lastChild == kNone) {
      parent.firstChild = index;
    } else {
      nodes_[parent.lastChild].nextSibling = index;
    }
    parent.lastChild = index;
    return index;
  }

  // size bytes of data memory at alignment (the data memory starts 8 byte aligned), as serialiseTreeAllocNodeData.
  int AddData(uint32_t size, uint32_t alignment) {
    const uint32_t at = (static_cast<uint32_t>(data_.size()) + alignment - 1) & ~(alignment - 1);
    data_.resize(at + size, 0);
    return static_cast<int>(at);
  }

  int AddWord(uint32_t value) {
    const int at = AddData(4, 4);
    StoreBig32(&data_[at], value);
    return at;
  }

  std::vector<Node> nodes_;
  std::vector<int> open_;
  std::vector<uint8_t> data_;
};

// The save data a write stream holds, compared with what the stage 1 algorithm lays out; reports the first difference.
bool SameAsExpected(serialiseStream_s* writeStream, const std::vector<uint8_t>& expected, std::vector<uint8_t>* saveData) {
  saveData->assign(savedata::kSaveDataBytes, 0);
  CHECK(serialiseStreamWriteRetrieveSaveData(writeStream, saveData->data()) == 1);
  const int64_t difference = FirstDifference(saveData->data(), expected.data(), savedata::kSaveDataBytes);
  if (difference >= 0) {
    std::printf("  save data differs at +0x%llX: 0x%02X, expected 0x%02X\n", static_cast<unsigned long long>(difference), (*saveData)[difference], expected[difference]);
  }
  return difference < 0;
}

// The ds serialisers: a dsList (its header, then a push of its blocks), a dsList2 (its header, then its blocks), a
// missing dsList, a bit array and a linked list node, inside one registered structure.
struct listItem_s {
  uint32_t a;
  float b;
};

struct listPair_s {
  uint16_t x;
  uint16_t y;
  float z;
};

struct lists_s {
  Ptr<ds::dsList_s> items;
  ds::dsList2_s pairs;
  Ptr<ds::dsList_s> none;
  Ptr<ds::dsBitArray_s> bits;
  ds::dsLinkedListNode_s node;
};

constexpr uint32_t kListsType = 1300;          // a test structure type
constexpr uint32_t kLinkedListNodeType = 1003;  // dsLinkedListNode_s, as award and cam save it

int32_t lists_Serialise(serialiseStream_s* stream, lists_s* lists) {
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(lists_s));
  for (uint8_t* block = ds::dsListSerialiseInitX(stream, &lists->items, sizeof(listItem_s), "items", 0); block != nullptr; block = ds::dsListSerialiseLoopX(stream, lists->items, block)) {
    auto* item = reinterpret_cast<listItem_s*>(block);
    RWInt(stream, &item->a, "a");
    RWFloat(stream, &item->b, "b");
  }
  for (uint8_t* block = ds::dsList2SerialiseInitX(stream, &lists->pairs, sizeof(listPair_s), "pairs"); block != nullptr; block = ds::dsList2SerialiseLoopX(stream, &lists->pairs, block)) {
    auto* pair = reinterpret_cast<listPair_s*>(block);
    RWShort(stream, &pair->x, "x");
    RWShort(stream, &pair->y, "y");
    RWFloat(stream, &pair->z, "z");
  }
  ds::dsListSerialiseInitX(stream, &lists->none, sizeof(listItem_s), "none", 0);  // no list: its header only
  ds::dsBitArraySerialise(stream, &lists->bits, "bits");
  RWStructure(stream, &lists->node, "node", kLinkedListNodeType, 1, ds::dsLinkedListNode_Serialise);
  return 1;
}

constexpr uint8_t kBitBytes[] = {0xA5, 0x0F, 0x03};

// What the stage 1 serialisers make of the lists above (ds_list.cpp, ds_list2.cpp, ds_bitarray.cpp, ds_linkedlist.cpp):
// the list headers are unregistered locals; the dsList blocks follow its header in a push, the dsList2 blocks follow
// its header directly; the node registers, as the lists structure does. itemsCapacity is the dsList's room in blocks.
std::vector<uint8_t> ExpectedListsSaveData(uint32_t itemsCapacity) {
  const uint32_t listsNumber = kFirstPointerId;
  const uint32_t nodeNumber = kFirstPointerId + kPointerIdStep;
  ExpectedTree e;
  e.Begin(kListsType, "lists", listsNumber);
  e.Begin(kNodeStructure, "items", 0);
  e.Bool("exists", 1);
  e.Int("allocSize", 5);
  e.Int("listSize", 3);
  e.Int("listAllocatedSize", itemsCapacity);
  e.End();
  e.Push();
  for (uint32_t i = 0; i < 3; ++i) {
    e.Begin(kNodeStructure, "ListItem", 0);
    e.Int("a", 10 + i);
    e.Float("b", 0.5f * static_cast<float>(i));
    e.End();
  }
  e.End();
  e.Begin(kNodeStructure, "pairs", 0);
  e.Int("allocSize", 4);
  e.Int("listSize", 2);
  e.Int("listAllocatedSize", 4);
  e.End();
  for (uint32_t i = 0; i < 2; ++i) {
    e.Begin(kNodeStructure, "ListItem", 0);
    e.Short("x", static_cast<uint16_t>(0x100 + i));
    e.Short("y", static_cast<uint16_t>(0x200 + i));
    e.Float("z", 1.25f + static_cast<float>(i));
    e.End();
  }
  e.Begin(kNodeStructure, "none", 0);
  e.Bool("exists", 0);
  e.Int("allocSize", 0);
  e.Int("listSize", 0);
  e.Int("listAllocatedSize", 0);
  e.End();
  e.Begin(kNodeStructure, "bits", 0);
  e.Int("numberOfBits", 20);
  e.End();
  e.Begin(kNodeStructure, "bitArray", 0);
  e.Block("base", {std::begin(kBitBytes), std::end(kBitBytes)});
  e.End();
  e.Begin(kLinkedListNodeType, "node", nodeNumber);
  e.PointerRef("_prevPtr", 0);
  e.PointerRef("_nextPtr", nodeNumber);
  e.End();
  e.End();
  return e.Save();
}

void TestDsLists() {
  auto* lists = New<lists_s>();
  lists->items = ds::dsListAllocX(sizeof(listItem_s), 5);
  for (uint32_t i = 0; i < 3; ++i) {
    auto* item = static_cast<listItem_s*>(ds::dsListInsert(&lists->items));
    item->a = 10 + i;
    item->b = 0.5f * static_cast<float>(i);
  }
  ds::dsList2ConstructX(&lists->pairs, sizeof(listPair_s), 4, 0);
  for (uint32_t i = 0; i < 2; ++i) {
    auto* pair = static_cast<listPair_s*>(ds::dsList2Insert(&lists->pairs));
    pair->x = static_cast<uint16_t>(0x100 + i);
    pair->y = static_cast<uint16_t>(0x200 + i);
    pair->z = 1.25f + static_cast<float>(i);
  }
  lists->bits = ds::dsBitArrayAlloc(20);
  std::memcpy(lists->bits->base.get(), kBitBytes, sizeof(kBitBytes));
  lists->node.nextPtr = &lists->node;

  serialiseStreamWrite_s* writeStream = serialiseStreamWriteCreate();
  RWStructure(&writeStream->stream, lists, "lists", kListsType, 1, lists_Serialise);
  std::vector<uint8_t> saveData;
  CHECK(SameAsExpected(&writeStream->stream, ExpectedListsSaveData(5), &saveData));
  serialiseStreamWriteDestroy(writeStream);

  // Read back into empty lists, then written again: the same bytes, but for the dsList's room. A read makes the list
  // for its saved capacity, then dsListInsertAndClearBulk reallocates it for exactly the blocks read, so a dsList read
  // and saved again saves its size as its capacity, as on the guest.
  serialiseTree_s* tree = meLoadSaveData(saveData.data(), saveData.size());
  serialiseStreamRead_s* readStream = serialiseStreamReadCreate(tree);
  auto* read = New<lists_s>();
  CHECK(RWStructure(&readStream->stream, read, "lists", kListsType, 1, lists_Serialise));
  serialiseStreamReadDestroy(readStream);
  serialiseTreeDestroy(tree);

  const ds::dsList_s* items = read->items;
  CHECK(items != nullptr && items->listSize == 3 && items->allocSize == 5 && items->max - items->base == 3 * static_cast<int>(sizeof(listItem_s)));
  for (uint32_t i = 0; items != nullptr && i < 3; ++i) {
    const auto* item = reinterpret_cast<const listItem_s*>(items->base.get()) + i;
    CHECK(item->a == 10 + i && item->b == 0.5f * static_cast<float>(i));
  }
  CHECK(read->pairs.listSize == 2 && read->pairs.allocSize == 4 && read->pairs.blockSize == sizeof(listPair_s));
  for (uint32_t i = 0; i < read->pairs.listSize; ++i) {
    const auto* pair = reinterpret_cast<const listPair_s*>(read->pairs.base.get()) + i;
    CHECK(pair->x == 0x100 + i && pair->y == 0x200 + i && pair->z == 1.25f + static_cast<float>(i));
  }
  CHECK(read->none == nullptr);
  CHECK(read->bits != nullptr && read->bits->numberOfBits == 20 && std::memcmp(read->bits->base.get(), kBitBytes, sizeof(kBitBytes)) == 0);
  CHECK(read->node.prevPtr == nullptr && read->node.nextPtr == &read->node);

  serialiseStreamWrite_s* again = serialiseStreamWriteCreate();
  RWStructure(&again->stream, read, "lists", kListsType, 1, lists_Serialise);
  std::vector<uint8_t> saveAgain;
  CHECK(SameAsExpected(&again->stream, ExpectedListsSaveData(3), &saveAgain));
  serialiseStreamWriteDestroy(again);
}

// Module serialisers: a prim sphere (its head at the sphere's own address), an imap coordinate, an A* path (a dsList of
// units, each with an unregistered vector inside), a matrix (one block of big endian floats) and a float blend, inside
// one registered structure, so every member structure registers but the path's.
struct shapes_s {
  prim::PrimSphere_s sphere;
  imap::imapCoord_s coord;
  Ptr<ds::dsList_s> path;
  ml::mlMtx44 mtx;
  ml::mlFloatBlend_s blend;
};

constexpr uint32_t kShapesType = 1301;  // test structure types
constexpr uint32_t kCoordType = 1302;
constexpr uint32_t kMtxType = 1017;    // mlMtx44, as the light and skeleton save it
constexpr uint32_t kBlendType = 1018;  // mlFloatBlend_s, as the weather saves it
constexpr uint16_t kQuatType = 1015;   // mlQuat, as the camera and skeleton save it
constexpr uint16_t kPrimUnionType = 9053;  // PrimUnion_u, as a hit result saves it

int32_t shapes_Serialise(serialiseStream_s* stream, shapes_s* shapes) {
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(shapes_s));
  RWStructure(stream, &shapes->sphere, "sphere", prim::kTypeIdPrimSphere, 1, prim::PrimSphere_Serialise);
  RWStructure(stream, &shapes->coord, "coord", kCoordType, 1, imap::imapCoord_Serialise);
  astar::aStarPathSerialise(stream, &shapes->path);
  RWStructure(stream, &shapes->mtx, "basisMtx", kMtxType, 1, ml::mlMtx_Serialise);
  RWStructure(stream, &shapes->blend, "blend", kBlendType, 1, ml::mlFloatBlend_Serialise);
  return 1;
}

float MatrixValue(uint32_t row, uint32_t column) {
  return static_cast<float>(row * 4 + column) + 0.5f;
}

// What the stage 1 serialisers make of the shapes (prim_sphere.cpp, prim_unit.cpp, imap_coord.cpp, astar_path.cpp,
// ds_list.cpp, ml_vec.cpp, ml_mtx.cpp, ml_floatblend.cpp). The sphere and its head lie at the shapes' own address, so
// they share its number; the path's units are unregistered, so the vector inside each does not register either.
// pathCapacity is the path list's room in blocks.
std::vector<uint8_t> ExpectedShapesSaveData(uint32_t pathCapacity) {
  const uint32_t shapesNumber = kFirstPointerId;
  const uint32_t centreNumber = kFirstPointerId + kPointerIdStep;
  const uint32_t coordNumber = kFirstPointerId + 2 * kPointerIdStep;
  const uint32_t mtxNumber = kFirstPointerId + 3 * kPointerIdStep;
  const uint32_t blendNumber = kFirstPointerId + 4 * kPointerIdStep;
  ExpectedTree e;
  e.Begin(kShapesType, "shapes", shapesNumber);
  e.Begin(prim::kTypeIdPrimSphere, "sphere", shapesNumber);
  e.Begin(prim::kTypeIdPrimUnit, "head", shapesNumber);
  e.Byte("type", 3);
  e.Byte("size", 4);
  e.Byte("valid", 1);
  e.End();
  e.Begin(ml::kTypeIdVec, "centre", centreNumber);
  e.Float("x", 1.0f);
  e.Float("y", 2.0f);
  e.Float("z", 3.0f);
  e.End();
  e.Float("radius", 4.5f);
  e.End();
  e.Begin(kCoordType, "coord", coordNumber);
  e.Int("x", 7);
  e.Int("z", 9);
  e.End();
  e.Begin(kNodeStructure, "pathPtr", 0);
  e.Bool("exists", 1);
  e.Int("allocSize", 4);
  e.Int("listSize", 2);
  e.Int("listAllocatedSize", pathCapacity);
  e.End();
  e.Push();
  for (uint32_t i = 0; i < 2; ++i) {
    e.Begin(kNodeStructure, "ListItem", 0);
    e.Int("node", 5 + i);
    e.Begin(ml::kTypeIdVec, "position", 0);
    e.Float("x", 1.5f + static_cast<float>(i));
    e.Float("y", 2.5f);
    e.Float("z", 3.5f);
    e.End();
    e.Float("radius", 0.25f);
    e.End();
  }
  e.End();
  e.Begin(kMtxType, "basisMtx", mtxNumber);
  std::vector<uint8_t> matrix;
  for (uint32_t row = 0; row < 4; ++row) {
    for (uint32_t column = 0; column < 4; ++column) {
      const uint32_t bits = std::bit_cast<uint32_t>(MatrixValue(row, column));
      matrix.insert(matrix.end(), {static_cast<uint8_t>(bits >> 24), static_cast<uint8_t>(bits >> 16), static_cast<uint8_t>(bits >> 8), static_cast<uint8_t>(bits)});
    }
  }
  e.Block("mlMtx", matrix);
  e.End();
  e.Begin(kBlendType, "blend", blendNumber);
  e.Float("value", 1.0f);
  e.Float("to", 2.0f);
  e.Float("from", 3.0f);
  e.Float("blendTime", 4.0f);
  e.Float("elapsedTime", 5.0f);
  e.Float("min", 6.0f);
  e.Float("max", 7.0f);
  e.Bool("wrap", 1);
  e.End();
  e.End();
  return e.Save();
}

void TestModuleSerialisers() {
  auto* shapes = New<shapes_s>();
  shapes->sphere.head = prim::PrimUnit_s{.type = 3, .size = 4, .valid = 1, .unknown_03 = 0};
  shapes->sphere.centre = ml::mlVec{1.0f, 2.0f, 3.0f};
  shapes->sphere.radius = 4.5f;
  shapes->coord = imap::imapCoord_s{.x = 7, .z = 9};
  shapes->path = ds::dsListAllocX(sizeof(astar::aStarPathUnit_s), 4);
  for (int32_t i = 0; i < 2; ++i) {
    auto* unit = static_cast<astar::aStarPathUnit_s*>(ds::dsListInsert(&shapes->path));
    unit->node = 5 + i;
    unit->position = ml::mlVec{1.5f + static_cast<float>(i), 2.5f, 3.5f};
    unit->radius = 0.25f;
  }
  for (uint32_t row = 0; row < 4; ++row) {
    for (uint32_t column = 0; column < 4; ++column) {
      shapes->mtx.m[row][column] = MatrixValue(row, column);
    }
  }
  shapes->blend = ml::mlFloatBlend_s{.value = 1.0f, .to = 2.0f, .from = 3.0f, .blendTime = 4.0f, .elapsedTime = 5.0f, .min = 6.0f, .max = 7.0f, .wrap = true};

  serialiseStreamWrite_s* writeStream = serialiseStreamWriteCreate();
  RWStructure(&writeStream->stream, shapes, "shapes", kShapesType, 1, shapes_Serialise);
  std::vector<uint8_t> saveData;
  CHECK(SameAsExpected(&writeStream->stream, ExpectedShapesSaveData(4), &saveData));
  serialiseStreamWriteDestroy(writeStream);

  serialiseTree_s* tree = meLoadSaveData(saveData.data(), saveData.size());
  serialiseStreamRead_s* readStream = serialiseStreamReadCreate(tree);
  auto* read = New<shapes_s>();
  CHECK(RWStructure(&readStream->stream, read, "shapes", kShapesType, 1, shapes_Serialise));
  serialiseStreamReadDestroy(readStream);
  serialiseTreeDestroy(tree);

  CHECK(read->sphere.head.type == 3 && read->sphere.head.size == 4 && read->sphere.head.valid == 1);
  CHECK(read->sphere.centre.x == 1.0f && read->sphere.centre.y == 2.0f && read->sphere.centre.z == 3.0f && read->sphere.radius == 4.5f);
  CHECK(read->coord.x == 7 && read->coord.z == 9);
  const ds::dsList_s* path = read->path;
  CHECK(path != nullptr && path->listSize == 2 && path->allocSize == 4);
  for (uint32_t i = 0; path != nullptr && i < path->listSize; ++i) {
    const auto* unit = reinterpret_cast<const astar::aStarPathUnit_s*>(path->base.get()) + i;
    CHECK(unit->node == static_cast<int32_t>(5 + i) && unit->position.x == 1.5f + static_cast<float>(i) && unit->position.y == 2.5f && unit->position.z == 3.5f && unit->radius == 0.25f);
  }
  CHECK(std::memcmp(&read->mtx, &shapes->mtx, sizeof(ml::mlMtx44)) == 0);
  CHECK(read->blend.value == 1.0f && read->blend.to == 2.0f && read->blend.from == 3.0f && read->blend.max == 7.0f && read->blend.wrap);

  serialiseStreamWrite_s* again = serialiseStreamWriteCreate();
  RWStructure(&again->stream, read, "shapes", kShapesType, 1, shapes_Serialise);
  std::vector<uint8_t> saveAgain;
  CHECK(SameAsExpected(&again->stream, ExpectedShapesSaveData(2), &saveAgain));  // the path read holds exactly its units
  serialiseStreamWriteDestroy(again);
}

// The bytes of a node's value that a save keeps, host order as the tree holds it: a string's characters and their
// terminator (the byte the guest copies after them is whatever followed in its source), a block's size word and bytes.
uint32_t ValueBytes(const serialiseTreeNode_s* node) {
  const uint8_t* data = node->data;
  if (data == nullptr) {
    return 0;
  }
  switch (node->type) {
    case kNodeByte:
      return 1;
    case kNodeShort:
      return 2;
    case kNodeDouble:
    case kNodeInt64:
      return 8;
    case kNodeString:
      return static_cast<uint32_t>(std::strlen(reinterpret_cast<const char*>(data))) + 1;
    case kNodeBlock: {
      uint32_t size = 0;
      std::memcpy(&size, data, sizeof(size));
      return 4 + size;
    }
    default:
      return 4;
  }
}

// Whether a node and the one written again from what was read of it hold the same: the same type, name (but for the
// top node, which the test writes unnamed), value and children. Pointer numbers are compared only as there or not: a
// pointer read from part of a save has no target to point at, and a native write numbers structures its own way.
bool SameSubtree(const serialiseTreeNode_s* saved, const serialiseTreeNode_s* written, bool compareName) {
  if (saved->type != written->type || (compareName && saved->variableNameHash != written->variableNameHash)) {
    return false;
  }
  const bool numbered = saved->type == kNodePointerRef || saved->type == kNodeAddress || IsStructureType(saved->type);
  if (numbered) {
    if ((saved->data == nullptr) != (written->data == nullptr)) {
      return false;
    }
  } else {
    const uint32_t bytes = ValueBytes(saved);
    if (bytes != ValueBytes(written) || (bytes != 0 && std::memcmp(saved->data.get(), written->data.get(), bytes) != 0)) {
      return false;
    }
  }
  const serialiseTreeNode_s* a = saved->firstChild;
  const serialiseTreeNode_s* b = written->firstChild;
  for (; a != nullptr && b != nullptr; a = a->nextSibling, b = b->nextSibling) {
    if (!SameSubtree(a, b, true)) {
      return false;
    }
  }
  return a == nullptr && b == nullptr;
}

// Every node of a structure type in the tree, in tree order.
std::vector<serialiseTreeNode_s*> NodesOfType(serialiseTree_s* tree, uint16_t type) {
  std::vector<serialiseTreeNode_s*> found;
  std::vector<serialiseTreeNode_s*> pending = {tree->rootNode};
  while (!pending.empty()) {
    serialiseTreeNode_s* node = pending.back();
    pending.pop_back();
    for (; node != nullptr; node = node->nextSibling) {
      if (node->type == type) {
        found.push_back(node);
      }
      if (node->firstChild != nullptr) {
        pending.push_back(node->firstChild);
      }
    }
  }
  return found;
}

// Each structure of `type` in a save read through its native serialiser into a new T, then all of them written
// through it again: each written structure must hold what the saved one does. Returns how many there were.
template <typename T>
uint32_t RoundTripStructures(serialiseTree_s* tree, uint16_t type, int32_t (*serialise)(serialiseStream_s*, T*), const char* what) {
  const std::vector<serialiseTreeNode_s*> saved = NodesOfType(tree, type);
  if (saved.empty()) {
    return 0;
  }
  std::vector<T*> objects;
  serialiseStreamRead_s* readStream = serialiseStreamReadCreate(tree);
  for (serialiseTreeNode_s* node : saved) {
    T* object = New<T>();
    objects.push_back(object);
    serialiseStreamReadBeginStructureX2(&readStream->stream, node, object, nullptr, type);
    serialise(&readStream->stream, object);
    serialiseStreamReadEndStructureX(&readStream->stream, object);
  }
  serialiseStreamReadDestroy(readStream);

  serialiseStreamWrite_s* writeStream = serialiseStreamWriteCreate();
  for (uint32_t i = 0; i < saved.size(); ++i) {
    serialiseStreamWriteBeginStructureX(&writeStream->stream, objects[i], nullptr, type, saved[i]->data != nullptr ? 1u : 0u);
    serialise(&writeStream->stream, objects[i]);
    serialiseStreamRW_EndStructureX2(&writeStream->stream);
  }
  uint32_t differing = 0;
  const serialiseTreeNode_s* written = writeStream->tree->rootNode->firstChild;
  for (uint32_t i = 0; i < saved.size(); ++i, written = written != nullptr ? written->nextSibling.get() : nullptr) {
    if (written == nullptr || !SameSubtree(saved[i], written, false)) {
      ++differing;
    }
  }
  serialiseStreamWriteDestroy(writeStream);
  for (T* object : objects) {
    Delete(object);
  }
  if (differing != 0) {
    std::printf("FAILED: %u of %zu %s structures (type %u) differ once read and written again\n", differing, saved.size(), what, type);
    ++g_failures;
  }
  return static_cast<uint32_t>(saved.size());
}

// The structures of a save that the test links a native serialiser for, each read and written again.
void TestSavedStructures(serialiseTree_s* tree) {
  uint32_t count = 0;
  count += RoundTripStructures(tree, ml::kTypeIdVec, ml::mlVec_Serialise, "mlVec");
  count += RoundTripStructures(tree, ml::kTypeIdRot, ml::mlRot_Serialise, "mlRot_s");
  count += RoundTripStructures(tree, kQuatType, ml::mlQuat_Serialise, "mlQuat");
  count += RoundTripStructures(tree, kBlendType, ml::mlFloatBlend_Serialise, "mlFloatBlend_s");
  count += RoundTripStructures(tree, kLinkedListNodeType, ds::dsLinkedListNode_Serialise, "dsLinkedListNode_s");
  count += RoundTripStructures(tree, prim::kTypeIdPrimUnit, prim::PrimUnit_Serialise, "PrimUnit_s");
  count += RoundTripStructures(tree, prim::kTypeIdPrimCylinder, prim::PrimCylinder_Serialise, "PrimCylinder_s");
  count += RoundTripStructures(tree, prim::kTypeIdPrimTri, prim::PrimTri_Serialise, "PrimTri_s");
  count += RoundTripStructures(tree, kPrimUnionType, prim::PrimUnion_Serialise, "PrimUnion_u");
  std::printf("  %u structures read and written again natively\n", count);
}

// A save file: its save data read and written again must give the same bytes, and its first sections read.
void TestSaveFile(const char* path) {
  std::ifstream file(path, std::ios::binary);
  if (!file) {
    std::printf("FAILED: cannot open %s\n", path);
    ++g_failures;
    return;
  }
  const std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
  // The content file: the saving scene's 512 byte prefix, the 48 byte save game header, then the save data.
  // A file that does not hold a save (too short, or a header meLoadTree turns down, as some empty slots have) is passed
  // over: the guest does not load it either.
  constexpr uint64_t kSaveDataStart = 0x200 + savedata::kSaveGameHeaderBytes;
  serialiseFileBIN_s reader{};
  if (bytes.size() < kSaveDataStart + savedata::kSaveDataBytes || meLoadTree(bytes.data() + kSaveDataStart, bytes.size() - kSaveDataStart, &reader) == 0) {
    std::printf("  %s: not a save, passed over\n", path);
    return;
  }
  const uint8_t* saveData = bytes.data() + kSaveDataStart;
  serialiseTree_s* tree = meLoadSaveData(saveData, bytes.size() - kSaveDataStart);
  CHECK(tree != nullptr);
  if (tree == nullptr) {
    return;
  }
  std::vector<uint8_t> again(savedata::kSaveDataBytes);
  CHECK(serialiseTreeWriteSaveData(tree, again.data()) == savedata::kSaveDataBytes);
  const int64_t difference = FirstDifference(again.data(), saveData, savedata::kSaveDataBytes);
  if (difference >= 0) {
    std::printf("  round trip differs at +0x%llX: 0x%02X, the save has 0x%02X\n", static_cast<unsigned long long>(difference), again[difference], saveData[difference]);
  }
  CHECK(difference < 0);
  std::printf("  %s: %u nodes, %u data bytes, round trip %s\n", path, serialiseTreeGetNodeCount(tree), serialiseTreeGetDataBytes(tree), difference < 0 ? "exact" : "DIFFERS");
  TestSavedStructures(tree);

  // As meLoadBegin and meLoadMain read it: the function addresses, then the sections in a push, each a
  // serialiseSection whose type says what follows (3, an app scene, first).
  serialiseStreamRead_s* readStream = serialiseStreamReadCreate(tree);
  serialiseStream_s* stream = &readStream->stream;
  serialiseFunctionAddress_Serialise(stream);
  CHECK(stream->success == 1);
  CHECK(serialiseStreamRW_Push(stream) == 1);
  serialiseStreamSetIsSerialisingLoop(stream, 1);
  int32_t section = 0;
  uint32_t sections = 0;
  int32_t firstSection = -1;
  while (serialiseStreamRW_BeginStructureX(stream, &section, nullptr, 6007, 0) != 0) {
    serialiseSection_Serialise(stream, &section);
    serialiseStreamRW_EndStructureX2(stream);
    if (firstSection < 0) {
      firstSection = section;
    }
    ++sections;
    if (serialiseStreamRW_Push(stream) != 0) {
      serialiseStreamRW_EndStructureX2(stream);  // the section's contents, skipped
    }
  }
  CHECK(firstSection == 3);
  std::printf("  %u sections, the first of type %d\n", sections, firstSection);
  serialiseStreamReadDestroy(readStream);
  serialiseTreeDestroy(tree);
}

}  // namespace

// The calls into modules that are not native yet, which the test never makes.
namespace detip::native::assetman {

[[noreturn]] void Unreachable() {
  std::printf("FAILED: a pending function was called\n");
  std::abort();
}
void* assetManOpen_821D1CD0(const uint8_t*) { Unreachable(); }
int32_t assetId_Serialise(serialise::serialiseStream_s*, uint8_t*) { Unreachable(); }
int32_t assetIdText_Serialise(serialise::serialiseStream_s*, char*) { Unreachable(); }
void* assetManAsset_Serialise(serialise::serialiseStream_s*, void*, const uint8_t*) { Unreachable(); }
int32_t assetManGetAidFromAsset(const void*, uint8_t*) { Unreachable(); }

}  // namespace detip::native::assetman

namespace detip::native::obj {
void objFactoryDeleteInst(objInst_s*) { assetman::Unreachable(); }
void objFactoryLoadFromStream(serialise::serialiseStream_s*, objInst_s**, void*, const char*, const objParams_s*) { assetman::Unreachable(); }
void objFactorySerialiseWrite(serialise::serialiseStream_s*, objInst_s*, const char*) { assetman::Unreachable(); }
}  // namespace detip::native::obj

namespace detip::native::ui {
uiXuiSystem_s* uiSystemInstGetXuiSystem() { assetman::Unreachable(); }
void* uiXuiSystemGetInstance(uiXuiSystem_s*, uint32_t) { assetman::Unreachable(); }
}  // namespace detip::native::ui

namespace detip::native::render {
ml::mlMtx44* render_D3DXMatrixMultiply(ml::mlMtx44*, const ml::mlMtx44*, const ml::mlMtx44*) { assetman::Unreachable(); }
}  // namespace detip::native::render

namespace detip::native::ml {
float mlAngleClosestOf2(float, float, float) { assetman::Unreachable(); }
}  // namespace detip::native::ml

// The A* data the path's other functions ask, which the test never calls.
namespace detip::native::astar {
bool _aStarDataPPAreNodesConnected(const aStarData_s*, int32_t, int32_t) { assetman::Unreachable(); }
}  // namespace detip::native::astar

// meGetVariableNameHash's native version lives in game/skeleton (skeleton_build.cpp), whose other functions need half
// the game: the test has its own copy of the hash.
namespace detip::native::skeleton {
uint32_t meGetVariableNameHash(const char* name) {
  if (name == nullptr) {
    return 0;
  }
  uint32_t hash = 0;
  for (const char* at = name; *at != 0; ++at) {
    hash = hash * 33 + (static_cast<uint32_t>(static_cast<int32_t>(static_cast<int8_t>(*at))) & 0xFFFF);
  }
  return hash & 0xFFFF;
}
}  // namespace detip::native::skeleton

int main(int argc, char** argv) {
  TestWriteReadRoundTrip();
  TestBlockArray();
  TestDsLists();
  TestModuleSerialisers();
  for (int i = 1; i < argc; ++i) {
    TestSaveFile(argv[i]);
  }
  if (g_failures != 0) {
    std::printf("%d checks failed\n", g_failures);
    return 1;
  }
  std::printf("all serialise checks passed\n");
  return 0;
}
