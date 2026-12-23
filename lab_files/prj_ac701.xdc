# Artix 7 AC701 Pin Assignments
############################
# On-board Slide Switches  #
############################
set_property -dict { PACKAGE_PIN F22 IOSTANDARD LVCMOS33 } [get_ports { sw[0] }];
set_property -dict { PACKAGE_PIN G22 IOSTANDARD LVCMOS33 } [get_ports { sw[1] }];
set_property -dict { PACKAGE_PIN H22 IOSTANDARD LVCMOS33 } [get_ports { sw[2] }];
set_property -dict { PACKAGE_PIN F21 IOSTANDARD LVCMOS33 } [get_ports { sw[3] }];
set_property -dict { PACKAGE_PIN H19 IOSTANDARD LVCMOS33 } [get_ports { sw[4] }];
set_property -dict { PACKAGE_PIN H18 IOSTANDARD LVCMOS33 } [get_ports { sw[5] }];
set_property -dict { PACKAGE_PIN H17 IOSTANDARD LVCMOS33 } [get_ports { sw[6] }];
set_property -dict { PACKAGE_PIN M15 IOSTANDARD LVCMOS33 } [get_ports { sw[7] }];

set_property -dict { PACKAGE_PIN P16   IOSTANDARD LVCMOS33 } [get_ports { RESET }]; #CPU_Reset
set_property -dict { PACKAGE_PIN Y9   IOSTANDARD LVCMOS33 } [get_ports { CLK }]; #USER_CLOCK_P = 156.25 MHz
create_clock -add -name sys_clk_pin -period 10.00 -waveform {0 5} [get_ports CLK]
############################
# On-board led             #
############################
set_property -dict { PACKAGE_PIN T22   IOSTANDARD LVCMOS33 } [get_ports { LED[0] }];
set_property -dict { PACKAGE_PIN T21   IOSTANDARD LVCMOS33 } [get_ports { LED[1] }];
set_property -dict { PACKAGE_PIN U22   IOSTANDARD LVCMOS33 } [get_ports { LED[2] }];
set_property -dict { PACKAGE_PIN U21   IOSTANDARD LVCMOS33 } [get_ports { LED[3] }];

set_property -dict { PACKAGE_PIN V22   IOSTANDARD LVCMOS33 } [get_ports { LED[4] }]; #PMOD_0
set_property -dict { PACKAGE_PIN W22   IOSTANDARD LVCMOS33 } [get_ports { LED[5] }]; #PMOD_1
set_property -dict { PACKAGE_PIN U19   IOSTANDARD LVCMOS33 } [get_ports { LED[6] }]; #PMOD_2
set_property -dict { PACKAGE_PIN U14   IOSTANDARD LVCMOS33 } [get_ports { LED[7] }]; #PMOD_3

set_property -dict { PACKAGE_PIN Y11   IOSTANDARD LVCMOS33 } [get_ports { RsRx }]; #PMOD_0 (JA1)
set_property -dict { PACKAGE_PIN AA11   IOSTANDARD LVCMOS33 } [get_ports { RsTx }]; #PMOD_1 (JA2)
#set_property -dict { PACKAGE_PIN R22   IOSTANDARD LVCMOS33 } [get_ports { LED[6] }]; #PMOD_2
#set_property -dict { PACKAGE_PIN T23   IOSTANDARD LVCMOS33 } [get_ports { LED[7] }]; #PMOD_3

############################
# On-board OLED (UG-2832HSWEG04, bank 13 = 3.3V)
############################
set_property -dict { PACKAGE_PIN U12   IOSTANDARD LVCMOS33 } [get_ports { OLED_VDD }];
set_property -dict { PACKAGE_PIN U11   IOSTANDARD LVCMOS33 } [get_ports { OLED_VBAT }];
set_property -dict { PACKAGE_PIN U9    IOSTANDARD LVCMOS33 } [get_ports { OLED_RES }];
set_property -dict { PACKAGE_PIN U10   IOSTANDARD LVCMOS33 } [get_ports { OLED_DC }];
set_property -dict { PACKAGE_PIN AB12  IOSTANDARD LVCMOS33 } [get_ports { OLED_SCLK }];
set_property -dict { PACKAGE_PIN AA12  IOSTANDARD LVCMOS33 } [get_ports { OLED_SDIN }];
