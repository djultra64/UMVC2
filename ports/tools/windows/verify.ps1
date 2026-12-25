# Run against an extracted distribution on a Windows host without game data.
param(
    [Parameter(Mandatory)][ValidatePattern('^\d+\.\d+\.\d+$')][string]$Version,
    [Parameter(Mandatory)][string]$Archive
)
$ErrorActionPreference = 'Stop'
$Archive = (Resolve-Path -LiteralPath $Archive).Path
$expected = ((Get-Content -LiteralPath "$Archive.sha256" -Raw) -split '\s+')[0]
if ((Get-FileHash -Algorithm SHA256 -LiteralPath $Archive).Hash -ne $expected) {
    throw 'The archive checksum failed.'
}

$testRoot = Join-Path ([System.IO.Path]::GetTempPath()) ("UMVC2 smoke " + [guid]::NewGuid())
New-Item -Path $testRoot -ItemType Directory | Out-Null
try {
    Expand-Archive -LiteralPath $Archive -DestinationPath $testRoot
    $game = Join-Path $testRoot "umvc2-windows-$Version"
    $program = Join-Path $game 'umvc2.exe'
    foreach ($name in 'umvc2.exe', 'SDL3.dll', 'libwinpthread-1.dll', 'umvc2-relay.exe', 'PLAYING.md') {
        if (!(Test-Path -LiteralPath (Join-Path $game $name) -PathType Leaf)) { throw "Missing $name" }
    }
    $metadata = (Get-Item -LiteralPath $program).VersionInfo
    if ($metadata.CompanyName -ne 'djultra64' -or $metadata.ProductVersion -ne $Version) {
        throw "Unexpected publisher or version in $program"
    }
    $checks = @(
        @{ Arguments = '--version'; ExitCode = 0; Expected = "umvc2 $Version" },
        @{ Arguments = '--prepare'; ExitCode = 3; Expected = 'wrong-input mvc2' },
        @{ Arguments = '--prepare --disc invalid.chd'; ExitCode = 2; Expected = 'wrong-input mvc2' }
    )
    Set-Content -LiteralPath (Join-Path $game 'invalid.chd') -Value 'Invalid test input' -Encoding ascii
    foreach ($case in $checks) {
        $stdout = Join-Path $testRoot 'stdout.log'
        $stderr = Join-Path $testRoot 'stderr.log'
        $p = Start-Process -FilePath $program -WorkingDirectory $game -ArgumentList $case.Arguments `
             -RedirectStandardOutput $stdout -RedirectStandardError $stderr -PassThru -Wait
        $result = (Get-Content -LiteralPath $stdout, $stderr) -join "`n"
        if (($p.ExitCode -ne $case.ExitCode) -or !$result.Contains($case.Expected)) {
            throw "Unexpected response for $($case.Arguments), exit $($p.ExitCode) $result"
        }
        Write-Output "Passed $($case.Arguments) (exit $($p.ExitCode))"
    }
} finally {
    Remove-Item -LiteralPath $testRoot -Recurse -Force
}
