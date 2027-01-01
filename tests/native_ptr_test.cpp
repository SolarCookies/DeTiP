// DeTiP native: a self test of Ptr, Fn, the native arena and the native allocator users (ds, gl_mem, the matrix stack).
//
// The native project builds it and ctest runs it in the preset's pointer mode (tests/CMakeLists.txt). To build
// it by hand with the sources it links against, in either pointer mode:
//
//   C:\LLVM\bin\clang++.exe -std=c++23 -O1 -I native -fuse-ld=lld -o native_ptr_test.exe
//     tests\native_ptr_test.cpp core\native_arena.cpp core\native_ptr.cpp
//     game\gl\gl_mem\gl_mem_support.cpp game\ds\ds_binarytree.cpp
//     game\ds\ds_bitarray.cpp game\ds\ds_dynamiclist.cpp game\ds\ds_handle.cpp
//     game\ds\ds_linkedlist.cpp game\ds\ds_list.cpp game\ds\ds_list2.cpp
//     game\ds\ds_memorycontainer.cpp game\ds\ds_pagelist.cpp game\ds\ds_tree.cpp
//     game\ml\ml_mtx\ml_mtx_stack.cpp game\ml\ml_mtx.cpp
//     game\anim\anim_blendshape.cpp game\anim\anim_jointmap.cpp
//     game\anim\anim_pose.cpp
//   (add -DDETIP_NATIVE_POINTER_BITS=32 for the 32 bit mode)
//
// It prints every failed check and exits 1 when any failed.

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

#include "game/anim/anim.h"
#include "game/anim/anim_types.h"
#include "game/ds/ds_binarytree.h"
#include "game/ds/ds_list.h"
#include "game/ds/ds_list2.h"
#include "game/ds/ds_memorycontainer.h"
#include "game/ds/ds_pagelist.h"
#include "game/ds/ds_types.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ml/ml_mtx/ml_mtx_stack.h"
#include "core/native_alloc.h"
#include "core/native_pointer_debug.h"
#include "core/native_ptr.h"

namespace {

using namespace detip::native;

int g_failures = 0;

void Check(bool ok, const char* what, int line) {
  if (!ok) {
    std::printf("FAILED line %d: %s\n", line, what);
    ++g_failures;
  }
}

#define CHECK(condition) Check((condition), #condition, __LINE__)

bool IsAligned(const void* pointer, uintptr_t alignment) {
  return (reinterpret_cast<uintptr_t>(pointer) & (alignment - 1)) == 0;
}

// A node of a singly linked chain, its link a Ptr, as native structs hold them.
struct Link {
  uint32_t value;
  Ptr<Link> next;
};

int Twice(int value) {
  return value * 2;
}

int Thrice(int value) {
  return value * 3;
}

// A struct holding a callback handle, as a guest layout does.
struct WithCallback {
  Fn<int (*)(int)> callback;
  Ptr<void> data;
};

void TestPointerBasics() {
#if DETIP_NATIVE_POINTER_BITS == 32
  CHECK(sizeof(Ptr<Link>) == 4 && sizeof(Link) == 8);
  CHECK(sizeof(WithCallback) == 8);
#else
  CHECK(sizeof(Ptr<Link>) == 8 && sizeof(Link) == 16);
#endif
  Ptr<Link> null{};
  CHECK(!null && null == nullptr && null.get() == nullptr);

  Link* first = New<Link>();
  Link* second = New<Link>();
  Link* third = New<Link>();
  CHECK(first != nullptr && second != nullptr && third != nullptr);
  CHECK(IsAligned(first, kDefaultAlignment) && IsAligned(second, kDefaultAlignment));
  first->value = 1;
  second->value = 2;
  third->value = 3;
  first->next = second;
  second->next = third;
  third->next = nullptr;

  uint32_t sum = 0;
  int count = 0;
  for (const Link* link = first; link != nullptr; link = link->next) {
    sum += link->value;
    ++count;
  }
  CHECK(sum == 6 && count == 3);
  CHECK(first->next == second && second->next->next == nullptr);
  CHECK(first->next->value == 2 && (*first->next).value == 2);

#if DETIP_NATIVE_POINTER_BITS == 32
  // The offset is the distance from the arena's base, never 0 for a block, and a struct copied byte for byte points at
  // the same objects.
  const uint32_t offset = first->next.Offset();
  CHECK(offset != 0 && offset == static_cast<uint32_t>(reinterpret_cast<uint8_t*>(second) - detail::g_arenaBase));
  CHECK(Ptr<Link>::FromOffset(offset).get() == second);
  CHECK(arena::Contains(first) && !arena::Contains(&sum));
#endif
  Link copy;
  std::memcpy(&copy, first, sizeof(Link));
  CHECK(copy.next == second);

  // Arrays and arithmetic through a Ptr.
  Ptr<uint32_t> values = NewArray<uint32_t>(8);
  for (uint32_t i = 0; i < 8; ++i) {
    CHECK(values[i] == 0);
    values[i] = i * 10;
  }
  Ptr<uint32_t> walk = values;
  walk += 3;
  CHECK(*walk == 30 && walk - values == 3 && walk > values);
  ++walk;
  CHECK(*walk == 40 && *(values + 7) == 70);
  Ptr<const uint32_t> constant = values;
  CHECK(constant[2] == 20);
  Ptr<void> opaque = values;
  CHECK(static_cast<uint32_t*>(opaque.get()) == values.get());
  DeleteArray(values.get());

  Delete(first);
  Delete(second);
  Delete(third);
}

void TestFunctionHandles() {
  WithCallback holder{};
  CHECK(!holder.callback && holder.callback == nullptr);
  holder.callback = Twice;
  CHECK(holder.callback(21) == 42);
  const WithCallback copy = holder;
  CHECK(copy.callback == holder.callback && copy.callback(5) == 10);
  holder.callback = Thrice;
  CHECK(holder.callback(5) == 15 && !(holder.callback == copy.callback));
#if DETIP_NATIVE_POINTER_BITS == 32
  const Fn<int (*)(int)> again = Twice;
  CHECK(again.Index() == copy.callback.Index() && again.Index() != 0);
#endif
}

void TestAllocator() {
  const arena::Stats before = arena::GetStats();

  // Alignment as asked, the size as asked, contents kept by a resize.
  void* page = Allocate(100, 4096);
  void* small = Allocate(24, 8);
  void* empty = Allocate(0);
  CHECK(page != nullptr && IsAligned(page, 4096) && AllocationSize(page) == 100);
  CHECK(small != nullptr && IsAligned(small, 8) && AllocationSize(small) == 24);
  CHECK(empty != nullptr && AllocationSize(empty) == 0);
  std::memset(small, 0x5A, 24);
  void* grown = Reallocate(small, 5000);
  CHECK(grown != nullptr && AllocationSize(grown) == 5000);
  const uint8_t* bytes = static_cast<const uint8_t*>(grown);
  bool kept = true;
  for (int i = 0; i < 24; ++i) {
    kept = kept && bytes[i] == 0x5A;
  }
  CHECK(kept);
  void* cleared = AllocateCleared(300);
  bool zero = true;
  for (int i = 0; i < 300; ++i) {
    zero = zero && static_cast<const uint8_t*>(cleared)[i] == 0;
  }
  CHECK(zero);

  // A large block's pages are reused once given back.
  void* large = Allocate(1 << 20);
  Free(large);
  void* large_again = Allocate(1 << 20);
  CHECK(large_again != nullptr);
#if DETIP_NATIVE_POINTER_BITS == 32
  CHECK(large_again == large);
  const arena::Stats during = arena::GetStats();
  CHECK(during.liveBlocks == before.liveBlocks + 5 && during.committedBytes >= (1u << 20));
#endif
  Free(large_again);
  Free(page);
  Free(grown);
  Free(empty);
  Free(cleared);
  Free(nullptr);

  // Many small blocks of mixed sizes, freed in another order, leave nothing behind.
  std::vector<void*> blocks;
  for (uint32_t i = 0; i < 4000; ++i) {
    void* block = Allocate(1 + (i * 37) % 3000);
    CHECK(block != nullptr);
    std::memset(block, static_cast<int>(i), 1 + (i * 37) % 3000);
    blocks.push_back(block);
  }
  for (size_t i = 0; i < blocks.size(); i += 2) {
    Free(blocks[i]);
  }
  for (size_t i = 1; i < blocks.size(); i += 2) {
    Free(blocks[i]);
  }
  const arena::Stats after = arena::GetStats();
  CHECK(after.liveBlocks == before.liveBlocks && after.liveBytes == before.liveBytes);
}

void TestGlMem() {
  gl::glMemInit();
  uint8_t* block = static_cast<uint8_t*>(gl::glMemAllocCleared(40));
  CHECK(block != nullptr && IsAligned(block, 16) && gl::glMemGetAllocSize(block) == 40 && block[39] == 0);
  gl::glMemClear1(block, 0x1FF, 40);
  CHECK(block[0] == 0xFF && block[39] == 0xFF);
  uint8_t* moved = static_cast<uint8_t*>(gl::glMemRealloc(block, 4000));
  CHECK(moved != nullptr && gl::glMemGetAllocSize(moved) == 4000 && moved[39] == 0xFF);
  CHECK(gl::glMemRealloc(nullptr, 16) == nullptr);
  uint8_t other[40];
  std::memset(other, 0xFF, sizeof(other));
  CHECK(gl::glMemCompare8X(moved, other, 40) == 0);
  other[37] = 0;
  CHECK(gl::glMemCompare8X(moved, other, 40) == 1);
  gl::glMemFree(moved);
  gl::glMemFree(nullptr);
}

void TestLists() {
  // A dsList_s grows (moving) as blocks go in; the field holding it follows.
  struct Holder {
    Ptr<ds::dsList_s> list;
  };
  Holder* holder = New<Holder>();
  holder->list = ds::dsListAllocX(sizeof(uint32_t), 4);
  CHECK(holder->list->base.get() == reinterpret_cast<uint8_t*>(holder->list.get()) + ds::kListHeaderSize);
  for (uint32_t i = 0; i < 100; ++i) {
    const uint32_t value = i * 3;
    ds::dsListInsertAndSetBlock(&holder->list, &value);
  }
  CHECK(holder->list->listSize == 100);
  bool in_order = true;
  for (uint32_t i = 0; i < 100; ++i) {
    uint32_t value;
    std::memcpy(&value, holder->list->base + i * 4, 4);
    in_order = in_order && value == i * 3;
  }
  CHECK(in_order);
  uint32_t* inserted = static_cast<uint32_t*>(ds::dsListInsertAt(&holder->list, 0));
  *inserted = 7;
  uint32_t front;
  uint32_t second;
  std::memcpy(&front, holder->list->base, 4);
  std::memcpy(&second, holder->list->base + 4, 4);
  CHECK(holder->list->listSize == 101 && front == 7 && second == 0);
  ds::dsList_s* clone = ds::dsListCloneX(holder->list);
  CHECK(clone->listSize == 101 && std::memcmp(clone->base, holder->list->base, 101 * 4) == 0);
  gl::glMemFree(clone);
  gl::glMemFree(holder->list);
  Delete(holder);

  // A dsList2_s keeps its data apart and can hand it to the spare lists.
  ds::dsList2_s* list2 = New<ds::dsList2_s>();
  ds::dsList2ConstructX(list2, 8, 2, 0);
  for (uint32_t i = 0; i < 50; ++i) {
    uint64_t value = i;
    ds::dsList2InsertAndSetBlock(list2, &value);
  }
  CHECK(list2->listSize == 50 && static_cast<uint32_t>(list2->top - list2->base) == 400);
  ds::dsList2_s* dupe = ds::dsList2Dupe(list2, 1);
  CHECK(dupe->listSize == 50 && std::memcmp(dupe->base, list2->base, 400) == 0);
  ds::dsList2Destruct(dupe);
  gl::glMemFree(dupe);
  ds::dsList2Destruct(list2);
  CHECK(list2->base == nullptr && list2->listSize == 0);
  Delete(list2);
}

// The nodes of a subtree in key order, with its black height checked on the way (0 when a red rule is broken).
int Walk(const ds::dsBinaryTree64Node_s* node, std::vector<uint64_t>& keys) {
  if (node == nullptr) {
    return 1;
  }
  const int lower = Walk(node->lower, keys);
  keys.push_back(node->comparisonValue);
  const int higher = Walk(node->higher, keys);
  const bool red = (node->colourAndData & 1) == 0;
  if (red && ((node->lower != nullptr && (node->lower->colourAndData & 1) == 0) || (node->higher != nullptr && (node->higher->colourAndData & 1) == 0))) {
    return 0;
  }
  if (lower == 0 || lower != higher) {
    return 0;
  }
  return lower + (red ? 0 : 1);
}

void TestBinaryTree() {
  ds::dsBinaryTree64_s* tree = New<ds::dsBinaryTree64_s>();
  ds::dsBinaryTree64Construct(tree, 64);
  CHECK(tree->nodeStack.blockSize == sizeof(Ptr<ds::dsBinaryTree64Node_s>));
  const uint32_t count = 2000;
  for (uint32_t i = 0; i < count; ++i) {
    const uint64_t key = (static_cast<uint64_t>(i) * 2654435761u) % 100003u + (uint64_t{1} << 40);
    ds::dsBinaryTree64AddNode(tree, key, i);
  }
  std::vector<uint64_t> keys;
  const int height = Walk(tree->rootNode, keys);
  CHECK(height > 0 && keys.size() == tree->nodeCount && tree->nodeCount == count);
  bool sorted = true;
  for (size_t i = 1; i < keys.size(); ++i) {
    sorted = sorted && keys[i - 1] < keys[i];
  }
  CHECK(sorted);

  // Delete every other key; the freed nodes go back to the page list and are reused.
  for (size_t i = 0; i < keys.size(); i += 2) {
    ds::dsBinaryTree64Node_s* node = tree->rootNode;
    while (node != nullptr && node->comparisonValue != keys[i]) {
      node = keys[i] < node->comparisonValue ? node->lower.get() : node->higher.get();
    }
    CHECK(node != nullptr);
    ds::dsBinaryTree64DeleteNode(tree, node);
  }
  std::vector<uint64_t> left;
  CHECK(Walk(tree->rootNode, left) > 0 && left.size() == keys.size() / 2 && tree->nodeCount == left.size());
  CHECK(tree->nodeMemory.numFreeBlocks == keys.size() - left.size());
  ds::dsBinaryTree64AddNode(tree, 5, 5);
  CHECK(tree->nodeMemory.numFreeBlocks == keys.size() - left.size() - 1);

  ds::dsList2Destruct(&tree->nodeStack);
  ds::dsMemoryContainerDestruct(&tree->nodeMemory.memoryContainer);
  Delete(tree);
}

void TestMemoryContainer() {
  ds::dsMemoryContainer_s* container = New<ds::dsMemoryContainer_s>();
  ds::dsMemoryContainerConstruct(container, 256);
  CHECK(container->lastUnit == &container->firstUnit);
  void* a = ds::dsMemoryContainerAlloc(container, 200, 1, 16);
  void* b = ds::dsMemoryContainerAlloc(container, 200, 1, 16);
  CHECK(a != nullptr && b != nullptr && IsAligned(b, 16) && container->lastUnit != &container->firstUnit);
  ds::dsMemoryContainerDestruct(container);
  CHECK(container->firstUnit.base == nullptr && container->lastUnit == &container->firstUnit);
  Delete(container);
}

void TestMatrixStack() {
  ml::mlMtx44 identity{};
  for (int i = 0; i < 4; ++i) {
    identity.m[i][i] = 1.0f;
  }
  ml::mlMtxStackReset();
  ml::mlMtx44 top;
  ml::mlMtxStackGet(&top);
  CHECK(std::memcmp(&top, &identity, sizeof(top)) == 0);
  CHECK(ml::mlMtxStackGetThread()->top == &ml::mlMtxStackGetThread()->mtx[0]);
}

void JointCallback(const ml::mlMtx44*, ml::mlMtx44*, ml::mlMtx44*, void*, uint32_t, uint32_t) {}

void TestAnim() {
  // The guest's layouts, where 32 bit pointers give them.
#if DETIP_NATIVE_POINTER_BITS == 32
  CHECK(sizeof(anim::animMixer_s) == 0x178 && sizeof(anim::animCtrl_s) == 0x278 && sizeof(skeleton::skeleton) == 0x9C);
  CHECK(anim::BlendShapeBufferBytes(10) == 120);
#endif

  // A blend shape buffer: each weight pointer at its own weight, no model weights.
  Ptr<float>* buffer = anim::animBlendShapeAlloc(5);
  const anim::animBlendShapeBuffer_s arrays = anim::BlendShapeArrays(buffer, 5);
  CHECK(gl::glMemGetAllocSize(buffer) == anim::BlendShapeBufferBytes(5));
  bool linked = true;
  for (uint32_t i = 0; i < 5; ++i) {
    linked = linked && arrays.weightPtrs[i] == &arrays.weights[i] && arrays.modelWeights[i] == nullptr;
  }
  CHECK(linked);
  arrays.weights[3] = 0.75f;
  float* modelWeight = New<float>();
  arrays.modelWeights[3] = modelWeight;
  anim::animBlendShapeUpdate(buffer, 5);
  CHECK(*modelWeight == 0.75f);
  Delete(modelWeight);
  gl::glMemFree(buffer);

  // A pose and its copy.
  anim::animPose_s* pose = anim::animPoseAllocExtended(3, 3, 1);
  CHECK(pose->valid == 1 && pose->noMtxBuffer == 0 && reinterpret_cast<const ml::mlMtx44*>(pose + 1)[2].m[3][3] == 1.0f);
  anim::animPose_s* copy = anim::animPoseAllocCopy(pose);
  CHECK(copy != pose && std::memcmp(copy, pose, sizeof(anim::animPose_s) + 3 * sizeof(ml::mlMtx44)) == 0);
  gl::glMemFree(copy);
  gl::glMemFree(pose);

  // A joint map keeps its three lists in step, sorted by joint; the indices end in 0xFFFF.
  anim::animJointMap_s* map = New<anim::animJointMap_s>();
  int* user = New<int>();
  CHECK(anim::meCreateSpaceInListsForFirstTime(map, 7, JointCallback, user) == 0);
  CHECK(anim::meCreateSpaceInListsForFirstTime(map, 3, JointCallback, nullptr) == 0);
  CHECK(anim::meCreateSpaceInListsForFirstTime(map, 9, nullptr, user) == 2);
  CHECK(map->indices->listSize == 4 && map->callbacks->listSize == 3 && map->userdata->listSize == 3);
  uint16_t joints[4];
  std::memcpy(joints, map->indices->base, sizeof(joints));
  CHECK(joints[0] == 3 && joints[1] == 7 && joints[2] == 9 && joints[3] == 0xFFFF);
  skeleton::skeletonJointCallbackHandle handle;
  std::memcpy(&handle, map->callbacks->base + sizeof(handle), sizeof(handle));
  CHECK(handle.get() == JointCallback);
  Ptr<void> stored;
  std::memcpy(&stored, map->userdata->base + sizeof(stored), sizeof(stored));
  CHECK(stored == user);
  anim::animJointMapFree(map);
  CHECK(map->indices == nullptr && map->callbacks == nullptr && map->userdata == nullptr);
  Delete(user);
  Delete(map);
}

}  // namespace

// The pointer debug's high arena: blocks far above 4 GB, a block from before it still freed where it came from, the
// allocator's checks passing over it, and the scan finding a pointer kept in 4 bytes and one 4 bytes off its alignment
// (64 bit pointer mode only: in 32 bit mode there is no high arena).
struct ScanFinds {
  int lowHalf = 0;
  int misaligned = 0;
  uint64_t holder = 0;
};

void OnScanFinding(const pointer_debug::Finding& finding, void* context) {
  auto& finds = *static_cast<ScanFinds*>(context);
  if (finding.inGlobals || finding.holder != finds.holder) {
    return;
  }
  finds.lowHalf += finding.kind == pointer_debug::Finding::Kind::kLowHalf && finding.offset == 4;
  finds.misaligned += finding.kind == pointer_debug::Finding::Kind::kMisaligned && finding.offset == 12;
}

void TestPointerDebug() {
#if DETIP_NATIVE_POINTER_BITS == 64
  void* before = Allocate(64);
  if (!pointer_debug::EnableHighArena(true)) {
    std::printf("native_ptr_test: the high arena's address space is taken; its checks are left out\n");
    Free(before);
    return;
  }
  CHECK(AllocationSize(before) == 64);
  Free(before);
  void* target = Allocate(200);
  const uint64_t address = reinterpret_cast<uint64_t>(target);
  CHECK(address >= pointer_debug::kHighArenaBase && address < pointer_debug::kHighArenaBase + pointer_debug::kHighArenaBytes);
  CHECK(pointer_debug::DescribeAddress(static_cast<uint32_t>(address) + 8).kind == pointer_debug::AddressInfo::Kind::kLiveBlock);
  TestAllocator();

  auto* holder = static_cast<uint8_t*>(AllocateCleared(32));
  const uint32_t low = static_cast<uint32_t>(address);
  std::memcpy(holder + 4, &low, sizeof(low));          // a pointer kept in a 4 byte slot
  std::memcpy(holder + 12, &address, sizeof(address));  // a whole pointer at an offset 4 but not 8 byte aligned
  std::memcpy(holder + 24, &address, sizeof(address));  // a pointer as it should be: not a find
  ScanFinds finds;
  finds.holder = reinterpret_cast<uint64_t>(holder);
  pointer_debug::Scan(OnScanFinding, &finds);
  CHECK(finds.lowHalf == 1 && finds.misaligned == 1);
  Free(holder);
  Free(target);
#endif
}

int main() {
  TestPointerBasics();
  TestFunctionHandles();
  TestAllocator();
  TestGlMem();
  TestLists();
  TestBinaryTree();
  TestMemoryContainer();
  TestMatrixStack();
  TestAnim();
  TestPointerDebug();  // last: it moves every later block into the high arena
  std::printf("native_ptr_test (%d bit pointers): %s\n", DETIP_NATIVE_POINTER_BITS, g_failures == 0 ? "all checks passed" : "checks failed");
  return g_failures == 0 ? 0 : 1;
}
