#ifndef TOTP_CRYPTO_H
#define TOTP_CRYPTO_H

#include <stdint.h>
#include <stdbool.h>

#define TIME_STEP_SEC 30

/**
 * @brief Decode Base32 string into raw secret byte array
 */
int base32_decode(const char *encoded, uint8_t *result, int buf_size);

/**
 * @brief Calculate RFC 6238 6-digit TOTP token for given unix timestamp
 * @param current_unix_timestamp 64-bit Unix timestamp (seconds since epoch)
 * @return 6-digit integer token (000000 to 999999)
 */
uint32_t Calculate_TOTP(uint64_t current_unix_timestamp);

/**
 * @brief Verify user PIN gesture with anti-brute force lockout
 * @param pin Submitted PIN code
 * @return true if valid and not locked out, false otherwise
 */
bool Validate_PIN_With_Rate_Limit(uint32_t pin);

#endif // TOTP_CRYPTO_H
