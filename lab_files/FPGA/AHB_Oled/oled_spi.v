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

//Write-only SPI master for the SSD1306 (UG-2832HSWEG04) on ZedBoard.
//  4-wire SPI: SCLK, SDIN, D/C#  (CS# is pulled down on the board)
//  Mode 3 (CPOL=1, CPHA=1), MSB first, 8 bits per transfer.
//  SDIN/DC change while SCLK is low and are sampled on the rising edge.

module OLED_SPI(
  input wire clk,
  input wire resetn,
  input wire s_tick,        //SPI half-period tick
  input wire start,         //start a transfer (sampled in idle state)
  input wire dc_in,         //1 = display data, 0 = command
  input wire [7:0] d_in,    //byte to send

  output wire busy,         //transfer in progress
  output reg done,          //transfer finished (1 cycle pulse)
  output wire sclk,
  output wire sdin,
  output wire dc
  );

//STATE DEFINES
  localparam [1:0] idle_st = 2'b00;
  localparam [1:0] low_st  = 2'b01;
  localparam [1:0] high_st = 2'b11;
  localparam [1:0] stop_st = 2'b10;

//Internal Signals
  reg [1:0] current_state;
  reg [1:0] next_state;
  reg [2:0] count_reg;      //bit counter
  reg [2:0] count_next;
  reg [7:0] data_reg;       //shift register
  reg [7:0] data_next;
  reg dc_reg;
  reg dc_next;
  reg sclk_reg;
  reg sclk_next;
  reg sdin_reg;
  reg sdin_next;

//State Machine
  always @ (posedge clk, negedge resetn)
  begin
    if(!resetn)
      begin
        current_state <= idle_st;
        count_reg <= 0;
        data_reg <= 0;
        dc_reg <= 1'b0;
        sclk_reg <= 1'b1;
        sdin_reg <= 1'b0;
      end
    else
      begin
        current_state <= next_state;
        count_reg <= count_next;
        data_reg <= data_next;
        dc_reg <= dc_next;
        sclk_reg <= sclk_next;
        sdin_reg <= sdin_next;
      end
  end

//Next State Logic
  always @*
  begin
    next_state = current_state;
    count_next = count_reg;
    data_next = data_reg;
    dc_next = dc_reg;
    sclk_next = sclk_reg;
    sdin_next = sdin_reg;
    done = 1'b0;

    case(current_state)
      idle_st:
        if(start)
          begin
            next_state = low_st;
            data_next = {d_in[6:0], 1'b0};
            sdin_next = d_in[7];        //MSB first
            dc_next = dc_in;
            count_next = 0;
            sclk_next = 1'b0;
          end

      low_st:                           //SCLK low, data stable
        if(s_tick)
          begin
            sclk_next = 1'b1;           //rising edge: SSD1306 samples SDIN
            next_state = high_st;
          end

      high_st:
        if(s_tick)
          if(count_reg == 7)            //8 data bits
            next_state = stop_st;
          else
            begin
              count_next = count_reg + 1'b1;
              sclk_next = 1'b0;
              sdin_next = data_reg[7];
              data_next = {data_reg[6:0], 1'b0};
              next_state = low_st;
            end

      stop_st:                          //hold time after last rising edge
        if(s_tick)
          begin
            next_state = idle_st;
            done = 1'b1;
          end
    endcase
  end

  assign busy = (current_state != idle_st);
  assign sclk = sclk_reg;
  assign sdin = sdin_reg;
  assign dc   = dc_reg;

endmodule
