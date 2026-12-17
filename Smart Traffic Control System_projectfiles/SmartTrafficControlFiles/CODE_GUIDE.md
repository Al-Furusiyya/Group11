# How this version fits together

The change the TA suggested is now in the CPU program. We are not using a
separate Verilog traffic controller beside the CPU. The CPU loads and stores
its own traffic state, calculates each car location, and writes a finished frame
to the VGA peripheral. If the CPU stops executing, new traffic frames stop too.

## File structure

| File | What we use it for |
| --- | --- |
| `firmware/traffic.asm` | Start here: constants, RAM layout and section includes |
| `firmware/main.asm` | Boot, reset, main loop, queue summaries and metadata helpers |
| `firmware/inputs.asm` | Original Run/Pause/Reset, direction/turn selection and pending requests |
| `firmware/priority.asm` | New event selection, clearance, temporary admission, recovery and display word |
| `firmware/emergency_stream.asm` | A/F/C lead car, conflicting-turn check, and approach pacing |
| `firmware/school_bus.asm` | Stop point, braking everyone, child boarding timer and departure |
| `firmware/left_display.asm` | Draw red/yield/turning from actual CPU route permissions |
| `art/service_art.vh` | Generated constant pixel rows for four vehicle shapes and all four headings |
| `art/generate_service_art.js` | Optional art authoring script, used only to change the shapes |
| `firmware/signals.asm` | Phase transitions, amber/clearance periods, WALK timing and signal outputs |
| `firmware/motion.asm` | Spawning, following gaps, left-turn yielding, acceleration, braking and progress |
| `firmware/display.asm` | CPU route interpolation, isometric positions, dashboard packing and frame writes |
| `firmware/routes.hex` | Constant world-coordinate samples for the twelve existing routes |
| `firmware/assemble.tcl` | Convert our assembly helpers into existing Lab4 machine instructions |
| `firmware/traffic.hex` | Finished 32,768-word CPU memory image used by Quartus |
| `firmware/traffic.lst`, `firmware/symbols.txt` | Generated instruction encodings, source addresses and symbol addresses |
| `CPU/CPU_Part1.v` and other CPU files | The actual Lab4 processor, datapath and memory |
| `CPU/traffic_io.v` | PS/2/Run input queue and double-buffered display registers |
| `demo_VGA_CPU.v` | Wire the CPU, peripheral, keyboard, smoother and scene together |
| `sprite_smoother.v`, `vga_scene.v`, `vga_timing.v` | Existing VGA pipeline with added priority sprite marks, status card and lamp selection |
| `sim/` | Instruction-runner tests and actual CPU/keyboard/VGA RTL benches |

The timing, PS/2 receiver/decoder, original processor datapath, instruction
decoder, RAM and pin assignments are unchanged. The I/O back buffer and
smoother handle four extra slots; their update algorithms stay the same.
`KeyboardCommands.v` adds X. The scene keeps the original geometry and
ordinary car drawing, with service-specific overlays described in
PRIORITY_GUIDE.md.

## What stayed the same in the Lab4 CPU

The 16-bit instructions, sixteen 16-bit registers, ALU, flags, instruction
decoder, branch decoder and execution states are unchanged. The needed CPU
change is address capacity: the PC and RAM now use **15 address bits**, so code,
route samples and car state fit in 32K words. The old version had 1K words.
Register jumps use the low 15 bits, and signed branch offsets are extended to
the wider PC. The peripheral bus uses full 16-bit addresses and the `0xFFxx`
page, preventing the old low-address I/O decode from aliasing the larger RAM.

`CPU_Part1.v`, `ProgramCounter.v` and `bram.v` contain that address expansion.
`traffic_io.v` is the new peripheral, replacing the old host-bank relay interface.

## One example: asking a car to turn left

The PS/2 receiver decodes a key and queues its command number. The CPU reads
that number with LOAD. `inputs.asm` chooses an eligible car and records its
movement in RAM. On each new video frame, `signals.asm` updates the signal
phase and `motion.asm` advances the approach.

On green, the left-turn car can enter and stage in the center. Its RAM record
tracks ENTERED separately from COMMITTED. It waits for oncoming and nearby
same-direction cars to clear the reserved turn space. Once a gap is usable,
the CPU marks the turn committed and advances it. A waiting turn can also get a
protected phase after amber and clearance. Already admitted traffic clears the
intersection rather than stopping halfway because its light changed.

The CPU then reads the route samples, interpolates the coordinates, projects
them into screen X/Y and writes them with STOR. The peripheral makes the whole
new frame visible at blanking; the existing Verilog scene draws it.

## Registers and assembly helpers

| Registers | Use |
| --- | --- |
| R0..R9 | Scratch values; assume a subroutine may change them |
| R10 | Current car record pointer |
| R11 | Current car slot |
| R12 | Assembler address/compare scratch |
| R13 | Software call-stack pointer |
| R14 | Assembler jump/constant scratch |
| R15 | Return-address scratch |

The helpers are not extra CPU instructions. For example, `GET R0, TIMER`
expands into LUI/ORI to form an address and LOAD to read it. `SET` uses STOR;
`SETI` uses the reserved R14 scratch register. `CGET/CSET` address a field in
the current R10 car. `PGET` reads a peer car through R8.

CALL pushes a return address into RAM using STOR and jumps through a register.
RET pops it with LOAD and jumps back. Conditional J helpers use an ordinary
short branch around an absolute register jump, so labels are not limited to
an eight-bit branch displacement.

The JLT/JGT helpers follow the actual compare bits in the existing ALU and
BranchCondition. Some original branch mnemonic comments describe the opposite
direction; do not swap helper encodings based only on those old comments. The
instruction/flag RTL comparisons test the actual hardware behavior.

## RAM map: word addresses, not byte addresses

| Range | Contents |
| --- | --- |
| `0000..1B19` | Current 6,938-word traffic program |
| `3000..53FF` | Twelve routes x 256 samples x three 16-bit words |
| `5500..5511` | Entry, notice, hold, curve end, rear-clear and exit distances |
| `5520..5523` | Direction-to-scene-mask mapping |
| `5530..553B` | Twelve route/pedestrian conflict masks |
| `6000..6056` | Named model variables in `traffic.asm`, including EVENT_ROLLING and EVENT_TURN_BUSY |
| `6100..627F` | Twenty ordinary car records plus four service records, sixteen words each |
| `6300..630F` | Per-direction count, queue tail and spawn alternation |
| `6F00` | Last processed video-frame number |
| `7F00..7F3F` | Reserved call stack; tests check its bounds |

The assembler rejects code that reaches the route table. It creates a complete
initialized memory image, including zeros for writable RAM. Physical reset
restarts the CPU; `reset_model` clears the model in software before publishing.

Each car record contains LIVE, ENTERED, COMMITTED, LOCKED, BATCH, MOVEMENT,
PAINT, PROGRESS, VELOCITY, X, Y, ART, BLEND_X, BLEND_Y, BLEND_LEFT and FRACTION.
Offsets are listed beside those names in `traffic.asm`. Slot direction is
`slot & 3`: N, S, E, W. Slots `d, d+4, d+8, d+12, d+16` are ordinary cars.
Slot `20+d` is reserved for a service vehicle, so it can enter even when all
five ordinary slots are full. PAINT stores the service type shifted left by
three for this extra slot. Its type stays with that slot.

## Peripheral map

| Address | CPU operation |
| --- | --- |
| `FF00` | Read free-running video-frame number |
| `FF01` | Read whether a keyboard command is queued |
| `FF02` | Read and pop one command |
| `FF03` | Read sticky input/display-I/O error |
| `FF10..FF1F` | Write sixteen dashboard/back-buffer words |
| `FF16` | Within dashboard buffer: packed priority event info |
| `FF1D` | Left indicators: low nibble permissive, high nibble green (N/E/S/W bit order) |
| `FF1E` | Child boarding progress, 0 to 63 |
| `FF20` | Write 1 to request commit; read 1 while waiting for blanking |
| `FF21` | Read number of completed display commits |
| `FF40..FF87` | Write twenty-four records, three words per car: X, Y, attributes |

The attribute's low two bits select sprite orientation, the next two select
paint, bit 4 makes the car visible, and bits 7:5 store the persistent service
type (0 ordinary, 1 ambulance, 2 firetruck, 3 police, 4 bus). The peripheral buffers these writes; it
does not create car motion or signal phases. A locked buffer cannot be rewritten
until its commit completes. A sixteen-command FIFO absorbs input between polls.

## Numbers and timing

Progress is signed Q6: divide by 64 for road distance. Velocity is Q8 road
distance per video frame: divide by 256. The two unused fractional bits are
saved in FRACTION when velocity is added to Q6 progress. This lets acceleration
stay gradual. World-coordinate route samples use signed Q4.

CPU projection, using those Q4 world samples, is:

`screen_x_Q4 = 6336 + 2 * (east_Q4 - north_Q4)`

`screen_y_Q4 = 4096 - east_Q4 - north_Q4`

Coordinates are rounded to pixels after an optional 32-frame lane-change blend.
Twenty-four stable slots and the existing sprite smoothing algorithm keep car identity and
rendering consistent. Pause freezes physics, blend progress and phase timers.

The curve table has not changed. At an off-screen arrival/departure,
draw_positions extends the first/last straight segment using its heading.
The car is retired after its last displayed X lies outside the scene, with
a margin for the larger sprite. The extension is bounded to 64 road units.
Service bodies get a 24-unit approach headway and extra rear clearance.

The main loop advances physics once for each new video-frame ID. The 25 MHz
pixel clock gives about 59.5 frames/second. Frame-counted timers are slightly
longer than nominal 60 Hz seconds: 420 idle green frames, 120 selection frames, 72 amber frames, 48
clearance frames, 300 WALK frames and up to 300 center-wait frames.

## What to edit first

For signal durations, edit the relevant TIMER assignments in `signals.asm` and
`inputs.asm`. For speed and braking, edit DESIRED and the braking-cap thresholds
in `motion.asm`. Keep the Q6/Q8 units consistent. For labels, colors or layout,
edit the scene in Verilog and leave the CPU record format alone.

For different paths, both the constant samples and route metadata/conflict
masks need updating. Changing only the visible road can make the underlying
traffic geometry disagree with the drawing. Reassemble and run the checks after
logic or geometry edits. The helper tables are written near the end of
`assemble.tcl`; `routes.hex` contains the existing fixed samples.

This is a fixed-point port of the earlier traffic behavior. Conservative gap
guards, headway/braking rules and full-crossing reservation masks replace the
Python floating-point prediction. It is not a bit-exact port of that predictor
or a model of every real-world driver. The tests describe the cases verified.
