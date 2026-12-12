#include "attitude.h"
#include "imu_crc.h"
#include "imu_wire.h"
#include "mpu6050.h"
#include "gd32f4xx_gpio.h"
#include "gd32f4xx_misc.h"
#include "gd32f4xx_rcu.h"
#include "gd32f4xx_usart.h"
#include <inttypes.h>
#include <stdio.h>

static volatile uint32_t ticks;

enum { tx_capacity = 512, tx_mask = tx_capacity - 1 };
static uint8_t tx_buffer[tx_capacity];
static volatile unsigned tx_head, tx_tail;

void SysTick_Handler(void)
{
    ++ticks;
}

uint32_t board_millis(void)
{
    return ticks;
}

static void wait_until(uint32_t deadline)
{
    while ((int32_t)(board_millis() - deadline) < 0) {
        __WFI();
    }
}

static void serial_init(void)
{
    const uint32_t pins = GPIO_PIN_9 | GPIO_PIN_10;
    rcu_periph_clock_enable(RCU_GPIOA);
    rcu_periph_clock_enable(RCU_USART0);
    gpio_af_set(GPIOA, GPIO_AF_7, pins);
    gpio_output_options_set(GPIOA, GPIO_OTYPE_PP, GPIO_OSPEED_25MHZ, pins);
    gpio_mode_set(GPIOA, GPIO_MODE_AF, GPIO_PUPD_PULLUP, pins);
    usart_deinit(USART0);
    usart_baudrate_set(USART0, 115200);
    usart_word_length_set(USART0, USART_WL_8BIT);
    usart_stop_bit_set(USART0, USART_STB_1BIT);
    usart_parity_config(USART0, USART_PM_NONE);
    usart_transmit_config(USART0, USART_TRANSMIT_ENABLE);
    usart_enable(USART0);
    nvic_irq_enable(USART0_IRQn, 6, 0);
}

void USART0_IRQHandler(void)
{
    if (tx_tail != tx_head) {
        usart_data_transmit(USART0, tx_buffer[tx_tail]);
        tx_tail = (tx_tail + 1u) & tx_mask;
    } else {
        usart_interrupt_disable(USART0, USART_INT_TBE);
    }
}

static void queue_bytes(unsigned *head, const char *data, unsigned length)
{
    for (unsigned i = 0; i < length; ++i) {
        tx_buffer[*head] = (uint8_t)data[i];
        *head = (*head + 1u) & tx_mask;
    }
}

static void send_frame(const char *body, unsigned length)
{
    char trailer[11];
    const unsigned trailer_size = sizeof(trailer) - 1u;
    unsigned head = tx_head;
    const unsigned free_bytes = (tx_tail - head - 1u) & tx_mask;
    if (length + trailer_size > free_bytes) {
        return;
    }

    (void)snprintf(trailer, sizeof(trailer), "*%08" PRIX32 "\n", imu_crc32(body, length));
    queue_bytes(&head, body, length);
    queue_bytes(&head, trailer, trailer_size);
    __DMB();
    tx_head = head;
    usart_interrupt_enable(USART0, USART_INT_TBE);
}

static void send_status(const char *status)
{
    char body[48];
    int length = snprintf(body, sizeof(body), "IMU1S\t%s", status);
    if (length > 0 && (unsigned)length < sizeof(body)) {
        send_frame(body, (unsigned)length);
    }
}

static void put16(uint8_t *data, int16_t value)
{
    const uint16_t bits = (uint16_t)value;
    data[0] = (uint8_t)bits;
    data[1] = (uint8_t)(bits >> 8);
}

static void put32(uint8_t *data, uint32_t value)
{
    for (unsigned byte = 0; byte < 4; ++byte) {
        data[byte] = (uint8_t)(value >> (8u * byte));
    }
}

static unsigned encode_base64(char *output, const uint8_t *data, unsigned length)
{
    static const char alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    unsigned size = 0;
    for (unsigned i = 0; i < length; i += 3) {
        const bool second = i + 1 < length;
        const bool third = i + 2 < length;
        const uint32_t group = ((uint32_t)data[i] << 16) |
                               (second ? (uint32_t)data[i + 1] << 8 : 0u) |
                               (third ? data[i + 2] : 0u);
        output[size++] = alphabet[group >> 18];
        output[size++] = alphabet[(group >> 12) & 63u];
        output[size++] = second ? alphabet[(group >> 6) & 63u] : '=';
        output[size++] = third ? alphabet[group & 63u] : '=';
    }
    return size;
}

static int16_t scaled(float value, float scale)
{
    const float result = value * scale;
    const int rounded = (int)(result >= 0 ? result + 0.5f : result - 0.5f);
    return (int16_t)rounded;
}

static void send_reading(uint32_t sequence, uint32_t time, const ImuReading *reading, const AttitudeFilter *filter)
{
    uint8_t bytes[IMU_WIRE_FULL_SIZE];
    put32(bytes + IMU_WIRE_SEQUENCE, sequence);
    put32(bytes + IMU_WIRE_TIME_MS, time);
    for (unsigned axis = 0; axis < 3; ++axis) {
        put16(bytes + IMU_WIRE_ACCEL + 2 * axis, reading->accel[axis]);
        put16(bytes + IMU_WIRE_GYRO + 2 * axis, reading->gyro[axis]);
    }
    put16(bytes + IMU_WIRE_TEMPERATURE, reading->temperature);

    unsigned length = IMU_WIRE_RAW_SIZE;
    if (filter->valid) {
        const AttitudeQuaternion q = filter->rotation;
        const AttitudeEuler euler = filter->euler_deg;
        put16(bytes + IMU_WIRE_QUATERNION, scaled(q.w, IMU_WIRE_QUATERNION_SCALE));
        put16(bytes + IMU_WIRE_QUATERNION + 2, scaled(q.x, IMU_WIRE_QUATERNION_SCALE));
        put16(bytes + IMU_WIRE_QUATERNION + 4, scaled(q.y, IMU_WIRE_QUATERNION_SCALE));
        put16(bytes + IMU_WIRE_QUATERNION + 6, scaled(q.z, IMU_WIRE_QUATERNION_SCALE));
        put16(bytes + IMU_WIRE_ANGLES, scaled(euler.roll, IMU_WIRE_ANGLE_SCALE));
        put16(bytes + IMU_WIRE_ANGLES + 2, scaled(euler.pitch, IMU_WIRE_ANGLE_SCALE));
        put16(bytes + IMU_WIRE_ANGLES + 4, scaled(euler.yaw, IMU_WIRE_ANGLE_SCALE));
        length = IMU_WIRE_FULL_SIZE;
    }

    // Prefix, padding-capable Base64 and the checksum trailer fit within one 10 ms period.
    char body[5 + 4 * ((IMU_WIRE_FULL_SIZE + 2) / 3)] = {'I', 'M', 'U', '2', '\t'};
    const unsigned encoded_size = encode_base64(body + 5, bytes, length);
    send_frame(body, 5 + encoded_size);
}

static void update_attitude(AttitudeFilter *filter, uint32_t time, const ImuReading *reading)
{
    const AttitudeVector accel = {reading->accel[0] / 16384.0f, reading->accel[1] / 16384.0f,
                                  reading->accel[2] / 16384.0f};
    const AttitudeVector gyro = {reading->gyro[0] / 65.5f, reading->gyro[1] / 65.5f, reading->gyro[2] / 65.5f};
    attitude_update(filter, time, accel, gyro);
}

int main(void)
{
    if (SysTick_Config(SystemCoreClock / 1000u) != 0) {
        return 1;
    }
    serial_init();
    mpu_bus_init();
    send_status("boot");
    wait_until(board_millis() + 100u);
    uint32_t sequence = 0;
    for (;;) {
        const MpuStatus status = mpu_init();
        if (status == MPU_READY) {
            AttitudeFilter filter;
            attitude_reset(&filter);
            uint32_t next = board_millis() + 100u; // Allow the gyro to settle after wake-up.
            for (;;) {
                wait_until(next);
                const uint32_t time = board_millis();
                ImuReading reading;
                if (!mpu_read(&reading)) {
                    ++sequence;
                    break;
                }
                update_attitude(&filter, time, &reading);
                send_reading(sequence, time, &reading, &filter);
                ++sequence;
                next += 10u;
                const uint32_t now = board_millis();
                if ((int32_t)(now - next) > 0) {
                    const uint32_t missed = (now - next + 9u) / 10u;
                    sequence += missed;
                    next += missed * 10u;
                }
            }
        }
        send_status(status == MPU_MISSING ? "sensor_missing" : "read_error");
        wait_until(board_millis() + 500u);
    }
}
