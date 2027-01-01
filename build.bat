@echo off
rem Builds the native program (detip_native) and its installer (detip_install) into out\native.
rem Usage: build.bat [debug|release|relwithdebinfo] [more cmake --build options]
rem   build.bat                         the release build
rem   build.bat debug                   the debug build
rem   build.bat release --clean-first   everything built again
rem Needs CMake, Ninja and LLVM clang on the PATH. Close the game first: a running one keeps its exe from being replaced.
setlocal
call "%~dp0scripts\env.bat" %* || exit /b 1

for %%t in (cmake ninja clang++ llvm-rc) do (
    where /q %%t || (
        echo %%t is not on the PATH. The native program needs CMake, Ninja and LLVM clang to build.
        exit /b 1
    )
)

rem Every core, one build at a time: a build started while another runs waits for it (scripts\locked_build.ps1).
powershell -NoProfile -ExecutionPolicy Bypass -File "%DETIP_ROOT%\scripts\locked_build.ps1" -Config %DETIP_CONFIG% %DETIP_ARGS%
set "RESULT=%ERRORLEVEL%"

if not "%RESULT%"=="0" (
    echo The build failed.
    exit /b %RESULT%
)
echo Built into %DETIP_BIN%
exit /b 0
