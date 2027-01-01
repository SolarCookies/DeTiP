#include "game/modding/packets/packet_ring.h"

#include <algorithm>
#include <iterator>
#include <vector>

namespace detip::native::modding::packets {

namespace {

// The leaves from the top one round to the right, and the one that opens the next page last.
constexpr std::array<uint32_t, kRingLeaves> kLeafOrder = {1, 2, 4, 7, 6, 5, 3, 0};

// Puts as many packets on the leaves as fit, the last leaf left for the next page when they are more. How many it put.
size_t Fill(RingPage& page, std::span<const uint32_t> leaves, std::span<const Packet* const> packets, bool more) {
  const size_t room = more && !leaves.empty() ? leaves.size() - 1 : leaves.size();
  const size_t count = std::min(room, packets.size());
  for (size_t i = 0; i < count; ++i) {
    page.packets[leaves[i]] = packets[i];
  }
  if (more && !leaves.empty()) {
    page.moreLeaf = leaves.back();
  }
  return count;
}

}  // namespace

RingPage LayOutRing(std::span<const Packet* const> owned, const std::array<bool, kRingLeaves>& taken, uint32_t page) {
  std::vector<uint32_t> free;
  std::ranges::copy_if(kLeafOrder, std::back_inserter(free), [&taken](uint32_t leaf) { return !taken[leaf]; });

  RingPage first{.showsGames = true};
  const bool more = owned.size() > free.size();
  const std::span<const Packet* const> rest = owned.subspan(Fill(first, free, owned, more));
  constexpr size_t kPerPage = kRingLeaves - 1;
  const size_t pages = 1 + (rest.size() + kPerPage - 1) / kPerPage;
  const size_t shown = page % pages;
  if (shown == 0) {
    return first;
  }
  RingPage own;
  Fill(own, kLeafOrder, rest.subspan((shown - 1) * kPerPage).first(std::min(kPerPage, rest.size() - (shown - 1) * kPerPage)), true);
  return own;
}

}  // namespace detip::native::modding::packets
