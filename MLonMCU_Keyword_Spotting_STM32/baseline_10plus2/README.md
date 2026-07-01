# Initial 10+2 MFCC baseline

The project began with a deliberately small keyword-spotting baseline before moving to the final 35+1 b36 model.

## Task

The 12 output classes were:

```text
yes, no, up, down, left, right, on, off, stop, go, unknown, silence
```

This is commonly described as **10+2**: ten target commands, one unknown class and one silence class.

## Model and preprocessing

| Property | Baseline |
|---|---:|
| Input | `49 x 10 x 1` normalized MFCC tensor |
| Outputs | 12 classes |
| Trainable parameters | 1,788 |
| Estimated complexity | approximately 120k MACs/inference |
| Float model size | 123,712 bytes |
| Int8 model size | 9,360 bytes |
| Float test accuracy | 85.58% |
| Earlier simulated int8 accuracy | approximately 84.33% |

The model expects precomputed normalized MFCC features, not raw audio.

## Balanced board validation

The same int8 model and 1,200 precomputed MFCC tensors were used on every execution path:

| Target | Path | Accuracy | Latency | Speedup vs U5 |
|---|---|---:|---:|---:|
| STM32U5 | CPU / ST.AI | 84.33% | 3.780 ms | 1.00x |
| STM32N6 | CPU / ST.AI | 84.33% | 0.615 ms | 6.15x |
| STM32N6 | Neural-ART | 83.75% | 0.057 ms | 66.32x |

These are inference-only results. Audio acquisition and MFCC calculation are not included.

## Why the project moved beyond this baseline

The baseline proved that quantized KWS deployed correctly on both boards, but it did not meet the final project ambition:

- only ten explicit command words were recognized;
- unknown/silence handling dominated the class structure;
- 85.58% float accuracy left substantial confusion;
- the tiny network did not meaningfully stress the STM32U5;
- precomputed MFCC input did not prove a live microphone-to-output system.

The next iterations therefore expanded to all 35 Speech Commands words plus silence, changed the frontend to 40-bin log-mel features, increased model capacity, and ultimately produced the b36 model with 94.70% int8 test accuracy and a live U5 demonstration.

## Directory contents

- `code/`: snapshot of the original baseline Python/notebook implementation.
- `models/`: float and full-int8 baseline models.
- `evaluation/`: test metrics, confusion matrix and per-class accuracy.
- `stm32_export/`: C headers and metadata used for early deployment.
- `validation_vectors/`: balanced 100-per-class quantized MFCC vectors.
- `board_results/`: processed U5/N6 accuracy, latency and confusion evidence.

