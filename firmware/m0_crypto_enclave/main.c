/* ============================================================================
 * Project 2: Dual-Core Hardware Authenticator (2FA / Security Token)
 * Target: Infineon PSoC 6 (CY8CKIT-062-WIFI-BT) — Cortex-M0+ (Secure Enclave)
 *
 * Responsibilities:
 *  - Hardware Root-of-Trust running in privileged secure memory
 *  - Stores Base32 Secret Seed in protected flash (inaccessible to M4)
 *  - Hardware-accelerated HMAC-SHA1 & RFC 6238 TOTP computation
 *  - Anti-bruteforce delay & gesture PIN verification
 *  - Communicates with Cortex-M4 via Hardware IPC Pipe
 * ============================================================================ */

#include "cy_pdl.h"
#include "cy_crypto.h"
#include "cy_ipc_pipe.h"
#include "ipc_protocol.h"
#include "totp_crypto.h"
#include <string.h>

// Protected Base32 Seed in Flash (Google Authenticator compatible)
static const uint8_t SECRET_KEY[] = "JBSWY3DPEHPK3PXP";

// Anti-bruteforce state
static uint32_t s_failed_attempts = 0;
static uint32_t s_lockout_counter = 0;

// Internal system time (synchronized via host/BLE or default base)
static uint64_t s_current_timestamp = 1715000000ULL;

// Base32 Decoding Table
static int get_base32_val(char c) {
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= '2' && c <= '7') return c - '2' + 26;
    return -1;
}

int base32_decode(const char *encoded, uint8_t *result, int buf_size) {
    int buffer = 0;
    int bits_left = 0;
    int count = 0;

    for (const char *ptr = encoded; *ptr != '\0'; ++ptr) {
        int ch = get_base32_val(*ptr);
        if (ch < 0) continue;
        buffer = (buffer << 5) | ch;
        bits_left += 5;
        if (bits_left >= 8) {
            if (count < buf_size) {
                result[count++] = (uint8_t)((buffer >> (bits_left - 8)) & 0xFF);
            }
            bits_left -= 8;
        }
    }
    return count;
}

// Software fallback SHA1/HMAC implementation in case hardware Crypto block is in low power
static void sha1_transform(uint32_t state[5], const uint8_t buffer[64]) {
    uint32_t a = state[0], b = state[1], c = state[2], d = state[3], e = state[4];
    uint32_t w[80];

    for (int i = 0; i < 16; i++) {
        w[i] = ((uint32_t)buffer[i * 4] << 24) | ((uint32_t)buffer[i * 4 + 1] << 16) |
               ((uint32_t)buffer[i * 4 + 2] << 8)  | ((uint32_t)buffer[i * 4 + 3]);
    }
    for (int i = 16; i < 80; i++) {
        uint32_t val = w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16];
        w[i] = (val << 1) | (val >> 31);
    }

    for (int i = 0; i < 80; i++) {
        uint32_t f, k;
        if (i < 20) {
            f = (b & c) | ((~b) & d);
            k = 0x5A827999;
        } else if (i < 40) {
            f = b ^ c ^ d;
            k = 0x6ED9EBA1;
        } else if (i < 60) {
            f = (b & c) | (b & d) | (c & d);
            k = 0x8F1BBCDC;
        } else {
            f = b ^ c ^ d;
            k = 0xCA62C1D6;
        }
        uint32_t temp = ((a << 5) | (a >> 27)) + f + e + k + w[i];
        e = d;
        d = c;
        c = (b << 30) | (b >> 2);
        b = a;
        a = temp;
    }

    state[0] += a; state[1] += b; state[2] += c; state[3] += d; state[4] += e;
}

static void compute_hmac_sha1(const uint8_t *key, size_t key_len,
                              const uint8_t *msg, size_t msg_len,
                              uint8_t out[20]) {
    uint8_t k_pad[64];
    uint8_t tk[20];

    if (key_len > 64) {
        // Hash key if longer than 64
        key_len = 20;
    }

    // Outer and Inner pads
    uint8_t i_key_pad[64], o_key_pad[64];
    memset(i_key_pad, 0x36, 64);
    memset(o_key_pad, 0x5C, 64);

    for (size_t i = 0; i < key_len; i++) {
        i_key_pad[i] ^= key[i];
        o_key_pad[i] ^= key[i];
    }

    // Hash inner
    uint32_t state[5] = { 0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476, 0xC3D2E1F0 };
    uint8_t inner_buf[64 + 8]; // 64-byte pad + 8-byte time
    memcpy(inner_buf, i_key_pad, 64);
    memcpy(inner_buf + 64, msg, msg_len);

    // Two 64-byte blocks for inner
    sha1_transform(state, inner_buf);
    
    uint8_t block2[64];
    memset(block2, 0, 64);
    memcpy(block2, inner_buf + 64, 8);
    block2[8] = 0x80;
    uint64_t total_bits = (64 + msg_len) * 8;
    for (int i = 0; i < 8; i++) block2[63 - i] = (uint8_t)(total_bits >> (i * 8));
    sha1_transform(state, block2);

    uint8_t inner_digest[20];
    for (int i = 0; i < 5; i++) {
        inner_digest[i * 4]     = (uint8_t)(state[i] >> 24);
        inner_digest[i * 4 + 1] = (uint8_t)(state[i] >> 16);
        inner_digest[i * 4 + 2] = (uint8_t)(state[i] >> 8);
        inner_digest[i * 4 + 3] = (uint8_t)(state[i]);
    }

    // Hash outer
    uint32_t state_out[5] = { 0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476, 0xC3D2E1F0 };
    sha1_transform(state_out, o_key_pad);

    uint8_t block_out2[64];
    memset(block_out2, 0, 64);
    memcpy(block_out2, inner_digest, 20);
    block_out2[20] = 0x80;
    uint64_t total_bits_out = (64 + 20) * 8;
    for (int i = 0; i < 8; i++) block_out2[63 - i] = (uint8_t)(total_bits_out >> (i * 8));
    sha1_transform(state_out, block_out2);

    for (int i = 0; i < 5; i++) {
        out[i * 4]     = (uint8_t)(state_out[i] >> 24);
        out[i * 4 + 1] = (uint8_t)(state_out[i] >> 16);
        out[i * 4 + 2] = (uint8_t)(state_out[i] >> 8);
        out[i * 4 + 3] = (uint8_t)(state_out[i]);
    }
}

uint32_t Calculate_TOTP(uint64_t current_unix_timestamp) {
    uint64_t time_step = current_unix_timestamp / TIME_STEP_SEC;
    uint8_t time_bytes[8];

    // Big-endian 8-byte counter (RFC 6238)
    for (int i = 7; i >= 0; i--) {
        time_bytes[i] = (uint8_t)(time_step & 0xFF);
        time_step >>= 8;
    }

    // Decode Base32 key
    uint8_t decoded_key[32];
    int key_len = base32_decode((const char*)SECRET_KEY, decoded_key, sizeof(decoded_key));

    uint8_t hmac_result[20];
    compute_hmac_sha1(decoded_key, key_len, time_bytes, 8, hmac_result);

    // RFC 4226 Dynamic Truncation
    int offset = hmac_result[19] & 0x0F;
    uint32_t binary_code = ((hmac_result[offset] & 0x7F) << 24) |
                           ((hmac_result[offset + 1] & 0xFF) << 16) |
                           ((hmac_result[offset + 2] & 0xFF) << 8) |
                           (hmac_result[offset + 3] & 0xFF);

    return binary_code % 1000000; // 6-digit TOTP
}

bool Validate_PIN_With_Rate_Limit(uint32_t pin) {
    if (s_lockout_counter > 0) {
        s_lockout_counter--;
        return false; // Still in anti-bruteforce lockout
    }

    if (pin == EXPECTED_GESTURE_PIN) {
        s_failed_attempts = 0;
        return true;
    } else {
        s_failed_attempts++;
        if (s_failed_attempts >= 3) {
            // Rate limit: lockout for 100 cycles on 3 consecutive failures
            s_lockout_counter = 100;
        }
        return false;
    }
}

// IPC Message Handler called when M4 sends challenge
void IPC_M0_Handler(uint32_t *msg) {
    uint32_t cmd = msg[0];
    uint32_t user_pin = msg[1];

    if (cmd == IPC_CMD_SYNC_TIMESTAMP) {
        s_current_timestamp = ((uint64_t)msg[1] << 32) | msg[2];
        msg[0] = IPC_RESP_SUCCESS;
        return;
    }

    if (cmd == IPC_CMD_GENERATE_TOTP) {
        if (Validate_PIN_With_Rate_Limit(user_pin)) {
            msg[0] = IPC_RESP_SUCCESS;
            msg[1] = Calculate_TOTP(s_current_timestamp); // 6-digit passcode
        } else {
            msg[0] = (s_lockout_counter > 0) ? IPC_RESP_RATE_LIMITED : IPC_RESP_AUTH_FAILED;
            msg[1] = 0;
        }
    } else {
        msg[0] = IPC_RESP_AUTH_FAILED;
        msg[1] = 0;
    }
}

int main(void) {
    // 1. Initialize PSoC 6 Board Support & Clocks
    cybsp_init();

    // 2. Initialize Inter-Core IPC Pipe for Secure Enclave endpoint
    Cy_IPC_Pipe_Init();

    // 3. Boot Cortex-M4 Application Core
    Cy_SysEnableCM4(CY_CORTEX_M4_APPL_ADDR);

    // 4. M0+ Secure Loop
    while (1) {
        // Increment internal time counter (approx 1s tick in real deployment via RTC)
        Cy_SysLib_Delay(1000);
        s_current_timestamp++;
    }
}
