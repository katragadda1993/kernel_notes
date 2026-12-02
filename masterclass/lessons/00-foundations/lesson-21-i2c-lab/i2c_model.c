#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#define I2C_M_RD   0x0001u
#define I2C_M_TEN  0x0010u
#define MAX_MSGS   4
#define MAX_LEN    32

struct i2c_msg_model {
        uint16_t addr;
        uint16_t flags;
        uint16_t len;
        uint8_t buf[MAX_LEN];
};

enum injected_fault {
        FAULT_NONE,
        FAULT_ADDR_NACK,
        FAULT_ARBITRATION_LOST,
        FAULT_TIMEOUT,
        FAULT_PARTIAL,
};

static int validate_msgs(const struct i2c_msg_model *msgs, int num,
                         bool ten_bit_supported, int max_msgs)
{
        int i;

        if (!msgs || num < 1 || num > max_msgs || num > MAX_MSGS)
                return -EINVAL;

        for (i = 0; i < num; i++) {
                if (msgs[i].len > MAX_LEN)
                        return -EMSGSIZE;
                if (msgs[i].flags & I2C_M_TEN) {
                        if (!ten_bit_supported)
                                return -EAFNOSUPPORT;
                        if (msgs[i].addr > 0x3ff)
                                return -EINVAL;
                } else if (msgs[i].addr > 0x7f) {
                        return -EINVAL;
                }
        }
        return 0;
}

static int adapter_transfer(const struct i2c_msg_model *msgs, int num,
                            enum injected_fault fault)
{
        int i, j;

        if (fault == FAULT_ADDR_NACK)
                return -ENXIO;
        if (fault == FAULT_ARBITRATION_LOST)
                return -EAGAIN;
        if (fault == FAULT_TIMEOUT)
                return -ETIMEDOUT;

        puts("TRACE: START");
        for (i = 0; i < num; i++) {
                printf("TRACE: %s 0x%02x %s\n",
                       i ? "REPEATED-START" : "ADDRESS",
                       msgs[i].addr,
                       (msgs[i].flags & I2C_M_RD) ? "READ" : "WRITE");
                for (j = 0; j < msgs[i].len; j++)
                        printf("TRACE: %s byte[%d] = 0x%02x\n",
                               (msgs[i].flags & I2C_M_RD) ? "RX" : "TX",
                               j, msgs[i].buf[j]);
        }
        puts("TRACE: STOP");

        if (fault == FAULT_PARTIAL)
                return num - 1;
        return num;
}

static int register_read(uint8_t addr, uint8_t reg, uint8_t *value,
                         enum injected_fault fault)
{
        struct i2c_msg_model msgs[2] = {
                { .addr = addr, .flags = 0, .len = 1, .buf = { reg } },
                { .addr = addr, .flags = I2C_M_RD, .len = 1,
                  .buf = { 0x5a } },
        };
        int ret;

        ret = validate_msgs(msgs, 2, false, 2);
        if (ret)
                return ret;

        ret = adapter_transfer(msgs, 2, fault);
        if (ret < 0)
                return ret;
        if (ret != 2)
                return -EIO;

        *value = msgs[1].buf[0];
        return 0;
}

static int test_register_read(void)
{
        uint8_t value = 0;
        int ret = register_read(0x1a, 0x20, &value, FAULT_NONE);

        if (ret || value != 0x5a)
                return -1;
        puts("PASS: register read uses two messages and repeated START");
        return 0;
}

static int test_address_nack(void)
{
        uint8_t value;
        int ret = register_read(0x1a, 0x20, &value, FAULT_ADDR_NACK);

        if (ret != -ENXIO)
                return -1;
        puts("PASS: address NACK maps to -ENXIO");
        return 0;
}

static int test_arbitration_retry_signal(void)
{
        uint8_t value;
        int ret = register_read(0x1a, 0x20, &value, FAULT_ARBITRATION_LOST);

        if (ret != -EAGAIN)
                return -1;
        puts("PASS: arbitration loss maps to -EAGAIN (core may retry)");
        return 0;
}

static int test_timeout(void)
{
        uint8_t value;
        int ret = register_read(0x1a, 0x20, &value, FAULT_TIMEOUT);

        if (ret != -ETIMEDOUT)
                return -1;
        puts("PASS: controller timeout maps to -ETIMEDOUT");
        return 0;
}

static int test_partial_message_count(void)
{
        uint8_t value;
        int ret = register_read(0x1a, 0x20, &value, FAULT_PARTIAL);

        if (ret != -EIO)
                return -1;
        puts("PASS: short positive message count is rejected as -EIO by client helper");
        return 0;
}

static int test_ten_bit_capability(void)
{
        struct i2c_msg_model msg = {
                .addr = 0x2aa, .flags = I2C_M_TEN, .len = 1,
                .buf = { 0x00 },
        };
        int ret = validate_msgs(&msg, 1, false, 1);

        if (ret != -EAFNOSUPPORT)
                return -1;
        puts("PASS: unsupported 10-bit addressing rejected before I/O");
        return 0;
}

static int test_quirk_limit(void)
{
        struct i2c_msg_model msgs[3] = {
                { .addr = 0x50, .len = 1, .buf = { 0 } },
                { .addr = 0x50, .flags = I2C_M_RD, .len = 1,
                  .buf = { 0 } },
                { .addr = 0x50, .len = 1, .buf = { 0 } },
        };
        int ret = validate_msgs(msgs, 3, false, 2);

        if (ret != -EINVAL)
                return -1;
        puts("PASS: adapter message-count quirk enforced");
        return 0;
}

int main(void)
{
        int failures = 0;

        failures += test_register_read() != 0;
        failures += test_address_nack() != 0;
        failures += test_arbitration_retry_signal() != 0;
        failures += test_timeout() != 0;
        failures += test_partial_message_count() != 0;
        failures += test_ten_bit_capability() != 0;
        failures += test_quirk_limit() != 0;

        printf("SUMMARY: %d failure(s)\n", failures);
        return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
