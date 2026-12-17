module ProgramCounter #(parameter WIDTH=15) (
    input wire clk,
    input wire reset,

    // Normal sequential execution
    input wire enable,

    // Branch or jump execution
    input wire load_enable,
    input wire [WIDTH-1:0] load_value,

    output reg [WIDTH-1:0] pc
);

    always @(posedge clk or posedge reset) begin
        if (reset) begin
            pc <= {WIDTH{1'b0}};
        end
        else if (load_enable) begin
            pc <= load_value;
        end
        else if (enable) begin
            pc <= pc + 1'b1;
        end
    end

endmodule