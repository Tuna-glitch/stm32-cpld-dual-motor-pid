
module encoder_1ch (
    input  wire        clk,        // Xung clock he thong (20 MHz)
    input  wire        rst_n,      // Reset tich cuc muc 0 
    
   
    input  wire        enc_a,      // Tin hieu Phase A 
    input  wire        enc_b,      // Tin hieu Phase B 
    
    
    input  wire        cs_n,       // Chip Select tu bo giai ma 74138 (tich cuc muc 0)
    input  wire        rd_n,       // Read Enable NOE tu STM32F4 (tich cuc muc 0)
    
  
    output wire [15:0] data_out,   // Du lieu Tri-state noi thang vao bus DATA[15:0]
    output wire [15:0] count       // Gia tri dem 16-bit xuat lien tuc (neu khong dung Tri-state)
);

    reg a_s1, a_s2;
    reg b_s1, b_s2;

    always @(posedge clk or negedge rst_n) begin
        if (!rst_n) begin
            a_s1 <= 1'b0;
            a_s2 <= 1'b0;
            b_s1 <= 1'b0;
            b_s2 <= 1'b0;
        end
        else begin
            a_s1 <= enc_a;
            a_s2 <= a_s1;
            b_s1 <= enc_b;
            b_s2 <= b_s1;
        end
    end

    wire A = a_s2;
    wire B = b_s2;

   
    reg pre_A, pre_B;
    reg [15:0] count_reg;

    always @(posedge clk or negedge rst_n) begin
        if (!rst_n) begin
            count_reg <= 16'd32768;
            pre_A     <= 1'b0;
            pre_B     <= 1'b0;
        end
        else begin
            pre_A <= A;
            pre_B <= B;

            case ({pre_A, A, pre_B, B})
                // Quay thuan (Clockwise - CW): A som pha hon B -> Tang dem
                4'b0100, 4'b1101, 4'b1011, 4'b0010: begin
                    count_reg <= count_reg + 1'b1;
                end

                // Quay nghich (Counter-Clockwise - CCW): B som pha hon A -> Giam dem
                4'b0001, 4'b0111, 4'b1110, 4'b1000: begin
                    count_reg <= count_reg - 1'b1;
                end

                // Khong co suon hop le hoac dung yen -> Giu nguyen
                default: begin
                    count_reg <= count_reg;
                end
            endcase
        end
    end

    // Xuat gia tri dem lien tuc
    assign count = count_reg;

 
    assign data_out = (!cs_n && !rd_n) ? count_reg : 16'hZZZZ;

endmodule
