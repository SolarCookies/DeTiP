// award_id_generator, native: walks every award there is, category by category, through the requirement aids of each.

#include "game/award/award.h"
#include "game/award/award_pending.h"
#include "game/table/table_types.h"
#include "core/native.h"
#include "core/native_alloc.h"

namespace detip::native::award {

namespace {

constexpr char kWildcardFormat[] = "%s%s_*";  // 0x8212AEE8
constexpr uint32_t kAidTextSize = 128;

}  // namespace

// The id generator's workspace (0x83A58730).
awardIdGeneratorWorkspace_s* awardIdGeneratorGetWorkspace() {
  static awardIdGeneratorWorkspace_s* const workspace = New<awardIdGeneratorWorkspace_s>();
  return workspace;
}

// meSetNewCategory(): the requirement aids of the generator's category listed afresh ("aid_reqspinata_pinata_awards_
// <category>_*"), the walk back before the first.
void meSetNewCategory() {
  awardIdGeneratorWorkspace_s* generator = awardIdGeneratorGetWorkspace();
  if (generator->assetsInCategory != nullptr) {
    asset::assetIdArrayFree(generator->assetsInCategory);
    generator->assetsInCategory = nullptr;
  }
  generator->assetsInCategory = asset::assetIdArrayAllocX(128u, 0u);
  char wildcard[kAidTextSize];
  asset::assetIdPrintf(wildcard, kWildcardFormat, kReqsAidPrefix, generator->catId.string);
  asset::assetDbGetList(generator->assetsInCategory, wildcard);
  generator->index = -1;
}
DETIP_NATIVE(sub_822B03C0, meSetNewCategory);

// awardIdGeneratorGetNext(id): the next award into id; past a category's last aid the walk moves to the next category.
// 0 once the last category is done (or the current one is not found).
int32_t awardIdGeneratorGetNext(awardId_s* id) {
  char name[kCategoryIdSize];
  awardIdGeneratorWorkspace_s* generator = awardIdGeneratorGetWorkspace();
  for (;;) {
    const ds::dsList2_s& aids = generator->assetsInCategory->aidList;
    for (int32_t index = generator->index + 1; generator->index = index, index < static_cast<int32_t>(aids.listSize); ++index) {
      const char* aid = reinterpret_cast<const char*>(aids.base + aids.blockSize * static_cast<uint32_t>(index));
      if (aid != nullptr) {
        awardIdSetFromReqAid(id, aid);
        return 1;
      }
    }
    const awardCategoryWorkspace_s* categories = awardCategoryGetWorkspace();
    int32_t current = 0;
    while (current < categories->numCategories) {
      const awardCategory_Insert_Structure_s& entry = categories->categories[current];
      libcmt::sprintf_s(name, kCategoryIdSize, kCategoryNameFormat, entry.category.c_str(), entry.subcategory.c_str());
      if (gl::glStringCompare(generator->catId.string, name) == 0) {
        break;
      }
      ++current;
    }
    if (!(current < categories->numCategories - 1)) {
      return 0;
    }
    const awardCategory_Insert_Structure_s& next = categories->categories[current + 1];
    libcmt::sprintf_s(generator->catId.string, kCategoryIdSize, kCategoryNameFormat, next.category.c_str(), next.subcategory.c_str());
    meSetNewCategory();
  }
}
DETIP_NATIVE(sub_822B0448, awardIdGeneratorGetNext);

}  // namespace detip::native::award
