################################################################################
# ModusToolbox Makefile for PSoC 6 Dual-Core 2FA Security Token
# Target: CY8CKIT-062-WIFI-BT (Dual ARM Cortex-M4 / Cortex-M0+)
################################################################################

TARGET = CY8CKIT-062-WIFI-BT
APPNAME = DualCore_2FA_Token
TOOLCHAIN = GCC_ARM
CONFIG = Release

# Enable Dual-Core, CapSense, Retarget-IO, and BLE components
COMPONENTS = CAPSENSE RETARGET_IO BLE FREERTOS

OPTIMIZATION = -O2

# Core specific sources
SOURCES += \
    m0_crypto_enclave/main.c \
    m4_app/main.c \
    m4_app/ble_hid_service.c

INCLUDES += \
    common \
    m0_crypto_enclave \
    m4_app

include $(SEARCH_recipe-make)/make/core/main.mk
