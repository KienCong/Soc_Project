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

//OLED power / reset / initialisation sequencer (SSD1306, 128x32).
//
//Power-up (enable = 1)                      Power-down (enable = 0)
//  1. VDD on, RES# low, wait T_VDD_US         1. send 0xAE (display off)
//  2. RES# high, wait T_RES_US                2. VBAT off, wait T_VBAT_US
//  3. send pre-VBAT commands (AE,8D,14,D9,F1) 3. VDD off, RES# low
//  4. VBAT on, wait T_VBAT_US
//  5. send post-VBAT commands (contrast, remap, addressing window ...)
//  6. clear 512 bytes of GDDRAM (optional)
//  7. send A4, A6, AF (display on)  ->  ready = 1
//
//While ready = 0 this block owns the SPI master, when ready = 1 the
//master is driven by the AHB write FIFO.

module OLED_CTRL #(
  parameter CLK_FREQ_MHZ = 100,
  parameter T_VDD_US     = 1000,
  parameter T_RES_US     = 1000,
  parameter T_VBAT_US    = 100000,
  parameter [7:0] COM_PINS_CFG = 8'h02,
  parameter CLEAR_ON_INIT = 1
)(
  input wire clk,
  input wire resetn,
  input wire enable,          //1 = power up + init, 0 = power down
  input wire tx_empty,        //AHB write FIFO empty
  input wire spi_busy,
  input wire spi_done,

  output wire seq_start,      //request to SPI master
  output wire seq_dc,
  output wire [7:0] seq_data,

  output wire vdd_en,         //logic 1 = switch on (polarity fixed in top)
  output wire vbat_en,
  output wire res_n,          //OLED RES# level (0 = reset)
  output wire ready           //display initialised, FIFO path active
  );

//STATE DEFINES
  localparam [3:0] off_st     = 4'd0;
  localparam [3:0] vdd_st     = 4'd1;
  localparam [3:0] res_st     = 4'd2;
  localparam [3:0] send_st    = 4'd3;
  localparam [3:0] wait_st    = 4'd4;
  localparam [3:0] vbat_st    = 4'd5;
  localparam [3:0] ready_st   = 4'd6;
  localparam [3:0] pd_vbat_st = 4'd7;
  localparam [3:0] pd_vdd_st  = 4'd8;

  localparam [2:0] ph_pre  = 3'd0;
  localparam [2:0] ph_post = 3'd1;
  localparam [2:0] ph_clr  = 3'd2;
  localparam [2:0] ph_fin  = 3'd3;
  localparam [2:0] ph_off  = 3'd4;

  //Command ROM index map
  localparam [4:0] IDX_PRE_LAST   = 5'd4;
  localparam [4:0] IDX_POST_FIRST = 5'd5;
  localparam [4:0] IDX_ADDR_LAST  = 5'd25;
  localparam [4:0] IDX_FIN_FIRST  = 5'd26;
  localparam [4:0] IDX_FIN_LAST   = 5'd28;

//Command ROM
  function [7:0] init_rom;
    input [4:0] idx;
    begin
      case(idx)
        5'd0:  init_rom = 8'hAE;          //display off
        5'd1:  init_rom = 8'h8D;          //charge pump setting
        5'd2:  init_rom = 8'h14;          //  enable charge pump
        5'd3:  init_rom = 8'hD9;          //pre-charge period
        5'd4:  init_rom = 8'hF1;
        //---- VBAT on + 100ms here ----
        5'd5:  init_rom = 8'h81;          //contrast
        5'd6:  init_rom = 8'h7F;
        5'd7:  init_rom = 8'hA8;          //multiplex ratio
        5'd8:  init_rom = 8'h1F;          //  32 rows
        5'd9:  init_rom = 8'hD3;          //display offset
        5'd10: init_rom = 8'h00;
        5'd11: init_rom = 8'h40;          //start line = 0
        5'd12: init_rom = 8'hA1;          //segment remap
        5'd13: init_rom = 8'hC8;          //COM scan direction remapped
        5'd14: init_rom = 8'hDA;          //COM pins hardware config
        5'd15: init_rom = COM_PINS_CFG;
        5'd16: init_rom = 8'hD5;          //oscillator frequency
        5'd17: init_rom = 8'h80;
        5'd18: init_rom = 8'h20;          //memory addressing mode
        5'd19: init_rom = 8'h00;          //  horizontal
        5'd20: init_rom = 8'h21;          //column address range
        5'd21: init_rom = 8'h00;
        5'd22: init_rom = 8'h7F;
        5'd23: init_rom = 8'h22;          //page address range
        5'd24: init_rom = 8'h00;
        5'd25: init_rom = 8'h03;
        //---- optional GDDRAM clear here ----
        5'd26: init_rom = 8'hA4;          //resume from RAM content
        5'd27: init_rom = 8'hA6;          //normal (non-inverted)
        5'd28: init_rom = 8'hAF;          //display on
        default: init_rom = 8'hAE;
      endcase
    end
  endfunction

//Internal Signals
  reg [3:0] current_state;
  reg [3:0] next_state;
  reg [2:0] phase_reg;
  reg [2:0] phase_next;
  reg [4:0] idx_reg;
  reg [4:0] idx_next;
  reg [8:0] clr_reg;        //GDDRAM clear byte counter (0..511)
  reg [8:0] clr_next;
  reg [19:0] delay_reg;     //delay in microseconds
  reg [19:0] delay_next;
  reg vdd_reg;
  reg vdd_next;
  reg vbat_reg;
  reg vbat_next;
  reg res_reg;
  reg res_next;
  reg seq_start_r;

  //1us time base
  reg [7:0] us_cnt;
  wire us_tick;

  assign us_tick = (us_cnt == CLK_FREQ_MHZ-1);

  always @ (posedge clk, negedge resetn)
  begin
    if(!resetn)
      us_cnt <= 0;
    else if(us_tick)
      us_cnt <= 0;
    else
      us_cnt <= us_cnt + 1'b1;
  end

//State Machine
  always @ (posedge clk, negedge resetn)
  begin
    if(!resetn)
      begin
        current_state <= off_st;
        phase_reg <= ph_pre;
        idx_reg <= 0;
        clr_reg <= 0;
        delay_reg <= 0;
        vdd_reg <= 1'b0;
        vbat_reg <= 1'b0;
        res_reg <= 1'b0;
      end
    else
      begin
        current_state <= next_state;
        phase_reg <= phase_next;
        idx_reg <= idx_next;
        clr_reg <= clr_next;
        delay_reg <= delay_next;
        vdd_reg <= vdd_next;
        vbat_reg <= vbat_next;
        res_reg <= res_next;
      end
  end

//Next State Logic
  always @*
  begin
    next_state = current_state;
    phase_next = phase_reg;
    idx_next = idx_reg;
    clr_next = clr_reg;
    delay_next = (us_tick && (delay_reg != 0)) ? delay_reg - 1'b1 : delay_reg;
    vdd_next = vdd_reg;
    vbat_next = vbat_reg;
    res_next = res_reg;
    seq_start_r = 1'b0;

    case(current_state)
      off_st:
        if(enable)
          begin
            vdd_next = 1'b1;
            delay_next = T_VDD_US;
            next_state = vdd_st;
          end

      vdd_st:                               //VDD on, RES# still low
        if(delay_reg == 0)
          begin
            res_next = 1'b1;
            delay_next = T_RES_US;
            next_state = res_st;
          end

      res_st:                               //RES# released
        if(delay_reg == 0)
          begin
            phase_next = ph_pre;
            idx_next = 0;
            next_state = send_st;
          end

      send_st:                              //issue one byte when SPI is free
        if(!spi_busy)
          begin
            seq_start_r = 1'b1;
            next_state = wait_st;
          end

      wait_st:
        if(spi_done)
          case(phase_reg)
            ph_pre:
              if(idx_reg == IDX_PRE_LAST)
                begin
                  vbat_next = 1'b1;
                  delay_next = T_VBAT_US;
                  phase_next = ph_post;
                  idx_next = IDX_POST_FIRST;
                  next_state = vbat_st;
                end
              else
                begin
                  idx_next = idx_reg + 1'b1;
                  next_state = send_st;
                end

            ph_post:
              begin
                if(idx_reg == IDX_ADDR_LAST)
                  begin
                    if(CLEAR_ON_INIT != 0)
                      begin
                        phase_next = ph_clr;
                        clr_next = 0;
                      end
                    else
                      begin
                        phase_next = ph_fin;
                        idx_next = IDX_FIN_FIRST;
                      end
                  end
                else
                  idx_next = idx_reg + 1'b1;
                next_state = send_st;
              end

            ph_clr:
              begin
                if(clr_reg == 9'd511)
                  begin
                    phase_next = ph_fin;
                    idx_next = IDX_FIN_FIRST;
                  end
                else
                  clr_next = clr_reg + 1'b1;
                next_state = send_st;
              end

            ph_fin:
              if(idx_reg == IDX_FIN_LAST)
                next_state = ready_st;
              else
                begin
                  idx_next = idx_reg + 1'b1;
                  next_state = send_st;
                end

            ph_off:                         //display-off sent, now cut VBAT
              begin
                vbat_next = 1'b0;
                delay_next = T_VBAT_US;
                next_state = pd_vbat_st;
              end

            default: next_state = off_st;
          endcase

      vbat_st:                              //wait for VBAT to settle
        if(delay_reg == 0)
          next_state = send_st;

      ready_st:                             //FIFO owns the SPI master
        if(!enable && !spi_busy && tx_empty)
          begin
            phase_next = ph_off;
            idx_next = 0;                   //ROM[0] = 0xAE
            next_state = send_st;
          end

      pd_vbat_st:
        if(delay_reg == 0)
          begin
            vdd_next = 1'b0;
            res_next = 1'b0;
            delay_next = T_VDD_US;
            next_state = pd_vdd_st;
          end

      pd_vdd_st:
        if(delay_reg == 0)
          next_state = off_st;

      default: next_state = off_st;
    endcase
  end

  assign seq_start = seq_start_r;
  assign seq_dc    = (phase_reg == ph_clr);
  assign seq_data  = (phase_reg == ph_clr) ? 8'h00 : init_rom(idx_reg);

  assign vdd_en  = vdd_reg;
  assign vbat_en = vbat_reg;
  assign res_n   = res_reg;
  assign ready   = (current_state == ready_st);

endmodule
