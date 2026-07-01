# KWS Microphone Smoke Test

This copied N6 project is temporarily wired to test the X-NUCLEO-CCA02M2 microphones before the AI loop starts.

## Hardware

- Connect only the N6 board to the PC for flashing, power, and UART logs.
- The X-NUCLEO-CCA02M2 does not need its USB connector for this embedded test.
- Expected first wiring:
  - `MIC_CLK_NUCLEO` -> `PE2`
  - `MIC_PDM12` -> `PB2`
  - `3V3` -> `3V3`
  - `GND` -> `GND`
- On the NUCLEO-N657X0-Q ST morpho connector, this means `PE2/CN15-30` for clock and `PB2/CN15-10` for data.
- On the CCA02M2, the SAI routing expects `SB25` closed for `MIC_PDM12` and `SB26` closed for `MIC_CLK_NUCLEO`.
- For on-board microphones, place `J2` in position `1-2`, leave `J3` open, and close `SB9` if you want both on-board microphones on the `MIC_PDM12` pair.
- If `SB25`/`SB26` are open, the CCA02M2 connector pins can look wired but still not carry mic data/clock.

## What To Expect

After flashing, open the N6 virtual COM port at `115200`.

To avoid CubeIDE/CubeAI Studio waiting for GDB after a successful flash, you can flash this smoke-test image from PowerShell:

Before flashing external flash on the N6:

- Set `BOOT0=0`
- Set `BOOT1=1`
- Power-cycle or reset the board

```powershell
cd C:\Users\lucag\MLonMCU\Project
.\scripts\flash_n6_mic_smoke_test.ps1
```

The script deliberately does not ask CubeProgrammer to run the MCU after flashing. On this N6 setup the flash can verify correctly while the final reset/run command still reports `Unable to run MCU`.

After flashing, run from external flash:

- Set `BOOT0=0`
- Set `BOOT1=0`
- Power-cycle or reset the board

For the temporary live-demo bring-up, the app can also be started the same way CubeAI Studio starts validation: keep `BOOT0=0`, `BOOT1=1`, do not press reset after this command, and run:

```powershell
.\scripts\start_n6_app_via_fsbl.ps1
```

Then open the serial log:

```powershell
.\scripts\read_serial.ps1 -Port COM4
```

You should see lines like:

```text
MIC: smoke-test firmware booted; starting SAI/PDM setup
MIC: waiting 4s before GPIO probe so the serial terminal can attach
MIC: GPIO probe before SAI alternate-function setup
MIC GPIO probe DATA_PB2_CN15_10 high/32: nopull=... pulldown=... pullup=...
MIC: SAI1/PDM smoke test ready, PDM clock target=2048 kHz, clk_af=2, data_af=2, PDMCR=...
MIC: wiring expected: CLK=PE2/CN15-30, DATA=PB2/CN15-10, GND+3V3 common
MIC raw[0]: ...
MIC[0]: density=501/1000 dc=... mean_abs=... min=... max=... samples=...
```

Speak or clap near the microphones. `mean_abs`, `min`, and `max` should move noticeably. `density` should stay roughly near `500/1000`.

## If It Does Not Work

- If STM32CubeProgrammer says `Download verified successfully` and then later says `Target is not responding`, the flash step worked. Treat it as a debugger/reconnect issue first and check the UART output.
- If CubeIDE cannot keep a debug connection, try `Connect under reset`, `Hardware reset`, and a lower SWD frequency such as `4000 kHz` or `1000 kHz`.
- If you see the boot banner but nothing after it, the firmware reached the smoke test and is hanging/failing during SAI/PDM setup.
- If you get `capture failed`, the SAI is not seeing usable PDM data or the selected pins/clock line are wrong.
- If `MIC raw` is all `ffff` and `density=1000/1000`, the PDM data line is stuck high. Check that `MIC_PDM12` really reaches `PB2/CN15-10`, that the CCA02M2 `MIC_PDM12` source selector is on the on-board microphone path, and that the PDM clock reaches the CCA02M2.
- For the current SAI smoke test, check `SB25`, `SB26`, `J2`, `J3`, and optionally `SB9` before changing firmware pins again.
- If a GPIO probe follows both pull-down and pull-up, that pin is probably floating or not connected to the microphone data net.
- If the stats are almost constant, check the CCA02M2 solder bridges/source selector and the clock/data wiring.
- If there is no UART output, check that you opened the correct COM port for the N6 ST-LINK.

## Return To AI Mode

When microphone capture works, set this macro to `0` in `kws_mic_smoke_test.h`:

```c
#define KWS_MIC_SMOKE_TEST_ENABLE 0
```

Then the project will boot into the normal CubeAI loop again.
