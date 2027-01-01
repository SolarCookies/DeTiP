#pragma once

// settings, native only: the program's own settings, the PC settings a PC has and the console never had (stage 1
// game_ui/pc_settings.cpp held them in the old game's config file): the window, v-sync and the frame rate display, the
// master volume and muting, the keyboard and mouse bindings and the mouse look (docs/native_settings.md).
//
// They are kept in settings.ini beside the executable (platform::ExecutableFolder), read as the program
// starts (settingsLoad), and written again when the PC settings screen closes after a change (settingsSave). A command
// line option names a setting's value for that run only (settingsOverride): it is used, and never written, until the
// setting is changed on the screen.
//
// A setting is named "<section>.<key>", its section and key in the file, and holds its value as text, as the file
// does. A change made on the screen (settingsSet) is applied at once: the window, v-sync, the frame rate display, the
// master volume and the bindings are handed to what they set, and the mouse look is read by the camera every frame
// (settingsMouseLook).
//
// The game's own options (its TV type, brightness and contrast, its volumes, its control style and camera look) are not
// here: the game saves them with the profile (settings_game_options.h).
//
// The game thread only.

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace detip::native::settings {

// The names of the settings the program reads.
inline constexpr std::string_view kWindowSize = "video.window_size";
inline constexpr std::string_view kFullscreen = "video.fullscreen";
inline constexpr std::string_view kVsync = "video.vsync";
// The Frame Rate Limit, on the Display page: the most frames a second a window on screen shows, "unlimited" (the
// default) or a number of the screen's choices. Applied at once. A run's own, as v-sync is: a replay keeps its own value.
inline constexpr std::string_view kFrameLimit = "video.frame_limit";
inline constexpr std::string_view kShowFps = "video.show_fps";
// Resolution, Aspect Ratio and Aspect Letterbox (game/render/render_size.h), on the Display page under Fullscreen.
// Resolution ("auto", the default, or "<width>x<height>") is the size the game's frame is drawn at, scaled to the window;
// Auto draws at the window's own size. Aspect Ratio ("auto", the default, "4:3", "16:10", "16:9", "21:9" or "32:9") is
// the picture's shape, which the camera and the UI frame; Auto takes the Resolution's, or the window's. Aspect Letterbox
// (on, the default) shows a picture of another shape than the window at its own shape with black bars; off stretches it
// over the window. Applied at the next frame. A replay takes its recording's, as the camera frames what they set.
inline constexpr std::string_view kResolution = "video.resolution";
inline constexpr std::string_view kAspectRatio = "video.aspect_ratio";
inline constexpr std::string_view kAspectLetterbox = "video.aspect_letterbox";
// Whether the start shows the compatibility renderer's warning (OpenGL, docs/native_rhi.md 7) in a box; its "Don't Show
// Again" button turns it off. Only in the file, not on the PC settings screen; the warning is logged either way.
inline constexpr std::string_view kRendererWarning = "video.renderer_warning";
// Whether the launcher has offered this machine's graphics presets (settings_devices.h), which it does by itself once. Only in
// the file, not on the PC settings screen.
inline constexpr std::string_view kPresetsOffered = "video.presets_offered";
// Whether the player was asked to allow the shared storage for the saves and did not (app/launcher/launcher_saves.h). Only on
// Android, and only in the file.
inline constexpr std::string_view kSavesAsked = "game.saves_asked";
// Show Launcher (app/launcher), on the Display page: on (the default on a PC), the program starts with the launcher's window,
// from which the player starts the game. It shows whatever this says while the game's files are not installed.
inline constexpr std::string_view kLauncher = "video.launcher";
inline constexpr std::string_view kMasterVolume = "audio.master_volume";
inline constexpr std::string_view kMute = "audio.mute";
inline constexpr std::string_view kMuteInBackground = "audio.mute_in_background";
inline constexpr std::string_view kMouseSpeedAcross = "controls.mouse_speed_across";
inline constexpr std::string_view kMouseSpeedUpDown = "controls.mouse_speed_up_down";
inline constexpr std::string_view kInvertMouseAcross = "controls.invert_mouse_across";
inline constexpr std::string_view kInvertMouseUpDown = "controls.invert_mouse_up_down";
inline constexpr std::string_view kWheelZoomSpeed = "controls.wheel_zoom_speed";
// Rumble, on the Controls page: off (the default) keeps the controllers' motors still whatever the game sets. Applied
// at once. The game's own rumble state is not touched, so replays do not depend on it.
inline constexpr std::string_view kRumble = "controls.rumble";
// The player's cursor colours (game/cursor/cursor_colours.h), set on the Cursor page: the mode ("game", "basic" or
// "advanced"), Basic's three colours and Advanced's 32 ("RRGGBB,..."; empty for the game's).
inline constexpr std::string_view kCursorColourMode = "cursor.colour_mode";
inline constexpr std::string_view kCursorColoursBasic = "cursor.colours_basic";
inline constexpr std::string_view kCursorColoursAdvanced = "cursor.colours_advanced";
// A pad control's keyboard and mouse binding is "keys.<control>", the control's binding name (a, left_shoulder,
// lstick_up and the rest, platform_input_bindings.h), its value the binding's text ("W,Shift+W").
inline constexpr std::string_view kKeysSection = "keys";
// Visit Requirements Outside, on the Gameplay page: on, the info card (Y) of a wild pinata that stands outside the garden
// lists what it takes to visit; off (the default, the original) it lists what it takes to become a resident wherever the
// pinata stands. Read as the card shows.
inline constexpr std::string_view kVisitRequirements = "gameplay.visit_requirements";
// 10x Dig Area, on the Gameplay page: on, the corners the shovel places may enclose ten times the ground the original
// allows (entity_avatar_pinata_spade_support.h AreaScale); off, the default, the original's. Read as the area is measured.
inline constexpr std::string_view kLargeDigArea = "gameplay.large_dig_area";
// More Bags, on the Gameplay page: on, the tool ring's Seed Bag leaf opens a ring of bags (seeds, candy, fertiliser and
// produce; docs/native_bags.md); off, the default, it takes out the seed bag as the original's. Read as the ring is built
// and as its leaf is pressed.
inline constexpr std::string_view kMoreBags = "gameplay.more_bags";
// The cheats: every setting in the "cheats" section is a switch on the Cheats page, in the order MakeSettings adds them.
inline constexpr std::string_view kCheatsSection = "cheats";
inline constexpr std::string_view kSkipStoryIntro = "cheats.skip_story_intro";
// The garden budget (game/budget, docs/native_budget.md 4.5.1): the type a new garden takes ("auto", "original", "large",
// "huge" or "unlimited"), and for "auto" the type this PC's hardware gives, worked out at each start (run only: never in
// the file; a recording keeps it with its other settings, so a replay takes the recording's, not its own PC's).
inline constexpr std::string_view kBudgetDefaultType = "budget.default_type";
inline constexpr std::string_view kBudgetDefaultTypeResolved = "budget.default_type_resolved";

// Streamed Assets (docs/native_assets.md 5), on the Performance page: off (the default on desktops) keeps the game's
// assets in memory after it lets them go, on frees them as the original did. A run's own, as the window's settings are:
// a replay keeps its own value, not its recording's (game/replay), as nothing the game sees depends on it.
inline constexpr std::string_view kAssetsSection = "assets";
inline constexpr std::string_view kStreamedAssets = "assets.streamed_assets";

// The graphics options (game/render/render_device.h), on the Performance page, each on by default: off leaves out work a
// slower PC may not keep up with. Fur Physics (the fur's physics on GPU compute; greyed where the device has no compute,
// the OpenGL 3.3 tier, whose fur never has it), Membrane Motion (the cloth, hats and water the membranes move) and Screen
// Effects (the screen blur and the heat haze, ripple and splash distortions). Applied at once. A run's own, as the
// window's settings are: a replay keeps its own values, as nothing the game sees depends on them.
inline constexpr std::string_view kGraphicsSection = "graphics";
inline constexpr std::string_view kFurPhysics = "graphics.fur_physics";
inline constexpr std::string_view kMembraneMotion = "graphics.membrane_motion";
inline constexpr std::string_view kScreenEffects = "graphics.screen_effects";
// The Renderer (docs/native_deferred.md 4.1), on the Performance page: "forward" (the default, the game's own way) or
// "deferred", the opaque pass through a G-buffer and a lighting pass. Applied at once. Greyed on the OpenGL tiers. A
// run's own, as the other graphics options are.
inline constexpr std::string_view kRenderer = "graphics.renderer";
// Deferred Pass (docs/native_deferred.md 11.19), under the Renderer: what the screen shows of the deferred renderer,
// "final" (the default, the game's picture), "debug" (every pass at once round the picture) or one pass over the whole
// screen (render/deferred/deferred_pass_view.h kPassViews' names). Greyed unless the Renderer is Deferred.
inline constexpr std::string_view kDeferredPass = "graphics.deferred_pass";
// Ray Tracing (docs/native_sdl_raytracing.md), on the Performance page under the Renderer: off by default. On, the device
// is asked for ray queries as the program starts (on Vulkan that raises it to Vulkan 1.2, so turning it on holds from
// the next start) and the deferred renderer builds the scene's acceleration structures for the ray traced options.
// Greyed unless the Renderer is Deferred, and where the graphics card has no ray tracing in hardware. A run's own.
inline constexpr std::string_view kRayTracing = "graphics.ray_tracing";
// The ray traced lighting (docs/native_sdl_raytracing.md 12), under Ray Tracing, off by default and greyed unless it is
// on: Ray Traced Shadows ("off", "sharp", "soft", "wide": the lights' size) stand in for the shadow maps and give the
// improved lighting's point lights shadows; Ray Traced Occlusion ("off", "soft", "normal", "bright") stands in for Soft
// Occlusion. Applied at once, a run's own as the other graphics settings.
inline constexpr std::string_view kRayShadows = "graphics.ray_shadows";
inline constexpr std::string_view kRayOcclusion = "graphics.ray_occlusion";
// Ray Traced Bounce (docs/native_sdl_raytracing.md 13), under them ("off", "soft", "normal", "bright"): the light that
// bounces off what the sun and the rooms' lights light, and the glowing things' light, through a grid of traced probes,
// so a glowing pinata or a lantern lights only what it can see. It takes over the night's glow pools of the glowing
// things it lights.
inline constexpr std::string_view kRayBounce = "graphics.ray_bounce";
// Ray Traced Reflections (docs/native_sdl_raytracing.md 16), under them ("off", "water", "all"): the water's reflection
// traced instead of found on the screen, and with "all" every shiny surface's reflection traced instead of read from
// the game's environment cube.
inline constexpr std::string_view kRayReflections = "graphics.ray_reflections";
// Ray Traced Lights (docs/native_sdl_raytracing.md 17), under them ("off", "soft", "normal", "bright"): the improved
// lighting's lights at night, the lamps and the glowing things, traced at each pixel with their shadows and the shape of
// what glows, in the place of their pools, at a strength against them.
inline constexpr std::string_view kRayLights = "graphics.ray_lights";
// The quality options (render/render_quality.h), on the Graphics page, each defaulting to the original's picture:
// Grass Layers (12 to 0), Shadow Resolution ("4x", "2x", "1x", "0.5x", "off"), Fur Layers (16 to 0, 0 the base alone),
// LOD Distance and Fur LOD Distance ("4", "2", "1", "0.5", "off": how far detail holds against the original, off for
// always the most detailed), Bloom, Depth of Field and Anti-aliasing ("off" or "smaa"). Applied at once, a run's own as
// the other graphics options are.
inline constexpr std::string_view kGrassLayers = "graphics.grass_layers";
inline constexpr std::string_view kShadowResolution = "graphics.shadow_resolution";
inline constexpr std::string_view kFurLayers = "graphics.fur_layers";
inline constexpr std::string_view kLodDistance = "graphics.lod_distance";
inline constexpr std::string_view kFurLodDistance = "graphics.fur_lod_distance";
// Fur Style ("translucent", the original, or "masked"): the fur's shells blended over what is behind them, or each texel
// drawn fully opaque or not at all by its alpha (render_quality.h FurStyle). Applied at once, a run's own.
inline constexpr std::string_view kFurStyle = "graphics.fur_style";
// Pattern Detail ("1024", "2048", the default, or "4096"): the widest a mod's pinata pattern is drawn at (render_quality.h
// PatternSize). Applied at once, a run's own; the patterns are read again on a worker and change as each is there.
inline constexpr std::string_view kPatternDetail = "graphics.pattern_detail";
inline constexpr std::string_view kBloom = "graphics.bloom";
inline constexpr std::string_view kDepthOfField = "graphics.depth_of_field";
inline constexpr std::string_view kAntiAliasing = "graphics.anti_aliasing";
// The deferred renderer's improved lighting (docs/native_deferred.md 11.8), at the top of the Graphics page and shown
// only while the Renderer is Deferred: Improved Lighting (off by default) switches it on, and Garden Lights and Emissive
// Lights ("off", "soft", "normal", "bright"; their defaults the house style) are then lit at their strengths. Applied
// at once, a run's own as the other graphics options are.
inline constexpr std::string_view kImprovedLighting = "graphics.improved_lighting";
inline constexpr std::string_view kGardenLights = "graphics.garden_lights";
inline constexpr std::string_view kEmissiveLights = "graphics.emissive_lights";
// Moonlit Nights ("off", "soft", "normal", "dark"; "normal" the house style): the night lit by a cool moon, darker
// than the game's grey tinted night, its lights and glowing things in their own colours (docs/native_deferred.md 11.10).
inline constexpr std::string_view kMoonlitNights = "graphics.moonlit_nights";
// Cursor Light (on, the default, or off; shown under Improved Lighting): off leaves out the cursor's white pool of light
// and keeps its wedges' coloured lights (render/render_quality.h CursorLight, docs/native_deferred.md 11.18).
inline constexpr std::string_view kCursorLight = "graphics.cursor_light";
// Cursor Colour Glow (on, the default, or off; shown under Cursor Light): the glow the cursor's wedges cast on the ground
// in their colours (render/render_quality.h CursorColourGlow, docs/native_deferred.md 11.24).
inline constexpr std::string_view kCursorColourGlow = "graphics.cursor_colour_glow";
// The improved lighting's softer looks (render/render_quality.h), each off by default, shown under Improved Lighting.
inline constexpr std::string_view kSoftShadows = "graphics.soft_shadows";
inline constexpr std::string_view kSoftOcclusion = "graphics.soft_occlusion";
inline constexpr std::string_view kPaperLight = "graphics.paper_light";
inline constexpr std::string_view kSkyAndFog = "graphics.sky_and_fog";
inline constexpr std::string_view kSoftBloom = "graphics.soft_bloom";

// Xbox Live (docs/native_guide.md), on the Online page: "off" (the default) keeps the player signed in locally, as a
// console without Live; "mock" signs the player in to Live through RexLiveless's mock backend (canned friends, nothing
// leaves the PC), so the game takes its Live paths, such as the friends list a crate is sent from; "server" signs the
// player in to a RexLiveless server (kLiveServer), with their real friends. Read at the start only: a change on the
// screen holds from the next start. The value this run took is kLiveThisRun (run only, fixed by settingsResolveLive
// before a recording keeps the settings), so a replay signs in as its recording did, even one whose player changed the
// setting partway (a recording made before the setting takes "off", as it played). A replay of a run signed in to a
// server signs in to it again, and plays as recorded only as far as the server answers as it did.
inline constexpr std::string_view kLive = "online.live";
inline constexpr std::string_view kLiveThisRun = "online.live_this_run";
// The RexLiveless server "server" signs in to, "http(s)://host:port"; empty for the RexLiveless server
// (rexliveless.xyz). Set in settings.ini (or on the command line).
inline constexpr std::string_view kLiveServer = "online.server";

// System Link (docs/native_online.md), on the Online page: on (the default), the network is up for System Link play
// without a Live account, on this PC, the same router or a VPN's virtual LAN; off reports no cable, as a console
// without a network. Read at the start only. The player's System Link XUID this run is kSystemLinkThisRun (run only,
// worked out by settingsResolveLive before a recording keeps the settings: 16 hex digits, empty when off), so a replay
// plays with its recording's network and XUID on any PC. A recording made before the setting takes it empty: no cable,
// as it played.
inline constexpr std::string_view kSystemLink = "online.system_link";
inline constexpr std::string_view kSystemLinkThisRun = "online.system_link_this_run";

// The navigation debug view (game/debug/debug_nav.h), a test option; --nav-debug on|off sets it for a run.
inline constexpr std::string_view kNavDebug = "cheats.nav_debug";

enum class SettingKind : uint8_t {
  kBool,     // "true" or "false"
  kNumber,   // a number in [min, max]
  kChoice,   // one of `choices` (or, for the window size, any "<width>x<height>")
  kBinding,  // a binding's text
  kText,     // a text `accepts` takes, shown by a page of its own (the cursor's colours)
};

struct SettingChoice {
  std::string value;
  std::string label;
};

struct Setting {
  std::string name;
  std::string label;  // as the PC settings screen shows it
  std::string help;   // the screen's help strip while it is focused
  SettingKind kind = SettingKind::kBool;
  std::string defaultText;
  std::vector<SettingChoice> choices;  // kChoice: the values, in the order left and right step through them
  double min = 0.0;                    // kNumber: its range and how far a step moves it
  double max = 0.0;
  double step = 0.0;
  bool percent = false;  // kNumber: a share of 1 shown as a percentage
  bool (*accepts)(std::string_view text) = nullptr;  // kText: whether it can take a text
  std::string text;      // its value as the file has it (the default until the file or a change sets it)
  std::optional<std::string> override;  // the command line's value for this run
  bool runOnly = false;  // worked out by the program for each run (settingsOverride): never read from or written to the file
  // Whether it can be changed on this PC now; null for always. False with *why set when why is given (shown first in its
  // help, as the game's options show "In a garden only."): the row is greyed, and a bool counts as off (settingsBool)
  // while it keeps its value.
  bool (*available)(std::string* why) = nullptr;

  const std::string& Value() const { return override ? *override : text; }
};

// What the camera's mouse look reads every frame (game/cursor/cursor_camera_mouse.cpp), kept up to date with the
// settings: degrees a mouse count turns the view across and up and down, whether each is inverted, and how far a wheel
// notch moves the camera's height.
struct MouseLook {
  float yawDegreesPerCount = 0.0f;
  float pitchDegreesPerCount = 0.0f;
  bool invertYaw = false;
  bool invertPitch = false;
  float heightPerNotch = 0.0f;
};

// Reads <folder>/settings.ini, its values over the defaults; the file is written there again by settingsSave. A missing
// file leaves the defaults. A line naming no setting, or holding a value the setting cannot take, is logged and passed
// over.
void settingsLoad(const std::filesystem::path& folder);

// The folder settingsLoad read settings.ini from (beside the executable unless --settings gave another); the program's
// other files of the player's own PC are kept beside it (the renderer's pipeline list). Empty before settingsLoad.
std::filesystem::path settingsFolder();

// Writes every setting (the defaults too, so the file lists what there is) to the file settingsLoad read. Values the
// command line gave are not written: the file's own are. False (logged) when the file cannot be written.
bool settingsSave();

// A value for this run only, from the command line. False (logged) when the setting has no such value.
bool settingsOverride(std::string_view name, std::string_view text);

// Every setting, in the screen's and the file's order.
std::vector<Setting>& settingsAll();
Setting* settingsFind(std::string_view name);
// A setting's value now (the command line's, else the file's or the default); empty for an unknown name.
const std::string& settingsText(std::string_view name);
// A bool setting's value; false for a greyed one (Setting::available).
bool settingsBool(std::string_view name);
double settingsNumber(std::string_view name);
// A "<width>x<height>" text as a size; false when it is not one.
bool settingsParseSize(std::string_view text, uint32_t* width, uint32_t* height);
// The Frame Rate Limit as frames a second, 0 for none.
uint32_t settingsFrameLimit();

// A new value from the screen: checked, kept (the command line's value for it let go), applied, and marked to be saved.
// False when the setting has no such value or already holds it.
bool settingsSet(std::string_view name, std::string_view text);
// Whether a change waits to be saved.
bool settingsUnsaved();

// The Live service this run signs in with (kLiveThisRun) taken from kLive, and the System Link XUID (kSystemLinkThisRun)
// from kSystemLink, before the recording or the replay starts; a replay leaves both to its recording's.
void settingsResolveLive(bool replaying);

// The settings the platform takes at the start (the master volume and the bindings) given to it. The window, v-sync and
// the frame rate display go into the render device's options instead (main.cpp), before the device is made.
void settingsApplyAtStart();

// Once a frame, on the game thread: the master volume follows the window's focus when muted in the background.
void settingsFrame();

// The graphics options handed to the renderer again with the option `name` drawn at `text` in place of its setting's
// value, for the PC settings' comparison (settings_preview.h); an empty name hands them over as set. The setting, the
// file and a recording keep the setting's own value, and only what is drawn changes (no graphics option reaches the
// simulation). On the thread that draws the PC settings.
void settingsApplyGraphicsPreview(std::string_view name, std::string_view text);

const MouseLook& settingsMouseLook();

// The cheat Skip Story Intro (kSkipStoryIntro): the new garden's story intro movie (aid_movie_pinata_intro_storyintro)
// may be skipped even in a profile's first garden, where the game only lets it be skipped from the second garden a
// profile makes. Off by default. Read by the movie's skip rule (the tutorial code owns it).
bool settingsStoryIntroAlwaysSkippable();

}  // namespace detip::native::settings
