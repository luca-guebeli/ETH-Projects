# Deployment Results

## Final b36 Model Board Runs

Final accuracy model:

`kws_sc35_n6_logmel_accuracy_b36_int8.tflite`

Validation pack:

`kws_sc35_n6_logmel_accuracy_b36_balanced_50_per_class`

This pack has 36 classes and 50 samples per class, so 1800 samples total.

| Target | Mode | Label accuracy | Latency per sample | CPU cycles | Notes |
|---|---:|---:|---:|---:|---|
| STM32U5 | CPU | 94.33% | 607.413 ms | 97,186,139 | CPU-only U5 path |
| STM32N6 | CPU | 94.33% | 194.461 ms | 116,676,655 | Same model on N6 Cortex-M55 CPU |
| STM32N6 | Neural-ART | 94.22% | 6.229 ms | `[317 3,736,857 280]` | Accelerator path |

Speedups:

| Comparison | Speedup |
|---|---:|
| N6 CPU vs U5 CPU | 3.12x |
| N6 Neural-ART vs N6 CPU | 31.22x |
| N6 Neural-ART vs U5 CPU | 97.51x |

The inference-only latency difference between U5 CPU and N6 Neural-ART is:

`607.413 ms - 6.229 ms = 601.184 ms`

So for the b36 model, a side-by-side U5-vs-N6 demo could show closer to a 600 ms inference gap, not the roughly 400 ms gap from b28.

## b36 Memory And Model Size

| Target | Mode | Weights | Activations/RAM | MACC |
|---|---:|---:|---:|---:|
| STM32U5 | CPU | 613,044 B = 598.68 KiB | 53,864 B = 52.60 KiB | 64,156,644 |
| STM32N6 | CPU | 613,044 B = 598.68 KiB | 53,604 B = 52.35 KiB | 64,156,644 |
| STM32N6 | Neural-ART | 595.160 KiB | 80.391 KiB in npuRAM5 | about 64.3 M |

The N6 Neural-ART report places total b36 model memory at 675.551 KiB.

## Previous b28 Model Board Runs

Final deployed model:

`kws_sc35_n6_logmel_accuracy_b28_int8.tflite`

Validation pack:

`kws_sc35_n6_logmel_accuracy_b28_balanced_50_per_class`

This pack has 36 classes and 50 samples per class, so 1800 samples total.

| Target | Mode | Label accuracy | Latency per sample | CPU cycles | Notes |
|---|---:|---:|---:|---:|---|
| STM32U5 | CPU | 93.00% | 373.354 ms | 59,736,612 | CPU-only U5 path |
| STM32N6 | CPU | 93.00% | 106.120 ms | 63,672,035 | Same model on N6 Cortex-M55 CPU |
| STM32N6 | Neural-ART | 93.00% | 3.821 ms | `[318 2,291,913 282]` | Accelerator path |

Speedups:

| Comparison | Speedup |
|---|---:|
| N6 CPU vs U5 CPU | 3.52x |
| N6 Neural-ART vs N6 CPU | 27.77x |
| N6 Neural-ART vs U5 CPU | 97.70x |

The inference-only latency difference between U5 CPU and N6 Neural-ART is:

`373.354 ms - 3.821 ms = 369.533 ms`

That was the source of the earlier roughly 400 ms delay estimate if both boards were run live with b28 and displayed side-by-side.

## Memory And Model Size

| Target | Mode | Weights | Activations/RAM | MACC |
|---|---:|---:|---:|---:|
| STM32U5 | CPU | 372,460 B = 363.73 KiB | 43,032 B = 42.02 KiB | 38,867,620 |
| STM32N6 | CPU | 372,460 B = 363.73 KiB | 41,692 B = 40.71 KiB | 38,867,620 |
| STM32N6 | Neural-ART | 360.980 KiB in octoFlash | 53.594 KiB in npuRAM5 | about 38.9 M |

For the N6 Neural-ART generated target, the report places:

- weights in octoFlash,
- activations in npuRAM5,
- total model memory around 414.574 KiB.

For the U5 generated target, the int8 model is practical in memory but slow for a responsive live 35-word model.

## Why N6 CPU Is Faster Than U5 CPU

It is mostly clock and core class, not a different model.

From the measured reports:

- U5 CPU: 59,736,612 cycles over 373.354 ms, which implies about 160 MHz effective CPU rate.
- N6 CPU: 63,672,035 cycles over 106.120 ms, which implies about 600 MHz effective CPU rate.

The N6 CPU run used a similar number of cycles but completed much faster. The N6 also uses a Cortex-M55 class CPU, while the U5 board is a lower-power MCU target. So the clean answer is:

"N6 CPU-only is faster because the N6 CPU runs at a much higher effective clock and belongs to a more performance-oriented MCU family. The accelerator is the real jump: Neural-ART reduces latency from 106 ms to 3.8 ms."

## Interpreting Cube.AI Reports

Cube.AI gives two different kinds of information:

1. Performance and memory information:
   - latency,
   - CPU cycles,
   - MACC,
   - memory placement,
   - generated code size.

2. Cross accuracy:
   - numerical agreement between reference model and generated C/NPU model.
   - examples: RMSE, MAE, cosine similarity.

Cross accuracy is not the same as dataset classification accuracy.

For the previous b28 runs:

| Target | Cross RMSE | Cross MAE | Cross cosine |
|---|---:|---:|---:|
| U5 CPU | 0.012860439 | 0.002789447 | 0.999996 |
| N6 CPU | 0.012860439 | 0.002789447 | 0.999996 |
| N6 Neural-ART | 0.048514392 | 0.026446799 | 0.999937 |

Even though Neural-ART has slightly larger numerical differences, the label accuracy on the 1800-sample validation pack stayed 93.00%.

## Older Compact Result

The compact log-mel model is still useful as a speed/size reference:

| Model | Target | Mode | Accuracy | Latency | Weights | Activations | MACC |
|---|---|---:|---:|---:|---:|---:|---:|
| compact | STM32U5 | CPU | 78.22% | 32.800 ms | 58.43 KiB | 17.96 KiB | 2,733,612 |
| compact | STM32N6 | CPU | 78.22% | 6.127 ms | 58.43 KiB | 14.38 KiB | 2,733,612 |
| compact | STM32N6 | Neural-ART | 78.44% | 0.651 ms | 58.43 KiB | 15.24 KiB | 2,733,612 |

This is the model to use when explaining the original 78% result. It was not "bad"; it was a deliberate tiny model. The later b28 and b36 models trade more compute and storage for much higher accuracy.
