# Deployment Results

## Measurement Scope

The board results separate three quantities that answer different questions:

- **Python test accuracy** measures the exported model on the complete Speech Commands test split.
- **Board label accuracy** scores saved target outputs against a balanced 1,800-sample validation set.
- **Inference latency** measures only the deployed network. It excludes microphone capture, feature extraction, filtering, and display output.

Live end-to-end behavior is documented separately in [`11_end_to_end_demo_deep_dive.md`](11_end_to_end_demo_deep_dive.md).

## Final Model Selection

The final model is `kws_sc35_n6_logmel_accuracy_b36_int8.tflite`. It uses a `49 x 40 x 1` log-mel input and 36 outputs for 35 command words plus silence.

| Experiment | Channels | Int8 test accuracy | TFLite size |
|---|---:|---:|---:|
| b36 accuracy model | 36 | 94.70% | 626.20 KiB |
| b28 accuracy model | 28 | 92.98% | 386.75 KiB |
| b28 with mild augmentation | 28 | 92.38% | 386.75 KiB |
| compact log-mel model | 24 | 74.37% | 69.93 KiB |

Increasing the base width from 28 to 36 improved int8 test accuracy by 1.72 percentage points. The model became 1.62 times larger and increased computation from 38.87 MMACC to 64.16 MMACC. It was selected because it produced the highest measured accuracy while still fitting and executing on both target boards.

## Final b36 Board Validation

All three runs used the same full-int8 model and the same balanced validation pack with 36 classes and 50 samples per class.

| Target | Execution path | Correct | Label accuracy | Inference latency |
|---|---|---:|---:|---:|
| STM32U5 | Cortex-M33 CPU | 1,698 / 1,800 | 94.33% | 607.413 ms |
| STM32N6 | Cortex-M55 CPU | 1,698 / 1,800 | 94.33% | 194.461 ms |
| STM32N6 | Neural-ART | 1,696 / 1,800 | 94.22% | 6.229 ms |

| Comparison | Speedup |
|---|---:|
| N6 CPU vs U5 CPU | 3.12x |
| N6 Neural-ART vs N6 CPU | 31.22x |
| N6 Neural-ART vs U5 CPU | 97.51x |

The two-label difference on Neural-ART is small and is consistent with numerical changes around decision boundaries. The accelerated path preserved essentially the same classification behavior while changing the latency class of the application.

## Resource Use

| Target | Weights | Activations | Model complexity |
|---|---:|---:|---:|
| STM32U5 CPU | 598.68 KiB | 52.60 KiB | 64,156,644 MACC |
| STM32N6 CPU | 598.68 KiB | 52.35 KiB | 64,156,644 MACC |
| STM32N6 Neural-ART | 595.16 KiB | 80.39 KiB | approximately 64.2 MMACC |

The N6 Neural-ART report places total model memory at approximately 675.55 KiB. The b36 model is memory-feasible on both boards; the principal U5 limitation is inference latency.

## Why The N6 CPU Is Faster

The CPU-only comparison is mostly explained by clock frequency and core class:

| Target | Measured cycles | Latency | Effective clock |
|---|---:|---:|---:|
| STM32U5 CPU | 97,186,139 | 607.413 ms | approximately 160 MHz |
| STM32N6 CPU | 116,676,655 | 194.461 ms | approximately 600 MHz |

The N6 CPU uses more cycles for this generated implementation but completes them at a much higher clock rate on a Cortex-M55. Dedicated Neural-ART acceleration provides the larger architectural gain, reducing the same b36 inference from 194.461 ms to 6.229 ms on the N6.

## Earlier Operating Points

The b28 model established a smaller high-accuracy operating point:

| Target | Execution path | Accuracy | Latency | Weights | Activations |
|---|---|---:|---:|---:|---:|
| STM32U5 | CPU | 93.00% | 373.354 ms | 363.73 KiB | 42.02 KiB |
| STM32N6 | CPU | 93.00% | 106.120 ms | 363.73 KiB | 40.71 KiB |
| STM32N6 | Neural-ART | 93.00% | 3.821 ms | 360.98 KiB | 53.59 KiB |

The compact model established the low-memory, low-latency end of the design space:

| Target | Execution path | Accuracy | Latency | Weights | Activations |
|---|---|---:|---:|---:|---:|
| STM32U5 | CPU | 78.22% | 32.800 ms | 58.43 KiB | 17.96 KiB |
| STM32N6 | CPU | 78.22% | 6.127 ms | 58.43 KiB | 14.38 KiB |
| STM32N6 | Neural-ART | 78.44% | 0.651 ms | 58.43 KiB | 15.24 KiB |

These are different operating points rather than failed versions of b36. Together they quantify the trade-off between vocabulary accuracy, model size, and target latency.

## Cross Accuracy And Classification Accuracy

STM32Cube.AI cross accuracy compares generated target tensors with reference model tensors using RMSE, MAE, and cosine similarity. It does not measure correctness against dataset labels.

For b28, the CPU paths produced identical saved outputs and a cosine similarity of 0.999996 against the reference. Neural-ART produced slightly larger numerical differences with a cosine similarity of 0.999937, while top-1 label accuracy remained 93.00%.

The classification figures in this document were calculated separately by applying `argmax` to saved board outputs and comparing them with the expected labels.