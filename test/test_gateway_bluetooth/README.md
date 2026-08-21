# WT32 E22 gateway Bluetooth test

This test firmware keeps the production `gateway_wt32` build unchanged. It
reuses the gateway's existing E22 UART pins, 9600 8-N-1 settings, frame parser,
and value validation, then forwards valid measurements over Classic Bluetooth
SPP as ASCII CSV.

Bluetooth device name: `WT32-E22-Gateway`

Output records:

```text
TEMP,<sequence>,<terminalUptimeMs>,<temperatureC>
VIB,<sequence>,<terminalUptimeMs>,<rmsAmplitudeG>,<peakAmplitudeG>
```

The same Bluetooth stream also contains Teleplot records:

```text
>gateway_temperature_c:<temperatureC>
>gateway_vibration_rms_g:<rmsAmplitudeG>
>gateway_vibration_peak_g:<peakAmplitudeG>
```

## Build

```powershell
pio run -e gateway_wt32_bluetooth_test
```

In VS Code, open PlatformIO **Project Tasks**, select
`gateway_wt32_bluetooth_test`, and click **Upload** under that environment. The
environment inherits the gateway upload port (`COM4`) from `gateway_wt32`.
Confirm that the WT32 is actually connected on COM4 before uploading.

## Pair with Windows

1. Upload the test firmware to the WT32 after confirming the upload port.
2. In Windows Bluetooth settings, pair with `WT32-E22-Gateway`.
3. Open **More Bluetooth settings**, then the **COM Ports** tab, and note the
   outgoing COM port assigned to `WT32-E22-Gateway`.
4. Keep other serial-terminal applications closed while running the receiver.

## Receive on the PC

The receiver requires Python 3.10 or newer and pyserial. On this workstation,
the script defaults to the WT32 outgoing Bluetooth port `COM5`, so opening
`receive_gateway_bluetooth.py` in VS Code and clicking **Run Python File** is
enough to start the Bluetooth connection. No command-line argument or manual
virtual-environment activation is required.

The equivalent command is:

```powershell
python -m pip install pyserial
python test\test_gateway_bluetooth\receive_gateway_bluetooth.py --list-ports
python test\test_gateway_bluetooth\receive_gateway_bluetooth.py
```

If Windows assigns a different outgoing port after the device is re-paired,
override the script-specific default with `--port COMx`. This default belongs
only to this Python script and does not change any other VS Code or serial-port
configuration. The baud argument used by pyserial does not change the Bluetooth
radio rate; it is only required when opening the virtual COM port.

## Plot over Bluetooth in Teleplot

1. In VS Code, run **Teleplot: Start teleplot session** or click **Teleplot** in
   the status bar.
2. Leave Teleplot's serial connection disconnected. The Python receiver is the
   only application that opens `COM5` and forwards measurements to Teleplot over
   UDP `127.0.0.1:47269`.
3. Open `receive_gateway_bluetooth.py` and click **Run Python File**.
4. Plot `gateway_temperature_c`, `gateway_vibration_rms_g`, and
   `gateway_vibration_peak_g`.

Keep other serial-terminal applications closed while the receiver is running;
only one application can open the Bluetooth COM port at a time.
