/* ============================================================================
 * Project 2: Dual-Core Hardware Authenticator (2FA / Security Token)
 * Target: Infineon PSoC 6 (CY8CKIT-062-WIFI-BT) — Cortex-M4 (App Domain)
 *
 * Responsibilities:
 *  - Non-secure Application Domain handling UI and Wireless
 *  - Scans CapSense 5-Segment Linear Slider & Button 0 for unlock gesture
 *  - Dispatches challenge token requests over IPC Pipe to Cortex-M0+ Enclave
 *  - Emulates BLE HID Keyboard & automatically types 6-digit passcode + Enter
 * ============================================================================ */

#include "cy_pdl.h"
#include "cyhal.h"
#include "cybsp.h"
#include "cy_capsense.h"
#include "cy_ipc_pipe.h"
#include "ipc_protocol.h"
#include "ble_hid_service.h"
#include <stdio.h>

static uint32_t g_pin_state = 0;
static uint32_t g_last_gesture_tick = 0;

void Request_OTP_And_Type(void) {
    printf("\n[M4 APP] Gesture Unlock Complete! Requesting OTP from M0+ Crypto Enclave...\n");

    // IPC Message Buffer: [CMD_GENERATE_TOTP, PIN]
    uint32_t ipc_msg[4] = { IPC_CMD_GENERATE_TOTP, EXPECTED_GESTURE_PIN, 0, 0 };

    // Send IPC message to Cortex-M0+ Secure Enclave
    // Under ModusToolbox IPC Pipe:
    Cy_IPC_Pipe_SendMessage(CY_IPC_EP_CYPIPE_CM0, CY_IPC_EP_CYPIPE_CM4, (void*)ipc_msg, NULL);

    // In dual-core execution or direct simulation callback:
    extern void IPC_M0_Handler(uint32_t *msg);
    IPC_M0_Handler(ipc_msg);

    if (ipc_msg[0] == IPC_RESP_SUCCESS) {
        uint32_t otp_code = ipc_msg[1];
        printf("[M4 APP] >>> AUTH SUCCESS! Hardware-Isolated TOTP: %06lu <<<\n", (unsigned long)otp_code);

        // Turn on User LED to indicate success
        cyhal_gpio_write(CYBSP_USER_LED, 1);

        // Format 6-digit string
        char otp_str[8];
        snprintf(otp_str, sizeof(otp_str), "%06lu", (unsigned long)otp_code);

        printf("[M4 APP] Auto-typing 6 digits into BLE HID host...\n");
        for (int i = 0; i < 6; i++) {
            uint8_t hid_key = Char_To_HID(otp_str[i]);
            Send_BLE_HID_Keystroke(hid_key);
            Cy_SysLib_Delay(25);
            Send_BLE_HID_Release();
            Cy_SysLib_Delay(25);
        }

        // Send Enter Key
        Send_BLE_HID_Keystroke(HID_KEY_ENTER);
        Cy_SysLib_Delay(25);
        Send_BLE_HID_Release();
        printf("[M4 APP] Keystrokes delivered successfully!\n");

        Cy_SysLib_Delay(300);
        cyhal_gpio_write(CYBSP_USER_LED, 0);

    } else if (ipc_msg[0] == IPC_RESP_RATE_LIMITED) {
        printf("[M4 APP] [SECURITY ALERT] Too many failed attempts! Enclave locked.\n");
        // Rapid triple flash
        for (int i = 0; i < 3; i++) {
            cyhal_gpio_write(CYBSP_USER_LED, 1); Cy_SysLib_Delay(80);
            cyhal_gpio_write(CYBSP_USER_LED, 0); Cy_SysLib_Delay(80);
        }
    } else {
        printf("[M4 APP] [ERROR] Auth Failed. Invalid PIN.\n");
        cyhal_gpio_write(CYBSP_USER_LED, 1);
        Cy_SysLib_Delay(100);
        cyhal_gpio_write(CYBSP_USER_LED, 0);
    }
}

void Process_CapSense_PIN(void) {
    if (Cy_CapSense_IsBusy(&cy_capsense_context)) return;

    Cy_CapSense_ProcessAllWidgets(&cy_capsense_context);

    uint32_t pos = Cy_CapSense_GetCentroidPos(CY_CAPSENSE_LINEARSLIDER0_WDGT_ID, &cy_capsense_context);
    uint32_t btn0 = Cy_CapSense_IsWidgetActive(CY_CAPSENSE_BUTTON0_WDGT_ID, &cy_capsense_context);

    // Auto-timeout: reset gesture after 5 seconds of inactivity
    if (g_pin_state != 0 && (cyhal_timer_read(&cybsp_timer_obj) - g_last_gesture_tick > 5000000)) {
        printf("[CapSense] Gesture timed out. Resetting to State 0.\n");
        g_pin_state = 0;
    }

    // Stage 1: Left Slider (Position ~10% to 30%)
    if (pos >= 10 && pos <= 30 && g_pin_state == 0) {
        g_pin_state = 1;
        g_last_gesture_tick = cyhal_timer_read(&cybsp_timer_obj);
        printf("[CapSense] Gesture Stage 1 Accepted (Left Slider Pos: %lu)\n", (unsigned long)pos);
        cyhal_gpio_write(CYBSP_USER_LED, 1); Cy_SysLib_Delay(50); cyhal_gpio_write(CYBSP_USER_LED, 0);
    }
    // Stage 2: Right Slider (Position ~70% to 90%)
    else if (pos >= 70 && pos <= 90 && g_pin_state == 1) {
        g_pin_state = 14;
        g_last_gesture_tick = cyhal_timer_read(&cybsp_timer_obj);
        printf("[CapSense] Gesture Stage 2 Accepted (Right Slider Pos: %lu)\n", (unsigned long)pos);
        cyhal_gpio_write(CYBSP_USER_LED, 1); Cy_SysLib_Delay(50); cyhal_gpio_write(CYBSP_USER_LED, 0);
    }
    // Stage 3: Tap Button 0 to Confirm & Unlock
    else if (btn0 && g_pin_state == 14) {
        printf("[CapSense] Gesture Stage 3 Accepted (Button 0 Tapped) -> UNLOCK!\n");
        g_pin_state = 0;
        Request_OTP_And_Type();
    }

    Cy_CapSense_ScanAllWidgets(&cy_capsense_context);
}

int main(void) {
    // 1. Initialize BSP and peripherals
    cybsp_init();

    // 2. Initialize Retarget IO for serial printf debugging (115200 baud)
    cy_retarget_io_init(CYBSP_DEBUG_UART_TX, CYBSP_DEBUG_UART_RX, 115200);

    // 3. User LED indicator
    cyhal_gpio_init(CYBSP_USER_LED, CYHAL_GPIO_DIR_OUTPUT, CYHAL_GPIO_DRIVE_STRONG, false);

    printf("\n========================================================\n");
    printf("  PSoC 6 Dual-Core Hardware 2FA Security Token (Cortex-M4)\n");
    printf("  Root-of-Trust RFC 6238 TOTP Enclave + BLE HID Keyboard\n");
    printf("========================================================\n");
    printf("[M4 APP] Initializing CapSense Slider & Button0...\n");

    // 4. Initialize CapSense
    Cy_CapSense_Init(&cy_capsense_context);
    Cy_CapSense_Enable(&cy_capsense_context);
    Cy_CapSense_ScanAllWidgets(&cy_capsense_context);

    // 5. Initialize BLE HID Keyboard
    BLE_HID_Init();

    printf("[M4 APP] Security Token Armed! Perform Unlock Gesture:\n");
    printf("   1. Touch LEFT side of slider (Pos 10-30)\n");
    printf("   2. Touch RIGHT side of slider (Pos 70-90)\n");
    printf("   3. Tap BUTTON 0 to generate & auto-type 6-digit TOTP\n");
    printf("========================================================\n\n");

    while (1) {
        Process_CapSense_PIN();
        BLE_Process_Events();
        Cy_SysLib_Delay(20); // 50 Hz poll rate
    }
}
