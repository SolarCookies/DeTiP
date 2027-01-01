<#
.SYNOPSIS
DeTiP native: compiles the native program's sources one by one and checks that they stay isolated from the old game.

.DESCRIPTION
Each .cpp of the source folders (or the ones given with -Path) is compiled by clang++ as C++23 into a
throwaway object with warnings on, the project's root as the include root, in the pointer mode -Bits gives (64 unless told 32).
Up to -Jobs compilers run at once, each at below normal priority, so the check never touches a build directory or
slows the machine down.

Then every file of the source folders is searched for anything of the old game: a path into src/ or
generated/, the rexglue SDK, RexFabric, RexExtract, retip, a rex/ header, or an include of decomp/ code. Each hit is an
isolation violation (docs/detip_native.md, The native program).

Exits 1 when any file fails to compile or any violation is found.

.EXAMPLE
tools\detip\native_check.ps1
tools\detip\native_check.ps1 -Bits 32
tools\detip\native_check.ps1 -Path game\ml\ml_vec.cpp
#>
param([string[]]$Path = @(), [ValidateSet(32, 64)][int]$Bits = 64, [ValidateRange(1, 6)][int]$Jobs = 6)

$root = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
$thirdparty = Join-Path $root 'thirdparty'
# The folders of the root that hold no source of the program's own.
$notSource = @('.git', '.vscode', 'docs', 'game_files', 'out', 'thirdparty', 'tools')
$source = @(Get-ChildItem $root -Directory -Force | Where-Object { $notSource -notcontains $_.Name } | ForEach-Object { $_.FullName })
# The Switch's own files, which only its toolchain compiles (docs/native_switch.md).
$switchOnly = '_switch\.cpp$|\\rhi\\deko3d\\'
$clang = 'C:\LLVM\bin\clang++.exe'
if (-not (Test-Path $clang)) { $clang = (Get-Command clang++ -ErrorAction Stop).Source }

# `pwsh -File` hands a list over as one comma joined string, so split it here as well.
$Path = @($Path | ForEach-Object { $_ -split ',' } | Where-Object { $_ })
$files = if ($Path.Count) { @($Path | ForEach-Object { (Resolve-Path $_).Path }) } else { @(Get-ChildItem $source -Recurse -Filter *.cpp | ForEach-Object { $_.FullName } | Where-Object { $_ -notmatch $switchOnly }) }

# The flags CMakeLists.txt builds with, and the third party headers native code includes.
$flags = @('-std=c++23', '-Wall', '-Wextra', '-Wno-unused-parameter', '-Wno-missing-designated-field-initializers', '-O1', "-DDETIP_NATIVE_POINTER_BITS=$Bits", '-DNOMINMAX', '-DWIN32_LEAN_AND_MEAN', '-DXXH_INLINE_ALL', '-DMINIZ_NO_ZLIB_COMPATIBLE_NAMES=1', '-msse4.1', '-I', "`"$root`"", '-isystem', "`"$thirdparty\xxhash`"", '-isystem', "`"$thirdparty\miniz`"", '-isystem', "`"$thirdparty\json`"", '-isystem', "`"$thirdparty\stb`"", '-isystem', "`"$thirdparty\SDL3\include`"", '-isystem', "`"$thirdparty\SPIRV-Cross`"", '-isystem', "`"$thirdparty\imgui`"", '-isystem', "`"$thirdparty\imgui\backends`"", '-isystem', "`"$thirdparty\khronos`"", '-isystem', "`"$thirdparty\lua\src`"", '-isystem', "`"$thirdparty\tomlplusplus`"")

# One directory per run, so checks running at the same time never share an object or error file.
$out = Join-Path ([System.IO.Path]::GetTempPath()) "detip_native_check\$PID"
New-Item -ItemType Directory -Force $out | Out-Null

# The header the build writes from DETIP_RHI_BACKENDS (render/CMakeLists.txt): here every backend folder there is.
$backendList = Join-Path $out 'include\render\rhi'
New-Item -ItemType Directory -Force $backendList | Out-Null
$backends = (Get-ChildItem (Join-Path $root 'render\rhi') -Directory | Where-Object { Test-Path (Join-Path $_.FullName 'backend.cmake') } | ForEach-Object { "X($($_.Name))" }) -join ' '
Set-Content -Path (Join-Path $backendList 'rhi_backend_list.h') -Value "#pragma once`n#define DETIP_RHI_BACKEND_LIST(X) $backends"
$flags += @('-I', "`"$(Join-Path $out 'include')`"")

$failed = 0
$running = @()
$index = 0

function Complete-Compile($job) {
  $job.Process.WaitForExit()
  $errors = Get-Content $job.Errors -Raw
  $relative = [System.IO.Path]::GetRelativePath($root, $job.File)
  if ($job.Process.ExitCode -ne 0) {
    $script:failed++
    "FAILED $relative"
    $errors
  } elseif ($errors) {
    "warnings $relative"
    $errors
  } else {
    "ok $relative"
  }
}

foreach ($file in $files) {
  while ($running.Count -ge $Jobs) {
    $done = @($running | Where-Object { $_.Process.HasExited })
    if (-not $done.Count) { Start-Sleep -Milliseconds 50; continue }
    foreach ($job in $done) { Complete-Compile $job }
    $running = @($running | Where-Object { -not $_.Process.HasExited })
  }
  $index++
  $object = Join-Path $out "$index.o"
  $errors = Join-Path $out "$index.txt"
  $process = Start-Process -FilePath $clang -ArgumentList ($flags + @('-c', "`"$file`"", '-o', "`"$object`"")) -NoNewWindow -PassThru -RedirectStandardError $errors
  try { $process.PriorityClass = 'BelowNormal' } catch {}
  $running += [pscustomobject]@{ Process = $process; File = $file; Errors = $errors }
}
foreach ($job in $running) { Complete-Compile $job }
Remove-Item -Recurse -Force $out -ErrorAction SilentlyContinue
"$($files.Count) files, $failed failed ($Bits bit pointers)"

# The isolation rule: nothing in the source folders names the old game's files or libraries.
$forbidden = @(
  @{ Pattern = '\bsrc[/\\]'; What = 'a path into src/' },
  @{ Pattern = '\bgenerated[/\\]'; What = 'a path into generated/' },
  @{ Pattern = 'rexglue'; What = 'the rexglue SDK' },
  @{ Pattern = 'rexfabric'; What = 'RexFabric' },
  @{ Pattern = 'rexextract'; What = 'RexExtract' },
  @{ Pattern = '\bretip\b'; What = 'retip' },
  @{ Pattern = '\brex/'; What = 'a rex/ header' },
  @{ Pattern = '^\s*#\s*include\s*[<"][^>"]*\bdecomp(_native)?/'; What = 'an include of decomp/ code' }
)
# Lines the rule lets through, each named exactly with its reason. The save folder's name is the current game's, kept so
# its saves load (docs/detip_native.md, The platform layer); it is data, not a reference to the old game's code.
$allowed = @(
  @{ File = 'platform\platform_files.cpp'; Line = 'const std::string_view kSaveFolderName = "retip";' }
)
$violations = 0
foreach ($file in Get-ChildItem $source -Recurse -File) {
  $relative = [System.IO.Path]::GetRelativePath($root, $file.FullName)
  foreach ($rule in $forbidden) {
    foreach ($hit in Select-String -Path $file.FullName -Pattern $rule.Pattern) {
      if ($allowed | Where-Object { $_.File -eq $relative -and $_.Line -eq $hit.Line.Trim() }) { continue }
      $violations++
      "ISOLATION ${relative}:$($hit.LineNumber): $($rule.What): $($hit.Line.Trim())"
    }
  }
}
"$violations isolation violations"
if ($failed -or $violations) { exit 1 }
