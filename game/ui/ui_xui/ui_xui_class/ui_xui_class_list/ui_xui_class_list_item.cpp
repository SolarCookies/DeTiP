// ui_xui_class_list_item, native: the items of XuiClassList_c: four slots of an html text and an image each, and the
// images' loading (asset textures, pinata labels, textures that exist) and purging.

#include <algorithm>
#include <cstring>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/asset/asset_aid.h"
#include "game/db/db.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/support/support_pinata_label.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_module_pending.h"

namespace detip::native::ui {

namespace {

constexpr int32_t kPurgeFrames = 30;
constexpr uint32_t kUrlLength = 32;

// A loaded image's texture let go: an asset texture's unit closed, a label's db texture and render texture released,
// a wrapped texture's db texture released.
void ReleaseImage(uiXuiListImage_s* image, void* data) {
  const uint32_t kind = image->kind;
  if (kind < 3) {
    if (kind == kXuiListImageAsset) {
      asset::assetManCloseUnitX(asset::meFindUnitByData(data));
    } else if (kind == kXuiListImageLabel) {
      db::dbTextureReleaseDbTexture(static_cast<db::dbTexture_s*>(data));
      render::Release(image->texture);
      image->texture = render::TextureId{};
    } else {
      db::dbTextureReleaseDbTexture(static_cast<db::dbTexture_s*>(data));
    }
    image->data = nullptr;
  }
}

}  // namespace

// uiXuiClassListItemKill(item): the item's fields cleared, its images purged at once, its four texts deleted and image
// blocks freed.
void uiXuiClassListItemKill(uiXuiListItem_s* item) {
  item->check = 0;
  item->enable = 0;
  item->unknown_28 = 0;
  uiXuiClassListItemPurgeImages(item, 1);
  for (uiXuiListItemSlot_s& slot : item->slots) {
    uiXuiHtmlText_s* text = slot.text;
    if (text != nullptr) {
      uiXuiHtmlTextDestroy(text);
      slot.text = nullptr;
    }
    uiXuiListImage_s* image = slot.image;
    if (image != nullptr) {
      gl::glMemFree(image);
      slot.image = nullptr;
    }
  }
}
DETIP_NATIVE(sub_822910A8, uiXuiClassListItemKill);

// uiXuiClassListItemSetText(item, slot, text): a new html text in the slot, its icon tokens expanded from `text`.
int32_t uiXuiClassListItemSetText(uiXuiListItem_s* item, uint32_t slot, const char16_t* text) {
  uiXuiHtmlText_s* html = uiXuiHtmlTextCreate();
  item->slots[slot].text = html;
  return static_cast<int32_t>(uiTextExpandIconTokens(html, text, 0, 0, 8, 0));
}
DETIP_NATIVE(sub_82291120, uiXuiClassListItemSetText);

// uiXuiClassListItemSetImage(item, slot, id): an asset texture image of the 8 byte asset id in the slot, unless the
// id is missing or zero.
void uiXuiClassListItemSetImage(uiXuiListItem_s* item, uint32_t slot, const uint8_t* id) {
  if (id == nullptr || !asset::AidIsSet(id)) {
    return;
  }
  uiXuiListImage_s* image = static_cast<uiXuiListImage_s*>(gl::glMemAllocCleared(sizeof(uiXuiListImage_s)));
  image->kind = kXuiListImageAsset;
  if (image->source.bytes != id) {
    std::memcpy(image->source.bytes, id, 8);
  }
  item->slots[slot].image = image;
}
DETIP_NATIVE(sub_82291180, uiXuiClassListItemSetImage);

// uiXuiClassListItemSetImageFromPinataLabel(item, slot, label): a pinata label image of the 10 byte label in the slot.
void uiXuiClassListItemSetImageFromPinataLabel(uiXuiListItem_s* item, uint32_t slot, const uint8_t* label) {
  uiXuiListImage_s* image = static_cast<uiXuiListImage_s*>(gl::glMemAllocCleared(sizeof(uiXuiListImage_s)));
  image->kind = kXuiListImageLabel;
  if (image->source.bytes != label) {
    std::memcpy(image->source.bytes, label, 10);
  }
  item->slots[slot].image = image;
}
DETIP_NATIVE(sub_82291238, uiXuiClassListItemSetImageFromPinataLabel);

// uiXuiClassListItemPurgeImages(item, force): every loaded image of the item counts down its purge timer (starting it
// at 30 frames); one whose timer ran out, or every one with force, lets its texture go and is reset.
void uiXuiClassListItemPurgeImages(uiXuiListItem_s* item, uint32_t force) {
  for (uiXuiListItemSlot_s& slot : item->slots) {
    uiXuiListImage_s* image = slot.image;
    if (image == nullptr) {
      continue;
    }
    void* data = image->data;
    if (data == nullptr) {
      continue;
    }
    const int32_t timer = image->timer;
    if (timer == 0) {
      image->timer = kPurgeFrames;
    } else if (timer > 0) {
      image->timer = timer - 1;
    }
    if (image->timer != 0 && force == 0) {
      continue;
    }
    ReleaseImage(image, data);
    image->uses = 0;
    image->url[0] = 0;
    image->loaded = 0;
    image->timer = 0;
  }
}
DETIP_NATIVE(sub_822912D8, uiXuiClassListItemPurgeImages);

// meLoadImageItem(image): an image not loaded yet gets its texture and url once: a texture that exists wrapped in a
// db texture, a pinata label's texture made from the garden's labels, or an asset texture opened when it exists (its
// url naming the unit's data). A pending purge is called off.
void meLoadImageItem(uiXuiListImage_s* image) {
  if (image->data == nullptr && image->loaded == 0) {
    const uint32_t kind = image->kind;
    image->loaded = 1;
    if (kind == kXuiListImageTexture) {
      db::dbTexture_s* texture = db::dbTextureCreateDbTextureFromExistingD3DTexture(image->source.texture, nullptr);
      image->data = texture;
      uiXuiSystemGetTextureURL(texture, image->url, kUrlLength);
      ++image->uses;
    } else if (kind == kXuiListImageLabel) {
      garden::gardenMain_s* garden = garden::gardenMainGetGarden();
      if (garden != nullptr) {
        const auto* label = reinterpret_cast<const support::supportPinataLabelRawData_s*>(image->source.bytes);
        db::dbTexture_s* texture = support::supportPinataLabelCreateTextureFromRawData(&image->texture, label, garden::gardenMainGetLabels(garden));
        const uint32_t uses = image->uses;
        image->data = texture;
        image->uses = uses + 1;
        uiXuiSystemGetTextureURL(texture, image->url, kUrlLength);
      }
    } else if (kind == kXuiListImageAsset) {
      const uint8_t* id = image->source.bytes;
      if (asset::AidIsSet(id) && asset::assetDbExists(id) != 0) {
        void* unit = asset::assetManOpen_821D1CD0(id);
        if (unit != nullptr) {
          const uint32_t uses = image->uses;
          image->data = unit;
          image->uses = uses + 1;
          uiXuiTextureUrlWrite(image->url, kUrlLength, unit);
        }
      }
    }
  }
  image->timer = std::min(image->timer, 0);
}
DETIP_NATIVE(sub_822913A8, meLoadImageItem);

}  // namespace detip::native::ui
