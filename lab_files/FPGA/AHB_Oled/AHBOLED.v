//////////////////////////////////////////////////////////////////////////////////
//END USER LICENCE AGREEMENT                                                    //
//                                                                              //
//Copyright (c) 2012, ARM All rights reserved.                                  //
//                                                                              //
//THIS END USER LICENCE AGREEMENT ("LICENCE") IS A LEGAL AGREEMENT BETWEEN      //
//YOU AND ARM LIMITED ("ARM") FOR THE USE OF THE SOFTWARE EXAMPLE ACCOMPANYING  //
//THIS LICENCE. ARM IS ONLY WILLING TO LICENSE THE SOFTWARE EXAMPLE TO YOU ON   //
//CONDITION THAT YOU ACCEPT ALL OF THE TERMS IN THIS LICENCE. BY INSTALLING OR  //
//OTHERWISE USING OR COPYING THE SOFTWARE EXAMPLE YOU INDICATE THAT YOU AGREE   //
//TO BE BOUND BY ALL OF THE TERMS OF THIS LICENCE. IF YOU DO NOT AGREE TO THE   //
//TERMS OF THIS LICENCE, ARM IS UNWILLING TO LICENSE THE SOFTWARE EXAMPLE TO    //
//YOU AND YOU MAY NOT INSTALL, USE OR COPY THE SOFTWARE EXAMPLE.                //
//                                                                              //
//ARM hereby grants to you, subject to the terms and conditions of this Licence,//
//a non-exclusive, worldwide, non-transferable, copyright licence only to       //
//redistribute and use in source and binary forms, with or without modification,//
//for academic purposes provided the following conditions are met:              //
//a) Redistributions of source code must retain the above copyright notice, this//
//list of conditions and the following disclaimer.                              //
//b) Redistributions in binary form must reproduce the above copyright notice,  //
//this list of conditions and the following disclaimer in the documentation     //
//and/or other materials provided with the distribution.                        //
//                                                                              //
//THIS SOFTWARE EXAMPLE IS PROVIDED BY THE COPYRIGHT HOLDER "AS IS" AND ARM     //
//EXPRESSLY DISCLAIMS ANY AND ALL WARRANTIES, EXPRESS OR IMPLIED, INCLUDING     //
//WITHOUT LIMITATION WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR //
//PURPOSE, WITH RESPECT TO THIS SOFTWARE EXAMPLE. IN NO EVENT SHALL ARM BE LIABLE/
//FOR ANY DIRECT, INDIRECT, INCIDENTAL, PUNITIVE, OR CONSEQUENTIAL DAMAGES OF ANY/
//KIND WHATSOEVER WITH RESPECT TO THE SOFTWARE EXAMPLE. ARM SHALL NOT BE LIABLE //
//FOR ANY CLAIMS, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, //
//TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE    //
//EXAMPLE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE EXAMPLE. FOR THE AVOIDANCE/
// OF DOUBT, NO PATENT LICENSES ARE BEING LICENSED UNDER THIS LICENSE AGREEMENT.//
//////////////////////////////////////////////////////////////////////////////////

//AHB-Lite slave for the ZedBoard 128x32 OLED (UG-2832HSWEG04 / SSD1306)
//
//Register map (HADDR[7:0], 32-bit access, only bits [7:0] of HWDATA used)
//  0x00  DATA   (W)   push display-data byte  (D/C# = 1) into write FIFO
//  0x04  CMD    (W)   push command byte       (D/C# = 0) into write FIFO
//  0x08  CTRL   (R/W) [0] EN      1 = power up + init, 0 = power down
//                     [1] IRQ_EN  enable oled_irq
//  0x0C  STATUS (R)   [0] TX_FULL   write FIFO full
//                     [1] TX_EMPTY  write FIFO empty
//                     [2] SPI_BUSY  SPI master shifting a byte
//                     [3] READY     init finished, FIFO is being drained
//
//A write to DATA/CMD while the FIFO is full stalls the bus (HREADYOUT low).
//Bytes written before READY = 1 are kept in the FIFO and sent afterwards.

module AHBOLED #(
  parameter CLK_FREQ_MHZ   = 100,       //HCLK in MHz (ZedBoard PL clock = 100)
  parameter SPI_DIV        = 8,         //SCLK = HCLK / (2*SPI_DIV)
  parameter VDD_ACTIVE_LOW  = 1,        //OLED_VDD  low = panel logic supply on
  parameter VBAT_ACTIVE_LOW = 1,        //OLED_VBAT low = panel supply on
  parameter [7:0] COM_PINS_CFG = 8'h02, //SSD1306 0xDA argument
  parameter CLEAR_ON_INIT  = 1,         //clear GDDRAM during init
  parameter T_VDD_US       = 1000,
  parameter T_RES_US       = 1000,
  parameter T_VBAT_US      = 100000
)(
  //AHB Signals
  input wire         HCLK,
  input wire         HRESETn,
  input wire  [31:0] HADDR,
  input wire  [1:0]  HTRANS,
  input wire  [31:0] HWDATA,
  input wire         HWRITE,
  input wire         HREADY,

  output wire        HREADYOUT,
  output wire [31:0] HRDATA,

  input wire         HSEL,

  //OLED Signals (ZedBoard Table 11)
  output wire        OLED_SCLK,   //AB12
  output wire        OLED_SDIN,   //AA12
  output wire        OLED_DC,     //U10
  output wire        OLED_RES,    //U9
  output wire        OLED_VDD,    //U12
  output wire        OLED_VBAT,   //U11
  //OLED Interrupt

  output wire oled_irq            //Interrupt: FIFO drained and display idle
);

//Register addresses
  localparam [7:0] ADDR_DATA   = 8'h00;
  localparam [7:0] ADDR_CMD    = 8'h04;
  localparam [7:0] ADDR_CTRL   = 8'h08;
  localparam [7:0] ADDR_STATUS = 8'h0C;

//Internal Signals

  //FIFO (bit 8 = D/C#, bits 7:0 = byte)
  wire [8:0] fifo_wdata;
  wire [8:0] fifo_rdata;
  wire tx_full;
  wire tx_empty;
  wire fifo_wr;
  wire fifo_rd;

  //SPI master
  wire spi_start;
  wire spi_dc_in;
  wire [7:0] spi_din;
  wire spi_busy;
  wire spi_done;
  wire s_tick;

  //Sequencer
  wire seq_start;
  wire seq_dc;
  wire [7:0] seq_data;
  wire vdd_en;
  wire vbat_en;
  wire res_n;
  wire ready;

  //Registers / status
  reg  oled_en;
  reg  irq_en;
  wire [7:0] status;
  wire fifo_sel;
  wire ctrl_sel;

  //AHB Regs
  reg [1:0] last_HTRANS;
  reg [31:0] last_HADDR;
  reg last_HWRITE;
  reg last_HSEL;


//Set Registers for AHB Address State
  always@ (posedge HCLK, negedge HRESETn)
  begin
    if(!HRESETn)
    begin
      last_HTRANS <= 2'b00;
      last_HWRITE <= 1'b0;
      last_HSEL <= 1'b0;
      last_HADDR <= 32'h0;
    end
    else if(HREADY)
    begin
      last_HTRANS <= HTRANS;
      last_HWRITE <= HWRITE;
      last_HSEL <= HSEL;
      last_HADDR <= HADDR;
    end
  end


  //Write to DATA or CMD register
  assign fifo_sel = last_HTRANS[1] & last_HWRITE & last_HSEL &
                    ((last_HADDR[7:0] == ADDR_DATA) | (last_HADDR[7:0] == ADDR_CMD));

  //Write to CTRL register
  assign ctrl_sel = last_HTRANS[1] & last_HWRITE & last_HSEL &
                    (last_HADDR[7:0] == ADDR_CTRL);

  //If write FIFO is full - wait.
  assign HREADYOUT = ~(fifo_sel & tx_full);

  //FIFO write: {D/C#, byte}; DATA reg -> D/C#=1, CMD reg -> D/C#=0
  assign fifo_wr    = fifo_sel & HREADY;
  assign fifo_wdata = {(last_HADDR[7:0] == ADDR_DATA), HWDATA[7:0]};

  //Control register
  always@ (posedge HCLK, negedge HRESETn)
  begin
    if(!HRESETn)
    begin
      oled_en <= 1'b0;
      irq_en <= 1'b0;
    end
    else if(ctrl_sel & HREADY)
    begin
      oled_en <= HWDATA[0];
      irq_en <= HWDATA[1];
    end
  end

  assign status = {4'b0000, ready, spi_busy, tx_empty, tx_full};

  assign HRDATA = (last_HADDR[7:0] == ADDR_CTRL)   ? {30'h0000_0000, irq_en, oled_en} :
                  (last_HADDR[7:0] == ADDR_STATUS) ? {24'h0000_00, status} :
                                                      32'h0000_0000;

  assign oled_irq = irq_en & ready & tx_empty & ~spi_busy;

  //SPI master source: FIFO when display is ready, otherwise the sequencer
  assign spi_start = ready ? ~tx_empty        : seq_start;
  assign spi_dc_in = ready ? fifo_rdata[8]    : seq_dc;
  assign spi_din   = ready ? fifo_rdata[7:0]  : seq_data;
  assign fifo_rd   = spi_done & ready;

  //Power switch polarity
  assign OLED_VDD  = VDD_ACTIVE_LOW  ? ~vdd_en  : vdd_en;
  assign OLED_VBAT = VBAT_ACTIVE_LOW ? ~vbat_en : vbat_en;
  assign OLED_RES  = res_n;

  //SPI half-period tick generator
  SPICLKGEN #(.DIV(SPI_DIV)) uSPICLKGEN(
    .clk(HCLK),
    .resetn(HRESETn),
    .en(spi_busy),
    .s_tick(s_tick)
  );

  //Write FIFO
  FIFO
   #(.DWIDTH(9), .AWIDTH(6))
	uFIFO_TX
  (
    .clk(HCLK),
    .resetn(HRESETn),
    .rd(fifo_rd),
    .wr(fifo_wr),
    .w_data(fifo_wdata[8:0]),
    .empty(tx_empty),
    .full(tx_full),
    .r_data(fifo_rdata[8:0])
  );

  //SPI master
  OLED_SPI uOLED_SPI(
    .clk(HCLK),
    .resetn(HRESETn),
    .s_tick(s_tick),
    .start(spi_start),
    .dc_in(spi_dc_in),
    .d_in(spi_din[7:0]),
    .busy(spi_busy),
    .done(spi_done),
    .sclk(OLED_SCLK),
    .sdin(OLED_SDIN),
    .dc(OLED_DC)
  );

  //Power / reset / init sequencer
  OLED_CTRL #(
    .CLK_FREQ_MHZ(CLK_FREQ_MHZ),
    .T_VDD_US(T_VDD_US),
    .T_RES_US(T_RES_US),
    .T_VBAT_US(T_VBAT_US),
    .COM_PINS_CFG(COM_PINS_CFG),
    .CLEAR_ON_INIT(CLEAR_ON_INIT)
  ) uOLED_CTRL(
    .clk(HCLK),
    .resetn(HRESETn),
    .enable(oled_en),
    .tx_empty(tx_empty),
    .spi_busy(spi_busy),
    .spi_done(spi_done),
    .seq_start(seq_start),
    .seq_dc(seq_dc),
    .seq_data(seq_data),
    .vdd_en(vdd_en),
    .vbat_en(vbat_en),
    .res_n(res_n),
    .ready(ready)
  );

endmodule
