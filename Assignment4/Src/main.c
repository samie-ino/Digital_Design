
#include <stdint.h>

/* Register addresses */
#define RCC_BASE       0x40021000U
#define GPIOB_BASE     0x50000400U
#define I2C1_BASE      0x40005400U

#define RCC_IOPENR     (*(volatile uint32_t *)(RCC_BASE + 0x34U))
#define RCC_APBENR1    (*(volatile uint32_t *)(RCC_BASE + 0x3CU))

#define GPIOB_MODER    (*(volatile uint32_t *)(GPIOB_BASE + 0x00U))
#define GPIOB_OTYPER   (*(volatile uint32_t *)(GPIOB_BASE + 0x04U))
#define GPIOB_AFRH     (*(volatile uint32_t *)(GPIOB_BASE + 0x24U))

#define I2C_CR1        (*(volatile uint32_t *)(I2C1_BASE + 0x00U))
#define I2C_CR2        (*(volatile uint32_t *)(I2C1_BASE + 0x04U))
#define I2C_TIMINGR    (*(volatile uint32_t *)(I2C1_BASE + 0x10U))
#define I2C_ISR        (*(volatile uint32_t *)(I2C1_BASE + 0x18U))
#define I2C_ICR        (*(volatile uint32_t *)(I2C1_BASE + 0x1CU))
#define I2C_RXDR       (*(volatile uint32_t *)(I2C1_BASE + 0x24U))
#define I2C_TXDR       (*(volatile uint32_t *)(I2C1_BASE + 0x28U))

/* SysTick */
#define SYST_CSR       (*(volatile uint32_t *)0xE000E010U)
#define SYST_RVR       (*(volatile uint32_t *)0xE000E014U)
#define SYST_CVR       (*(volatile uint32_t *)0xE000E018U)

/* I2C bits */
#define I2C_PE         (1U << 0)
#define I2C_RD_WRN     (1U << 10)
#define I2C_START      (1U << 13)
#define I2C_AUTOEND    (1U << 25)

#define I2C_TXIS       (1U << 1)
#define I2C_RXNE       (1U << 2)
#define I2C_NACKF      (1U << 4)
#define I2C_STOPF      (1U << 5)
#define I2C_TC         (1U << 6)
#define I2C_BERR       (1U << 8)
#define I2C_ARLO       (1U << 9)
#define I2C_BUSY       (1U << 15)

/* Device addresses */
#define MCP_ADDR       0x20
#define TC74_ADDR      0x4C

/* MCP23017 registers */
#define MCP_IODIRA     0x00
#define MCP_IODIRB     0x01
#define MCP_GPIOB      0x13
#define MCP_OLATA      0x14
#define MCP_OLATB      0x15

/* TC74 registers */
#define TC74_TEMP      0x00
#define TC74_CONFIG    0x01

/*
 * GPA0-GPA6: first digit
 * GPA3 = E, GPA4 = D
 * GPA7: input
 * GPB0: button
 * GPB1-GPB7: second digit
 *
 * Common anode: LOW = ON
 */

volatile uint32_t milliseconds = 0;

void SysTick_Handler(void)
{
    milliseconds++;
}

void systick_init(void)
{
    SYST_CSR = 0;
    SYST_RVR = 16000U - 1U;
    SYST_CVR = 0;

    SYST_CSR = (1U << 2) |
               (1U << 1) |
               (1U << 0);
}

void wait_ms(uint32_t ms)
{
    uint32_t start = milliseconds;

    while ((milliseconds - start) < ms)
    {
    }
}

/* PB8 = SCL, PB9 = SDA */
void i2c_init(void)
{
    RCC_IOPENR |= (1U << 1);
    RCC_APBENR1 |= (1U << 21);

    /* Alternate-function mode */
    GPIOB_MODER &= ~((3U << 16) |
                     (3U << 18));

    GPIOB_MODER |= (2U << 16) |
                   (2U << 18);

    /* Open-drain */
    GPIOB_OTYPER |= (1U << 8) |
                    (1U << 9);

    /* AF6 */
    GPIOB_AFRH &= ~((15U << 0) |
                    (15U << 4));

    GPIOB_AFRH |= (6U << 0) |
                  (6U << 4);

    I2C_CR1 &= ~I2C_PE;

    /* 16 MHz I2C clock */
    I2C_TIMINGR = 0x00303D5B;

    I2C_CR1 |= I2C_PE;
}

/* Write to an I2C register */
int i2c_write(uint8_t address, uint8_t reg, uint8_t data)
{
    uint32_t timeout = 100000;

    while (I2C_ISR & I2C_BUSY)
    {
        if (--timeout == 0)
            return 0;
    }

    I2C_ICR = (1U << 5) |
              (1U << 4) |
              (1U << 8) |
              (1U << 9);

    I2C_CR2 = ((uint32_t)address << 1) |
              (2U << 16) |
              I2C_AUTOEND |
              I2C_START;

    uint8_t bytes[2] = {reg, data};

    for (int i = 0; i < 2; i++)
    {
        timeout = 100000;

        while (!(I2C_ISR & I2C_TXIS))
        {
            if (I2C_ISR &
                (I2C_NACKF | I2C_BERR | I2C_ARLO))
                return 0;

            if (--timeout == 0)
                return 0;
        }

        I2C_TXDR = bytes[i];
    }

    timeout = 100000;

    while (!(I2C_ISR & I2C_STOPF))
    {
        if (I2C_ISR &
            (I2C_NACKF | I2C_BERR | I2C_ARLO))
            return 0;

        if (--timeout == 0)
            return 0;
    }

    I2C_ICR = (1U << 5);

    return 1;
}

/* Read one byte using repeated START */
int i2c_read(uint8_t address, uint8_t reg, uint8_t *data)
{
    uint32_t timeout = 100000;

    while (I2C_ISR & I2C_BUSY)
    {
        if (--timeout == 0)
            return 0;
    }

    I2C_ICR = (1U << 5) |
              (1U << 4) |
              (1U << 8) |
              (1U << 9);

    /* Send register address */
    I2C_CR2 = ((uint32_t)address << 1) |
              (1U << 16) |
              I2C_START;

    timeout = 100000;

    while (!(I2C_ISR & I2C_TXIS))
    {
        if (I2C_ISR &
            (I2C_NACKF | I2C_BERR | I2C_ARLO))
            return 0;

        if (--timeout == 0)
            return 0;
    }

    I2C_TXDR = reg;

    timeout = 100000;

    while (!(I2C_ISR & I2C_TC))
    {
        if (I2C_ISR &
            (I2C_NACKF | I2C_BERR | I2C_ARLO))
            return 0;

        if (--timeout == 0)
            return 0;
    }

    /* Read one byte */
    I2C_CR2 = ((uint32_t)address << 1) |
              (1U << 16) |
              I2C_RD_WRN |
              I2C_AUTOEND |
              I2C_START;

    timeout = 100000;

    while (!(I2C_ISR & I2C_RXNE))
    {
        if (I2C_ISR &
            (I2C_NACKF | I2C_BERR | I2C_ARLO))
            return 0;

        if (--timeout == 0)
            return 0;
    }

    *data = (uint8_t)I2C_RXDR;

    timeout = 100000;

    while (!(I2C_ISR & I2C_STOPF))
    {
        if (--timeout == 0)
            return 0;
    }

    I2C_ICR = (1U << 5);

    return 1;
}

/* Common-anode digit patterns */
const uint8_t digits[10] =
{
    0x40,  /* 0 */
    0x79,  /* 1 */
    0x24,  /* 2 */
    0x30,  /* 3 */
    0x19,  /* 4 */
    0x12,  /* 5 */
    0x02,  /* 6 */
    0x78,  /* 7 */
    0x00,  /* 8 */
    0x10   /* 9 */
};

void display_number(int number)
{
    if (number < 0)
        number = 0;

    if (number > 99)
        number = 99;

    int first_digit = number / 10;
    int second_digit = number % 10;

    uint8_t portA = digits[first_digit];
    uint8_t portB = digits[second_digit];

    /* Swap D and E on digit 1 */
    uint8_t D = (portA >> 3) & 1U;
    uint8_t E = (portA >> 4) & 1U;

    portA &= ~((1U << 3) | (1U << 4));
    portA |= (D << 4) | (E << 3);

    portA |= 0x80;

    /* GPB0 is the button */
    portB = (uint8_t)((portB << 1) | 0x01);

    i2c_write(MCP_ADDR, MCP_OLATA, portA);
    i2c_write(MCP_ADDR, MCP_OLATB, portB);
}

int main(void)
{
    i2c_init();
    systick_init();

    /* MCP23017 pin directions */
    i2c_write(MCP_ADDR, MCP_IODIRA, 0x80);
    i2c_write(MCP_ADDR, MCP_IODIRB, 0x01);

    /* Display initially off */
    i2c_write(MCP_ADDR, MCP_OLATA, 0xFF);
    i2c_write(MCP_ADDR, MCP_OLATB, 0xFF);

    /* Enable TC74 */
    i2c_write(TC74_ADDR, TC74_CONFIG, 0x00);

    int fahrenheit = 1;
    int previous_button = 0;

    uint32_t last_update = milliseconds - 1000U;

    while (1)
    {
        uint8_t gpio_b;

        /* Read button */
        if (i2c_read(MCP_ADDR, MCP_GPIOB, &gpio_b))
        {
            int button = gpio_b & 0x01;

            if (button && !previous_button)
            {
                wait_ms(20);

                if (i2c_read(MCP_ADDR,
                             MCP_GPIOB,
                             &gpio_b) &&
                    (gpio_b & 0x01))
                {
                    fahrenheit = !fahrenheit;
                    last_update = milliseconds - 1000U;
                }
            }

            previous_button = button;
        }

        /* Update every second */
        if ((milliseconds - last_update) >= 1000U)
        {
            last_update = milliseconds;

            uint8_t raw_temp;

            if (i2c_read(TC74_ADDR, TC74_TEMP, &raw_temp))
            {
                int temperature = (int8_t)raw_temp;

                if (fahrenheit)
                {
                    int numerator = temperature * 9;

                    if (numerator >= 0)
                        temperature =
                            (numerator + 2) / 5 + 32;
                    else
                        temperature =
                            (numerator - 2) / 5 + 32;
                }

                display_number(temperature);
            }
        }
    }
}
