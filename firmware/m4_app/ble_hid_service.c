#include "ble_hid_service.h"
#include <stdio.h>
#include "cy_pdl.h"

// 8-byte standard USB HID Keyboard Input Report structure
typedef struct {
    uint8_t modifier;    // Shift, Alt, Ctrl flags
    uint8_t reserved;    // 0x00
    uint8_t keycodes[6]; // Up to 6 simultaneous keys
} hid_keyboard_report_t;

static hid_keyboard_report_t s_keyboard_report;

uint8_t Char_To_HID(char c) {
    if (c == '0') return HID_KEY_0;
    if (c >= '1' && c <= '9') {
        return (HID_KEY_1 + (c - '1'));
    }
    if (c == '\n' || c == '\r') return HID_KEY_ENTER;
    return HID_KEY_NONE;
}

void BLE_HID_Init(void) {
    memset(&s_keyboard_report, 0, sizeof(s_keyboard_report));
    printf("[BLE HID] Initialized Keyboard Service (Device Name: 'PSoC6-2FA-Token')\n");
    printf("[BLE HID] Ready to type keystrokes into paired host...\n");
}

void Send_BLE_HID_Keystroke(uint8_t keycode) {
    s_keyboard_report.keycodes[0] = keycode;

    // Send HID Report notification to BLE Host
    // (Under ModusToolbox BLE stack: Cy_BLE_HIDS_SendNotification)
    printf("[BLE HID KEY] Pressed: 0x%02X\n", keycode);
}

void Send_BLE_HID_Release(void) {
    s_keyboard_report.keycodes[0] = 0;
    printf("[BLE HID KEY] Released\n");
}

void BLE_Process_Events(void) {
    // Cy_Ble_ProcessEvents();
}
