# 配布専用。開発・テストで使う Proto1.exe はそのまま残す。
# 使い方：.\tools\package-game.ps1
[CmdletBinding()]
param()

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$title = 'ブラキオンファイト'
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$msbuild = & $vswhere -latest -requires Microsoft.Component.MSBuild -find 'MSBuild\**\Bin\MSBuild.exe' | Select-Object -First 1
if (-not $msbuild) { throw 'Visual Studio の MSBuild が見つかりません。' }

# Release のビルドで exe、Assimp DLL、ルート直下の描画用シェーダーを揃える。
& $msbuild (Join-Path $root 'Proto1.vcxproj') /p:Configuration=Release /p:Platform=x64 /nologo /v:minimal /clp:Summary
if ($LASTEXITCODE -ne 0) { throw 'Release のビルドに失敗しました。配布物は作りません。' }

# 毎回新しい場所に作り、過去の配布物やプレイヤーの設定を上書きしない。
$dest = Join-Path $root ('x64\distribution\' + (Get-Date -Format 'yyyyMMdd-HHmmss-fff'))
$game = Join-Path $dest $title
New-Item -ItemType Directory -Path $game | Out-Null
Copy-Item -LiteralPath (Join-Path $root 'x64\Release\Proto1.exe') -Destination (Join-Path $game "$title.exe")
Copy-Item -LiteralPath (Join-Path $root 'x64\Release\assimp-vc143-mt.dll') -Destination $game
foreach ($shader in 'shaderPixel3D.cso','shaderVertex3D.cso','shaderVertex3DSkinned.cso') {
    Copy-Item -LiteralPath (Join-Path $root $shader) -Destination $game
}

# Maya の編集データ・仮音源は配らない。ゲームと同じ相対パスを保つ。
foreach ($dir in 'fonts','textures','models\maps','sounds\bgm','sounds\se\Toybox') {
    $relative = Join-Path 'assets' $dir
    $parent = Join-Path $game (Split-Path -Parent $relative)
    New-Item -ItemType Directory -Path $parent -Force | Out-Null
    Copy-Item -LiteralPath (Join-Path $root $relative) -Destination $parent -Recurse
}
Get-ChildItem -LiteralPath (Join-Path $root 'assets\models') -File |
    Where-Object { $_.Extension -in '.fbx','.obj','.mtl','.glb' } |
    Copy-Item -Destination (Join-Path $game 'assets\models')
Copy-Item -LiteralPath (Join-Path $root 'assets\models\strongest') -Destination (Join-Path $game 'assets\models') -Recurse

# DLL の配布条件は同梱のヘッダー先頭にある。
$header = Get-Content -LiteralPath (Join-Path $root 'third_party\assimp\include\assimp\Importer.hpp') -Raw -Encoding UTF8
if ($header -notmatch '(?s)^/\*(.*?)\*/') { throw 'Assimp のライセンス文が見つかりません。' }
Set-Content -LiteralPath (Join-Path $game 'LICENSE-Assimp.txt') -Value $Matches[1].Trim() -Encoding UTF8

# Git LFS の実体がない環境でポインターだけを配布するのを防ぐ。
foreach ($file in Get-ChildItem -LiteralPath $game -File -Recurse) {
    if ($file.Length -lt 1024 -and (Get-Content -LiteralPath $file.FullName -TotalCount 1) -eq 'version https://git-lfs.github.com/spec/v1') {
        throw "Git LFS の実体がありません。git lfs pull 後に再実行してください。$($file.FullName)"
    }
}

Add-Type -AssemblyName System.IO.Compression.FileSystem
$zip = Join-Path $dest "$title.zip"
[IO.Compression.ZipFile]::CreateFromDirectory($game, $zip, [IO.Compression.CompressionLevel]::Fastest, $true, [Text.Encoding]::UTF8)
Write-Host "配布用の実行ファイル：$game\$title.exe"
Write-Host "配布用 ZIP：$zip"
