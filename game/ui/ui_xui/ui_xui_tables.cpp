// ui_xui_tables, native: the constant tables of the game's XUI layer, copied from the guest's data: the scene
// descriptors (0x82BDC0C8, 288 bytes by scene id), the scene names (0x82BE9580), the packages' names (0x82BDB0C0,
// 32 bytes by package), the skin and font descriptors (0x82BE6988, 536 bytes each, the skin first) and the action set
// names (0x82BA1568). They are data
// the executable carries, not asset records, so they are kept here rather than installed.

#include "game/ui/ui_xui/ui_xui_tables.h"

namespace detip::native::ui {

// kind, package, name, +0x108, common, modal, busy, noMating, shortScale
const uiXuiSceneDesc_s kXuiSceneDescs[kXuiSceneCount] = {
  {1, 125, "video", 0, 1, 0, 0, 1, 1}, // 0 XuiScene_Common_Shared_Video
  {1, 20, "ingame_avatar_meter", 0, 0, 0, 1, 0, 1}, // 1 XuiScene_Pinata_Ingame_AvatarMeter
  {1, 22, "ingame_avatar_hitcounter", 0, 0, 0, 1, 0, 1}, // 2 XuiScene_Pinata_Ingame_AvatarHitCounter
  {1, 21, "ingame_avatar_name", 0, 0, 0, 1, 0, 1}, // 3 XuiScene_Pinata_Ingame_AvatarName
  {1, 23, "ingame_avatar_list", 0, 0, 0, 1, 0, 1}, // 4 XuiScene_Pinata_Ingame_AvatarList
  {1, 24, "ingame_avatar_icon", 0, 0, 0, 1, 0, 1}, // 5 XuiScene_Pinata_Ingame_AvatarIcon
  {1, 110, "ingame_avatar_finder", 0, 0, 0, 1, 0, 1}, // 6 XuiScene_Pinata_Ingame_AvatarFinder
  {1, 115, "ingame_guidetext", 0, 0, 0, 0, 0, 1}, // 7 XuiScene_Pinata_Ingame_GuideText
  {1, 95, "ingame_bag_display", 0, 0, 0, 1, 0, 1}, // 8 XuiScene_Pinata_Ingame_BagDisplay
  {1, 103, "ingame_cookiecutter_main", 0, 0, 0, 1, 0, 1}, // 9 XuiScene_Pinata_Ingame_CookieCutter
  {1, 103, "ingame_cookiecutter_shapemenu", 0, 0, 0, 1, 0, 1}, // 10 XuiScene_Pinata_Ingame_CookieCutter_ShapeMenu
  {1, 103, "ingame_cookiecutter_sizebar", 0, 0, 0, 1, 0, 1}, // 11 XuiScene_Pinata_Ingame_CookieCutter_Sizebar
  {1, 112, "ingame_vision", 0, 0, 0, 1, 0, 1}, // 12 XuiScene_Pinata_Ingame_Vision
  {1, 26, "ingame_avatar_infodisplayanimal", 0, 0, 0, 1, 0, 0}, // 13 XuiScene_Pinata_Ingame_AvatarInfoDisplayAnimal
  {1, 27, "ingame_avatar_infodisplayhelper", 0, 0, 0, 1, 0, 0}, // 14 XuiScene_Pinata_Ingame_AvatarInfoDisplayHelper
  {1, 28, "ingame_avatar_infodisplayplant", 0, 0, 0, 1, 0, 0}, // 15 XuiScene_Pinata_Ingame_AvatarInfoDisplayPlant
  {1, 29, "ingame_avatar_infodisplay", 0, 0, 0, 1, 1, 0}, // 16 XuiScene_Pinata_Ingame_AvatarInfoTabAnimalConditionStatus
  {1, 29, "ingame_avatar_infodisplay", 0, 0, 0, 1, 1, 0}, // 17 XuiScene_Pinata_Ingame_AvatarInfoTabAnimalBasicInfo
  {1, 29, "ingame_avatar_infodisplay", 0, 0, 0, 1, 1, 0}, // 18 XuiScene_Pinata_Ingame_AvatarInfoTabAnimalTag
  {1, 29, "ingame_avatar_infodisplay", 0, 0, 0, 1, 1, 0}, // 19 XuiScene_Pinata_Ingame_AvatarInfoTabAnimalAccessories
  {1, 29, "ingame_avatar_infodisplay", 0, 0, 0, 1, 1, 0}, // 20 XuiScene_Pinata_Ingame_AvatarInfoTabAnimalValue
  {1, 29, "ingame_avatar_infodisplay", 0, 0, 0, 1, 1, 0}, // 21 XuiScene_Pinata_Ingame_AvatarInfoTabAnimalBonusInfo
  {1, 29, "ingame_avatar_infodisplay", 0, 0, 0, 1, 1, 0}, // 22 XuiScene_Pinata_Ingame_AvatarInfoTabHelperBasicInfo
  {1, 29, "ingame_avatar_infodisplay", 0, 0, 0, 1, 1, 0}, // 23 XuiScene_Pinata_Ingame_AvatarInfoTabHelperBonusInfo
  {1, 29, "ingame_avatar_infodisplay", 0, 0, 0, 1, 1, 0}, // 24 XuiScene_Pinata_Ingame_AvatarInfoTabPlantBasicInfo
  {1, 109, "ingame_camera_reticule", 0, 0, 0, 1, 1, 1}, // 25 XuiScene_Pinata_Ingame_Camera_Reticule
  {1, 30, "ingame_live_coop_hud", 0, 0, 0, 1, 0, 1}, // 26 XuiScene_Pinata_Ingame_Live_CoOp_Hud
  {1, 31, "ingame_tageditor_mainmenu", 0, 0, 1, 1, 1, 1}, // 27 XuiScene_Pinata_Ingame_TagEditor_MainMenu
  {1, 31, "ingame_tageditor_customtagmenu", 0, 0, 1, 1, 1, 1}, // 28 XuiScene_Pinata_Ingame_TagEditor_CustomTagMenu
  {1, 31, "ingame_tageditor_gamerpictures", 0, 0, 1, 1, 1, 1}, // 29 XuiScene_Pinata_Ingame_TagEditor_GamerPictures
  {1, 25, "ingame_avatar_info", 0, 0, 1, 1, 1, 0}, // 30 XuiScene_Pinata_Ingame_AvatarInfo
  {1, 97, "ingame_partymap", 0, 0, 1, 1, 1, 0}, // 31 XuiScene_Pinata_Ingame_PartyMap
  {1, 32, "ingame_remotecamera_animal", 0, 0, 1, 1, 1, 0}, // 32 XuiScene_Pinata_Ingame_RemoteCamera_Animal
  {1, 33, "ingame_remotecamera_cutscene", 0, 0, 1, 1, 1, 0}, // 33 XuiScene_Pinata_Ingame_RemoteCamera_Cutscene
  {1, 34, "ingame_remotecamera_fight", 0, 0, 1, 1, 1, 0}, // 34 XuiScene_Pinata_Ingame_RemoteCamera_Fight
  {1, 35, "ingame_remotecamera_mate", 0, 0, 1, 1, 1, 0}, // 35 XuiScene_Pinata_Ingame_RemoteCamera_Mate
  {1, 36, "ingame_shop_accessoriser", 0, 0, 0, 1, 1, 0}, // 36 XuiScene_Pinata_Ingame_Shop_Accessoriser
  {1, 36, "ingame_shop_messagebox", 0, 0, 0, 1, 1, 0}, // 37 XuiScene_Pinata_Ingame_Shop_MessageBox
  {1, 38, "ingame_slotmachine_title", 0, 0, 1, 1, 1, 1}, // 38 XuiScene_Pinata_Ingame_SlotMachine_Title
  {1, 38, "ingame_slotmachine_sale", 0, 0, 1, 1, 1, 1}, // 39 XuiScene_Pinata_Ingame_SlotMachine_Sale
  {1, 38, "ingame_slotmachine_section", 0, 0, 1, 1, 1, 1}, // 40 XuiScene_Pinata_Ingame_SlotMachine_Section
  {1, 38, "ingame_slotmachine_itemdesc", 0, 0, 1, 1, 1, 1}, // 41 XuiScene_Pinata_Ingame_SlotMachine_ItemDesc
  {1, 38, "ingame_slotmachine_itemprice", 0, 0, 1, 1, 1, 1}, // 42 XuiScene_Pinata_Ingame_SlotMachine_ItemPrice
  {1, 38, "ingame_slotmachine_balance", 0, 0, 1, 1, 1, 1}, // 43 XuiScene_Pinata_Ingame_SlotMachine_Balance
  {1, 38, "ingame_slotmachine_cursor", 0, 0, 1, 1, 1, 0}, // 44 XuiScene_Pinata_Ingame_SlotMachine_Cursor
  {1, 38, "ingame_slotmachine_soldout", 0, 0, 1, 1, 1, 1}, // 45 XuiScene_Pinata_Ingame_SlotMachine_SoldOut
  {1, 42, "ingame_history_animal", 0, 0, 1, 1, 1, 1}, // 46 XuiScene_Pinata_Ingame_History_Animal
  {1, 40, "ingame_builder_houseblockcounter", 0, 0, 1, 1, 0, 1}, // 47 XuiScene_Pinata_Ingame_Builder_HouseblockCounter
  {1, 43, "ingame_journal_contents", 0, 0, 1, 1, 1, 0}, // 48 XuiScene_Pinata_Ingame_Journal_Contents
  {1, 44, "ingame_journal_entry", 0, 0, 1, 1, 1, 0}, // 49 XuiScene_Pinata_Ingame_Journal_Entry
  {1, 45, "ingame_journal_entry2", 0, 0, 1, 1, 1, 0}, // 50 XuiScene_Pinata_Ingame_Journal_Entry2
  {1, 46, "ingame_journal_howto", 0, 0, 1, 1, 1, 0}, // 51 XuiScene_Pinata_Ingame_Journal_HowTo
  {1, 47, "ingame_journal_playerstatus", 0, 0, 1, 1, 1, 0}, // 52 XuiScene_Pinata_Ingame_Journal_PlayerStatus
  {1, 48, "ingame_journal_villagegossip", 0, 0, 1, 1, 1, 0}, // 53 XuiScene_Pinata_Ingame_Journal_VillageGossip
  {1, 49, "ingame_journal_playerlog", 0, 0, 1, 1, 1, 0}, // 54 XuiScene_Pinata_Ingame_Journal_PlayerLog
  {1, 58, "ingame_journal_awards_animal", 0, 0, 1, 1, 1, 0}, // 55 XuiScene_Pinata_Ingame_Journal_Awards_Animal
  {1, 59, "ingame_journal_awards_plant", 0, 0, 1, 1, 1, 0}, // 56 XuiScene_Pinata_Ingame_Journal_Awards_Plant
  {1, 60, "ingame_journal_awards_tool", 0, 0, 1, 1, 1, 0}, // 57 XuiScene_Pinata_Ingame_Journal_Awards_Tool
  {1, 61, "ingame_journal_leaderboard_menu", 0, 0, 1, 1, 1, 0}, // 58 XuiScene_Pinata_Ingame_Journal_Leaderboard_Menu
  {1, 62, "ingame_journal_leaderboard_display3", 0, 0, 1, 1, 1, 0}, // 59 XuiScene_Pinata_Ingame_Journal_Leaderboard_Display3
  {1, 63, "ingame_journal_leaderboard_display4", 0, 0, 1, 1, 1, 0}, // 60 XuiScene_Pinata_Ingame_Journal_Leaderboard_Display4
  {1, 50, "ingame_journal_space", 0, 0, 1, 1, 1, 0}, // 61 XuiScene_Pinata_Ingame_Journal_Space
  {1, 52, "ingame_journal_mvp", 0, 0, 1, 1, 1, 0}, // 62 XuiScene_Pinata_Ingame_Journal_MVP
  {1, 53, "ingame_journal_residents", 0, 0, 1, 1, 1, 0}, // 63 XuiScene_Pinata_Ingame_Journal_Residents
  {1, 54, "ingame_journal_story_menu", 0, 0, 1, 1, 1, 0}, // 64 XuiScene_Pinata_Ingame_Journal_Story_Menu
  {1, 55, "ingame_journal_story", 0, 0, 1, 1, 1, 0}, // 65 XuiScene_Pinata_Ingame_Journal_Story
  {1, 56, "ingame_journal_navigation", 0, 0, 1, 1, 1, 0}, // 66 XuiScene_Pinata_Ingame_Journal_Navigation
  {1, 57, "ingame_journal_computerrecords", 0, 0, 1, 1, 1, 0}, // 67 XuiScene_Pinata_Ingame_Journal_ComputerRecords
  {1, 111, "ingame_journal_playerphotos", 0, 0, 1, 1, 1, 0}, // 68 XuiScene_Pinata_Ingame_Journal_PlayerPhotos
  {1, 114, "ingame_journal_unlockedimages", 0, 0, 1, 1, 1, 0}, // 69 XuiScene_Pinata_Ingame_Journal_UnlockedImages
  {1, 65, "ingame_speechbubble", 0, 0, 0, 1, 1, 0}, // 70 XuiScene_Pinata_Ingame_SpeechBubble
  {1, 66, "ingame_speechbubblesmall", 0, 0, 0, 1, 1, 1}, // 71 XuiScene_Pinata_Ingame_SpeechBubbleSmall
  {1, 101, "ingame_store", 0, 0, 1, 1, 1, 1}, // 72 XuiScene_Pinata_Ingame_Store
  {1, 101, "ingame_storeconfirmsale", 0, 0, 1, 1, 1, 1}, // 73 XuiScene_Pinata_Ingame_StoreConfirmSale
  {1, 37, "ingame_mateminigame", 0, 0, 0, 1, 1, 1}, // 74 XuiScene_Pinata_Ingame_MateMiniGame
  {1, 108, "ingame_mateminigameresults", 0, 0, 1, 0, 1, 1}, // 75 XuiScene_Pinata_Ingame_MateMiniGameResults
  {1, 72, "ingame_endcredits", 0, 0, 1, 0, 1, 1}, // 76 XuiScene_Pinata_Ingame_EndCredits
  {1, 41, "ingame_starmenu", 0, 0, 1, 1, 0, 1}, // 77 XuiScene_Pinata_Ingame_StarMenu
  {1, 64, "ingame_crate_sendmenu", 0, 0, 1, 1, 1, 1}, // 78 XuiScene_Pinata_Ingame_Crate_SendMenu
  {1, 64, "ingame_crate_displaybox", 0, 0, 0, 1, 1, 0}, // 79 XuiScene_Pinata_Ingame_Crate_Display_Box
  {1, 67, "ingame_startmenu", 0, 0, 1, 0, 1, 1}, // 80 XuiScene_Pinata_Ingame_StartMenu
  {1, 68, "frontend_playerstatus", 0, 0, 1, 1, 1, 1}, // 81 XuiScene_Pinata_Frontend_PlayerStatus
  {1, 106, "ingame_bouncerboard", 0, 0, 1, 1, 0, 0}, // 82 XuiScene_Pinata_Ingame_BouncerBoard
  {1, 106, "ingame_bouncerboardnametag", 0, 0, 1, 1, 0, 0}, // 83 XuiScene_Pinata_Ingame_BouncerBoardNameTag
  {1, 107, "ingame_harvestmenu", 0, 0, 1, 1, 1, 1}, // 84 XuiScene_Pinata_Ingame_HarvestMenu
  {1, 36, "ingame_shop_border", 0, 0, 0, 1, 1, 0}, // 85 XuiScene_Pinata_Ingame_Shop_Border
  {1, 36, "ingame_shop_displaybox", 0, 0, 0, 1, 1, 0}, // 86 XuiScene_Pinata_Ingame_Shop_Display_Box
  {1, 96, "ingame_shop_requirements", 0, 0, 1, 1, 1, 0}, // 87 XuiScene_Pinata_Ingame_Shop_Requirements
  {1, 93, "ingame_options_video", 0, 0, 1, 0, 1, 0}, // 88 XuiScene_Pinata_Ingame_Options_Video
  {1, 93, "ingame_options_audio", 0, 0, 1, 0, 1, 0}, // 89 XuiScene_Pinata_Ingame_Options_Audio
  {1, 68, "frontend_pressstart", 0, 0, 1, 1, 1, 0}, // 90 XuiScene_Pinata_Frontend_PressStart
  {1, 70, "ingame_competition_options", 0, 0, 1, 1, 1, 1}, // 91 XuiScene_Pinata_Ingame_Competition_Options
  {1, 104, "ingame_competition_lobby", 0, 0, 1, 1, 1, 1}, // 92 XuiScene_Pinata_Ingame_Competition_Lobby
  {1, 104, "ingame_competition_scrollylist", 0, 0, 1, 1, 1, 1}, // 93 XuiScene_Pinata_Ingame_Competition_ScrollyList
  {1, 113, "ingame_photos_slideshow", 0, 0, 1, 1, 0, 1}, // 94 XuiScene_Pinata_Ingame_PhotosSlideshow
  {1, 117, "ingame_photos_visioncard", 0, 0, 1, 1, 0, 0}, // 95 XuiScene_Pinata_Ingame_PhotosVisioncard
  {1, 113, "ingame_photos_scrollylist", 0, 0, 1, 1, 0, 1}, // 96 XuiScene_Pinata_Ingame_PhotosScrollyList
  {1, 123, "ingame_photos_viewphoto", 0, 0, 1, 1, 0, 1}, // 97 XuiScene_Pinata_Ingame_PhotosViewPhoto
  {1, 102, "misc_scrollylist", 0, 0, 0, 1, 0, 1}, // 98 XuiScene_Pinata_Misc_ScrollyList
  {1, 105, "ingame_competition_judgeappear", 0, 0, 0, 1, 1, 1}, // 99 XuiScene_Pinata_Ingame_Competition_ShowJudgeQueue
  {1, 105, "ingame_competition_judgeverdict", 0, 0, 0, 1, 1, 1}, // 100 XuiScene_Pinata_Ingame_Competition_ShowJudge
  {1, 105, "ingame_competition_judgeselection", 0, 0, 0, 1, 1, 1}, // 101 XuiScene_Pinata_Ingame_Competition_JudgeSelection
  {1, 105, "ingame_competition_judgetalk", 0, 0, 0, 1, 1, 1}, // 102 XuiScene_Pinata_Ingame_Competition_JudgeTalk
  {1, 70, "ingame_competition_searchquick", 0, 0, 1, 1, 1, 1}, // 103 XuiScene_Pinata_Ingame_Competition_SearchQuick
  {1, 70, "ingame_competition_search", 0, 0, 1, 1, 1, 1}, // 104 XuiScene_Pinata_Ingame_Competition_Search
  {1, 70, "ingame_competition_leaderboard", 0, 0, 1, 1, 1, 0}, // 105 XuiScene_Pinata_Ingame_Competition_Leaderboard
  {1, 104, "ingame_competition_hud", 0, 0, 0, 1, 1, 1}, // 106 XuiScene_Pinata_Ingame_Competition_Hud
  {1, 104, "ingame_competition_hudmessage", 0, 0, 0, 1, 1, 1}, // 107 XuiScene_Pinata_Ingame_Competition_HudMessage
  {1, 70, "ingame_competition_border", 0, 0, 0, 1, 1, 0}, // 108 XuiScene_Pinata_Ingame_Competition_Border
  {1, 68, "frontend_optionslist", 0, 0, 1, 1, 1, 1}, // 109 XuiScene_Pinata_Frontend_OptionsList
  {1, 68, "frontend_searchoptions", 0, 0, 1, 1, 1, 1}, // 110 XuiScene_Pinata_Frontend_SearchOptions
  {1, 68, "frontend_searchlist", 0, 0, 1, 1, 1, 1}, // 111 XuiScene_Pinata_Frontend_SearchList
  {1, 68, "frontend_searchquick", 0, 0, 1, 1, 1, 1}, // 112 XuiScene_Pinata_Frontend_SearchQuick
  {1, 122, "ingame_photos_uploadvisioncardmenu", 0, 0, 1, 1, 0, 0}, // 113 XuiScene_Pinata_Ingame_PhotosUploadVisionCardMenu
  {1, 69, "ingame_pip", 0, 0, 1, 0, 1, 1}, // 114 XuiScene_Pinata_Ingame_Pip
  {1, 37, "ingame_mateminigameborder", 0, 0, 0, 1, 1, 0}, // 115 XuiScene_Pinata_Ingame_MateMiniGameBorder
  {1, 71, "ingame_houseborder", 0, 0, 1, 1, 1, 0}, // 116 XuiScene_Pinata_Ingame_HouseBorder
  {1, 98, "ingame_subgarden_main_border", 0, 0, 0, 1, 1, 0}, // 117 XuiScene_Pinata_Ingame_SubGarden_Main_Border
  {1, 99, "ingame_subgarden_arctic_border", 0, 0, 0, 1, 1, 0}, // 118 XuiScene_Pinata_Ingame_SubGarden_Arctic_Border
  {1, 100, "ingame_subgarden_desert_border", 0, 0, 0, 1, 1, 0}, // 119 XuiScene_Pinata_Ingame_SubGarden_Desert_Border
  {1, 116, "ingame_splashscreen", 0, 0, 1, 1, 1, 0}, // 120 XuiScene_Pinata_Ingame_SplashScreen
  {1, 83, "ingame_cheque", 0, 0, 1, 1, 1, 1}, // 121 XuiScene_Pinata_Ingame_Cheque
  {1, 73, "ingame_all", 0, 0, 0, 1, 0, 1}, // 122 XuiScene_Pinata_Ingame_All
  {1, 84, "ingame_credits", 0, 0, 0, 1, 0, 1}, // 123 XuiScene_Pinata_Ingame_Credits
  {1, 51, "ingame_journal_border", 0, 0, 1, 1, 1, 0}, // 124 XuiScene_Pinata_Ingame_Journal_Border
  {1, 85, "ingame_buttonmenu", 0, 0, 0, 1, 0, 1}, // 125 XuiScene_Pinata_Ingame_ButtonMenu
  {1, 86, "ingame_experiencebar", 0, 0, 0, 1, 0, 1}, // 126 XuiScene_Pinata_Ingame_ExperienceBar
  {1, 74, "ingame_alertsbar", 0, 0, 0, 1, 0, 1}, // 127 XuiScene_Pinata_Ingame_AlertsBar
  {1, 75, "ingame_alertsubjectline", 0, 0, 0, 1, 0, 0}, // 128 XuiScene_Pinata_Ingame_Alert_SubjectLine
  {1, 76, "ingame_alert_firstsighting", 0, 0, 0, 1, 0, 0}, // 129 XuiScene_Pinata_Ingame_Alert_FirstSighting
  {1, 77, "ingame_alert_fight", 0, 0, 0, 1, 0, 0}, // 130 XuiScene_Pinata_Ingame_Alert_Fight
  {1, 78, "ingame_alert_award", 0, 0, 0, 1, 0, 0}, // 131 XuiScene_Pinata_Ingame_Alert_Award
  {1, 79, "ingame_alert_mail", 0, 0, 0, 1, 0, 0}, // 132 XuiScene_Pinata_Ingame_Alert_Mail
  {1, 80, "ingame_alert_mate", 0, 0, 0, 1, 0, 0}, // 133 XuiScene_Pinata_Ingame_Alert_Mate
  {1, 81, "ingame_alert_character", 0, 0, 0, 1, 0, 0}, // 134 XuiScene_Pinata_Ingame_Alert_Character
  {1, 82, "ingame_alert_newresident", 0, 0, 0, 1, 0, 0}, // 135 XuiScene_Pinata_Ingame_Alert_NewResident
  {1, 87, "ingame_time", 0, 0, 0, 1, 0, 1}, // 136 XuiScene_Pinata_Ingame_Time
  {1, 88, "ingame_totemcursor", 0, 0, 1, 1, 1, 1}, // 137 XuiScene_Pinata_Ingame_TotemCursor
  {1, 89, "ingame_loading", 0, 0, 1, 1, 1, 1}, // 138 XuiScene_Pinata_Ingame_Loading
  {1, 90, "ingame_achievementvideo", 0, 0, 1, 1, 1, 0}, // 139 XuiScene_Pinata_Ingame_Achievement_Video
  {1, 68, "frontend_attract", 0, 0, 1, 0, 1, 0}, // 140 XuiScene_Pinata_Frontend_AttractSequence
  {1, 89, "ingame_loadingborder", 0, 0, 0, 1, 1, 0}, // 141 XuiScene_Pinata_Ingame_LoadingBorder
  {1, 118, "ingame_creditsborder", 0, 0, 0, 1, 1, 0}, // 142 XuiScene_Pinata_Ingame_CreditsBorder
  {1, 119, "ingame_live_datatransfer", 0, 0, 0, 1, 1, 0}, // 143 XuiScene_Pinata_Ingame_Live_DataTransfer
  {1, 120, "ingame_live_datatransferlong", 0, 0, 0, 1, 1, 0}, // 144 XuiScene_Pinata_Ingame_Live_DataTransferLong
  {1, 91, "ingame_saving", 0, 0, 1, 0, 0, 1}, // 145 XuiScene_Pinata_Ingame_Saving
  {1, 94, "ingame_nocontroller", 0, 0, 1, 0, 0, 1}, // 146 XuiScene_Pinata_Ingame_NoController
  {1, 121, "ingame_bootborder", 0, 0, 0, 0, 1, 0}, // 147 XuiScene_Pinata_Ingame_BootBorder
  {1, 125, "messagebox", 0, 1, 1, 1, 1, 1}, // 148 XuiScene_Common_MessageBox
  {1, 125, "loading", 0, 1, 0, 0, 1, 1}, // 149 XuiScene_Common_Shared_Loading
};

const char* const kXuiSceneNames[kXuiSceneCount] = {
  "XuiScene_Common_Shared_Video",  // 0
  "XuiScene_Pinata_Ingame_AvatarMeter",  // 1
  "XuiScene_Pinata_Ingame_AvatarHitCounter",  // 2
  "XuiScene_Pinata_Ingame_AvatarName",  // 3
  "XuiScene_Pinata_Ingame_AvatarList",  // 4
  "XuiScene_Pinata_Ingame_AvatarIcon",  // 5
  "XuiScene_Pinata_Ingame_AvatarFinder",  // 6
  "XuiScene_Pinata_Ingame_GuideText",  // 7
  "XuiScene_Pinata_Ingame_BagDisplay",  // 8
  "XuiScene_Pinata_Ingame_CookieCutter",  // 9
  "XuiScene_Pinata_Ingame_CookieCutter_ShapeMenu",  // 10
  "XuiScene_Pinata_Ingame_CookieCutter_Sizebar",  // 11
  "XuiScene_Pinata_Ingame_Vision",  // 12
  "XuiScene_Pinata_Ingame_AvatarInfoDisplayAnimal",  // 13
  "XuiScene_Pinata_Ingame_AvatarInfoDisplayHelper",  // 14
  "XuiScene_Pinata_Ingame_AvatarInfoDisplayPlant",  // 15
  "XuiScene_Pinata_Ingame_AvatarInfoTabAnimalConditionStatus",  // 16
  "XuiScene_Pinata_Ingame_AvatarInfoTabAnimalBasicInfo",  // 17
  "XuiScene_Pinata_Ingame_AvatarInfoTabAnimalTag",  // 18
  "XuiScene_Pinata_Ingame_AvatarInfoTabAnimalAccessories",  // 19
  "XuiScene_Pinata_Ingame_AvatarInfoTabAnimalValue",  // 20
  "XuiScene_Pinata_Ingame_AvatarInfoTabAnimalBonusInfo",  // 21
  "XuiScene_Pinata_Ingame_AvatarInfoTabHelperBasicInfo",  // 22
  "XuiScene_Pinata_Ingame_AvatarInfoTabHelperBonusInfo",  // 23
  "XuiScene_Pinata_Ingame_AvatarInfoTabPlantBasicInfo",  // 24
  "XuiScene_Pinata_Ingame_Camera_Reticule",  // 25
  "XuiScene_Pinata_Ingame_Live_CoOp_Hud",  // 26
  "XuiScene_Pinata_Ingame_TagEditor_MainMenu",  // 27
  "XuiScene_Pinata_Ingame_TagEditor_CustomTagMenu",  // 28
  "XuiScene_Pinata_Ingame_TagEditor_GamerPictures",  // 29
  "XuiScene_Pinata_Ingame_AvatarInfo",  // 30
  "XuiScene_Pinata_Ingame_PartyMap",  // 31
  "XuiScene_Pinata_Ingame_RemoteCamera_Animal",  // 32
  "XuiScene_Pinata_Ingame_RemoteCamera_Cutscene",  // 33
  "XuiScene_Pinata_Ingame_RemoteCamera_Fight",  // 34
  "XuiScene_Pinata_Ingame_RemoteCamera_Mate",  // 35
  "XuiScene_Pinata_Ingame_Shop_Accessoriser",  // 36
  "XuiScene_Pinata_Ingame_Shop_MessageBox",  // 37
  "XuiScene_Pinata_Ingame_SlotMachine_Title",  // 38
  "XuiScene_Pinata_Ingame_SlotMachine_Sale",  // 39
  "XuiScene_Pinata_Ingame_SlotMachine_Section",  // 40
  "XuiScene_Pinata_Ingame_SlotMachine_ItemDesc",  // 41
  "XuiScene_Pinata_Ingame_SlotMachine_ItemPrice",  // 42
  "XuiScene_Pinata_Ingame_SlotMachine_Balance",  // 43
  "XuiScene_Pinata_Ingame_SlotMachine_Cursor",  // 44
  "XuiScene_Pinata_Ingame_SlotMachine_SoldOut",  // 45
  "XuiScene_Pinata_Ingame_History_Animal",  // 46
  "XuiScene_Pinata_Ingame_Builder_HouseblockCounter",  // 47
  "XuiScene_Pinata_Ingame_Journal_Contents",  // 48
  "XuiScene_Pinata_Ingame_Journal_Entry",  // 49
  "XuiScene_Pinata_Ingame_Journal_Entry2",  // 50
  "XuiScene_Pinata_Ingame_Journal_HowTo",  // 51
  "XuiScene_Pinata_Ingame_Journal_PlayerStatus",  // 52
  "XuiScene_Pinata_Ingame_Journal_VillageGossip",  // 53
  "XuiScene_Pinata_Ingame_Journal_PlayerLog",  // 54
  "XuiScene_Pinata_Ingame_Journal_Awards_Animal",  // 55
  "XuiScene_Pinata_Ingame_Journal_Awards_Plant",  // 56
  "XuiScene_Pinata_Ingame_Journal_Awards_Tool",  // 57
  "XuiScene_Pinata_Ingame_Journal_Leaderboard_Menu",  // 58
  "XuiScene_Pinata_Ingame_Journal_Leaderboard_Display3",  // 59
  "XuiScene_Pinata_Ingame_Journal_Leaderboard_Display4",  // 60
  "XuiScene_Pinata_Ingame_Journal_Space",  // 61
  "XuiScene_Pinata_Ingame_Journal_MVP",  // 62
  "XuiScene_Pinata_Ingame_Journal_Residents",  // 63
  "XuiScene_Pinata_Ingame_Journal_Story_Menu",  // 64
  "XuiScene_Pinata_Ingame_Journal_Story",  // 65
  "XuiScene_Pinata_Ingame_Journal_Navigation",  // 66
  "XuiScene_Pinata_Ingame_Journal_ComputerRecords",  // 67
  "XuiScene_Pinata_Ingame_Journal_PlayerPhotos",  // 68
  "XuiScene_Pinata_Ingame_Journal_UnlockedImages",  // 69
  "XuiScene_Pinata_Ingame_SpeechBubble",  // 70
  "XuiScene_Pinata_Ingame_SpeechBubbleSmall",  // 71
  "XuiScene_Pinata_Ingame_Store",  // 72
  "XuiScene_Pinata_Ingame_StoreConfirmSale",  // 73
  "XuiScene_Pinata_Ingame_MateMiniGame",  // 74
  "XuiScene_Pinata_Ingame_MateMiniGameResults",  // 75
  "XuiScene_Pinata_Ingame_EndCredits",  // 76
  "XuiScene_Pinata_Ingame_StarMenu",  // 77
  "XuiScene_Pinata_Ingame_Crate_SendMenu",  // 78
  "XuiScene_Pinata_Ingame_Crate_Display_Box",  // 79
  "XuiScene_Pinata_Ingame_StartMenu",  // 80
  "XuiScene_Pinata_Frontend_PlayerStatus",  // 81
  "XuiScene_Pinata_Ingame_BouncerBoard",  // 82
  "XuiScene_Pinata_Ingame_BouncerBoardNameTag",  // 83
  "XuiScene_Pinata_Ingame_HarvestMenu",  // 84
  "XuiScene_Pinata_Ingame_Shop_Border",  // 85
  "XuiScene_Pinata_Ingame_Shop_Display_Box",  // 86
  "XuiScene_Pinata_Ingame_Shop_Requirements",  // 87
  "XuiScene_Pinata_Ingame_Options_Video",  // 88
  "XuiScene_Pinata_Ingame_Options_Audio",  // 89
  "XuiScene_Pinata_Frontend_PressStart",  // 90
  "XuiScene_Pinata_Ingame_Competition_Options",  // 91
  "XuiScene_Pinata_Ingame_Competition_Lobby",  // 92
  "XuiScene_Pinata_Ingame_Competition_ScrollyList",  // 93
  "XuiScene_Pinata_Ingame_PhotosSlideshow",  // 94
  "XuiScene_Pinata_Ingame_PhotosVisioncard",  // 95
  "XuiScene_Pinata_Ingame_PhotosScrollyList",  // 96
  "XuiScene_Pinata_Ingame_PhotosViewPhoto",  // 97
  "XuiScene_Pinata_Misc_ScrollyList",  // 98
  "XuiScene_Pinata_Ingame_Competition_ShowJudgeQueue",  // 99
  "XuiScene_Pinata_Ingame_Competition_ShowJudge",  // 100
  "XuiScene_Pinata_Ingame_Competition_JudgeSelection",  // 101
  "XuiScene_Pinata_Ingame_Competition_JudgeTalk",  // 102
  "XuiScene_Pinata_Ingame_Competition_SearchQuick",  // 103
  "XuiScene_Pinata_Ingame_Competition_Search",  // 104
  "XuiScene_Pinata_Ingame_Competition_Leaderboard",  // 105
  "XuiScene_Pinata_Ingame_Competition_Hud",  // 106
  "XuiScene_Pinata_Ingame_Competition_HudMessage",  // 107
  "XuiScene_Pinata_Ingame_Competition_Border",  // 108
  "XuiScene_Pinata_Frontend_OptionsList",  // 109
  "XuiScene_Pinata_Frontend_SearchOptions",  // 110
  "XuiScene_Pinata_Frontend_SearchList",  // 111
  "XuiScene_Pinata_Frontend_SearchQuick",  // 112
  "XuiScene_Pinata_Ingame_PhotosUploadVisionCardMenu",  // 113
  "XuiScene_Pinata_Ingame_Pip",  // 114
  "XuiScene_Pinata_Ingame_MateMiniGameBorder",  // 115
  "XuiScene_Pinata_Ingame_HouseBorder",  // 116
  "XuiScene_Pinata_Ingame_SubGarden_Main_Border",  // 117
  "XuiScene_Pinata_Ingame_SubGarden_Arctic_Border",  // 118
  "XuiScene_Pinata_Ingame_SubGarden_Desert_Border",  // 119
  "XuiScene_Pinata_Ingame_SplashScreen",  // 120
  "XuiScene_Pinata_Ingame_Cheque",  // 121
  "XuiScene_Pinata_Ingame_All",  // 122
  "XuiScene_Pinata_Ingame_Credits",  // 123
  "XuiScene_Pinata_Ingame_Journal_Border",  // 124
  "XuiScene_Pinata_Ingame_ButtonMenu",  // 125
  "XuiScene_Pinata_Ingame_ExperienceBar",  // 126
  "XuiScene_Pinata_Ingame_AlertsBar",  // 127
  "XuiScene_Pinata_Ingame_Alert_SubjectLine",  // 128
  "XuiScene_Pinata_Ingame_Alert_FirstSighting",  // 129
  "XuiScene_Pinata_Ingame_Alert_Fight",  // 130
  "XuiScene_Pinata_Ingame_Alert_Award",  // 131
  "XuiScene_Pinata_Ingame_Alert_Mail",  // 132
  "XuiScene_Pinata_Ingame_Alert_Mate",  // 133
  "XuiScene_Pinata_Ingame_Alert_Character",  // 134
  "XuiScene_Pinata_Ingame_Alert_NewResident",  // 135
  "XuiScene_Pinata_Ingame_Time",  // 136
  "XuiScene_Pinata_Ingame_TotemCursor",  // 137
  "XuiScene_Pinata_Ingame_Loading",  // 138
  "XuiScene_Pinata_Ingame_Achievement_Video",  // 139
  "XuiScene_Pinata_Frontend_AttractSequence",  // 140
  "XuiScene_Pinata_Ingame_LoadingBorder",  // 141
  "XuiScene_Pinata_Ingame_CreditsBorder",  // 142
  "XuiScene_Pinata_Ingame_Live_DataTransfer",  // 143
  "XuiScene_Pinata_Ingame_Live_DataTransferLong",  // 144
  "XuiScene_Pinata_Ingame_Saving",  // 145
  "XuiScene_Pinata_Ingame_NoController",  // 146
  "XuiScene_Pinata_Ingame_BootBorder",  // 147
  "XuiScene_Common_MessageBox",  // 148
  "XuiScene_Common_Shared_Loading",  // 149
};

// The display name and the asset name of each package.
const uiXuiPackageName_s kXuiPackageNames[kXuiPackageCount] = {
  {"Pinata_Font_English", "pinata_font_english"},  // 0
  {"Pinata_Font_EnglishUS", "pinata_font_englishus"},  // 1
  {"Pinata_Font_French", "pinata_font_french"},  // 2
  {"Pinata_Font_German", "pinata_font_german"},  // 3
  {"Pinata_Font_Spanish", "pinata_font_ibericspanish"},  // 4
  {"Pinata_Font_LatamSpanish", "pinata_font_latamspanish"},  // 5
  {"Pinata_Font_Italian", "pinata_font_italian"},  // 6
  {"Pinata_Font_Portuguese", "pinata_font_portuguese"},  // 7
  {"Pinata_Font_Korean", "pinata_font_korean"},  // 8
  {"Pinata_Font_TradChinese", "pinata_font_tradchinese"},  // 9
  {"Pinata_Font_SimpChinese", "pinata_font_simpchinese"},  // 10
  {"Pinata_Font_Japanese", "pinata_font_japanese"},  // 11
  {"Pinata_Font_Swedish", "pinata_font_swedish"},  // 12
  {"Pinata_Font_Norwegian", "pinata_font_norwegian"},  // 13
  {"Pinata_Font_Dutch", "pinata_font_dutch"},  // 14
  {"Pinata_Font_Polish", "pinata_font_polish"},  // 15
  {"Pinata_Font_Czech", "pinata_font_czech"},  // 16
  {"Pinata_Font_Slovak", "pinata_font_slovak"},  // 17
  {"Pinata_Font_Hungarian", "pinata_font_hungarian"},  // 18
  {"Pinata_Skins", "pinata_skins"},  // 19
  {"Pinata_Avatar_Meter", "pinata_avatar_meter"},  // 20
  {"Pinata_Avatar_Name", "pinata_avatar_name"},  // 21
  {"Pinata_Avatar_HitCounter", "pinata_avatar_hitcounter"},  // 22
  {"Pinata_Avatar_List", "pinata_avatar_list"},  // 23
  {"Pinata_Avatar_Icon", "pinata_avatar_icon"},  // 24
  {"Pinata_Avatar_Info", "pinata_avatar_info"},  // 25
  {"Pinata_AvatarInfo_Animal", "pinata_avatarinfo_animal"},  // 26
  {"Pinata_AvatarInfo_Helper", "pinata_avatarinfo_helper"},  // 27
  {"Pinata_AvatarInfo_Plant", "pinata_avatarinfo_plant"},  // 28
  {"Pinata_AvatarInfo_Display", "pinata_avatarinfo_display"},  // 29
  {"Pinata_Live", "pinata_live"},  // 30
  {"Pinata_TagEditor", "pinata_tageditor"},  // 31
  {"Pinata_RemoteCamera_Animal", "pinata_remotecamera_animal"},  // 32
  {"Pinata_RemoteCamera_Cutscene", "pinata_remotecamera_cutscene"},  // 33
  {"Pinata_RemoteCamera_Fight", "pinata_remotecamera_fight"},  // 34
  {"Pinata_RemoteCamera_Mate", "pinata_remotecamera_mate"},  // 35
  {"Pinata_Shop", "pinata_shop"},  // 36
  {"Pinata_MateMiniGame", "pinata_mateminigame"},  // 37
  {"Pinata_SlotMachine", "pinata_slotmachine"},  // 38
  {"Pinata_Stores", "pinata_stores"},  // 39
  {"Pinata_Builder", "pinata_builder"},  // 40
  {"Pinata_StarMenu", "pinata_starmenu"},  // 41
  {"Pinata_History", "pinata_history"},  // 42
  {"Pinata_Journal_Contents", "pinata_journal_contents"},  // 43
  {"Pinata_Journal_Entry", "pinata_journal_entry"},  // 44
  {"Pinata_Journal_Entry2", "pinata_journal_entry2"},  // 45
  {"Pinata_Journal_HowTo", "pinata_journal_howto"},  // 46
  {"Pinata_Journal_PlayerStatus", "pinata_journal_playerstatus"},  // 47
  {"Pinata_Journal_VillageGossip", "pinata_journal_villagegossip"},  // 48
  {"Pinata_Journal_PlayerLog", "pinata_journal_playerlog"},  // 49
  {"Pinata_Journal_Space", "pinata_journal_space"},  // 50
  {"Pinata_Journal_Border", "pinata_journal_border"},  // 51
  {"Pinata_Journal_MVP", "pinata_journal_mvp"},  // 52
  {"Pinata_Journal_Residents", "pinata_journal_residents"},  // 53
  {"Pinata_Journal_Story_Menu", "pinata_journal_story_menu"},  // 54
  {"Pinata_Journal_Story", "pinata_journal_story"},  // 55
  {"Pinata_Journal_Navigation", "pinata_journal_navigation"},  // 56
  {"Pinata_Journal_ComputerRecords", "pinata_journal_computerrecords"},  // 57
  {"Pinata_Journal_Awards_Animal", "pinata_journal_awards_animal"},  // 58
  {"Pinata_Journal_Awards_Plant", "pinata_journal_awards_plant"},  // 59
  {"Pinata_Journal_Awards_Tool", "pinata_journal_awards_tool"},  // 60
  {"Pinata_Journal_LeaderBoard_Menu", "pinata_journal_leaderboard_menu"},  // 61
  {"Pinata_Journal_LeaderBoard_Display3", "pinata_journal_leaderboard_display3"},  // 62
  {"Pinata_Journal_LeaderBoard_Display4", "pinata_journal_leaderboard_display4"},  // 63
  {"Pinata_Crate", "pinata_crate"},  // 64
  {"Pinata_SpeechBubble", "pinata_speechbubble"},  // 65
  {"Pinata_SpeechBubbleSmall", "pinata_speechbubblesmall"},  // 66
  {"Pinata_StartMenu", "pinata_startmenu"},  // 67
  {"Pinata_NewFrontend", "pinata_newfrontend"},  // 68
  {"Pinata_Pip", "pinata_pip"},  // 69
  {"Pinata_Competition", "pinata_competition"},  // 70
  {"Pinata_House", "pinata_house"},  // 71
  {"Pinata_EndCredits", "pinata_endcredits"},  // 72
  {"Pinata_Ingame", "pinata_ingame"},  // 73
  {"Pinata_Alerts_Bar", "pinata_alerts_bar"},  // 74
  {"Pinata_Alerts_SubjectLine", "pinata_alerts_subjectline"},  // 75
  {"Pinata_Alerts_FirstSighting", "pinata_alerts_firstsighting"},  // 76
  {"Pinata_Alerts_Fight", "pinata_alerts_fight"},  // 77
  {"Pinata_Alerts_Award", "pinata_alerts_award"},  // 78
  {"Pinata_Alerts_Mail", "pinata_alerts_mail"},  // 79
  {"Pinata_Alerts_Mate", "pinata_alerts_mate"},  // 80
  {"Pinata_Alerts_Character", "pinata_alerts_character"},  // 81
  {"Pinata_Alerts_NewResident", "pinata_alerts_newresident"},  // 82
  {"Pinata_Cheque", "pinata_cheque"},  // 83
  {"Pinata_Credits", "pinata_credits"},  // 84
  {"Pinata_ButtonMenu", "pinata_buttonmenu"},  // 85
  {"Pinata_ExperienceBar", "pinata_experiencebar"},  // 86
  {"Pinata_Time", "pinata_time"},  // 87
  {"Pinata_Totem", "pinata_totem"},  // 88
  {"Pinata_Loading", "pinata_loading"},  // 89
  {"Pinata_Achievements", "pinata_achievements"},  // 90
  {"Pinata_Saving", "pinata_saving"},  // 91
  {"Pinata_ProjectMenu", "pinata_projectmenu"},  // 92
  {"Pinata_Options", "pinata_options"},  // 93
  {"Pinata_NoController", "pinata_nocontroller"},  // 94
  {"Pinata_Bag", "pinata_bag"},  // 95
  {"Pinata_ShopRequirements", "pinata_shoprequirements"},  // 96
  {"Pinata_PartyMap", "pinata_partymap"},  // 97
  {"Pinata_SubGarden_Main", "pinata_subgarden_main"},  // 98
  {"Pinata_SubGarden_Arctic", "pinata_subgarden_arctic"},  // 99
  {"Pinata_SubGarden_Desert", "pinata_subgarden_desert"},  // 100
  {"Pinata_Store", "pinata_store"},  // 101
  {"Pinata_ScrollyList", "pinata_scrollylist"},  // 102
  {"Pinata_CookieCutter", "pinata_cookiecutter"},  // 103
  {"Pinata_CompetitionLobby", "pinata_competitionlobby"},  // 104
  {"Pinata_Competition_Show", "pinata_competitionshow"},  // 105
  {"Pinata_BouncerBoard", "pinata_bouncerboard"},  // 106
  {"Pinata_HarvestMenu", "pinata_harvestmenu"},  // 107
  {"Pinata_MateMiniGameResults", "pinata_mateminigameresults"},  // 108
  {"Pinata_Camera_Reticule", "pinata_camera_reticule"},  // 109
  {"Pinata_Avatar_Finder", "pinata_avatar_finder"},  // 110
  {"Pinata_Journal_PlayerPhotos", "pinata_journal_playerphotos"},  // 111
  {"Pinata_Vision", "pinata_vision"},  // 112
  {"Pinata_Photos_Slideshow", "pinata_photos_slideshow"},  // 113
  {"Pinata_Journal_UnlockedImages", "pinata_journal_unlockedimages"},  // 114
  {"Pinata_GuideText", "pinata_guidetext"},  // 115
  {"Pinata_SplashScreen", "pinata_splashscreen"},  // 116
  {"Pinata_Photos_Visioncard", "pinata_photos_visioncard"},  // 117
  {"Pinata_CreditsBorder", "pinata_creditsborder"},  // 118
  {"Pinata_Live_DataTransfer", "pinata_livedatatransfer"},  // 119
  {"Pinata_Live_DataTransferLong", "pinata_livedatatransferlong"},  // 120
  {"Pinata_BootBorder", "pinata_bootborder"},  // 121
  {"Pinata_Photos_UploadVisionCardMenu", "pinata_photos_uploadvisioncardmenu"},  // 122
  {"Pinata_Photos_ViewPhoto", "pinata_photos_viewphoto"},  // 123
  {"ProjectMenu", "common_projectmenu"},  // 124
  {"Shared", "common_shared"},  // 125
  {"Skins", "common_skins"},  // 126
};

// kind, package, name, +0x108, common, face, notify
const uiXuiFontDesc_s kXuiSkinAndFontDescs[1 + kXuiFontCount] = {
  {2, 19, "generated", 0, 0, "", 1},
  {3, 0, "english", 0, 0, "Pinata English", 0x3D75C28Fu},
  {3, 1, "englishus", 0, 0, "Pinata English US", 0x3D75C28Fu},
  {3, 2, "french", 0, 0, "Pinata French", 0x3D75C28Fu},
  {3, 3, "german", 0, 0, "Pinata German", 0x3D75C28Fu},
  {3, 4, "spanish", 0, 0, "Pinata Spanish", 0x3D75C28Fu},
  {3, 5, "latamspanish", 0, 0, "Pinata Latam Spanish", 0x3D75C28Fu},
  {3, 6, "italian", 0, 0, "Pinata Italian", 0x3D75C28Fu},
  {3, 7, "portuguese", 0, 0, "Pinata Portuguese", 0x3D75C28Fu},
  {3, 8, "korean", 0, 0, "Pinata Korean", 0x3D75C28Fu},
  {3, 9, "tradchinese", 0, 0, "Pinata Trad Chinese", 0x3D75C28Fu},
  {3, 10, "simpchinese", 0, 0, "Pinata Simp Chinese", 0x3D75C28Fu},
  {3, 11, "japanese", 0, 0, "Pinata Japanese", 0x3D75C28Fu},
  {3, 12, "swedish", 0, 0, "Pinata Swedish", 0x3D75C28Fu},
  {3, 13, "norwegian", 0, 0, "Pinata Norwegian", 0x3D75C28Fu},
  {3, 14, "dutch", 0, 0, "Pinata Dutch", 0x3D75C28Fu},
  {3, 15, "polish", 0, 0, "Pinata Polish", 0x3D75C28Fu},
  {3, 16, "czech", 0, 0, "Pinata czech", 0x3D75C28Fu},
  {3, 17, "slovak", 0, 0, "Pinata Slovak", 0x3D75C28Fu},
  {3, 18, "hungarian", 0, 0, "Pinata Hungarian", 0x3D75C28Fu},
  {3, 125, "arial", 0, 1, "Common Arial", 0},
};
// The action sets a pinata scene takes its actions from (0x82BA1568), by set; 0 is the scene's own.
const char* const kXuiActionSetNames[kXuiActionSetCount] = {
  "Null",  // 0
  "ingame_shop_greeting",  // 1
  "ingame_shop_showclasses",  // 2
  "ingame_shop_showitems",  // 3
  "ingame_shop_placeitem",  // 4
  "ingame_shop_checkoutempty",  // 5
  "ingame_shop_checkoutbuying",  // 6
  "ingame_shop_checkoutselling",  // 7
  "ingame_shop_sellitems",  // 8
  "ingame_shop_leavingstore",  // 9
  "ingame_pip",  // 10
  "ingame_pip_choice",  // 11
  "ingame_pip_money",  // 12
  "ingame_pip_skip",  // 13
  "ingame_pip_skip_a",  // 14
  "ingame_pip_close_a",  // 15
  "ingame_pip_skip_enclink",  // 16
  "ingame_pip_close_enclink",  // 17
  "ingame_pip_provide_permissions",  // 18
  "ingame_pip_computerrecordslink",  // 19
  "ingame_avatar_info",  // 20
  "ingame_avatar_info_animalbasicinfo",  // 21
  "ingame_avatar_info_animaltag",  // 22
  "ingame_avatar_info_helperbasicinfo",  // 23
  "ingame_starmenu_frontend",  // 24
  "ingame_competitionlobby_confirmquit",  // 25
  "ingame_partymap_requirements",  // 26
  "ingame_partymap_worldchallenge",  // 27
  "ingame_totemcursor_turnon",  // 28
  "ingame_totemcursor_turnoff",  // 29
  "ingame_journal_playerphotos_viewphoto",  // 30
  "ingame_journal_unlockedimages_viewimage",  // 31
  "MAX",  // 32
};

}  // namespace detip::native::ui
