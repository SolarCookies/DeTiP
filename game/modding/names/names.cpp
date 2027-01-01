#include "game/modding/names/names.h"

namespace detip::native::modding::names {

void Declare() {
  DeclareEnums();
  DeclareClasses();
  DeclareComponents();
  DeclareWorlds();
  DeclareAssetTypes();
}

}  // namespace detip::native::modding::names
