#pragma once

// ui_xui_pinata, native: the game's xui system (XuiSystemPinata over XuiSystem_c: its couch join timer, the couch
// social join button, the project classes) and the vision card code (stage 1 game/ui/ui_xui/ui_xui_pinata.cpp): a
// card's bit string decoded field by field, checked and applied (money, items, pinatas, the garden's switches), and
// encoded back. Functions are named after their stage 1 symbols; the vision card functions keep the names stage 1
// proposed.

#include <cstdint>

#include "game/ui/ui_xui/ui_xui_pinata_types.h"
#include "game/ui/ui_xui/ui_xui_types.h"

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::cursor {

struct cursorMarker_s;

}  // namespace detip::native::cursor

namespace detip::native::platform {

struct SystemTime_s;

}  // namespace detip::native::platform

namespace detip::native::ui {

// XuiSystemPinata's vtable (vtbl_XuiSystemPinata 0x8215A6B0): XuiSystem_c's slots with the pinata system's own from
// +0x28. Native only: built on first use.
const uiXuiSystemFuncs_s* XuiSystemPinataGetFuncs();

// g_uiXuiSecondCursorPending (0x83D21714): set when a scene switch leaves the second cursor to come back. Native only.
uint32_t& uiXuiGetSecondCursorPending();

// The decoder's state (0x82BA1168) and the cards the encoder writes (0x83D21B28). Native only.
uiVisionDecodeState_s* uiVisionGetDecodeState();
uiVisionCardsWorkspace_s* uiVisionGetCardsWorkspace();

// A vision card's switch by index (the list at +0x250 runs on over the fields after it). Native only.
uint16_t uiVisionCardSwitchGet(const uiVisionCardData_s* card, uint32_t index);
void uiVisionCardSwitchSet(uiVisionCardData_s* card, uint32_t index, uint16_t value);

// XuiSystemPinata.
void XuiSystemPinata___MeOnInit(uiXuiSystem_s* self);
void XuiSystemPinata___MeOnTick(uiXuiSystem_s* self);
void XuiSystemPinata___MeOnKill(uiXuiSystem_s* self);
void XuiSystemPinata___MeRegisterProjectClasses(uiXuiSystem_s* self);
void XuiSystemPinata___MeUnRegisterProjectClasses(uiXuiSystem_s* self);
uint32_t XuiSystemPinata___MeOnGameButtonPress(uiXuiSystem_s* self, const uiXuiKeystroke_s* key);
void uiXuiPinataInit(void* context, uiXuiSystem_s** outSystem);

// The card's bit string read field by field.
uint32_t meVisionReadBits(char** cursor, uint32_t* remaining, uint32_t bits, uint32_t min, uint32_t max);
void meVisionReadTag(char** cursor, uint32_t* remaining, int32_t* outTag);
void meVisionReadTagListEntry(uiVisionCard_s* card, char** cursor, uint32_t* remaining);
void meVisionReadTagListEntry2(uiVisionCard_s* card, char** cursor, uint32_t* remaining);
void meVisionReadTagOnce(uiVisionCard_s* card, char** cursor, uint32_t* remaining);
void meVisionReadTagAndLevel(uiVisionCard_s* card, char** cursor, uint32_t* remaining);
void meVisionReadPairAndLevel(uiVisionCard_s* card, char** cursor, uint32_t* remaining);
void meVisionReadField404(uiVisionCard_s* card, char** cursor, uint32_t* remaining);
void meVisionReadField436(uiVisionCard_s* card, char** cursor, uint32_t* remaining);
void meVisionReadField280(uiVisionCard_s* card, char** cursor, uint32_t* remaining);
void meVisionReadFlags(uiVisionCard_s* card, char** cursor, uint32_t* remaining);
void meVisionReadField420(uiVisionCard_s* card, char** cursor, uint32_t* remaining);
void meVisionReadField448(uiVisionCard_s* card, char** cursor, uint32_t* remaining);
void meVisionReadField456(uiVisionCard_s* card, char** cursor, uint32_t* remaining);
void meVisionReadField512(uiVisionCard_s* card, char** cursor, uint32_t* remaining);
void meVisionReadField536(uiVisionCard_s* card, char** cursor, uint32_t* remaining);
void meVisionReadField528(uiVisionCard_s* card, char** cursor, uint32_t* remaining);
void meVisionReadField544(uiVisionCard_s* card, char** cursor, uint32_t* remaining);
void meVisionReadField556(uiVisionCard_s* card, char** cursor, uint32_t* remaining);
void meVisionReadField168(uiVisionCard_s* card, char** cursor, uint32_t* remaining);
void meVisionReadHalfListEntry(uiVisionCard_s* card, char** cursor, uint32_t* remaining);
void meVisionReadField600(uiVisionCard_s* card, char** cursor, uint32_t* remaining);
void meVisionReadField612(uiVisionCard_s* card, char** cursor, uint32_t* remaining);
void meVisionReadField620(uiVisionCard_s* card, char** cursor, uint32_t* remaining);
void meVisionReadField576(uiVisionCard_s* card, char** cursor, uint32_t* remaining);
void meVisionReadField268(uiVisionCard_s* card, char** cursor, uint32_t* remaining);
void meVisionReadField568(uiVisionCard_s* card, char** cursor, uint32_t* remaining);
void meVisionReadTwoLists(uiVisionCard_s* card, char** cursor, uint32_t* remaining);
void meVisionReadThreeFlags(uiVisionCard_s* card, char** cursor, uint32_t* remaining);
void meVisionReadField140(uiVisionCard_s* card, char** cursor, uint32_t* remaining);
void meVisionReadName(uiVisionCard_s* card, char** cursor, uint32_t* remaining);
void meVisionReadFields(uiVisionCard_s* card, char** cursor, uint32_t* remaining);
void meVisionCheckSum(const char* bits, char** cursor, uint32_t* remaining, uint32_t totalBits);
void meVisionDecodeCard(uiVisionCard_s* card, char** string);
uint32_t meVisionDecodeCardString(const char* string, uint32_t pad);

// The bit string's helpers.
uint32_t meVisionStringHash(const char16_t* string);
void meVisionUnscramble(char* bits, uint32_t row);
void meVisionHexToBits(const char* groups);
void meVisionBitsToHex(char* bits);
void meVisionHexToBitString(char* hex);
void meVisionWriteBits(char** cursor, uint32_t* remaining, uint32_t value, uint32_t bits);
void meVisionWriteTwoLists(uiVisionCard_s* card, char** cursor, uint32_t* remaining);
void meVisionEncodeCard(uiVisionCard_s* card, char** cursor, uint32_t* remaining);

// The encoder's cards.
void meVisionFreeCards();
uiVisionCard_s* meVisionNewCard();

// A card checked.
uint32_t meVisionCheckTagsFitBudget(const uiVisionCard_s* card);
uint32_t meVisionCheckPlace(const uiVisionCard_s* card);
uint32_t meVisionCheckDate(const uiVisionCard_s* card, const platform::SystemTime_s* date);
uint32_t meVisionCheckUses(const uiVisionCard_s* card);
uint32_t meVisionValidateCard(uiVisionCard_s* card, uint32_t* outAmount, uint32_t* outLightMode);
uint32_t meVisionIsColourCard(const uiVisionCard_s* card);
uint32_t meVisionCheckCardChain(const uiVisionCard_s* cards, uint32_t* outOnlySwitches);

// A card applied.
void meVisionApplyCard(avatar::avatarInst_s* place, int32_t kind, uint32_t apply, cursor::cursorMarker_s* marker);
uint32_t meVisionApplyColourCodes(uiVisionCard_s* card);
void meVisionApplyCardToPlace(avatar::avatarInst_s* place);
void meVisionApplyTimeOfDay(const uiVisionCard_s* card);
uint32_t meVisionApplyMoney(const uiVisionCard_s* card, uint32_t* outCanAfford, uint32_t* outAmount);
void meVisionApplyGarden(const uiVisionCard_s* card, int32_t value);
void meVisionApplyItem(const uiVisionCard_s* card, int32_t kind);
uint32_t meVisionApplyAccessories(uiVisionCard_s* card);
void meVisionApplyPinata(uiVisionCard_s* card, int32_t species);
void meVisionApplyWeather(uiVisionCard_s* card);
uint32_t meVisionUseCard(uiVisionCard_s* card, avatar::avatarInst_s* place, uint32_t key, app::appScene_s* scene);
uint32_t meVisionGiveItemToCursor(const uiVisionCard_s* card, uint32_t slot, uint32_t* outGiven);
void meVisionTick(app::appScene_s* scene);

// What a card's switches do.
avatar::avatarInst_s* meVisionFindCardPinata(const uiVisionCard_s* card, uint32_t kind);
uint32_t meVisionShowRomance(const uiVisionCard_s* card, uint32_t request);
uint32_t meVisionShowFirstSighting(int32_t tag);
uint32_t meVisionShowHouse(const uiVisionCard_s* card, uint32_t request);
uint32_t meVisionOpenJournalForTag(const uiVisionCard_s* card, app::appScene_s* scene, int32_t tag);
uint32_t meVisionUnlockAll();
uint32_t meVisionUnlockTag(int32_t tag, int32_t kind, uint32_t quiet);
uint32_t meVisionPaintGardenSurface(uint32_t kind);
uint32_t meVisionRunSwitch(uiVisionCard_s* card, uint32_t value);
uint32_t meVisionRunSwitches(uiVisionCard_s* card, app::appScene_s* scene);

}  // namespace detip::native::ui
