# b36 Accuracy Candidate

You now have a stronger model:

`kws_sc35_n6_logmel_accuracy_b36`

This file explains what it changes and why it is now the final accuracy-oriented presentation model.

## Result Summary

| Experiment | Variant | Channels | Float accuracy | Int8 accuracy | TFLite size |
|---|---|---:|---:|---:|---:|
| `kws_sc35_n6_logmel_accuracy_b36` | `n6_logmel_accuracy` | 36 | 94.67% | 94.70% | 626.20 KiB |
| `kws_sc35_n6_logmel_accuracy_b28` | `n6_logmel_accuracy` | 28 | 92.99% | 92.98% | 386.75 KiB |
| `kws_sc35_n6_logmel_accuracy_b28_mildaug` | `n6_logmel_accuracy` | 28 | 92.41% | 92.38% | 386.75 KiB |
| `kws_sc35_n6_logmel_compact` | `n6_logmel_compact` | 24 | 72.60% | 74.37% | 69.93 KiB |

## What Improved

b36 improves int8 test accuracy over b28:

```text
94.70% - 92.98% = 1.72 percentage points
```

That is a meaningful gain for a mature model. It means that increasing the base channel width from 28 to 36 gave the CNN more representational capacity for the 35-word task.

## What It Costs

b36 is larger than b28:

```text
626.20 KiB - 386.75 KiB = 239.45 KiB larger
626.20 / 386.75 = 1.62x larger
```

Interpretation:

- Accuracy improved.
- Model storage increased substantially.
- Compute and activation memory increased too, but the model still fits and validates on the boards.

## Board Validation Result

| Target | Mode | Label accuracy | Correct | Latency | Weights | Activations | MACC |
|---|---|---:|---:|---:|---:|---:|---:|
| STM32U5 | CPU | 94.33% | 1698 / 1800 | 607.413 ms | 598.68 KiB | 52.60 KiB | 64,156,644 |
| STM32N6 | CPU | 94.33% | 1698 / 1800 | 194.461 ms | 598.68 KiB | 52.35 KiB | 64,156,644 |
| STM32N6 | Neural-ART | 94.22% | 1696 / 1800 | 6.229 ms | 595.160 KiB | 80.391 KiB | about 64.3 M |

Speedups:

| Comparison | Speedup |
|---|---:|
| N6 CPU vs U5 CPU | 3.12x |
| N6 Neural-ART vs N6 CPU | 31.22x |
| N6 Neural-ART vs U5 CPU | 97.51x |

The board validation confirms that b36 can replace b28 as the final accuracy model.

## Why Int8 Accuracy Is Slightly Higher Than Float

b36 float accuracy is 94.67%, while int8 accuracy is 94.70%.

This does not mean quantization magically improves the model. The difference is tiny and can happen because quantization slightly changes logits. Some borderline samples flip; a few can flip in the correct direction.

The correct conclusion is:

"Quantization did not hurt accuracy. The int8 model kept essentially the same accuracy as the float model."

## Should b36 Replace b28?

Yes, for the final accuracy story.

Use this decision rule:

| Condition | Decision |
|---|---|
| Need best accuracy | Use b36 |
| Need best N6 demo | Use b36 on Neural-ART |
| Need responsive U5-only live system | b36 is probably too slow; use a smaller model or frame b36 as "runs, but not ideal" |
| Need size/speed trade-off slide | Compare b36 against b28 and compact |

## Presentation Wording

Say:

"After increasing the base channel width from 28 to 36, the final int8 model reached 94.70% test accuracy and validated on board at about 94.2-94.3%. It is larger and slower than b28, but the N6 Neural-ART accelerator still runs it in 6.229 ms, so I selected b36 as the final accuracy-oriented model."

Then show b28 as the previous deployed reference.
