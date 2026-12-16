@echo off
rem Copies the built mod into the game: <game>\mods\dirttown_casual\ (dirttown_casual.dll and mod.toml).
rem   install.bat                 the Steam game folder below
rem   install.bat "D:\Games\Dirt Town"
rem Close the game first: Windows keeps a loaded DLL locked.
setlocal
set "GAME=%~1"
if "%GAME%"=="" set "GAME=C:\Program Files (x86)\Steam\steamapps\common\Dirt Town"
if not exist "%GAME%\dirttown.exe" (echo no dirttown.exe in "%GAME%" & exit /b 1)
if not exist "%~dp0build\dirttown_casual.dll" (echo build first: build.bat & exit /b 1)
if not exist "%GAME%\mods\dirttown_casual" mkdir "%GAME%\mods\dirttown_casual"
copy /y "%~dp0build\dirttown_casual.dll" "%GAME%\mods\dirttown_casual\" >nul || (echo could not copy the DLL: is the game still running? & exit /b 1)
copy /y "%~dp0mod\mod.toml" "%GAME%\mods\dirttown_casual\" >nul || exit /b 1
echo installed in "%GAME%\mods\dirttown_casual"
