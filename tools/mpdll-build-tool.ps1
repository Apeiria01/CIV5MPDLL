# mpdll-build-tool.ps1 - MPDLL 编译 / 打包 / 发布 小工具（WinForms 图形界面）
# 用法：双击 tools\mpdll-build-tool.cmd，或
#       powershell -STA -ExecutionPolicy Bypass -File tools\mpdll-build-tool.ps1
#       powershell -STA -File tools\mpdll-build-tool.ps1 -SelfTest          # 只做界面自检
#       powershell -STA -File tools\mpdll-build-tool.ps1 -RunCommand 'echo hi'  # 命令行跑一步
param(
    [string]$RepoRoot = (Split-Path -Parent $PSScriptRoot),
    [switch]$SelfTest,
    [string]$RunCommand = ''
)

$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Windows.Forms
Add-Type -AssemblyName System.Drawing

$repo = (Resolve-Path -LiteralPath $RepoRoot).Path
$modRoot = Join-Path $repo '(1) CIV5MPDLL'
$projPath = Join-Path $modRoot '(1) CIV5MPDLL.civ5proj'
$customMods = Join-Path $repo 'CvGameCoreDLL_Expansion2\CustomMods.h'
# 全部路径都从运行环境推导：脚本位置、当前用户的“文档”、TEMP，不写死盘符或用户名
$userDocs = Join-Path ([Environment]::GetFolderPath('MyDocuments')) 'My Games\Sid Meier''s Civilization 5'
$modsDir = Join-Path $userDocs 'MODS'
$logPath = Join-Path $env:TEMP 'mpdll-build-tool.log'

# 子进程 PATH：只在能找到时把 python / git / clang-cl 所在目录补到前面（不写死安装位置）
$extraPaths = @()
foreach ($name in @('python', 'git', 'clang-cl')) {
    $cmd = Get-Command $name -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1
    if ($cmd -and $cmd.Source) { $extraPaths += (Split-Path -Parent $cmd.Source) }
}
if ($env:SP64_LLVM_BIN -and (Test-Path -LiteralPath $env:SP64_LLVM_BIN)) { $extraPaths += $env:SP64_LLVM_BIN }
$extraPaths = @($extraPaths | Sort-Object -Unique)
$childPath = (@($extraPaths) + @($env:PATH)) -join ';'

# ---------------------------------------------------------------- 界面
$form = New-Object System.Windows.Forms.Form
$form.Text = 'MPDLL 编译 / 打包 / 发布工具'
$form.Size = New-Object System.Drawing.Size(1000, 700)
$form.StartPosition = 'CenterScreen'
$form.MinimumSize = New-Object System.Drawing.Size(820, 560)
$form.Font = New-Object System.Drawing.Font('Microsoft YaHei UI', 9)

$top = New-Object System.Windows.Forms.Panel
$top.Dock = 'Top'
$top.Height = 120
$form.Controls.Add($top)

$lblRepo = New-Object System.Windows.Forms.Label
$lblRepo.Location = New-Object System.Drawing.Point(10, 8)
$lblRepo.AutoSize = $true
$top.Controls.Add($lblRepo)

$lblGit = New-Object System.Windows.Forms.Label
$lblGit.Location = New-Object System.Drawing.Point(10, 32)
$lblGit.AutoSize = $true
$top.Controls.Add($lblGit)

$btnRefresh = New-Object System.Windows.Forms.Button
$btnRefresh.Text = '刷新'
$btnRefresh.Location = New-Object System.Drawing.Point(10, 60)
$btnRefresh.Size = New-Object System.Drawing.Size(70, 26)
$top.Controls.Add($btnRefresh)

$lblModVersion = New-Object System.Windows.Forms.Label
$lblModVersion.Text = 'ModVersion:'
$lblModVersion.Location = New-Object System.Drawing.Point(100, 64)
$lblModVersion.AutoSize = $true
$top.Controls.Add($lblModVersion)

$txtModVersion = New-Object System.Windows.Forms.TextBox
$txtModVersion.Location = New-Object System.Drawing.Point(180, 61)
$txtModVersion.Size = New-Object System.Drawing.Size(45, 24)
$top.Controls.Add($txtModVersion)

$lblDllVersion = New-Object System.Windows.Forms.Label
$lblDllVersion.Text = 'DLL 版本号:'
$lblDllVersion.Location = New-Object System.Drawing.Point(240, 64)
$lblDllVersion.AutoSize = $true
$top.Controls.Add($lblDllVersion)

$txtDllVersion = New-Object System.Windows.Forms.TextBox
$txtDllVersion.Location = New-Object System.Drawing.Point(325, 61)
$txtDllVersion.Size = New-Object System.Drawing.Size(55, 24)
$top.Controls.Add($txtDllVersion)

$btnApplyVersion = New-Object System.Windows.Forms.Button
$btnApplyVersion.Text = '应用版本号'
$btnApplyVersion.Location = New-Object System.Drawing.Point(392, 60)
$btnApplyVersion.Size = New-Object System.Drawing.Size(90, 26)
$top.Controls.Add($btnApplyVersion)

$actions = New-Object System.Windows.Forms.Panel
$actions.Dock = 'Top'
$actions.Height = 96
$form.Controls.Add($actions)

function New-ActionButton($text, $x, $y, $w, $h) {
    $b = New-Object System.Windows.Forms.Button
    $b.Text = $text
    $b.Location = New-Object System.Drawing.Point($x, $y)
    $b.Size = New-Object System.Drawing.Size($w, $h)
    $actions.Controls.Add($b)
    return $b
}

$btnX86 = New-ActionButton '编 32 位' 10 8 90 30
$btnX64 = New-ActionButton '编 64 位' 108 8 90 30
$btnAll = New-ActionButton '32+64 全量' 206 8 100 30
$btnSp64 = New-ActionButton '64 位补丁套件' 314 8 110 30
$btnPack = New-ActionButton '打包（带哈希）' 432 8 110 30
$btnRelease = New-ActionButton '一键发布' 550 8 90 30
$btnCache = New-ActionButton '清缓存' 10 46 90 30
$btnClean = New-ActionButton '删除旧包' 108 46 90 30
$btnOpenMods = New-ActionButton '打开 MODS' 206 46 100 30
$btnOpenOut = New-ActionButton '打开输出目录' 314 46 110 30
$btnEnv = New-ActionButton '环境检查' 432 46 110 30

$logBox = New-Object System.Windows.Forms.RichTextBox
$logBox.Dock = 'Fill'
$logBox.ReadOnly = $true
$logBox.Font = New-Object System.Drawing.Font('Consolas', 9)
$logBox.BackColor = [System.Drawing.Color]::FromArgb(250, 250, 250)
$logBox.HideSelection = $false
$logBox.WordWrap = $false
$form.Controls.Add($logBox)

$status = New-Object System.Windows.Forms.StatusStrip
$statusLabel = New-Object System.Windows.Forms.ToolStripStatusLabel
$statusLabel.Text = '就绪'
$statusLabel.Spring = $true
$statusLabel.TextAlign = [System.Drawing.ContentAlignment]::MiddleLeft
$status.Items.Add($statusLabel) | Out-Null
$form.Controls.Add($status)

$script:allButtons = @($btnX86, $btnX64, $btnAll, $btnSp64, $btnPack, $btnRelease,
    $btnCache, $btnClean, $btnOpenMods, $btnOpenOut, $btnEnv, $btnRefresh, $btnApplyVersion)

function Append-Log([string]$text) {
    if ($null -eq $text) { $text = '' }
    $logBox.AppendText($text + "`r`n")
    $logBox.SelectionStart = $logBox.TextLength
    $logBox.ScrollToCaret()
    try { Add-Content -LiteralPath $logPath -Value $text -Encoding UTF8 } catch { }
}

function Set-Busy([bool]$busy, [string]$text) {
    foreach ($b in $script:allButtons) { $b.Enabled = -not $busy }
    $statusLabel.Text = $text
    [System.Windows.Forms.Application]::DoEvents()
}

function Invoke-Step([string]$title, [string]$cmdLine) {
    Append-Log ''
    Append-Log ('==== ' + $title + ' ====')
    Append-Log ('> ' + $cmdLine)
    Set-Busy $true $title

    # 把 stderr 合并进 stdout（在 cmd 层做），只同步读 stdout 一行行刷到界面，
    # 不用 DataReceived 事件（5.1 下事件线程回调会静默终止脚本）。
    $psi = New-Object System.Diagnostics.ProcessStartInfo
    $psi.FileName = 'cmd.exe'
    $psi.Arguments = '/c ' + $cmdLine + ' 2>&1'
    $psi.WorkingDirectory = $repo
    $psi.UseShellExecute = $false
    $psi.CreateNoWindow = $true
    $psi.RedirectStandardOutput = $true
    $psi.RedirectStandardError = $false
    $psi.StandardOutputEncoding = [System.Text.Encoding]::Default
    $psi.EnvironmentVariables['PATH'] = $childPath
    $psi.EnvironmentVariables['SP64_NO_PAUSE'] = '1'
    # LLVM 位置不写死在脚本里：从进程/用户/系统环境变量取；GUI 从旧资源管理器启动时也能拿到
    if (-not $psi.EnvironmentVariables.ContainsKey('SP64_LLVM_BIN')) {
        $llvm = $env:SP64_LLVM_BIN
        if (-not $llvm) { $llvm = [Environment]::GetEnvironmentVariable('SP64_LLVM_BIN', 'User') }
        if (-not $llvm) { $llvm = [Environment]::GetEnvironmentVariable('SP64_LLVM_BIN', 'Machine') }
        if ($llvm) { $psi.EnvironmentVariables['SP64_LLVM_BIN'] = $llvm }
    }

    $code = -1
    $proc = New-Object System.Diagnostics.Process
    $proc.StartInfo = $psi
    try {
        [void]$proc.Start()
        $reader = $proc.StandardOutput
        while (-not $reader.EndOfStream) {
            $line = $reader.ReadLine()
            if ($null -ne $line) { Append-Log $line }
            [System.Windows.Forms.Application]::DoEvents()
        }
        $proc.WaitForExit()
        $code = $proc.ExitCode
    }
    catch {
        Append-Log ('[异常] ' + $_.Exception.Message)
        $code = -1
    }
    finally {
        if (-not $proc.HasExited) { try { $proc.Kill() } catch { } }
        $proc.Dispose()
    }

    if ($code -eq 0) { Append-Log ('[完成] ' + $title) }
    else { Append-Log ('[失败] ' + $title + '（退出码 ' + $code + '）') }
    Set-Busy $false '就绪'
    return $code
}

function Get-GitInfo {
    try {
        $branch = (& git -C $repo rev-parse --abbrev-ref HEAD 2>$null).Trim()
        $hash = (& git -C $repo rev-parse --short HEAD 2>$null).Trim()
        $dirty = @(& git -C $repo status --porcelain 2>$null).Count
        return [pscustomobject]@{ Branch = $branch; Hash = $hash; Dirty = $dirty }
    }
    catch { return [pscustomobject]@{ Branch = '?'; Hash = '?'; Dirty = -1 } }
}

function Read-Versions {
    $modVer = ''
    if (Test-Path -LiteralPath $projPath) {
        $text = [IO.File]::ReadAllText($projPath)
        $m = [regex]::Match($text, '<ModVersion>\s*(\d+)\s*</ModVersion>')
        if ($m.Success) { $modVer = $m.Groups[1].Value }
    }
    $dllVer = ''
    if (Test-Path -LiteralPath $customMods) {
        $text = [IO.File]::ReadAllText($customMods)
        $m = [regex]::Match($text, 'MOD_DLL_VERSION_NUMBER\s*\(\(uint\)\s*(\d+)\s*\)')
        if ($m.Success) { $dllVer = $m.Groups[1].Value }
    }
    return [pscustomobject]@{ Mod = $modVer; Dll = $dllVer }
}

function Refresh-Info {
    $g = Get-GitInfo
    $lblRepo.Text = '仓库: ' + $repo
    $dirtyText = ''
    if ($g.Dirty -gt 0) { $dirtyText = '  工作区有 ' + $g.Dirty + ' 项未提交（打包会带上）' }
    elseif ($g.Dirty -eq 0) { $dirtyText = '  工作区干净' }
    $lblGit.Text = '分支: ' + $g.Branch + ' @ ' + $g.Hash + $dirtyText
    $v = Read-Versions
    $txtModVersion.Text = $v.Mod
    $txtDllVersion.Text = $v.Dll
    [System.Windows.Forms.Application]::DoEvents()
}

function Apply-Versions {
    $modText = $txtModVersion.Text.Trim()
    $dllText = $txtDllVersion.Text.Trim()
    if ($modText -notmatch '^\d+$' -or $dllText -notmatch '^\d+$') {
        [System.Windows.Forms.MessageBox]::Show('版本号必须是整数', '提示', 'OK', 'Warning') | Out-Null
        return
    }
    try {
        $bytes = [IO.File]::ReadAllBytes($projPath)
        $bom = ($bytes.Length -ge 3 -and $bytes[0] -eq 0xEF -and $bytes[1] -eq 0xBB -and $bytes[2] -eq 0xBF)
        $offset = 0
        if ($bom) { $offset = 3 }
        $text = [Text.Encoding]::UTF8.GetString($bytes, $offset, $bytes.Length - $offset)
        $text = [regex]::Replace($text, '<ModVersion>\s*\d+\s*</ModVersion>', '<ModVersion>' + $modText + '</ModVersion>')
        [IO.File]::WriteAllText($projPath, $text, (New-Object System.Text.UTF8Encoding($bom)))

        $hm = [IO.File]::ReadAllText($customMods)
        $hm = [regex]::Replace($hm, 'MOD_DLL_VERSION_NUMBER\s*\(\(uint\)\s*\d+\s*\)', 'MOD_DLL_VERSION_NUMBER ((uint) ' + $dllText + ')')
        [IO.File]::WriteAllText($customMods, $hm, (New-Object System.Text.UTF8Encoding($false)))

        Append-Log ('版本号已更新: ModVersion=' + $modText + '，DLL 版本=' + $dllText)
        Refresh-Info
    }
    catch {
        [System.Windows.Forms.MessageBox]::Show('写入版本号失败: ' + $_.Exception.Message, '错误', 'OK', 'Error') | Out-Null
    }
}

function Confirm-Step([string]$text) {
    $r = [System.Windows.Forms.MessageBox]::Show($text, '确认', 'YesNo', 'Question')
    return ($r -eq 'Yes')
}

function Cmd-Release([string]$extra) {
    return ('"' + (Join-Path $repo 'release.cmd') + '" ' + $extra)
}

# ---------------------------------------------------------------- 事件
$btnRefresh.Add_Click({ Refresh-Info })
$btnApplyVersion.Add_Click({ Apply-Versions })

$btnX86.Add_Click({ [void](Invoke-Step '编译 32 位' (Cmd-Release '-SkipX64')) })
$btnX64.Add_Click({ [void](Invoke-Step '编译 64 位' (Cmd-Release '-SkipX86')) })
$btnAll.Add_Click({ [void](Invoke-Step '编译 32+64 位' (Cmd-Release '')) })
$btnSp64.Add_Click({ [void](Invoke-Step '构建 64 位补丁套件' ('"' + (Join-Path $repo 'build_sp64.cmd') + '"')) })
$btnPack.Add_Click({ [void](Invoke-Step '打包（带哈希）' (Cmd-Release '-Pack -Stamp')) })

$btnRelease.Add_Click({
        if (-not (Confirm-Step "将依次执行：`n  1. build_sp64.cmd（64 位补丁套件，约 5-10 分钟）`n  2. release.cmd -Pack -Stamp（全量编译 + 打包）`n`n继续？")) { return }
        $rc = Invoke-Step '构建 64 位补丁套件' ('"' + (Join-Path $repo 'build_sp64.cmd') + '"')
        if ($rc -ne 0) { Append-Log '套件构建失败，停止。'; return }
        [void](Invoke-Step '全量编译 + 打包' (Cmd-Release '-Pack -Stamp'))
    })

$btnCache.Add_Click({
        if (-not (Confirm-Step '清空文明五 cache 与 ModUserData 的内容（保留文件夹）？')) { return }
        $targets = @((Join-Path $userDocs 'cache'), (Join-Path $userDocs 'ModUserData'))
        $total = 0
        foreach ($d in $targets) {
            if (-not (Test-Path -LiteralPath $d)) { continue }
            foreach ($it in @(Get-ChildItem -LiteralPath $d -Force -ErrorAction SilentlyContinue)) {
                try { Remove-Item -LiteralPath $it.FullName -Recurse -Force -ErrorAction Stop; $total++ } catch { }
            }
        }
        Append-Log ('缓存已清理（删除 ' + $total + ' 项）')
    })

$btnClean.Add_Click({
        $pkgs = @(Get-ChildItem -LiteralPath $modsDir -Directory -ErrorAction SilentlyContinue |
            Where-Object { $_.Name -like '(1) CIV5MPDLL*' } | Sort-Object LastWriteTime -Descending)
        if ($pkgs.Count -le 1) { Append-Log '没有需要删除的旧包（最多只有一个）。'; return }
        $keep = $pkgs[0]
        $del = @($pkgs | Select-Object -Skip 1)
        $names = ($del | ForEach-Object { '  ' + $_.Name }) -join "`n"
        if (-not (Confirm-Step ("保留：" + $keep.Name + "`n`n删除以下 " + $del.Count + " 个旧包？`n" + $names))) { return }
        foreach ($p in $del) {
            try { Remove-Item -LiteralPath $p.FullName -Recurse -Force -ErrorAction Stop; Append-Log ('已删除: ' + $p.Name) }
            catch { Append-Log ('删除失败: ' + $p.Name + ' - ' + $_.Exception.Message) }
        }
    })

$btnOpenMods.Add_Click({ if (Test-Path -LiteralPath $modsDir) { Invoke-Item $modsDir } })
$btnEnv.Add_Click({ [void](Invoke-Step '环境检查' 'where python & where clang-cl & where cmake & where ninja & where git & where tar') })
$btnOpenOut.Add_Click({
        $obj = Join-Path $repo 'BuildOutput'
        if (Test-Path -LiteralPath $obj) { Invoke-Item $obj }
        else { Append-Log ('输出目录不存在: ' + $obj) }
    })

# ---------------------------------------------------------------- 启动
Append-Log ('MPDLL 构建工具已启动。仓库: ' + $repo)
Append-Log ('PATH 补充: ' + ($extraPaths -join '; '))
Append-Log ('日志同步写入: ' + $logPath)
Refresh-Info

if ($RunCommand -ne '') {
    $code = Invoke-Step '命令行' $RunCommand
    exit $code
}

if ($SelfTest) {
    Write-Host 'SELFTEST OK'
    $form.Dispose()
    exit 0
}

[void]$form.ShowDialog()
