<#
bundle-release-kit.ps1 - 打包「无法从本仓库构建」的 64 位补丁运行时，供他人配合源码自行发布。

仓库里的源码能编出两个游戏核心 DLL（64 位 + 开源 32 位），但补丁的运行时代码（代理、合成器、
server.exe、x64 依赖库、sp64helper）来自 x64 工具链树，不在本仓库。这个脚本把它们收成一个 zip：
发布者解压后，把 release.cmd 的 -PluginSource 指向解压目录即可打出完整补丁包。

用法：
  .\bundle-kit.cmd                          # 从 MODS 里最新的 (1) CIV5MPDLL* 部署目录取，输出到 release-kit\
  .\bundle-kit.cmd -Source D:\some\DLL      # 指定来源目录
  .\bundle-kit.cmd -OutDir D:\out           # 指定输出目录

产物：<OutDir>\MPDLL-vp64-plugin-<版本>-<日期>.zip
      zip 内是「扁平插件目录」+ README.txt（含每个文件的 sha256 与用法），可直接当 -PluginSource。
#>
[CmdletBinding()]
param(
    [string]$Source = '',
    [string]$OutDir = '',
    [string]$Label = ''
)

$ErrorActionPreference = 'Stop'
$repo = $PSScriptRoot
if ($Source -ne '' -and -not [System.IO.Path]::IsPathRooted($Source)) {
    $Source = Join-Path $repo $Source
}
$modRoot = Join-Path $repo '(1) CIV5MPDLL'
$proj = Join-Path $modRoot '(1) CIV5MPDLL.civ5proj'
$userMods = Join-Path $env:USERPROFILE "Documents\My Games\Sid Meier's Civilization 5\MODS"
if (-not $OutDir) { $OutDir = Join-Path $repo 'release-kit' }

function Say([string]$m) { Write-Host ('[kit] ' + $m) -ForegroundColor Cyan }
function Ok([string]$m) { Write-Host ('[kit] OK: ' + $m) -ForegroundColor Green }
function Warn([string]$m) { Write-Host ('[kit] WARN: ' + $m) -ForegroundColor Yellow }
function Die([string]$m) { Write-Host ('[kit] FAIL: ' + $m) -ForegroundColor Red; exit 1 }
function Hash([string]$p) { return (Get-FileHash -LiteralPath $p -Algorithm SHA256).Hash.ToLower() }

# 这些文件都在发布目录的 DLL\ 下，路径相对它
$kitFiles = @(
    'CvGameCore_Expansion2.dll',
    'shell_composite.dll',
    'shell_composite.ini',
    'shell_composite.sha256',
    'sp64helper.exe',
    'sp64proxy.ini',
    'SP64\server.exe',
    'SP64\CvGameCore_Expansion2_x64.dll',
    'SP64\CvGameDatabase_x64.dll',
    'SP64\CvLocalization_x64.dll',
    'SP64\lua51_x64.dll',
    'SP64\purity.tsv')

# ---------------------------------------------------------------- 找来源
# A source-built run leaves the plugin folder here: use it before the deployed MODS copy.
if (-not $Source) {
    $built = Join-Path $repo 'BuildTemp\vp64-kit'
    if (Test-Path -LiteralPath $built) { $Source = $built }
}
if (-not $Source) {
    $cand = Get-ChildItem -LiteralPath $userMods -Directory -ErrorAction SilentlyContinue |
        Where-Object { $_.Name -like '(1) CIV5MPDLL*' } | Sort-Object LastWriteTime -Descending
    if ($cand.Count -gt 0) { $Source = Join-Path $cand[0].FullName 'DLL' }
    else {
        $stash = Join-Path (Split-Path $repo -Parent) '_review_tmp\vp64-plugin'
        if (Test-Path -LiteralPath $stash) { $Source = $stash }
    }
}
if (-not $Source) { Die '找不到插件来源：先跑 build_vp64.cmd（产物在 BuildTemp\vp64-kit），或用 -Source 指定一个含 CvGameCore_Expansion2.dll 的插件目录' }
if (-not (Test-Path -LiteralPath $Source)) { Die ('来源不存在: ' + $Source) }
Say ('来源: ' + $Source)

# ---------------------------------------------------------------- 校验来源
$missing = @()
foreach ($f in $kitFiles) {
    if (-not (Test-Path -LiteralPath (Join-Path $Source $f))) { $missing += $f }
}
if ($missing.Count -gt 0) { Die ('来源缺文件: ' + ($missing -join ', ')) }

$shaFile = Join-Path $Source 'shell_composite.sha256'
if (Test-Path -LiteralPath $shaFile) {
    $want = (Select-String -LiteralPath $shaFile -Pattern '^composite\s+([0-9a-fA-F]{64})' | Select-Object -First 1)
    if ($want) {
        $actual = Hash (Join-Path $Source 'shell_composite.dll')
        if ($actual -ne $want.Matches[0].Groups[1].Value.ToLower()) { Die 'shell_composite.dll 与清单不配对，来源不可用' }
    }
    $wantP = (Select-String -LiteralPath $shaFile -Pattern '^proxy\s+([0-9a-fA-F]{64})' | Select-Object -First 1)
    if ($wantP) {
        $actualP = Hash (Join-Path $Source 'CvGameCore_Expansion2.dll')
        if ($actualP -ne $wantP.Matches[0].Groups[1].Value.ToLower()) { Die '代理 DLL 与清单不配对，来源不可用' }
    }
    Ok 'composite / proxy 与 shell_composite.sha256 配对'
}

# ---------------------------------------------------------------- 版本标签
$version = 'unknown'
if (Test-Path -LiteralPath $proj) {
    $xml = [xml](Get-Content -LiteralPath $proj -Raw)
    $version = ($xml.GetElementsByTagName('ModVersion')[0].InnerText).Trim()
}
$git = @(& git -C $repo rev-parse --short HEAD 2>$null)
$githash = ''
if ($git.Count -gt 0) { $githash = $git[0].Trim() }
$stamp = Get-Date -Format 'yyyyMMdd-HHmm'
if (-not $Label) {
    $Label = 'MPDLL-vp64-plugin-v' + $version
    if ($githash) { $Label += '-' + $githash }
    $Label += '-' + $stamp
}

# ---------------------------------------------------------------- 暂存 + README
if (-not (Test-Path -LiteralPath $OutDir)) { New-Item -ItemType Directory -Force -Path $OutDir | Out-Null }
$stage = Join-Path $env:TEMP ('vp64-kit-' + [guid]::NewGuid().ToString('N').Substring(0, 8))
New-Item -ItemType Directory -Force -Path $stage | Out-Null

$rows = @()
foreach ($f in $kitFiles) {
    $from = Join-Path $Source $f
    $to = Join-Path $stage $f
    $parent = Split-Path -Parent $to
    if (-not (Test-Path -LiteralPath $parent)) { New-Item -ItemType Directory -Force -Path $parent | Out-Null }
    Copy-Item -LiteralPath $from -Destination $to -Force
    $rows += ('{0}  {1,12:N0}  {2}' -f (Hash $to), (Get-Item -LiteralPath $to).Length, $f)
}

$readme = @()
$readme += 'CIV5MPDLL - 64-bit patch runtime kit'
$readme += '===================================='
$readme += ''
$readme += 'This kit holds what the CIV5MPDLL repository cannot build: the 32-bit proxy'
$readme += '(CvGameCore_Expansion2.dll), the compositor (shell_composite.*), sp64helper.exe and'
$readme += 'the whole SP64\ runtime (server.exe, the x64 game core, its dependency DLLs, purity.tsv).'
$readme += 'The two game-core DLLs are built from source; these come from the x64 toolchain tree.'
$readme += ''
$readme += ('kit label   : ' + $Label)
$readme += ('mod version : ' + $version)
$readme += ('git commit  : ' + $(if ($githash) { $githash } else { 'unknown' }))
$readme += ('built       : ' + (Get-Date -Format 'yyyy-MM-dd HH:mm:ss'))
$readme += ('source      : ' + $Source)
$readme += ''
$readme += 'How to use it'
$readme += '-------------'
$readme += '1. clone https://github.com/YANYVDU/CIV5MPDLL (branch V11dev-x64)'
$readme += '2. unzip this kit anywhere, e.g. D:\vp64-kit'
$readme += '3. from the repository root run:'
$readme += '     release.cmd -Pack -PluginSource D:\vp64-kit'
$readme += '   (32-bit build needs VS2022 + LLVM clang-cl, no VS2008: the VC9 headers and libraries are vendored;'
$readme += '    the 64-bit build additionally needs the x64 toolchain tree - this kit spares you that,'
$readme += '    because SP64\CvGameCore_Expansion2_x64.dll and purity.tsv ship here and match each other.)'
$readme += ''
$readme += 'Files (sha256, size, path)'
$readme += '--------------------------'
$readme += $rows
$readme += ''
$readme += 'Note: the x64 game core is not reproducible byte for byte (COFF timestamps); ship the'
$readme += 'pair CvGameCore_Expansion2_x64.dll + purity.tsv together and do not rebuild it unless you'
$readme += 'also regenerate purity.tsv with the toolchain (proxy/tools/derive_purity.py).'
$readmeText = ($readme -join [Environment]::NewLine) + [Environment]::NewLine
[IO.File]::WriteAllText((Join-Path $stage 'README.txt'), $readmeText, (New-Object System.Text.UTF8Encoding($false)))

# ---------------------------------------------------------------- 打 zip
$zip = Join-Path $OutDir ($Label + '.zip')
if (Test-Path -LiteralPath $zip) { Remove-Item -LiteralPath $zip -Force }
Compress-Archive -Path (Join-Path $stage '*') -DestinationPath $zip -CompressionLevel Optimal
Remove-Item -LiteralPath $stage -Recurse -Force

$zipped = Get-Item -LiteralPath $zip
Ok ('kit: ' + $zip)
Write-Host ('     {0:N1} MB, {1} 个条目' -f ($zipped.Length / 1MB), (([IO.Compression.ZipFile]::OpenRead($zip)).Entries.Count))
Write-Host ('     sha256 ' + (Hash $zip))
Write-Host ''
Write-Host '发布者用法：release.cmd -Pack -PluginSource <解压目录>'
exit 0
