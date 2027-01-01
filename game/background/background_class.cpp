// background_class, native: the background class (scenery avatars): its sizes and its function table, an avatar's
// with the background's own construct, destruct, messages, tick and draw.

#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/background/background.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"
#include "game/obj/obj.h"

namespace detip::native::background {

namespace {

constexpr int32_t kDefIdBackground = 4;

// The class's table (0x83EDF0E8 on the guest) and whether it is filled (0x83EDF1A8).
struct backgroundClassTag_s {};

}  // namespace

backgroundInst_s* BackgroundOf(avatar::avatarInst_s* avatar) {
  return entity::avatar_support::AvatarPartOf<backgroundInst_s>(avatar);
}

const backgroundParams_s* BackgroundParamsOf(const obj::objParams_s* params) {
  return entity::avatar_support::AvatarParamsPartOf<backgroundParams_s>(params);
}

// background_meGetSize(sizeInfo): a background's instance and parameter sizes (2416 and 464 bytes on the guest).
void background_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  using namespace entity::avatar_support;
  sizeInfo->instance = AvatarPartOffset<backgroundInst_s>() + static_cast<uint32_t>(sizeof(backgroundInst_s));
  sizeInfo->parameters = AvatarParamsPartOffset<backgroundParams_s>() + static_cast<uint32_t>(sizeof(backgroundParams_s));
}
DETIP_NATIVE(sub_821EF5D0, background_meGetSize);

// backgroundClassFuncGet(): the background's function table, built on the first call.
obj::objFunc_s* backgroundClassFuncGet() {
  auto& table = entity::avatar_support::ClassFuncs<backgroundClassTag_s, backgroundFunc_s>();
  return entity::avatar_support::ClassFuncGet(table, [&table] { backgroundClassFuncInit(table.funcs); });
}
DETIP_NATIVE(sub_821EF5E8, backgroundClassFuncGet);

// backgroundClassFuncInit(funcs): an avatar's table with the background's functions in it.
void backgroundClassFuncInit(backgroundFunc_s* funcs) {
  using namespace entity::avatar_support;
  avatar::avatarClassFuncInit(funcs);
  funcs->objFunctions.getSize = background_meGetSize;
  funcs->objFunctions.constructor = ConstructSlot<_backgroundInstConstruct>;
  funcs->objFunctions.destructor = DestructSlot<_backgroundInstDestruct>;
  funcs->objFunctions.message = MessageSlot<_backgroundMessageHandler>;
  funcs->tickX = _backgroundTickInst;
  funcs->draw = avatar::_avatarDrawInst;
}
DETIP_NATIVE(sub_821EF648, backgroundClassFuncInit);

// backgroundClassFuncGetInstall(): the class's getter installed on native obj (the guest's class table has it from the
// start). App start up calls it before the first background is made.
void backgroundClassFuncGetInstall() {
  obj::objDefSetClassFuncGet(kDefIdBackground, backgroundClassFuncGet);
}

}  // namespace detip::native::background
