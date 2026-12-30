# Starts the recorder with administrator rights (the original game requires them, so its memory cannot be read otherwise).
# Usage: powershell -File tools\record_elevated.ps1 NAME [SECONDS]
param([string]$Name = 'session', [string]$Seconds = '100000')
$py = (Get-Command python).Source
$script = Join-Path $PSScriptRoot 'record.py'
Start-Process -FilePath $py -ArgumentList @('-I', "`"$script`"", $Name, $Seconds) -Verb RunAs
