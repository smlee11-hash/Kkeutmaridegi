param([ValidateSet('Debug','Release')][string]$Configuration='Release')
$ErrorActionPreference='Stop'
$projectRoot=Split-Path $PSScriptRoot -Parent
$executable=Join-Path $projectRoot "bin\$Configuration\prototype.exe"
if (-not (Test-Path -LiteralPath $executable)) { throw 'Build prototype.sln first (x64).' }
# This unique fixture keeps the real words and records untouched.
$testRoot=Join-Path $env:TEMP ('wordchain_sfml_ui_'+[guid]::NewGuid().ToString('N'))
$data=Join-Path $testRoot 'data'
$captures=Join-Path $testRoot 'captures'
New-Item -ItemType Directory -Path $data,$captures -Force | Out-Null
$words=([string][char]0xC0AC+[char]0xACFC),([string][char]0xACFC+[char]0xC790),([string][char]0xC790+[char]0xB3D9+[char]0xCC28),([string][char]0xCC28+[char]0xD45C)
[IO.File]::WriteAllLines((Join-Path $data 'words.txt'),$words,[Text.UTF8Encoding]::new($false))
$arguments=@('--data-dir',('"'+$data+'"'),'--capture-dir',('"'+$captures+'"'),'--ui-test')
$process=Start-Process -FilePath $executable -ArgumentList $arguments -WindowStyle Hidden -PassThru
if (-not $process.WaitForExit(30000)) { throw "UI test timed out; inspect its window (PID $($process.Id)). Artifacts: $testRoot" }
$process.Refresh()
if ($process.ExitCode -ne 0) { throw "UI test failed: $($process.ExitCode). Artifacts: $testRoot" }
Get-Content -LiteralPath (Join-Path $captures 'ui_test_results.txt')
Write-Output "Screenshots and isolated records: $testRoot"