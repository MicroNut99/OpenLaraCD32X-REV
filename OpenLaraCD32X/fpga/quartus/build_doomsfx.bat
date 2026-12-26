@echo off
rem build_doomsfx.bat - DOOM CD32X's sound core (fpga\doomsfx, kit 6: stereo music at 44,100 Hz, streamed): mega-pro.rbf for the .32x
rem
rem Double-click it. It copies the sound core into krikzz's FPGA tree, builds it with Quartus (5-10 minutes) and
rem leaves mega-pro.rbf beside this .bat. Copy mega-pro.rbf and the .32x into one folder of the SD card (no .cue).
set QUARTUS=S:\KoboPort\sega-toolchain-12.1\sega\altera_lite\quartus\bin64\quartus_sh.exe
set FPGA=S:\KoboPort\sega-toolchain-12.1\sega\fpga_work\mega-ed-pub\fpga

set SRC=%~dp0..
if not exist "%QUARTUS%" ( echo *** Quartus not found: %QUARTUS% & pause & exit /b 1 )
if not exist "%FPGA%\fpga_pro\map_ssf\mega-pro.qsf" ( echo *** krikzz's FPGA tree not found: %FPGA% & pause & exit /b 1 )

if not exist "%FPGA%\mapper\map_doomsfx" mkdir "%FPGA%\mapper\map_doomsfx"
if not exist "%FPGA%\fpga_pro\map_doomsfx" mkdir "%FPGA%\fpga_pro\map_doomsfx"
copy /y "%SRC%\mapper\hub.sv"          "%FPGA%\mapper\map_doomsfx\" >nul
copy /y "%SRC%\mapper\map_doomsfx.sv"  "%FPGA%\mapper\map_doomsfx\" >nul
copy /y "%SRC%\rtl\doomsfx_core.sv"     "%FPGA%\mapper\map_doomsfx\" >nul
rem krikzz's SSF mapper, unchanged
copy /y "%FPGA%\mapper\map_ssf\map_ssf.sv" "%FPGA%\mapper\map_doomsfx\" >nul
copy /y "%SRC%\quartus\mega-pro.qpf" "%FPGA%\fpga_pro\map_doomsfx\" >nul
copy /y "%SRC%\quartus\mega-pro.qsf" "%FPGA%\fpga_pro\map_doomsfx\" >nul
copy /y "%SRC%\quartus\topcfg.sv"    "%FPGA%\fpga_pro\map_doomsfx\" >nul

echo Building map_doomsfx with Quartus (5-10 minutes)...
pushd "%FPGA%\fpga_pro"
"%QUARTUS%" --flow compile map_doomsfx/mega-pro > map_doomsfx\build.log 2>&1
set RC=%ERRORLEVEL%
popd
echo.
type "%FPGA%\fpga_pro\map_doomsfx\output_files\mega-pro.fit.summary" 2>nul
type "%FPGA%\fpga_pro\map_doomsfx\output_files\mega-pro.sta.summary" 2>nul | findstr /i "Slack Clock"
if not "%RC%"=="0" ( echo *** Quartus stopped: see %FPGA%\fpga_pro\map_doomsfx\build.log & pause & exit /b 1 )
copy /y "%FPGA%\fpga_pro\map_doomsfx\output_files\mega-pro.rbf" "%~dp0mega-pro.rbf" >nul
rem (the owner's test folder, beside this kit: everything for the SD card in one place)
if exist "%~dp0..\..\SFXKIT2_CARD" copy /y "%FPGA%\fpga_pro\map_doomsfx\output_files\mega-pro.rbf" "%~dp0..\..\SFXKIT2_CARD\mega-pro.rbf" >nul
if exist "%~dp0..\..\DOOM32X_SDFX" copy /y "%FPGA%\fpga_pro\map_doomsfx\output_files\mega-pro.rbf" "%~dp0..\..\DOOM32X_SDFX\mega-pro.rbf" >nul
certutil -hashfile "%~dp0mega-pro.rbf" MD5
echo.
echo Done: mega-pro.rbf beside this .bat and in SFXKIT2_CARD. Check the slack lines above: none may be negative.
pause
