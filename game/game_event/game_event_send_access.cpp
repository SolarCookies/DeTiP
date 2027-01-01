// game_event_send_access, native: gameEventSendCharacterFromTableEx (game_event_send.cpp) under the other signatures the
// game's modules declare for it. They name the same sixteen arguments, some as words where the native function has an
// object (0 from every caller that does) and the callback with fewer arguments than it is called with, which the
// callee leaves unread.

#include <cstdint>

#include "game/game_event/game_event_send.h"

namespace detip::native::game {

namespace {

// An object passed as a word is null.
void* Object([[maybe_unused]] uint32_t word) {
  return nullptr;
}

void* Object(void* object) {
  return object;
}

avatar::avatarInst_s* Avatar([[maybe_unused]] uint32_t word) {
  return nullptr;
}

gameEventPipFunc Callback([[maybe_unused]] uint32_t word) {
  return nullptr;
}

template <typename Func>
gameEventPipFunc Callback(Func* callback) {
  return reinterpret_cast<gameEventPipFunc>(reinterpret_cast<void*>(callback));
}

}  // namespace

uint32_t gameEventSendCharacterFromTableEx(uint32_t character, uint32_t line, uint32_t index, uint32_t avatar, uint32_t ingame, uint32_t subject, uint32_t callback, uint32_t context, ui::uiLocTextArgList_s* args, uint32_t show, uint32_t c, uint32_t keepActions, uint32_t keepOpen, uint32_t d, uint32_t extraActions, uint32_t user) {
  return gameEventSendCharacterFromTableEx(character, line, index, Avatar(avatar), Object(ingame), Object(subject), Callback(callback), Object(context), args, show, c, keepActions, keepOpen, d, extraActions, user);
}

uint32_t gameEventSendCharacterFromTableEx(uint32_t character, uint32_t line, uint32_t index, avatar::avatarInst_s* avatar, uint32_t ingame, uint32_t subject, uint32_t callback, uint32_t context, ui::uiLocTextArgList_s* args, uint32_t show, uint32_t c, uint32_t keepActions, uint32_t keepOpen, uint32_t d, uint32_t extraActions, uint32_t user) {
  return gameEventSendCharacterFromTableEx(character, line, index, avatar, Object(ingame), Object(subject), Callback(callback), Object(context), args, show, c, keepActions, keepOpen, d, extraActions, user);
}

uint32_t gameEventSendCharacterFromTableEx(uint32_t character, uint32_t line, uint32_t index, avatar::avatarInst_s* avatar, avatar::avatarInst_s* ingame, uint32_t subject, uint32_t callback, uint32_t context, ui::uiLocTextArgList_s* args, uint32_t show, uint32_t c, uint32_t keepActions, uint32_t keepOpen, uint32_t d, uint32_t extraActions, uint32_t user) {
  return gameEventSendCharacterFromTableEx(character, line, index, avatar, Object(ingame), Object(subject), Callback(callback), Object(context), args, show, c, keepActions, keepOpen, d, extraActions, user);
}

uint32_t gameEventSendCharacterFromTableEx(uint32_t character, uint32_t line, uint32_t index, avatar::avatarInst_s* avatar, void* ingame, uint32_t subject, uint32_t callback, uint32_t context, ui::uiLocTextArgList_s* args, uint32_t show, uint32_t c, uint32_t keepActions, uint32_t keepOpen, uint32_t d, uint32_t extraActions, uint32_t user) {
  return gameEventSendCharacterFromTableEx(character, line, index, avatar, ingame, Object(subject), Callback(callback), Object(context), args, show, c, keepActions, keepOpen, d, extraActions, user);
}

uint32_t gameEventSendCharacterFromTableEx(uint32_t character, uint32_t line, uint32_t index, avatar::avatarInst_s* avatar, uint32_t ingame, avatar::avatarInst_s* subject, uint32_t callback, uint32_t context, ui::uiLocTextArgList_s* args, uint32_t show, uint32_t c, uint32_t keepActions, uint32_t keepOpen, uint32_t d, uint32_t extraActions, uint32_t user) {
  return gameEventSendCharacterFromTableEx(character, line, index, avatar, Object(ingame), Object(subject), Callback(callback), Object(context), args, show, c, keepActions, keepOpen, d, extraActions, user);
}

uint32_t gameEventSendCharacterFromTableEx(uint32_t character, uint32_t line, uint32_t index, uint32_t avatar, void* ingame, uint32_t subject, uint32_t callback, uint32_t context, ui::uiLocTextArgList_s* args, uint32_t show, uint32_t c, uint32_t keepActions, uint32_t keepOpen, uint32_t d, uint32_t extraActions, uint32_t user) {
  return gameEventSendCharacterFromTableEx(character, line, index, Avatar(avatar), ingame, Object(subject), Callback(callback), Object(context), args, show, c, keepActions, keepOpen, d, extraActions, user);
}

uint32_t gameEventSendCharacterFromTableEx(uint32_t character, uint32_t line, uint32_t index, uint32_t avatar, void* ingame, uint32_t subject, void (*callback)(void* context), void* context, ui::uiLocTextArgList_s* args, uint32_t show, uint32_t c, uint32_t keepActions, uint32_t keepOpen, uint32_t d, uint32_t extraActions, uint32_t user) {
  return gameEventSendCharacterFromTableEx(character, line, index, Avatar(avatar), ingame, Object(subject), Callback(callback), context, args, show, c, keepActions, keepOpen, d, extraActions, user);
}

uint32_t gameEventSendCharacterFromTableEx(uint32_t character, uint32_t line, uint32_t index, uint32_t avatar, void* ingame, uint32_t subject, void (*callback)(void* context, uint32_t result), void* context, ui::uiLocTextArgList_s* args, uint32_t show, uint32_t c, uint32_t keepActions, uint32_t keepOpen, uint32_t d, uint32_t extraActions, uint32_t user) {
  return gameEventSendCharacterFromTableEx(character, line, index, Avatar(avatar), ingame, Object(subject), Callback(callback), context, args, show, c, keepActions, keepOpen, d, extraActions, user);
}

uint32_t gameEventSendCharacterFromTableEx(uint32_t character, uint32_t line, uint32_t index, uint32_t avatar, void* ingame, uint32_t subject, gameEventPipFunc callback, void* context, ui::uiLocTextArgList_s* args, uint32_t show, uint32_t c, uint32_t keepActions, uint32_t keepOpen, uint32_t d, uint32_t extraActions, uint32_t user) {
  return gameEventSendCharacterFromTableEx(character, line, index, Avatar(avatar), ingame, Object(subject), callback, context, args, show, c, keepActions, keepOpen, d, extraActions, user);
}

uint32_t gameEventSendCharacterFromTableEx(uint32_t character, uint32_t line, uint32_t index, uint32_t avatar, avatar::avatarInst_s* ingame, uint32_t subject, void (*callback)(void* context, uint32_t result), void* context, ui::uiLocTextArgList_s* args, uint32_t show, uint32_t c, uint32_t keepActions, uint32_t keepOpen, uint32_t d, uint32_t extraActions, uint32_t user) {
  return gameEventSendCharacterFromTableEx(character, line, index, Avatar(avatar), Object(ingame), Object(subject), Callback(callback), context, args, show, c, keepActions, keepOpen, d, extraActions, user);
}

// The shop's quotes: words of 64 bits that hold 32 (the index, d and the user), and a context of its own type.
uint32_t gameEventSendCharacterFromTableEx(uint32_t character, uint32_t line, uint64_t index, avatar::avatarInst_s* avatar, void* ingame, uint32_t subject, void (*callback)(const uint32_t* context), const uint32_t* context, ui::uiLocTextArgList_s* args, uint32_t show, uint32_t c, uint32_t keepActions, uint32_t keepOpen, uint64_t d, uint32_t extraActions, uint64_t user) {
  return gameEventSendCharacterFromTableEx(character, line, static_cast<uint32_t>(index), avatar, ingame, Object(subject), Callback(callback), const_cast<uint32_t*>(context), args, show, c, keepActions, keepOpen, static_cast<uint32_t>(d), extraActions, static_cast<uint32_t>(user));
}

// gameEventSendCharacterFromTableArgListAButton with its callback and context untyped, or the callback without the
// result it is told.
uint32_t gameEventSendCharacterFromTableArgListAButton(uint32_t character, uint32_t line, uint32_t a, void* value, uint32_t b, void* callback, void* context, uint32_t c) {
  return gameEventSendCharacterFromTableArgListAButton(character, line, a, value, b, reinterpret_cast<gameEventPipFunc>(callback), context, c);
}

uint32_t gameEventSendCharacterFromTableArgListAButton(uint32_t character, uint32_t line, uint32_t a, void* value, uint32_t b, void (*callback)(void* context), void* context, uint32_t c) {
  return gameEventSendCharacterFromTableArgListAButton(character, line, a, value, b, Callback(callback), context, c);
}

}  // namespace detip::native::game

namespace detip::native::entity {

uint32_t gameEventSendCharacterFromTableEx(uint32_t character, uint32_t line, uint32_t index, avatar::avatarInst_s* avatar, uint32_t ingame, uint32_t subject, uint32_t callback, uint32_t context, ui::uiLocTextArgList_s* args, uint32_t show, uint32_t c, uint32_t keepActions, uint32_t keepOpen, uint32_t d, uint32_t extraActions, uint32_t user) {
  return game::gameEventSendCharacterFromTableEx(character, line, index, avatar, ingame, subject, callback, context, args, show, c, keepActions, keepOpen, d, extraActions, user);
}

}  // namespace detip::native::entity
