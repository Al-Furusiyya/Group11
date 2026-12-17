# TrafficFlow -- continuous emergency traffic

The traffic program now runs as assembly on our Lab4 CPU inside the FPGA.
The CPU handles the keyboard commands, signals, timers, car speeds, turning,
yielding, car locations and pedestrian progress. Verilog still draws the scene.
There is no PC traffic application and no ARM/HPS program.

This is a separate project based on the working Lab4 CPU standalone version.
Keep your original version in its own folder. The traffic engine is still
assembly running on the Verilog CPU; no Python runs on the PC or board.

This revision gives each emergency vehicle a proper sprite and its own
arrival. Look at `art/vehicle_preview.png` for all sixteen headings/types.
The ambulance has a raised yellow/white medical box and red cross; the
firetruck has a long red body, equipment doors and ladder; the police car
has a lower sedan shape and roof lights; the school bus has a long yellow
body, repeated windows and stop arm. All use our original VGA colors and
isometric angle.

## Start here

1. Extract the ZIP completely. Do not compile from inside the ZIP or copy only
   the top-level Verilog file. The `firmware` folder must stay with the project.
2. Open **TrafficFlow_ConvoyPriority.qpf** in Quartus.
3. Check **top level: demo_VGA_CPU**, **device: 5CSEMA5F31C6**. Both are already
   set in the supplied QSF, along with the original board pins and 3.3-V LVTTL.
4. Run **Processing > Start Compilation**. The assembled CPU memory image is
   included, so this build does not need Python, Tcl installed separately,
   Icarus, or a C++ compiler.
5. Check the Fitter and timing reports. In Programmer, load the newly built
   **output_files/TrafficFlow_ConvoyPriority.sof** through USB-Blaster. Make sure
   you select this new SOF, rather than the old Python or Verilog-test SOF.
6. Keep board power and VGA connected. Press/release **KEY0**, then toggle
   **SW0 from 0 to 1**. East/west traffic starts first, then alternates with
   north/south. Each green runs for 420 frames (about seven seconds), followed
   by amber and all-red clearance. The clearance can take longer if cars are
   still inside the intersection.

SW0 queues the same Run command as keyboard `1`. If it is already high at reset,
it queues Run automatically. It does not override Pause or Reset while held
high; toggle it low/high or press `1` to resume.

The PC is only needed to compile and program. Close the old Python/JTAG process.
There is no COM-port command, UART adapter, extra UART cable or Python install to
set up. The board's ARM processor and HPS USB/UART port are not used.

Keep the board's own power supply connected. After programming, the USB-Blaster
cable can be disconnected while the board stays powered. SOF programming is
volatile: after a power cycle, program it again. Flash boot is not added here.

## Controls

These keys come from the keyboard connected to the board's **PS/2 port**.
Typing in a PC terminal does not send them to this project.

| Input | What it does |
| --- | --- |
| `1` / SW0 rising edge | Run or resume |
| `2` | Pause motion and traffic timers |
| `3` | Reset the traffic simulation to idle |
| KEY0 | Reset the CPU, display hardware and input queue |
| `N`, `S`, `E`, `W` | Choose a car travel direction |
| `L`, `T`, `R` after a direction | Left, straight, right; **T is straight, S is south** |
| `P`, then a direction | Request that pedestrian crossing |
| `A` | Ambulance (default NB) |
| `F` | Firetruck (default SB) |
| `C` | Police car (default EB) |
| `B` | School bus pickup (default WB) |
| A/F/C/B then N/S/E/W | Choose another approach before priority admission |
| `X` | Toggle simulated fault; all-red until cleared |
| Escape | Clear fault and pending requests; admitted service finishes |

Pick a turn during selection, before the target car locks its approach. A
direction entered during an active service uses one pending request. The latest
pending direction replaces the older one, except a waiting pedestrian cannot
be overwritten by a normal car request. SW1/SW2 keep their existing debug role.

Try `A`, then `N`: the dashboard shows the ambulance and approach while
ordinary cars clear. The ambulance drives in from the road entrance with
normal cars in front and behind it. The requested approach gets green so
cars ahead can leave. Straight traffic in front can continue while the
ambulance follows normally; turning cars clear before the ambulance enters.
Other approaches keep forming queues at red. Cars behind respect the
emergency's extra gap and may enter after its rear clears. When it leaves the screen, the CPU
restores its previous phase. No ordinary car changes into an emergency car.
F and C work the same way, with their own colors and roof markings.
For B, try B then N. The yellow school bus drives through the intersection
first and slows to a stop on the far side, after its rear clears the crossing.
Both NB and SB stop, and the other road stays red too. A red octagonal stop
sign extends on the driver's side while traffic stops. When all cars are
stationary, a child walks to the bus for a three-second pickup. The sign
retracts, the bus leaves, and the previous phase
returns. The bus stays below pedestrians/emergency vehicles when queued;
an already-admitted bus completes its pickup before another service.

The left signals now use the CPU's actual permissions: red for blocked,
amber for a permitted left that can yield, and green during a protected
phase or while an admitted left turn is being executed. This is an indicator;
the ordinary movement and collision routines are unchanged.
See **PRIORITY_GUIDE.md** for all event test cases and the code connections.

LEDR[7:0] shows the decoded PS/2 code. LEDR[8] toggles for completed CPU display
frames. LEDR[9] latches a keyboard/display-I/O error; KEY0 clears it.

## Edit and rebuild

The readable program starts at **firmware/traffic.asm**. It includes the input,
signal, motion, display and new priority files in the same folder. **CODE_GUIDE.md** explains
the records, address map and the parts to edit.

The checked-in `firmware/traffic.hex` is already assembled. After editing an
assembly file, regenerate it before compiling the FPGA. From PowerShell in the
project folder, this script does both steps:

```powershell
powershell -ExecutionPolicy Bypass -File .\BUILD.ps1
```

It checks PATH and common Quartus installation folders. If needed, pass your
actual Quartus executable path explicitly:

```powershell
powershell -ExecutionPolicy Bypass -File .\BUILD.ps1 -QuartusSh "C:\your-install\quartus\bin64\quartus_sh.exe"
```

With Quartus already on PATH, the equivalent commands are:

```powershell
quartus_sh -t firmware/assemble.tcl
quartus_sh --flow compile TrafficFlow_ConvoyPriority
```

The GUI's normal Compile command uses the current HEX. It does **not** assemble
edited ASM files automatically. The assembler runs under Quartus's Tcl; a
separate Tcl interpreter is only needed for the optional developer test runner.

## What was verified

The included firmware passed 89,477 checked traffic frames in an independent
Lab4 instruction runner. Actual CPU RTL was also checked for 20,000 instruction
retirements, 32 startup/control frames, 64 frames from later traffic states,
physical reset, PS/2 commands and atomic display updates. Halting the CPU stopped
traffic updates while the peripheral frame counter continued.

The largest measured RTL workload in the startup/control test was 158,664
CLOCK_50 cycles, against 840,000 cycles per video frame. This checks instruction
throughput; it is not a post-fit frequency or timing result.

**Quartus is not installed in the test environment. No SOF, fitted resource
report, TimeQuest result or physical board result is claimed or supplied.** The
source elaborates, passes the included simulations and passes a structural
synthesis check. You still need the Quartus compile and board steps above.
See **VERIFICATION.md** for the exact coverage and limits.

## Optional tests

The board build needs only Quartus and the included HEX. To reproduce the
developer tests, install Tcl 8.5+, a C++17 compiler (`g++`), Icarus Verilog and
`vvp` on PATH. Run `sh RUN_TESTS.sh` on Linux, or:

```powershell
powershell -ExecutionPolicy Bypass -File .\RUN_TESTS.ps1
```

These tests generate their temporary files under `sim/build`. No test runner or
PC emulator is part of the FPGA runtime.
