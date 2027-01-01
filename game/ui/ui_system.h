#pragma once

// ui_system, native: the ui system (stage 1 game/ui/ui_system.cpp): game messages passed on to every XUI scene, the
// default user's session key, its init, tick and draw, the xui system's animations and its messages to the top scenes;
// and the pinata game's ui system (ui_system/ui_system_pinata.cpp): its init, kill, tick and message hook, the journal's
// opening and closing, and the guide's text. The structs are in ui_system_types.h. Functions are named after their
// stage 1 symbols.

#include <cstdint>

#include "game/ui/ui_system_types.h"

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::asset {

struct assetList_s;

}  // namespace detip::native::asset

namespace detip::native::ui {

struct uiXuiGameMessage_s;
struct uiXuiHyperListUnit_s;

// The ui system instance (MeUiSystemInst) and the pinata ui system's state (0x82BA1618). Native only.
uiSystemInst_s* uiSystemGetInst();
uiSystemPinataState_s* uiSystemPinataGetState();

// The fields other modules read of the instance (they declare these accessors pending). Native only.
uiXuiSystem_s* uiSystemInstGetXuiSystem();
uint32_t uiSystemInstGetUserIndex();
uint32_t* uiSystemInstGetHoldCount();
int32_t* uiSystemInstGetPhotoTaken();

// The two lists of pips (aidlist assets) the pinata ui system keeps open while it runs (the tweaks at 0x83D1E024: index
// 0 its +0, index 1 its +4), null while the system is down. The character alert reads the second as the produce ready
// pips and the first as those player stat 9383 counts once. Native only.
const asset::assetList_s* uiSystemPinataGetKnownPips(uint32_t index);

// ui_system.
uint32_t uiSystemMessageHandler(void* msg);
uint32_t uiSystemGetDefaultUserSessionKey(uint32_t sessionKey);
void uiSystemInit();
void XuiSystem_c__RunAnims(uiXuiSystem_s* self, float seconds);
void meUiSystemDrawOrthoAvatarPass();
void uiSystemDraw(uint32_t unused, uint32_t drawArg, uint32_t callDrawHook);
void XuiSystem_c__SendMessageToTopScenes(uiXuiSystem_s* self, uiXuiGameMessage_s* msg);
void uiSystemTick(uiXuiSystem_s* self);

// ui_system_pinata.
void* uiSystemPinata_meOnInit();
uint32_t uiSystemPinata_meOnMessage(void* system, void* msg);
void uiSystemPinata_meOnKill(void* system);
void uiSystemPinata_meOnTick();
void _uiSystemPinataKillJournal(app::appScene_s* scene);
void meStartToJournalTransition(app::appScene_s* scene);
void uiSystemPinataShowJournalEntryForTag(app::appScene_s* scene, uint32_t page, int32_t tag, uint32_t extra);
// Native only: the journal opened at its garden space page, as a link to the page opens it (the --budget-journal test
// option, game/budget/budget_dump.h).
void uiSystemPinataOpenJournalSpace();
void uiSystemPinataCloseJournal(app::appScene_s* scene, uint32_t closePage, uint32_t fromGarden);
void uiSystemPinataOpenJournalPageForHyperListUnit(uiXuiHyperListUnit_s* unit, uint32_t page, uint32_t tag);
void uiSystemPinataTrackGuideAlert(uint32_t alert, uint32_t showing, uint32_t now);
void uiSystemPinataRefreshGuideText();

}  // namespace detip::native::ui
