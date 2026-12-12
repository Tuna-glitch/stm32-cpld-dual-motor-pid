module pwm_generator (
    input  wire        clk,        // Clock 20 MHz 
    input  wire        rst_n,      // Reset tich cuc muc 0
    
    // Giao tiep ghi du lieu tu bus FSMC (STM32F4)
    input  wire        cs_n,       // Chip Select tu bo giai ma 74138 (tich cuc muc 0)
    input  wire        wr_n,       // Write Enable NWE tu STM32F4 (tich cuc muc 0)
    input  wire        a0,         // Bit dia chi a0:
                                   //   a0 = 0: Ghi Duty cycle (0..1000)
                                   //   a0 = 1: Ghi chieu quay DIR (bit 0: 0/1)
    input  wire [15:0] data_in,    // Bus du lieu ghi tu DATA[15:0]
    
    // Ngo ra dieu khien dong co qua mach cau H
    output reg         pwm_out,    // Xung PWM 20 kHz cap chan PWM cau H 
    output reg         dir_out     // Huong quay cap chan DIR cau H 
);

    // Chu ky dem: 20 MHz / 20 kHz = 1000 xung (dem tu 0 den 999)
    parameter PERIOD = 1000;

    reg [15:0] duty_reg;  // Thanh ghi luu gia tri do rong xung (0 - 1000)
    reg [9:0]  cnt;       // Bo dem chu ky (0 - 999)
    // 1. Ghi gia tri tu bus FSMC vao thanh ghi noi bo khi cs_n=0 va wr_n=0
    wire write_enable = (!cs_n && !wr_n);

    always @(posedge clk or negedge rst_n) begin
        if (!rst_n) begin
            duty_reg <= 16'd0;
            dir_out  <= 1'b0;
        end
        else if (write_enable) begin
            if (a0 == 1'b0) begin // a0 = 1 ghi duty cycle, a0 = 0 ghi direction 
                // Ghi gia tri Duty (gioi han toi da bang PERIOD de tranh vuot nguong)
                if (data_in > PERIOD)
                    duty_reg <= PERIOD;
                else
                    duty_reg <= data_in;
            end
            else begin
                // Ghi chieu quay DIR: bit 0 (0: Quay thuan CW, 1: Quay nghich CCW)
                dir_out <= data_in[0];
            end
        end
    end
    // Bo dem chu ky 20 kHz: dem tu 0 den PERIOD - 1 (0 -> 999)
    always @(posedge clk or negedge rst_n) begin
        if (!rst_n) begin
            cnt <= 10'd0;
        end
        else begin
            if (cnt >= (PERIOD - 1))
                cnt <= 10'd0;
            else
                cnt <= cnt + 1'b1;
        end
    end

    //  So sanh gia tri de tao xung PWM 20 kHz
    // - Khi duty_reg = 0   -> pwm_out luon = 0 (Duty = 0%)
    // - Khi duty_reg = 1000-> pwm_out luon = 1 (Duty = 100%)
    // - Khi 0 < duty < 1000-> xung len muc 1 dung duty_reg chu ky
    always @(posedge clk or negedge rst_n) begin
        if (!rst_n) begin
            pwm_out <= 1'b0;
        end
        else begin
            if (cnt < duty_reg[9:0])
                pwm_out <= 1'b1;
            else
                pwm_out <= 1'b0;
        end
    end

endmodule
