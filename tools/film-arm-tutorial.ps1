# 腕のチュートリアル映像（腕を拾ったあとに HUD で流す、単押し → 長押しの映像）を撮って、スプライトシートを作るスクリプト
# 使い方:
#   .\tools\film-arm-tutorial.ps1 -Set v2                   … Debug をビルドして、プランの全部の腕を撮り、組 v2 に書く
#   .\tools\film-arm-tutorial.ps1 -Set v4 -CameraScale 1    … カメラの距離の倍率を替えて撮る（付けなければプランの camera_scale。今は 0.8）
#   .\tools\film-arm-tutorial.ps1 -Set v2 -Arm hammer,spear … 指定した腕だけ撮る
#   -NoBuild … ビルドしないで撮る（x64\Debug\Proto1.exe を使う）／ -Keep … 撮った画像（1280×720）を作業フォルダに残す
# 組（-Set）は assets\textures\tutorial\<組> のフォルダ。ゲームがどの組を読むかは src\game\visorhud.cpp の TUTORIAL_SET。
# 撮影のプラン（腕ごとの置き方・カメラ・押すフレーム・撮る範囲）は tools\arm-tutorial-plan.txt。
# ゲームは Debug ビルドだけにある撮影モード（--arm-film）と AI テストモード（--ai-test）で動かす。人の入力は使わず、画面は前に出ない。
# できるもの: assets\textures\tutorial\<組>\arm_<腕>.png（スプライトシート）と arm_<腕>.txt（コマ数と押すコマ）。
# 詳しくは docs\dev\04_画面確認の方法.md の「腕のチュートリアル映像を撮る」。
param(
    [string]$Set = "",
    [double]$CameraScale = 0,
    [string[]]$Arm = @(),
    [switch]$NoBuild,
    [switch]$Keep,
    [string]$WorkDir = (Join-Path $env:TEMP "Proto1_arm_film")
)

. "$PSScriptRoot\common.ps1"
Set-Location $RepoRoot
Add-Type -AssemblyName System.Drawing

$planPath = Join-Path $PSScriptRoot "arm-tutorial-plan.txt"
if ($Set -notmatch '^[a-z0-9_-]+$') { Stop-Team "書き出す組を -Set で指定してください（英小文字・数字。例：-Set v3）" }
$outDir = Join-Path $RepoRoot "assets\textures\tutorial\$Set"
$exe = Join-Path $RepoRoot "x64\Debug\Proto1.exe"
$armKey = "RBUTTON"	# 右腕のボタン（すべて右腕で撮る）

# ---- プランを読む（[名前] の節に「名前 = 値」。# から後ろはコメント）----
function Read-Plan([string]$path) {
    $plan = [ordered]@{}
    $section = $null
    $lineNo = 0
    foreach ($raw in [System.IO.File]::ReadAllLines($path, [System.Text.Encoding]::UTF8)) {
        $lineNo++
        $line = ($raw -replace '#.*$', '').Trim()
        if ($line -eq "") { continue }
        if ($line -match '^\[(.+)\]$') { $section = $Matches[1]; $plan[$section] = @{}; continue }
        if ($line -notmatch '^([a-z_]+)\s*=\s*(.*)$' -or $null -eq $section) { Stop-Team "プランの $lineNo 行目が読めません：$raw" }
        $plan[$section][$Matches[1]] = $Matches[2].Trim()
    }
    return $plan
}

# 「0:tap 18:down 60:up」を、フレームの順の命令の並びにする
function Read-Keys([string]$text, [string]$where) {
    $keys = @()
    foreach ($item in ($text -split '\s+' | Where-Object { $_ -ne "" })) {
        if ($item -notmatch '^(\d+):(tap|down|up)$') { Stop-Team "$where の keys が読めません：$item（例：0:tap 30:down 90:up）" }
        $keys += [pscustomobject]@{ Frame = [int]$Matches[1]; Action = $Matches[2] }
    }
    if ($keys.Count -eq 0) { Stop-Team "$where の keys がありません" }
    return ($keys | Sort-Object Frame)
}

# 「12-60」を撮る範囲にする
function Read-Range([string]$text, [string]$where) {
    if ($text -notmatch '^(\d+)\s*-\s*(\d+)$') { Stop-Team "$where の shots が読めません：$text（例：12-60）" }
    $from = [int]$Matches[1]; $to = [int]$Matches[2]
    if ($to -lt $from) { Stop-Team "$where の shots の終わりが始めより前です：$text" }
    return @($from, $to)
}

# setup の distance（カメラの距離）だけを倍にする（見る点・向きはそのまま）
function Scale-Setup([string]$setup) {
    if ($CameraScale -eq 1.0) { return $setup }
    $parts = foreach ($item in ($setup -split ';')) {
        if ($item -match '^\s*distance\s*=\s*([0-9.]+)\s*$') { "distance=" + ([double]$Matches[1] * $CameraScale).ToString("0.###", [Globalization.CultureInfo]::InvariantCulture) }
        else { $item }
    }
    return ($parts -join ';')
}

# 単押しが1回だけ（単発の攻撃）のとき、1回の攻撃では短すぎるので、mash_seconds 秒のあいだ mash_interval フレームおきに押し続ける。
# プランの [common] の single_tap で切り替える（mash：続けて押して撮り、mash_plays 回流す／once：最初の仕様。1回だけ押して撮る）。
function Get-Mash([string]$part, [hashtable]$section, [hashtable]$common) {
    if ($part -ne "tap" -or $common["single_tap"] -ne "mash") { return $null }
    $keys = @(Read-Keys $section["tap_keys"] "[tap]")
    if ($keys.Count -ne 1 -or $keys[0].Action -ne "tap") { return $null }
    $interval = if ($section.ContainsKey("mash_interval")) { [int]$section["mash_interval"] } else { [int]$common["mash_interval"] }
    $length = [int][Math]::Round([double]$common["mash_seconds"] * 60)
    $items = @()
    for ($f = 0; $f -lt $length; $f += $interval) { $items += "${f}:tap" }
    return [pscustomobject]@{ Keys = ($items -join ' '); Shots = "0-$($length - [int]$common['step'])"; Plays = [int]$common["mash_plays"] }
}

# 撮るフレームの並びの中で、そのフレーム以後で最初に撮るコマの番号（範囲より前なら 0、後なら コマ数）
function Get-ShotIndex([int[]]$shots, [int]$frame) {
    for ($i = 0; $i -lt $shots.Count; $i++) { if ($shots[$i] -ge $frame) { return $i } }
    return $shots.Count
}

# 1つの区間（単押しか長押し）を撮る。撮った画像のパスと、押す・離すのコマを返す
function Invoke-Section([string]$name, [string]$part, [hashtable]$section, [hashtable]$common) {
    $where = "[$name] の ${part}"
    $setup = if ($section.ContainsKey("${part}_setup")) { $section["${part}_setup"] } else { $section["setup"] }
    if (-not $setup) { Stop-Team "[$name] に setup がありません" }
    $setup = Scale-Setup $setup
    $mash = Get-Mash $part $section $common
    $keys = Read-Keys $(if ($mash) { $mash.Keys } else { $section["${part}_keys"] }) $where
    $range = Read-Range $(if ($mash) { $mash.Shots } else { $section["${part}_shots"] }) $where
    $step = [int]$common["step"]
    $preroll = [int]$common["preroll"]
    $tapShow = [int]$common["tap_show"]
    $shots = @()
    for ($f = $range[0]; $f -le $range[1]; $f += $step) { $shots += $f }

    # AI テストの手順を作る（区間の 0 フレーム目の前に preroll だけ待つ。shot も wait も1フレーム進める）
    $dir = Join-Path $WorkDir "$name-$part"
    if (Test-Path $dir) { Get-ChildItem $dir -Filter *.png | Remove-Item -Force }
    New-Item -ItemType Directory -Force $dir | Out-Null
    $lines = @("# $name の ${part}（film-arm-tutorial.ps1 が作った手順）", "wait $preroll")
    $last = [Math]::Max($range[1], ($keys | Measure-Object -Property Frame -Maximum).Maximum)
    $pendingWait = 0
    for ($f = 0; $f -le $last; $f++) {
        $now = @($keys | Where-Object { $_.Frame -eq $f })
        if ($now.Count -gt 0 -and $pendingWait -gt 0) { $lines += "wait $pendingWait"; $pendingWait = 0 }
        foreach ($k in $now) { $lines += "$($k.Action) $armKey" }
        $index = [Array]::IndexOf($shots, $f)
        if ($index -ge 0) {
            if ($pendingWait -gt 0) { $lines += "wait $pendingWait"; $pendingWait = 0 }
            $lines += ("shot f{0:D3}" -f $index)
        }
        else { $pendingWait++ }
    }
    if ($pendingWait -gt 0) { $lines += "wait $pendingWait" }
    $lines += "quit"
    $script = Join-Path $dir "script.txt"
    [System.IO.File]::WriteAllLines($script, $lines)

    # 撮る（ゲームは前に出ず、人の入力も使わない）
    $arguments = "--ai-test `"$script`" --ai-test-out `"$dir`" --arm-film `"arm=$name;$setup`""
    $process = Start-Process $exe -ArgumentList $arguments -PassThru
    $process.WaitForExit()
    $images = @(Get-ChildItem $dir -Filter "f*.png" | Sort-Object Name)
    if ($process.ExitCode -ne 0 -or $images.Count -ne $shots.Count) {
        Stop-Team "$where を撮れませんでした（戻り値 $($process.ExitCode)、画像 $($images.Count) / $($shots.Count) 枚）。" "ログ：$(Join-Path $dir 'ai-test.log')"
    }

    # 押す・離すのコマ（tap は tap_show フレームだけ沈める。down から up までは沈めたまま）
    $press = @(); $release = @()
    $down = -1
    foreach ($k in $keys) {
        if ($k.Action -eq "tap") { $press += Get-ShotIndex $shots $k.Frame; $release += Get-ShotIndex $shots ($k.Frame + $tapShow) }
        elseif ($k.Action -eq "down") { $down = $k.Frame }
        elseif ($down -ge 0) { $press += Get-ShotIndex $shots $down; $release += Get-ShotIndex $shots $k.Frame; $down = -1 }
    }
    for ($i = 0; $i -lt $press.Count; $i++) {
        if ($release[$i] -le $press[$i]) { $release[$i] = $press[$i] + 1 }
        if ($release[$i] -gt $shots.Count) { $release[$i] = $shots.Count }
        # 次に押すまでに1コマ以上あれば、1コマは離した絵を見せる（続けて押しても、押し直したのが分かるように）。
        if ($i + 1 -lt $press.Count -and $release[$i] -ge $press[$i + 1]) { $release[$i] = [Math]::Max($press[$i] + 1, $press[$i + 1] - 1) }
    }
    $plays = if ($mash) { $mash.Plays } else { 0 }
    return [pscustomobject]@{ Images = $images; Press = $press; Release = $release; Dir = $dir; Plays = $plays }
}

# ---- ここから ----
if (-not (Test-Path $planPath)) { Stop-Team "撮影のプランがありません：$planPath" }
$plan = Read-Plan $planPath
$common = $plan["common"]
foreach ($key in "frame_width", "frame_height", "columns", "step", "preroll", "tap_show", "crop", "single_tap", "mash_seconds", "mash_interval", "mash_plays") {
    if (-not $common -or -not $common.ContainsKey($key)) { Stop-Team "プランの [common] に $key がありません" }
}
$arms = @($plan.Keys | Where-Object { $_ -ne "common" })
if ($Arm.Count -gt 0) {
    foreach ($a in $Arm) { if ($arms -notcontains $a) { Stop-Team "プランにない腕です：$a（あるのは $($arms -join ', ')）" } }
    $arms = $Arm
}

if (-not $NoBuild) {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} "Microsoft Visual Studio\Installer\vswhere.exe"
    $msbuild = & $vswhere -latest -requires Microsoft.Component.MSBuild -find "MSBuild\**\Bin\MSBuild.exe" | Select-Object -First 1
    if (-not $msbuild) { Stop-Team "MSBuild が見つかりません。" }
    Write-Step "Proto1 をビルドしています（Debug）"
    $out = & $msbuild (Join-Path $RepoRoot "Proto1.vcxproj") /p:Configuration=Debug /p:Platform=x64 /v:minimal /nologo 2>&1
    if ($LASTEXITCODE -ne 0) {
        $out | Select-String -Pattern "error" | ForEach-Object { Write-Host "  $_" -ForegroundColor Red }
        Stop-Team "ビルドに失敗しました。"
    }
}
if (-not (Test-Path $exe)) { Stop-Team "$exe がありません。" "-NoBuild を外してビルドしてください" }
New-Item -ItemType Directory -Force $outDir | Out-Null
New-Item -ItemType Directory -Force $WorkDir | Out-Null

# カメラの距離の倍率（-CameraScale を付けなければプランの camera_scale。どちらもなければ 1）
if ($CameraScale -eq 0) { $CameraScale = if ($common.ContainsKey("camera_scale")) { [double]::Parse($common["camera_scale"], [Globalization.CultureInfo]::InvariantCulture) } else { 1.0 } }
if ($CameraScale -le 0) { Stop-Team "カメラの距離の倍率は 0 より大きくしてください（例：0.8）" }
$fw = [int]$common["frame_width"]; $fh = [int]$common["frame_height"]; $columns = [int]$common["columns"]
$fps = [int][Math]::Round(60 / [int]$common["step"])
foreach ($name in $arms) {
    $armPlan = $plan[$name]
    Write-Step "$name を撮っています"
    $tap = Invoke-Section $name "tap" $armPlan $common
    $hold = Invoke-Section $name "hold" $armPlan $common

    # 切り取り（1280×720 の中の四角）→ 縮めて、単押し → 長押しの順に横 columns コマずつ並べる
    $cropText = if ($armPlan.ContainsKey("crop")) { $armPlan["crop"] } else { $common["crop"] }
    $c = @($cropText -split '\s*,\s*' | ForEach-Object { [int]$_ })
    if ($c.Count -ne 4) { Stop-Team "[$name] の crop が読めません：$cropText（例：0,0,1280,720）" }
    $all = @($tap.Images) + @($hold.Images)
    $rows = [Math]::Ceiling($all.Count / $columns)
    $sheet = New-Object System.Drawing.Bitmap ($fw * $columns), ($fh * $rows), ([System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
    $g = [System.Drawing.Graphics]::FromImage($sheet)
    $g.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
    $g.PixelOffsetMode = [System.Drawing.Drawing2D.PixelOffsetMode]::HighQuality
    $g.Clear([System.Drawing.Color]::Black)
    for ($i = 0; $i -lt $all.Count; $i++) {
        $image = [System.Drawing.Image]::FromFile($all[$i].FullName)
        $dest = New-Object System.Drawing.Rectangle (($i % $columns) * $fw), ([Math]::Floor($i / $columns) * $fh), $fw, $fh
        $src = New-Object System.Drawing.Rectangle $c[0], $c[1], $c[2], $c[3]
        $g.DrawImage($image, $dest, $src, [System.Drawing.GraphicsUnit]::Pixel)
        $image.Dispose()
    }
    $g.Dispose()
    $png = Join-Path $outDir "arm_$name.png"
    $sheet.Save($png, [System.Drawing.Imaging.ImageFormat]::Png)
    $sheet.Dispose()

    $txt = @(
        "# 腕のチュートリアル映像（$name、組 $Set、カメラの距離 ×$CameraScale、single_tap=$($common['single_tap'])）。tools\film-arm-tutorial.ps1 が tools\arm-tutorial-plan.txt から作った。手で直さない。",
        "frame_width $fw", "frame_height $fh", "columns $columns", "fps $fps",
        "tap_frames $($tap.Images.Count)", "tap_press $($tap.Press -join ' ')", "tap_release $($tap.Release -join ' ')",
        "hold_frames $($hold.Images.Count)", "hold_press $($hold.Press -join ' ')", "hold_release $($hold.Release -join ' ')"
    )
    # 続けて押して撮った単押しは、決めた回数だけ流す（書かない区間は、ゲームが短ければ 2 秒に届くまでくり返す）。
    if ($tap.Plays -gt 0) { $txt += "tap_repeat $($tap.Plays)" }
    [System.IO.File]::WriteAllLines((Join-Path $outDir "arm_$name.txt"), $txt)
    if (-not $Keep) { Remove-Item $tap.Dir, $hold.Dir -Recurse -Force }
    Write-Ok "$name：単押し $($tap.Images.Count) コマ・長押し $($hold.Images.Count) コマ → $png"
}
Write-Ok "撮り終わりました（組 $Set）。ゲームで見るときは src\game\visorhud.cpp の TUTORIAL_SET を `"$Set`" にしてビルドし、DEBUG で腕を替えると HUD に流れます。"
