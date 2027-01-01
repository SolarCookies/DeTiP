// weather_components_base, native: the header every weather component starts with, and its place in the weather
// object's per type list.

#include "game/weather/weather_support.h"
#include "core/native.h"

namespace detip::native::weather {

// base_Constructor(instance, definition, functions, weather, listHead): the base filled in and the instance appended at
// the tail of listHead's list, so a type's instances keep their creation order. Returns 1 without an instance or a
// definition, else 0.
int32_t base_Constructor(weatherComponentBaseInstance_s* instance, const weatherComponentDefinition_s* definition, weatherComponentFunctions_s* functions, weatherObject_s* weather, Ptr<weatherComponentBaseInstance_s>* listHead) {
  if (instance == nullptr || definition == nullptr) {
    return 1;
  }
  instance->functions = functions;
  instance->parent = weather;
  instance->listHead = listHead;
  instance->next = nullptr;
  instance->type = definition->type;
  if (listHead == nullptr) {
    return 0;
  }
  if (*listHead == nullptr) {
    *listHead = instance;
    return 0;
  }
  weatherComponentBaseInstance_s* last = *listHead;
  while (last->next != nullptr) {
    last = last->next;
  }
  last->next = instance;
  return 0;
}
DETIP_NATIVE(sub_8229C1C8, base_Constructor);

// base_Destructor(instance): the instance taken out of its list. As in the original, only the first instance of a list
// is ever unlinked: one further down stays linked. For one that is not in its list the original stores the word at
// guest address 0x10 over the last instance's next (or over that word itself, for an empty list); that word is zero,
// and so is the last next, so natively nothing happens.
void base_Destructor(weatherComponentBaseInstance_s* instance) {
  if (instance == nullptr) {
    return;
  }
  Ptr<weatherComponentBaseInstance_s>* head = instance->listHead;
  if (head == nullptr) {
    return;
  }
  const weatherComponentBaseInstance_s* previous = nullptr;
  weatherComponentBaseInstance_s* current = *head;
  while (current != nullptr && current != instance) {
    previous = current;
    current = current->next;
  }
  if (current == instance && previous == nullptr) {
    *head = current->next;
  }
}
DETIP_NATIVE(sub_8229C250, base_Destructor);

}  // namespace detip::native::weather
