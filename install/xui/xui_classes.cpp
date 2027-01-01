// The property tables of every XUI class the game registers, and of the three nested property objects (Fill,
// Gradient, Stroke), which the XUIB reader (xui_reader.cpp) decodes a .xur's properties with. Written by
// tools/tip_ui/xui_classes_cpp.py from tools/tip_ui/xui_classes.json (exported from the IDB, docs/re/ui_style.md
// 3.4); do not edit by hand.

#include "install/xui/xui_reader.h"

namespace detip::install::xui {

namespace {

constexpr PropDef kPropsGradient[] = {
    {"Radial", 1, 0x0, nullptr},
    {"NumStops", 2, 0xA, nullptr},
    {"StopColor", 6, 0x1, nullptr},
    {"StopPos", 4, 0x1, nullptr},
};
constexpr PropTable kTableGradient{"Gradient", kPropsGradient};

constexpr PropDef kPropsFill[] = {
    {"FillType", 3, 0x2, nullptr},
    {"FillColor", 6, 0x2, nullptr},
    {"TextureFileName", 5, 0x2, nullptr},
    {"Gradient", 9, 0x2, &kTableGradient},
    {"Translation", 7, 0x0, nullptr},
    {"Scale", 7, 0x0, nullptr},
    {"Rotation", 4, 0x0, nullptr},
    {"WrapX", 3, 0x0, nullptr},
    {"WrapY", 3, 0x0, nullptr},
    {"BrushFlags", 3, 0x0, nullptr},
    {"TransformVersion", 3, 0xA, nullptr},
};
constexpr PropTable kTableFill{"Fill", kPropsFill};

constexpr PropDef kPropsStroke[] = {
    {"StrokeWidth", 4, 0x0, nullptr},
    {"StrokeColor", 6, 0x0, nullptr},
};
constexpr PropTable kTableStroke{"Stroke", kPropsStroke};

constexpr PropDef kClassXuiBrightPassEffect[] = {
    {"Threshold", 4, 0x0, nullptr},
};
constexpr PropDef kClassXuiButton[] = {
    {"PressKey", 3, 0x0, nullptr},
};
constexpr PropDef kClassXuiCheckbox[] = {
    {"PressKey", 3, 0x0, nullptr},
};
constexpr PropDef kClassXuiClass_Button_c[] = {
    {"ImagePath_1", 5, 0x0, nullptr},
    {"ImagePath_2", 5, 0x0, nullptr},
    {"ImagePath_3", 5, 0x0, nullptr},
    {"AcceptAllInput", 1, 0x0, nullptr},
};
constexpr PropDef kClassXuiComboBox[] = {
    {"ComboBoxStyle", 3, 0x8, nullptr},
    {"MaxVisibleVertItems", 3, 0x0, nullptr},
};
constexpr PropDef kClassXuiCommonList[] = {
    {"ItemsText", 5, 0x4, nullptr},
    {"ItemsImage", 5, 0x0, nullptr},
    {"ItemsNavPath", 5, 0x0, nullptr},
};
constexpr PropDef kClassXuiControl[] = {
    {"ClassOverride", 5, 0x8, nullptr},
    {"Visual", 5, 0x0, nullptr},
    {"Enabled", 1, 0x0, nullptr},
    {"UnfocusedInput", 1, 0x0, nullptr},
    {"NavLeft", 5, 0x0, nullptr},
    {"NavRight", 5, 0x0, nullptr},
    {"NavUp", 5, 0x0, nullptr},
    {"NavDown", 5, 0x0, nullptr},
    {"NavTabForward", 5, 0x0, nullptr},
    {"NavTabBackward", 5, 0x0, nullptr},
    {"Text", 5, 0x4, nullptr},
    {"PointSize", 4, 0x6, nullptr},
    {"ImagePath", 5, 0x10, nullptr},
};
constexpr PropDef kClassXuiEdit[] = {
    {"TextLimit", 3, 0x0, nullptr},
    {"AllowedChars", 5, 0x4, nullptr},
    {"PasswordChar", 5, 0x0, nullptr},
    {"ReadOnly", 1, 0x0, nullptr},
    {"Multiline", 1, 0x0, nullptr},
    {"SmoothScroll", 1, 0x0, nullptr},
};
constexpr PropDef kClassXuiEffect[] = {
    {"Id", 5, 0x0, nullptr},
};
constexpr PropDef kClassXuiElement[] = {
    {"Id", 5, 0x0, nullptr},
    {"Width", 4, 0x0, nullptr},
    {"Height", 4, 0x0, nullptr},
    {"Position", 7, 0x0, nullptr},
    {"Scale", 7, 0x0, nullptr},
    {"Rotation", 8, 0x0, nullptr},
    {"Opacity", 4, 0x0, nullptr},
    {"Anchor", 3, 0x0, nullptr},
    {"Pivot", 7, 0x0, nullptr},
    {"Show", 1, 0x0, nullptr},
    {"BlendMode", 3, 0x0, nullptr},
    {"DisableTimelineRecursion", 1, 0x0, nullptr},
    {"DesignTime", 1, 0x8, nullptr},
    {"ColorWriteFlags", 3, 0x0, nullptr},
    {"ClipChildren", 1, 0x0, nullptr},
    {"EnableEffects", 1, 0x0, nullptr},
    {"DisableFocusRecursion", 1, 0x0, nullptr},
};
constexpr PropDef kClassXuiFigure[] = {
    {"Stroke", 9, 0x2, &kTableStroke},
    {"Fill", 9, 0x0, &kTableFill},
    {"Closed", 1, 0x2, nullptr},
    {"Points", 10, 0x2, nullptr},
};
constexpr PropDef kClassXuiGrayscaleEffect[] = {
    {"GrayAmount", 4, 0x0, nullptr},
};
constexpr PropDef kClassXuiHBlurEffect[] = {
    {"Brightness", 4, 0x0, nullptr},
    {"BlurAmount", 4, 0x0, nullptr},
};
constexpr PropDef kClassXuiHVBlurEffect[] = {
    {"Brightness", 4, 0x0, nullptr},
    {"BlurAmount", 4, 0x0, nullptr},
};
constexpr PropDef kClassXuiHtmlControl[] = {
    {"LineHeight", 2, 0xC, nullptr},
    {"TeletypeCount", 2, 0x0, nullptr},
};
constexpr PropDef kClassXuiHtmlElement[] = {
    {"Text", 5, 0x4, nullptr},
    {"TeletypeCount", 2, 0x0, nullptr},
};
constexpr PropDef kClassXuiHtmlPresenter[] = {
    {"DataAssociation", 3, 0x0, nullptr},
};
constexpr PropDef kClassXuiImage[] = {
    {"SizeMode", 3, 0x0, nullptr},
    {"ImagePath", 5, 0x10, nullptr},
    {"BrushFlags", 3, 0x0, nullptr},
};
constexpr PropDef kClassXuiImagePresenter[] = {
    {"SizeMode", 3, 0x0, nullptr},
    {"DataAssociation", 3, 0x0, nullptr},
    {"BrushFlags", 3, 0x0, nullptr},
};
constexpr PropDef kClassXuiList[] = {
    {"Wrap", 1, 0x0, nullptr},
};
constexpr PropDef kClassXuiListItem[] = {
    {"Layout", 3, 0x0, nullptr},
    {"Checkable", 1, 0x0, nullptr},
    {"SelectedSize", 7, 0x0, nullptr},
    {"KeepSizeUnfocused", 1, 0x0, nullptr},
    {"InterItemSpacing", 7, 0x0, nullptr},
    {"SmoothScroll", 1, 0x0, nullptr},
    {"SmoothScrollBaseSpeed", 4, 0x0, nullptr},
    {"SmoothScrollMaxSpeed", 4, 0x0, nullptr},
    {"SmoothScrollAcceleration", 4, 0x0, nullptr},
};
constexpr PropDef kClassXuiNavButton[] = {
    {"PressPath", 5, 0x10, nullptr},
    {"StayVisible", 1, 0x0, nullptr},
    {"SrcTransIndex", 3, 0x0, nullptr},
    {"DestTransIndex", 3, 0x0, nullptr},
};
constexpr PropDef kClassXuiNineGrid[] = {
    {"TextureFileName", 5, 0x8, nullptr},
    {"LeftOffset", 3, 0x8, nullptr},
    {"TopOffset", 3, 0x8, nullptr},
    {"RightOffset", 3, 0x8, nullptr},
    {"BottomOffset", 3, 0x8, nullptr},
    {"NoCenter", 1, 0x8, nullptr},
};
constexpr PropDef kClassXuiProgressBar[] = {
    {"RangeMin", 2, 0x8, nullptr},
    {"RangeMax", 2, 0x8, nullptr},
    {"Value", 2, 0x0, nullptr},
};
constexpr PropDef kClassXuiRadioButton[] = {
    {"PressKey", 3, 0x0, nullptr},
};
constexpr PropDef kClassXuiRecolorEffect[] = {
    {"ColorFactor", 8, 0x0, nullptr},
};
constexpr PropDef kClassXuiScene[] = {
    {"DefaultFocus", 5, 0x8, nullptr},
    {"TransFrom", 5, 0x0, nullptr},
    {"TransTo", 5, 0x0, nullptr},
    {"TransBackFrom", 5, 0x0, nullptr},
    {"TransBackTo", 5, 0x0, nullptr},
    {"InterruptTransitions", 3, 0x8, nullptr},
    {"IgnorePresses", 1, 0x0, nullptr},
};
constexpr PropDef kClassXuiScrollBar[] = {
    {"Direction", 3, 0x0, nullptr},
    {"MinThumbSize", 3, 0x0, nullptr},
};
constexpr PropDef kClassXuiScrollEnd[] = {
    {"Direction", 3, 0x0, nullptr},
};
constexpr PropDef kClassXuiSlider[] = {
    {"RangeMin", 2, 0x8, nullptr},
    {"RangeMax", 2, 0x8, nullptr},
    {"Value", 2, 0x0, nullptr},
    {"Step", 2, 0x0, nullptr},
    {"Vertical", 1, 0x0, nullptr},
    {"AccelInc", 2, 0x0, nullptr},
    {"AccelTime", 3, 0x0, nullptr},
};
constexpr PropDef kClassXuiSound[] = {
    {"State", 3, 0x0, nullptr},
    {"Loop", 1, 0x8, nullptr},
    {"Finish", 1, 0x8, nullptr},
    {"Volume", 4, 0x0, nullptr},
};
constexpr PropDef kClassXuiTabScene[] = {
    {"TabCount", 3, 0x0, nullptr},
    {"Wrap", 1, 0x0, nullptr},
    {"UserInterrupt", 1, 0x0, nullptr},
    {"VerticalTabs", 1, 0x0, nullptr},
    {"NoAutoHide", 1, 0x0, nullptr},
    {"DefaultTab", 3, 0x0, nullptr},
};
constexpr PropDef kClassXuiText[] = {
    {"Text", 5, 0x4, nullptr},
    {"TextColor", 6, 0x0, nullptr},
    {"DropShadowColor", 6, 0x0, nullptr},
    {"PointSize", 4, 0xC, nullptr},
    {"Font", 5, 0x0, nullptr},
    {"TextStyle", 3, 0x8, nullptr},
    {"LineSpacingAdjust", 2, 0x0, nullptr},
};
constexpr PropDef kClassXuiTextPresenter[] = {
    {"TextColor", 6, 0x0, nullptr},
    {"DropShadowColor", 6, 0x0, nullptr},
    {"PointSize", 4, 0xC, nullptr},
    {"Font", 5, 0x0, nullptr},
    {"TextStyle", 3, 0x8, nullptr},
    {"LineSpacingAdjust", 2, 0x0, nullptr},
    {"DataAssociation", 3, 0x0, nullptr},
};
constexpr PropDef kClassXuiTextureEffect[] = {
    {"TextureFileName", 5, 0x8, nullptr},
    {"Translation", 7, 0x0, nullptr},
    {"Scale", 7, 0x0, nullptr},
    {"Rotation", 4, 0x0, nullptr},
    {"ColorFactor", 8, 0x0, nullptr},
    {"SrcBlendFactor", 3, 0x8, nullptr},
    {"DstBlendFactor", 3, 0x8, nullptr},
    {"WrapX", 3, 0x0, nullptr},
    {"WrapY", 3, 0x0, nullptr},
    {"BrushFlags", 3, 0x0, nullptr},
};
constexpr PropDef kClassXuiVBlurEffect[] = {
    {"Brightness", 4, 0x0, nullptr},
    {"BlurAmount", 4, 0x0, nullptr},
};
constexpr PropDef kClassXuiVideo[] = {
    {"File", 5, 0x10, nullptr},
    {"SizeMode", 3, 0x0, nullptr},
    {"Pause", 1, 0x0, nullptr},
    {"Loop", 1, 0x8, nullptr},
    {"Volume", 4, 0x0, nullptr},
};

constexpr ClassDef kClasses[] = {
    {"AccessoryAvatarViewer", "XuiControl", std::span<const PropDef>()},
    {"AttractSequence", "XuiScene", std::span<const PropDef>()},
    {"AudioOptions", "XuiScene", std::span<const PropDef>()},
    {"AvatarDisplay", "XuiScene", std::span<const PropDef>()},
    {"AvatarFinder", "XuiScene", std::span<const PropDef>()},
    {"AvatarHitCounter", "XuiScene", std::span<const PropDef>()},
    {"AvatarIcon", "XuiScene", std::span<const PropDef>()},
    {"AvatarInfo", "XuiScene", std::span<const PropDef>()},
    {"AvatarInfoDisplay", "XuiTabScene", std::span<const PropDef>()},
    {"AvatarInfoDisplayAnimal", "XuiTabScene", std::span<const PropDef>()},
    {"AvatarInfoDisplayHelper", "XuiTabScene", std::span<const PropDef>()},
    {"AvatarInfoDisplayPlant", "XuiTabScene", std::span<const PropDef>()},
    {"AvatarInfoTab", "XuiScene", std::span<const PropDef>()},
    {"AvatarInfoTabAnimalAccessories", "XuiScene", std::span<const PropDef>()},
    {"AvatarInfoTabAnimalBasicInfo", "XuiScene", std::span<const PropDef>()},
    {"AvatarInfoTabAnimalBonusInfo", "XuiScene", std::span<const PropDef>()},
    {"AvatarInfoTabAnimalConditionStatus", "XuiScene", std::span<const PropDef>()},
    {"AvatarInfoTabAnimalTag", "XuiScene", std::span<const PropDef>()},
    {"AvatarInfoTabAnimalValue", "XuiScene", std::span<const PropDef>()},
    {"AvatarInfoTabHelperBasicInfo", "XuiScene", std::span<const PropDef>()},
    {"AvatarInfoTabHelperBonusInfo", "XuiScene", std::span<const PropDef>()},
    {"AvatarInfoTabList", "XuiList", std::span<const PropDef>()},
    {"AvatarInfoTabPlantBasicInfo", "XuiScene", std::span<const PropDef>()},
    {"AvatarList", "XuiScene", std::span<const PropDef>()},
    {"AvatarList_List", "XuiList", std::span<const PropDef>()},
    {"AvatarMeter", "XuiScene", std::span<const PropDef>()},
    {"AvatarName", "XuiScene", std::span<const PropDef>()},
    {"AwardList", "XuiList", std::span<const PropDef>()},
    {"AwardListAnimal", "XuiList", std::span<const PropDef>()},
    {"AwardListPlant", "XuiList", std::span<const PropDef>()},
    {"AwardListTool", "XuiList", std::span<const PropDef>()},
    {"BagDisplay", "XuiScene", std::span<const PropDef>()},
    {"BootBorder", "XuiScene", std::span<const PropDef>()},
    {"Border", "XuiScene", std::span<const PropDef>()},
    {"BouncerBoard", "XuiScene", std::span<const PropDef>()},
    {"BouncerBoardNameTag", "XuiScene", std::span<const PropDef>()},
    {"BuilderHouseblockCounter", "XuiScene", std::span<const PropDef>()},
    {"ButtonMenu", "XuiScene", std::span<const PropDef>()},
    {"CameraReticule", "XuiScene", std::span<const PropDef>()},
    {"Cheque", "XuiScene", std::span<const PropDef>()},
    {"CoOpHud", "XuiScene", std::span<const PropDef>()},
    {"CommonSharedVideo", "XuiScene", std::span<const PropDef>()},
    {"Common_Shared_Loading", "XuiScene", std::span<const PropDef>()},
    {"CompetitionBorder", "XuiScene", std::span<const PropDef>()},
    {"CompetitionHud", "XuiScene", std::span<const PropDef>()},
    {"CompetitionHudMessage", "XuiScene", std::span<const PropDef>()},
    {"CompetitionLeaderboard", "XuiScene", std::span<const PropDef>()},
    {"CompetitionLeaderboardItems", "XuiList", std::span<const PropDef>()},
    {"CompetitionLobby", "XuiScene", std::span<const PropDef>()},
    {"CompetitionOptions", "XuiScene", std::span<const PropDef>()},
    {"CompetitionScrollyList", "XuiScene", std::span<const PropDef>()},
    {"CompetitionSearchQuick", "XuiScene", std::span<const PropDef>()},
    {"CookieCutterShapeMenu", "XuiScene", std::span<const PropDef>()},
    {"CookieCutterSizebar", "XuiScene", std::span<const PropDef>()},
    {"CookieCutterUI", "XuiScene", std::span<const PropDef>()},
    {"CountryList", "XuiList", std::span<const PropDef>()},
    {"CrateDisplayBox", "XuiScene", std::span<const PropDef>()},
    {"CrateSendMenu", "XuiScene", std::span<const PropDef>()},
    {"Credits", "XuiScene", std::span<const PropDef>()},
    {"CreditsBorder", "XuiScene", std::span<const PropDef>()},
    {"DataTransfer", "XuiScene", std::span<const PropDef>()},
    {"DataTransferLong", "XuiScene", std::span<const PropDef>()},
    {"EndCredits", "XuiScene", std::span<const PropDef>()},
    {"ExperienceBar", "XuiScene", std::span<const PropDef>()},
    {"ExperienceBarBead", "XuiControl", std::span<const PropDef>()},
    {"ExperienceBarWedge", "XuiControl", std::span<const PropDef>()},
    {"FrontendOptionsList", "XuiScene", std::span<const PropDef>()},
    {"FrontendOptionsListItems", "XuiList", std::span<const PropDef>()},
    {"FrontendPlayerStatus", "XuiScene", std::span<const PropDef>()},
    {"FrontendSearchList", "XuiScene", std::span<const PropDef>()},
    {"FrontendSearchListItems", "XuiList", std::span<const PropDef>()},
    {"GuideText", "XuiScene", std::span<const PropDef>()},
    {"HarvestMenu", "XuiScene", std::span<const PropDef>()},
    {"HistoryAnimal", "XuiScene", std::span<const PropDef>()},
    {"HistoryAnimal_Edit_Details", "XuiEdit", std::span<const PropDef>()},
    {"HistoryAnimal_List_Events", "XuiList", std::span<const PropDef>()},
    {"HouseBorder", "XuiScene", std::span<const PropDef>()},
    {"IngameAlert", "XuiScene", std::span<const PropDef>()},
    {"IngameAlertAward", "XuiScene", std::span<const PropDef>()},
    {"IngameAlertCharacter", "XuiScene", std::span<const PropDef>()},
    {"IngameAlertFight", "XuiScene", std::span<const PropDef>()},
    {"IngameAlertFirstSighting", "XuiScene", std::span<const PropDef>()},
    {"IngameAlertMail", "XuiScene", std::span<const PropDef>()},
    {"IngameAlertMate", "XuiScene", std::span<const PropDef>()},
    {"IngameAlertNewResident", "XuiScene", std::span<const PropDef>()},
    {"IngameAlertSubjectLine", "XuiScene", std::span<const PropDef>()},
    {"IngameAlertsBar", "XuiScene", std::span<const PropDef>()},
    {"IngameAll", "XuiScene", std::span<const PropDef>()},
    {"IngameRemoteCamera", "XuiScene", std::span<const PropDef>()},
    {"IngameRemoteCameraAnimal", "XuiScene", std::span<const PropDef>()},
    {"IngameRemoteCameraCutscene", "XuiScene", std::span<const PropDef>()},
    {"IngameRemoteCameraFight", "XuiScene", std::span<const PropDef>()},
    {"IngameRemoteCameraMate", "XuiScene", std::span<const PropDef>()},
    {"Ingame_Journal_LeaderboardDisplay3", "XuiScene", std::span<const PropDef>()},
    {"Ingame_Journal_LeaderboardDisplay4", "XuiScene", std::span<const PropDef>()},
    {"Ingame_Journal_LeaderboardDisplay_List", "XuiList", std::span<const PropDef>()},
    {"Ingame_Journal_LeaderboardMenu", "XuiScene", std::span<const PropDef>()},
    {"Ingame_Journal_LeaderboardMenu_List", "XuiList", std::span<const PropDef>()},
    {"JournalAvatarViewer", "XuiControl", std::span<const PropDef>()},
    {"JournalAwards", "XuiScene", std::span<const PropDef>()},
    {"JournalAwardsAnimal", "XuiScene", std::span<const PropDef>()},
    {"JournalAwardsPlant", "XuiScene", std::span<const PropDef>()},
    {"JournalAwardsTool", "XuiScene", std::span<const PropDef>()},
    {"JournalBorder", "XuiScene", std::span<const PropDef>()},
    {"JournalComputerRecords", "XuiScene", std::span<const PropDef>()},
    {"JournalComputerRecordsList", "XuiList", std::span<const PropDef>()},
    {"JournalContents", "XuiScene", std::span<const PropDef>()},
    {"JournalContentsList", "XuiList", std::span<const PropDef>()},
    {"JournalEntry", "XuiScene", std::span<const PropDef>()},
    {"JournalEntry2", "XuiScene", std::span<const PropDef>()},
    {"JournalEntryOptionList", "XuiList", std::span<const PropDef>()},
    {"JournalHowTo", "XuiScene", std::span<const PropDef>()},
    {"JournalHtmlControl", "XuiHtmlControl", std::span<const PropDef>()},
    {"JournalMVP", "XuiScene", std::span<const PropDef>()},
    {"JournalMVPList", "XuiList", std::span<const PropDef>()},
    {"JournalNavigation", "XuiScene", std::span<const PropDef>()},
    {"JournalPlayerLog", "XuiScene", std::span<const PropDef>()},
    {"JournalPlayerLogList", "XuiList", std::span<const PropDef>()},
    {"JournalPlayerPhotos", "XuiScene", std::span<const PropDef>()},
    {"JournalPlayerPhotosList", "XuiList", std::span<const PropDef>()},
    {"JournalPlayerStatus", "XuiScene", std::span<const PropDef>()},
    {"JournalResidents", "XuiScene", std::span<const PropDef>()},
    {"JournalResidentsList", "XuiList", std::span<const PropDef>()},
    {"JournalSpace", "XuiScene", std::span<const PropDef>()},
    {"JournalSpaceList", "XuiList", std::span<const PropDef>()},
    {"JournalUnlockedImages", "XuiScene", std::span<const PropDef>()},
    {"JournalUnlockedImagesList", "XuiList", std::span<const PropDef>()},
    {"JournalVillageGossip", "XuiScene", std::span<const PropDef>()},
    {"JournalVillageGossipList", "XuiList", std::span<const PropDef>()},
    {"JudgeSelection", "XuiScene", std::span<const PropDef>()},
    {"JudgeTalk", "XuiScene", std::span<const PropDef>()},
    {"Loading", "XuiScene", std::span<const PropDef>()},
    {"LoadingBorder", "XuiScene", std::span<const PropDef>()},
    {"MateMiniGame", "XuiScene", std::span<const PropDef>()},
    {"MateMiniGameBorder", "XuiScene", std::span<const PropDef>()},
    {"MateMiniGameResults", "XuiScene", std::span<const PropDef>()},
    {"NoController", "XuiScene", std::span<const PropDef>()},
    {"PartyMap", "XuiScene", std::span<const PropDef>()},
    {"PhotoScrollyList", "XuiScene", std::span<const PropDef>()},
    {"PhotosSlideshow", "XuiScene", std::span<const PropDef>()},
    {"PhotosUploadVisionCardMenu", "XuiScene", std::span<const PropDef>()},
    {"PhotosViewPhoto", "XuiScene", std::span<const PropDef>()},
    {"PhotosVisioncard", "XuiScene", std::span<const PropDef>()},
    {"Pip", "XuiScene", std::span<const PropDef>()},
    {"PressStart", "XuiScene", std::span<const PropDef>()},
    {"Saving", "XuiScene", std::span<const PropDef>()},
    {"SearchOptions", "XuiScene", std::span<const PropDef>()},
    {"SearchQuick", "XuiScene", std::span<const PropDef>()},
    {"ShopAccessoriser", "XuiScene", std::span<const PropDef>()},
    {"ShopBorder", "XuiScene", std::span<const PropDef>()},
    {"ShopDisplayBox", "XuiScene", std::span<const PropDef>()},
    {"ShopMessageBox", "XuiScene", std::span<const PropDef>()},
    {"ShopRequirements", "XuiScene", std::span<const PropDef>()},
    {"ShowJudge", "XuiScene", std::span<const PropDef>()},
    {"ShowJudgeQueue", "XuiScene", std::span<const PropDef>()},
    {"SlotMachineBalance", "XuiScene", std::span<const PropDef>()},
    {"SlotMachineCursor", "XuiScene", std::span<const PropDef>()},
    {"SlotMachineItemDesc", "XuiScene", std::span<const PropDef>()},
    {"SlotMachineItemPrice", "XuiScene", std::span<const PropDef>()},
    {"SlotMachineSale", "XuiScene", std::span<const PropDef>()},
    {"SlotMachineSection", "XuiScene", std::span<const PropDef>()},
    {"SlotMachineSoldOut", "XuiScene", std::span<const PropDef>()},
    {"SlotMachineTitle", "XuiScene", std::span<const PropDef>()},
    {"SpeechBubble", "XuiScene", std::span<const PropDef>()},
    {"SpeechBubbleSmall", "XuiScene", std::span<const PropDef>()},
    {"SplashScreen", "XuiScene", std::span<const PropDef>()},
    {"StarMenu", "XuiScene", std::span<const PropDef>()},
    {"StarMenuDummyControl", "XuiScene", std::span<const PropDef>()},
    {"StartMenu", "XuiScene", std::span<const PropDef>()},
    {"Store", "XuiScene", std::span<const PropDef>()},
    {"StoreConfirmSale", "XuiScene", std::span<const PropDef>()},
    {"SubGardenBorder", "XuiScene", std::span<const PropDef>()},
    {"SubGardenBorderArctic", "XuiScene", std::span<const PropDef>()},
    {"SubGardenBorderDesert", "XuiScene", std::span<const PropDef>()},
    {"SubGardenBorderMain", "XuiScene", std::span<const PropDef>()},
    {"TagEditor_MainMenu", "XuiScene", std::span<const PropDef>()},
    {"Time", "XuiScene", std::span<const PropDef>()},
    {"TitleScreen", "XuiScene", std::span<const PropDef>()},
    {"TotemCursor", "XuiScene", std::span<const PropDef>()},
    {"VideoOptions", "XuiScene", std::span<const PropDef>()},
    {"Vision", "XuiScene", std::span<const PropDef>()},
    {"XuiBackButton", "XuiButton", std::span<const PropDef>()},
    {"XuiBrightPassEffect", "XuiEffect", kClassXuiBrightPassEffect},
    {"XuiButton", "XuiControl", kClassXuiButton},
    {"XuiCanvas", "XuiElement", std::span<const PropDef>()},
    {"XuiCaret", "XuiControl", std::span<const PropDef>()},
    {"XuiCheckbox", "XuiControl", kClassXuiCheckbox},
    {"XuiClassList_c", "XuiList", std::span<const PropDef>()},
    {"XuiClassPinataAccessoriesList", "XuiList", std::span<const PropDef>()},
    {"XuiClassPinataAvatarViewer_c", "XuiControl", std::span<const PropDef>()},
    {"XuiClassPinataCompetitionList", "XuiList", std::span<const PropDef>()},
    {"XuiClassPinataGamerPic", "XuiControl", std::span<const PropDef>()},
    {"XuiClassPinataGamerTag", "XuiControl", std::span<const PropDef>()},
    {"XuiClassPinataGamertagList", "XuiList", std::span<const PropDef>()},
    {"XuiClassPinataHyperList_c", "XuiList", std::span<const PropDef>()},
    {"XuiClassPinataReqsList_c", "XuiList", std::span<const PropDef>()},
    {"XuiClassPinataScrollyList", "XuiScene", std::span<const PropDef>()},
    {"XuiClass_Button_c", "XuiButton", kClassXuiClass_Button_c},
    {"XuiClass_DynamicTexture_c", "XuiControl", std::span<const PropDef>()},
    {"XuiClass_MessageBox", "XuiScene", std::span<const PropDef>()},
    {"XuiClass_Scene", "XuiScene", std::span<const PropDef>()},
    {"XuiClass_Scene_Pinata", "XuiScene", std::span<const PropDef>()},
    {"XuiClass_SpeechBubble", "XuiHtmlControl", std::span<const PropDef>()},
    {"XuiComboBox", "XuiControl", kClassXuiComboBox},
    {"XuiComboBoxList", "XuiList", std::span<const PropDef>()},
    {"XuiCommonList", "XuiList", kClassXuiCommonList},
    {"XuiControl", "XuiElement", kClassXuiControl},
    {"XuiEdgeEffect", "XuiEffect", std::span<const PropDef>()},
    {"XuiEdit", "XuiControl", kClassXuiEdit},
    {"XuiEffect", "XuiElement", kClassXuiEffect},
    {"XuiElement", nullptr, kClassXuiElement},
    {"XuiFigure", "XuiElement", kClassXuiFigure},
    {"XuiGrayscaleEffect", "XuiEffect", kClassXuiGrayscaleEffect},
    {"XuiGroup", "XuiElement", std::span<const PropDef>()},
    {"XuiHBlurEffect", "XuiEffect", kClassXuiHBlurEffect},
    {"XuiHVBlurEffect", "XuiEffect", kClassXuiHVBlurEffect},
    {"XuiHtmlControl", "XuiControl", kClassXuiHtmlControl},
    {"XuiHtmlElement", "XuiElement", kClassXuiHtmlElement},
    {"XuiHtmlPresenter", "XuiElement", kClassXuiHtmlPresenter},
    {"XuiImage", "XuiElement", kClassXuiImage},
    {"XuiImagePresenter", "XuiElement", kClassXuiImagePresenter},
    {"XuiLabel", "XuiControl", std::span<const PropDef>()},
    {"XuiList", "XuiControl", kClassXuiList},
    {"XuiListItem", "XuiCheckbox", kClassXuiListItem},
    {"XuiMessageBox", "XuiScene", std::span<const PropDef>()},
    {"XuiNavButton", "XuiButton", kClassXuiNavButton},
    {"XuiNineGrid", "XuiElement", kClassXuiNineGrid},
    {"XuiProgressBar", "XuiControl", kClassXuiProgressBar},
    {"XuiRadioButton", "XuiControl", kClassXuiRadioButton},
    {"XuiRadioGroup", "XuiControl", std::span<const PropDef>()},
    {"XuiRecolorEffect", "XuiEffect", kClassXuiRecolorEffect},
    {"XuiScene", "XuiControl", kClassXuiScene},
    {"XuiScrollBar", "XuiControl", kClassXuiScrollBar},
    {"XuiScrollEnd", "XuiControl", kClassXuiScrollEnd},
    {"XuiSlider", "XuiControl", kClassXuiSlider},
    {"XuiSound", "XuiElement", kClassXuiSound},
    {"XuiTabScene", "XuiScene", kClassXuiTabScene},
    {"XuiText", "XuiElement", kClassXuiText},
    {"XuiTextPresenter", "XuiElement", kClassXuiTextPresenter},
    {"XuiTextureEffect", "XuiEffect", kClassXuiTextureEffect},
    {"XuiTransition", "XuiElement", std::span<const PropDef>()},
    {"XuiVBlurEffect", "XuiEffect", kClassXuiVBlurEffect},
    {"XuiVideo", "XuiElement", kClassXuiVideo},
    {"XuiVisual", "XuiElement", std::span<const PropDef>()},
};

}  // namespace

std::span<const ClassDef> Classes() { return kClasses; }

}  // namespace detip::install::xui
