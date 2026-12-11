@echo off
REM validate_all_configs.bat — configure, compile and boot the supported matrix.
REM Run from the zircon repository root. A missing tree is configured, never
REM counted as a successful skip. Exit code 0 means every required leg passed.
setlocal EnableDelayedExpansion

set "FAIL=0"
set "RESULTS="
set "ZIRCON_SHARED=-DKOTEK_LINKAGE_FORCE_SHARED=zircon.core;zircon.ecs;zircon.editor;zircon.editor.commands;zircon.editor.session;zircon.editor.ui;zircon.game;zircon.game.session;zircon.render;zircon.world"
REM Keep renderer/UI/core+window-manager state in one binary; plugin splits duplicate it.
REM Shared game.ktk + explicit plugins remains K18, so this leg links the game static.
set "ZIRCON_STATIC=-DKOTEK_LINKAGE_FORCE_STATIC=kotek.core;kotek.core.console;kotek.core.window;kotek.core.window_manager;kotek.core.window.glfw;kotek.render;kotek.render.bgfx;kotek.render.nri;kotek.render.sokol;kotek.ui;kotek.ui.imgui;zircon.core;zircon.ecs;zircon.editor;zircon.editor.commands;zircon.editor.session;zircon.editor.ui;zircon.game;zircon.game.session;zircon.render;zircon.render.passes.bgfx;zircon.render.passes.nri;zircon.world"
set "CLI=-DKOTEK_ASSERT_STDERR_ROUTING=ON"

 echo === validation: configure and build ===

call :build_leg build Debug "native Debug" ""
call :build_leg build_cli Debug "CLI Debug" "%CLI%"
call :build_leg build_cli Release "CLI Release" "%CLI%"
call :build_leg build-gfxdev Debug "graphics-development Debug" "%CLI% -DZIRCON_GRAPHICS_DEVELOPMENT=ON"
call :build_leg build-shared Debug "all-zircon-DLL Debug" "%CLI% %ZIRCON_SHARED%"
call :build_leg build-dynamic Debug "all-DLL Debug" "%CLI% -DKOTEK_LINKAGE=SHARED -DKOTEK_DEVELOPMENT_TYPE=SHARED"
call :build_leg build-mixed Debug "mixed per-module Debug" "%CLI% -DKOTEK_LINKAGE_FORCE_SHARED=kotek.core.containers.vector;zircon.core;zircon.ecs"
call :build_leg build-plugin Debug "explicit-plugin Debug" "%CLI% -DKOTEK_LINKAGE=PLUGIN -DKOTEK_DEVELOPMENT_TYPE=STATIC -DKOTEK_LINKAGE_FORCE_SHARED= %ZIRCON_STATIC%"
call :build_leg build-static-leg Debug "full-static Debug" "%CLI% -DKOTEK_LINKAGE=STATIC -DKOTEK_DEVELOPMENT_TYPE=STATIC"
call :build_leg build-math-glm Debug "math GLM Debug" "%CLI% -DKOTEK_MATH_LIBRARY=GLM"
call :build_leg build-math-own Debug "math KOTEK_OWN Debug" "%CLI% -DKOTEK_MATH_LIBRARY=KOTEK_OWN"
call :build_leg build-math Debug "math DXM Debug" "%CLI% -DKOTEK_MATH_LIBRARY=DXM"
call :build_leg build-test-off Debug "tests-off Debug" "%CLI% -DKOTEK_TESTS=OFF -DKOTEK_TESTS_RUNTIME=OFF"
call :build_leg build-xp Debug "Windows XP v141_xp Debug" "%CLI% -T v141_xp -DKOTEK_WINDOWS_XP=ON"

 echo === validation: bounded editor boots ===

call :boot_leg build_cli Debug "CLI Debug boot"
call :boot_leg build-gfxdev Debug "graphics-development Debug boot"
call :boot_leg build-shared Debug "all-zircon-DLL Debug boot"
call :boot_leg build-dynamic Debug "all-DLL Debug boot"
call :boot_leg build-mixed Debug "mixed per-module Debug boot"
call :boot_leg build-plugin Debug "explicit-plugin Debug boot"
call :boot_leg build-static-leg Debug "full-static Debug boot"
call :boot_leg build-math-glm Debug "math GLM Debug boot"
call :boot_leg build-math-own Debug "math KOTEK_OWN Debug boot"
call :boot_leg build-math Debug "math DXM Debug boot"
call :boot_leg build-test-off Debug "tests-off Debug boot"
call :boot_leg build-xp Debug "Windows XP v141_xp Debug boot"

 echo.
 echo === SUMMARY ===
 echo %RESULTS%
if %FAIL% NEQ 0 (echo VALIDATION: FAIL & exit /b 1)
echo VALIDATION: PASS
exit /b 0

:build_leg
REM A failed configure can leave CMakeCache.txt behind. The generated executable
REM project is a reliable completion marker, so incomplete trees are configured
REM again instead of being misreported as up-to-date.
if not exist "%~1\kotek\src\kotek.exe\kotek.vcxproj" (
	if not exist "%~1" mkdir "%~1"
	echo [CONFIGURE] %~3 ...
	cmake -S . -B "%~1" %~4 > "%~1\configure-validation.log" 2>&1
	if errorlevel 1 (
		echo [FAIL] %~3 configure — see %~1\configure-validation.log
		set "FAIL=1"
		set "RESULTS=%RESULTS% [FAIL %~3 configure]"
		exit /b 0
	)
)
echo [BUILD] %~3 ...
cmake --build "%~1" --config "%~2" --parallel 4 -- /nr:false > "%~1\validate.log" 2>&1
if errorlevel 1 (
	echo [FAIL] %~3 — see %~1\validate.log
	findstr /C:": error" "%~1\validate.log"
	set "FAIL=1"
	set "RESULTS=%RESULTS% [FAIL %~3]"
) else (
	echo [OK] %~3
	set "RESULTS=%RESULTS% [OK %~3]"
)
exit /b 0

:boot_leg
if not exist "%~1\bin\%~2\kotek.exe" (
	echo [FAIL] %~3 — no binary at %~1\bin\%~2
	set "FAIL=1"
	set "RESULTS=%RESULTS% [FAIL %~3 missing binary]"
	exit /b 0
)
echo [BOOT] %~3 ...
timeout 240 "%~1\bin\%~2\kotek.exe" --no_splash --editor_imgui --kotek_frames=30 > "%~1\validate_boot.log" 2>&1
if errorlevel 1 (
	echo [FAIL] %~3 — see %~1\validate_boot.log
	set "FAIL=1"
	set "RESULTS=%RESULTS% [FAIL %~3]"
) else (
	echo [OK] %~3
	set "RESULTS=%RESULTS% [OK %~3]"
)
exit /b 0
