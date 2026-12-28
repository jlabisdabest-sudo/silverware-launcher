@echo off
setlocal EnableExtensions
cd /d "%~dp0"
echo ===========================================
echo    SILVERWARE LAUNCHER - C++ / Win32 x64
echo ===========================================
where cl >nul 2>&1
if errorlevel 1 (
    echo ERROR: cl.exe was not found.
    echo Run this from the "x64 Native Tools Command Prompt for VS 2022/2026".
    exit /b 1
)
where rc >nul 2>&1
if errorlevel 1 (
    echo ERROR: rc.exe from Windows SDK was not found.
    echo Add the Windows 10/11 SDK in Visual Studio Installer.
    exit /b 1
)
rc /nologo /fo"launcher.res" "launcher.rc"
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /EHsc /W4 /O2 /MT /DWIN32_LEAN_AND_MEAN /DUNICODE /D_UNICODE /DNOMINMAX /Fe:"Silverware_Launcher_NEW.exe" "main.cpp" "DLLium_Original_Source\DLLium\injection.cpp" "launcher.res" /link /SUBSYSTEM:WINDOWS /MACHINE:X64 user32.lib gdi32.lib gdiplus.lib shell32.lib ole32.lib comdlg32.lib comctl32.lib uxtheme.lib winhttp.lib bcrypt.lib advapi32.lib
if errorlevel 1 (
    echo BUILD FAILED.
    exit /b 1
)
echo.
echo BUILD COMPLETE: Silverware_Launcher_NEW.exe
endlocal
