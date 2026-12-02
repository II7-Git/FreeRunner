@echo off
rem ============================================================
rem  FreeRunner - Format C++ sources with clang-format (.clang-format at the project root).
rem  Usage:
rem    FormatCode.bat                  format every .h/.cpp under Source
rem    FormatCode.bat <files...>       format only these files
rem    FormatCode.bat --check [files]  report files that are not formatted (no changes)
rem  Exit codes: 0 = done / all formatted, 1 = --check found unformatted files,
rem              2 = [ENV] clang-format not found
rem  clang-format lookup: CLANG_FORMAT env var -> PATH -> Visual Studio LLVM component
rem  (VC\Tools\Llvm\x64\bin, installed by "C++ Clang tools", see .vsconfig).
rem  Messages stay ASCII for cmd.exe.
rem ============================================================
setlocal EnableExtensions EnableDelayedExpansion

for %%I in ("%~dp0..\..") do set "PROJECT_DIR=%%~fI"
set "CF="
if defined CLANG_FORMAT if exist "%CLANG_FORMAT%" set "CF=%CLANG_FORMAT%"
if not defined CF for /f "delims=" %%P in ('where clang-format 2^>nul') do if not defined CF set "CF=%%P"
if not defined CF (
	set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
	if exist "!VSWHERE!" for /f "delims=" %%V in ('"!VSWHERE!" -latest -products * -property installationPath') do (
		if exist "%%V\VC\Tools\Llvm\x64\bin\clang-format.exe" set "CF=%%V\VC\Tools\Llvm\x64\bin\clang-format.exe"
	)
)
if not defined CF (echo [ENV] clang-format not found. Install the VS component "C++ Clang tools" or set CLANG_FORMAT. & exit /b 2)

set "CHECK=0"
if /i "%~1"=="--check" (set "CHECK=1" & shift)

set "FILES="
:collect
if "%~1"=="" goto :collected
set "FILES=!FILES! "%~f1""
shift
goto :collect
:collected
if not defined FILES (
	for /r "%PROJECT_DIR%\Source" %%F in (*.h *.cpp) do set "FILES=!FILES! "%%F""
)

pushd "%PROJECT_DIR%"
set "BAD=0"
set "COUNT=0"
for %%F in (%FILES%) do (
	set /a COUNT+=1
	if "%CHECK%"=="1" (
		"%CF%" --style=file --dry-run -Werror "%%~F" >nul 2>&1
		if errorlevel 1 (
			echo [UNFORMATTED] %%~F
			set "BAD=1"
		)
	) else (
		"%CF%" --style=file -i "%%~F"
		if errorlevel 1 (
			echo [FAIL] %%~F
			set "BAD=1"
		)
	)
)
popd

if "%CHECK%"=="1" goto :check_result
if "%BAD%"=="1" goto :fail
echo [SUCCESS] Formatted %COUNT% files.
exit /b 0

:check_result
if "%BAD%"=="1" goto :unformatted
echo [CHECK] %COUNT% files formatted.
exit /b 0

:unformatted
echo [CHECK] Some of %COUNT% files are not formatted. Run Tools\Lint\FormatCode.bat
exit /b 1

:fail
echo [FAIL] clang-format failed on some files.
exit /b 1
