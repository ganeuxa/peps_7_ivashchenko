#define ADC_CHANNEL 4U
#define USE_ADC_INTERRUPT 0U
#define AVERAGING 1U
#include "stm32f1xx.h"
#include <stdbool.h>

#ifndef VREF_MV
#define VREF_MV 3300UL
#endif
#define TIMEOUT 100000UL

#if USE_ADC_INTERRUPT
static volatile uint16_t adc_sample;
static volatile bool adc_ready;
#endif

static void Clock_HSI8_Init(void)
{
    RCC->CR |= RCC_CR_HSION;
    while (!(RCC->CR & RCC_CR_HSIRDY)) {}
    RCC->CFGR &= ~RCC_CFGR_SW;
    while (RCC->CFGR & RCC_CFGR_SWS) {}
    RCC->CFGR &= ~(RCC_CFGR_HPRE | RCC_CFGR_PPRE1 |
                   RCC_CFGR_PPRE2 | RCC_CFGR_ADCPRE);
    SystemCoreClockUpdate();
}

static void USART1_Init(void)
{
    GPIOA->CRH = (GPIOA->CRH & ~(15U << 4)) | (11U << 4);
    USART1->BRR = 0x0341U;
    USART1->CR1 = USART_CR1_UE | USART_CR1_TE;
}

static void USART1_Char(char c)
{
    while (!(USART1->SR & USART_SR_TXE)) {}
    USART1->DR = (uint8_t)c;
}

static void USART1_String(const char *s)
{
    while (*s) USART1_Char(*s++);
}

static void USART1_UInt(uint32_t n)
{
    char digits[10];
    unsigned count = 0;
    do {
        digits[count++] = '0' + n % 10U;
        n /= 10U;
    } while (n);
    while (count) USART1_Char(digits[--count]);
}

static bool wait_clear(volatile uint32_t *reg, uint32_t mask)
{
    for (uint32_t t = TIMEOUT; t; --t)
        if (!(*reg & mask)) return true;
    return false;
}

static bool ADC1_Init(void)
{
    GPIOA->CRL &= ~(15U << (4U * ADC_CHANNEL));
    ADC1->SMPR2 = 7U << (3U * ADC_CHANNEL);
    ADC1->SQR1 = 0;
    ADC1->SQR3 = ADC_CHANNEL;
    ADC1->CR2 = ADC_CR2_ADON | ADC_CR2_EXTSEL | ADC_CR2_EXTTRIG;
    for (unsigned i = 0; i < 80; ++i) __NOP();
    ADC1->CR2 |= ADC_CR2_RSTCAL;
    if (!wait_clear(&ADC1->CR2, ADC_CR2_RSTCAL)) return false;
    ADC1->CR2 |= ADC_CR2_CAL;
    if (!wait_clear(&ADC1->CR2, ADC_CR2_CAL)) return false;
#if USE_ADC_INTERRUPT
    NVIC_ClearPendingIRQ(ADC1_2_IRQn);
    NVIC_EnableIRQ(ADC1_2_IRQn);
    ADC1->CR1 = ADC_CR1_EOCIE;
    __enable_irq();
#endif
    return true;
}

void ADC1_2_IRQHandler(void)
{
#if USE_ADC_INTERRUPT
    if (ADC1->SR & ADC_SR_EOC) {
        adc_sample = (uint16_t)ADC1->DR;
        adc_ready = true;
    }
#endif
}

static bool ADC1_Read(uint16_t *value)
{
#if USE_ADC_INTERRUPT
    adc_ready = false;
#endif
    ADC1->CR2 |= ADC_CR2_SWSTART;
    for (uint32_t t = TIMEOUT; t; --t) {
#if USE_ADC_INTERRUPT
        if (adc_ready) {
            *value = adc_sample;
            return true;
        }
#else
        if (ADC1->SR & ADC_SR_EOC) {
            *value = (uint16_t)ADC1->DR;
            return true;
        }
#endif
    }
    return false;
}

int main(void)
{
    Clock_HSI8_Init();
    RCC->APB2ENR |= RCC_APB2ENR_IOPAEN | RCC_APB2ENR_ADC1EN |
                   RCC_APB2ENR_USART1EN;
    USART1_Init();
    if (!ADC1_Init()) {
        USART1_String("ADC INIT ERROR\r\n");
        for (;;) {}
    }
#if AVERAGING
    static uint16_t window[16];
    uint32_t sum = 0;
    unsigned index = 0;
    unsigned filled = 0;
#endif
    for (;;) {
        uint16_t code;
        if (!ADC1_Read(&code)) {
            USART1_String("ADC TIMEOUT\r\n");
        } else {
#if AVERAGING
            sum -= window[index];
            window[index] = code;
            sum += code;
            index = (index + 1U) % 16U;
            if (filled < 16U) ++filled;
            if (filled == 16U) {
                USART1_String("RAW=");
                USART1_UInt(code);
                USART1_String(" AVG16=");
                USART1_UInt((sum + 8U) / 16U);
                USART1_String("\r\n");
            }
#else
            USART1_String("ADC=");
            USART1_UInt(code);
            USART1_String(" U=");
            USART1_UInt((code * VREF_MV + 2047U) / 4095U);
            USART1_String(" mV\r\n");
#endif
        }
        for (unsigned i = 0; i < 160000U; ++i) __NOP();
    }
}

