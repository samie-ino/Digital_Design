
#include <stdint.h>

// Base Configurations
#define GPIOA_BASE 0x50000000
#define RCC_BASE   0x40021000
#define ADC_BASE   0x40012400
#define TIM3_BASE  0x40000400

// GPIO Register Definitions
#define GPIOA_MODER (*(volatile uint32_t *)(GPIOA_BASE + 0x00))
#define GPIOA_AFRL  (*(volatile uint32_t *)(GPIOA_BASE + 0x20))

// RCC Register Definitions
#define RCC_IOPENR  (*(volatile uint32_t *)(RCC_BASE + 0x34))
#define RCC_APBENR1 (*(volatile uint32_t *)(RCC_BASE + 0x3C))
#define RCC_APBENR2 (*(volatile uint32_t *)(RCC_BASE + 0x40))

// ADC Register Definitions
#define ADC_ISR     (*(volatile uint32_t *)(ADC_BASE + 0x00))
#define ADC_CR      (*(volatile uint32_t *)(ADC_BASE + 0x08))
#define ADC_CFGR1   (*(volatile uint32_t *)(ADC_BASE + 0x0C))
#define ADC_SMPR    (*(volatile uint32_t *)(ADC_BASE + 0x14))
#define ADC_CHSELR  (*(volatile uint32_t *)(ADC_BASE + 0x28))
#define ADC_DR      (*(volatile uint32_t *)(ADC_BASE + 0x40))

// TIM3 Register Definitions
#define TIM3_CR1    (*(volatile uint32_t *)(TIM3_BASE + 0x00))
#define TIM3_EGR    (*(volatile uint32_t *)(TIM3_BASE + 0x14))
#define TIM3_CCMR1  (*(volatile uint32_t *)(TIM3_BASE + 0x18))
#define TIM3_CCER   (*(volatile uint32_t *)(TIM3_BASE + 0x20))
#define TIM3_PSC    (*(volatile uint32_t *)(TIM3_BASE + 0x28))
#define TIM3_ARR    (*(volatile uint32_t *)(TIM3_BASE + 0x2C))
#define TIM3_CCR1   (*(volatile uint32_t *)(TIM3_BASE + 0x34))

int main(void)
{
    // Store ADC result and PWM pulse width
    volatile uint32_t result = 0;
    uint32_t pulse_width = 1500;

    // -----------------------------------
    // GPIO CONFIGURATION
    // -----------------------------------

    // Enable GPIOA clock
    RCC_IOPENR |= (1U << 0);

    // Configure PA5 (A3) as analog input
    // Joystick X-axis connects to A3
    // MODER5 bits 11:10 = 11
    GPIOA_MODER &= ~(3U << 10);
    GPIOA_MODER |=  (3U << 10);

    // Configure PA6 (A6) as alternate function
    // Oscilloscope probe connects to A6
    // MODER6 bits 13:12 = 10
    GPIOA_MODER &= ~(3U << 12);
    GPIOA_MODER |=  (2U << 12);

    // Select AF1 for PA6 (TIM3_CH1)
    GPIOA_AFRL &= ~(0xFU << 24);
    GPIOA_AFRL |=  (1U << 24);

    // -----------------------------------
    // TIM3 PWM CONFIGURATION
    // -----------------------------------

    // Enable TIM3 clock
    RCC_APBENR1 |= (1U << 1);

    // Stop timer before configuration
    TIM3_CR1 = 0;

    // Prescaler:
    // 16 MHz / 16 = 1 MHz
    // Each timer count = 1 microsecond
    TIM3_PSC = 15;

    // PWM period = 20 ms
    TIM3_ARR = 19999;

    // Initial pulse width = 1.5 ms
    TIM3_CCR1 = 1500;

    // Configure Channel 1 as PWM Mode 1
    // CC1S = 00 (output)
    // OC1M = 110 (PWM Mode 1)
    // OC1PE = 1 (compare preload)
    TIM3_CCMR1 = (6U << 4) | (1U << 3);

    // Enable Channel 1 output
    // Active-high PWM
    TIM3_CCER = (1U << 0);

    // Enable auto-reload preload
    TIM3_CR1 |= (1U << 7);

    // Generate update event
    TIM3_EGR = (1U << 0);

    // Start TIM3
    TIM3_CR1 |= (1U << 0);

    // -----------------------------------
    // ADC CONFIGURATION
    // -----------------------------------

    // Enable ADC clock
    RCC_APBENR2 |= (1U << 20);

    // Enable ADC voltage regulator
    // ADVREGEN = bit 28
    ADC_CR |= (1U << 28);

    // Wait for regulator startup
    // At least 20 microseconds
    for (volatile uint32_t i = 0; i < 1000; i++)
    {
        __asm volatile ("nop");
    }

    // Run ADC calibration
    // ADCAL = bit 31
    ADC_CR |= (1U << 31);

    // Wait until calibration finishes
    while (ADC_CR & (1U << 31))
    {
    }

    // Configure 12-bit resolution
    // RES bits 4:3 = 00
    ADC_CFGR1 &= ~(3U << 3);

    // Set right alignment
    // ALIGN = bit 5 = 0
    ADC_CFGR1 &= ~(1U << 5);

    // Use channel-selection bitmask mode
    ADC_CFGR1 &= ~(1U << 21);

    // Configure longer sampling time
    ADC_SMPR = (7U << 0);

    // Select ADC channel 5 (PA5 / A3)
    ADC_CHSELR = (1U << 5);

    // Clear ADC ready flag
    ADC_ISR = (1U << 0);

    // Enable ADC
    ADC_CR |= (1U << 0);

    // Wait until ADC is ready
    while (!(ADC_ISR & (1U << 0)))
    {
    }

    // -----------------------------------
    // MAIN LOOP
    // -----------------------------------

    while (1)
    {
        // Start ADC conversion
        ADC_CR |= (1U << 2);

        // Wait until conversion completes
        // EOC = bit 2
        while (!(ADC_ISR & (1U << 2)))
        {
        }

        // Read 12-bit ADC result
        // Range: 0 to 4095
        result = ADC_DR & 0x0FFF;

        // Convert ADC value to PWM pulse width
        // Minimum = 1000 us (1 ms)
        // Center  = 1500 us (1.5 ms)
        // Maximum = 2000 us (2 ms)
        pulse_width = 1000U + (result * 1000U) / 4095U;

        // Update TIM3 Channel 1 pulse width
        // PWM period remains 20 ms
        TIM3_CCR1 = pulse_width;
    }
}

