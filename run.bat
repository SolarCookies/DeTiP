@echo off
rem Starts the native program on the installed content.
rem Usage: run.bat [debug|release|relwithdebinfo] [game options]
rem   run.bat                           the release build
rem   run.bat --vsync off               the frame rate uncapped
rem   run.bat debug --fps off           the debug build without the frame rate display
rem detip_native.exe --help, in a console, lists the game's options.
rem Saves go to out\native\saves, not to Documents, so the real saves are safe while the native program is unfinished. Give
rem --saves with another folder to change that.
setlocal
call "%~dp0scripts\env.bat" %* || exit /b 1

if not exist "%DETIP_BIN%\detip_native.exe" (
    echo No detip_native.exe in %DETIP_BIN%. Run build.bat %DETIP_CONFIG% first.
    exit /b 1
)
if not exist "%DETIP_INSTALL%\content\index.csv" (
    echo No installed content in %DETIP_INSTALL%. Run install.bat first.
    exit /b 1
)
if not exist "%DETIP_SAVES%" mkdir "%DETIP_SAVES%"

start "" /D "%DETIP_BIN%" "%DETIP_BIN%\detip_native.exe" --content "%DETIP_INSTALL%\content" --saves "%DETIP_SAVES%" %DETIP_ARGS% --vsync off
