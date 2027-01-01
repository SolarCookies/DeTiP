#pragma once

// entity_avatar_pinata_bud_bouncerboard, native: the bouncer board, a pinata avatar showing a name tag on three XUI
// scenes whose textures its model shows. Stage 1 spreads its nine functions over
// entity_avatar_pinata_biftree/entity_avatar_pinata_biftree_tick.cpp and entity_avatar_pinata_bud_class.cpp, where the
// linker placed them; native keeps them together in entity_avatar_pinata_bud_bouncerboard.cpp. A board is a pinata
// avatar (guest +0x000 to +0xEC0) and its own part (entityAvatarPinataBouncerBoardInst_s, guest +0xEC0 to +0xEE0;
// entityAvatarPinataBouncerBoard_meGetSize reports 3808 bytes and 616 of parameters, the pinata avatar's).
//
// Native only and unmarked: entityAvatarPinataBouncerBoardInstall, which puts the class's getter on the native object
// factory.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"
#include "game/obj/obj_types.h"

namespace detip::native::gl {

struct glModelTexOverride_s;  // a texture of a model replaced (stage 1 game/gl, glModelTexOverrideAlloc)

}  // namespace detip::native::gl

namespace detip::native::ui {

struct uiBouncerBoard_s;  // one of the board's XUI scenes (its texture at +392, its text element handle at +472)

}  // namespace detip::native::ui

namespace detip::native::entity {

// One of the board's three textures: the XUI scene drawn into it and the model texture it replaces.
struct entityAvatarPinataBouncerBoardTexture_s {
  Ptr<ui::uiBouncerBoard_s> source;
  Ptr<gl::glModelTexOverride_s> texOverride;
};

inline constexpr uint32_t kBouncerBoardTextures = 3;

// entityAvatarPinataBouncerBoardInst_s: the board's own fields, guest +0xEC0 to +0xEE0: the scroll's, the sign text's
// (the name tag's source) and the backplate's (the name tag's text) textures, and the value the sign shows.
struct entityAvatarPinataBouncerBoardInst_s {
  entityAvatarPinataBouncerBoardTexture_s textures[kBouncerBoardTextures];  // +0xEC0 scroll, sign text, backplate
  Ptr<const char16_t> value;                                               // +0xED8 the text the sign shows
  uint8_t unknown_EDC[4];
};

inline constexpr uint32_t kBouncerBoardScroll = 0;
inline constexpr uint32_t kBouncerBoardSignText = 1;
inline constexpr uint32_t kBouncerBoardBackplate = 2;

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityAvatarPinataBouncerBoardInst_s) == 3808 - 0xEC0 && offsetof(entityAvatarPinataBouncerBoardInst_s, value) == 3800 - 0xEC0);
#endif

inline entityAvatarPinataBouncerBoardInst_s* BouncerBoardOf(avatar::avatarInst_s* avatar) {
  return avatar_support::EntityPartOf<entityAvatarPinataBouncerBoardInst_s>(avatar);
}

// entity_avatar_pinata_biftree/entity_avatar_pinata_biftree_tick.cpp (where stage 1 keeps them)
ui::uiBouncerBoard_s* BouncerBoardNameTag_GetObjectFromHandle(uint32_t handle);
void entityAvatarPinataBouncerBoard_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* entityAvatarPinataBouncerBoardClassFuncGet();
uint32_t entityAvatarPinataBouncerBoard_meInstConstruct(avatar::avatarInst_s* board, const obj::objParams_s* params, int32_t fromStream);
void entityAvatarPinataBouncerBoard_meInstDestruct(avatar::avatarInst_s* board);

// entity_avatar_pinata_bud/entity_avatar_pinata_bud_class.cpp (where stage 1 keeps them)
void entityAvatarPinataBouncerBoard_meInstTick(avatar::avatarInst_s* board);
void entityAvatarPinataBouncerBoard_meSetNameTag(avatar::avatarInst_s* board, const char16_t* value);
void entityAvatarPinataBouncerBoardOpenScenes(avatar::avatarInst_s* board);
uint32_t entityAvatarPinataBouncerBoard_meInstMessage(avatar::avatarInst_s* board, obj::objMsg_s* msg);

void entityAvatarPinataBouncerBoardInstall();

}  // namespace detip::native::entity
