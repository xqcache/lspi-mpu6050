#include "mpu6050.h"
#include "gd32f4xx_gpio.h"
#include "gd32f4xx_i2c.h"
#include "gd32f4xx_rcu.h"

enum {
    SAMPLE_RATE_DIVIDER = 0x19,
    ACCEL_XOUT_H = 0x3b,
    POWER_MANAGEMENT = 0x6b,
    WHO_AM_I = 0x75,
    DEVICE_ID = 0x68
};

static uint8_t address;

void mpu_bus_init(void)
{
    const uint32_t pins = GPIO_PIN_8 | GPIO_PIN_9;
    rcu_periph_clock_enable(RCU_GPIOB);
    rcu_periph_clock_enable(RCU_I2C0);
    gpio_af_set(GPIOB, GPIO_AF_4, pins);
    gpio_output_options_set(GPIOB, GPIO_OTYPE_OD, GPIO_OSPEED_25MHZ, pins);
    gpio_mode_set(GPIOB, GPIO_MODE_AF, GPIO_PUPD_NONE, pins);
    i2c_deinit(I2C0);
    i2c_clock_config(I2C0, 100000, I2C_DTCY_2);
    i2c_mode_addr_config(I2C0, I2C_I2CMODE_ENABLE, I2C_ADDFORMAT_7BITS, 0);
    i2c_enable(I2C0);
    i2c_ack_config(I2C0, I2C_ACK_ENABLE);
}

static bool wait_for(i2c_flag_enum flag, FlagStatus expected)
{
    const uint32_t started = board_millis();
    while (i2c_flag_get(I2C0, flag) != expected) {
        if (i2c_flag_get(I2C0, I2C_FLAG_AERR) || i2c_flag_get(I2C0, I2C_FLAG_BERR) ||
            i2c_flag_get(I2C0, I2C_FLAG_LOSTARB) || i2c_flag_get(I2C0, I2C_FLAG_OUERR) ||
            board_millis() - started >= 4u) {
            return false;
        }
    }
    return true;
}

static bool finish_error(void)
{
    if (i2c_flag_get(I2C0, I2C_FLAG_MASTER)) {
        i2c_stop_on_bus(I2C0);
        i2c_flag_clear(I2C0, I2C_FLAG_AERR);
        (void)wait_for(I2C_FLAG_I2CBSY, RESET);
    }
    mpu_bus_init();
    return false;
}

static bool start_address(uint32_t direction)
{
    i2c_start_on_bus(I2C0);
    if (!wait_for(I2C_FLAG_SBSEND, SET)) {
        return false;
    }
    i2c_master_addressing(I2C0, address << 1, direction);
    return wait_for(I2C_FLAG_ADDSEND, SET);
}

static bool select_register(uint8_t reg)
{
    if (!wait_for(I2C_FLAG_I2CBSY, RESET) || !start_address(I2C_TRANSMITTER)) {
        return false;
    }
    i2c_flag_clear(I2C0, I2C_FLAG_ADDSEND);
    i2c_data_transmit(I2C0, reg);
    return wait_for(I2C_FLAG_BTC, SET);
}

static bool write_registers(uint8_t reg, const uint8_t *values, unsigned count)
{
    if (!select_register(reg)) {
        return finish_error();
    }
    for (unsigned i = 0; i < count; ++i) {
        i2c_data_transmit(I2C0, values[i]);
        if (!wait_for(I2C_FLAG_BTC, SET)) {
            return finish_error();
        }
    }
    i2c_stop_on_bus(I2C0);
    return true;
}

static bool read_registers(uint8_t reg, uint8_t *bytes, unsigned count)
{
    if (!select_register(reg) || !start_address(I2C_RECEIVER)) {
        return finish_error();
    }
    if (count == 1) {
        // Clear ADDR and request STOP together before the byte is received.
        __disable_irq();
        i2c_ack_config(I2C0, I2C_ACK_DISABLE);
        i2c_flag_clear(I2C0, I2C_FLAG_ADDSEND);
        i2c_stop_on_bus(I2C0);
        __enable_irq();
        if (!wait_for(I2C_FLAG_RBNE, SET)) {
            return finish_error();
        }
        *bytes = i2c_data_receive(I2C0);
    } else {
        // The only multi-byte caller reads all 14 output bytes.
        i2c_flag_clear(I2C0, I2C_FLAG_ADDSEND);
        while (count > 3) {
            if (!wait_for(I2C_FLAG_RBNE, SET)) {
                return finish_error();
            }
            *bytes++ = i2c_data_receive(I2C0);
            --count;
        }
        if (!wait_for(I2C_FLAG_BTC, SET)) {
            return finish_error();
        }
        i2c_ack_config(I2C0, I2C_ACK_DISABLE);
        *bytes++ = i2c_data_receive(I2C0);
        if (!wait_for(I2C_FLAG_BTC, SET)) {
            return finish_error();
        }
        i2c_stop_on_bus(I2C0);
        *bytes++ = i2c_data_receive(I2C0);
        *bytes = i2c_data_receive(I2C0);
    }
    i2c_ack_config(I2C0, I2C_ACK_ENABLE);
    return true;
}

MpuStatus mpu_init(void)
{
    uint8_t id;
    for (address = 0x68; address <= 0x69; ++address) {
        if (read_registers(WHO_AM_I, &id, 1) && id == DEVICE_ID) {
            const uint8_t power[] = {0x01, 0x00}; // X gyro PLL, all axes enabled
            const uint8_t config[] = {9, 3, 0x08, 0x00}; // 100 Hz, DLPF, ±500 °/s, ±2 g
            if (!write_registers(POWER_MANAGEMENT, power, sizeof(power)) ||
                !write_registers(SAMPLE_RATE_DIVIDER, config, sizeof(config))) {
                return MPU_BUS_ERROR;
            }
            return MPU_READY;
        }
    }
    return MPU_MISSING;
}

static int16_t decode_word(const uint8_t *bytes)
{
    return (int16_t)(((uint16_t)bytes[0] << 8) | bytes[1]);
}

bool mpu_read(ImuReading *reading)
{
    uint8_t bytes[14];
    if (!read_registers(ACCEL_XOUT_H, bytes, sizeof(bytes))) {
        return false;
    }
    for (unsigned i = 0; i < 3; ++i) {
        reading->accel[i] = decode_word(bytes + 2 * i);
        reading->gyro[i] = decode_word(bytes + 8 + 2 * i);
    }
    reading->temperature = decode_word(bytes + 6);
    return true;
}
