`timescale 1ns / 1ps



module ALU #(
    parameter WIDTH = 16
)(
    input  wire [3:0]       alu_op,
    input  wire [WIDTH-1:0] lhs,
    input  wire [WIDTH-1:0] rhs,
    input  wire             carryin,

    output reg  [WIDTH-1:0] result,
    output reg  [4:0]       flags
);

    localparam [3:0] ZEXT = 4'h0;
    localparam [3:0] SEXT = 4'h1;
    localparam [3:0] ADD  = 4'h2;
    localparam [3:0] SUB  = 4'h3;
    localparam [3:0] AND  = 4'h4;
    localparam [3:0] OR   = 4'h5;
    localparam [3:0] XOR  = 4'h6;
    localparam [3:0] MULT = 4'h7;
    localparam [3:0] LUI  = 4'h8;
    localparam [3:0] LSH  = 4'h9;
    localparam [3:0] ASH  = 4'hA;
    localparam [3:0] PASS = 4'hB;
    localparam [3:0] NOT  = 4'hC;
    localparam [3:0] CMP  = 4'hD;
    localparam [3:0] CMPU = 4'hE;
    localparam [3:0] NOP  = 4'hF;

    reg [WIDTH:0] extended_addition;

    always @(alu_op or lhs or rhs or carryin) begin

        result = {WIDTH{1'b0}};
        flags = 5'b00000;
        extended_addition = {(WIDTH+1){1'b0}};

        case (alu_op)

            ZEXT: begin
                result = {{(WIDTH-8){1'b0}}, rhs[7:0]};
            end

            SEXT: begin
                result = {{(WIDTH-8){rhs[7]}}, rhs[7:0]};
            end


            ADD: begin
                extended_addition =
                    {1'b0, lhs} + {1'b0, rhs} + carryin;

                result = extended_addition[WIDTH-1:0];

                flags[4] = extended_addition[WIDTH];

                flags[1] =
                    ~(lhs[WIDTH-1] ^ rhs[WIDTH-1]) &
                     (lhs[WIDTH-1] ^ result[WIDTH-1]);
            end

            SUB: begin
                result = lhs - rhs - carryin;

                flags[4] =
                    ({1'b0, lhs} <
                    ({1'b0, rhs} + carryin));

                flags[3] = (lhs < rhs);

                flags[2] = ($signed(lhs) < $signed(rhs));

                flags[1] =
                    (lhs[WIDTH-1] ^ rhs[WIDTH-1]) &
                    ~(result[WIDTH-1] ^ rhs[WIDTH-1]);

                flags[0] = (lhs == rhs);
            end

            AND: begin
                result = lhs & rhs;
            end

            OR: begin
                result = lhs | rhs;
            end

            XOR: begin
                result = lhs ^ rhs;
            end

            MULT: begin
                result = lhs * rhs;
            end

            LUI: begin
                result = {rhs[7:0], {(WIDTH-8){1'b0}}};
            end

            LSH: begin
                if (rhs[WIDTH-1] == 1'b0)
                    result = lhs << rhs;
                else
                    result = lhs >> ((~rhs) + 1'b1);
            end

     
            ASH: begin
                if (rhs[WIDTH-1] == 1'b0)
                    result = lhs << rhs;
                else
                    result = $signed(lhs) >>> ((~rhs) + 1'b1);
            end

            PASS: begin
                result = rhs;
            end

            NOT: begin
                result = ~lhs;
            end

            CMP: begin
                result = {WIDTH{1'b0}};

                flags[2] = ($signed(lhs) < $signed(rhs));

                flags[0] = (lhs == rhs);
            end

            CMPU: begin
                result = {WIDTH{1'b0}};

                flags[3] = (lhs < rhs);

                flags[0] = (lhs == rhs);
            end

            NOP: begin
                result = {WIDTH{1'b0}};
                flags = 5'b00000;
            end

            default: begin
                result = {WIDTH{1'b0}};
                flags = 5'b00000;
            end

        endcase
    end

endmodule
