@echo off
setlocal EnableExtensions DisableDelayedExpansion
set "arch=%PROCESSOR_ARCHITECTURE%"
if defined PROCESSOR_ARCHITEW6432 set "arch=%PROCESSOR_ARCHITEW6432%"
set "base=%ProgramFiles%"
if defined ProgramW6432 set "base=%ProgramW6432%"
set "target="
if /i "%arch%"=="AMD64" set "target=x64"
if /i "%arch%"=="ARM64" set "target=arm64"
if /i "%arch%"=="x86" set "target=x86"
set "status=2"
if not defined target goto unsupported
set "library=%base%\Seam Input Method\Seam.dll"
if "%target%"=="x86" set "library=%base%\Seam Input Method\Seam32.dll"
set "bin=%~dp0%target%"
echo Seam 4.1 beta 4   /   Local Windows checks   /   %target%
echo.
if not exist "%library%" goto missing
if not exist "%base%\Seam Input Method\Seam.dat" goto missing
if not exist "%bin%\registration.exe" goto extract
if not exist "%bin%\service.exe" goto extract
if not exist "%bin%\live.exe" goto extract
echo A short test will open its own editor. Leave the keyboard and mouse idle.
echo.
echo [1/3] Installed keyboard and language profile
"%bin%\registration.exe"
set "registered=%errorlevel%"
echo.
echo [2/3] Spaces, mixed input, search fields and corrections in a simulated editor
"%bin%\service.exe" "%library%"
set "editor=%errorlevel%"
echo.
echo [3/3] Private document using Windows text services
"%bin%\live.exe" "%library%"
set "composition=%errorlevel%"
echo.
echo Results   Registration %registered%   Editor %editor%   Composition %composition%
set "status=1"
if not "%registered%"=="0" goto registration
if not "%editor%"=="0" goto editor
if "%composition%"=="77" goto unavailable
if not "%composition%"=="0" goto composition
set "status=0"
echo All three tests passed. Check that Seam is enabled for your user.
echo For Firefox, open a normal window, select Seam, press Ctrl+L and type nihao.
echo After the preview, add .com to check that the letters return. Press Esc to exit.
goto finish
:unsupported
echo This check supports Windows x86, x64 and ARM64.
goto finish
:missing
echo Seam was not found in Program Files. Install Seam 4.1 beta 4 first.
goto finish
:extract
echo Extract the entire checks ZIP before running Check Seam.cmd.
goto finish
:registration
echo Check that Chinese Simplified Basic typing and Seam are installed.
echo Reopen the app and look for Seam in the Windows + Space list.
goto finish
:editor
echo The simulated editor test failed. Check the installed version, release
echo all modifier keys, turn off Caps Lock and run the check once more.
goto finish
:unavailable
set "status=77"
echo This host lacks a required Windows text interface. Composition is unverified.
goto finish
:composition
echo Windows could not complete the in-memory text service test.
echo Try a blank Notepad document before testing a browser or word processor.
:finish
echo.
echo These checks do not test Firefox or Word directly.
if /i not "%~1"=="--no-pause" pause
endlocal & exit /b %status%
