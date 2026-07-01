# End-To-End U5 Demo

## Scope

The final U5 application demonstrates the complete keyword-spotting path on the board. Audio is captured with the integrated MEMS microphone, transformed into the same log-mel representation used for training, classified with the full-int8 b36 model, and reported over serial and a MAX7219 LED matrix.

The N6 experiments measure model deployment from a prepared int8 feature tensor. The N6 board has no integrated microphone, and the available X-NUCLEO-CCA02M2 required solder-bridge changes for the selected PDM route. The full live sensor path was therefore completed on the U5, while the N6 remained the accelerator comparison target.

## U5 Processing Pipeline

```text
Integrated MEMS microphone
        |
        v
PDM capture and PCM buffering
        |
        v
1 s waveform at 16 kHz
        |
        v
DC removal and RMS normalization
        |
        v
49 x 40 log-mel feature map
        |
        v
Per-feature normalization and int8 quantization
        |
        v
b36 CNN inference on U5 CPU
        |
        v
Confidence and margin filtering
        |
        +--> serial output
        +--> MAX7219 word display
```

The embedded frontend mirrors the training configuration:

- sample rate: 16 kHz
- analysis window: 40 ms
- frame step: 20 ms
- FFT length: 1024
- mel bins: 40
- model input: `[49, 40, 1]`
- model output: 36 logits

Keeping the host and embedded preprocessing aligned is essential. A valid neural network can still fail in a live system if windowing, scaling, normalization, or quantization differs from training.

## Measured Latency

The steady-state timing measured on the U5 was:

| Stage | Typical time |
|---|---:|
| Feature preparation | 346-350 ms |
| CNN inference | 607-608 ms |
| Complete processing loop | 985-986 ms |

The Cube.AI model-only result was 607.413 ms, which agrees with the live firmware measurement. The firmware uses two one-second PCM buffers: DMA records the next window while the previous window is preprocessed and classified. The loop period is therefore close to the slower of capture and processing rather than their sum. In the measured build, capture took about 985 ms while preprocessing plus inference took about 958 ms.

The one-second audio window and the processing loop describe different quantities. The model observes approximately one second of audio, while the measured 985 ms is the steady-state cadence of the overlapped pipeline. User-perceived response time also depends on where a spoken word falls inside the active capture window.

## Live Word-List Test

The controlled live test used the 35 command words in dataset order and recorded the accepted predictions to:

`results/live_demo/u5_wordlist_test_20260601_105559.csv`

The result was:

- 32 exact recognitions out of 35 words
- 91.4% exact live accuracy
- stable accepted predictions for most commands
- lower reliability for a small set of acoustically difficult words

This result is lower than the 94.33% balanced-vector board accuracy because the live test includes a new speaker, room acoustics, microphone response, word timing, and frontend alignment. It is therefore a separate end-to-end measurement rather than a replacement for the dataset validation result.

## Window-Cadence Experiment

A shorter 250 ms acquisition cadence was tested to make the interface respond more frequently. Detection quality dropped sharply and only about 20% of spoken words were captured reliably. The model was trained on complete one-second Speech Commands clips, so a short or poorly aligned window often contained only part of a word.

The final firmware uses one-second double-buffered windows (`KWS_LIVE_USE_250MS_HOP` is disabled). DMA capture already overlaps preprocessing and inference. A future version could improve event timing with a rolling one-second ring buffer and overlapping model windows, but the hop period must remain long enough for the approximately 958 ms processing path or be combined with faster inference.

## MAX7219 Output

A four-module MAX7219 LED matrix was connected with the following wiring:

| MAX7219 signal | U5 connector | MCU pin |
|---|---|---|
| DIN | CN16 pin 1 | PC0 |
| CS | CN16 pin 2 | PC2 |
| CLK | CN16 pin 3 | PC4 |
| 3.3 V | CN17 pin 4 | 3V3 supply |
| GND | CN17 pin 6 | Ground |

Accepted labels scroll across the display, allowing the application to operate without a PC terminal. The board and display can be powered from a power bank for standalone operation.

Display updates add application overhead but do not change the neural-network inference measurement. The timing logs separate feature preparation, inference, display update, and total loop time so that model performance is not confused with output rendering.

## N6 Microphone Investigation

The X-NUCLEO-CCA02M2 PDM microphone board was tested with the N6. The SAI/PDM interface and serial diagnostics ran, but the captured PDM data remained stuck at all zeros or all ones. The board routing required closing solder bridges SB25/SB26 for the selected microphone path. Because this required a hardware modification, the experiment was stopped without altering the expansion board.

This limitation affects only live audio acquisition on the N6. Prepared int8 log-mel tensors still validate the complete generated inference graph, memory placement, numerical agreement, and accelerator latency.

## Limitations

- The live accuracy result is a single-speaker, single-room measurement rather than a statistically balanced benchmark.
- Audio capture is double-buffered and overlaps processing, but predictions are still produced once per approximately one-second window.
- End-to-end timing is measured in firmware, but energy was not measured with a power analyzer.
- N6 results exclude microphone capture and frontend latency.
- The MAX7219 display is an application output device and is not part of the model benchmark.

These boundaries keep the dataset accuracy, model-only board latency, and live-system behavior as three distinct and reproducible measurements.
