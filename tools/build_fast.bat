@echo off
rem Build the checkout holding this script into its own build_fast\ (a worktree builds itself, never
rem main): build_fast\RelWithDebInfo\awakening_of_mono.exe by default, build_fast\Debug\ with --debug.
rem   tools\build_fast.bat [--debug] [--m1]
rem   --m1            one msbuild job (/m:1), the rule for agents sharing the build slots.
rem   RelWithDebInfo  /O2 /Ob2, keeps a PDB so crash stacks still name functions. The gates take it
rem                   with --exe; 3-5x faster than Debug, so take it for everything but a last run.
rem                   No link-time optimization (AOM_LTO=OFF), so a .cpp edit relinks in seconds; the LTO exe
rem                   is equal to it.
rem   Debug           /Od /RTC1, for the final /RTC run of a gate.
rem Run the exe from the corpus root or with AOM_CORPUS_DIR, like the Debug exe. A worktree has no
rem build_player1\_deps, so the main checkout's dependency sources are reused (read, never linked to).
rem Output: build_fast_out.log, ending "ExitCode: N".
setlocal
set ROOT=%~dp0..
for %%I in ("%ROOT%") do set ROOT=%%~fI
set CONFIG=RelWithDebInfo
set MFLAG=/m
for %%A in (%*) do (
  if /i "%%~A"=="--debug" set CONFIG=Debug
  if /i "%%~A"=="--m1" set MFLAG=/m:1
)
rem The Visual Studio 2022 folder: AOM_VS, else what Microsoft's vswhere finds.
set "VS=%AOM_VS%"
if defined VS goto vs_found
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
for /f "usebackq delims=" %%I in (`"%VSWHERE%" -version [17.0^^^,18.0^^^) -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -latest -property installationPath`) do set "VS=%%I"
if defined VS goto vs_found
echo build_fast: no Visual Studio 2022 with C++: install it, or set AOM_VS to its folder
echo ExitCode: 1 (no Visual Studio 2022 with C++) > "%ROOT%\build_fast_out.log"
exit /b 1
:vs_found
call "%VS%\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
set CM="%VS%\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
set LOG="%ROOT%\build_fast_out.log"
set DEPROOT=%ROOT%
if exist "%ROOT%\build_player1\_deps\sdl2-src" goto deps_found
for /f "delims=" %%G in ('git -C "%ROOT%" rev-parse --path-format^=absolute --git-common-dir 2^>nul') do set GITCOMMON=%%G
if defined GITCOMMON for %%I in ("%GITCOMMON%\..") do set DEPROOT=%%~fI
:deps_found
set DEPS=
if exist "%DEPROOT%\build_player1\_deps\sdl2-src" set DEPS=-DFETCHCONTENT_SOURCE_DIR_SDL2="%DEPROOT%\build_player1\_deps\sdl2-src" -DFETCHCONTENT_SOURCE_DIR_BGFX="%DEPROOT%\build_player1\_deps\bgfx-src" -DFETCHCONTENT_SOURCE_DIR_IMGUI="%DEPROOT%\build_player1\_deps\imgui-src"
%CM% -S "%ROOT%" -B "%ROOT%\build_fast" %DEPS% "-DCMAKE_CXX_FLAGS_RELWITHDEBINFO=/Zi /O2 /Ob2 /DNDEBUG" -DAOM_LTO=OFF > %LOG% 2>&1
if errorlevel 1 goto done
%CM% --build "%ROOT%\build_fast" --config %CONFIG% --target awakening_of_mono -- %MFLAG% >> %LOG% 2>&1
:done
echo ExitCode: %ERRORLEVEL% >> %LOG%
echo build_fast: %CONFIG% awakening_of_mono ExitCode %ERRORLEVEL% (log: %LOG%)
endlocal
