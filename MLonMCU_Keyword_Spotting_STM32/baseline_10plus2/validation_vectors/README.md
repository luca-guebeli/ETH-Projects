# Balanced 100-Per-Class Validation Set

Use this set for the next board-side validation run.

## Contents

- `kws_test_inputs_int8.npy`: input file for STM32Cube AI Studio
- `kws_test_labels.npy`: expected class IDs for offline scoring
- `kws_test_vectors_int8.npz`: inputs, labels, and source indices in one file
- `kws_test_inputs_int8_flat.csv`: flattened fallback format
- `kws_test_vectors.h`: C header, mainly for firmware-side experiments, not needed for Cube AI Studio validation

## Shape

```text
inputs: (1200, 49, 10, 1), int8
labels: (1200,), int32
class balance: 100 samples per class
```

## Cube AI Studio Setup

Set:

```text
Input data: My data
Input file: mcu/validation_sets/balanced_100_per_class/kws_test_inputs_int8.npy
Output data: No data
Mode: On target
```

Run this on:

1. STM32U5
2. STM32N6 CPU-only
3. STM32N6 Neural-ART

## Score A Saved Cube Output

After Cube AI Studio creates `network_val_io.npz`, evaluate it with:

```powershell
C:\Users\lucag\.cache\codex-runtimes\codex-primary-runtime\dependencies\python\python.exe scripts\evaluate_cube_outputs.py --outputs <path-to-network_val_io.npz> --labels mcu\validation_sets\balanced_100_per_class\kws_test_labels.npy --out-json results\metrics\<run-name>_balanced100_accuracy.json --out-confusion-csv results\metrics\<run-name>_balanced100_confusion.csv
```

The script uses `c_outputs_1` by default and computes argmax classification accuracy.
