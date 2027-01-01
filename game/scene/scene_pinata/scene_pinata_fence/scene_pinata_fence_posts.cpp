// scene_pinata_fence_posts, native: the fence posts of the pinata garden, on a grid of 16 unit cells centred on the
// garden: each cell corner holds the avatar of the fence piece whose post stands there.

#include "game/scene/scene_pinata_target.h"

#include <cstring>

#include "game/gl/gl_mem/gl_mem.h"
#include "game/obj/obj.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_obj.h"
#include "game/scene/scene_pinata_target_pending.h"
#include "ml/ml_fpu.h"
#include "core/native.h"

namespace detip::native::scene {

namespace {

constexpr float kInverseCell = 0.0625f;  // 0x821611C8, one over the 16 unit cell
constexpr float kHalfCell = 8.0f;       // 0x82152408

constexpr int32_t kCellSize = 16;
constexpr int32_t kCellShift = 4;

// objMsgId_PinataAvatar_FenceRemoved, sent to the active scene's objects of tag 56.
constexpr uint32_t kMsgFenceRemoved = 341;
constexpr int32_t kFenceRemovedTag = 56;

// The corners of a fence piece: two pairs of x and z.
constexpr int kCorners = 2;
using PostIndexes = int32_t[kCorners * 2];

// The corners a row of the grid.
int32_t GridRow(const scenePinataFencePosts_s* posts) {
  return posts->size / kCellSize + 1;
}

// The grid word of a corner.
Ptr<avatar::avatarInst_s>& GridCell(const scenePinataFencePosts_s* posts, int32_t x, int32_t z) {
  return posts->grid[GridRow(posts) * z + x];
}

// The corners of the avatar's fence piece from its position.
bool AvatarPostIndexes(const scenePinataFencePosts_s* posts, const avatar::avatarInst_s* avatar, uint32_t dir, PostIndexes& indexes) {
  ml::mlVec pos;
  avatar::avatarPosGet(avatar, &pos);
  return meGetPostIndexes(posts, &pos, dir, indexes) != 0;
}

}  // namespace

// scenePinataFencePostsGetCellPos(posts, x, z, pos) (name proposed): pos set to the corner (x, z) on the ground, the
// grid's size halved to centre it; nothing without a grid.
void scenePinataFencePostsGetCellPos(const scenePinataFencePosts_s* posts, int32_t x, int32_t z, ml::mlVec* pos) {
  if (posts->grid == nullptr) {
    return;
  }
  const double cellX = static_cast<double>(static_cast<int32_t>(static_cast<uint32_t>(x) << kCellShift));
  const double cellZ = static_cast<double>(static_cast<int32_t>(static_cast<uint32_t>(z) << kCellShift));
  const float centre = static_cast<float>(posts->size) * 0.5f;
  *pos = {static_cast<float>(cellX) - centre, 0.0f, static_cast<float>(cellZ) - centre};
}
DETIP_NATIVE(sub_8253FAA0, scenePinataFencePostsGetCellPos);

// meGetPostIndexes(posts, pos, dir, out): the two corners at the ends of a fence piece at pos: half a cell to either
// side along x for dir 0 and 2, along z for dir 1 and 3 (the order flips between 0 and 2, and 1 and 3; another dir
// gives the same corner twice), each moved into the grid by the posts' half span, as corner indexes. Returns 0 as soon
// as one falls outside the grid (its indexes still written), else 1.
int32_t meGetPostIndexes(const scenePinataFencePosts_s* posts, const ml::mlVec* pos, uint32_t dir, int32_t* out) {
  const float span = posts->halfSpan;
  for (int i = 0; i < kCorners; ++i) {
    float x = pos->x;
    float z = pos->z;
    const bool first = i == 0;
    switch (dir) {
      case 0:
        x = first ? x + kHalfCell : x - kHalfCell;
        break;
      case 1:
        z = first ? z - kHalfCell : z + kHalfCell;
        break;
      case 2:
        x = first ? x - kHalfCell : x + kHalfCell;
        break;
      case 3:
        z = first ? z + kHalfCell : z - kHalfCell;
        break;
      default:
        break;
    }
    x += span;
    z += span;
    const int32_t cellX = ml::fpu::ConvertToInt32TowardZero((x + kHalfCell) * kInverseCell);
    const int32_t cellZ = ml::fpu::ConvertToInt32TowardZero((z + kHalfCell) * kInverseCell);
    out[i * 2] = cellX;
    out[i * 2 + 1] = cellZ;
    const int32_t last = GridRow(posts);
    if (cellX < 0 || cellX > last || cellZ < 0 || cellZ > last) {
      return 0;
    }
  }
  return 1;
}
DETIP_NATIVE(sub_8253F8E8, meGetPostIndexes);

// scenePinataFencePostsConstruct(garden): the posts of a garden of its largest size (its half span from half of it),
// with a cleared grid when the size is above 0.
scenePinataFencePosts_s* scenePinataFencePostsConstruct(const garden::gardenMain_s* garden) {
  scenePinataFencePosts_s* const posts = static_cast<scenePinataFencePosts_s*>(gl::glMemAllocCleared(sizeof(scenePinataFencePosts_s)));
  const int32_t size = garden::gardenMainGetMaxSize(garden);
  posts->size = size;
  posts->halfSpan = static_cast<float>(garden::gardenMainGetMaxHalfSize(garden));
  if (size > 0) {
    const int32_t row = size / kCellSize + 1;
    const uint32_t bytes = static_cast<uint32_t>(row * row) * static_cast<uint32_t>(sizeof(Ptr<avatar::avatarInst_s>));
    Ptr<avatar::avatarInst_s>* const grid = static_cast<Ptr<avatar::avatarInst_s>*>(gl::glMemAlloc(bytes));
    posts->grid = grid;
    std::memset(grid, 0, bytes);
  }
  return posts;
}
DETIP_NATIVE(sub_8253FB20, scenePinataFencePostsConstruct);

// scenePinataFencePostsAdd(posts, avatar, dir): the avatar's fence piece standing at both its corners that are free.
void scenePinataFencePostsAdd(scenePinataFencePosts_s* posts, avatar::avatarInst_s* avatar, uint32_t dir) {
  PostIndexes indexes{};
  if (posts->grid == nullptr || !AvatarPostIndexes(posts, avatar, dir, indexes)) {
    return;
  }
  for (int i = 0; i < kCorners; ++i) {
    Ptr<avatar::avatarInst_s>& cell = GridCell(posts, indexes[i * 2], indexes[i * 2 + 1]);
    if (cell == nullptr) {
      cell = avatar;
    }
  }
}
DETIP_NATIVE(sub_8253FC08, scenePinataFencePostsAdd);

// scenePinataFencePostsRemove(posts, avatar, dir): the avatar taken off the corners it holds; when it held one, the
// active scene's objects of tag 56 are told a fence piece was removed.
void scenePinataFencePostsRemove(scenePinataFencePosts_s* posts, avatar::avatarInst_s* avatar, uint32_t dir) {
  PostIndexes indexes{};
  if (posts->grid == nullptr || !AvatarPostIndexes(posts, avatar, dir, indexes)) {
    return;
  }
  bool removed = false;
  for (int i = 0; i < kCorners; ++i) {
    Ptr<avatar::avatarInst_s>& cell = GridCell(posts, indexes[i * 2], indexes[i * 2 + 1]);
    if (cell == avatar) {
      cell = nullptr;
      removed = true;
    }
  }
  if (!removed) {
    return;
  }
  obj::objMsg_s msg;
  obj::objMsgInit(&msg, kMsgFenceRemoved);
  sceneObjMsgSendToAllWithTag(app::appSceneGetActiveScene(), &msg, kFenceRemovedTag);
}
DETIP_NATIVE(sub_8253FCE0, scenePinataFencePostsRemove);

// scenePinataFencePostsUpdate(posts, avatar, dir, cornersFree): for each corner of the avatar's fence piece whether
// it is free or the avatar's own (both 1 without a grid or when a corner is outside it).
void scenePinataFencePostsUpdate(const scenePinataFencePosts_s* posts, const avatar::avatarInst_s* avatar, uint32_t dir, int32_t* cornersFree) {
  cornersFree[0] = 1;
  cornersFree[1] = 1;
  PostIndexes indexes{};
  if (posts->grid == nullptr || !AvatarPostIndexes(posts, avatar, dir, indexes)) {
    return;
  }
  for (int i = 0; i < kCorners; ++i) {
    const avatar::avatarInst_s* const held = GridCell(posts, indexes[i * 2], indexes[i * 2 + 1]);
    cornersFree[i] = held == avatar || held == nullptr ? 1 : 0;
  }
}
DETIP_NATIVE(sub_8253FDF8, scenePinataFencePostsUpdate);

// scenePinataFencePostsGetAreHere(posts, pos, dir): which corners of a fence piece at pos have a post: bit 0 the
// second, bit 1 the first (0 without a grid or when a corner is outside it).
uint32_t scenePinataFencePostsGetAreHere(const scenePinataFencePosts_s* posts, const ml::mlVec* pos, uint32_t dir) {
  if (posts->grid == nullptr) {
    return 0;
  }
  const ml::mlVec local = *pos;
  PostIndexes indexes{};
  if (meGetPostIndexes(posts, &local, dir, indexes) == 0) {
    return 0;
  }
  const uint32_t second = GridCell(posts, indexes[2], indexes[3]) != nullptr ? 1u : 0u;
  return GridCell(posts, indexes[0], indexes[1]) != nullptr ? second | 2u : second;
}
DETIP_NATIVE(sub_8253FEB8, scenePinataFencePostsGetAreHere);

}  // namespace detip::native::scene
