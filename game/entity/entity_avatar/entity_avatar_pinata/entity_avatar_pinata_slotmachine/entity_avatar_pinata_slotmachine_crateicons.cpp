// entity_avatar_pinata_slotmachine_crateicons, native only (entity_avatar_pinata_slotmachine_crateicons.h).

#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_slotmachine/entity_avatar_pinata_slotmachine_crateicons.h"

#include <algorithm>
#include <cstdint>
#include <string>

#include "game/asset/asset.h"
#include "game/db/db.h"
#include "game/db/db_types.h"
#include "game/game/game_digitalobjects.h"
#include "game/render/render_device.h"
#include "game/support/support_pinata_label_types.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_pending.h"
#include "game/ui/ui_xui/ui_xui_types.h"

namespace detip::native::ui {

// uiOffscreenBegin(rect) (sub_82204E50) and uiOffscreenResolve(header) (sub_82205068), as in
// support_pinata_label_pending.h (game/draw/draw_offscreen_texture.cpp): the badge's draws an offscreen pass resolved
// into its texture.
void uiOffscreenBegin(const support::supportPinataLabelRect_s* rect);
void uiOffscreenResolve(render::TextureRef header);

}  // namespace detip::native::ui

namespace detip::native::entity::slotmachine {

namespace {

// The crate header flags of the player's own crates (the crate table's +0x28): a gift rolled back to its sender, and a
// crate sent to its sender.
constexpr uint32_t kCrateReturned = 0x2;
constexpr uint32_t kCrateSentToSelf = 0x10;
constexpr int32_t kTagNone = 1;
constexpr int32_t kTypeItem = 0;

// The badged picture: a square texture, the crate picture over all of it as the plain icon shows it, the item's icon
// big in its middle over the crate (the crate still showing around it), the count in the bottom right corner over both.
// Fractions of the side.
constexpr uint32_t kSide = 128;
constexpr uint32_t kTextureFormat = 0x18280186;  // A8R8G8B8, as the render to texture scenes' (uiSceneCreateRenderTexture)
constexpr uint32_t kTextureTypeTexture = 3;
constexpr float kCrateSize = 1.0f;
constexpr float kItemSize = 0.72f;
constexpr float kCountLeft = 0.34f;
constexpr float kCountTop = 0.58f;
constexpr float kCountRight = 0.82f;
constexpr float kCountBottom = 0.86f;

// The count's text: white with the font renderer's black outline (TextStyle's drop shadow), right aligned and centred
// up and down in its box, over a black copy of it a little down and right, so it reads on the crate's wood and on the
// selected reel's burst alike.
constexpr uint32_t kCountColour = 0xFFFFFFFFu;
constexpr uint32_t kCountShadowColour = 0xFF000000u;
constexpr float kCountShadowOffset = 2.0f;
constexpr float kCountPointSize = 28.0f;
constexpr uint32_t kTextStyleDropShadow = 0x1;
constexpr uint32_t kTextStyleRight = 0x200;
constexpr uint32_t kTextStyleVerticalCentre = 0x1000;

// XUI's property types (XUI_EPT_INTEGER, XUI_EPT_FLOAT, XUI_EPT_COLOR).
constexpr uint32_t kPropInteger = 2;
constexpr uint32_t kPropFloat = 4;
constexpr uint32_t kPropColour = 6;

constexpr uint32_t kUrlChars = 64;

// One reel slot's badge: the crate it shows (its table entry, what it holds and how many), the picture and the item's
// icon it was drawn from, and its texture.
struct Badge {
  const support::supportPinataCrate_s* crate = nullptr;  // null while the slot shows no own crate
  int32_t tag = 0;
  uint32_t count = 0;
  void* itemTexture = nullptr;  // the item's icon, opened for the badge
  void* drawnOver = nullptr;    // the crate picture the texture was drawn from, null until drawn
  render::TextureId target;
  db::dbTexture_s* texture = nullptr;
};

// The XUI elements every badge is drawn with: a canvas the size of the texture holding the crate picture, the item's
// icon and the count.
struct Elements {
  ui::uiXuiHandle root = 0;
  ui::uiXuiHandle crate = 0;
  ui::uiXuiHandle item = 0;
  ui::uiXuiHandle countShadow = 0;
  ui::uiXuiHandle count = 0;
};

// The machine the badges belong to (one shop is open at a time), its slots' badges and the elements.
struct CrateIcons {
  avatarInst_s* machine = nullptr;
  Badge badges[kSlotMachineIcons];
  Elements elements;
};

CrateIcons& Icons() {
  static CrateIcons icons;
  return icons;
}

// The crate an item of the Received Crates list shows when it is one of the player's own with something in it, null
// otherwise (another item, a crate from someone else, an empty one). A received crate's item is an item of tag 172 whose
// label is its index in the crate table; its kind is not 10 (meDisplayReceivedCrates gives it the tag key search's
// answer for 172, which is 1), so the kind is not tested.
const support::supportPinataCrate_s* OwnCrateOf(const Item* item) {
  if (item == nullptr || item->type != kTypeItem || item->tag != kTagCrateSlot) {
    return nullptr;
  }
  if (item->label < 0 || static_cast<uint32_t>(item->label) >= support::supportPinataCrateTableGetCount()) {
    return nullptr;
  }
  const support::supportPinataCrate_s* crate = support::supportPinataCrateTableGetCrate(item->label);
  if ((support::supportPinataCrateGetFlags(crate) & (kCrateReturned | kCrateSentToSelf)) == 0) {
    return nullptr;
  }
  if (crate->topTag == kTagNone || support::supportPinataCrateGetContents(crate) == 0) {
    return nullptr;
  }
  return crate;
}

void CloseItemTexture(Badge& badge) {
  if (badge.itemTexture != nullptr) {
    asset::assetManCloseData(badge.itemTexture);
    badge.itemTexture = nullptr;
  }
}

void ReleaseBadge(Badge& badge) {
  CloseItemTexture(badge);
  if (badge.texture != nullptr) {
    db::dbTextureReleaseDbTexture(badge.texture);
    badge.texture = nullptr;
  }
  render::Release(badge.target);
  badge = Badge{};
}

ui::uiXuiHandle MakeElement(const char16_t* className, ui::uiXuiHandle parent) {
  ui::uiXuiHandle element = 0;
  if (ui::uiXuiCreateObject(className, &element) < 0) {
    return 0;
  }
  if (parent != 0) {
    ui::uiXuiElementAddChild(parent, element);
  }
  return element;
}

void SetTextProperty(ui::uiXuiHandle text, const char16_t* name, const ui::uiXuiPropValue_s& value) {
  uint32_t id = 0;
  if (ui::uiXuiObjectGetPropertyId(text, name, &id) >= 0) {
    ui::uiXuiObjectSetProperty(text, id, 0, &value);
  }
}

// A text of the count in its box (moved down and right by `offset`), styled in a colour.
ui::uiXuiHandle MakeCount(ui::uiXuiHandle root, float offset, uint32_t colour) {
  const ui::uiXuiHandle text = MakeElement(u"XuiText", root);
  const ml::mlVec at{kCountLeft * kSide + offset, kCountTop * kSide + offset, 0.0f};
  ui::uiXuiElementSetPosition(text, &at);
  ui::uiXuiElementSetBounds(text, (kCountRight - kCountLeft) * kSide, (kCountBottom - kCountTop) * kSide);
  SetTextProperty(text, u"TextColor", ui::uiXuiPropValue_s{kPropColour, colour, 0.0f, nullptr});
  SetTextProperty(text, u"PointSize", ui::uiXuiPropValue_s{kPropFloat, 0, kCountPointSize, nullptr});
  SetTextProperty(text, u"TextStyle", ui::uiXuiPropValue_s{kPropInteger, kTextStyleDropShadow | kTextStyleRight | kTextStyleVerticalCentre, 0.0f, nullptr});
  return text;
}

// The elements made on first use: the canvas, the two images and the count's two texts, styled.
bool MakeElements(Elements& elements) {
  if (elements.root != 0) {
    return true;
  }
  elements.root = MakeElement(u"XuiCanvas", 0);
  if (elements.root == 0) {
    return false;
  }
  ui::uiXuiElementSetBounds(elements.root, static_cast<float>(kSide), static_cast<float>(kSide));
  elements.crate = MakeElement(u"XuiImage", elements.root);
  elements.item = MakeElement(u"XuiImage", elements.root);
  elements.countShadow = MakeCount(elements.root, kCountShadowOffset, kCountShadowColour);
  elements.count = MakeCount(elements.root, 0.0f, kCountColour);
  return true;
}

// An image element showing a texture (its dbtexture url) fitted into a square of `size` at (left, top), keeping its
// shape and centred: sized to the texture and scaled, as supportPinataXui_CXuiImageElement_Create sizes its images.
void ShowImage(ui::uiXuiHandle image, void* texture, float left, float top, float size) {
  const auto* const picture = static_cast<const db::dbTexture_s*>(texture);
  const float width = std::max(static_cast<float>(picture->width), 1.0f);
  const float height = std::max(static_cast<float>(picture->height), 1.0f);
  const float scale = size / std::max(width, height);
  char16_t url[kUrlChars];
  ui::uiXuiImageElementSetImagePath(image, ui::uiXuiSystemGetTextureURL(texture, url, kUrlChars));
  ui::uiXuiElementSetBounds(image, width, height);
  const ml::mlVec scaled{scale, scale, 1.0f};
  ui::uiXuiElementSetScale(image, &scaled);
  const ml::mlVec at{left + (size - width * scale) * 0.5f, top + (size - height * scale) * 0.5f, 0.0f};
  ui::uiXuiElementSetPosition(image, &at);
}

// The badge drawn over the crate picture into its texture (made on first use): the elements set to the picture, the
// item's icon and the count, and rendered offscreen as uiSceneRenderToTexture renders a scene into its texture. False
// when nothing could be drawn.
bool DrawBadge(Elements& elements, Badge& badge, void* crateTexture) {
  ui::uiXuiRenderDc_s* const dc = ui::uiXuiRenderGetDevice();
  if (dc == nullptr || badge.itemTexture == nullptr || !MakeElements(elements)) {
    return false;
  }
  if (!badge.target) {
    badge.target = render::CreateGameTexture(kSide, kSide, 1, 1, 0, kTextureFormat, 0, kTextureTypeTexture);
    if (!badge.target) {
      return false;
    }
    badge.texture = db::dbTextureCreateDbTextureFromExistingD3DTexture(badge.target, nullptr);
  }
  ShowImage(elements.crate, crateTexture, (1.0f - kCrateSize) * 0.5f * kSide, (1.0f - kCrateSize) * 0.5f * kSide, kCrateSize * kSide);
  ShowImage(elements.item, badge.itemTexture, (1.0f - kItemSize) * 0.5f * kSide, (1.0f - kItemSize) * 0.5f * kSide, kItemSize * kSide);
  const std::string digits = std::to_string(badge.count);
  const std::u16string count(digits.begin(), digits.end());
  ui::uiXuiTextElementSetText(elements.countShadow, count.c_str());
  ui::uiXuiTextElementSetText(elements.count, count.c_str());

  const support::supportPinataLabelRect_s rect{0, 0, static_cast<int32_t>(kSide), static_cast<int32_t>(kSide)};
  ui::uiOffscreenBegin(&rect);
  ui::uiXuiRenderBeginDrawOffscreen(dc, 0.0f, 0.0f, static_cast<float>(kSide), static_cast<float>(kSide));
  ui::uiXuiMessage_s msg;
  ui::uiXuiRenderData_s data;
  ui::uiBuildRenderMessage(&msg, &data, dc);
  ui::uiXuiSendMessage(elements.root, &msg);
  ui::uiXuiRenderEndDraw(dc);
  render::TextureRef resolved;
  resolved.texture = badge.target;
  ui::uiOffscreenResolve(resolved);
  badge.drawnOver = crateTexture;
  return true;
}

// The badges kept for this machine: another machine's let go first.
CrateIcons& IconsOf(avatarInst_s* machine) {
  CrateIcons& icons = Icons();
  if (icons.machine != machine) {
    CrateIconsRelease(icons.machine);
    icons.machine = machine;
  }
  return icons;
}

}  // namespace

void CrateIconsShowItem(avatarInst_s* machine, uint32_t slot, const Item* item) {
  if (slot >= kSlotMachineIcons) {
    return;
  }
  Badge& badge = IconsOf(machine).badges[slot];
  const support::supportPinataCrate_s* const crate = OwnCrateOf(item);
  if (crate == nullptr) {
    CloseItemTexture(badge);
    badge.crate = nullptr;
    badge.drawnOver = nullptr;
    return;
  }
  const int32_t tag = crate->topTag;
  const uint32_t count = support::supportPinataCrateGetContents(crate);
  if (badge.crate == crate && badge.tag == tag && badge.count == count && badge.itemTexture != nullptr) {
    return;
  }
  if (badge.tag != tag || badge.itemTexture == nullptr) {
    CloseItemTexture(badge);
    uint8_t aid[avatar::kAidSize];
    ui::uiGameGetImageFromTag(tag, aid);
    badge.itemTexture = asset::assetManOpen_821D1CD0(aid);
  }
  badge.crate = crate;
  badge.tag = tag;
  badge.count = count;
  badge.drawnOver = nullptr;
}

void* CrateIconsTexture(avatarInst_s* machine, const Icon* icon, void* texture) {
  CrateIcons& icons = Icons();
  if (icons.machine != machine || texture == nullptr) {
    return texture;
  }
  const Icon* const first = SlotMachineOf(machine)->icons;
  if (icon < first || icon >= first + kSlotMachineIcons) {
    return texture;
  }
  Badge& badge = icons.badges[icon - first];
  if (badge.crate == nullptr) {
    return texture;
  }
  if (badge.drawnOver != texture && !DrawBadge(icons.elements, badge, texture)) {
    return texture;
  }
  return badge.texture;
}

void CrateIconsRelease(avatarInst_s* machine) {
  CrateIcons& icons = Icons();
  if (machine == nullptr || icons.machine != machine) {
    return;
  }
  for (Badge& badge : icons.badges) {
    ReleaseBadge(badge);
  }
  if (icons.elements.root != 0) {
    ui::uiXuiDestroyObject(icons.elements.root);
  }
  icons = CrateIcons{};
}

}  // namespace detip::native::entity::slotmachine
