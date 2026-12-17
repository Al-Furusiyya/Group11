# How I added the priority events

The main idea here is that we already have code that makes cars work, so we
should not rebuild it. We just need another small stage that controls which
cars can enter the intersection. The old following distance, speed, braking,
turning, road samples, pedestrian geometry and sprite smoother stay in place.

## Try the cases on the board

After programming the new SOF, press 1 or flip SW0. Use the board PS/2 keyboard.
These are separate test cases; a service should finish by itself without having
to press the same key again.

| Keys | What to look for |
| --- | --- |
| A, N | White ambulance with red cross; NB priority |
| F, S | Coral firetruck with white stripes; SB priority |
| C, E | White police car with coral/mint roof lights; EB priority |
| B, W | Yellow school bus with red stop arm; WB pickup |
| B, N | Northbound pickup: NB/SB and the other road stop, child boards, bus departs |
| X | FAULT / ALLRED card; stop new admission |
| X again | Clear the fault; any waiting service continues |
| P, W then A, N during WALK | Walker finishes, then ambulance gets its turn |
| B, W then F, S before boarding | Firetruck goes first, then school bus pickup |
| 1 and wait | EW green for about 7 seconds, clearance, then NS green |

The direction key should be pressed promptly after the service key, before the
all-red clearing stage finishes. Without a direction key the defaults are
A=NB, F=SB, C=EB and B=WB. For a normal pedestrian request, P starts its own
direction selection. Direction means where the vehicle is traveling, not
where it starts.

The new service sprites use our original palette but have their own shapes.
The ambulance has a tall patient compartment, the firetruck has equipment
doors and a ladder, the police car is a smaller sedan, and the bus has a
longer yellow body with windows and a stop arm.

We keep five normal car slots for every direction. I added one extra slot per
direction just for service vehicles, so it can spawn behind the queue even
when all five normal slots are full. It starts outside the screen, following
the same road. For A/F/C, the normal car in front gets to move through the
green approach. The service drives behind it, following the same larger
spacing rules. New normal cars continue to appear behind the service,
and the other directions keep forming queues at red. A straight leader
can remain in front of the emergency; turning leaders clear before it
enters. EVENT_TURN_BUSY slows the service approach if a turn is still
clearing. The followers wait at the stop bar until the emergency's rear
has cleared, then can follow through. The school bus keeps its separate
pickup sequence.
It uses extra following distance and rear clearance because the body is bigger.
Normal cars never change into service vehicles. A waiting bus preempted by
an emergency from another approach keeps its sprite and position.

The route table still uses the original curves. We extend the straight end
until the whole sprite is out of the visible scene rather than deleting it
partway down the road.

## Priority

1. Fault: no new movement admitted. Cars already inside can finish clearing;
   any active pedestrian crossing finishes. X toggles the simulated fault.
2. Emergency: ambulance, firetruck, police are equal priority. The latest
   waiting emergency replaces the older waiting emergency.
3. Pedestrian: a crossing already underway finishes before emergency
   admission. Pending crossings cannot be replaced by normal demand.
4. School bus: can interrupt ordinary traffic for a pickup, but waits for
   pedestrians/emergency requests. A bus not yet admitted can be requeued
   for an emergency from another approach; on the same approach, finish the
   existing bus before dispatching another service into its reserved slot.
   Once the bus enters the crossing, finish boarding and the same trip before
   the next event. A fault still prevents new admission immediately.
5. Normal: the default idle cycle and existing car requests.

Priorities are applied at safe admission boundaries. An admitted car does not
disappear or stop halfway through an intersection just because another request
arrived. A pending pedestrian request waits for the current normal service
to reach its existing safe completion boundary. Choosing P during a priority
event queues the crossing. Escape cancels waiting requests and clears fault;
an active service is allowed to finish. X does not report a real sensor fault;
it is a deliberately simulated incident input for this classroom demo.

## How the code connects

The CPU still runs the main loop in `firmware/main.asm`. The new file is
`firmware/priority.asm`. Read it in this order:

- `priority_command`: recognizes A/F/C/B, direction selection and X. Everything
  else goes to our original `handle_command`.
- `priority_step`: saves PHASE and TIMER, switches to all-red, waits for an
  empty intersection, then chooses a vehicle. When the vehicle disappears off
  its route and the final clearance ends, restores the original phase/timer.
- `event_pick_car`: initializes the dedicated slot behind the ordinary
  queue, or resumes a suspended bus in the same slot.
- `event_prepare_roll`: for B, waits for the lead queue to clear. For A/F/C,
  calls the turning-leader check instead.
- `emergency_stream.asm`: seeds one normal lead if the approach is empty,
  keeps A/F/C rolling, and checks whether a car ahead is still turning.
- `priority_admission`: distinguishes ahead from behind using progress
  relative to each route's stop line. Straight leaders can share the
  crossing with the emergency; conflicting turning leaders clear first.
  Followers can enter after the rear clearance of A/F/C.
  This gets called before the existing stop-line
  decision in motion.asm. The rest of the movement code stays unchanged.
- `priority_lights`: holds the ordinary axes red during service/fault.
- `priority_display`: packs event type, direction, stage, slot and fault
  into a previously unused CPU display word. The VGA draws the selected
  service sprite, status card and direction-specific lamp.

We keep the existing Lab4 CPU datapath, memory, VGA timing, keyboard receiver
and double-buffering. The only keyboard mapping addition is X (PS/2 scan code
22 hex, command 17). The original standby flow gets a new IDLE_AXIS word and
a 420-frame timer. It uses the same amber and all-red phase code as before.

### Event stage

| EVENT_STAGE | What happens |
| --- | --- |
| 0 | No active service; normal logic continues |
| 1 | All-red for at least 72 frames and wait for OCCUPIED=0 |
| 2 | A/F/C drive in with normal traffic; B uses its rolling pickup sequence |
| 3 | All-red for at least 48 frames, and wait until clear; restore or serve next |

The service itself has no fixed green timeout because the vehicle has to
actually finish its route. Pause freezes the model and timers, including the
priority stage. Reset clears all events alongside normal traffic.

### The display word

The CPU writes `IO_DISPLAY+6` (0xFF16) in the same back buffer as our original
car positions. Its bits are:

| Bits | Meaning |
| --- | --- |
| 2:0 | 0 none, 1 ambulance, 2 firetruck, 3 police, 4 bus |
| 4:3 | Direction N/S/E/W = 0/1/2/3 |
| 6:5 | Stage above |
| 11:7 | Priority car slot (31 = none) |
| 12 | Simulated fault |
| 13 | Priority car is turning left (protected arrow) |
| 15:14 | School bus pickup: 0 none/departing, 1 approaching stop, 2 boarding, 3 waiting for cars to stop |

The top extracts these fields and passes them into `vga_scene.v`. Each service
slot carries its own type in the car record. The display uses the matching
shape from `art/service_art.vh`, even if the bus is waiting through another
service. The display
does not make traffic decisions; it just draws the CPU's output. The normal
GUI uses the same layout, colors, lane markings and signal shapes.

The assembled firmware is already included. If changing assembly, run
`quartus_sh -t firmware/assemble.tcl` before compilation, or run BUILD.ps1.
Neither running nor programming the project requires Python.

## School bus and the left arrow changes

The school bus has its own file, `firmware/school_bus.asm`. I use the same
old braking code, but place the pickup on the exit road: the route's rear
clearance distance plus 6 units for the longer body plus another 12 units
after that. This is 162 road units from the original route start, or 10368
in the CPU's Q6 format. The bus drives across the intersection before
braking at the pickup. When it reaches that point, all normal vehicles decelerate; admitted cars
are allowed to finish clearing. Only after all live car speeds are zero does
the CPU set BUS_PICKUP=2. For 180 video frames (about three seconds), every
car stays in place. This includes both directions on the school bus's road.
The opposite road is held red as well, so the child is protected while
outside the bus. Pause freezes the timer; a fault keeps the road red.

The CPU writes the child's progress in word 14 (FF1E). Verilog draws the
child moving from the curb toward the bus. The octagonal red stop sign
extends on the driver side while braking traffic and during boarding.
Once the child is aboard, the pickup flag clears,
the bus gets its one-direction priority, and on departure the original
phase resumes. There is no new traffic controller in Verilog.

The arrows have their own file too, `firmware/left_display.asm`. Previously
the screen used the main green light to guess when a left turn was allowed.
Now the CPU checks the same route/pedestrian conflict table as motion.asm.
It puts a permissive mask and a green mask in word 13 (FF1D). The screen
shows amber during the yield stage and green when the car commits to
its left turn (or when the protected arrow is active). A committed-turn
indicator shows the car that is already executing its turn; it does not
give conflicting cars any additional permission. During the bus pickup
and fault, all four arrows show red.
