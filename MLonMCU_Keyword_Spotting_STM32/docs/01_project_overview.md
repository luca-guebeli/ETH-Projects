# Project Overview

## Goal

The goal is keyword spotting on microcontrollers. A model is trained on the Google Speech Commands Data Set v0.02, quantized, validated, and deployed on:

- STM32U5 board: CPU-only embedded inference.
- STM32N6 board: CPU-only inference and Neural-ART accelerated inference.

The project is useful because keyword spotting is a realistic tinyML workload: the input is sensor data, the model must be small, and both accuracy and latency matter.

## Current Final Task Definition

Current final accuracy model:

`kws_sc35_n6_logmel_accuracy_b36`

Class set:

`yes, no, up, down, left, right, on, off, stop, go, zero, one, two, three, four, five, six, seven, eight, nine, bed, bird, cat, dog, happy, house, marvin, sheila, tree, wow, backward, forward, follow, learn, visual, silence`

That is 36 classes: 35 command words plus `silence`.

Important presentation note: this is not currently 35+2. A classic Speech Commands setup often uses target words + `unknown` + `silence`. In this project, all 35 official words are target classes, so there are no remaining Speech Commands words to use as `unknown`. A true 35+2 setup would need a separate out-of-vocabulary/noise source or a different definition of unknown.

## Data Pipeline

The model does not consume raw audio directly in the board validation runs. The training/export pipeline is:

1. Load 1 second audio clips at 16 kHz.
2. Optionally remove DC and apply RMS normalization.
3. Compute STFT:
   - frame length: 640 samples = 40 ms
   - frame step: 320 samples = 20 ms
   - FFT length: 1024
4. Convert power spectrogram to 40-bin mel spectrogram.
5. Take log magnitude.
6. Normalize features using training-set statistics.
7. Quantize log-mel features to int8.
8. Run int8 CNN inference.

The final b36 model input is `[49, 40, 1]`:

- 49 time frames from a 1 second clip with 40 ms windows and 20 ms stride.
- 40 mel-frequency bins.
- 1 channel.

## Model Architecture Family

The final architecture is a dense Conv2D CNN:

- Conv2D
- BatchNorm
- ReLU
- GlobalAveragePooling2D
- Dense output layer

This was deliberate. These operations are straightforward for TensorFlow Lite, Cube.AI, and Neural-ART. The model avoids exotic layers that might look nice in Python but fail or fall back to slow code generation on the target.

## Deployment Pipeline

The board comparison pipeline is:

1. Train Keras model.
2. Export `.h5` float model.
3. Convert to full-int8 `.tflite` using representative calibration samples.
4. Generate quantized validation vectors from the same preprocessing and quantization metadata.
5. Import the model into STM32Cube.AI Studio.
6. Run validation on:
   - U5 CPU
   - N6 CPU
   - N6 Neural-ART
7. Save generated C outputs.
8. Compare board outputs against labels and against reference model outputs.

Cube.AI's built-in "cross accuracy" is not label accuracy. It reports numerical agreement between the generated C/NPU model and the reference model. True label accuracy is computed separately from the saved board outputs and `kws_test_labels.npy`.

## What Is Still Missing For Full End-To-End Demo

The model-only results are strong, but a real live demo needs the sensor path:

- Microphone capture.
- PDM to PCM conversion or digital filter.
- Windowing/buffering.
- Log-mel feature extraction on board or equivalent feature streaming from host/front-end board.
- Inference.
- Postprocessing.
- Serial or screen output.

That is why the next project phase is MEMS/U5 microphone work and end-to-end latency measurement.
