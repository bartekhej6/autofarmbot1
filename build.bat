@echo off
chcp 65001 >nul
title Building AutoFarm UI - Static Build
echo ====================================
echo    AutoFarm UI - Static Build
echo ====================================
echo.

:: Check for required folders
if not exist "imgui" (
    echo Error: imgui folder not found!
    pause
    exit /b 1
)

if not exist "AutoFarm" (
    echo Error: AutoFarm folder not found!
    pause
    exit /b 1
)

echo Checking source files...
set REQUIRED_FILES=main.cpp AutoFarm\ui.cpp AutoFarm\trove_control.cpp AutoFarm\theme.cpp AutoFarm\list_manager.cpp
for %%f in (%REQUIRED_FILES%) do (
    if not exist "%%f" (
        echo Error: %%f not found!
        pause
        exit /b 1
    )
)

echo All files found! Starting static build...
echo.

:: Create output folder
if not exist "output" mkdir output

:: Build with static linking
g++ -O2 -std=gnu++17 -Wall -mwindows -static -static-libgcc -static-libstdc++ ^
-o output\AutoFarmUi.exe ^
main.cpp ^
AutoFarm\ui.cpp AutoFarm\trove_control.cpp AutoFarm\theme.cpp AutoFarm\list_manager.cpp ^
imgui\imgui.cpp imgui\imgui_draw.cpp imgui\imgui_tables.cpp imgui\imgui_widgets.cpp ^
imgui\backends\imgui_impl_win32.cpp imgui\backends\imgui_impl_dx9.cpp ^
-I. -IAutoFarm -Iimgui -Iimgui\backends ^
-ld3d9 -ldwmapi -lgdi32 -limm32 -lversion -lole32 -loleaut32 -luuid -lsetupapi

if %errorlevel% neq 0 (
    echo.
    echo Build failed with error code %errorlevel%
    pause
    exit /b %errorlevel%
)

echo.
echo ====================================
echo    Static Build Successful!
echo ====================================
echo.
echo Static AutoFarm UI is ready!
echo Location: output\AutoFarmUi.exe
echo.

:: Display file size
for %%F in (output\AutoFarmUi.exe) do echo File Size: %%~zF bytes

echo.
echo Press any key to launch the application...
pause >nul

if exist "output\AutoFarmUi.exe" (
    echo Launching AutoFarmUi.exe...
    start "" "output\AutoFarmUi.exe"
) else (
    echo Error: Executable not found!
    pause
)

exit /b 0
