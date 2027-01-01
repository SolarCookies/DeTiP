#pragma once

// What passes keep between frames (their shaders, pipelines, constants and own targets), one object of each type,
// made at first use on the render thread and dropped when the renderer stops, before its device goes. NVRHI objects
// must not outlive their device, so no pass keeps them in a static.
//
//   UiResources& r = context.cache->Get<UiResources>();

#include <atomic>
#include <cstddef>
#include <memory>
#include <utility>
#include <vector>

namespace detip::native::render::frame {

class FrameCache {
 public:
  template <typename T>
  T& Get() {
    const size_t place = kPlace<T>;
    if (place >= entries_.size() || entries_[place] == nullptr) {
      auto made = std::make_unique<Holder<T>>();
      if (place >= entries_.size()) {
        entries_.resize(place + 1);
      }
      entries_[place] = std::move(made);
    }
    return static_cast<Holder<T>*>(entries_[place].get())->value;
  }

  void Clear() { entries_.clear(); }

 private:
  struct Entry {
    virtual ~Entry() = default;
  };
  template <typename T>
  struct Holder final : Entry {
    T value;
  };

  static size_t NextPlace() {
    static std::atomic<size_t> next{0};
    return next.fetch_add(1);
  }

  // Each type's place in the list, given out once as the program starts: draws ask for theirs, so it is found without a
  // search.
  template <typename T>
  inline static const size_t kPlace = NextPlace();

  std::vector<std::unique_ptr<Entry>> entries_;
};

}  // namespace detip::native::render::frame
