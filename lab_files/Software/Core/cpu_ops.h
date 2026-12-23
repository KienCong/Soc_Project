/* Cortex-M0 helper instructions, implemented in cpu_ops.s */
#ifndef CPU_OPS_H
#define CPU_OPS_H

void cpu_irq_enable(void);
void cpu_irq_disable(void);
void cpu_wait_for_irq(void);

#endif
