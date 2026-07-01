# STM32Cube.AI Studio artifacts

This directory contains curated snapshots of the relevant board-validation runs. IDE metadata, vendor libraries, compiler objects, temporary workspaces and uncompressed validation tensors are intentionally excluded.

## Final b36 runs

| Directory | Target | Execution path | Accuracy | Latency |
|---|---|---|---:|---:|
| `u5_run15_cpu` | B-U585I-IOT02A | STM32U5 CPU | 94.33% | 607.4 ms |
| `n6_run23_cpu` | NUCLEO-N657X0-Q | STM32N6 CPU | 94.33% | 194.5 ms |
| `n6_run24_neural_art` | NUCLEO-N657X0-Q | STM32N6 Neural-ART | 94.22% | 6.23 ms |

These runs use the final full-int8 b36 model and the same balanced validation set.

## Initial 10+2 baseline smoke runs

| Directory | Target | Execution path | Smoke latency |
|---|---|---|---:|
| `baseline_u5_run3_cpu` | B-U585I-IOT02A | STM32U5 CPU | 3.787 ms |
| `baseline_n6_run1_cpu` | NUCLEO-N657X0-Q | STM32N6 CPU | 0.670 ms |
| `baseline_n6_run2_neural_art` | NUCLEO-N657X0-Q | STM32N6 Neural-ART | 0.131 ms |

These initial runs use 12 smoke vectors, one per class. The stronger 1,200-sample baseline evaluation is documented under `baseline_10plus2/board_results/`.

## Snapshot contents

- `result.json`: structured analysis and performance results.
- `run-settings.json`: target and validation configuration.
- `project.stai`: AI Studio project configuration.
- `*.ioc`: generated target configuration.
- `metadata.json` and `status.json`: run metadata.
- `reports/network_analyze_report.txt`: compatibility, operations and memory analysis.
- `reports/network_generate_report.txt`: generated implementation details.
- `reports/network_validate_report.txt`: on-target timing and numerical comparison.
- `generated/`: generated network source/blob files for final b36 runs.
- `network_val_io.npz`: compressed validation inputs and outputs where available.

The processed label accuracy and confusion matrices are stored under `results/metrics/` and `baseline_10plus2/board_results/`.

