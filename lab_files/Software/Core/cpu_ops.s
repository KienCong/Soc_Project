;------------------------------------------------------------------------------------------------------
; Cortex-M0 instructions that have no C equivalent. Prototypes are in cpu_ops.h
;------------------------------------------------------------------------------------------------------

				PRESERVE8
				THUMB

				AREA	|.text|, CODE, READONLY

;------------------------------------------
; void cpu_irq_enable(void)
cpu_irq_enable	PROC
				EXPORT	cpu_irq_enable
				CPSIE	i
				ISB										; let a pending interrupt run now
				BX		LR
				ENDP

;------------------------------------------
; void cpu_irq_disable(void)
cpu_irq_disable	PROC
				EXPORT	cpu_irq_disable
				CPSID	i
				BX		LR
				ENDP

;------------------------------------------
; void cpu_wait_for_irq(void)
; Sleep until an interrupt is pending. It also wakes up while interrupts are
; masked, so the caller can test for work and go to sleep without a race.
cpu_wait_for_irq	PROC
				EXPORT	cpu_wait_for_irq
				DSB
				WFI
				BX		LR
				ENDP

				ALIGN	4

				END
