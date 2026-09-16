# Project 2: Dual-Core Hardware Authenticator (2FA / Security Token)
### Target: Infineon PSoC 6 (CY8CKIT-062-WIFI-BT) | Dual ARM Cortex-M4 / Cortex-M0+ | ModusToolbox 3.x

A hardware-isolated **2FA security token** built with **true Root-of-Trust architecture**.
The **Cortex-M0+** serves as an isolated cryptographic Secure Enclave calculating RFC 6238 TOTP tokens, while the **Cortex-M4** processes CapSense gesture PINs and transmits credentials via **BLE HID Keyboard** (auto-typing your 6-digit passcode into your laptop/phone).

---

## 🛡️ Security Model & Architecture

| Core Domain | Role & Responsibilities | Security Privileges |
|---|---|---|
| **Cortex-M0+** *(Secure Enclave)* | • Stores Base32 Secret Seed (`JBSWY3DPEHPK3PXP`) in protected flash.<br>• Computes HMAC-SHA1 RFC 6238 OTP tokens.<br>• Validates PIN attempts with anti-bruteforce delay. | **Privileged Secure**<br>Direct crypto hardware access; M4 cannot read key memory. |
| **Cortex-M4** *(Application / UI)* | • Scans CapSense 5-segment linear slider for unlock gesture.<br>• Dispatches token requests over IPC to M0+.<br>• Emulates BLE HID Keyboard & types passcode + `[ENTER]`. | **Non-Secure App Domain**<br>Handles wireless stack and user interactions. |
| **IPC Pipe** *(Inter-Core Mailbox)* | Hardware IPC register / shared memory queue for nonces, challenge strings, and 6-digit passcode passing. | **Sanitized IPC Buffer**<br>Hardware semaphore lock. |

---

## 🌟 ZERO-HARDWARE ADVANTAGE (No Wiring Required!)

This project runs **100% on the board's factory hardware**:
- **NO jumper wires**
- **NO breadboard**
- **NO external sensors**

The **onboard CapSense slider**, **Button 0**, and **Bluetooth Low Energy (BLE)** handle the complete authentication flow.

---

## 🖐️ How the Gesture Unlock Works

To prevent unauthorized passcode typing, the token stays locked until you perform the multi-stage gesture:

```
Step 1: Touch LEFT side of slider (Pos 10-30) ➔ LED blinks once (State 1)
Step 2: Touch RIGHT side of slider (Pos 70-90) ➔ LED blinks twice (State 14)
Step 3: Tap Button 0 ➔ Enclave Unlocks! (State 0)
        ➔ 6-digit TOTP is auto-typed into your computer in ~30ms!
```

---

## 📋 ModusToolbox Step-by-Step Setup

### Step 1: Create or Open a Dual-Core Project
1. Open **ModusToolbox 3.x** ➔ **Project Creator**.
2. Select Board: **`CY8CKIT-062-WIFI-BT`**.
3. Template: Choose **`Dual-Core FreeRTOS: Empty Application`** (or **`BLE HID Keyboard`**).

### Step 2: Configure Peripherals in Device Configurator
1. Open **Device Configurator**:
   - Check **CapSense**: Enable `LinearSlider0` (5 segments) and `Button0`.
   - Check **BLE**: Enable Bluetooth Low Energy block.
   - Check **IPC**: Enable IPC Pipe between CM0+ and CM4.
2. Click **Save** (`Ctrl+S`).

### Step 3: Copy Code Files into your ModusToolbox Project
Copy the files from this directory:
- **`firmware/m0_crypto_enclave/main.c`** ➔ Paste into your project's CM0+ `main.c`
- **`firmware/m4_app/main.c`** ➔ Paste into your project's CM4 `main.c`
- **`firmware/m4_app/ble_hid_service.c`** & **`ble_hid_service.h`** ➔ Paste into CM4 `src/`
- **`firmware/common/ipc_protocol.h`** ➔ Paste into shared `include/`

### Step 4: Build & Program
1. Click **Build Application** (`make build`).
2. Connect your **CY8CKIT-062-WIFI-BT** via KitProg3 Micro-USB.
3. Click **Program (KitProg3_MiniProg4)**.

---

## ⚡ How to Pair & Test

1. On your PC / Mac / Smartphone, open **Bluetooth Settings** ➔ **Add Device**.
2. Select **`PSoC6-2FA-Token`** and pair it. (It pairs as a standard Bluetooth Wireless Keyboard).
3. Open **Notepad**, **Google Login**, or any text field where you want to type.
4. Put your finger on the board:
   - Slide **Left** on the slider
   - Slide **Right** on the slider
   - Tap **Button 0**
5. Watch the board automatically type the 6-digit TOTP code and hit `[Enter]`!
