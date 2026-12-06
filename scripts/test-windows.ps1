param([string]$Arch, [string]$Config, [string]$Example)

$ErrorActionPreference = 'Stop'
if (!$Arch -or !$Config -or $args.Count) {
    throw 'Usage: test.bat <arch> <config> [example]. TEST_JOBS limits parallel examples. TEST_QUICK=1 selects host Debug.'
}

$limit = [Math]::Min(4, [Environment]::ProcessorCount)
if ($env:TEST_JOBS) {
    if ($env:TEST_JOBS -notmatch '^[1-9][0-9]*$' -or ![int]::TryParse($env:TEST_JOBS, [ref]$limit)) {
        throw 'TEST_JOBS must be a positive integer'
    }
}
$archs = 'host', 'x64', 'x86'
$configs = 'Debug', 'Release'
if ($env:TEST_QUICK -eq '1') {
    $archs = @('host')
    $configs = @('Debug')
} elseif ($env:TEST_QUICK -and $env:TEST_QUICK -ne '0') {
    throw 'TEST_QUICK must be 0 or 1'
}

# Start the external dependency builds first so they overlap the smaller cases.
$cases = [ordered]@{
    '12_extern' = 'lib/cbase.lib'
    '13_zip' = '../../tmp/dl/cbase-cef9bd84547f055b91d7dd80ad9b6a769e6c99a8.zip', 'ext/cbase/cbase.lib', 'bin/exe.exe'
    '14_tar_gz' = '../../tmp/dl/cbase-cef9bd84547f055b91d7dd80ad9b6a769e6c99a8.tar.gz', 'libs/cbase.lib', 'bin/exe.exe'
    '00_exe' = 'bin/00_exe.exe'
    '01_lib' = 'lib/01_lib.lib'
    '02_test' = 'test/02_test.exe'
    '03_lib_test' = 'lib/03_lib_test.lib', 'test/03_lib_test.exe'
    '04_drv_test' = 'test/04_drv_test.exe'
    '05_drv_exe' = 'bin/05_drv_exe.exe'
    '06_lib_drv_test' = 'lib/06_lib_drv_test.lib', 'test/06_lib_drv_test.exe'
    '07_multi' = 'bin/a.exe', 'bin/b.exe'
    '08_rdepends_lib' = 'lib/base.lib', 'lib/lib1.lib', 'lib/lib2.lib', 'bin/exe.exe'
    '09_rdepends_drv' = 'lib/base.lib', 'bin/exe.exe'
    '10_exe_dep_lib_drv' = 'lib/lib.lib', 'bin/exe.exe'
    '11_exe_drv_lib' = 'bin/exe.exe'
    '15_platform' = 'bin/15_platform.exe'
    '16_example' = 'bin/16_example_example.exe'
#   '17_hello' = 'ext/hello/bin/hello.exe'
#   '18_hello_deps' = 'ext/hello/bin/hello'
    '20_local_extern' = 'lib/base.lib', 'bin/20_local_extern.exe'
}

Set-Location -LiteralPath (Join-Path $PSScriptRoot '..')
$tool = Join-Path (Get-Location) "bin/$Arch-$Config/bin/build.exe"
if ($Example -and !$cases.Contains($Example)) { throw "Unknown example: $Example" }
if (!(Test-Path -LiteralPath $tool -PathType Leaf)) { throw "Build executable not found: $tool" }

function Clear-Outputs($dir) {
    foreach ($name in 'bin', 'build', 'tmp') {
        $path = Join-Path $dir $name
        if (Test-Path -LiteralPath $path) { Remove-Item -LiteralPath $path -Recurse -Force }
    }
}

if ($Example) {
    $dir = Join-Path 'examples' $Example
    if (!(Test-Path -LiteralPath $dir -PathType Container)) { throw "Example directory not found: $dir" }
    Clear-Outputs $dir
    $null = New-Item -Path "$dir/tmp" -ItemType Directory
    $log = "$dir/tmp/out.txt"
    try {
        & {
            # Windows PowerShell represents redirected native stderr as error records.
            $ErrorActionPreference = 'Continue'
            & $tool -p $dir -g C -a ($archs -join ' ') -c ($configs -join ' ') -t 'all test' -O 0 > $log 2>&1
            if ($LASTEXITCODE -ne 0) { throw "build.exe exited with code $LASTEXITCODE" }
        }
        foreach ($a in $archs) {
            foreach ($c in $configs) {
                foreach ($target in $cases[$Example]) {
                    $path = "$dir/bin/$a-$c/$target"
                    if (!(Test-Path -LiteralPath $path -PathType Leaf)) { throw "Target not found: $path" }
                }
            }
        }
    } catch {
        Write-Output "$Example CMake FAIL"
        if (Test-Path -LiteralPath $log) { Get-Content -LiteralPath $log }
        throw
    }
    Clear-Outputs $dir
    Write-Output "$Example CMake PASS"
    return
}

$pending = [System.Collections.Queue]::new()
foreach ($name in $cases.Keys) { $pending.Enqueue($name) }
$running = @()
$result = 0
try {
    while ($pending.Count -or $running.Count) {
        while ($pending.Count -and $running.Count -lt $limit) {
            $name = $pending.Dequeue()
            $running += Start-Job -ArgumentList $PSCommandPath, $Arch, $Config, $name -ScriptBlock {
                param($script, $arch, $config, $example)
                & $script $arch $config $example
            }
        }
        $done = Wait-Job -Job $running -Any
        if ($done.State -ne 'Completed') { $result = 1 }
        Receive-Job -Job $done -ErrorAction Continue
        Remove-Job -Job $done
        $running = @($running | Where-Object Id -ne $done.Id)
    }
} finally {
    if ($running.Count) { Remove-Job -Job $running -Force }
}
exit $result
