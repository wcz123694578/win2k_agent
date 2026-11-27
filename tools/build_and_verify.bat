@echo off
setlocal
pushd "%~dp0.." || exit /b 1
where nmake.exe >nul 2>&1
if errorlevel 1 (
    echo Open an x86 Visual Studio Developer Command Prompt first.
    popd
    exit /b 1
)
nmake /nologo /f Makefile.vc all
if errorlevel 1 goto failed
build\AgentTests.exe
if errorlevel 1 goto failed
build\AgentCLI.exe --help
if errorlevel 1 goto failed
dumpbin /nologo /dependents build\AgentCLI.exe
set "result=%errorlevel%"
popd
exit /b %result%

:failed
popd
exit /b 1
