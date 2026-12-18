#include "stm32f1xx.h"
extern int main(void);
extern void ADC1_2_IRQHandler(void);
extern uint32_t __bss_start__, __bss_end__, __data_start__, __data_end__, __data_load__;
void reset(void)
{
    uint32_t *source = &__data_load__;
    for (uint32_t *dest = &__data_start__; dest < &__data_end__; ++dest)
        *dest = *source++;
    for (uint32_t *dest = &__bss_start__; dest < &__bss_end__; ++dest)
        *dest = 0;
    main();
    for (;;) {}
}
__attribute__((section(".vectors"), used))
const uintptr_t vectors[16 + 19] = {
    [0] = 0x20005000,
    [1] = (uintptr_t)reset,
    [16 + 18] = (uintptr_t)ADC1_2_IRQHandler
};
