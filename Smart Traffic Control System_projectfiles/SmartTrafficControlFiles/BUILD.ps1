# Assemble our Lab4 program, then compile the FPGA project with Quartus.
param([string]$QuartusSh = "")
$ErrorActionPreference = "Stop"
Set-Location $PSScriptRoot
if (-not $QuartusSh) {
    $found = Get-Command quartus_sh.exe -ErrorAction SilentlyContinue
    if ($found) { $QuartusSh = $found.Source }
}
if (-not $QuartusSh) {
    $candidates = @(Get-ChildItem -Path "C:\altera_lite\*\quartus\bin64\quartus_sh.exe", "C:\intelFPGA_lite\*\quartus\bin64\quartus_sh.exe", "C:\intelFPGA\*\quartus\bin64\quartus_sh.exe" -ErrorAction SilentlyContinue | Sort-Object FullName -Descending)
    if ($candidates.Count -gt 0) { $QuartusSh = $candidates[0].FullName }
}
if (-not $QuartusSh -or -not (Test-Path -LiteralPath $QuartusSh)) {
    throw 'Quartus was not found. Pass -QuartusSh "C:\your-install\quartus\bin64\quartus_sh.exe", or open the QPF in Quartus.'
}
& $QuartusSh -t firmware\assemble.tcl
if ($LASTEXITCODE -ne 0) { throw "Firmware assembly failed" }
& $QuartusSh --flow compile TrafficFlow_ConvoyPriority
if ($LASTEXITCODE -ne 0) { throw "Quartus compilation failed; check the reports in output_files" }
Write-Host "Built output_files\TrafficFlow_ConvoyPriority.sof"
