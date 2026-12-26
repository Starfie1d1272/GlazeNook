[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)][string]$StageDirectory,
    [Parameter(Mandatory=$true)][string]$SetupDirectory
)
$ErrorActionPreference = 'Stop'
# This fixture installs and uninstalls the real artifact. Only run on an empty
# ephemeral Windows CI user profile; never use the user's desktop account.
if ($env:GITHUB_ACTIONS -ne 'true' -or !$env:RUNNER_TEMP) {
    throw 'Installer smoke test requires an ephemeral GitHub Actions runner.'
}
$productKey = 'HKCU:\Software\GlazeNook'
$runKey = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Run'
$oldNotifyKey = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Notifications\Settings\Starfie1d.GlazeNook'
$newIdentityKey = 'HKCU:\Software\Classes\AppUserModelId\Starfie1d.Glimm'
if ((Test-Path $oldNotifyKey) -or (Test-Path $newIdentityKey)) { throw 'Existing notification identity: refusing fixture.' }
if (Test-Path $productKey) { throw 'Existing Glimm profile: refusing fixture.' }
if ((Get-ItemProperty -LiteralPath $runKey -Name GlazeNook -ErrorAction SilentlyContinue).GlazeNook) {
    throw 'Existing Glimm startup entry: refusing fixture.'
}
$root = Join-Path $env:RUNNER_TEMP "glimm-install-$([guid]::NewGuid())"
$program = Join-Path $root 'Program'
$profile = Join-Path $root 'Profile'
New-Item -ItemType Directory -Path $profile -Force | Out-Null
New-Item -Path $productKey -Force | Out-Null
New-ItemProperty -Path $productKey -Name DataDirectory -Value $profile -PropertyType String | Out-Null
$sentinel = Join-Path $profile 'ui-preferences.json'
Set-Content -LiteralPath $sentinel -Value '{"fixture":"preserve me"}' -Encoding UTF8
$originalHash = (Get-FileHash -LiteralPath $sentinel).Hash
$setups = @(Get-ChildItem $SetupDirectory -Filter '*.exe')
if ($setups.Count -ne 1) { throw 'Expected one setup executable.' }
$setup = $setups[0].FullName
function Invoke-Setup {
    $log = Join-Path $root 'install.log'
    $args = '/VERYSILENT /SUPPRESSMSGBOXES /NORESTART /DIR="' + $program + '" /LOG="' + $log + '"'
    $p = Start-Process -FilePath $setup -ArgumentList $args -PassThru -Wait
    if ($p.ExitCode -ne 0) {
        Get-Content -LiteralPath $log -Tail 40 -ErrorAction SilentlyContinue | Write-Output
        throw "Setup exited $($p.ExitCode)."
    }
}
function Assert-Payload {
    foreach ($asset in Get-ChildItem -LiteralPath $StageDirectory -File -Recurse) {
        $relative = $asset.FullName.Substring($StageDirectory.TrimEnd('\').Length + 1)
        $installed = Join-Path $program $relative
        if (!(Test-Path -LiteralPath $installed -PathType Leaf) -or
            (Get-FileHash -LiteralPath $installed).Hash -ne (Get-FileHash -LiteralPath $asset.FullName).Hash) {
            throw "Installed asset differs: $relative"
        }
    }
}
try {
    New-Item -Path $oldNotifyKey -Force | Out-Null
    New-ItemProperty -Path $oldNotifyKey -Name PeriodicNotificationCount -Value 2 -PropertyType DWord | Out-Null
    Invoke-Setup
    if ((Test-Path $oldNotifyKey) -or (Get-ItemProperty -LiteralPath $newIdentityKey).DisplayName -ne 'Glimm') {
        throw 'Legacy notification bookkeeping was not replaced with Glimm identity.'
    }
    Assert-Payload
    if ((Get-ItemProperty -LiteralPath $productKey).DataDirectory -ne $profile) {
        throw 'Existing profile path was not preserved.'
    }
    if (Get-ItemProperty -LiteralPath $runKey -Name GlazeNook -ErrorAction SilentlyContinue) {
        throw 'Installer enabled startup without consent.'
    }
    $exe = Join-Path $program 'Glimm.exe'
    $marker = Join-Path $program 'user-owned.txt'
    Set-Content -LiteralPath $marker -Value 'must survive upgrade and uninstall'
    New-ItemProperty -Path $runKey -Name GlazeNook -Value ('"' + $exe + '" --tray-only') -PropertyType String -Force | Out-Null
    New-Item -Path $oldNotifyKey -Force | Out-Null
    New-ItemProperty -Path $oldNotifyKey -Name Enabled -Value 0 -PropertyType DWord | Out-Null
    # Installed directory and registered startup persist through upgrade.
    Invoke-Setup
    if ((Get-ItemProperty -LiteralPath $oldNotifyKey).Enabled -ne 0) { throw 'Personal notification setting removed.' }
    Assert-Payload
    if (!(Test-Path -LiteralPath $marker) -or (Get-FileHash -LiteralPath $sentinel).Hash -ne $originalHash) {
        throw 'Upgrade altered user files.'
    }
    if ((Get-ItemProperty -LiteralPath $runKey -Name GlazeNook).GlazeNook -ne ('"' + $exe + '" --tray-only')) {
        throw 'Upgrade altered an existing startup choice.'
    }
    $uninstallers = @(Get-ChildItem -LiteralPath $program -Filter 'unins*.exe')
    if ($uninstallers.Count -ne 1) { throw 'Setup did not maintain one uninstall registration.' }
    $uninstall = $uninstallers[0].FullName
    # An unresolved native recovery journal must block uninstall, without
    # starting Explorer or altering the journal. Then remove this fixture
    # record to permit the ordinary uninstall path.
    $journal = Join-Path $profile 'taskbar-state.json'
    Set-Content -LiteralPath $journal -Value '{"version":2,"enabled":true,"transparentTaskbar":false,"autoHideTaskbar":true,"hideBehavior":"fully-hidden","hiddenTaskbars":[],"ownsAutoHide":true,"originalAutoHide":false,"ownsCore":false,"appearances":[]}' -Encoding ascii
    $blocked = Start-Process -FilePath $exe -ArgumentList '--prepare-uninstall' -PassThru -Wait
    if ($blocked.ExitCode -ne 4 -or !(Test-Path -LiteralPath $exe) -or !(Get-ItemProperty -LiteralPath $runKey -Name GlazeNook)) {
        throw 'Pending shell recovery did not block uninstall preparation.'
    }
    Remove-Item -LiteralPath $journal
    $p = Start-Process -FilePath $uninstall -ArgumentList '/VERYSILENT /SUPPRESSMSGBOXES /NORESTART' -PassThru -Wait
    if ($p.ExitCode -ne 0 -or (Test-Path -LiteralPath $exe)) { throw "Uninstall failed: $($p.ExitCode)" }
    if (Get-ItemProperty -LiteralPath $runKey -Name GlazeNook -ErrorAction SilentlyContinue) {
        throw 'Owned startup entry survived uninstall.'
    }
    if (!(Test-Path -LiteralPath $marker) -or (Get-FileHash -LiteralPath $sentinel).Hash -ne $originalHash) {
        throw 'Uninstall removed/altered personal data.'
    }
    if ((Get-ItemProperty -LiteralPath $productKey).DataDirectory -ne $profile) {
        throw 'Uninstall lost the registered profile path.'
    }
    Write-Output 'PASS: actual setup, complete payload, upgrade, recovery guard, native startup cleanup and data preservation.'
} finally {
    Remove-Item -LiteralPath $oldNotifyKey,$newIdentityKey -Force -Recurse -ErrorAction SilentlyContinue
    Remove-ItemProperty -LiteralPath $runKey -Name GlazeNook -ErrorAction SilentlyContinue
    Remove-Item -LiteralPath $productKey -Force -Recurse -ErrorAction SilentlyContinue
    Remove-Item -LiteralPath $root -Force -Recurse -ErrorAction SilentlyContinue
}
