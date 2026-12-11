# SPDX-License-Identifier: GPL-3.0-or-later
# Windows helper: run build.sh via Git Bash or WSL when JIELI_TOOLCHAIN is set.
#   ./build.ps1              # product image (app)  -> build/beatbax-fm1.bin
#   ./build.ps1 player       # device player        -> build/beatbax-fm1-player.bin
#   ./build.ps1 selftest     # engine self-test     -> build/beatbax-fm1-selftest.bin
param([string]$Image = "app")
$ErrorActionPreference = "Stop"
if (-not $env:JIELI_TOOLCHAIN) {
    Write-Error "Set JIELI_TOOLCHAIN to the JieLi pi32 toolchain root (see firmware/README.md)."
}
$here = Split-Path -Parent $MyInvocation.MyCommand.Path
Set-Location $here

$bash = Get-Command bash -ErrorAction SilentlyContinue
if ($bash) {
    & bash ./build.sh $Image
    exit $LASTEXITCODE
}

$wsl = Get-Command wsl -ErrorAction SilentlyContinue
if ($wsl) {
    $unix = (wsl wslpath -a $here).Trim()
    $tcUnix = (wsl wslpath -a $env:JIELI_TOOLCHAIN).Trim()
    wsl bash -lc "cd '$unix' && export JIELI_TOOLCHAIN='$tcUnix' && sh ./build.sh $Image"
    exit $LASTEXITCODE
}

Write-Error "Need Git Bash (bash) or WSL to run build.sh on Windows."
