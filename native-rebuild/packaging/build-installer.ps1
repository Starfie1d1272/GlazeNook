[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)][string]$StageDirectory,
    [Parameter(Mandatory=$true)][string]$OutputDirectory,
    [string]$Iscc = "$env:LOCALAPPDATA\Programs\Inno Setup 6\ISCC.exe"
)
$ErrorActionPreference = 'Stop'
$stage = (Resolve-Path -LiteralPath $StageDirectory).Path
$compiler = (Resolve-Path -LiteralPath $Iscc).Path
$native = Split-Path -Parent $PSScriptRoot
$repo = Split-Path -Parent $native
$commit = git -C $repo rev-parse HEAD
if ($LASTEXITCODE -ne 0 -or $commit -cnotmatch '^[a-f0-9]{40}$') { throw 'Cannot resolve build commit.' }
if ($env:GITHUB_SHA -and $env:GITHUB_SHA -cne $commit) { throw 'Build and workflow commits differ.' }
$app = Get-Item -LiteralPath (Join-Path $stage 'Glimm.exe')
$version = $app.VersionInfo.ProductVersion
if ($app.VersionInfo.ProductName -cne 'Glimm' -or $version -notmatch '^\d+\.\d+\.\d+(\.\d+)?$') {
    throw 'Unexpected staged product.'
}
# The stage is produced by stage-preview.ps1, not an existing installation.
# Check the exact entries to prevent accidental inclusion of personal data.
$allowed = @('Glimm.exe','LumeIconHost.exe','LumeGlass.dll','LumeGlass.NOTICE','WebView2Loader.dll',
    'WebView2-LICENSE.txt','WebView2-NOTICE.txt','ui','taskbar-runtime','LumeMinimizeHost64.exe',
    'LumeMinimizeHost32.exe','LumeMinimizeHook64.dll','LumeMinimizeHook32.dll','LumeMinimize.NOTICE.md',
    'LumeMinimize.SOURCES.md','import-lume-preferences.ps1','LICENSE','THIRD-PARTY.md','licenses',
    'WidgetUI-LICENSE.txt','WidgetUI-SOURCES.md','START-HERE.txt')
$actual = @(Get-ChildItem -LiteralPath $stage -Force | ForEach-Object Name)
if (@(Compare-Object ($allowed | Sort-Object) ($actual | Sort-Object)).Count -gt 0) {
    throw 'Installer source must be a clean Glimm preview stage.'
}
if (@(Get-ChildItem -LiteralPath $stage -Force -Recurse | Where-Object {
    $_.Attributes -band [IO.FileAttributes]::ReparsePoint
}).Count -gt 0) { throw 'Linked installer payload is not supported.' }
$build = Join-Path $repo 'build-artifacts/native-rebuild/release'
if ((Get-FileHash -LiteralPath $app.FullName).Hash -ne
    (Get-FileHash -LiteralPath (Join-Path $build 'Glimm.exe')).Hash) { throw 'Staged entry point differs from the build.' }
$out = (New-Item -ItemType Directory -Path $OutputDirectory -Force).FullName
$basename = "Glimm-Setup-x64-$($commit.Substring(0,12))"
$setup = Join-Path $out "$basename.exe"
if (Test-Path -LiteralPath $setup) { throw 'Use a clean output directory.' }
& $compiler "/DSourceDir=$stage" "/DOutputDir=$out" "/DOutputBaseFilename=$basename" "/DAppVersion=$version" "/DBuildCommit=$($commit.Substring(0,12))" (Join-Path $PSScriptRoot 'GlimmSetup.iss')
if ($LASTEXITCODE -ne 0 -or !(Test-Path -LiteralPath $setup -PathType Leaf)) { throw 'Installer compilation failed.' }
$checksum = (Get-FileHash -LiteralPath $setup -Algorithm SHA256).Hash.ToLowerInvariant()
"$checksum *$([IO.Path]::GetFileName($setup))" | Set-Content -LiteralPath (Join-Path $out 'SHA256SUMS.txt') -Encoding ascii
Write-Output "$checksum  $setup"
