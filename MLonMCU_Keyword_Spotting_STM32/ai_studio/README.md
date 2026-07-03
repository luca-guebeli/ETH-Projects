# STM32Cube.AI Studio artifacts

This directory contains curated snapshots of the board-validation runs used in the project. IDE workspaces, vendor libraries, compiler objects, and uncompressed validation tensors are intentionally excluded.

## Final b36 runs

| Directory | Target | Execution path | Accuracy | Latency |
|---|---|---|---:|---:|
| `u5_run15_cpu` | B-U585I-IOT02A | STM32U5 CPU | 94.33% | 607.4 ms |
| `n6_run23_cpu` | NUCLEO-N657X0-Q | STM32N6 CPU | 94.33% | 194.5 ms |
| `n6_run24_neural_art` | NUCLEO-N657X0-Q | STM32N6 Neural-ART | 94.22% | 6.23 ms |

These runs use the final full-int8 b36 model and the same balanced 1,800-sample validation set.

## Initial 10+2 baseline smoke runs

| Directory | Target | Execution path | Smoke latency |
|---|---|---|---:|
| `baseline_u5_run3_cpu` | B-U585I-IOT02A | STM32U5 CPU | 3.787 ms |
| `baseline_n6_run1_cpu` | NUCLEO-N657X0-Q | STM32N6 CPU | 0.670 ms |
| `baseline_n6_run2_neural_art` | NUCLEO-N657X0-Q | STM32N6 Neural-ART | 0.131 ms |

The smoke runs use 12 vectors, one per class. The stronger 1,200-sample baseline evaluation is stored under `baseline_10plus2/board_results/`.

## Snapshot contents

- `result.json`: structured analysis, memory, and performance data.
- `run-settings.json`: target, validation, optimization, accelerator, and memory-pool configuration.
- `project.stai`: STM32Cube.AI Studio project configuration.
- `*.ioc`: generated target configuration.
- `metadata.json`: run name and creation timestamp.
- `reports/`: compatibility, generation, numerical comparison, and on-target timing reports.
- `generated/`: generated deployment sources retained where they are not already represented by the final firmware tree.
- `network_val_io.npz`: saved validation tensors for target-specific outputs.
- `shared/`: validation archives stored once when CPU runs produced byte-identical outputs.

The U5 generated network sources are kept only under `firmware/u5/AI/App`; the duplicate Studio copy was removed. Studio-generated machine-local paths remain in the original manifests and reports because they are part of the run record.

Processed label accuracy and confusion matrices are stored under `results/metrics/` and `baseline_10plus2/board_results/`.