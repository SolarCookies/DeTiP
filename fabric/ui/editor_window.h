#pragma once

// What every editor's window has: one is open for a thing at a time, it says in its title when something isn't saved, and
// asks before it closes with that. And the editors open now, each a window of its own.

#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include <imgui.h>

namespace detip::native::fabric::ui {

class EditorWindow {
 public:
  virtual ~EditorWindow() = default;
  // What it edits: an asset's path, or a mod's folder with what of it.
  virtual std::string_view key() const = 0;
  virtual bool Changed() const = 0;
  virtual bool Save() = 0;
  // Its window. False once it's closed.
  virtual bool Draw() = 0;
  // In front of the others, for one asked for that is open already.
  void Focus() { focus_ = true; }

 protected:
  // The window round what Draw draws, which it draws when Begin says so and always ends. End says whether it stays open.
  bool Begin(const std::string& title);
  bool End();
  // Makes the window at least that wide, in lines of text, once: for one that has more to show than it first had.
  void Widen(float lines) { widen_ = lines; }

 private:
  bool focus_ = true;
  bool new_ = true;
  float place_ = 0.0f;  // how many steps from the first window's place it opens at
  bool open_ = true;
  float widen_ = 0.0f;
  ImVec2 at_, size_;  // as it was last drawn
};

class Editors {
 public:
  using Make = std::function<std::unique_ptr<EditorWindow>()>;
  // The editor of `key`, made when it isn't open.
  void Open(std::string_view key, const Make& make);
  void Draw();
  bool Changed() const;
  // Closes those of a path and of what is inside it, as they are.
  void Close(std::string_view path);
  void CloseAll();
  size_t size() const { return windows_.size(); }
  const std::vector<std::unique_ptr<EditorWindow>>& windows() const { return windows_; }

 private:
  std::vector<std::unique_ptr<EditorWindow>> windows_;
  std::vector<std::unique_ptr<EditorWindow>> opened_;  // since the last Draw: one may open another as it's drawn
};

}  // namespace detip::native::fabric::ui
