#ifndef BLE_HID_SERVICE_H
#define BLE_HID_SERVICE_H

#include <stdint.h>
#include <stdbool.h>

// Standard USB HID Keyboard Usage IDs
#define HID_KEY_NONE        0x00
#define HID_KEY_1           0x1E
#define HID_KEY_2           0x1F
#define HID_KEY_3           0x20
#define HID_KEY_4           0x21
#define HID_KEY_5           0x22
#define HID_KEY_6           0x23
#define HID_KEY_7           0x24
#define HID_KEY_8           0x25
#define HID_KEY_9           0x26
#define HID_KEY_0           0x27
#define HID_KEY_ENTER       0x28

/**
 * @brief Initialize BLE stack and HID Keyboard service
 */
void BLE_HID_Init(void);

/**
 * @brief Send HID Key Press keystroke over BLE
 * @param keycode USB HID keycode
 */
void Send_BLE_HID_Keystroke(uint8_t keycode);

/**
 * @brief Send HID Key Release report over BLE
 */
void Send_BLE_HID_Release(void);

/**
 * @brief Convert char '0'-'9' to USB HID Usage ID
 */
uint8_t Char_To_HID(char c);

/**
 * @brief Process BLE stack events
 */
void BLE_Process_Events(void);

#endif // BLE_HID_SERVICE_H
