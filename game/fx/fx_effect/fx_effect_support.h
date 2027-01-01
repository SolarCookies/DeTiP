#pragma once

// fx_effect, native: what the native effects share (stage 1 game/fx/fx_effect/fx_effect_support.h) past fx_support.h:
// the effectBase destructor and the deleting destructor every effect inlines the same way, the avatar sizes they read,
// the removal messages they answer, and the slots of an effect class's function table.

#include <cstdint>

#include "game/fx/fx_support.h"

namespace detip::native::fx {

// The effect an effectBase starts.
template <typename T>
T* EffectAs(effectBase* effect) {
  return reinterpret_cast<T*>(effect);
}

// effectBase::~effectBase as every destructor inlines it: the base vtable back, and the effect's node taken out of its
// list and cleared.
inline void DestructEffectBase(effectBase* effect) {
  effect->vtable = effectBaseGetFuncs();
  effectNode_s* node = &effect->node;
  effectNode_s* prev = node->prev;
  if (prev != nullptr) {
    prev->next = node->next;
  }
  effectNode_s* next = node->next;
  if (next != nullptr) {
    next->prev = node->prev;
  }
  node->prev = nullptr;
  node->next = nullptr;
}

// The deleting destructor every effect has: its destructor, then the memory freed when bit 0 of flags asks. Returns
// the effect.
template <typename T>
T* DeletingDestructor(void (*destructor)(T*), T* self, uint32_t flags) {
  destructor(self);
  if ((flags & kDeleteFree) != 0) {
    Free(self);
  }
  return self;
}

// An avatar's height: the top of its extent less its bottom, times its scale's y.
inline float AvatarHeight(avatar::avatarInst_s* avatar) {
  return (avatar::avatarInstGetExtentHeight(avatar) - avatar::avatarInstGetExtentBelow(avatar)) * avatar::avatarInstGetScale(avatar)->y;
}

// An avatar's size: its model scale's z times its bounding sphere radius times its scale's z.
inline float AvatarSize(avatar::avatarInst_s* avatar) {
  return avatar::avatarInstGetModelScaleZ(avatar) * avatar::avatarInstGetBoundingSphereRadius(avatar) * avatar::avatarInstGetScale(avatar)->z;
}

// An avatar an effect follows forgotten when it goes (any of the three removal messages): the evolve and reform
// effects' sendMsg (sub_824C4390).
inline void ForgetRemovedAvatar(Ptr<avatar::avatarInst_s>* avatar, const obj::objMsg_s* msg) {
  const uint32_t id = msg->id;
  if (id != kMsgAvatarRemoved && id != kMsgAvatarRemovedB && id != kMsgAvatarRemovedC) {
    return;
  }
  if (reinterpret_cast<const effectMsgAvatar_s*>(msg)->avatar != *avatar) {
    return;
  }
  *avatar = nullptr;
}

// The slots of an effect class's function table: each calls the class's own native function on the effect it is
// given.
template <typename T>
struct EffectClass;

template <typename T>
struct EffectClass<T* (*)(T*, uint32_t)> {
  using type = T;
};

template <typename T>
struct EffectClass<int32_t (*)(T*, float)> {
  using type = T;
};

template <typename T>
struct EffectClass<void (*)(T*, const obj::objMsg_s*)> {
  using type = T;
};

template <typename T>
struct EffectClass<void (*)(T*)> {
  using type = T;
};

template <auto function>
using EffectClassOf = typename EffectClass<decltype(function)>::type;

template <auto deletingDestructor>
effectBase* DeletingDestructorSlot(effectBase* effect, uint32_t flags) {
  return reinterpret_cast<effectBase*>(deletingDestructor(EffectAs<EffectClassOf<deletingDestructor>>(effect), flags));
}

template <auto tick>
int32_t TickSlot(effectBase* effect, float dt) {
  return tick(EffectAs<EffectClassOf<tick>>(effect), dt);
}

template <auto draw>
void DrawSlot(effectBase* effect, gpu::D3DDevice*) {
  draw(EffectAs<EffectClassOf<draw>>(effect));
}

template <auto sendMsg>
void SendMsgSlot(effectBase* effect, const obj::objMsg_s* msg) {
  sendMsg(EffectAs<EffectClassOf<sendMsg>>(effect), msg);
}

// A class's function table made in the arena (it is pointed at from every effect of the class).
inline const effectFuncs_s* NewEffectFuncs(const effectFuncs_s& funcs) {
  return New<effectFuncs_s>(funcs);
}

}  // namespace detip::native::fx
