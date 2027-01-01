// settings, native only: the program's own settings and their file (settings.h).

#include "game/settings/settings.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <format>
#include <fstream>
#include <system_error>

#include "assets/assets.h"
#include "core/number_text.h"
#include "game/cheats/cheats.h"
#include "game/loc/loc_detip.h"
#include "game/cursor/cursor_colours.h"
#include "game/render/render_device.h"
#include "game/render/render_hud.h"
#include "game/render/render_size.h"
#include "game/replay/replay.h"
#include "game/settings/settings_defaults.h"
#include "game/settings/settings_devices.h"
#include "platform/platform.h"
#include "platform/platform_audio.h"
#include "platform/platform_input_bindings.h"
#include "platform/platform_log.h"
#include "platform/platform_online.h"
#include "platform/platform_window.h"
#include "render/deferred/deferred_pass_view.h"
#include "render/render_quality.h"

namespace detip::native::settings {

namespace {

namespace input = platform::input;

constexpr std::string_view kFileName = "settings.ini";

// The mouse look's defaults: stage 1's (tip.input in CursorHooks.cpp) as game/cursor/cursor_camera_mouse.cpp had them,
// the pitch inverted and the wheel's height tuned there since.
constexpr double kDefaultYawDegreesPerCount = 0.05;
constexpr double kDefaultPitchDegreesPerCount = 0.05;
constexpr bool kDefaultInvertYaw = false;
constexpr bool kDefaultInvertPitch = true;
constexpr double kDefaultHeightPerNotch = 45.0;

// The window sizes the screen steps through; the file or the command line may give any other.
constexpr std::string_view kWindowSizes[] = {"1280x720", "1600x900", "1920x1080", "2560x1080", "2560x1440", "3440x1440", "3840x2160"};
// The resolutions the screen steps through after Auto; the file or the command line may give any other.
constexpr std::string_view kResolutions[] = {"1280x720", "1600x900", "1920x1080", "2560x1080", "2560x1440", "3440x1440", "3840x1600", "3840x2160", "5120x1440"};
// The same on a phone, as lines in its screen's own shape ("540p"), which the file or the command line may give anywhere.
constexpr std::string_view kResolutionLines[] = {"360p", "432p", "540p", "720p", "900p", "1080p"};
// The aspect ratios the screen steps through after Auto, as "<width>:<height>".
constexpr std::string_view kAspectRatios[] = {"4:3", "16:10", "16:9", "21:9", "32:9"};

// A pad control's label on the Keys page.
constexpr std::string_view kControlLabels[input::kPadControlCount] = {
    "A Button", "B Button", "X Button", "Y Button",
    "Left Bumper", "Right Bumper", "Left Trigger", "Right Trigger",
    "Back", "Start", "Left Stick Press", "Right Stick Press",
    "D-Pad Up", "D-Pad Down", "D-Pad Left", "D-Pad Right",
    "Left Stick Up", "Left Stick Down", "Left Stick Left", "Left Stick Right",
    "Right Stick Up", "Right Stick Down", "Right Stick Left", "Right Stick Right",
};

struct Store {
  std::vector<Setting> settings;
  std::filesystem::path file;
  bool unsaved = false;
  MouseLook mouse;
};

std::string BoolText(bool value) {
  return value ? "true" : "false";
}

// A number as a setting's text: to four places without trailing zeros.
std::string NumberText(double value) {
  std::string text = std::format("{:.4f}", value);
  while (text.back() == '0') {
    text.pop_back();
  }
  if (text.back() == '.') {
    text.pop_back();
  }
  return text;
}

bool ParseNumber(std::string_view text, double* value) {
  const auto [end, error] = NumberFromChars(text.data(), text.data() + text.size(), *value);
  return error == std::errc() && end == text.data() + text.size() && std::isfinite(*value);
}

Setting Bool(std::string_view name, std::string_view label, std::string_view help, bool value) {
  Setting setting;
  setting.name = name;
  setting.label = label;
  setting.help = help;
  setting.kind = SettingKind::kBool;
  setting.defaultText = BoolText(value);
  return setting;
}

Setting Number(std::string_view name, std::string_view label, std::string_view help, double value, double min, double max, double step, bool percent = false) {
  Setting setting;
  setting.name = name;
  setting.label = label;
  setting.help = help;
  setting.kind = SettingKind::kNumber;
  setting.defaultText = NumberText(value);
  setting.min = min;
  setting.max = max;
  setting.step = step;
  setting.percent = percent;
  return setting;
}

Setting Choice(std::string_view name, std::string_view label, std::string_view help, std::vector<SettingChoice> choices, std::string_view value) {
  Setting setting;
  setting.name = name;
  setting.label = label;
  setting.help = help;
  setting.kind = SettingKind::kChoice;
  setting.choices = std::move(choices);
  setting.defaultText = value;
  return setting;
}

Setting Text(std::string_view name, std::string_view label, std::string_view help, bool (*accepts)(std::string_view text)) {
  Setting setting;
  setting.name = name;
  setting.label = label;
  setting.help = help;
  setting.kind = SettingKind::kText;
  setting.accepts = accepts;
  return setting;
}

// The Xbox Live server: empty, or an http:// or https:// address.
bool AcceptsServer(std::string_view text) {
  return text.empty() || text.starts_with("http://") || text.starts_with("https://");
}

// A System Link XUID: empty (off), or 16 hex digits.
bool AcceptsXuid(std::string_view text) {
  return text.empty() || (text.size() == 16 && text.find_first_not_of("0123456789ABCDEFabcdef") == std::string_view::npos);
}

uint64_t XuidOf(std::string_view text) {
  uint64_t xuid = 0;
  std::from_chars(text.data(), text.data() + text.size(), xuid, 16);
  return xuid;
}

platform::online::LiveService LiveServiceOf(std::string_view value) {
  if (value == "mock") {
    return platform::online::LiveService::kMock;
  }
  if (value == "server") {
    return platform::online::LiveService::kServer;
  }
  return platform::online::LiveService::kNone;
}

// Fur Physics needs a device that runs compute work (the OpenGL 3.3 tier has none).
// The window's size counts only out of fullscreen.
bool WindowSizeAvailable(std::string* why) {
  if (!settingsBool(kFullscreen)) {
    return true;
  }
  if (why != nullptr) {
    *why = "Not while Fullscreen. Resolution sets the size the game draws at.";
  }
  return false;
}

// "<width>x<height>" as the screen shows it, "<width> x <height>".
std::string SizeLabel(std::string_view size) {
  const size_t x = size.find('x');
  return std::format("{} x {}", size.substr(0, x), size.substr(x + 1));
}

// A resolution given in lines, "<lines>p"; 0 for another text.
uint32_t LinesOf(std::string_view text) {
  uint32_t lines = 0;
  const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), lines);
  const bool isLines = error == std::errc() && end + 1 == text.data() + text.size() && *end == 'p';
  return isLines && lines >= 120 && lines <= 4320 ? lines : 0;
}

// An aspect ratio's text, "<width>:<height>", as width over height; 0 for "auto" or a text it does not read as.
float AspectOf(std::string_view text) {
  const size_t colon = text.find(':');
  double width = 0.0, height = 0.0;
  if (colon == std::string_view::npos || !ParseNumber(text.substr(0, colon), &width) || !ParseNumber(text.substr(colon + 1), &height) || width <= 0.0 || height <= 0.0) {
    return 0.0f;
  }
  return float(width / height);
}

bool FurPhysicsAvailable(std::string* why) {
  if (render::renderDeviceHasCompute()) {
    return true;
  }
  if (why != nullptr) {
    *why = "Not with OpenGL 3.3.";
  }
  return false;
}

// The deferred renderer where the device can draw it: Direct3D 12, Vulkan and Metal, not the OpenGL tiers. As with Fur
// Physics, the player's choice holds while it is greyed, and the renderer draws forward meanwhile.
bool DeferredAvailable(std::string* why) {
  if (render::renderDeviceDeferredAvailable()) {
    return true;
  }
  if (why != nullptr) {
    *why = "Not with OpenGL.";
  }
  return false;
}

// Ray tracing: only the deferred renderer traces rays, and only on a graphics card with ray queries in hardware, which
// is known once the device was asked for them (docs/native_sdl_raytracing.md 7.2).
bool RayTracingAvailable(std::string* why) {
  if (!render::renderDeviceDeferredAvailable() || settingsText(kRenderer) != "deferred") {
    if (why != nullptr) {
      *why = render::renderDeviceDeferredAvailable() ? "Needs the Deferred renderer." : "Not with OpenGL.";
    }
    return false;
  }
  if (render::renderDeviceRayQueriesAsked() && !render::renderDeviceRayTracingAvailable()) {
    if (why != nullptr) {
      *why = "This graphics card has no ray tracing in hardware.";
    }
    return false;
  }
  return true;
}

// The ray traced options: only while Ray Tracing is on and can be.
bool RayOptionAvailable(std::string* why) {
  if (!RayTracingAvailable(why)) {
    return false;
  }
  if (settingsBool(kRayTracing)) {
    return true;
  }
  if (why != nullptr) {
    *why = "Needs Ray Tracing.";
  }
  return false;
}

// Improved Lighting: only the deferred renderer draws it, so it needs the Renderer set to Deferred on a device that draws
// it (the Graphics page shows its rows only then).
bool ImprovedLightingAvailable(std::string* why) {
  if (render::renderDeviceDeferredAvailable() && settingsText(kRenderer) == "deferred") {
    return true;
  }
  if (why != nullptr) {
    *why = "Needs the Deferred renderer.";
  }
  return false;
}

// An improved lighting option: changeable while Improved Lighting is on.
bool ImprovedOptionAvailable(std::string* why) {
  if (!ImprovedLightingAvailable(why)) {
    return false;
  }
  if (settingsBool(kImprovedLighting)) {
    return true;
  }
  if (why != nullptr) {
    *why = "Needs Improved Lighting.";
  }
  return false;
}

// The strengths an improved lighting option steps through, as its text names them.
const std::vector<SettingChoice> kLightStrengths = {{"off", "Off"}, {"soft", "Soft"}, {"normal", "Normal"}, {"bright", "Bright"}};

float LightStrengthOf(std::string_view text) {
  if (text == "off") return 0.0f;
  if (text == "soft") return 0.5f;
  if (text == "bright") return 1.6f;
  return 1.0f;
}

// Ray Traced Shadows' softness (the lights' size against the house style's), as its text names it.
const std::vector<SettingChoice> kRayShadowSizes = {{"off", "Off"}, {"sharp", "Sharp"}, {"soft", "Soft"}, {"wide", "Wide"}};
const std::vector<SettingChoice> kRayReflectionKinds = {{"off", "Off"}, {"water", "Water"}, {"all", "All"}};

render::quality::RayReflections RayReflectionsOf(std::string_view text) {
  if (text == "water") return render::quality::RayReflections::kWater;
  if (text == "all") return render::quality::RayReflections::kAll;
  return render::quality::RayReflections::kOff;
}

float RayShadowSizeOf(std::string_view text) {
  if (text == "off") return 0.0f;
  if (text == "sharp") return 0.4f;
  if (text == "wide") return 2.0f;
  return 1.0f;
}

// How dark Moonlit Nights makes the night, as its text names it.
const std::vector<SettingChoice> kNightStrengths = {{"off", "Off"}, {"soft", "Soft"}, {"normal", "Normal"}, {"dark", "Dark"}};

float NightStrengthOf(std::string_view text) {
  if (text == "off") return 0.0f;
  if (text == "soft") return 0.5f;
  if (text == "dark") return 1.0f;
  return 0.75f;
}

std::vector<Setting> MakeSettings() {
  std::vector<Setting> settings;
  Setting window;
  window.name = kWindowSize;
  window.label = "Window Size";
  window.help = "The window's size on the desktop, out of fullscreen. Resolution sets the size the game draws at.";
  window.kind = SettingKind::kChoice;
  const DeviceSettings* const device = settingsDevice();
  const std::span<const std::string_view> windowSizes = device != nullptr ? device->windowSizes : kWindowSizes;
  window.defaultText = windowSizes[0];
  window.available = WindowSizeAvailable;
  for (const std::string_view size : windowSizes) {
    window.choices.push_back({std::string(size), SizeLabel(size)});
  }
  settings.push_back(std::move(window));
  settings.push_back(Bool(kFullscreen, "Fullscreen", "The game fills the screen it is on, without the window's frame.", kDefaults.isFullscreen));
  Setting resolution = Choice(kResolution, "Resolution", "The size the game draws at, scaled to fill the window. Auto draws at the window's own size. Lower is faster and softer, higher sharper and slower.", {{"auto", "Auto"}}, kDefaults.resolution);
  if (kDefaults.isPhone) {
    for (const std::string_view lines : kResolutionLines) {
      resolution.choices.push_back({std::string(lines), std::string(lines)});
    }
  } else if (device != nullptr) {
    for (const std::string_view lines : device->resolutionLines) {
      const render::RenderSize size = render::RenderSizeFor(device->screenWidth, device->screenHeight, {.height = LinesOf(lines)});
      resolution.choices.push_back({std::string(lines), std::format("{} x {}", size.width, size.height)});
    }
  } else {
    for (const std::string_view size : kResolutions) {
      resolution.choices.push_back({std::string(size), SizeLabel(size)});
    }
  }
  settings.push_back(std::move(resolution));
  Setting aspect = Choice(kAspectRatio, "Aspect Ratio", "The picture's shape, which the camera and the menus are framed for. Auto takes the Resolution's shape, or the window's when the Resolution is Auto.", {{"auto", "Auto"}}, "auto");
  for (const std::string_view ratio : kAspectRatios) {
    aspect.choices.push_back({std::string(ratio), std::string(ratio)});
  }
  settings.push_back(std::move(aspect));
  settings.push_back(Bool(kAspectLetterbox, "Aspect Letterbox", "On shows a picture of another shape than the window at its own shape, with black bars round it. Off stretches it to fill the window.", true));
  settings.push_back(Bool(kVsync, "V-Sync", "Frames are shown in step with the screen's refresh, so no frame tears, as fast as the screen refreshes when the PC keeps up. Off draws as fast as frames come.", true));
  settings.push_back(Choice(kFrameLimit, "Frame Rate Limit", "The most frames a second the game draws, to keep the PC cooler and quieter or the frame rate steady. Unlimited draws as many as v-sync and the PC allow.", {{"unlimited", "Unlimited"}, {"30", "30"}, {"60", "60"}, {"120", "120"}, {"144", "144"}, {"165", "165"}, {"240", "240"}}, "unlimited"));
  settings.push_back(Bool(kShowFps, "Show Frame Rate", "The frame rate and the frame time in the top left corner.", true));
  settings.push_back(Bool(kLauncher, "Show Launcher", "The program starts with its launcher, where the game's files are installed and settings changed before the game starts. Off, the game starts at once.", !platform::IsWithoutDesktop()));
  settings.push_back(Bool(kPresetsOffered, "Graphics Presets Offered", "Whether the launcher has offered this machine's graphics presets.", false));
  settings.push_back(Bool(kSavesAsked, "Asked About Saves", "Whether the launcher has asked to keep the saves where they stay when the app is uninstalled.", false));
  settings.push_back(Bool(kRendererWarning, "Compatibility Renderer Warning", "A box at the start when the game draws with OpenGL, its compatibility renderer.", true));

  Setting live;
  live.name = kLive;
  live.label = "Xbox Live";
  live.help = "Off plays without Xbox Live. Mock signs you in with practice friends to send crates to; nothing leaves this device. Server signs you in with your RexLiveless account, for crates to your real friends and gardens shared with players on any system. Holds from the next start.";
  live.kind = SettingKind::kChoice;
  live.choices = {{"off", "Off"}, {"mock", "Mock"}, {"server", "Server"}};
  live.defaultText = "off";
  Setting liveThisRun = live;
  liveThisRun.name = kLiveThisRun;
  liveThisRun.label = "Xbox Live This Run";
  liveThisRun.help = "The Xbox Live setting this run started with.";
  liveThisRun.runOnly = true;
  settings.push_back(std::move(live));
  settings.push_back(std::move(liveThisRun));
  settings.push_back(Text(kLiveServer, "Xbox Live Server", "The RexLiveless server Xbox Live set to Server signs in to, as http://host:port or https://host:port. Empty: the RexLiveless server. Holds from the next start.", AcceptsServer));
  settings.push_back(Bool(kSystemLink, "System Link", "Plays System Link games without an Xbox Live account: with copies of the game on this device, on the same router, or over a VPN's virtual LAN. Off reports no network, as a console without a cable. Holds from the next start.", true));
  Setting systemLinkThisRun = Text(kSystemLinkThisRun, "System Link This Run", "The player's System Link XUID this run, empty when System Link is off.", AcceptsXuid);
  systemLinkThisRun.runOnly = true;
  settings.push_back(std::move(systemLinkThisRun));

  Setting fur = Bool(kFurPhysics, "Fur Physics", "The fur of furry pinatas sways and trails as they move, worked out on the graphics card. Off, fur stands straight out, as it does with OpenGL 3.3.", true);
  fur.available = FurPhysicsAvailable;
  settings.push_back(std::move(fur));
  settings.push_back(Bool(kMembraneMotion, "Membrane Motion", "Cloth, hats, ribbons and the water in bottles and watering cans move as they are jostled. Off, they keep their shape.", true));
  settings.push_back(Bool(kScreenEffects, "Screen Effects", "The screen blur and the heat haze, ripple and splash distortions. Off, the picture is drawn without them.", true));
  Setting renderer;
  renderer.name = kRenderer;
  renderer.label = "Renderer";
  renderer.help = "Forward draws the scene as the game always has. Deferred lights it in a pass of its own, which the improved lighting options build on; the original lighting looks nearly the same either way.";
  renderer.kind = SettingKind::kChoice;
  renderer.choices = {{"forward", "Forward"}, {"deferred", "Deferred"}};
  renderer.defaultText = "forward";
  renderer.available = DeferredAvailable;
  settings.push_back(std::move(renderer));
  std::vector<SettingChoice> passViews;
  for (const render::deferred::PassViewInfo& info : render::deferred::kPassViews) {
    passViews.push_back({std::string(info.name), std::string(info.label)});
  }
  Setting deferredPass = Choice(kDeferredPass, "Deferred Pass", "What the deferred renderer shows: Final, the game's picture; Debug, every pass at once round the picture; or one pass over the whole screen, such as the normals, the light alone or the shadows. For looking into the lighting.", std::move(passViews), "final");
  deferredPass.available = ImprovedLightingAvailable;
  settings.push_back(std::move(deferredPass));
  Setting rays = Bool(kRayTracing, "Ray Tracing", "Hardware ray tracing for the deferred renderer, on graphics cards that have it: the ray traced options below. Turning it on holds from the next start.", false);
  rays.available = RayTracingAvailable;
  settings.push_back(std::move(rays));
  Setting rayShadows = Choice(kRayShadows, "Ray Traced Shadows", "Shadows traced from every light of the scene, the sun's and the lamps' and glowing things', instead of the game's shadow maps: soft where they fall far from what casts them. Sharp, Soft and Wide are the lights' size.", kRayShadowSizes, "off");
  rayShadows.available = RayOptionAvailable;
  settings.push_back(std::move(rayShadows));
  Setting rayOcclusion = Choice(kRayOcclusion, "Ray Traced Occlusion", "A gentle shade, tinted by the ambient light, where things close in on each other, traced instead of guessed from the screen: under pinatas, in corners and under leaves. Never black.", kLightStrengths, "off");
  rayOcclusion.available = RayOptionAvailable;
  settings.push_back(std::move(rayOcclusion));
  Setting rayBounce = Choice(kRayBounce, "Ray Traced Bounce", "Light that bounces off sunlit, lamplit and glowing surfaces in their own colours, traced so it falls only where they can see: the lawn's green under a pinata, a glow on the ground at night.", kLightStrengths, "off");
  rayBounce.available = RayOptionAvailable;
  settings.push_back(std::move(rayBounce));
  Setting rayReflections = Choice(kRayReflections, "Ray Traced Reflections", "Reflections traced through the scene: ponds show the trees, pinatas and houses round them, also those off the screen. All also gives every shiny surface the scene round it instead of a fixed picture.", kRayReflectionKinds, "off");
  rayReflections.available = RayOptionAvailable;
  settings.push_back(std::move(rayReflections));
  Setting rayLights = Choice(kRayLights, "Ray Traced Lights", "Glowing surfaces light the scene in their own colours, traced at every pixel, with the shadows of what stands in the way. The point lights and round pools of lamps and glowing things are off meanwhile.", kLightStrengths, "off");
  rayLights.available = RayOptionAvailable;
  settings.push_back(std::move(rayLights));
  Setting improved = Bool(kImprovedLighting, "Improved Lighting", "Nicer light for the deferred renderer, kept true to the game's colours: the lights below at their strengths. Off, the game's own lighting.", false);
  improved.available = ImprovedLightingAvailable;
  settings.push_back(std::move(improved));
  Setting gardenLights = Choice(kGardenLights, "Garden Lights", "The garden's own lights (the cursor's glow, lanterns and the other lights of a scene) cast soft pools of light around them, at night most of all.", kLightStrengths, "normal");
  gardenLights.available = ImprovedOptionAvailable;
  settings.push_back(std::move(gardenLights));
  Setting emissiveLights = Choice(kEmissiveLights, "Emissive Lights", "Glowing things, such as a pinata's glowing fur or a glowing plant, light what is around them.", kLightStrengths, "soft");
  emissiveLights.available = ImprovedOptionAvailable;
  settings.push_back(std::move(emissiveLights));
  Setting moonlitNights = Choice(kMoonlitNights, "Moonlit Nights", "The night lit by a cool moon instead of the game's grey tint: darker and bluer, with lights, glowing props and the cursor's wedges showing in their own colours. Off, the game's own night.", kNightStrengths, "normal");
  moonlitNights.available = ImprovedOptionAvailable;
  settings.push_back(std::move(moonlitNights));
  Setting cursorLight = Bool(kCursorLight, "Cursor White Light", "The large white light round the cursor, the game's own. The glow in the wedges' colours is Cursor Colour Glow, below.", true);
  cursorLight.available = ImprovedOptionAvailable;
  settings.push_back(std::move(cursorLight));
  Setting cursorColourGlow = Bool(kCursorColourGlow, "Cursor Colour Glow", "The glow the cursor's wedges cast on the ground round them in their own colours. Off keeps the wedges' colours without the glow; its brightness follows Garden Lights. The white light is Cursor White Light, above.", true);
  cursorColourGlow.available = ImprovedOptionAvailable;
  settings.push_back(std::move(cursorColourGlow));
  const auto improved_look = [&](std::string_view name, std::string_view label, std::string_view help) {
    Setting look = Choice(name, label, help, kLightStrengths, "off");
    look.available = ImprovedOptionAvailable;
    settings.push_back(std::move(look));
  };
  improved_look(kSoftShadows, "Soft Shadows", "The sun's shadows with wider, smoother edges, filled a little with the sky's light instead of plain grey.");
  improved_look(kSoftOcclusion, "Soft Occlusion", "A gentle shade, tinted by the ambient light, where things close in on each other: under a pinata, in corners, between leaves. Never black.");
  improved_look(kPaperLight, "Paper Light", "Light wraps softly round the pinatas' paper and fur, with a soft rim of light on their edges.");
  improved_look(kSkyAndFog, "Sky and Fog", "The fog takes the colour of the sky and the time of day instead of its plain colour.");
  improved_look(kSoftBloom, "Soft Bloom", "A wider, gentler glow round bright parts of the picture.");
  settings.push_back(Choice(kGrassLayers, "Grass Layers", "How many layers the grass is drawn in, the garden's and the race's: the game's 12, fewer for a sparser lawn of the same height, 1 for its colour alone as a flat lawn, or Off for the bare ground.", {{"12", "12 (Original)"}, {"8", "8"}, {"6", "6"}, {"4", "4"}, {"2", "2"}, {"1", "1 (Flat)"}, {"0", "Off"}}, kDefaults.grassLayers));
  settings.push_back(Choice(kShadowResolution, "Shadow Resolution", "The sun's shadow maps against the game's own: higher draws sharper shadows, lower softer and blockier ones. Off draws no shadows.", {{"4x", "4x"}, {"2x", "2x"}, {"1x", "1x (Original)"}, {"0.5x", "0.5x"}, {"off", "Off"}}, kDefaults.shadowResolution));
  settings.push_back(Choice(kFurLayers, "Fur Layers", "The most layers a furry pinata's fur is drawn in (the game draws fewer as a pinata takes less of the screen). Fewer keep the fur's length, only sparser; Off draws the base layer alone.", {{"16", "Up to 16 (Original)"}, {"12", "Up to 12"}, {"8", "Up to 8"}, {"4", "Up to 4"}, {"0", "Off"}}, kDefaults.furLayers));
  settings.push_back(Choice(kLodDistance, "LOD Distance", "How far away models keep each level of detail, against the game's distances. Off keeps every model at its most detailed level at any distance.", {{"off", "Off (Most Detail)"}, {"4", "4x"}, {"2", "2x"}, {"1", "1x (Original)"}, {"0.5", "0.5x"}}, "1"));
  settings.push_back(Choice(kFurStyle, "Fur Style", "How a furry pinata's paper strands are drawn. Translucent, the game's own: each layer is see through, which gives the fur its soft look. Masked: each strand is drawn solid or not at all, for a crisper look.", {{"translucent", "Translucent (Original)"}, {"masked", "Masked"}}, "translucent"));
  settings.push_back(Choice(kPatternDetail, "Pattern Detail", "How large the pictures of a mod's pinata patterns are drawn. Full keeps the most detail a mod can have (4096) for about four times the video memory of Normal. Does nothing without such mods.", {{"1024", "Low"}, {"2048", "Normal"}, {"4096", "Full"}}, "2048"));
  settings.push_back(Choice(kFurLodDistance, "Fur LOD Distance", "How far away pinatas keep their fur's layers, against the game's distances. Off gives every pinata on the screen all of its fur's layers.", {{"off", "Off (Most Detail)"}, {"4", "4x"}, {"2", "2x"}, {"1", "1x (Original)"}, {"0.5", "0.5x"}}, "1"));
  settings.push_back(Bool(kBloom, "Bloom", "Bright parts of the picture glow, where a scene uses it. Off keeps the exposure and the colour curve.", kDefaults.hasBloom));
  settings.push_back(Bool(kDepthOfField, "Depth of Field", "Far parts of the picture blur where a scene uses it. Off keeps the fog, the haze and the night's darkness that are drawn with it.", kDefaults.hasDepthOfField));
  settings.push_back(Choice(kAntiAliasing, "Anti-aliasing", "Smooths jagged edges in the 3D view. Off draws it as the renderer does today; SMAA smooths its edges at a small cost.", {{"off", "Off"}, {"smaa", "SMAA"}}, "off"));

  settings.push_back(Bool(kStreamedAssets, "Streamed Assets", "Off keeps models, textures and other assets in memory after use, so going back to a garden, trap area or menu is quicker. On frees them as the original game did, for devices with little memory.", kDefaults.hasStreamedAssets));

  settings.push_back(Number(kMasterVolume, "Master Volume", "Every sound the game makes, over its own sound effects, music and speech volumes.", 1.0, 0.0, 1.0, 0.05, true));
  settings.push_back(Bool(kMute, "Mute", "No sound at all.", false));
  settings.push_back(Bool(kMuteInBackground, "Mute in Background", "No sound while another window has the focus.", false));

  settings.push_back(Number(kMouseSpeedAcross, "Mouse Speed Across", "How far the camera turns across for the mouse's movement, in degrees a count.", kDefaultYawDegreesPerCount, 0.01, 0.3, 0.01));
  settings.push_back(Number(kMouseSpeedUpDown, "Mouse Speed Up and Down", "How far the camera tilts up and down for the mouse's movement, in degrees a count.", kDefaultPitchDegreesPerCount, 0.01, 0.3, 0.01));
  settings.push_back(Bool(kInvertMouseAcross, "Invert Mouse Across", "Moving the mouse right turns the camera left.", kDefaultInvertYaw));
  settings.push_back(Bool(kInvertMouseUpDown, "Invert Mouse Up and Down", "Moving the mouse up tilts the camera down.", kDefaultInvertPitch));
  settings.push_back(Bool(kRumble, "Rumble", "The controller shakes when the game rumbles it, as on the console. Off, it stays still.", false));
  settings.push_back(Number(kWheelZoomSpeed, "Wheel Zoom Speed", "How far a notch of the mouse wheel moves the camera in or out.", kDefaultHeightPerNotch, 5.0, 200.0, 5.0));

  Setting colourMode;
  colourMode.name = kCursorColourMode;
  colourMode.label = "Cursor Colours";
  colourMode.help = "The cursor's colours: the game's own, three of your own (Basic), or every wedge's top and base (Advanced). Tools and shops keep their own tops.";
  colourMode.kind = SettingKind::kChoice;
  colourMode.choices = {{"game", "The Game's"}, {"basic", "Basic"}, {"advanced", "Advanced"}};
  colourMode.defaultText = "game";
  settings.push_back(std::move(colourMode));
  settings.push_back(Text(kCursorColoursBasic, "Basic Colours", "The yellow wedges' tops, the red wedges' tops and every base.", cursor::cursorColoursAcceptsBasic));
  settings.push_back(Text(kCursorColoursAdvanced, "Advanced Colours", "The red wedges' eight tops and eight bases, then the yellow wedges'.", cursor::cursorColoursAcceptsAdvanced));

  const input::Bindings defaults = input::Bindings::Defaults();
  for (uint32_t index = 0; index < input::kPadControlCount; ++index) {
    const auto control = static_cast<input::PadControl>(index);
    Setting binding;
    binding.name = std::format("{}.{}", kKeysSection, input::PadControlName(control));
    binding.label = kControlLabels[index];
    binding.help = "The keys and mouse buttons that press it. A (or Enter, or a click) and then a key or button sets it; Y puts back its default.";
    binding.kind = SettingKind::kBinding;
    binding.defaultText = defaults.Text(control);
    settings.push_back(std::move(binding));
  }
  settings.push_back(Bool(kVisitRequirements, "Visit Requirements Outside", "The info card (Y) of a wild pinata outside the garden shows what it needs to visit, and what it needs to become a resident once it is inside. Off, the card always shows the resident requirements, as in the original game.", false));
  settings.push_back(Bool(kLargeDigArea, "10x Dig Area", "The corners you place with the shovel can enclose ten times as much ground before it is dug or filled in one go. Still up to 16 corners. Off, the original game's limit.", false));
  settings.push_back(Bool(kMoreBags, "More Bags", "The Seed Bag of the garden's star menu opens a second star menu with a seed, candy, fertiliser and produce bag. Each holds what you have unlocked in the shops, at the shop's price. Off, only the seed bag, as in the original game.", false));
  // The cheats, off by default; each is a switch on the Cheats page.
  settings.push_back(Bool(kSkipStoryIntro, "Skip Story Intro", "The story intro movie of a new garden can be skipped even in a profile's first garden. The game itself only allows it from the second garden.", false));
  for (const cheats::CheatInfo& cheat : cheats::cheatsAll()) {
    settings.push_back(Bool(std::format("{}.{}", kCheatsSection, cheat.key), cheat.label, cheat.help, false));
  }
  // The garden budget's type of a new garden (docs/native_budget.md 4.5.1), and the hardware's for "auto".
  Setting defaultType;
  defaultType.name = kBudgetDefaultType;
  defaultType.label = loc::locDetipText("budget.row.newgardens");
  defaultType.help = loc::locDetipText("budget.help.newgardens");
  defaultType.kind = SettingKind::kChoice;
  defaultType.choices = {{"auto", std::string(loc::locDetipText("budget.type.auto"))}, {"original", std::string(loc::locDetipText("budget.type.original"))}, {"large", std::string(loc::locDetipText("budget.type.large"))}, {"huge", std::string(loc::locDetipText("budget.type.huge"))}, {"unlimited", std::string(loc::locDetipText("budget.type.unlimited"))}};
  defaultType.defaultText = "auto";
  settings.push_back(std::move(defaultType));
  Setting resolvedType;
  resolvedType.name = kBudgetDefaultTypeResolved;
  resolvedType.label = "Budget Type of This PC";
  resolvedType.help = "The budget type this PC's hardware gives a new garden, worked out at each start.";
  resolvedType.kind = SettingKind::kChoice;
  resolvedType.choices = {{"original", "Original"}, {"large", "Large"}, {"huge", "Huge"}, {"unlimited", "Unlimited"}};
  resolvedType.defaultText = "original";
  resolvedType.runOnly = true;
  settings.push_back(std::move(resolvedType));

  settings.push_back(Bool(kNavDebug, "Navigation Debug View", "A test view over the garden: the path finding grid (blocked and clear cells), the fences that cut it, and each pinata's path and goal.", false));

  for (Setting& setting : settings) {
    setting.text = setting.defaultText;
  }
  return settings;
}

Store& TheStore() {
  static Store store = [] {
    Store made;
    made.settings = MakeSettings();
    return made;
  }();
  return store;
}

// Whether a setting can take a text: a bool's true or false, a number in its range, one of a choice's values (or any
// size for the window), a binding every name of which is known.
bool Accepts(const Setting& setting, std::string_view text) {
  switch (setting.kind) {
    case SettingKind::kBool:
      return text == "true" || text == "false";
    case SettingKind::kNumber: {
      double value = 0.0;
      return ParseNumber(text, &value) && value >= setting.min && value <= setting.max;
    }
    case SettingKind::kChoice: {
      uint32_t width = 0, height = 0;
      const bool listed = std::ranges::any_of(setting.choices, [text](const SettingChoice& choice) { return choice.value == text; });
      return listed || ((setting.name == kWindowSize || setting.name == kResolution) && settingsParseSize(text, &width, &height)) || (setting.name == kResolution && LinesOf(text) != 0) || (setting.name == kAspectRatio && AspectOf(text) > 0.0f);
    }
    case SettingKind::kBinding: {
      input::Bindings check;
      return check.Set(input::PadControl::kA, text);
    }
    case SettingKind::kText:
      return setting.accepts == nullptr || setting.accepts(text);
  }
  return false;
}

void RefreshMouseLook(Store& store) {
  store.mouse.yawDegreesPerCount = static_cast<float>(settingsNumber(kMouseSpeedAcross));
  store.mouse.pitchDegreesPerCount = static_cast<float>(settingsNumber(kMouseSpeedUpDown));
  store.mouse.invertYaw = settingsBool(kInvertMouseAcross);
  store.mouse.invertPitch = settingsBool(kInvertMouseUpDown);
  store.mouse.heightPerNotch = static_cast<float>(settingsNumber(kWheelZoomSpeed));
}

// The bindings made from the keys settings and handed to the keyboard pad.
void ApplyBindings() {
  input::Bindings bindings = input::Bindings::Defaults();
  for (uint32_t index = 0; index < input::kPadControlCount; ++index) {
    const auto control = static_cast<input::PadControl>(index);
    bindings.Set(control, settingsText(std::format("{}.{}", kKeysSection, input::PadControlName(control))));
  }
  input::SetBindings(bindings);
}

// The master volume as the mute settings leave it, the window's focus counting when muted in the background.
void ApplyVolume() {
  const platform::Window* window = platform::Window::Main();
  const bool background = window != nullptr && window->IsOpen() && !window->HasFocus();
  const bool silent = settingsBool(kMute) || (settingsBool(kMuteInBackground) && background);
  const float volume = silent ? 0.0f : static_cast<float>(settingsNumber(kMasterVolume));
  if (platform::audio::MasterVolume() != volume) {
    platform::audio::SetMasterVolume(volume);
  }
}

// The PC settings' comparison (settings_preview.h): one graphics option drawn at another value while the setting keeps
// its own. Empty when none is.
struct GraphicsPreview {
  std::string name;
  std::string text;
};

GraphicsPreview& ThePreview() {
  static GraphicsPreview preview;
  return preview;
}

// A graphics option's text and switch as they are drawn: the comparison's value for the option it shows, else the
// setting's.
const std::string& GraphicsText(std::string_view name) {
  const GraphicsPreview& preview = ThePreview();
  return !preview.name.empty() && preview.name == name ? preview.text : settingsText(name);
}

bool GraphicsBool(std::string_view name) {
  const GraphicsPreview& preview = ThePreview();
  return !preview.name.empty() && preview.name == name ? preview.text == "true" : settingsBool(name);
}

// A quality option's number (a layer count or a distance scale), `fallback` when its text is not one. "off" is 0.
double QualityNumber(std::string_view name, double fallback) {
  const std::string& text = GraphicsText(name);
  double value = 0.0;
  if (text == "off") {
    return 0.0;
  }
  return ParseNumber(text, &value) ? value : fallback;
}

render::quality::ShadowResolution ShadowResolutionOf(std::string_view text) {
  using enum render::quality::ShadowResolution;
  if (text == "off") return kOff;
  if (text == "0.5x") return kHalf;
  if (text == "2x") return kDouble;
  if (text == "4x") return kQuadruple;
  return kOriginal;
}

// The quality options handed to the renderer's (render/render_quality.h), read by the draw builders and the renderer
// from their next frame.
void ApplyQuality() {
  namespace quality = render::quality;
  quality::SetGrassLayers(std::clamp(int32_t(QualityNumber(kGrassLayers, quality::kOriginalGrassLayers)), 0, quality::kOriginalGrassLayers));
  quality::SetShadows(ShadowResolutionOf(GraphicsText(kShadowResolution)));
  quality::SetFurLayers(std::clamp(int32_t(QualityNumber(kFurLayers, quality::kOriginalFurLayers)), 0, quality::kOriginalFurLayers));
  quality::SetLodDistance(float(std::max(QualityNumber(kLodDistance, 1.0), 0.0)));
  quality::SetFurLodDistance(float(std::max(QualityNumber(kFurLodDistance, 1.0), 0.0)));
  quality::SetFurStyle(GraphicsText(kFurStyle) == "masked" ? quality::FurStyle::kMasked : quality::FurStyle::kTranslucent);
  quality::SetPatternSize(uint32_t(QualityNumber(kPatternDetail, quality::kUsualPatternSize)));
  quality::SetBloom(GraphicsBool(kBloom));
  quality::SetDepthOfField(GraphicsBool(kDepthOfField));
  quality::SetLightPost(kDefaults.isPhone);
  quality::SetAntiAliasing(GraphicsText(kAntiAliasing) == "smaa" ? quality::AntiAliasing::kSmaa : quality::AntiAliasing::kOff);
  // As set, not as its availability greys it (before the device is made it is never available): on only with the
  // Renderer at Deferred, and only the deferred path draws it, so the OpenGL tiers never light with it.
  quality::SetImprovedLighting(GraphicsText(kImprovedLighting) == "true" && GraphicsText(kRenderer) == "deferred");
  quality::SetGardenLights(LightStrengthOf(GraphicsText(kGardenLights)));
  quality::SetEmissiveLights(LightStrengthOf(GraphicsText(kEmissiveLights)));
  quality::SetMoonlitNights(NightStrengthOf(GraphicsText(kMoonlitNights)));
  quality::SetCursorLight(GraphicsText(kCursorLight) == "true");
  quality::SetCursorColourGlow(GraphicsText(kCursorColourGlow) == "true");
  quality::SetSoftShadows(LightStrengthOf(GraphicsText(kSoftShadows)));
  quality::SetSoftOcclusion(LightStrengthOf(GraphicsText(kSoftOcclusion)));
  quality::SetPaperLight(LightStrengthOf(GraphicsText(kPaperLight)));
  quality::SetSkyAndFog(LightStrengthOf(GraphicsText(kSkyAndFog)));
  quality::SetSoftBloom(LightStrengthOf(GraphicsText(kSoftBloom)));
  // As set: they light only while the renderer traces rays.
  quality::SetRayShadows(RayShadowSizeOf(GraphicsText(kRayShadows)));
  quality::SetRayOcclusion(LightStrengthOf(GraphicsText(kRayOcclusion)));
  // The bounce's glowing things are gathered from the models whatever the renderer does (render/models), so it is set
  // only while Ray Tracing is (as set, as the renderer's switch below reads it: before the device is made it is never
  // available).
  const bool tracing = GraphicsText(kRayTracing) == "true" && GraphicsText(kRenderer) == "deferred";
  quality::SetRayBounce(tracing ? LightStrengthOf(GraphicsText(kRayBounce)) : 0.0f);
  quality::SetRayReflections(tracing ? RayReflectionsOf(GraphicsText(kRayReflections)) : quality::RayReflections::kOff);
  quality::SetRayLights(tracing ? LightStrengthOf(GraphicsText(kRayLights)) : 0.0f);
  // As set: only the deferred renderer draws the views.
  render::deferred::SetPassView(GraphicsText(kRenderer) == "deferred" ? render::deferred::PassViewOf(GraphicsText(kDeferredPass)) : render::deferred::PassView::kFinal);
}

// Fur Physics as the player set it, not as its availability greys it: before the device is made it is never available,
// and on a device without compute the renderer leaves the prepass out by itself.
void ApplyGraphics() {
  render::renderDeviceSetFurPhysics(GraphicsText(kFurPhysics) == "true");
  render::renderDeviceSetMembraneMotion(GraphicsBool(kMembraneMotion));
  render::renderDeviceSetScreenEffects(GraphicsBool(kScreenEffects));
  render::renderDeviceSetDeferred(GraphicsText(kRenderer) == "deferred");
  // As set, not as its availability greys it: before the device is made this is what it is asked for.
  render::renderDeviceSetRayTracing(GraphicsText(kRayTracing) == "true" && GraphicsText(kRenderer) == "deferred");
  ApplyQuality();
}

// Resolution, Aspect Ratio and Aspect Letterbox handed to the render device, which the frame follows at its next pump.
void ApplyRenderSize() {
  render::RenderSizeSetting size;
  const uint32_t lines = LinesOf(settingsText(kResolution));
  platform::SetSurfaceLines(lines);
  if (lines != 0) {
    size.height = lines;
  } else if (settingsText(kResolution) != "auto") {
    settingsParseSize(settingsText(kResolution), &size.width, &size.height);
  }
  size.aspect = AspectOf(settingsText(kAspectRatio));
  size.letterbox = settingsBool(kAspectLetterbox);
  render::renderDeviceSetRenderSize(size);
}

// A setting's new value handed to what it sets.
void Apply(const Setting& setting) {
  Store& store = TheStore();
  const std::string_view name = setting.name;
  if (name == kWindowSize) {
    uint32_t width = 0, height = 0;
    if (settingsParseSize(setting.Value(), &width, &height)) {
      render::renderDeviceSetWindowSize(width, height);
    }
  } else if (name == kFullscreen) {
    render::renderDeviceSetFullscreen(settingsBool(kFullscreen));
  } else if (name == kResolution || name == kAspectRatio || name == kAspectLetterbox) {
    ApplyRenderSize();
  } else if (name == kVsync) {
    render::renderDeviceSetVsync(settingsBool(kVsync));
  } else if (name == kFrameLimit) {
    render::renderDeviceSetFrameLimit(settingsFrameLimit());
  } else if (name == kShowFps) {
    render::renderHudSetFps(settingsBool(kShowFps));
  } else if (name == kStreamedAssets) {
    assets::ServiceSetStreamed(settingsBool(kStreamedAssets));
  } else if (name.starts_with("graphics.")) {
    ApplyGraphics();
  } else if (name.starts_with("audio.")) {
    ApplyVolume();
  } else if (name == kRumble) {
    input::SetPadRumbleEnabled(settingsBool(kRumble));
  } else if (name.starts_with("controls.")) {
    RefreshMouseLook(store);
  } else if (name.starts_with("cursor.")) {
    cursor::cursorColoursSettingsChanged();
  } else if (setting.kind == SettingKind::kBinding) {
    ApplyBindings();
  }
}

std::string_view Trim(std::string_view text) {
  while (!text.empty() && (text.front() == ' ' || text.front() == '\t')) {
    text.remove_prefix(1);
  }
  while (!text.empty() && (text.back() == ' ' || text.back() == '\t' || text.back() == '\r')) {
    text.remove_suffix(1);
  }
  return text;
}

}  // namespace

void settingsApplyGraphicsPreview(std::string_view name, std::string_view text) {
  GraphicsPreview& preview = ThePreview();
  preview.name = name;
  preview.text = text;
  ApplyGraphics();
}

std::filesystem::path settingsFolder() {
  return TheStore().file.parent_path();
}

void settingsLoad(const std::filesystem::path& folder) {
  Store& store = TheStore();
  store.file = folder / kFileName;
  std::ifstream file(store.file);
  if (!file) {
    platform::LogInfo("settings: no {} yet; the defaults hold", store.file.string());
    RefreshMouseLook(store);
    return;
  }
  std::string section;
  uint32_t lineNumber = 0;
  for (std::string line; std::getline(file, line);) {
    ++lineNumber;
    const std::string_view text = Trim(line);
    if (text.empty() || text.front() == '#' || text.front() == ';') {
      continue;
    }
    if (text.front() == '[' && text.back() == ']') {
      section = Trim(text.substr(1, text.size() - 2));
      continue;
    }
    const size_t equals = text.find('=');
    if (equals == std::string_view::npos) {
      platform::LogWarn("settings: {} line {} is not a name, an equals sign and a value; passed over", kFileName, lineNumber);
      continue;
    }
    const std::string name = std::format("{}.{}", section, Trim(text.substr(0, equals)));
    const std::string_view value = Trim(text.substr(equals + 1));
    Setting* setting = settingsFind(name);
    if (setting == nullptr || setting->runOnly) {
      platform::LogWarn("settings: {} line {} names no setting ({}); passed over", kFileName, lineNumber, name);
      continue;
    }
    if (!Accepts(*setting, value)) {
      platform::LogWarn("settings: {} line {}: {} cannot be {}; its default {} holds", kFileName, lineNumber, name, value, setting->defaultText);
      continue;
    }
    setting->text = value;
  }
  RefreshMouseLook(store);
  platform::LogInfo("settings: read {}", store.file.string());
}

bool settingsSave() {
  Store& store = TheStore();
  // A replay plays with its recording's settings, which are not this PC's to keep.
  if (store.file.empty() || replay::replayPlaying()) {
    return false;
  }
  std::error_code error;
  std::filesystem::create_directories(store.file.parent_path(), error);
  std::ofstream file(store.file, std::ios::trunc);
  if (!file) {
    platform::LogWarn("settings: {} cannot be written; the changes hold for this run only", store.file.string());
    return false;
  }
  file << "# DeTiP's own settings, written by the PC settings screen (docs/native_settings.md). A command line option\n";
  file << "# holds over its setting for one run without changing this file.\n";
  std::string section;
  for (const Setting& setting : store.settings) {
    if (setting.runOnly) {
      continue;
    }
    const size_t dot = setting.name.find('.');
    const std::string_view key = std::string_view(setting.name).substr(dot + 1);
    if (setting.name.compare(0, dot, section) != 0 || section.size() != dot) {
      section = setting.name.substr(0, dot);
      file << "\n[" << section << "]\n";
    }
    file << key << " = " << setting.text << "\n";
  }
  store.unsaved = false;
  platform::LogInfo("settings: wrote {}", store.file.string());
  return static_cast<bool>(file);
}

bool settingsOverride(std::string_view name, std::string_view text) {
  Setting* setting = settingsFind(name);
  if (setting == nullptr || !Accepts(*setting, text)) {
    platform::LogWarn("settings: the command line's {} for {} is not a value it takes; the file's holds", text, name);
    return false;
  }
  setting->override = std::string(text);
  if (setting->name.starts_with("controls.")) {
    RefreshMouseLook(TheStore());
  } else if (setting->name.starts_with("cursor.")) {
    cursor::cursorColoursSettingsChanged();
  }
  return true;
}

std::vector<Setting>& settingsAll() {
  return TheStore().settings;
}

Setting* settingsFind(std::string_view name) {
  for (Setting& setting : TheStore().settings) {
    if (setting.name == name) {
      return &setting;
    }
  }
  return nullptr;
}

const std::string& settingsText(std::string_view name) {
  static const std::string kNone;
  const Setting* setting = settingsFind(name);
  return setting != nullptr ? setting->Value() : kNone;
}

bool settingsBool(std::string_view name) {
  const Setting* setting = settingsFind(name);
  if (setting == nullptr || (setting->available != nullptr && !setting->available(nullptr))) {
    return false;  // a greyed setting counts as off
  }
  return setting->Value() == "true";
}

double settingsNumber(std::string_view name) {
  double value = 0.0;
  return ParseNumber(settingsText(name), &value) ? value : 0.0;
}

bool settingsParseSize(std::string_view text, uint32_t* width, uint32_t* height) {
  return render::renderDeviceParseSize(text, width, height);
}

bool settingsSet(std::string_view name, std::string_view text) {
  Setting* setting = settingsFind(name);
  if (setting == nullptr || setting->Value() == text || !Accepts(*setting, text)) {
    return false;
  }
  setting->text = text;
  setting->override.reset();
  TheStore().unsaved = true;
  Apply(*setting);
  replay::replayNoteSetting(name, text);
  return true;
}

bool settingsUnsaved() {
  return TheStore().unsaved;
}

void settingsResolveLive(bool replaying) {
  if (!replaying) {
    settingsOverride(kLiveThisRun, settingsText(kLive));
    settingsOverride(kSystemLinkThisRun, settingsBool(kSystemLink) ? std::format("{:016X}", platform::online::MakeSystemLinkXuid()) : std::string());
  }
}

void settingsApplyAtStart() {
  ApplyRenderSize();
  ApplyBindings();
  ApplyVolume();
  ApplyGraphics();
  input::SetPadRumbleEnabled(settingsBool(kRumble));
  cursor::cursorColoursSettingsChanged();
  platform::online::SetLiveService(LiveServiceOf(settingsText(kLiveThisRun)), settingsText(kLiveServer));
  platform::online::SetSystemLinkXuid(XuidOf(settingsText(kSystemLinkThisRun)));
}

uint32_t settingsFrameLimit() {
  const std::string& text = settingsText(kFrameLimit);
  uint32_t framesPerSecond = 0;
  std::from_chars(text.data(), text.data() + text.size(), framesPerSecond);  // "unlimited" reads as no number: 0
  return framesPerSecond;
}

void settingsFrame() {
  ApplyVolume();
}

const MouseLook& settingsMouseLook() {
  return TheStore().mouse;
}

bool settingsStoryIntroAlwaysSkippable() {
  return settingsBool(kSkipStoryIntro);
}

}  // namespace detip::native::settings
