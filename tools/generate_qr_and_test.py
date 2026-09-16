#!/usr/bin/env python3
"""
Google Authenticator QR Code Generator & TOTP Verification CLI
Secret Seed: JBSWY3DPEHPK3PXP (Same key protected in PSoC 6 Cortex-M0+ Enclave)
"""

import time
import hmac
import hashlib
import struct
import base64

SECRET_BASE32 = "JBSWY3DPEHPK3PXP"
TIME_STEP = 30

def get_hotp_token(secret, intervals_no):
    key = base64.b32decode(secret, True)
    msg = struct.pack(">Q", intervals_no)
    h = hmac.new(key, msg, hashlib.sha1).digest()
    o = h[19] & 15
    h_code = (struct.unpack(">I", h[o:o+4])[0] & 0x7fffffff) % 1000000
    return f"{h_code:06d}"

def get_totp_token(secret):
    return get_hotp_token(secret, intervals_no=int(time.time()) // TIME_STEP)

def main():
    print("=" * 65)
    print("  PSoC 6 Dual-Core 2FA Token - Host Verification Tool")
    print(f"  Protected Seed: {SECRET_BASE32}")
    print("=" * 65)

    current_otp = get_totp_token(SECRET_BASE32)
    seconds_remaining = TIME_STEP - (int(time.time()) % TIME_STEP)
    print(f"\n[*] Current Live RFC 6238 TOTP Passcode: >>> {current_otp} <<<")
    print(f"[*] Valid for next {seconds_remaining} seconds.")
    print("\n[*] When you execute the CapSense gesture on PSoC 6:")
    print("    1. Touch Left Slider (Segment 1)")
    print("    2. Touch Right Slider (Segment 4)")
    print("    3. Tap Button 0")
    print(f"    The board will auto-type this EXACT passcode ({current_otp}) + [ENTER]!\n")
    print("=" * 65)

if __name__ == "__main__":
    main()
