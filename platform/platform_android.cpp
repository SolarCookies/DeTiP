#include "platform/platform_android.h"

#include <cstdint>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#include <jni.h>

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_iostream.h>
#include <SDL3/SDL_stdinc.h>
#include <SDL3/SDL_system.h>

#include "platform/platform_log.h"

namespace detip::native::platform {

namespace {

// The packed files' list (cmake/android_apk_build.cmake): a line that changes with any of them, then each path. Unpacked last,
// so that it stands beside the files only when they are all there.
constexpr const char* kList = "program.txt";
constexpr const char* kPackedFolder = "program/";

// A file whole: SDL opens a path that is not absolute in the app's own files first and in its assets after them.
bool Read(const std::string& path, std::string& out) {
  size_t size = 0;
  void* data = SDL_LoadFile(path.c_str(), &size);
  if (!data) return false;
  out.assign(static_cast<const char*>(data), size);
  SDL_free(data);
  return true;
}

bool Write(const std::filesystem::path& path, const std::string& bytes) {
  std::error_code error;
  std::filesystem::create_directories(path.parent_path(), error);
  return SDL_SaveFile(path.c_str(), bytes.data(), bytes.size());
}

void Unpack(const std::filesystem::path& folder) {
  std::string packed;
  if (!Read(kList, packed)) {
    LogError("platform: the package has no list of the program's files: {}", SDL_GetError());
    return;
  }
  std::string unpacked;
  if (Read((folder / kList).string(), unpacked) && unpacked == packed) return;
  std::istringstream lines(packed);
  std::string line;
  std::getline(lines, line);  // the version
  uint32_t count = 0;
  while (std::getline(lines, line)) {
    std::string bytes;
    if (!Read(kPackedFolder + line, bytes) || !Write(folder / line, bytes)) {
      LogError("platform: {} could not be unpacked: {}", line, SDL_GetError());
      return;
    }
    ++count;
  }
  Write(folder / kList, packed);
  LogInfo("platform: {} files of the program unpacked into {}", count, folder.string());
}

std::filesystem::path Prepare() {
  const char* storage = SDL_GetAndroidExternalStoragePath();
  if (!storage) storage = SDL_GetAndroidInternalStoragePath();
  const std::filesystem::path folder = storage ? storage : "";
  Unpack(folder);
  return folder;
}

// The app's activity (DetipActivity.java), to call its methods on the thread that asks.
class Activity {
 public:
  Activity() : env_(static_cast<JNIEnv*>(SDL_GetAndroidJNIEnv())), object_(static_cast<jobject>(SDL_GetAndroidActivity())) {}
  ~Activity() {
    if (object_) env_->DeleteLocalRef(object_);
  }
  Activity(const Activity&) = delete;
  Activity& operator=(const Activity&) = delete;

  template <typename... Arguments>
  void Call(const char* name, const char* signature, Arguments... arguments) {
    if (const jmethodID method = Find(name, signature)) {
      env_->CallVoidMethod(object_, method, arguments...);
      Settle(name);
    }
  }

  // Empty for Java's null.
  std::string CallText(const char* name) {
    std::string text;
    const jmethodID method = Find(name, "()Ljava/lang/String;");
    if (!method) return text;
    const jstring result = static_cast<jstring>(env_->CallObjectMethod(object_, method));
    if (!Settle(name) || !result) return text;
    if (const char* letters = env_->GetStringUTFChars(result, nullptr)) {
      text = letters;
      env_->ReleaseStringUTFChars(result, letters);
    }
    env_->DeleteLocalRef(result);
    return text;
  }

 private:
  jmethodID Find(const char* name, const char* signature) {
    if (!env_ || !object_) return nullptr;
    const jclass type = env_->GetObjectClass(object_);
    const jmethodID method = env_->GetMethodID(type, name, signature);
    env_->DeleteLocalRef(type);
    Settle(name);
    return method;
  }

  // False when Java threw: another call before that is cleared would end the program.
  bool Settle(const char* name) {
    if (!env_->ExceptionCheck()) return true;
    env_->ExceptionClear();
    LogError("platform: the app's activity failed in {}", name);
    return false;
  }

  JNIEnv* env_;
  jobject object_;
};

}  // namespace

const std::filesystem::path& AndroidProgramFolder() {
  static const std::filesystem::path folder = Prepare();
  return folder;
}

std::filesystem::path AndroidSharedFolder() {
  const std::string storage = Activity().CallText("sharedStorage");
  if (storage.empty()) return {};
  const std::filesystem::path folder = std::filesystem::path(storage) / "games" / "DeTiP";
  std::error_code error;
  std::filesystem::create_directories(folder, error);
  // Keeps the pictures beside the saves out of the phone's gallery.
  if (error || !SDL_SaveFile((folder / ".nomedia").c_str(), "", 0)) {
    LogError("platform: {} cannot be written to", folder.string());
    return {};
  }
  return folder;
}

void AndroidAskForSharedFolder() {
  Activity().Call("askForSharedStorage", "()V");
}

void AndroidSetSurfaceLines(uint32_t lines) {
  Activity().Call("setSurfaceLines", "(I)V", jint(lines));
}

}  // namespace detip::native::platform
