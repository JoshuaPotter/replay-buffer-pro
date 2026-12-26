[CmdletBinding()]
param(
    [ValidateSet('x64')]
    [string] $Target = 'x64',
    [ValidateSet('Debug', 'RelWithDebInfo', 'Release', 'MinSizeRel')]
    [string] $Configuration = 'RelWithDebInfo'
)

$ErrorActionPreference = 'Stop'

if ( $DebugPreference -eq 'Continue' ) {
    $VerbosePreference = 'Continue'
    $InformationPreference = 'Continue'
}

if ( $env:CI -eq $null ) {
    throw "Package-Windows.ps1 requires CI environment"
}

if ( ! ( [System.Environment]::Is64BitOperatingSystem ) ) {
    throw "Packaging script requires a 64-bit system to build and run."
}

if ( $PSVersionTable.PSVersion -lt ([version]'7.2.0') ) {
    Write-Warning 'The packaging script requires PowerShell Core 7. Install or upgrade your PowerShell version: https://aka.ms/pscore6'
    exit 2
}

function Package {
    trap {
        Write-Error $_
        exit 2
    }

    $ScriptHome = $PSScriptRoot
    $ProjectRoot = Resolve-Path -Path "$PSScriptRoot/../.."
    $BuildSpecFile = "${ProjectRoot}/buildspec.json"

    $UtilityFunctions = Get-ChildItem -Path $PSScriptRoot/utils.pwsh/*.ps1 -Recurse

    foreach( $Utility in $UtilityFunctions ) {
        Write-Debug "Loading $($Utility.FullName)"
        . $Utility.FullName
    }

    $BuildSpec = Get-Content -Path ${BuildSpecFile} -Raw | ConvertFrom-Json
    $ProductName = $BuildSpec.name
    $ProductVersion = $BuildSpec.version

    $OutputName = "${ProductName}-${ProductVersion}-windows-${Target}"

    $RemoveArgs = @{
        ErrorAction = 'SilentlyContinue'
        Path = @(
            "${ProjectRoot}/release/${ProductName}-*-windows-*.zip"
            "${ProjectRoot}/release/${ProductName}-*-windows-*.exe"
        )
    }

    Remove-Item @RemoveArgs

    Log-Group "Removing debug symbols from ${ProductName}..."
    Get-ChildItem -Path "${ProjectRoot}/release/${Configuration}" -Recurse -Filter '*.pdb' |
        Remove-Item -Force
    Log-Group

    Log-Group "Archiving ${ProductName}..."
    $CompressArgs = @{
        Path = (Get-ChildItem -Path "${ProjectRoot}/release/${Configuration}" -Exclude "${OutputName}*.*")
        CompressionLevel = 'Optimal'
        DestinationPath = "${ProjectRoot}/release/${OutputName}.zip"
        Verbose = ($Env:CI -ne $null)
    }
    Compress-Archive -Force @CompressArgs
    Log-Group

    Log-Group "Building the ${ProductName} installer..."
    # Preinstalled on GitHub's Windows runners
    $InnoSetup = "${Env:ProgramFiles(x86)}/Inno Setup 6/ISCC.exe"
    $ObsVersion = [version] $BuildSpec.dependencies.'obs-studio'.version
    $InnoArgs = @(
        '/Qp'
        "/DName=${ProductName}"
        "/DDisplayName=$($BuildSpec.displayName)"
        "/DVersion=${ProductVersion}"
        "/DPublisher=$($BuildSpec.author)"
        "/DWebsite=$($BuildSpec.website)"
        "/DMinObsMajor=$($ObsVersion.Major)"
        "/DMinObsMinor=$($ObsVersion.Minor)"
        "/DSourceDir=${ProjectRoot}\release\${Configuration}\${ProductName}"
        "/DOutputDir=${ProjectRoot}\release"
        "/DOutputName=${OutputName}-setup"
        "${ProjectRoot}/cmake/windows/resources/installer.iss"
    )
    Invoke-External $InnoSetup @InnoArgs
    Log-Group
}

Package
