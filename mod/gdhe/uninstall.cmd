@echo off
rem Removes the mod from the game folder. Close the game first.
cd /d "%~dp0.."
if not exist GeometryDash.exe (echo GeometryDash.exe not found & pause & exit /b 1)
del /f XINPUT9_1_0.dll || (echo Close the game and try again. & pause & exit /b 1)
rmdir /s /q Resources\gdhe
echo Done.
start "" /b cmd /c rmdir /s /q gdhe
