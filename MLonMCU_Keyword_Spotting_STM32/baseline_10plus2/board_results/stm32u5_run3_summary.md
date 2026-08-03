# STM32U5 Run 3 Summary

Source reports:

- `network_analyze_report.txt`
- `network_generate_report.txt`
- `network_validate_report.txt`

## Setup

- Target: STM32U5, detected as STM32U575/585 at `160 MHz`
- Model: `kws_u5_baseline_int8.tflite`
- Input: `mcu/test_vectors/kws_test_inputs_int8.npy`
- Input tensor: int8 `[1, 49, 10, 1]`, 490 bytes
- Output tensor: int8 `[1, 12]`, 12 bytes
- Optimization: balanced
- Runtime: ST.AI `v12.0.0`

## Static Model Numbers

- MACC: `123,932`
- Weights: `2,016 B`
- Activations / tensor arena: `4,224 B`
- Total generated flash estimate: `26,082 B`
- Total generated RAM estimate: `4,528 B`
- Input/output buffers are included in the activation buffer.

## Target Validation

- Samples: `12`
- Smoke-test classification accuracy: `12/12`
- C-model vs target RMSE: `0`
- C-model vs target cosine similarity: `1.0`

## Latency

- Inference time: `3.787 ms/sample`
- CPU cycles: `605,900`
- Cycles/MACC: `4.89`
- MACC/cycle: `0.205`
- Network initialization time: `0.007 ms`

## Notes

This is an inference-only result using precomputed MFCC vectors. It does not include audio acquisition or MFCC preprocessing latency.
