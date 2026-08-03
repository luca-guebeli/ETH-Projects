# Balanced 100-Per-Class Validation Set

This directory contains the quantized validation set used for the stronger 10+2 baseline board comparison.

## Contents

- `kws_test_inputs_int8.npy`: input tensor for STM32Cube.AI Studio.
- `kws_test_labels.npy`: expected class IDs for offline scoring.
- `kws_test_vectors_int8.npz`: inputs, labels, and source indices in one archive.

## Shape

```text
inputs: (1200, 49, 10, 1), int8
labels: (1200,), int32
class balance: 100 samples per class
```

## STM32Cube.AI Studio setup

```text
Input data: My data
Input file: baseline_10plus2/validation_vectors/kws_test_inputs_int8.npy
Output data: No data
Mode: On target
```

The same input set was evaluated on STM32U5 CPU, STM32N6 CPU, and STM32N6 Neural-ART.

## Score a saved target output

After STM32Cube.AI Studio creates `network_val_io.npz`, run from the repository root:

```powershell
python scripts/evaluate_cube_outputs.py `
  --outputs <path-to-network_val_io.npz> `
  --labels baseline_10plus2/validation_vectors/kws_test_labels.npy `
  --out-json baseline_10plus2/board_results/<run-name>_accuracy.json `
  --out-confusion-csv baseline_10plus2/board_results/<run-name>_confusion.csv
```

The evaluator uses `c_outputs_1` by default and computes top-1 classification accuracy.