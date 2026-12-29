# Build the offline Windows kit from this checkout, including the current Keil HEX.
param([string]$OutputDir = (Join-Path $PSScriptRoot '..\..\..\Deliverables'))

$ErrorActionPreference = 'Stop'
$tools = Split-Path -Parent $PSScriptRoot
$project = Split-Path -Parent $tools
$root = Split-Path -Parent $project
$csc = Join-Path $env:WINDIR 'Microsoft.NET\Framework\v4.0.30319\csc.exe'
$ui = Join-Path $tools 'CarrotTD_UI.bin'
$bgm = Join-Path $tools 'CarrotTD_BGM.bin'
$art = Join-Path $root 'CarrotTD_Android\app\src\main\res\drawable-nodpi\carrot_hp10.png'
$hex = Join-Path $project 'Project\RVMDK\Objects\CarrotTD_F103VE.hex'
foreach ($f in @($csc, $ui, $bgm, $art, $hex)) {
    if (-not (Test-Path -LiteralPath $f -PathType Leaf)) { throw "File not found: $f" }
}

$stage = Join-Path ([IO.Path]::GetTempPath()) ('CarrotTD-' + [Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $stage | Out-Null
$exe = Join-Path $stage 'CarrotTD_W25Q64.exe'
& $csc /nologo /target:winexe /platform:anycpu /codepage:65001 /utf8output /optimize+ /warnaserror+ /r:System.Windows.Forms.dll /r:System.Drawing.dll /r:System.Management.dll "/out:$exe" "/resource:$ui,UI" "/resource:$bgm,BGM" "/resource:$art,Carrot" (Join-Path $PSScriptRoot 'Uploader.cs') (Join-Path $PSScriptRoot 'Window.cs')
if ($LASTEXITCODE -ne 0) { throw 'C# build failed' }

$readme = Join-Path $stage 'ReadMe.txt'
$notes = Get-Content -LiteralPath (Join-Path $PSScriptRoot 'ReadMe.txt') -Encoding UTF8
[IO.File]::WriteAllLines($readme, [string[]]$notes, [Text.UTF8Encoding]::new($true))
New-Item -ItemType Directory -Path $OutputDir -Force | Out-Null
$zip = Join-Path $OutputDir 'CarrotTD_Windows.zip'
Compress-Archive -LiteralPath @($hex, $exe, $readme) -DestinationPath $zip -Force
$standalone = Join-Path $OutputDir 'CarrotTD_W25Q64.exe'
Copy-Item -LiteralPath $exe -Destination $standalone -Force
Get-Item -LiteralPath $zip, $standalone
