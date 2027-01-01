@echo off
rem Shared by build.bat, install.bat and run.bat: where the native program is built, installed and kept.
rem Usage: call env.bat <the caller's arguments>
rem   A first argument of debug, release or relwithdebinfo picks the build (release without one). Everything after it, or
rem   all of them when the first is not a build, is left in DETIP_ARGS for the program the caller starts.

for %%i in ("%~dp0..") do set "DETIP_ROOT=%%~fi"

set "DETIP_CONFIG=release"
set "DETIP_ARGS=%*"
for %%c in (debug release relwithdebinfo) do if /i "%~1"=="%%c" call :pick %%c %*

set "DETIP_PRESET=win-amd64-%DETIP_CONFIG%"
set "DETIP_BIN=%DETIP_ROOT%\out\native\%DETIP_PRESET%\bin"
set "DETIP_INSTALL=%DETIP_ROOT%\out\install\full"
set "DETIP_SAVES=%DETIP_ROOT%\out\native\saves"
exit /b 0

rem The build taken off the front of the arguments. The rest is cut as text, not with shift, which would split a list
rem such as --screenshots shots:15,30 at its commas.
:pick
set "DETIP_CONFIG=%1"
set "DETIP_ARGS="
for /f "tokens=2*" %%a in ("%*") do set "DETIP_ARGS=%%b"
exit /b 0
