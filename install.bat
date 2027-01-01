@echo off
rem Converts your copy of the game into the native formats, into out\install\full. What is installed already and up to date
rem is skipped, so running it again is quick.
rem Usage: install.bat [disc image or game folder] [installer options]
rem   install.bat                       from the game_files folder (default.xex and Beta)
rem   install.bat "D:\game.iso"         from a disc image; dropping one on install.bat does the same
rem   install.bat --redo textures       the textures converted again
rem The installer's options are listed by install.bat --help. It always uses the release build.
setlocal
call "%~dp0scripts\env.bat" || exit /b 1

if not exist "%DETIP_BIN%\detip_install.exe" (
    echo No detip_install.exe in %DETIP_BIN%. Run build.bat first.
    exit /b 1
)

rem A first argument that is not an option is where the game is; the rest of the line follows it as it is.
set "FIRST=%~1"
if "%FIRST%"=="" goto from_game_files
if "%FIRST:~0,2%"=="--" goto from_game_files
"%DETIP_BIN%\detip_install.exe" --out "%DETIP_INSTALL%" --source %*
exit /b %ERRORLEVEL%

:from_game_files
"%DETIP_BIN%\detip_install.exe" --out "%DETIP_INSTALL%" --source "%DETIP_ROOT%\game_files" %*
exit /b %ERRORLEVEL%
