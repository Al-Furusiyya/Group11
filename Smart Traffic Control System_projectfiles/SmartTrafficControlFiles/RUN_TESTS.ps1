# Optional developer checks: Tcl, g++, iverilog and vvp must be on PATH.
$ErrorActionPreference = "Stop"
Set-Location $PSScriptRoot
New-Item -ItemType Directory -Force sim\build | Out-Null
& tclsh firmware\assemble.tcl
if ($LASTEXITCODE -ne 0) { throw "Assembly failed" }
& tclsh sim\check_project.tcl
if ($LASTEXITCODE -ne 0) { throw "Project check failed" }
& g++ -O2 -std=c++17 -Wall -Wextra -Werror sim\firmware_test.cpp -o sim\build\firmware_test.exe
if ($LASTEXITCODE -ne 0) { throw "ISA runner compilation failed" }
& .\sim\build\firmware_test.exe
if ($LASTEXITCODE -ne 0) { throw "Firmware checks failed" }
$hdl = @("demo_VGA_CPU.v", "vga_scene.v", "vga_timing.v", "sprite_smoother.v", "PS2Keyboard.v", "PS2Receiver.v", "PS2KeyDecoder.v", "KeyboardCommands.v")
$hdl += @(Get-ChildItem CPU\*.v | ForEach-Object { $_.FullName })
& iverilog -g2005 -s demo_VGA_CPU -o sim\build\top.vvp @hdl
if ($LASTEXITCODE -ne 0) { throw "Verilog-2005 top elaboration failed" }
foreach ($bench in @("tb_cpu_trace", "tb_cpu_frames", "tb_late_states", "tb_keyboard_cpu", "tb_vga_output", "tb_priority_scene")) {
    & iverilog -g2012 -s $bench -o "sim\build\$bench.vvp" @hdl "sim\$bench.v"
    if ($LASTEXITCODE -ne 0) { throw "$bench compilation failed" }
    & vvp "sim\build\$bench.vvp"
    if ($LASTEXITCODE -ne 0) { throw "$bench failed" }
}
Write-Host "PASS: all firmware, actual CPU RTL, keyboard, VGA and package checks"
