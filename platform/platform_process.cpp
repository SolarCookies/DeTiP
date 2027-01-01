#include "platform/platform_process.h"

#include <cstdio>
#include <cstdlib>

#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_iostream.h>
#include <SDL3/SDL_process.h>
#include <SDL3/SDL_properties.h>

#if defined(_WIN32)
#include <windows.h>

#include <shellapi.h>
#elif defined(SDL_PLATFORM_MACOS)
#include <crt_externs.h>
#else
#include <fstream>
#endif

#include "core/program_folder.h"
#include "platform/platform_files.h"
#include "platform/platform_log.h"

namespace detip::native::platform {

namespace {

// The arguments as SDL takes them, ended by a null.
std::vector<const char*> ArgumentPointers(const std::vector<std::string>& arguments) {
  std::vector<const char*> argv;
  for (const std::string& argument : arguments) argv.push_back(argument.c_str());
  argv.push_back(nullptr);
  return argv;
}

SDL_Process* Create(const std::vector<std::string>& arguments) {
  const std::vector<const char*> argv = ArgumentPointers(arguments);
  SDL_Process* process = SDL_CreateProcess(argv.data(), false);
  if (!process) LogError("platform: {} could not be started: {}", arguments.empty() ? std::string() : arguments.front(), SDL_GetError());
  return process;
}

}  // namespace

std::filesystem::path ExecutablePath() {
#if defined(_WIN32)
  return ExecutableFolder() / "detip_native.exe";
#elif defined(__APPLE__)
  return ProgramFile();  // in a bundle the program is not in the folder of its data
#else
  return ExecutableFolder() / "detip_native";
#endif
}

std::filesystem::path RestartPath() {
  const std::filesystem::path image = AppImagePath();
  return image.empty() ? ExecutablePath() : image;
}

std::vector<std::string> CommandLine() {
  std::vector<std::string> arguments;
#if defined(_WIN32)
  int count = 0;
  LPWSTR* const wide = CommandLineToArgvW(GetCommandLineW(), &count);
  for (int i = 0; wide != nullptr && i < count; ++i) {
    std::string argument(static_cast<size_t>(WideCharToMultiByte(CP_UTF8, 0, wide[i], -1, nullptr, 0, nullptr, nullptr)), '\0');
    WideCharToMultiByte(CP_UTF8, 0, wide[i], -1, argument.data(), static_cast<int>(argument.size()), nullptr, nullptr);
    argument.resize(argument.empty() ? 0 : argument.size() - 1);  // without its terminator
    arguments.push_back(std::move(argument));
  }
  LocalFree(wide);
#else
#if defined(SDL_PLATFORM_MACOS)
  const char* const* const given = *_NSGetArgv();
  for (int i = 0; i < *_NSGetArgc(); ++i) arguments.emplace_back(given[i]);
#elif !defined(SDL_PLATFORM_IOS)  // where an app is given none and can start no other
  std::ifstream line("/proc/self/cmdline", std::ios::binary);
  for (std::string argument; std::getline(line, argument, '\0');) arguments.push_back(argument);
#endif
#endif
  if (arguments.empty()) arguments.push_back(ExecutablePath().string());
  return arguments;
}

int32_t RunProcess(const std::vector<std::string>& arguments) {
  SDL_Process* process = Create(arguments);
  if (!process) return -1;
  int exitCode = -1;
  if (!SDL_WaitProcess(process, true, &exitCode)) exitCode = -1;
  SDL_DestroyProcess(process);
  return exitCode;
}

bool StartProcess(const std::vector<std::string>& arguments) {
  SDL_Process* process = Create(arguments);
  if (!process) return false;
  SDL_DestroyProcess(process);
  return true;
}

ChildProcess::~ChildProcess() {
  Stop();
}

bool ChildProcess::Start(const std::vector<std::string>& arguments) {
  Stop();
  std::vector<const char*> argv = ArgumentPointers(arguments);
  const SDL_PropertiesID properties = SDL_CreateProperties();
  SDL_SetPointerProperty(properties, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, argv.data());
  SDL_SetNumberProperty(properties, SDL_PROP_PROCESS_CREATE_STDIN_NUMBER, SDL_PROCESS_STDIO_NULL);
  SDL_SetNumberProperty(properties, SDL_PROP_PROCESS_CREATE_STDOUT_NUMBER, SDL_PROCESS_STDIO_APP);
  SDL_SetBooleanProperty(properties, SDL_PROP_PROCESS_CREATE_STDERR_TO_STDOUT_BOOLEAN, true);
#if defined(_WIN32)
  // Without a console window; elsewhere this would let go of the process.
  SDL_SetBooleanProperty(properties, SDL_PROP_PROCESS_CREATE_BACKGROUND_BOOLEAN, true);
#endif
  process_ = SDL_CreateProcessWithProperties(properties);
  if (!process_) LogError("platform: {} could not be started: {}", arguments.empty() ? std::string() : arguments.front(), SDL_GetError());
  SDL_DestroyProperties(properties);
  return process_ != nullptr;
}

std::vector<std::string> ChildProcess::TakeLines() {
  std::vector<std::string> lines;
  SDL_Process* const process = static_cast<SDL_Process*>(process_);
  SDL_IOStream* const output = process ? SDL_GetProcessOutput(process) : nullptr;
  if (!output) return lines;
  char buffer[4096];
  for (size_t read = 0; (read = SDL_ReadIO(output, buffer, sizeof(buffer))) > 0;) partial_.append(buffer, read);
  size_t start = 0;
  for (size_t end = 0; (end = partial_.find('\n', start)) != std::string::npos; start = end + 1) {
    std::string line = partial_.substr(start, end - start);
    if (line.ends_with('\r')) line.pop_back();
    lines.push_back(std::move(line));
  }
  partial_.erase(0, start);
  return lines;
}

bool ChildProcess::IsRunning() {
  return process_ && !SDL_WaitProcess(static_cast<SDL_Process*>(process_), false, nullptr);
}

void ChildProcess::Stop() {
  if (process_) {
    SDL_Process* const process = static_cast<SDL_Process*>(process_);
    if (IsRunning()) {
      SDL_KillProcess(process, true);
      SDL_WaitProcess(process, true, nullptr);
    }
    SDL_DestroyProcess(process);
  }
  process_ = nullptr;
  partial_.clear();
}

void LetGoOfOwnConsole() {
#if defined(_WIN32)
  DWORD processes[2] = {};
  if (GetConsoleProcessList(processes, 2) != 1) return;
  // The outputs that went to it are none from now on, so that a program started from this one is not given them.
  for (const DWORD output : {STD_INPUT_HANDLE, STD_OUTPUT_HANDLE, STD_ERROR_HANDLE}) {
    if (GetFileType(GetStdHandle(output)) == FILE_TYPE_CHAR) SetStdHandle(output, nullptr);
  }
  FreeConsole();
#endif
}

int EndProcess(int exitCode) {
#if (defined(__linux__) && !defined(__ANDROID__)) || defined(__APPLE__)
  std::fflush(nullptr);
  std::_Exit(exitCode);
#else
  return exitCode;
#endif
}

}  // namespace detip::native::platform
