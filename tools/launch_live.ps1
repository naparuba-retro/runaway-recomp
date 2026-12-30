# Lance runaway_native.exe et force l'affichage plein ecran 1024x768 (minimiser puis restaurer,
# equivalent du clic sur la barre des taches). Usage: powershell -File tools\launch_live.ps1 [log]
param([string]$log = "$PSScriptRoot\..\build\q9.txt")
$game = "C:\Games\Runaway - A Road Adventure"
Add-Type @'
using System;using System.Runtime.InteropServices;
public class LV{[DllImport("user32.dll")]public static extern bool ShowWindow(IntPtr h,int c);[DllImport("user32.dll")]public static extern bool SetForegroundWindow(IntPtr h);}
'@
$p = Start-Process "$PSScriptRoot\..\build\runaway_native.exe" -WorkingDirectory $game -PassThru -RedirectStandardOutput $log -RedirectStandardError "$log.err"
for ($i = 0; $i -lt 40 -and $p.MainWindowHandle -eq 0; $i++) { Start-Sleep -Milliseconds 500; $p.Refresh() }
Start-Sleep 2
$h = $p.MainWindowHandle
[LV]::ShowWindow($h, 6) | Out-Null; Start-Sleep 1
[LV]::ShowWindow($h, 9) | Out-Null; [LV]::SetForegroundWindow($h) | Out-Null
"pid $($p.Id)"
