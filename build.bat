@echo off
rem Builds build\dirttown_casual.dll with MSVC (Visual Studio 2022 or newer, "Desktop development with C++").
rem The sheet draws with the game's own Dear ImGui, so ImGui is built exactly as the game's: 1.92.9 docking with
rem sdk\imconfig_game.h (it changes no struct layout).
setlocal
call "%~dp0tools\vsenv.bat" || exit /b 1
cd /d "%~dp0"
if not exist build\imgui mkdir build\imgui
set IMGUI=third_party\imgui
set CFG=/I%IMGUI% /DIMGUI_USER_CONFIG="\"../../sdk/imconfig_game.h\""
if exist build\imgui\imgui_widgets.obj goto mod
cl /nologo /O2 /MT /EHa /std:c++20 /DNDEBUG /W1 %CFG% /c /Fobuild\imgui\ %IMGUI%\imgui.cpp %IMGUI%\imgui_draw.cpp %IMGUI%\imgui_tables.cpp %IMGUI%\imgui_widgets.cpp
if errorlevel 1 (echo IMGUI BUILD FAILED & exit /b 1)
:mod
cl /nologo /O2 /MT /EHa /std:c++20 /DNDEBUG /W3 /DNOMINMAX /DWIN32_LEAN_AND_MEAN /D_CRT_SECURE_NO_WARNINGS /Isdk /Isrc %CFG% ^
  src\*.cpp build\imgui\*.obj /Fobuild\ /LD /Fe:build\dirttown_casual.dll /link user32.lib
if errorlevel 1 (echo BUILD FAILED & exit /b 1)
echo built build\dirttown_casual.dll
