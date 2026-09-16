#ifndef IPC_PROTOCOL_H
#define IPC_PROTOCOL_H

#include <stdint.h>

/**
 * @brief Inter-Core Communication (IPC) Protocol between Cortex-M4 and Cortex-M0+
 *
 * PSoC 6 provides hardware IPC registers and semaphores (cy_ipc_pipe).
 * The M4 (Application Domain) sends unlock challenges and timestamp syncs.
 * The M0+ (Cryptographic Secure Enclave) validates PINs and returns TOTP tokens.
 */

#define IPC_CMD_PING            0x00
#define IPC_CMD_GENERATE_TOTP   0x01
#define IPC_CMD_SYNC_TIMESTAMP  0x02

#define IPC_RESP_SUCCESS        0xAA
#define IPC_RESP_AUTH_FAILED    0xFF
#define IPC_RESP_RATE_LIMITED   0xEE

// Expected PIN encoding: Gesture Stage 1 (Slider Left ~20) -> Stage 2 (Slider Right ~80) -> Button 0
#define EXPECTED_GESTURE_PIN    140

typedef struct {
    uint32_t command;      // IPC_CMD_*
    uint32_t user_pin;     // Encoded gesture PIN from CapSense
    uint32_t timestamp;    // Unix epoch seconds
    uint32_t token_result; // Returned 6-digit TOTP (e.g. 842109)
    uint32_t status;       // IPC_RESP_*
} ipc_msg_payload_t;

#endif // IPC_PROTOCOL_H
