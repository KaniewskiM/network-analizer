@echo off
setlocal EnableExtensions
set "APP_DIR=%~dp0"
if not defined QT_DIR set "QT_DIR=C:\Qt\6.10.2\mingw_64"
if not defined MINGW_DIR set "MINGW_DIR=C:\Qt\Tools\mingw1310_64"
set "BUILD_CONFIG=%~1"
if not defined BUILD_CONFIG set "BUILD_CONFIG=release"
if /I "%BUILD_CONFIG%"=="release" set "BUILD_CONFIG=release"
if /I "%BUILD_CONFIG%"=="debug" set "BUILD_CONFIG=debug"
if /I not "%BUILD_CONFIG%"=="release" if /I not "%BUILD_CONFIG%"=="debug" goto :usage
if not exist "%QT_DIR%\bin\qmake.exe" (
  echo [BLAD] Brak qmake.exe. Ustaw QT_DIR na katalog zestawu Qt MinGW.
  pause
  exit /b 1
)
if not exist "%MINGW_DIR%\bin\mingw32-make.exe" (
  echo [BLAD] Brak mingw32-make.exe. Ustaw MINGW_DIR na katalog MinGW.
  pause
  exit /b 1
)
if not exist "%MINGW_DIR%\bin\g++.exe" (
  echo [BLAD] Brak g++.exe w "%MINGW_DIR%\bin".
  pause
  exit /b 1
)
set "PATH=%QT_DIR%\bin;%MINGW_DIR%\bin;%PATH%"
set "BUILD_DIR=%APP_DIR%build\standalone"
if not exist "%BUILD_DIR%" mkdir "%BUILD_DIR%"
pushd "%BUILD_DIR%"
echo Konfiguracja Network Analyzer (%BUILD_CONFIG%)...
"%QT_DIR%\bin\qmake.exe" "%APP_DIR%NetworkAnalyzer.pro" -spec win32-g++ "CONFIG+=%BUILD_CONFIG%"
if errorlevel 1 goto :qmake_error
if /I "%BUILD_CONFIG%"=="release" (
  "%MINGW_DIR%\bin\mingw32-make.exe" -f Makefile.Release -j%NUMBER_OF_PROCESSORS%
) else (
  "%MINGW_DIR%\bin\mingw32-make.exe" -f Makefile.Debug -j%NUMBER_OF_PROCESSORS%
)
if errorlevel 1 goto :make_error
popd
echo Build zakonczony: "%BUILD_DIR%\%BUILD_CONFIG%\NetworkAnalyzer.exe"
exit /b 0
:qmake_error
popd
echo [BLAD] qmake nie skonfigurowal projektu. Sprawdz instalacje Qt i zestaw MinGW.
pause
exit /b 1
:make_error
popd
echo [BLAD] Kompilacja nie powiodla sie.
pause
exit /b 1
:usage
echo Uzycie: build.bat [release^|debug]
exit /b 2
