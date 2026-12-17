# Load the real QSF with small stand-ins for the Quartus assignment commands.
# This checks the archive's paths without needing Quartus installed.
set project_root [file dirname [file dirname [file normalize [info script]]]]
cd $project_root
set hdl {};set data {};set device {};set top {}
proc set_global_assignment {args} {
    global hdl data device top
    set at [lsearch -exact $args -name]
    set kind [lindex $args [expr {$at+1}]]
    set item [lindex $args [expr {$at+2}]]
    switch -- $kind {
        VERILOG_FILE {lappend hdl $item}
        MISC_FILE - SDC_FILE {lappend data $item}
        DEVICE {set device $item}
        TOP_LEVEL_ENTITY {set top $item}
    }
}
proc set_location_assignment {args} {}
proc set_instance_assignment {args} {}
source TrafficFlow_ConvoyPriority.qsf
if {$device ne "5CSEMA5F31C6" || $top ne "demo_VGA_CPU"} {error "Wrong device/top"}
if {[llength $hdl]!=[llength [lsort -unique $hdl]]} {error "Duplicate HDL source"}
foreach path [concat $hdl $data] {
    if {![file exists $path] || [file size $path]==0} {error "Missing dependency: $path"}
    if {![string match "${project_root}/*" [file normalize $path]]} {error "Dependency outside the project"}
    if {[regexp -nocase {jtag|uart|traffic_controller|local_display_banks|\.py$} $path]} {error "Old host/controller dependency found"}
}
set f [open firmware/traffic.hex r];set words [regexp -all -inline {\S+} [read $f]];close $f
if {[llength $words]!=32768} {error "Incomplete CPU image"}
foreach word $words {if {![regexp {^[0-9A-Fa-f]{4}$} $word]} {error "Invalid HEX word"}}
puts "PASS: standalone QPF/QSF sources, CPU image, top/device, relative dependencies; no host or hardware traffic-controller source"
