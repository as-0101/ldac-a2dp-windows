@echo off
setlocal
if "%~3"=="" (
  echo Usage: compile-wdk-objects.cmd SDK-WDK-version-include-root KMDF-include-root fresh-output
  exit /b 2
)
if not exist "%~1\km\ntddk.h" exit /b 3
if not exist "%~1\km\bthddi.h" exit /b 3
if not exist "%~2\wdf.h" exit /b 4
if /I not "%VSCMD_ARG_TGT_ARCH%"=="x64" exit /b 5
if exist "%~3\hfp_sco.obj" exit /b 6
if exist "%~3\hfp_wdk.obj" exit /b 6
if not exist "%~3\." mkdir "%~3" || exit /b 7
where cl.exe >nul 2>nul || exit /b 8
cl.exe /nologo /c /W4 /WX /Zl /kernel /TC /std:c11 /D_AMD64_ /D_WIN32_WINNT=0x0A00 /DNTDDI_VERSION=NTDDI_WIN10_VB /I"%~1\km" /I"%~1\shared" /I"%~1\ucrt" /I"%~1\km\crt" /Fo"%~3\hfp_sco.obj" "%~dp0..\hfp_sco.c"
if errorlevel 1 exit /b 9
cl.exe /nologo /c /W4 /WX /Zl /kernel /TP /std:c++17 /D_AMD64_ /D_WIN32_WINNT=0x0A00 /DNTDDI_VERSION=NTDDI_WIN10_VB /I"%~1\km" /I"%~1\shared" /I"%~1\ucrt" /I"%~1\km\crt" /I"%~2" /Fo"%~3\hfp_wdk.obj" "%~dp0hfp_wdk.cpp"
if errorlevel 1 exit /b 10
exit /b 0
