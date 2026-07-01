# Final b36 Model Selection

## Selected Model

The final accuracy-oriented model is:

`kws_sc35_n6_logmel_accuracy_b36`

It uses the `n6_logmel_accuracy` architecture with 36 base channels, a `[49, 40, 1]` log-mel input, and 36 outputs for 35 command words plus silence.

## Candidate Comparison

| Experiment | Variant | Channels | Float accuracy | Int8 accuracy | TFLite size |
|---|---|---:|---:|---:|---:|
| `kws_sc35_n6_logmel_accuracy_b36` | `n6_logmel_accuracy` | 36 | 94.67% | 94.70% | 626.20 KiB |
| `kws_sc35_n6_logmel_accuracy_b28` | `n6_logmel_accuracy` | 28 | 92.99% | 92.98% | 386.75 KiB |
| `kws_sc35_n6_logmel_accuracy_b28_mildaug` | `n6_logmel_accuracy` | 28 | 92.41% | 92.38% | 386.75 KiB |
| `kws_sc35_n6_logmel_compact` | `n6_logmel_compact` | 24 | 72.60% | 74.37% | 69.93 KiB |

Increasing the base width from 28 to 36 improved int8 test accuracy by 1.72 percentage points:

```text
94.70% - 92.98% = 1.72 percentage points
```

The additional representational capacity improved discrimination across the full 35-word vocabulary. Mild waveform augmentation did not improve the b28 result under the tested configuration.

## Resource Cost

The accuracy increase required a larger model:

```text
626.20 KiB - 386.75 KiB = 239.45 KiB
626.20 / 386.75 = 1.62x
```

The b36 network also increased computation from 38.87 MMACC to 64.16 MMACC. Its U5 CPU latency increased from 373.354 ms to 607.413 ms, while Neural-ART latency increased from 3.821 ms to 6.229 ms. Both versions remained compatible with the target memory limits.

## Board Validation

| Target | Mode | Label accuracy | Correct | Latency | Weights | Activations | MACC |
|---|---|---:|---:|---:|---:|---:|---:|
| STM32U5 | CPU | 94.33% | 1698 / 1800 | 607.413 ms | 598.68 KiB | 52.60 KiB | 64,156,644 |
| STM32N6 | CPU | 94.33% | 1698 / 1800 | 194.461 ms | 598.68 KiB | 52.35 KiB | 64,156,644 |
| STM32N6 | Neural-ART | 94.22% | 1696 / 1800 | 6.229 ms | 595.160 KiB | 80.391 KiB | about 64.3 M |

| Comparison | Speedup |
|---|---:|
| N6 CPU vs U5 CPU | 3.12x |
| N6 Neural-ART vs N6 CPU | 31.22x |
| N6 Neural-ART vs U5 CPU | 97.51x |

The board results preserve the Python test accuracy closely. The two-label difference on Neural-ART is small and is consistent with minor numerical changes around decision boundaries.

## Quantization Result

The float model reached 94.67%, and the full-int8 export reached 94.70%. The 0.03 percentage-point increase is within normal evaluation variation caused by small logit shifts after quantization. It does not establish that quantization improves generalization; it establishes that quantization caused no measurable accuracy penalty on this test set.

Full-int8 reduced the model from 2,390.6 KiB to 626.2 KiB, a 3.82x reduction, while retaining int8 input and output tensors for the embedded deployment path.

## Selection Rationale

The b36 model was selected because it produced the highest measured accuracy while still fitting and executing on both boards. The U5 result demonstrates the upper practical limit of CPU-only deployment for this architecture: the model fits, but its 607 ms inference time dominates the live loop. The N6 Neural-ART result shows that the same accuracy-oriented network can run in 6.229 ms when mapped to dedicated AI hardware.

The b28 and compact models remain useful comparison points. They quantify how much latency and storage can be recovered when accuracy is traded away, rather than representing competing final models.
