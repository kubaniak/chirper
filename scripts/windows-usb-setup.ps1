# Run in an *Administrator* PowerShell on Windows (not inside WSL).
# Forwards the Pico / debug probe USB device into WSL2.

# 1. One-time install
winget install --exact --id dorssel.usbipd-win
# Optional, for the hardware design phase:
# winget install --exact --id KiCad.KiCad

# 2. Plug in the debug probe, then find its BUSID (VID 2e8a)
usbipd list

# 3. One-time per device: share it (replace 1-4 with your BUSID)
# usbipd bind --busid 1-4

# 4. Each time you plug it in: attach to WSL (no admin needed)
# usbipd attach --wsl --busid 1-4
#    or keep it attached across replugs:
# usbipd attach --wsl --auto-attach --busid 1-4

# 5. Verify inside WSL:  lsusb | grep 2e8a
