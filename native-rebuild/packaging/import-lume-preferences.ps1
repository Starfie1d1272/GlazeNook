# Optional, one-time import for an existing Lume profile on the same PC.
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$SourceDirectory,
    [string]$TargetDirectory
)
$ErrorActionPreference = 'Stop'
if (Get-Process -Name Lume,LumeShell,GlazeNook,Glimm -ErrorAction SilentlyContinue) {
    throw 'Exit Lume and all Glimm previews from the tray before importing.'
}
if (!$TargetDirectory) {
    $TargetDirectory = (Get-ItemProperty -LiteralPath 'HKCU:\Software\GlazeNook' -Name DataDirectory -ErrorAction SilentlyContinue).DataDirectory
    if (!$TargetDirectory) { $TargetDirectory = Join-Path $env:LOCALAPPDATA 'GlazeNook' }
}
function SafeDirectory([string]$Path) {
    $item = Get-Item -LiteralPath $Path
    if (!$item.PSIsContainer -or $item.PSProvider.Name -ne 'FileSystem') { throw "Not a directory: $Path" }
    for ($parent = $item; $parent; $parent = $parent.Parent) {
        if ($parent.Attributes -band [IO.FileAttributes]::ReparsePoint) { throw "Linked directory: $($parent.FullName)" }
    }
    $item.FullName.TrimEnd('\')
}
$source = SafeDirectory $SourceDirectory
$target = SafeDirectory $TargetDirectory
if ($source -ieq $target -or $source.StartsWith("$target\",[StringComparison]::OrdinalIgnoreCase) -or $target.StartsWith("$source\",[StringComparison]::OrdinalIgnoreCase)) {
    throw 'Source and target must be separate directories.'
}
# This is a migration into a Glimm profile, not a general-purpose file copy.
$registered = (Get-ItemProperty -LiteralPath 'HKCU:\Software\GlazeNook' -Name DataDirectory -ErrorAction SilentlyContinue).DataDirectory
$fallback = Join-Path $env:LOCALAPPDATA 'GlazeNook'
if (($registered -and $target -ine $registered.TrimEnd('\')) -or (!$registered -and $target -ine $fallback)) {
    throw 'Start and exit Glimm once. Use its recorded data directory.'
}
function ReadObject([string]$Name) {
    $path = Join-Path $source $Name
    $item = Get-Item -LiteralPath $path
    if ($item.PSIsContainer -or ($item.Attributes -band [IO.FileAttributes]::ReparsePoint) -or $item.Length -gt 4194304) { throw "Invalid preference file: $Name" }
    $value = Get-Content -LiteralPath $path -Raw -Encoding UTF8 | ConvertFrom-Json
    if ($value -isnot [PSCustomObject] -or (!$value.version -and !$value.schemaVersion)) { throw "Unrecognized preferences: $Name" }
    $value
}
function TestCleanPath([string]$Path) {
    if (!$Path -or $Path.StartsWith('collection:')) { return }
    if (![IO.Path]::IsPathRooted($Path) -or $Path.StartsWith('\\')) { throw "Unsupported shortcut path: $Path" }
    $full = [IO.Path]::GetFullPath($Path)
    $legacy = Join-Path $env:LOCALAPPDATA 'Lume'
    if ($full.StartsWith("$source\",[StringComparison]::OrdinalIgnoreCase) -or $full.StartsWith("$legacy\",[StringComparison]::OrdinalIgnoreCase) -or
        $full -match '(?i)\\(LumeShell|LumeLauncher|Lume|GlazeNook|Glimm)\.exe$') { throw "Old application path: $Path" }
    if (!(Test-Path -LiteralPath $full)) { throw "Missing shortcut target: $Path" }
}
$files = @('ui-preferences','calendar-preferences','performance-preferences','weather-preferences','weather-display','music-widget',
    'spectrum-preferences','dynamic-island-preferences','dynamic-island-preferences-display','dock-preferences','organizer-preferences',
    'desktop-icons-preferences','taskbar-state')
foreach ($name in $files) {
    $name += '.json'
    $destination = Join-Path $target $name
    if (!(Test-Path -LiteralPath (Join-Path $source $name))) { continue }
    if (Test-Path -LiteralPath $destination) { Write-Output "Skipped existing $name"; continue }
    try {
        $value = ReadObject $name
        if ($name -eq 'dock-preferences.json') {
            if ($value.version -ne 1) { throw 'Unknown Dock schema.' }
            foreach ($path in @($value.pinned)+@($value.added)+@($value.order)+@($value.removed)) { TestCleanPath $path }
            foreach ($collection in $value.collections) { foreach ($path in $collection.paths) { TestCleanPath $path } }
        }
        if ($name -eq 'organizer-preferences.json') {
            if ($value.version -ne 2) { throw 'Unknown organizer schema.' }
            foreach ($collection in $value.collections) {
                foreach ($item in $collection.items) { TestCleanPath $item.path }
                foreach ($path in $collection.dismissed) { TestCleanPath $path }
            }
            foreach ($path in $value.newEntries.ignored) { TestCleanPath $path }
        }
        if ($name -eq 'desktop-icons-preferences.json') {
            if ($value.version -ne 1) { throw 'Unknown desktop icons schema.' }
            $value.manuallyHidden = $false
        }
        if ($name -eq 'taskbar-state.json') {
            if ($value.version -ne 2 -or $value.ownsAutoHide -or $value.ownsCore -or @($value.appearances).Count -or @($value.hiddenTaskbars).Count) {
                throw 'Unsupported or active taskbar recovery journal. Exit Lume normally first.'
            }
            if ($value.enabled -isnot [bool] -or $value.transparentTaskbar -isnot [bool] -or $value.autoHideTaskbar -isnot [bool] -or $value.hideBehavior -cnotin @('auto-hide','fully-hidden')) { throw 'Invalid taskbar preferences.' }
            $value = [ordered]@{version=2;enabled=$value.enabled;transparentTaskbar=$value.transparentTaskbar;autoHideTaskbar=$value.autoHideTaskbar;
                hideBehavior=$value.hideBehavior;hiddenTaskbars=@();ownsAutoHide=$false;originalAutoHide=$false;ownsCore=$false;appearances=@()}
        }
        $bytes = [Text.UTF8Encoding]::new($false).GetBytes((ConvertTo-Json -InputObject $value -Depth 32 -Compress))
        # CreateNew makes the operation no-overwrite even if another process
        # creates the target after the earlier existence check.
        $stream = [IO.File]::Open($destination,[IO.FileMode]::CreateNew,[IO.FileAccess]::Write,[IO.FileShare]::None)
        try { $stream.Write($bytes,0,$bytes.Length) } finally { $stream.Dispose() }
        Write-Output "Imported $name"
    } catch { Write-Warning "$name : $_" }
}
