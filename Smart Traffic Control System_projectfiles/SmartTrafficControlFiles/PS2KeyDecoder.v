// decode PS2 set 2 scan codes
// held keys only trigger once until released
// extended keys and physical Pause are ignored, we use 2 for pause
module PS2KeyDecoder #(
    parameter integer TIMEOUT_CYCLES=100000
) (
    input wire clk,
    input wire reset,
   input wire [7:0] scan_code,
    input wire scan_valid,
    input wire frame_error,
   output reg [7:0] key_code,
    output reg key_pressed
);

    reg break_pending;
    reg extended_pending;
   reg [3:0] pause_bytes_left;
    reg [16:0] prefix_timeout;
    reg [255:0] key_down;

    always @(posedge clk or posedge reset) begin
        if(reset) begin
            key_code<=8'd0;
            key_pressed <= 1'b0;
            break_pending<=1'b0;
          extended_pending<=1'b0;
            pause_bytes_left <= 4'd0;
            prefix_timeout<=17'd0;
            key_down<=256'd0;
        end
        else begin
            key_pressed<=1'b0;

            if(frame_error) begin
                // clear state if input frame is bad
                break_pending<=1'b0;
                extended_pending<=1'b0;
              pause_bytes_left<=4'd0;
                prefix_timeout <= 17'd0;
                key_down<=256'd0;
            end
            else if(scan_valid) begin
                prefix_timeout<=17'd0;

                if(pause_bytes_left!=0) begin
                    pause_bytes_left<=pause_bytes_left-4'd1;
                end
                else if(scan_code==8'hE1) begin
                    // ignore the next 7 bytes from physical Pause key
                    pause_bytes_left <= 4'd7;
      break_pending<=1'b0;
        extended_pending<=1'b0;
                end
               else if(scan_code==8'hE0) begin
                    extended_pending<=1'b1;
                end
                else if(scan_code ==8'hF0) begin
                    break_pending<=1'b1;
                end
                else if(scan_code==8'hAA ||
                       scan_code==8'h00 || scan_code==8'hFF) begin
                    // keyboard self test or error
                    key_down<=256'd0;
                    break_pending <= 1'b0;
                  extended_pending<=1'b0;
                end
              else if(scan_code==8'hFA || scan_code==8'hFE) begin
                    // ignore ACK and RESEND
                    break_pending<=1'b0;
                    extended_pending<=1'b0;
                end
                else begin
                    if(!extended_pending) begin
                        if(break_pending) begin
                         key_down[scan_code]<=1'b0;
             end
               else if(!key_down[scan_code]) begin
                            key_down[scan_code]<=1'b1;
           key_pressed<=1'b1;
                        end
                    end

                   break_pending<=1'b0;
                    extended_pending <= 1'b0;
                end
            end
            else if(break_pending || extended_pending || pause_bytes_left!=0) begin
                if(prefix_timeout==TIMEOUT_CYCLES-1) begin
                    // clear unfinished prefix so next key isnt affected
                    break_pending<=1'b0;
                  extended_pending<=1'b0;
                    pause_bytes_left<=4'd0;
                    prefix_timeout <= 17'd0;
                end
              else begin
                    prefix_timeout<=prefix_timeout+17'd1;
                end
            end
            else begin
               prefix_timeout<=17'd0;
            end
      end
    end
endmodule
