#Requires -Version 7.0
param([string]$Executable, [string]$Generator, [string]$Architectures, [string]$Example)

$ErrorActionPreference = 'Stop'
if (!$Executable -or $Generator -ne 'msvc' -or !$Architectures -or $args.Count) {
    throw 'Usage: test.bat <executable> msvc <architectures> [example]. TEST_JOBS limits parallel examples. TEST_QUICK=1 selects Debug only.'
}

$tool = (Resolve-Path -LiteralPath $Executable).Path
$archs = $Architectures -split ' +'
foreach ($arch in $archs) {
    if ($arch -cnotin 'host', 'x86', 'x64') { throw "Unknown architecture: $arch" }
}
$configs = 'Debug', 'Release'
if ($env:TEST_QUICK -eq '1') {
    $configs = @('Debug')
} elseif ($env:TEST_QUICK -and $env:TEST_QUICK -ne '0') {
    throw 'TEST_QUICK must be 0 or 1'
}

$limit = [Math]::Min(4, [Environment]::ProcessorCount)
if ($env:TEST_JOBS) {
    if ($env:TEST_JOBS -notmatch '^[1-9][0-9]*$' -or ![int]::TryParse($env:TEST_JOBS, [ref]$limit)) {
        throw 'TEST_JOBS must be a positive integer'
    }
}

$cases = Import-Csv -LiteralPath "$PSScriptRoot/examples.tsv" -Delimiter "`t" |
    Where-Object { $_.Windows -ne '-' -and (!$Example -or $_.Example -eq $Example) }
if (!$cases) { throw "Unknown example: $Example" }

Set-Location -LiteralPath (Join-Path $PSScriptRoot '..')
$results = $cases | ForEach-Object -ThrottleLimit $limit -Parallel {
    $ErrorActionPreference = 'Stop'
    $name = $_.Example
    $targets = $_.Windows -split ' '
    $dir = Join-Path 'examples' $name
    $archs = $using:archs
    $configs = $using:configs
    $tool = $using:tool

    function Clear-Outputs {
        foreach ($output in 'bin', 'build', 'tmp') {
            $path = Join-Path $dir $output
            if (Test-Path -LiteralPath $path) { Remove-Item -LiteralPath $path -Recurse -Force }
        }
    }

    try {
        if (!(Test-Path -LiteralPath $dir -PathType Container)) { throw "Example directory not found: $dir" }
        Clear-Outputs
        $log = & $tool -p $dir -g C -a ($archs -join ' ') -c ($configs -join ' ') -t 'all test' -O 0 2>&1
        if ($LASTEXITCODE -ne 0) { throw "build.exe exited with code $LASTEXITCODE" }
        foreach ($arch in $archs) {
            foreach ($config in $configs) {
                foreach ($target in $targets) {
                    $path = "$dir/bin/$arch-$config/$target"
                    if (!(Test-Path -LiteralPath $path -PathType Leaf)) { throw "Target not found: $path" }
                }
            }
        }
        Clear-Outputs
        Write-Host "$name MSVC PASS"
        return $true
    } catch {
        Write-Host "$name MSVC FAIL`n$_`n$($log -join [Environment]::NewLine)"
        return $false
    }
}
if ($results -contains $false) { exit 1 }
