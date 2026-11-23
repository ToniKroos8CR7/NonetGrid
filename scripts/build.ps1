param(
    [string]$CondaEnv = "",
    [string]$VsVars = ""
)

$ErrorActionPreference = "Stop"

$RepoRoot = Split-Path -Parent $PSScriptRoot
$BuildDir = Join-Path $RepoRoot "out\build"
$DistDir = Join-Path $RepoRoot "out\dist"

function Resolve-CondaEnv {
    param([string]$Explicit)
    $candidates = @()
    if ($Explicit) { $candidates += $Explicit }
    if ($env:CONDA_PREFIX) { $candidates += $env:CONDA_PREFIX }
    if ($env:USERPROFILE) { $candidates += (Join-Path $env:USERPROFILE ".conda\envs\nonetgrid") }
    foreach ($dir in $candidates) {
        if ($dir -and (Test-Path (Join-Path $dir "Library\lib\cmake\Qt6\Qt6Config.cmake"))) {
            return (Resolve-Path $dir).Path
        }
    }
    throw "Could not locate Conda environment containing Qt6. Activate the 'nonetgrid' env or pass -CondaEnv <path>."
}

function Resolve-VsInstall {
    param([string]$ExplicitVsVars)
    if ($ExplicitVsVars -and (Test-Path $ExplicitVsVars)) {
        return (Resolve-Path $ExplicitVsVars).Path
    }
    $vswhere = Join-Path ${env:ProgramFiles(x86)} "Microsoft Visual Studio\Installer\vswhere.exe"
    if (Test-Path $vswhere) {
        $installPath = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
        if ($installPath) {
            $candidate = Join-Path $installPath "VC\Auxiliary\Build\vcvars64.bat"
            if (Test-Path $candidate) { return $candidate }
        }
    }
    throw "Could not locate Visual Studio C++ build tools (vcvars64.bat). Pass -VsVars <path>."
}

$CondaEnv = Resolve-CondaEnv -Explicit $CondaEnv
$VsVars = Resolve-VsInstall -ExplicitVsVars $VsVars
$VcDir = Split-Path (Split-Path (Split-Path $VsVars))

$cmdParts = @(
    "set ""VSLANG=1033"""
    "set ""PATH=$CondaEnv\Library\bin;$CondaEnv\Scripts;$CondaEnv;%PATH%"""
    "call ""$VsVars"""
    "cmake -S ""$RepoRoot"" -B ""$BuildDir"" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=cl.exe -DCMAKE_CXX_COMPILER=cl.exe -DCMAKE_PREFIX_PATH=""$CondaEnv\Library"""
    "cmake --build ""$BuildDir"" --clean-first --parallel"
    "ctest --test-dir ""$BuildDir"" --output-on-failure"
    "cmake --install ""$BuildDir"" --prefix ""$DistDir"""
)
$cmdLine = $cmdParts -join " && "
cmd /c $cmdLine
if ($LASTEXITCODE -ne 0) {
    throw "Build or test pipeline failed with exit code $LASTEXITCODE"
}

$qtPrefixForward = ($CondaEnv -replace '\\', '/') + "/Library"
@"
[Paths]
Prefix = $qtPrefixForward
Plugins = lib/qt6/plugins
QmlImports = lib/qt6/qml
"@ | Set-Content -Path (Join-Path $BuildDir "qt.conf") -Encoding ASCII

$dumpbinItem = Get-ChildItem -Path (Join-Path $VcDir "Tools\MSVC") -Recurse -Filter "dumpbin.exe" -ErrorAction SilentlyContinue |
    Where-Object { $_.FullName -match 'Hostx64\\x64\\dumpbin\.exe$' } |
    Sort-Object FullName -Descending |
    Select-Object -First 1
if (-not $dumpbinItem) {
    throw "Could not locate x64 dumpbin.exe under $VcDir"
}
$dumpbin = $dumpbinItem.FullName

@'
import re, shutil, subprocess, pathlib, sys
dumpbin = sys.argv[1]
dist_dir = pathlib.Path(sys.argv[2])
conda_bin = pathlib.Path(sys.argv[3])
dist_bin = dist_dir / "bin"
queue = list(dist_bin.glob("*.exe")) + list(dist_bin.glob("*.dll")) + list((dist_dir / "lib/qt6/plugins").rglob("*.dll"))
seen = set()
while queue:
    f = queue.pop(0)
    if str(f).lower() in seen:
        continue
    seen.add(str(f).lower())
    out = subprocess.check_output([dumpbin, "/dependents", str(f)], text=True, errors="ignore")
    for m in re.findall(r"^\s+([A-Za-z0-9_.\-]+\.dll)\s*$", out, re.M | re.I):
        if m.lower().startswith("api-ms-win-"):
            continue
        src = conda_bin / m
        dst = dist_bin / m
        if src.exists() and not dst.exists():
            shutil.copy2(src, dst)
            queue.append(dst)
'@ | & "$CondaEnv\python.exe" - $dumpbin $DistDir "$CondaEnv\Library\bin"

if ($LASTEXITCODE -ne 0) {
    throw "Runtime DLL deployment failed with exit code $LASTEXITCODE"
}

Write-Host "Build, tests, and deployment complete: $DistDir\bin\NonetGrid.exe"
