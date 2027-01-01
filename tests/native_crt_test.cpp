// DeTiP native: a self test of the native guest C runtime (lib/crt): qsort and bsearch must leave and find equal
// elements exactly where the guest's do, and tolower and the wide class tests must give the guest's answers.
//
// The native project builds it and ctest runs it (tests/CMakeLists.txt). To build it by hand:
//
//   C:\LLVM\bin\clang++.exe -std=c++23 -O1 -I native -fuse-ld=lld -o native_crt_test.exe
//     tests\native_crt_test.cpp lib\crt\*.cpp
//
// The expected orders come from a transcription of the retail disassembly of qsort (0x82ADFB18) and bsearch
// (0x82AE52C0), label by label, run over the same keys; the shortest case and the searches were also followed by hand.
// It prints every failed check and exits 1 when any failed.

#include <cstdint>
#include <cstdio>
#include <vector>

#include "lib/crt/crt.h"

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

// An element sorted on its key alone; id is where it started, so the order of equal keys shows.
struct Element {
  int32_t key;
  int32_t id;
};

int32_t CompareKeys(const void* a, const void* b) {
  const int32_t left = static_cast<const Element*>(a)->key;
  const int32_t right = static_cast<const Element*>(b)->key;
  return (left > right) - (left < right);
}

// count keys below mod from a linear congruential generator (the C library's classic constants), as the expected
// orders were made from.
std::vector<int32_t> GeneratedKeys(int count, int32_t mod, uint32_t seed) {
  std::vector<int32_t> keys;
  uint32_t x = seed;
  for (int i = 0; i < count; ++i) {
    x = (x * 1103515245u + 12345u) & 0x7FFFFFFFu;
    keys.push_back(static_cast<int32_t>((x >> 16) % static_cast<uint32_t>(mod)));
  }
  return keys;
}

// Sorts keys tagged with their indices and checks the ids come out in the guest's order.
void CheckSort(const char* name, const std::vector<int32_t>& keys, const std::vector<int32_t>& expected_ids) {
  std::vector<Element> elements;
  for (size_t i = 0; i < keys.size(); ++i) {
    elements.push_back({keys[i], static_cast<int32_t>(i)});
  }
  crt::qsort(elements.data(), static_cast<uint32_t>(elements.size()), sizeof(Element), CompareKeys);
  bool same = elements.size() == expected_ids.size();
  for (size_t i = 0; same && i < elements.size(); ++i) {
    same = elements[i].id == expected_ids[i];
  }
  if (!same) {
    std::printf("FAILED sort %s, ids:", name);
    for (const Element& element : elements) {
      std::printf(" %d", element.id);
    }
    std::printf("\n");
    ++g_failures;
  }
}

void TestQsort() {
  // Seven elements: the selection sort alone.
  CheckSort("short", {1, 0, 1, 0, 1, 0, 1}, {1, 3, 5, 4, 2, 6, 0});
  // Nine: one partition, then selection sorts.
  CheckSort("nine", {2, 2, 1, 2, 1, 2, 1, 2, 2}, {6, 2, 4, 0, 5, 3, 1, 7, 8});
  CheckSort("mixed", GeneratedKeys(40, 4, 7), {0, 38, 2, 37, 34, 25, 20, 19, 39, 9, 10, 30, 27, 5, 14, 24, 16, 8, 18, 7, 6, 1, 3, 23, 15, 13, 33, 12, 28, 29, 32, 31, 17, 4, 35, 36, 22, 21, 26, 11});
  CheckSort("wide", GeneratedKeys(100, 3, 12345), {0, 93, 92, 3, 91, 79, 78, 73, 72, 9, 65, 62, 60, 13, 14, 52, 51, 98, 18, 19, 44, 42, 41, 36, 34, 31, 28, 27, 26, 29, 96, 25, 32, 1, 2, 35, 4, 37, 38, 39, 85, 83, 21, 82, 20, 80, 46, 47, 48, 5, 6, 16, 15, 53, 76, 74, 56, 57, 8, 59, 69, 61, 11, 63, 64, 10, 66, 67, 68, 12, 70, 71, 58, 7, 55, 75, 54, 77, 50, 17, 45, 81, 43, 22, 84, 40, 86, 87, 88, 89, 90, 23, 24, 33, 94, 95, 30, 97, 49, 99});
  // All equal: every element stays where it is.
  std::vector<int32_t> same_ids;
  for (int32_t i = 0; i < 33; ++i) {
    same_ids.push_back(i);
  }
  CheckSort("same", std::vector<int32_t>(33, 5), same_ids);

  // Elements of an odd width, swapped byte by byte.
  char letters[] = "dbca";
  crt::qsort(letters, 4, 1, [](const void* a, const void* b) -> int32_t { return *static_cast<const char*>(a) - *static_cast<const char*>(b); });
  CHECK(letters[0] == 'a' && letters[1] == 'b' && letters[2] == 'c' && letters[3] == 'd');
}

void TestBsearch() {
  const std::vector<int32_t> keys = {1, 1, 1, 3, 3, 5, 5, 5, 5, 7, 9, 9};
  std::vector<Element> elements;
  for (size_t i = 0; i < keys.size(); ++i) {
    elements.push_back({keys[i], static_cast<int32_t>(i)});
  }
  // The index found for each key, -1 for none.
  const int32_t searches[][2] = {{0, -1}, {1, 2}, {2, -1}, {3, 3}, {5, 5}, {7, 9}, {9, 10}, {10, -1}};
  for (const auto& search : searches) {
    const Element key = {search[0], 0};
    const auto* found = static_cast<const Element*>(crt::bsearch(&key, elements.data(), static_cast<uint32_t>(elements.size()), sizeof(Element), CompareKeys));
    const int32_t index = found == nullptr ? -1 : static_cast<int32_t>(found - elements.data());
    if (index != search[1]) {
      std::printf("FAILED bsearch for %d: index %d, expected %d\n", search[0], index, search[1]);
      ++g_failures;
    }
  }
  const Element key = {1, 0};
  CHECK(crt::bsearch(&key, elements.data(), 0, sizeof(Element), CompareKeys) == nullptr);
  CHECK(crt::bsearch(&key, elements.data(), 1, sizeof(Element), CompareKeys) == elements.data());
}

void TestCharacters() {
  CHECK(crt::tolower('A') == 'a');
  CHECK(crt::tolower('Z') == 'z');
  CHECK(crt::tolower('a') == 'a');
  CHECK(crt::tolower('@') == '@');
  CHECK(crt::tolower('[') == '[');
  CHECK(crt::tolower(0xC0) == 0xC0);
  CHECK(crt::tolower(-1) == -1);

  for (char16_t c = 0; c < 0x200; ++c) {
    const bool space = c == u'\t' || c == u'\n' || c == u'\v' || c == u'\f' || c == u'\r' || c == u' ' || c == 0xA0;
    CHECK((crt::iswspace(c) != 0) == space);
    // The guest's table counts the superscripts two, three and one as digits too.
    const bool digit = (c >= u'0' && c <= u'9') || c == 0xB2 || c == 0xB3 || c == 0xB9;
    CHECK((crt::iswdigit(c) != 0) == digit);
  }
  CHECK(crt::iswspace(0xFFFF) == 0);
  CHECK(crt::iswspace(0x3000) == 0);
  CHECK(crt::iswctype(u'A', crt::kUpper | crt::kHex) == (crt::kUpper | crt::kHex));
  CHECK(crt::iswctype(u'\t', crt::kBlank) == crt::kBlank);
}

}  // namespace

int main() {
  TestQsort();
  TestBsearch();
  TestCharacters();
  if (g_failures != 0) {
    std::printf("%d checks failed\n", g_failures);
    return 1;
  }
  std::printf("all checks passed\n");
  return 0;
}
