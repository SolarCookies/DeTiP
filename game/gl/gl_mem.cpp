// gl_mem, native: the memory system's workspace (Me, a glMemWorkspace_s), its construction and destruction at exit.

#include <cstdlib>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/gl/gl_mem/gl_mem.h"

namespace detip::native::gl {

// `dynamic initializer for 'Me''(): constructs the workspace's physical free list empty (FreeList<20,3>::FreeList: the
// header cleared and every node cleared) and registers its destructor with atexit.
void glMemWorkspaceDynamicInitializer() {
  FreeList_s& freeList = glMemGetWorkspace()->physicalFreeList;
  freeList.stats = 0;
  for (uint8_t& count : freeList.count) {
    count = 0;
  }
  for (FreeListNode_s& node : freeList.node) {
    node.size = 0;
    node.address = nullptr;
  }
  std::atexit(glMemWorkspaceDynamicAtexitDestructor);
}
DETIP_NATIVE(sub_82B16358, glMemWorkspaceDynamicInitializer);

// `dynamic atexit destructor for 'Me''(): FreeList<20,3>::~FreeList, every cached physical block given back.
void glMemWorkspaceDynamicAtexitDestructor() {
  for (FreeListNode_s& node : glMemGetWorkspace()->physicalFreeList.node) {
    if (node.address != nullptr) {
      Free(node.address);
      node.address = nullptr;
      node.size = 0;
    }
  }
}
DETIP_NATIVE(sub_82B1C138, glMemWorkspaceDynamicAtexitDestructor);

}  // namespace detip::native::gl
