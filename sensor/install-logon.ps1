# Run once as administrator after building. The task executes only the installed helper.
param([Parameter(Mandatory=$true)][string]$ExpectedHash)
$ErrorActionPreference='Stop'
$account=[Security.Principal.WindowsIdentity]::GetCurrent().Name
$name='ResourceMonitor Local Ryzen Temperature'
if (-not [Environment]::Is64BitProcess) {throw 'Use 64-bit PowerShell'}
$programs=[Environment]::GetFolderPath('ProgramFiles')
if (-not (Test-Path -LiteralPath (Join-Path $programs 'PawnIO\PawnIOLib.dll'))) {throw 'PawnIO is required for the Ryzen helper'}
$dir=Join-Path $programs 'ResourceMonitor Local Sensor'
$exe=Join-Path $dir 'RyzenTemp.exe'
$src=Join-Path $PSScriptRoot '..\dist\RyzenTemp.exe'
if ((Get-FileHash -LiteralPath $src).Hash -ne $ExpectedHash) {throw 'Build changed'}
if ((Test-Path -LiteralPath $dir) -or (Get-ScheduledTask -TaskName $name -ErrorAction SilentlyContinue)) {throw 'Existing installation'}
New-Item -ItemType Directory -Path $dir | Out-Null
[IO.File]::WriteAllBytes($exe,[IO.File]::ReadAllBytes($src))
if ((Get-FileHash -LiteralPath $exe).Hash -ne $ExpectedHash) {throw 'Copy mismatch'}
Copy-Item -LiteralPath (Join-Path $PSScriptRoot '..\dist\COPYING-PawnIO.txt') -Destination $dir
$action=New-ScheduledTaskAction -Execute $exe -Argument '--logon' -WorkingDirectory $dir
$trigger=New-ScheduledTaskTrigger -AtLogOn -User $account
$principal=New-ScheduledTaskPrincipal -UserId $account -LogonType Interactive -RunLevel Highest
$settings=New-ScheduledTaskSettingsSet -ExecutionTimeLimit ([TimeSpan]::Zero) -MultipleInstances IgnoreNew -AllowStartIfOnBatteries -DontStopIfGoingOnBatteries
Register-ScheduledTask -TaskName $name -Action $action -Trigger $trigger -Principal $principal -Settings $settings -Description 'Read Ryzen package temperature for ResourceMonitor Local. Exits when the meter closes.' | Out-Null
Start-ScheduledTask -TaskName $name
