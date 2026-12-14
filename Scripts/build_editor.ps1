# Build in the background, then open the project unless -NoLaunch is set.
[CmdletBinding()]
param(
    [string]$EngineRoot = $env:UE_ENGINE_ROOT,
    [switch]$CheckOnly,
    [switch]$NoLaunch
)

$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path -Parent $PSScriptRoot
$project = Join-Path $projectRoot 'ExtendEditor.uproject'
$target = 'ExtendEditorEditor'

function Test-UnrealEditorRunning {
    param([string]$Action = 'BUILD')
    $processes = Get-Process
    $editors = $processes | Where-Object {
        $_.ProcessName -match '^(UnrealEditor|UE4Editor)(-|$)'
    }
    if ($editors) {
        Write-Host "${Action} SKIPPED: UE Editor is running (PID $($editors.Id -join ', '))."
        return $true
    }
    # Codex's Windows sandbox can expose only the current process tree.
    # An empty editor search there is not proof that the host editor is closed.
    if ($processes.Id -notcontains 4 -or $env:TMP -like '*#!sandbox.*') {
        throw 'Cannot verify host processes. Run this script in the Windows host shell outside the sandbox.'
    }
    return $false
}

if (Test-UnrealEditorRunning) { exit 0 }

$version = (Get-Content -Raw -LiteralPath $project | ConvertFrom-Json).EngineAssociation
if (-not $EngineRoot) {
    $key = "HKLM:\SOFTWARE\EpicGames\Unreal Engine\$version"
    $EngineRoot = Get-ItemPropertyValue -LiteralPath $key -Name InstalledDirectory -ErrorAction SilentlyContinue
}
if (-not $EngineRoot) {
    throw "UE $version not found. Set UE_ENGINE_ROOT to the directory containing Engine."
}
$build = Join-Path $EngineRoot 'Engine\Build\BatchFiles\Build.bat'
if (-not (Test-Path -LiteralPath $build -PathType Leaf)) {
    throw "Build script not found: $build"
}

$buildArgs = @($target, 'Win64', 'Development', "-Project=$project", '-WaitMutex')
if ($CheckOnly) {
    Write-Host "CHECK ONLY: $build $buildArgs"
    exit 0
}

$logDir = Join-Path $projectRoot 'Saved\BuildLogs'
New-Item -ItemType Directory -Path $logDir -Force | Out-Null
$log = Join-Path $logDir "Editor-$(Get-Date -Format 'yyyyMMdd-HHmmss')-$PID.log"
if (Test-UnrealEditorRunning) { exit 0 }
Write-Host "Build log: $log"

# Keep UBT's exit code even when the output is piped to the log.
$PSNativeCommandUseErrorActionPreference = $false
& $build @buildArgs 2>&1 | Tee-Object -FilePath $log
$result = $LASTEXITCODE
if ($result -ne 0) {
    Write-Host "FAILED: $target (exit $result). See $log"
    exit $result
}
Write-Host "SUCCEEDED: $target"
if ($NoLaunch -or (Test-UnrealEditorRunning -Action 'LAUNCH')) { exit 0 }

$editor = Join-Path $EngineRoot 'Engine\Binaries\Win64\UnrealEditor.exe'
try {
    $process = Start-Process -FilePath $editor -ArgumentList ('"{0}"' -f $project) -WorkingDirectory $projectRoot -PassThru
    Write-Host "LAUNCHED: $project (PID $($process.Id))"
} catch {
    throw "LAUNCH FAILED after successful build: $($_.Exception.Message)"
}
exit 0
