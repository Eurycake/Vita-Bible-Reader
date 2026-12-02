@echo off
setlocal
cd /d "%~dp0"

if not defined VITASDK if exist "%~dp0..\vitasdk\arm-vita-eabi\lib\libm.a" set "VITASDK=%~dp0..\vitasdk"
if not defined VITASDK set "VITASDK=C:\vitasdk"
set "PATH=%VITASDK%\bin;C:\vitasdk\bin;%PATH%"

if not exist data mkdir data
if not exist sce_sys mkdir sce_sys
if not exist data\versions.txt python gen_versions.py
if not exist sce_sys\icon0.png python make_icon.py

set "CC=arm-vita-eabi-gcc-15.2.0"
where %CC% >nul 2>&1 || set "CC=arm-vita-eabi-gcc"

set "LIBS=-lvita2d -lssl -lcrypto -lSceDisplay_stub -lSceGxm_stub -lSceSysmodule_stub -lSceCtrl_stub -lSceTouch_stub -lScePgf_stub -lScePvf_stub -lSceCommonDialog_stub -lSceAppMgr_stub -lSceAppUtil_stub -lSceNet_stub -lSceNetCtl_stub -lSceHttp_stub -lSceSsl_stub -lSceRtc_stub -lScePower_stub -lfreetype -lbz2 -lpng -ljpeg -lz -lm -lc"

%CC% -Wl,-q -Wl,--no-warn-mismatch -O2 -std=gnu99 -Wall ^
    -I"%VITASDK%\arm-vita-eabi\include\freetype2" ^
    -isystem "C:\vitasdk\arm-vita-eabi\include" ^
    -L"%VITASDK%\arm-vita-eabi\lib" ^
    -L"C:\vitasdk\arm-vita-eabi\lib" ^
    main.c -o VitaBible.elf %LIBS%
if errorlevel 1 goto :fail

arm-vita-eabi-strip -g VitaBible.elf || goto :fail
vita-elf-create VitaBible.elf VitaBible.velf || goto :fail
vita-make-fself -c VitaBible.velf eboot.bin || goto :fail
vita-mksfoex -s TITLE_ID=VBIB00001 "Vita Bible Reader" param.sfo || goto :fail
vita-pack-vpk -s param.sfo -b eboot.bin ^
    --add sce_sys/icon0.png=sce_sys/icon0.png ^
    --add sce_sys/livearea/contents/bg.png=sce_sys/livearea/contents/bg.png ^
    --add sce_sys/livearea/contents/startup.png=sce_sys/livearea/contents/startup.png ^
    --add sce_sys/livearea/contents/template.xml=sce_sys/livearea/contents/template.xml ^
    --add data/versions.txt=data/versions.txt ^
    --add data/books.txt=data/books.txt ^
    --add data/font.ttf=data/font.ttf ^
    --add data/font_bold.ttf=data/font_bold.ttf --add data/font_italic.ttf=data/font_italic.ttf ^
    --add data/guide=data/guide ^
    --add data/fonts=data/fonts ^
    --add LICENSE-FONTS.txt=data/LICENSE-FONTS.txt ^
    VitaBibleReader.vpk || goto :fail

del /q VitaBible.elf VitaBible.velf eboot.bin param.sfo 2>nul

echo.
echo Build succeeded:
dir /b /-c VitaBibleReader.vpk
for %%A in (VitaBibleReader.vpk) do echo Size: %%~zA bytes
pause
exit /b 0

:fail
echo.
echo Build failed with error %errorlevel%.
pause
exit /b 1
