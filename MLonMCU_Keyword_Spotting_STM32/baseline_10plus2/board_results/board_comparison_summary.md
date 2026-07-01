# Board Comparison Summary

All rows use the same `kws_u5_baseline_int8.tflite` model and the same balanced validation input with `1200` precomputed int8 MFCC samples.

| Target | Path | Clock | Latency | Speedup vs U5 | Flash | RAM | Activations | Accuracy |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| STM32U5 | CPU / ST.AI | `160 MHz` | `3.780 ms` | `1.00x` | `26,062 B` | `4,528 B` | `4,224 B` | `84.33%` |
| STM32N6 | CPU / ST.AI | `600 MHz` | `0.615 ms` | `6.15x` | `20,194 B` | `9,248 B` | `8,912 B` | `84.33%` |
| STM32N6 | Neural-ART | `600 MHz MCU, 800 MHz NPU` | `0.057 ms` | `66.32x` | `15,469 B` | `13,053 B` | `6,000 B` | `83.75%` |

## Main Takeaways

- The same int8 model runs correctly on U5, N6 CPU-only, and N6 Neural-ART.
- U5 CPU and N6 CPU produce identical predictions on the `1200`-sample validation set.
- N6 CPU-only is `6.15x` faster than U5 for this inference-only workload.
- N6 Neural-ART is `10.79x` faster than N6 CPU-only and `66.32x` faster than U5.
- Neural-ART mapped the compiled network to pure hardware epochs, with `98.3%` of measured time in hardware.
- Neural-ART has a small accuracy drop on this validation pack: `83.75%` vs `84.33%`.
- Current results do not include audio acquisition or MFCC preprocessing.
