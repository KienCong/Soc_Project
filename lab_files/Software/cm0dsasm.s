;------------------------------------------------------------------------------------------------------
; Startup file - Smart Elevator Control System (Cortex-M0 DesignStart, ZedBoard)
;
;   IRQ0 = Timer  -> Timer_ISR    (Core/interrupts.c)
;   IRQ1 = UART   -> UART_ISR     (Core/interrupts.c)
;   IRQ2 = OLED   -> not used, never enabled in the NVIC
;   IRQ3 = Switch -> Switch_ISR   (Core/interrupts.c)
;
; Boot sequence:
;   Reset_Handler -> __main (C library: copy RW data, clear ZI data) -> main()
;
; The project must be linked with MicroLIB and soc.sct: the SoC has a single 16 KB block RAM at
; address 0x00000000, there is no memory at 0x20000000.
;------------------------------------------------------------------------------------------------------

				PRESERVE8
				THUMB

;------------------------------------------
; Stack: placed at the top of the block RAM by soc.sct
Stack_Size		EQU		0x00000400

				AREA	STACK, NOINIT, READWRITE, ALIGN=3
Stack_Mem		SPACE	Stack_Size
__initial_sp

;------------------------------------------
; Vector table: must be placed at address 0
				AREA	RESET, DATA, READONLY
				EXPORT	__Vectors
				EXPORT	__initial_sp

				IMPORT	Timer_ISR
				IMPORT	UART_ISR
				IMPORT	Switch_ISR

__Vectors		DCD		__initial_sp					; Initial stack pointer
				DCD		Reset_Handler					; Reset
				DCD		Default_Handler					; NMI
				DCD		HardFault_Handler				; HardFault
				DCD		0
				DCD		0
				DCD		0
				DCD		0
				DCD		0
				DCD		0
				DCD		0
				DCD		Default_Handler					; SVCall
				DCD		0
				DCD		0
				DCD		Default_Handler					; PendSV
				DCD		Default_Handler					; SysTick

				; External interrupts
				DCD		Timer_ISR						; IRQ0  Timer
				DCD		UART_ISR						; IRQ1  UART RX FIFO not empty
				DCD		Default_Handler					; IRQ2  OLED (not enabled)
				DCD		Switch_ISR						; IRQ3  SW0-SW3 changed
				DCD		Default_Handler					; IRQ4
				DCD		Default_Handler					; IRQ5
				DCD		Default_Handler					; IRQ6
				DCD		Default_Handler					; IRQ7
				DCD		Default_Handler					; IRQ8
				DCD		Default_Handler					; IRQ9
				DCD		Default_Handler					; IRQ10
				DCD		Default_Handler					; IRQ11
				DCD		Default_Handler					; IRQ12
				DCD		Default_Handler					; IRQ13
				DCD		Default_Handler					; IRQ14
				DCD		Default_Handler					; IRQ15

				AREA	|.text|, CODE, READONLY

;------------------------------------------
; Reset Handler
Reset_Handler	PROC
				EXPORT	Reset_Handler
				IMPORT	__main
				CPSID	i								; main() enables interrupts when ready
				LDR		R0, =__main
				BX		R0
				ENDP

;------------------------------------------
; A fault stops the system here. LED0-LED3 are all switched on so the
; failure is visible on the board (normal operation lights only one).
HardFault_Handler	PROC
				EXPORT	HardFault_Handler
				LDR		R0, =0x53000000					; GPIO base
				MOVS	R1, #1
				STR		R1, [R0, #4]					; DIR  = output
				MOVS	R1, #0xFF
				STR		R1, [R0, #0]					; DATA = all LEDs on
				B		.
				ENDP

;------------------------------------------
; Any other unexpected exception stops here (easy to see in debugger / ILA)
Default_Handler	PROC
				EXPORT	Default_Handler
				B		.
				ENDP

				ALIGN	4

				END
