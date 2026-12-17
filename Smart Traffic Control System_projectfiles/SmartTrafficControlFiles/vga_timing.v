module vga_timing (
    input wire clk,
   input wire reset,

    output reg pixel_clock,
    output reg [9:0] pixel_x,
    output reg [9:0] pixel_y,

    output wire visible,
  output wire hsync,
    output wire vsync
);

    // horizontal timing
    localparam H_VISIBLE=640;
    localparam H_FRONT = 16;
    localparam H_SYNC=96;
   localparam H_BACK=48;

    // vertical timing
    localparam V_VISIBLE = 480;
    localparam V_FRONT=10;
    localparam V_SYNC=2;
    localparam V_BACK =33;

    localparam H_TOTAL =
        H_VISIBLE+H_FRONT+H_SYNC+H_BACK;

    localparam V_TOTAL=
       V_VISIBLE + V_FRONT+V_SYNC+V_BACK;

    always @(posedge clk or posedge reset) begin
        if(reset) begin
            pixel_clock<=1'b0;
            pixel_x <= 10'd0;
           pixel_y<=10'd0;
        end
        else begin
            // 50MHz to 25MHz
            pixel_clock<=~pixel_clock;

            // update on falling edge so RGB settles before rising edge
            if(pixel_clock==1'b1) begin
                if(pixel_x == H_TOTAL-1) begin
                    pixel_x<=10'd0;

                  if(pixel_y==V_TOTAL-1)
                        pixel_y<=10'd0;
                    else
                      pixel_y <= pixel_y+10'd1;
                end
             else begin
                  pixel_x<=pixel_x+10'd1;
                end
            end
      end
    end

    // visible part of the screen
    assign visible=
        (pixel_x<H_VISIBLE) &&
        (pixel_y < V_VISIBLE);

    // active low hsync
    assign hsync = ~(
       (pixel_x>=H_VISIBLE+H_FRONT) &&
        (pixel_x < H_VISIBLE+H_FRONT+H_SYNC)
    );

    // active low vsync
    assign vsync=~(
        (pixel_y >= V_VISIBLE+V_FRONT) &&
       (pixel_y<V_VISIBLE+V_FRONT+V_SYNC)
    );

endmodule
