import sys
import threading
import serial

if sys.platform.startswith("linux"):
    PORT = "/dev/serial/by-id/usb-STMicroelectronics_STLINK-V3_002900383335510A33383531-if02"   # ST-LINK. Converter: /dev/ttyUSB0. Windows: COMx

ser = serial.Serial(PORT, 
                    115200, # baudrate
                    timeout=1)

def reader():
    while True:
        line = ser.readline().decode(errors="ignore").strip()
        if line:
            print(line)     # target, velocity, angle (tab-separated)

threading.Thread(target=reader, daemon=True).start()

while True:
    cmd = input()           # e.g. M1.57
    ser.write((cmd + "\n").encode())