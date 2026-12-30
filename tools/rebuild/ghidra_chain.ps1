# ghidra_chain.ps1: from the game's Runaway.exe alone to the Ghidra exports the generators need (see docs/REBUILD.md).
# usage: powershell -File tools\rebuild\ghidra_chain.ps1 -Exe "C:\...\Runaway.exe" -Work C:\path\to\new\empty\folder
param(
  [Parameter(Mandatory=$true)][string]$Exe,
  [Parameter(Mandatory=$true)][string]$Work,
  [string]$Ghidra = "$PSScriptRoot\..\..\runtime\ghidra_12.1.3_PUBLIC",
  [string]$Jdk = "$PSScriptRoot\..\..\runtime\jdk-21.0.13.1+2",
  [string]$Repo = ''
)
$ErrorActionPreference = 'Stop'
if (-not $Repo) { $Repo = Split-Path (Split-Path (Split-Path $MyInvocation.MyCommand.Path)) }
$env:JAVA_HOME = $Jdk; $env:PATH = "$Jdk\bin;$env:PATH"
$hl = Join-Path $Ghidra 'support\analyzeHeadless.bat'
$proj = Join-Path $Work 'proj'; $out = Join-Path $Work 'out'; $log = Join-Path $Work 'log'
New-Item -ItemType Directory -Force $proj, $out, $log, (Join-Path $out 'cexport') | Out-Null
$gs = Join-Path $Repo 'ghidra'; $exeName = Split-Path $Exe -Leaf
function Step($name, [string[]]$a) {
  Write-Host "== $name $(Get-Date -Format HH:mm:ss)"
  $null | & $hl @a *> (Join-Path $log "$name.log")
  if ($LASTEXITCODE -ne 0) { throw "$name failed, see $log\$name.log" }
}
# 1. import + automatic analysis, then the plain decompilation (function list, names)
Step '1_import' @($proj, 'runaway', '-import', $Exe, '-scriptPath', $gs, '-postScript', 'ExportDecomp.java', (Join-Path $out 'decomp.c'))
# 2. the C export (types and globals) before the label functions exist
Step '2_cexport' @($proj, 'runaway', '-process', $exeName, '-noanalysis', '-scriptPath', $gs, '-postScript', 'ExportC.java', (Join-Path $out 'cexport\runaway.c'))
# 3. functions at the jump-target labels (the list is data/lab_addrs.txt, kept in seed/)
Step '3_labs' @($proj, 'runaway', '-process', $exeName, '-noanalysis', '-scriptPath', $gs, '-postScript', 'CreateLabs.java', (Join-Path $Repo 'seed\lab_addrs.txt'), (Join-Path $out 'decomp_labs.c'))
# 4. parameter identification + hand signatures (ghidra/sigs.txt, retint.txt); the project keeps what each run commits
Step '4_pid' @($proj, 'runaway', '-process', $exeName, '-noanalysis', '-scriptPath', $gs, '-postScript', 'ExportDecompPid.java', (Join-Path $out 'decomp_pid.c'))
Step '5_sigs1' @($proj, 'runaway', '-process', $exeName, '-noanalysis', '-scriptPath', $gs, '-postScript', 'ExportDecompSigs.java', (Join-Path $out 'decomp_sigs.c'))
Step '6_sigs2' @($proj, 'runaway', '-process', $exeName, '-noanalysis', '-scriptPath', $gs, '-postScript', 'ExportDecompSigs.java', (Join-Path $out 'decomp_sigs2.c'))
Step '7_sigs3' @($proj, 'runaway', '-process', $exeName, '-noanalysis', '-scriptPath', $gs, '-postScript', 'ExportDecompSigs.java', (Join-Path $out 'decomp_sigs3.c'))
Step '8_globalptrs' @($proj, 'runaway', '-process', $exeName, '-noanalysis', '-scriptPath', $gs, '-postScript', 'ExportGlobalPtrs.java', (Join-Path $out 'global_ptrs.txt'))
Write-Host "done $(Get-Date -Format HH:mm:ss)"
