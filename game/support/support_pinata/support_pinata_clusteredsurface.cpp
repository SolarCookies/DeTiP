// support_pinata_clusteredsurface, native: a surface split into clusters (the clustered effects on the race tracks): a
// grid of cells, each owned by a cluster, and random points per cluster that the clusters grow from.

#include <bit>
#include <cmath>
#include <cstdint>

#include "core/native.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_garden_pending.h"
#include "ml/ml_fpu.h"

namespace detip::native::support {

namespace {

// The random number the clusters inline: a linear congruential step, then its 23 low bits as a float from 1 up to 2.
constexpr uint32_t kRandomMultiplier = 1664525;
constexpr uint32_t kRandomIncrement = 1013904223;

float NextRandom(supportPinataClusteredSurface_s* surface) {
  surface->seed = surface->seed * kRandomMultiplier + kRandomIncrement;
  return std::bit_cast<float>((surface->seed & 0x7FFFFFu) | 0x3F800000u);
}

// The seed taken from the time since start up when none is given.
uint32_t SeedOrTime(uint32_t seed) {
  if (seed == 0) {
    seed = static_cast<uint32_t>(platform::PerformanceCounterSinceStart());
  }
  return seed;
}

// A divw's trap: twi on a zero divisor, and on the one overflowing division (INT_MIN by -1). The guest stops there.
void TrapOnBadDivide(int32_t dividend, int32_t divisor) {
  if (divisor == 0 || (divisor == -1 && dividend == INT32_MIN)) {
    __builtin_trap();
  }
}

// The growth state of a cluster: nine fit in the state array, a tenth is the word after it.
int32_t ClusterDone(const supportPinataClusteredSurface_s* surface, int32_t cluster) {
  if (cluster < static_cast<int32_t>(kClusterStates)) {
    return surface->clusterState[cluster].done;
  }
  return static_cast<int32_t>(surface->unknown_60);
}

}  // namespace

// supportPinataClusteredSurfaceInit(surface, seed): the random seed set (from the time since start up when 0) and every
// cell of the grid given to a random cluster, each cluster taking an even share; a cell whose cluster is full goes to
// the first cluster with room, or to the overflow cluster once none has.
void supportPinataClusteredSurfaceInit(supportPinataClusteredSurface_s* surface, uint32_t seed) {
  seed = SeedOrTime(seed);
  const int32_t height = surface->height;
  const int32_t clusters = surface->clusters;
  const int32_t cells = static_cast<int32_t>(static_cast<uint32_t>(surface->width) * static_cast<uint32_t>(height));
  surface->seed = seed;
  const int32_t share = clusters != 0 && !(cells == INT32_MIN && clusters == -1) ? cells / clusters : 0;
  const int32_t leftOver = static_cast<int32_t>(static_cast<uint32_t>(cells) - static_cast<uint32_t>(share) * static_cast<uint32_t>(clusters));
  const float shareValue = static_cast<float>(share);
  surface->cellsPerCluster = shareValue;
  TrapOnBadDivide(cells, clusters);
  surface->cellsLeftOver = static_cast<float>(leftOver);

  uint32_t quotas[kClustersMax * 2] = {};
  if (clusters > 0) {
    const uint32_t quota = static_cast<uint32_t>(ml::ConvertToInt32TowardZero(shareValue));
    for (int32_t i = 0; i < clusters; ++i) {
      quotas[i] = quota;
    }
  }
  if (height <= 0) {
    return;
  }
  for (int32_t row = 0; row < surface->height; ++row) {
    for (int32_t column = 0; column < surface->width; ++column) {
      const float count = static_cast<float>(surface->clusters);
      surface->seed = surface->seed * kRandomMultiplier + kRandomIncrement;
      const float random = std::bit_cast<float>((surface->seed & 0x7FFFFFu) | 0x3F800000u);
      uint32_t cluster = static_cast<uint32_t>(ml::ConvertToInt32TowardZero((random - 1.0f) * count));
      if (quotas[cluster] != 0) {
        quotas[cluster] -= 1;
      } else {
        // The first cluster with room left, else the overflow cluster. The original also steps a modulo of the picked
        // cluster here that nothing reads.
        bool found = false;
        for (int32_t i = 0; i < surface->clusters; ++i) {
          if (static_cast<int32_t>(quotas[i]) > 0) {
            quotas[i] -= 1;
            cluster = static_cast<uint32_t>(i);
            found = true;
            break;
          }
        }
        if (!found) {
          surface->cellsLeftOver -= 1.0f;
          cluster = surface->overflowCluster;
        }
      }
      const uint32_t cell = static_cast<uint32_t>(surface->width) * static_cast<uint32_t>(row) + static_cast<uint32_t>(column);
      surface->grid[cell] = cluster;
    }
  }
}
DETIP_NATIVE(sub_82573828, supportPinataClusteredSurfaceInit);

// meInitRandomiseClusterPoints(surface, seed): the random seed set (from the time since start up when 0), and every
// cluster's points placed at random over the grid; the timer cleared.
void meInitRandomiseClusterPoints(supportPinataClusteredSurface_s* surface, uint32_t seed) {
  surface->seed = SeedOrTime(seed);
  gl::glMemClear1(surface->points, 0, static_cast<uint32_t>(sizeof(surface->points)));
  for (int32_t cluster = 0; cluster < surface->clusters; ++cluster) {
    for (int32_t i = 0; i < surface->pointsPerCluster; ++i) {
      supportPinataClusteredSurfacePoint_s& point = surface->points[cluster][i];
      const float column = NextRandom(surface);
      const float width = static_cast<float>(surface->width);
      const float height = static_cast<float>(surface->height);
      const float row = NextRandom(surface);
      point.column = (column - 1.0f) * width;
      point.row = (row - 1.0f) * height;
    }
  }
  surface->timerCount = 0;
  surface->timer = 0.0f;
}
DETIP_NATIVE(sub_82573A80, meInitRandomiseClusterPoints);

// meRunClusterAlgorithm(surface): one growth step: each growing cluster's cells look for the cluster's nearest point
// and walk from it toward the cell by the growth step; the first cell on the way owned by a higher cluster swaps owners
// with this one. The timer ends when its count runs out.
void meRunClusterAlgorithm(supportPinataClusteredSurface_s* surface) {
  const uint32_t count = surface->timerCount - 1u;
  surface->timerCount = count;
  if (count == 0) {
    surface->timer = 0.0f;
    surface->timerCount = 0;
  }
  uint32_t* const grid = surface->grid;
  for (int32_t cluster = 0; cluster < surface->clusters; ++cluster) {
    const supportPinataClusteredSurfacePoint_s* const points = surface->points[cluster];
    if (ClusterDone(surface, cluster) != 0) {
      continue;
    }
    for (int32_t y = 0; y < surface->height; ++y) {
      for (int32_t x = 0; x < surface->width; ++x) {
        const int32_t width = surface->width;
        const uint32_t cell = static_cast<uint32_t>(width * y + x);
        if (static_cast<int32_t>(grid[cell]) != cluster) {
          continue;
        }
        const float fx = static_cast<float>(x);
        const float fy = static_cast<float>(y);
        // The cluster's nearest point to the cell.
        const supportPinataClusteredSurfacePoint_s* nearest = points;
        const float firstDx = fx - points[0].column;
        const float firstDy = fy - points[0].row;
        float nearestDistance = std::sqrt(firstDy * firstDy + firstDx * firstDx);
        const int32_t pointCount = surface->pointsPerCluster;
        if (pointCount > 1) {
          const supportPinataClusteredSurfacePoint_s* point = points + 1;
          for (int32_t left = pointCount - 1; left != 0; --left, ++point) {
            const float dx = fx - point->column;
            const float dy = fy - point->row;
            const float distance = std::sqrt(dx * dx + dy * dy);
            if (distance < nearestDistance) {
              nearest = point;
              nearestDistance = distance;
            }
          }
        }
        // The step from the nearest point toward the cell.
        const float originRow = nearest->row;
        float stepRow = fy - originRow;
        const float originColumn = nearest->column;
        float stepColumn = fx - originColumn;
        const float squared = stepColumn * stepColumn + stepRow * stepRow;
        if (!(squared == 0.0f)) {
          const float scale = surface->step / std::sqrt(squared);
          stepRow *= scale;
          stepColumn *= scale;
        }
        float row = originRow + stepRow;
        float column = originColumn + stepColumn;
        const auto walked = [&] {
          const float dr = row - originRow;
          const float dc = column - originColumn;
          return std::sqrt(dc * dc + dr * dr);
        };
        if (!(walked() < nearestDistance)) {
          continue;
        }
        do {
          const int32_t column32 = ml::ConvertToInt32TowardZero(static_cast<double>(column));
          const int32_t row32 = ml::ConvertToInt32TowardZero(static_cast<double>(row));
          const uint32_t other = static_cast<uint32_t>(row32 * width + column32);
          const int32_t owner = static_cast<int32_t>(grid[other]);
          if (cluster < owner) {
            grid[cell] = static_cast<uint32_t>(owner);
            grid[other] = static_cast<uint32_t>(cluster);
            break;
          }
          row += stepRow;
          column += stepColumn;
        } while (walked() < nearestDistance);
      }
    }
  }
}
DETIP_NATIVE(sub_82573BE0, meRunClusterAlgorithm);

}  // namespace detip::native::support
