# Results Deep Dive

This document consolidates the deployment results for the final b36 model and the earlier b28 and compact models. The comparison shows how accuracy, model size, memory use, and latency changed during development.

## 0. Final b36 Headline Result

Final accuracy model:

`kws_sc35_n6_logmel_accuracy_b36_int8.tflite`

| Target | Mode | Label accuracy | Correct | Inference latency | Speedup vs U5 |
|---|---|---:|---:|---:|---:|
| STM32U5 | CPU | 94.33% | 1698 / 1800 | 607.413 ms | 1.00x |
| STM32N6 | CPU | 94.33% | 1698 / 1800 | 194.461 ms | 3.12x |
| STM32N6 | Neural-ART | 94.22% | 1696 / 1800 | 6.229 ms | 97.51x |

The same b36 model is accurate on all three target paths. The U5 can run it, but it is not responsive at about 607 ms per inference. The N6 Neural-ART path keeps the same high-accuracy model practical at about 6.2 ms per inference.

Compared with b28:

| Item | b36 | b28 | Ratio/change |
|---|---:|---:|---:|
| Int8 Python test accuracy | 94.70% | 92.98% | +1.72 pp |
| Board label accuracy, CPU | 94.33% | 93.00% | +1.33 pp |
| TFLite size | 626.20 KiB | 386.75 KiB | 1.62x larger |
| MACC | 64.16 M | 38.87 M | 1.65x more |
| U5 CPU latency | 607.413 ms | 373.354 ms | 1.63x slower |
| N6 CPU latency | 194.461 ms | 106.120 ms | 1.83x slower |
| N6 Neural-ART latency | 6.229 ms | 3.821 ms | 1.63x slower |

This is the final trade-off: b36 is better for accuracy; b28 is better for compactness and latency.

## 1. Previous b28 Reference Result

The previous fair comparison used the same b28 model and the same validation vectors across all board modes:

`kws_sc35_n6_logmel_accuracy_b28_int8.tflite`

Targets:

1. STM32U5 CPU.
2. STM32N6 CPU.
3. STM32N6 Neural-ART.

Validation input:

`kws_sc35_n6_logmel_accuracy_b28_balanced_50_per_class`

This validation pack has:

- 36 classes,
- 50 samples per class,
- 1800 total samples,
- int8 inputs already quantized using the final model input scale and zero point.

## 2. Previous b28 Accuracy Result

Label accuracy from the saved board outputs:

| Target | Mode | Accuracy | Wrong samples |
|---|---|---:|---:|
| STM32U5 | CPU | 93.00% | 126 / 1800 |
| STM32N6 | CPU | 93.00% | 126 / 1800 |
| STM32N6 | Neural-ART | 93.00% | 126 / 1800 |

This means the accelerated N6 path preserved the same top-1 decisions as the CPU path on this balanced validation pack.

## 3. Inference Latency

Cube.AI target validation reported:

| Target | Mode | Latency per sample |
|---|---|---:|
| STM32U5 | CPU | 373.354 ms |
| STM32N6 | CPU | 106.120 ms |
| STM32N6 | Neural-ART | 3.821 ms |

Speedup calculations:

```text
N6 CPU vs U5 CPU = 373.354 / 106.120 = 3.52x
N6 NPU vs N6 CPU = 106.120 / 3.821 = 27.77x
N6 NPU vs U5 CPU = 373.354 / 3.821 = 97.70x
```

These speedups are based on model inference only, not complete microphone end-to-end latency.

## 4. Why The N6 CPU Is Faster Than U5 CPU

U5 CPU report:

- CPU cycles: 59,736,612
- latency: 373.354 ms

Approximate effective clock:

```text
59,736,612 cycles / 0.373354 s = 160.0 MHz
```

N6 CPU report:

- CPU cycles: 63,672,035
- latency: 106.120 ms

Approximate effective clock:

```text
63,672,035 cycles / 0.106120 s = 600.0 MHz
```

Interpretation:

- The CPU-only N6 run is faster mainly because the CPU is running at a much higher effective frequency.
- The cycle counts are similar, so CPU-only speedup is not magic: it is mostly a faster CPU/clock and platform.
- The truly special N6 result is the Neural-ART accelerator path.

## 5. What Neural-ART Changes

N6 CPU:

- latency: 106.120 ms

N6 Neural-ART:

- latency: 3.821 ms

The accelerator makes the same model about 27.77x faster than N6 CPU.

This matters because the final model is too slow for a very responsive U5 CPU demo:

- 373 ms per inference is noticeable.
- 3.8 ms per inference is effectively instant compared with a 1 second audio window.

The N6 Neural-ART result proves that a higher-accuracy model can still be practical when dedicated AI hardware is available.

## 6. Memory Use

### U5 CPU

| Item | Value |
|---|---:|
| Weights | 372,460 B = 363.73 KiB |
| Activations | 43,032 B = 42.02 KiB |
| MACC | 38,867,620 |

### N6 CPU

| Item | Value |
|---|---:|
| Weights | 372,460 B = 363.73 KiB |
| Activations | 41,692 B = 40.71 KiB |
| MACC | 38,867,620 |

### N6 Neural-ART

| Item | Value |
|---|---:|
| Weights in octoFlash | 360.980 KiB |
| Activations in npuRAM5 | 53.594 KiB |
| Total reported model memory | 414.574 KiB |

Interpretation:

- The model is memory-feasible on both boards.
- On U5 the limitation is latency, not memory.
- On N6 Neural-ART the model is both memory-feasible and fast.

## 7. Cross Accuracy Is Not Classification Accuracy

Cube.AI cross accuracy compares generated target outputs against reference model outputs numerically.

It uses metrics like:

- RMSE,
- MAE,
- cosine similarity.

For the previous b28 model:

| Target | Mode | RMSE | MAE | Cosine |
|---|---|---:|---:|---:|
| STM32U5 | CPU | 0.012860439 | 0.002789447 | 0.999996 |
| STM32N6 | CPU | 0.012860439 | 0.002789447 | 0.999996 |
| STM32N6 | Neural-ART | 0.048514392 | 0.026446799 | 0.999937 |

The NPU path is not bit-identical to the reference model, which gives it a higher RMSE than the CPU path. Its cosine similarity remains extremely high, and the top-1 label accuracy on the validation set remained 93.00%.

## 8. Compact Baseline Comparison

The older compact log-mel model:

`kws_sc35_n6_logmel_compact`

| Model | Accuracy | TFLite size | MACC | U5 latency | N6 Neural-ART latency |
|---|---:|---:|---:|---:|---:|
| Compact log-mel | about 74-78% | 69.93 KiB | 2.73 M | 32.800 ms | 0.651 ms |
| Final b28 | about 93% | 386.75 KiB | 38.87 M | 373.354 ms | 3.821 ms |

Interpretation:

- Compact model: excellent for speed and memory, weak for full 35-word accuracy.
- Final model: much more accurate, much more compute-heavy.
- N6 Neural-ART makes the final model viable despite the increased compute.

## 9. Interpretation Of The Compact Result

The approximately 78% compact result represents a different operating point rather than a failed version of b36. It tested how small and fast a full-vocabulary model could be made. The b28 and b36 experiments then increased capacity to determine how much accuracy could be recovered while preserving board compatibility. Together, the models describe an explicit size-speed-accuracy trade-off.

## 10. Final Comparison Summary

| Platform | Mode | Accuracy | Inference latency | Speedup vs U5 |
|---|---|---:|---:|---:|
| STM32U5 | CPU | 94.33% | 607.413 ms | 1.00x |
| STM32N6 | CPU | 94.33% | 194.461 ms | 3.12x |
| STM32N6 | Neural-ART | 94.22% | 6.229 ms | 97.51x |

The final b36 int8 model keeps approximately 94.2-94.3% label accuracy across all targets. The U5 can execute it within its memory limits, while the N6 Neural-ART accelerator runs the same network about 97.5 times faster than the U5 CPU.
