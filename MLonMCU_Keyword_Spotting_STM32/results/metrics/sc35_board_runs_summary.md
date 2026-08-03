# SC35 Board Runs Summary

Validation set: 1,800 samples, balanced at 50 samples per class. This run uses 36 classes: 35 Speech Commands words plus silence.

| Run | Model | Target mode | Accuracy | Latency/sample | Weights | Activations | MACC |
|---|---|---:|---:|---:|---:|---:|
| U5 run-7 | `kws_sc35_small_plus_int8` | CPU | 40.89% | 15.389 ms | 10.79 KiB | 11.10 KiB | 590,180 |
| N6 run-10 | `kws_sc35_small_plus_int8` | CPU | 40.89% | 2.489 ms | 10.79 KiB | 15.02 KiB | 590,180 |
| N6 run-11 | `kws_sc35_small_plus_int8` | Neural-ART | 41.06% | 0.188 ms | 9.523 KiB | 17.578 KiB | 627,140 |
| U5 run-8 | `kws_sc35_n6_wide_int8` | CPU | 63.78% | 139.748 ms | 225.36 KiB | 27.06 KiB | 11,673,940 |
| N6 run-12 | `kws_sc35_n6_wide_int8` | CPU | 63.78% | 37.102 ms | 225.36 KiB | 27.54 KiB | 11,673,940 |
| N6 run-13 | `kws_sc35_n6_wide_int8` | Neural-ART | 63.72% | 2.359 ms | 223.297 KiB | 27.516 KiB | 11,718,420 |

Speedups:

| Model | N6 CPU vs U5 CPU | N6 Neural-ART vs N6 CPU | N6 Neural-ART vs U5 CPU |
|---|---:|---:|---:|
| `kws_sc35_small_plus_int8` | 6.18x | 13.24x | 81.86x |
| `kws_sc35_n6_wide_int8` | 3.77x | 15.73x | 59.24x |

## Augmented Follow-Up Runs

These runs tested the compact augmented candidate and the wide model retrained with the augmented recipe. Note: the raw Cube.AI run folders for N6 run-14/run-15 were later reused for the clean log-mel model; the augmented N6 accuracy files are preserved in `results/metrics`.

| Run | Model | Target mode | Accuracy | Latency/sample | Weights | Activations | MACC |
|---|---|---:|---:|---:|---:|---:|
| U5 run-9 | `kws_sc35_n6_compact_aug_int8` | CPU | 37.78% | 62.567 ms | 59.54 KiB | 20.94 KiB | 4,906,436 |
| N6 run-14 | `kws_sc35_n6_compact_aug_int8` | CPU | 37.78% | 11.300 ms | 59.54 KiB | 19.84 KiB | 4,906,436 |
| N6 run-15 | `kws_sc35_n6_compact_aug_int8` | Neural-ART | 37.44% | 0.655 ms | 58.430 KiB | 19.781 KiB | 4,937,476 |
| U5 run-10 | `kws_sc35_n6_wide_aug_int8` | CPU | 35.17% | 139.748 ms | 225.36 KiB | 27.06 KiB | 11,673,940 |
| N6 run-16 | `kws_sc35_n6_wide_aug_int8` | CPU | 35.17% | 37.119 ms | 225.36 KiB | 27.54 KiB | 11,673,940 |
| N6 run-17 | `kws_sc35_n6_wide_aug_int8` | Neural-ART | 34.78% | 2.359 ms | 223.297 KiB | 27.516 KiB | 11,718,420 |

Augmented follow-up takeaways:

- `kws_sc35_n6_compact_aug_int8` is much smaller than `kws_sc35_n6_wide_int8`, but its accuracy is not competitive.
- On U5 CPU, `kws_sc35_n6_compact_aug_int8` is 2.23x faster than the wide models, but still too slow and too inaccurate to keep as a final candidate.
- The augmented wide model is worse than the previous wide model, so the augmentation/class-weight recipe should not be kept as-is.
- The failure pattern still favors rarer words such as `backward`, `visual`, `tree`, `learn`, and misses many common words. That suggests the class weighting remains too biased for SC35.
- U5 CPU and N6 CPU again produce identical accuracy, so the board execution path is consistent.
- Neural-ART preserved behavior closely again: -0.33 percentage points for compact augmented and -0.39 percentage points for wide augmented.

## Clean Log-Mel Compact Runs

This is the recommended clean model trained with 40-bin log-mel features, guarded RMS preprocessing, per-feature normalization, no augmentation, and no class weighting.

| Run | Model | Target mode | Accuracy | Latency/sample | Weights | Activations | MACC |
|---|---|---:|---:|---:|---:|---:|
| U5 run-9 | `kws_sc35_n6_logmel_compact_int8` | CPU | 78.22% | 32.800 ms | 59.54 KiB | 20.52 KiB | 2,704,316 |
| N6 run-14 | `kws_sc35_n6_logmel_compact_int8` | CPU | 78.22% | 6.127 ms | 59.54 KiB | 17.11 KiB | 2,704,316 |
| N6 run-15 | `kws_sc35_n6_logmel_compact_int8` | Neural-ART | 78.44% | 0.651 ms | 58.430 KiB | 17.703 KiB | 2,726,716 |

Clean log-mel speedups:

| Model | N6 CPU vs U5 CPU | N6 Neural-ART vs N6 CPU | N6 Neural-ART vs U5 CPU |
|---|---:|---:|---:|
| `kws_sc35_n6_logmel_compact_int8` | 5.35x | 9.41x | 50.38x |

Clean log-mel takeaways:

- This is the best SC35 model so far: +14.44 percentage points over `kws_sc35_n6_wide_int8` while using 3.78x fewer weights and 4.32x fewer MACC.
- U5 latency improves from 139.748 ms for the previous wide model to 32.800 ms.
- N6 Neural-ART latency improves from 2.359 ms for the previous wide model to 0.651 ms.
- Neural-ART preserves accuracy and slightly improves this validation set: +0.22 percentage points versus CPU.
- Neural-ART mapping is clean: 7 pure hardware/epoch-controller epochs, 0 software epochs, 0 hybrid epochs, with HW reported at 99.8%.
- Weakest classes are still `three`, `down`, `zero`, `four`, `left`, `up`, `go`, and `no`; this is now an accuracy-refinement problem, not a deployment problem.

## Fine-Tuned SpecAugment Runs

This run warm-started from `kws_sc35_n6_logmel_compact_int8` and fine-tuned with cached-feature SpecAugment. Architecture, input shape, weights, activations, and MACC stayed effectively the same.

| Run | Model | Target mode | Accuracy | Latency/sample | Weights | Activations | MACC |
|---|---|---:|---:|---:|---:|---:|
| U5 run-10 | `kws_sc35_n6_logmel_compact_ft_specaug_int8` | CPU | 77.67% | 32.800 ms | 59.54 KiB | 20.52 KiB | 2,704,316 |
| N6 run-16 | `kws_sc35_n6_logmel_compact_ft_specaug_int8` | CPU | 77.67% | 6.131 ms | 59.54 KiB | 17.11 KiB | 2,704,316 |
| N6 run-17 | `kws_sc35_n6_logmel_compact_ft_specaug_int8` | Neural-ART | 77.72% | 0.651 ms | 58.430 KiB | 17.703 KiB | 2,726,716 |

Fine-tuned SpecAugment takeaways:

- Do not replace the clean log-mel model with this fine-tuned model. Accuracy dropped from 78.22% to 77.67% on CPU and from 78.44% to 77.72% on Neural-ART.
- The deployment behavior remains excellent: same latency profile, same compact memory footprint, and Neural-ART still maps cleanly.
- The recipe helped some weak classes: `no` improved from 32/50 to 37/50, `left` from 29/50 to 34/50, and `down` from 25/50 to 28/50.
- It hurt other important classes more: `four` dropped from 26/50 to 17/50, `stop` from 38/50 to 30/50, `go` from 31/50 to 24/50, and `three` from 13/50 to 11/50.
- Conclusion: cached SpecAugment was too blunt for this model. Keep the clean log-mel model as the main result.

## Time-Axis Downsampling Alternative Runs

This run tested `kws_sc35_n6_logmel_time_int8`, a smaller-weight model that keeps the same `[49, 40, 1]` log-mel input but downsamples more aggressively along the time axis. The N6 run numbers reuse run folders after earlier experiments; use the model name and metric JSON files as the reliable identifiers.

| Run | Model | Target mode | Accuracy | Latency/sample | Weights | Activations | MACC |
|---|---|---:|---:|---:|---:|---:|
| U5 run-11 | `kws_sc35_n6_logmel_time_int8` | CPU | 74.28% | 45.267 ms | 42.61 KiB | 28.27 KiB | 3,633,304 |
| N6 run-16 | `kws_sc35_n6_logmel_time_int8` | CPU | 74.28% | 7.865 ms | 42.61 KiB | 24.69 KiB | 3,633,304 |
| N6 run-17 | `kws_sc35_n6_logmel_time_int8` | Neural-ART | 74.67% | 0.494 ms | 41.660 KiB | 27.898 KiB | 3,669,304 |

Time-axis model speedups:

| Model | N6 CPU vs U5 CPU | N6 Neural-ART vs N6 CPU | N6 Neural-ART vs U5 CPU |
|---|---:|---:|---:|
| `kws_sc35_n6_logmel_time_int8` | 5.76x | 15.92x | 91.63x |

Time-axis takeaways:

- Do not replace the clean log-mel compact model with this model. Accuracy drops from 78.22% to 74.28% on CPU, and from 78.44% to 74.67% on Neural-ART.
- It is useful as a comparison point: Neural-ART latency improves from 0.651 ms to 0.494 ms and weights drop from about 58.4 KiB to about 41.7 KiB.
- The tradeoff is poor on CPU/U5: U5 latency worsens from 32.800 ms to 45.267 ms because MACC rises from 2,704,316 to 3,633,304.
- It improves a few weak words (`no`, `three`, `down`) but hurts too many important classes: `stop` drops 38/50 to 20/50, `zero` 26/50 to 11/50, `go` 31/50 to 20/50, and `right` 39/50 to 28/50.
- Conclusion: keep it as an N6 speed/size comparison, not as the live-demo model.

Main takeaways:

- Deployment consistency is good: U5 CPU and N6 CPU produce identical accuracy for the CPU runs.
- Neural-ART changes a few predictions, but accuracy is essentially preserved: +0.17 percentage points for `small_plus`, -0.06 percentage points for `n6_wide`.
- `small_plus` is very fast and tiny, but not strong enough for the full 35-word task.
- `kws_sc35_n6_logmel_compact_int8` is now the useful SC35 result: it is more accurate, smaller, and faster than the previous wide model.
- `kws_sc35_n6_logmel_time_int8` is faster on Neural-ART and smaller in weights, but the accuracy loss is too large for the final model.
- The next training iteration should focus on improving the remaining weak word classes without broad class weighting or broad SpecAugment.
