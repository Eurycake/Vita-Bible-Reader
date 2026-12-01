$ErrorActionPreference = "Stop"
Set-Location $PSScriptRoot
if (-not $env:VITASDK -and (Test-Path "$PSScriptRoot\..\vitasdk\arm-vita-eabi\lib\libm.a")) { $env:VITASDK = (Resolve-Path "$PSScriptRoot\..\vitasdk").Path }
if (-not $env:VITASDK) { $env:VITASDK = "C:\vitasdk" }
$env:PATH = "$env:VITASDK\bin;C:\vitasdk\bin;$env:PATH"

# The VPK contains NO Bible text - only a catalog index of open-licensed/public-domain URLs.
New-Item -ItemType Directory -Force data, sce_sys | Out-Null
if (-not (Test-Path data/versions.txt)) { python gen_versions.py }
if (-not (Test-Path sce_sys/icon0.png)) { python make_icon.py }

$cc = if (Get-Command arm-vita-eabi-gcc-15.2.0 -ErrorAction SilentlyContinue) { "arm-vita-eabi-gcc-15.2.0" } else { "arm-vita-eabi-gcc" }
$libs = "-lvita2d -lssl -lcrypto -lSceDisplay_stub -lSceGxm_stub -lSceSysmodule_stub -lSceCtrl_stub -lSceTouch_stub -lScePgf_stub -lScePvf_stub -lSceCommonDialog_stub -lSceAppMgr_stub -lSceAppUtil_stub -lSceNet_stub -lSceNetCtl_stub -lSceHttp_stub -lSceSsl_stub -lSceRtc_stub -lScePower_stub -lfreetype -lbz2 -lpng -ljpeg -lz -lm -lc".Split(" ")
# --no-warn-mismatch: only needed because fallback libssl.a/libcrypto.a lack Tag_ABI_VFP_args; libm/libc/vita2d link hard-float from $VITASDK.
& $cc "-Wl,-q" "-Wl,--no-warn-mismatch" -O2 -std=gnu99 -Wall -I"$env:VITASDK\arm-vita-eabi\include\freetype2" -isystem "C:\vitasdk\arm-vita-eabi\include" -L"$env:VITASDK\arm-vita-eabi\lib" -L"C:\vitasdk\arm-vita-eabi\lib" main.c -o VitaBible.elf @libs
if ($LASTEXITCODE) { throw "compile failed" }
& arm-vita-eabi-strip -g VitaBible.elf
& vita-elf-create VitaBible.elf VitaBible.velf
& vita-make-fself -c VitaBible.velf eboot.bin
& vita-mksfoex -s TITLE_ID=VBIB00001 "Vita Bible Reader" param.sfo
& vita-pack-vpk -s param.sfo -b eboot.bin `
    --add sce_sys/icon0.png=sce_sys/icon0.png `
    --add sce_sys/livearea/contents/bg.png=sce_sys/livearea/contents/bg.png `
    --add sce_sys/livearea/contents/startup.png=sce_sys/livearea/contents/startup.png `
    --add sce_sys/livearea/contents/template.xml=sce_sys/livearea/contents/template.xml `
    --add data/versions.txt=data/versions.txt `
    --add data/font.ttf=data/font.ttf `
    --add data/font_bold.ttf=data/font_bold.ttf --add data/font_italic.ttf=data/font_italic.ttf `
    --add data/guide=data/guide `
    --add LICENSE-FONTS.txt=data/LICENSE-FONTS.txt VitaBibleReader.vpk
if ($LASTEXITCODE) { throw "vpk failed" }
Remove-Item -Force -ErrorAction SilentlyContinue VitaBible.elf, VitaBible.velf, eboot.bin, param.sfo
Get-Item VitaBibleReader.vpk | Select-Object Name, Length

