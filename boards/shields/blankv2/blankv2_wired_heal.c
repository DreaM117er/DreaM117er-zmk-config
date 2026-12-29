/*
 * Blank v2 Wired Split UART Head-of-Line Blocking Self-Healing Wrapper
 * 針對有線分離版本啟用 （blankv2_wired_left / blankv2_wired_right）
 */

#include <errno.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <zephyr/sys/ring_buffer.h>

#define BLANKV2_WIRED_MAGIC "ZmKw"

struct blankv2_msg_prefix {
    uint8_t magic_prefix[sizeof(BLANKV2_WIRED_MAGIC) - 1];
    uint8_t payload_size;
} __packed;

int __real_zmk_split_wired_get_item(struct ring_buf *rx_buf, uint8_t *env, size_t env_size);

int __wrap_zmk_split_wired_get_item(struct ring_buf *rx_buf, uint8_t *env, size_t env_size) {
    while (true) {
        int ret = __real_zmk_split_wired_get_item(rx_buf, env, env_size);
        if (ret != -EINVAL || rx_buf == NULL) {
            return ret;
        }

        struct blankv2_msg_prefix prefix;
        if (ring_buf_peek(rx_buf, (uint8_t *)&prefix, sizeof(prefix)) != sizeof(prefix)) {
            return ret;
        }

        if (memcmp(prefix.magic_prefix, BLANKV2_WIRED_MAGIC, sizeof(prefix.magic_prefix)) == 0) {
            size_t payload_to_read = sizeof(prefix) + prefix.payload_size;
            if (payload_to_read > env_size) {
                uint8_t discarded_byte;
                ring_buf_get(rx_buf, &discarded_byte, 1);
                continue;
            }
        }

        return ret;
    }
}
