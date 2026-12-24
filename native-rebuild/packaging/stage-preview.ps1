param(
    [Parameter(Mandatory = $true)][string]$OutputDirectory,
    [switch]$Archive
)
$ErrorActionPreference = 'Stop'
$native = Split-Path -Parent $PSScriptRoot
$repo = Split-Path -Parent $native
$build = Join-Path $repo 'build-artifacts/native-rebuild/release'
$commit = git -C $repo rev-parse HEAD
if ($LASTEXITCODE -ne 0 -or $commit -cnotmatch '^[a-f0-9]{40}$') { throw 'Cannot resolve build commit.' }
if ($env:GITHUB_SHA -and $env:GITHUB_SHA -cne $commit) { throw 'Build and workflow commits differ.' }

$stage = Join-Path $OutputDirectory 'Glimm'
$zip = Join-Path $OutputDirectory "Glimm-Windows-x64-$($commit.Substring(0,12)).zip"
if ((Test-Path -LiteralPath $stage) -or (Test-Path -LiteralPath $zip)) { throw 'Use a clean output directory.' }
New-Item -ItemType Directory -Path $stage -Force | Out-Null
foreach ($product in @('Glimm.exe','LumeIconHost.exe','LumeGlass.dll','LumeGlass.NOTICE',
    'WebView2Loader.dll','WebView2-LICENSE.txt','WebView2-NOTICE.txt','ui','taskbar-runtime',
    'LumeMinimizeHost64.exe','LumeMinimizeHost32.exe','LumeMinimizeHook64.dll','LumeMinimizeHook32.dll',
    'LumeMinimize.NOTICE.md','LumeMinimize.SOURCES.md')) {
    Copy-Item -LiteralPath (Join-Path $build $product) -Destination $stage -Recurse
}
if (!(Test-Path -LiteralPath (Join-Path $stage 'ui/assets/glimm.svg') -PathType Leaf)) {
    throw 'Missing Glimm icon in preview.'
}
foreach ($font in @('GeosansLight.ttf','Ruthligos.ttf','Anurati.otf',
    'Futurist Fixed-width.ttf','Quicksand.otf','Allura.otf')) {
    if (!(Test-Path -LiteralPath (Join-Path $stage "ui/assets/fonts/$font") -PathType Leaf)) {
        throw "Missing clock font in preview: $font"
    }
}
foreach ($asset in @('glazenook.svg','notifications/off-work-squidward.png','notifications/off-work-squidward.wav')) {
    if (Test-Path -LiteralPath (Join-Path $stage "ui/assets/$asset")) {
        throw "Unexpected asset in preview: $asset"
    }
}
$importer = Join-Path $PSScriptRoot 'import-lume-preferences.ps1'
$tokens = $null; $parseErrors = $null
$null = [System.Management.Automation.Language.Parser]::ParseFile($importer,[ref]$tokens,[ref]$parseErrors)
if ($parseErrors.Count) { throw ($parseErrors -join [Environment]::NewLine) }
Copy-Item -LiteralPath $importer -Destination $stage
foreach ($file in @('LICENSE','THIRD-PARTY.md')) {
    Copy-Item -LiteralPath (Join-Path $repo $file) -Destination $stage
}
Copy-Item -LiteralPath (Join-Path $native 'licenses') -Destination $stage -Recurse
Copy-Item -LiteralPath (Join-Path $native 'platform/windows/widget_ui/LICENSE') -Destination (Join-Path $stage 'WidgetUI-LICENSE.txt')
Copy-Item -LiteralPath (Join-Path $native 'platform/windows/widget_ui/SOURCES.md') -Destination (Join-Path $stage 'WidgetUI-SOURCES.md')

@"
Glimm | Windows x64 preview
Source: https://github.com/Starfie1d1272/Glimm/tree/$commit
Feedback: https://github.com/Starfie1d1272/Glimm/issues/new

Extract the whole Glimm folder into a new location, then run Glimm.exe.
Upgrading from GlazeNook? Exit it from the tray first. Glimm uses your
existing settings. Point any shortcuts at Glimm.exe and keep your data folder.
Requires Windows 11 x64 and Microsoft Edge WebView2 Runtime:
https://developer.microsoft.com/microsoft-edge/webview2/#download

Exit Lume from its tray menu before starting Glimm. Exit Glimm
from its tray menu before starting Lume again or deleting the test folder.
The two apps use separate data. To import selected preferences once, exit both
apps and run import-lume-preferences.ps1 with -SourceDirectory <Lume data folder>.
This skips existing Glimm preference files.
When trying a newer folder, the app keeps using its registered data directory.
Keep the old data directory; do not delete it along with an older build.
This preview supports local image wallpaper, Windows system media controls,
and Dock Genie animations. Sign-in, app updates, automatic startup, and video
wallpaper are not included.
"@ | Set-Content -LiteralPath (Join-Path $stage 'START-HERE.txt') -Encoding utf8

if (!$Archive) { return }
Compress-Archive -LiteralPath $stage -DestinationPath $zip
$checksum = (Get-FileHash -LiteralPath $zip -Algorithm SHA256).Hash.ToLowerInvariant()
"$checksum *$([IO.Path]::GetFileName($zip))" | Set-Content -LiteralPath (Join-Path $OutputDirectory 'SHA256SUMS.txt') -Encoding ascii
Write-Output "$checksum  $zip"
