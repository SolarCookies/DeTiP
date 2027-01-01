# Builds the native program with every core, one build at a time across every process on the PC: a build waits for the
# one running to finish (a system wide mutex), so several people or tools working in the same tree can share one build
# folder instead of each building everything again in a folder of their own.
#
# Usage: powershell -NoProfile -File scripts\locked_build.ps1 [-Config release] [-Targets detip_native,detip_install] [-CopyTo <folder>] [more cmake --build options]
#   -Config   debug, release, relwithdebinfo or profile (release with the Tracy profiler's zones, docs/native_profiling.md):
#             the preset win-amd64-<config>, built into out\native\win-amd64-<config>
#   -Targets  the targets to build (detip_native and detip_install when not given)
#   -CopyTo   after a good build, the program (exe, dlls, map, PDB when there is one, data and shaders) copied to this folder, to run from there: a game
#             running from the build's own bin keeps its exe from being replaced, which would fail the next build. A
#             program still running from this folder has its files moved aside into old\ first, so a test run never
#             holds a build up
# The exit code is the build's.

param(
    [ValidateSet('debug', 'release', 'relwithdebinfo', 'profile')] [string] $Config = 'release',
    [string[]] $Targets = @('detip_native', 'detip_install'),
    [string] $CopyTo = '',
    [Parameter(ValueFromRemainingArguments = $true)] [string[]] $BuildArgs = @()
)

# Through -File a list comes in as one string ("a,b"), so the targets are split at their commas.
$Targets = @($Targets | ForEach-Object { $_ -split ',' } | Where-Object { $_ })
# A relative -CopyTo is taken from the caller's folder, before the build moves into the project's folder.
if ($CopyTo) { $CopyTo = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($CopyTo) }
$root = Split-Path $PSScriptRoot -Parent
$preset = "win-amd64-$Config"
$bin = Join-Path $root "out\native\$preset\bin"

$mutex = [System.Threading.Mutex]::new($false, 'Global\DeTiPNativeBuild')
try {
    if (-not $mutex.WaitOne(0)) {
        Write-Host 'Another build is running; waiting for it to finish.'
        [void] $mutex.WaitOne()
    }
} catch [System.Threading.AbandonedMutexException] {
    # The last holder died without letting go; the mutex is ours now.
}

$code = 1
Push-Location $root
try {
    cmake --preset $preset | Out-Host
    $code = $LASTEXITCODE
    if ($code -eq 0) {
        cmake --build --preset $preset --target @Targets @BuildArgs | Out-Host
        $code = $LASTEXITCODE
    }
    if ($code -eq 0 -and $CopyTo) {
        New-Item -ItemType Directory -Force $CopyTo | Out-Null
        # A program still running from the folder (a test run) keeps its files open, and robocopy would wait on them a
        # million times over. Windows lets a running program's files be renamed, so they move aside into old\ and the
        # run goes on from there; the copies no run holds any more are cleared first.
        $old = Join-Path $CopyTo 'old'
        if (Test-Path $old) {
            Get-ChildItem $old -File | ForEach-Object { try { Remove-Item $_.FullName -Force -ErrorAction Stop } catch {} }
        }
        foreach ($file in Get-ChildItem -Path (Join-Path $CopyTo '*') -File -Include 'detip_native.exe', 'detip_install.exe', '*.dll') {
            try {
                [System.IO.File]::Open($file.FullName, 'Open', 'ReadWrite', 'None').Dispose()
            } catch {
                New-Item -ItemType Directory -Force $old | Out-Null
                Move-Item $file.FullName (Join-Path $old ('{0}.{1}{2}' -f $file.BaseName, (Get-Date -Format 'HHmmssfff'), $file.Extension))
            }
        }
        robocopy $bin $CopyTo detip_native.exe detip_native.map detip_native.pdb detip_install.exe *.dll /NJH /NJS /NP /NFL /NDL /R:5 /W:2 | Out-Null
        foreach ($folder in 'data', 'shaders') {
            robocopy (Join-Path $bin $folder) (Join-Path $CopyTo $folder) /MIR /NJH /NJS /NP /NFL /NDL | Out-Null
        }
        Write-Host "Copied the program to $CopyTo"
    }
} finally {
    Pop-Location
    $mutex.ReleaseMutex()
    $mutex.Dispose()
}

if ($code -ne 0) { Write-Host 'The build failed.' } else { Write-Host "Built into $bin" }
exit $code
