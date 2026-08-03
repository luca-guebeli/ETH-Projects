# Balanced 100-Per-Class Board Validation

All runs use the same `kws_u5_baseline_int8.tflite` model and the same balanced validation input:

```text
mcu/validation_sets/balanced_100_per_class/kws_test_inputs_int8.npy
```

The validation set contains `1200` precomputed quantized MFCC tensors: `100` samples for each of the 12 classes.

## Results

| Target | Path | Samples | Accuracy | Correct | Latency | Speedup vs U5 | Flash | RAM | Activations |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| STM32U5 | CPU / ST.AI | `1200` | `84.33%` | `1012/1200` | `3.780 ms` | `1.00x` | `26,062 B` | `4,528 B` | `4,224 B` |
| STM32N6 | CPU / ST.AI | `1200` | `84.33%` | `1012/1200` | `0.615 ms` | `6.15x` | `20,194 B` | `9,248 B` | `8,912 B` |
| STM32N6 | Neural-ART | `1200` | `83.75%` | `1005/1200` | `0.057 ms` | `66.32x` | `15,469 B` | `13,053 B` | `6,000 B` |

## Per-Class Accuracy

| Class | U5 CPU | N6 CPU | N6 Neural-ART |
| --- | ---: | ---: | ---: |
| yes | `83%` | `83%` | `80%` |
| no | `76%` | `76%` | `75%` |
| up | `84%` | `84%` | `84%` |
| down | `76%` | `76%` | `73%` |
| left | `86%` | `86%` | `85%` |
| right | `92%` | `92%` | `92%` |
| on | `92%` | `92%` | `92%` |
| off | `77%` | `77%` | `77%` |
| stop | `84%` | `84%` | `83%` |
| go | `83%` | `83%` | `82%` |
| unknown | `92%` | `92%` | `93%` |
| silence | `87%` | `87%` | `89%` |

## Neural-ART Details

- All compiled epochs are hardware / epoch-controller epochs: `7/7`
- Hardware time: `98.3%`
- Software time: `0.0%`
- Software control time: `1.7%`
- Device clocks: MCU `600 MHz`, NOC `400 MHz`, NPU `800 MHz`, NIC `800 MHz`
- Numeric comparison to reference: RMSE `0.2078`, cosine similarity `0.999716`

## Notes

- U5 CPU and N6 CPU predictions are identical on all `1200` validation samples.
- N6 Neural-ART changes `23` predictions relative to N6 CPU; `13` go from correct to wrong and `6` go from wrong to correct, for a net loss of `7` correct predictions.
- These are model-inference results using precomputed MFCC inputs. Audio acquisition and MFCC preprocessing are not included.
