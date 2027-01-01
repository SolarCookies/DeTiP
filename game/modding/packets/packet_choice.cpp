#include "game/modding/packets/packet_choice.h"

#include <map>

namespace detip::native::modding::packets {

namespace {

constexpr uint32_t kFirstToolLevel = 22;  // short grass, and the rest in the order of Base

const Packet* gOffered = nullptr;  // the innermost ChoiceScope's
std::map<const cursor::cursorInst_s*, const Packet*> gChosen;

}  // namespace

uint32_t ToolLevelOf(Base base) {
  return kFirstToolLevel + static_cast<uint32_t>(base);
}

ChoiceScope::ChoiceScope(const Packet& packet) : outer_(gOffered) {
  gOffered = packet.mod.empty() ? nullptr : &packet;
}

ChoiceScope::~ChoiceScope() {
  gOffered = outer_;
}

bool TakeChoice(const cursor::cursorInst_s* cursor, uint32_t level) {
  const Packet* const before = ChosenBy(cursor);
  const Packet* const now = gOffered != nullptr && ToolLevelOf(gOffered->base) == level ? gOffered : nullptr;
  if (now != nullptr) {
    gChosen[cursor] = now;
  } else {
    gChosen.erase(cursor);
  }
  return now != before;
}

const Packet* ChosenBy(const cursor::cursorInst_s* cursor) {
  const auto found = gChosen.find(cursor);
  return found != gChosen.end() ? found->second : nullptr;
}

void ForgetChoices() {
  gChosen.clear();
}

}  // namespace detip::native::modding::packets
