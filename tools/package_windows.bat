@echo off
rem Builds fatxtool and fatxgui (Release, x64) and zips them with the README:
rem dist\xbpartitioner-tools-windows-<version>.zip, the version from git describe.
rem Needs what build.bat needs (Visual Studio 2022 or newer) and Windows 10 1803
rem or newer for tar.

setlocal
for %%i in ("%~dp0..") do set ROOT=%%~fi

call "%ROOT%\tools\fatxtool\build.bat" || exit /b 1
call "%ROOT%\tools\fatxgui\build.bat" || exit /b 1

set VERSION=dev
for /f "usebackq tokens=*" %%v in (`git -C "%ROOT%" describe --tags --always --dirty 2^>nul`) do set VERSION=%%v
set NAME=xbpartitioner-tools-windows-%VERSION%
set DIST=%ROOT%\dist
set STAGE=%DIST%\%NAME%

if exist "%STAGE%" rmdir /s /q "%STAGE%"
if exist "%DIST%\%NAME%.zip" del "%DIST%\%NAME%.zip"
mkdir "%STAGE%" || exit /b 1
copy /y "%ROOT%\tools\fatxtool\build\Release\fatxtool.exe" "%STAGE%\" >nul || exit /b 1
copy /y "%ROOT%\tools\fatxgui\build\Release\fatxgui.exe" "%STAGE%\" >nul || exit /b 1
copy /y "%ROOT%\README.md" "%STAGE%\" >nul || exit /b 1

tar -a -c -f "%DIST%\%NAME%.zip" -C "%DIST%" "%NAME%"
set RESULT=%errorlevel%
rmdir /s /q "%STAGE%"
if not %RESULT%==0 (
    echo Could not create %DIST%\%NAME%.zip
    exit /b %RESULT%
)
echo %DIST%\%NAME%.zip
