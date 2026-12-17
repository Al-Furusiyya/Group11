// This is only our input queue and display back buffer.
// The CPU decides the lights and every car position in firmware/*.asm.
// Keeping the finished frame hidden until blanking prevents half-updated cars.
module traffic_io(
 input wire clk,reset,frame_tick,
 input wire [15:0] address,write_data,
 input wire read_enable,write_enable,
 output reg [15:0] read_data,
 input wire key_valid,input wire [4:0] key_command,input wire auto_run,
 output reg [247:0] display_state,output reg [959:0] display_cars,
 output reg frame_done,error_seen,
 output reg [15:0] frame_id,display_count
);
 reg [255:0] staged_state;
 reg [959:0] staged_cars;
 reg commit_pending;
 reg [4:0] keys[0:15];
 reg [4:0] rdptr,wrptr;
 reg auto_meta,auto_sync,auto_old;
 wire [4:0] key_count=wrptr-rdptr;
 wire pop_key=read_enable && address==16'hFF02 && key_count!=0;
 wire start_edge=auto_sync && !auto_old;
 integer k;

 always @(*)begin
  read_data=0;
  case(address)
   16'hFF00:read_data=frame_id;
   16'hFF01:read_data={15'd0,(key_count!=0)};
   16'hFF02:if(key_count!=0)read_data={11'd0,keys[rdptr[3:0]]};
   16'hFF03:read_data={15'd0,error_seen};
   16'hFF20:read_data={15'd0,commit_pending};
   16'hFF21:read_data=display_count;
   default:read_data=0;
  endcase
 end

 always @(posedge clk or posedge reset)begin
  if(reset)begin
   staged_state<=0;staged_cars<=0;display_state<=0;display_cars<=0;
   commit_pending<=0;frame_done<=0;error_seen<=0;frame_id<=0;display_count<=0;
   rdptr<=0;wrptr<=0;auto_meta<=0;auto_sync<=0;auto_old<=0;
  end else begin
   auto_meta<=auto_run;auto_sync<=auto_meta;auto_old<=auto_sync;
   frame_done<=0;
   if(frame_tick)frame_id<=frame_id+1'b1;
   // SW0 adds the same Run command as the keyboard. It does not run traffic.
   if(key_valid || start_edge)begin
    if(key_count<16 || pop_key)begin
     keys[wrptr[3:0]]<=key_valid ? key_command : 5'd1;
     wrptr<=wrptr+1'b1;
    end else error_seen<=1;
   end
   if(pop_key)rdptr<=rdptr+1'b1;
   if(write_enable)begin
    if(commit_pending)error_seen<=1;
    else if(address>=16'hFF10 && address<=16'hFF1F)
     staged_state[address[3:0]*16+:16]<=write_data;
    else if(address==16'hFF20 && write_data[0])commit_pending<=1;
    else if(address>=16'hFF40 && address<16'hFF88)begin
     for(k=0;k<24;k=k+1)begin
      if(address==16'hFF40+k*3)staged_cars[k*40+:16]<=write_data;
      if(address==16'hFF41+k*3)staged_cars[k*40+16+:16]<=write_data;
      if(address==16'hFF42+k*3)staged_cars[k*40+32+:8]<=write_data[7:0];
     end
    end else error_seen<=1;
   end
   if(commit_pending && frame_tick)begin
    display_state<=staged_state[247:0];display_cars<=staged_cars;
    display_count<=display_count+1'b1;frame_done<=1;commit_pending<=0;
   end
  end
 end
endmodule
