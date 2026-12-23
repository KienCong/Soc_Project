;------------------------------------------------------------------------------------------------------
; Startup file for interrupt test
;   IRQ0 = Timer  -> Timer_ISR   (C, main_irq.c)
;   IRQ1 = UART   -> not used
;   IRQ2 = OLED   -> not used
;   IRQ3 = Switch -> Switch_ISR  (C, main_irq.c)
;------------------------------------------------------------------------------------------------------

				PRESERVE8
				THUMB

				AREA	RESET, DATA, READONLY			; First 32 WORDS is VECTOR TABLE
				EXPORT 	__Vectors

				IMPORT	Timer_ISR
				IMPORT	Switch_ISR

__Vectors		DCD		0x00003FFC						; initial stack pointer
				DCD		Reset_Handler					; Reset
				DCD		Default_Handler					; NMI
				DCD		Default_Handler					; HardFault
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

				; External Interrupts
				DCD		Timer_ISR						; IRQ0
				DCD		Default_Handler					; IRQ1 (UART, not enabled)
				DCD		Default_Handler					; IRQ2 (OLED, not enabled)
				DCD		Switch_ISR						; IRQ3
				DCD		0
				DCD		0
				DCD		0
				DCD		0
				DCD		0
				DCD		0
				DCD		0
				DCD		0
				DCD		0
				DCD		0
				DCD		0
				DCD		0

				AREA |.text|, CODE, READONLY

;------------------------------------------
; Reset Handler: jump to C main()
Reset_Handler	PROC
				GLOBAL Reset_Handler
				ENTRY
				IMPORT	main
				LDR		R0, =main
				BX		R0
				ENDP

;------------------------------------------
; Any unexpected exception stops here (easy to see in debugger)
Default_Handler	PROC
				B		.
				ENDP

				ALIGN	4

				END