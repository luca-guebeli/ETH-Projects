# STM32N6 Runs Summary

Source reports:

- `KWS_MLonMCU_N6/run-1`: CPU-only ST.AI path
- `KWS_MLonMCU_N6/run-2`: Neural-ART / LL_ATON path

## Setup

- Target: STM32N6, detected as STM32N6xx
- Model: `kws_u5_baseline_int8.tflite`
- Input: `mcu/test_vectors/kws_test_inputs_int8.npy`
- Input tensor: int8 `[1, 49, 10, 1]`, 490 bytes
- Output tensor: int8 `[1, 12]`, 12 bytes
- Test set: 12 precomputed quantized MFCC vectors, one per class

## Results

| Metric | N6 CPU-only | N6 Neural-ART |
| --- | ---: | ---: |
| Inference latency | `0.670 ms` | `0.131 ms` |
| Speedup vs N6 CPU-only | `1.00x` | `5.11x` |
| Smoke-test argmax accuracy | `12/12` | `12/12` |
| Reference RMSE | `0.000000` | `0.256650` |
| Reference cosine similarity | `1.000000` | `0.999671` |
| Generated flash estimate | `20,218 B` | `17,640 B` |
| Generated RAM estimate | `9,248 B` | `6,013 B` |
| Activations / tensor arena | `8,912 B` | `6,000 B` |
| Weights / compiled weights | `2,016 B` | `1,600 B` |

## CPU-Only Details

- Runtime: ST.AI `v12.0.0`
- Device clocks: `600 / 400 MHz`
- MACC: `123,932`
- CPU cycles: `401,755`
- Cycles/MACC: `3.24`

## Neural-ART Details

- Runtime: ST Neural-ART / LL_ATON `v1.1.3`
- Device clocks: MCU `600 MHz`, NOC `400 MHz`, NPU `800 MHz`, NIC `800 MHz`
- Epochs: `7` total, `7` pure hardware / epoch-controller, `0` software, `0` hybrid
- Time split: `95.4%` hardware, `0.0%` software, `4.6%` software control
- Cycle buckets: software-control `2,834`, hardware `74,892`, software `801`
- Total cycle bucket sum: `78,527`

## Interpretation

The N6 CPU-only path is already much faster than U5 because the M55 runs at a higher clock and has a stronger runtime path. Neural-ART accelerates this tiny model by another `5.11x`, down to `0.131 ms`. The accelerated output is not bit-identical to the reference model, but the numerical error is small and all 12 smoke-test argmax classes match.

This is still inference-only. Audio acquisition and MFCC preprocessing are not included.
