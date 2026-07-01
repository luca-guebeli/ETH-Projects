# Quantization, Pruning, And Distillation

## Why Use 8-Bit Quantization?

The final b36 model uses full 8-bit integer quantization. In the exported TFLite metadata, the tensors are signed int8:

- input dtype: int8
- input scale: 0.027451759
- input zero point: -14
- output dtype: int8
- output scale: 0.040261153
- output zero point: 22

If someone says "uint8", answer carefully:

"The important decision is full 8-bit integer quantization. In my final TensorFlow Lite file the tensors are signed int8, not float32. The same argument applies: 8-bit values reduce memory and map to optimized embedded kernels."

## Final b36 Model Quantization Result

| Model | Float accuracy | Int8 accuracy | Difference |
|---|---:|---:|---:|
| `kws_sc35_n6_logmel_accuracy_b36` | 94.67% | 94.70% | +0.03 percentage points |

Cube.AI reports final b36 int8 weights:

- int8 weights: 613,044 B = 598.68 KiB on CPU targets.
- reduction vs float model: 1,828,332 B = 74.9%.
- implied float weights: about 2,441,376 B = 2,384.2 KiB.

So the final quantized deployment keeps almost the same accuracy while making the weights about 4x smaller.

## Quantization Ablation On Compact Model

The compact model was used for a clean quantization comparison:

| Export | Input/output dtype | Size | Accuracy | Size reduction vs float32 |
|---|---|---:|---:|---:|
| Float32 TFLite | float32/float32 | 238.9 KiB | 72.60% | 1.00x |
| Float16 weights | float32/float32 | 123.3 KiB | 72.61% | 1.94x |
| Dynamic range int8 weights | float32/float32 | 67.0 KiB | 72.96% | 3.57x |
| Full int8 | int8/int8 | 69.9 KiB | 74.37% | 3.42x |

Why full int8 is the right answer:

- Float32 is too large and slow for this deployment story.
- Float16 reduces storage, but input/output and parts of execution remain float-oriented.
- Dynamic range quantization reduces weights, but the boundary tensors remain float32.
- Full int8 gives int8 input, int8 output, small weights, and deployment-friendly kernels.

## Why Not Pruning?

Pruning was tested with unstructured magnitude pruning. The result was not useful for this STM32 deployment path.

| Target sparsity | Accuracy | Float32 TFLite size | Int8 size after export |
|---:|---:|---:|---:|
| 0% | 72.60% | 238.9 KiB | 69.9 KiB |
| 25% | 64.64% | 238.9 KiB | 69.9 KiB |
| 50% | 25.38% | 238.9 KiB | 69.9 KiB |
| 75% | 3.05% | 238.9 KiB | 69.9 KiB |
| 90% | 2.23% | 238.9 KiB | 69.9 KiB |

Main explanation:

"Unstructured pruning creates many zero weights, but the generated MCU graph still uses dense operators. Since the deployment stack does not exploit those zeros as sparse compute/storage, pruning reduced accuracy without giving the expected memory or latency win."

That is a strong reason not to use it in the final solution.

## Why Not Distillation?

Distillation was tested as a way to compress a larger teacher model into smaller student models.

| Student | Hard-label int8 accuracy | Distilled int8 accuracy | Gain |
|---|---:|---:|---:|
| b12 | 34.75% | 47.82% | +13.07 pp |
| b16 | 48.94% | 52.90% | +3.95 pp |
| b20 | 51.15% | 59.12% | +7.96 pp |

The conclusion is nuanced:

- Distillation worked in the sense that it improved small students.
- It did not produce a model accurate enough for the final 35-word presentation.
- It remains useful evidence that model compression was explored.

What to say:

"Distillation improved the students, but the accuracy was still far below the final b36 model. I kept it as an experiment, not the final design."

## Final Decision

The final model uses full int8 quantization because it gives the best deployment trade-off:

- almost no accuracy loss,
- about 4x smaller weights than float,
- int8 input/output,
- compatible with Cube.AI generated code,
- suitable for Neural-ART acceleration.

Pruning and distillation were useful experiments, but they did not beat the final int8 b36 model on the actual objective.
