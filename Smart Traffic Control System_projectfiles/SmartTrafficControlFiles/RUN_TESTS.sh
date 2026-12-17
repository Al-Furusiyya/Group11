#!/bin/sh
# Optional developer checks. Programming the FPGA does not need these tools.
set -eu
cd "$(dirname "$0")"
mkdir -p sim/build
tclsh firmware/assemble.tcl
tclsh sim/check_project.tcl
"${CXX:-g++}" -O2 -std=c++17 -Wall -Wextra -Werror sim/firmware_test.cpp -o sim/build/firmware_test
./sim/build/firmware_test
iverilog -g2005 -s demo_VGA_CPU -o sim/build/top.vvp demo_VGA_CPU.v vga_scene.v vga_timing.v sprite_smoother.v PS2Keyboard.v PS2Receiver.v PS2KeyDecoder.v KeyboardCommands.v CPU/*.v
for bench in tb_cpu_trace tb_cpu_frames tb_late_states tb_keyboard_cpu tb_vga_output tb_priority_scene; do
    iverilog -g2012 -s "$bench" -o "sim/build/$bench.vvp" demo_VGA_CPU.v vga_scene.v vga_timing.v sprite_smoother.v PS2Keyboard.v PS2Receiver.v PS2KeyDecoder.v KeyboardCommands.v CPU/*.v "sim/$bench.v"
    vvp "sim/build/$bench.vvp"
done
printf '%s\n' 'PASS: all firmware, actual CPU RTL, keyboard, VGA and package checks'
