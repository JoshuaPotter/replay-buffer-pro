# Installs, updates and removes the packaged plugin with the real installer, and checks what is on
# disk after each step. It changes the machine it runs on, so it only runs in CI.
$ErrorActionPreference = 'Stop'

if ( $env:CI -eq $null ) {
    throw 'Test-WindowsInstaller.ps1 requires CI environment'
}

$ProjectRoot = Resolve-Path -Path "$PSScriptRoot/../.."
$Name = (Get-Content -Path "${ProjectRoot}/buildspec.json" -Raw | ConvertFrom-Json).name
$Setup = (Get-ChildItem -Path "${ProjectRoot}/release/${Name}-*-windows-x64-setup.exe").FullName

$PluginDir = "${Env:ProgramData}\obs-studio\plugins\${Name}"
$Dll = "${PluginDir}\bin\64bit\${Name}.dll"
$Locale = "${PluginDir}\data\locale\en-US.ini"
$StaleFile = "${PluginDir}\data\locale\stale.ini"
$LegacyDll = "${Env:ProgramFiles}\obs-studio\obs-plugins\64bit\${Name}.dll"
$OtherDll = "${Env:ProgramFiles}\obs-studio\obs-plugins\64bit\other-plugin.dll"
$Settings = "${Env:AppData}\obs-studio\plugin_config\${Name}\properties.json"
$UninstallKey = "HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\${Name}_is1"

function Invoke-Silently([string] $Program) {
    $Log = New-TemporaryFile
    $Process = Start-Process -FilePath $Program -PassThru -ArgumentList '/VERYSILENT', '/SUPPRESSMSGBOXES', '/NORESTART', "/LOG=${Log}"
    if ( ! $Process.WaitForExit(120000) ) {
        $Process.Kill($true)
        Get-Content $Log
        throw "${Program} did not finish"
    }
    Get-Content $Log | Write-Host
    return $Process.ExitCode
}

function Assert([bool] $Condition, [string] $What) {
    if ( ! $Condition ) { throw "FAILED: ${What}" }
    Write-Host "ok: ${What}"
}

function Get-Uninstaller {
    return (Get-ItemProperty $UninstallKey).UninstallString.Trim('"')
}

# What an update has to clean up: a copy from the .zip, and the 1.4.0 DLL inside the OBS folder
foreach ( $File in $StaleFile, $Dll, $LegacyDll, $OtherDll, $Settings ) {
    New-Item -Path $File -ItemType File -Value 'old' -Force | Out-Null
}

$ObsMutex = [System.Threading.Mutex]::new($false, 'OBSStudioCore')
Assert ((Invoke-Silently $Setup) -ne 0) 'install stops while OBS is open'
Assert ((Get-Content $Dll) -eq 'old') 'and changes nothing'
$ObsMutex.Dispose()

Assert ((Invoke-Silently $Setup) -eq 0) 'install succeeds'
Assert ((Get-Item $Dll).Length -gt 10KB) 'plugin DLL replaced'
Assert (Test-Path $Locale) 'locale installed'
Assert (! (Test-Path $StaleFile)) 'old plugin files removed'
Assert (! (Test-Path $LegacyDll)) '1.4.0 DLL removed'
Assert (Test-Path $OtherDll) 'other plugins untouched'
Assert (! (Get-ChildItem $PluginDir -Recurse -Filter '*.pdb')) 'no debug symbols installed'

Assert ((Invoke-Silently $Setup) -eq 0) 'installing over itself succeeds'
Assert (Test-Path $Dll) 'plugin DLL still there'
Assert (Test-Path $Settings) 'settings kept'

$Uninstaller = Get-Uninstaller
$ObsMutex = [System.Threading.Mutex]::new($false, 'OBSStudioCore')
Assert ((Invoke-Silently $Uninstaller) -ne 0) 'uninstall stops while OBS is open'
Assert (Test-Path $Dll) 'and changes nothing'
$ObsMutex.Dispose()

Assert ((Invoke-Silently $Uninstaller) -eq 0) 'uninstall succeeds'
# The uninstaller finishes deleting itself just after it exits
for ( $i = 0; $i -lt 20 -and (Test-Path (Split-Path $Uninstaller)); $i++ ) { Start-Sleep -Milliseconds 500 }
Assert (! (Test-Path $PluginDir)) 'plugin folder removed'
Assert (! (Test-Path (Split-Path $Uninstaller))) 'uninstaller removed'
Assert (! (Test-Path $UninstallKey)) 'no longer in Installed apps'
Assert (Test-Path $OtherDll) 'other plugins still untouched'
Assert (Test-Path $Settings) 'settings kept after uninstall'

Remove-Item $OtherDll, $Settings
