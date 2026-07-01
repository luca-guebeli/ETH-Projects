# End-To-End Demo Deep Dive

This document is about the next challenge: making the demo measure real audio latency, not only neural network inference latency.

## 1. Current State

The final model has been validated on both boards using quantized feature vectors.

That proves:

- the model loads,
- generated code runs,
- outputs match the reference closely,
- latency and memory can be measured,
- N6 Neural-ART acceleration works.

It does not yet prove:

- microphone capture works,
- PDM audio is correctly converted,
- log-mel extraction runs on board,
- total latency from spoken word to prediction is known.

That is the next step.

## 2. Why End-To-End Latency Is Different From Model Latency

The model latency is:

```text
time from int8 feature tensor ready
to int8 output logits ready
```

End-to-end latency is:

```text
time from sound arriving at microphone
to prediction visible on screen
```

End-to-end latency includes:

| Component | Typical role |
|---|---|
| Audio capture | collect enough samples for a command window |
| PDM clocking | drive digital microphone clock |
| PDM-to-PCM filtering | convert microphone bitstream to waveform samples |
| Buffering | manage half/full DMA callbacks or circular buffers |
| Windowing | choose which 1 second segment to classify |
| Feature extraction | STFT, mel filterbank, log, normalization |
| Quantization | convert float/log-mel features to int8 |
| Inference | run model |
| Postprocessing | top-1 class, confidence, threshold, smoothing |
| Serial/display | send result to PC and draw it |

For a live keyword spotter, capture/windowing can dominate total delay. If the system waits for a complete 1 second clip, then the prediction cannot happen before that window exists.

## 3. Expected Side-By-Side Delay

Final b36 inference-only times:

- U5 CPU: 607.413 ms.
- N6 Neural-ART: 6.229 ms.

Difference:

```text
607.413 - 6.229 = 601.184 ms
```

So if both boards receive an equivalent feature window at the same time, the U5 output should appear roughly 600 ms after the N6 output. With serial/display overhead, saying "around 600 ms" is reasonable for b36. If you use the older b28 model, the gap is closer to 400 ms.

But if both boards are doing live audio capture, the absolute result might appear after:

```text
audio window time + feature time + inference time + display time
```

Example with a 1 second window:

| Board | Capture | Feature | Inference | Display | Approx total |
|---|---:|---:|---:|---:|---:|
| N6 Neural-ART | 1000 ms | unknown | 6.2 ms | small | about 1s + frontend |
| U5 CPU | 1000 ms | unknown | 607.4 ms | small | about 1.61s + frontend |

The visible difference is still around 370 ms if the frontends are equivalent.

## 4. N6 Microphone Reality

The STM32N6 dev board does not have integrated microphones.

You tried the X-NUCLEO-CCA02M2 MEMS expansion board. The smoke-test firmware saw stuck PDM data:

- `ffff` means the data line is stuck high or routed incorrectly.
- `0000` means the data line is stuck low or routed incorrectly.

The board solder bridges `SB25/SB26` were open, and closing them would require soldering. Since you do not want to solder, the safest plan is:

- do not make the N6 live demo depend on direct CCA02M2 microphone capture,
- use the N6 as the accelerated inference target,
- feed N6 either validation vectors or features produced elsewhere.

That is still legitimate if you label the demo correctly.

## 5. U5 Microphone Route

The B-U585I-IOT02A board has integrated microphones, so it is the best live audio input board.

Relevant U5 microphone-related signals found in the project:

| Function | Pin | Project label |
|---|---|---|
| ADF clock | PE9 | `MIC.CCK0` / `ADF1_CCK0` |
| ADF data | PE10 | `MIC.SDINx` / `ADF1_SDI0` |
| MDF clock | PF10 | `MIC.CCK1` / `MDF1_CCK1` |
| MDF data | PB1 | `MIC.SDIN0` / `MDF1_SDI0` |

The U5 path should be developed in phases:

1. Confirm microphone clock and data peripheral configuration.
2. Capture raw PDM/DMA buffers.
3. Convert/filter to PCM.
4. Print simple audio statistics.
5. Verify the waveform changes when speaking/clapping.
6. Add feature extraction.
7. Add model inference.
8. Add timing breakdown.

## 6. Minimum Useful U5 Audio Smoke Test

Before trying the neural network, make firmware print:

```text
MIC seq=123 samples=16000 min=-1234 max=2345 mean=-12 rms=0.034 clipped=0
```

Expected behavior:

- In silence, RMS should be low but not always exactly zero.
- When speaking, RMS should increase.
- Min/max should change.
- Values should not be stuck at one constant value.

If values are stuck:

- clock not running,
- wrong pin/peripheral route,
- DMA not filling,
- microphone not powered,
- wrong PDM edge/channel,
- wrong decimation/filter setup.

## 7. Timing Instrumentation

Add timestamps around each stage:

```text
t0 = now()
capture audio
t1 = now()
PDM/PCM conversion
t2 = now()
feature extraction
t3 = now()
quantization
t4 = now()
inference
t5 = now()
postprocess/print
t6 = now()
```

Print:

```text
BOARD=U5 MODE=CPU SEQ=123 CAPTURE_MS=1000 PCM_MS=12 FEATURE_MS=45 QUANT_MS=2 INF_MS=373 POST_MS=1 TOTAL_MS=1433 TOP1=yes CONF=0.91
```

For N6 validation-vector mode:

```text
BOARD=N6 MODE=NPU SEQ=123 INPUT=HOST_FEATURES FEATURE_MS=0 INF_MS=3.8 TOTAL_MS=8 TOP1=yes CONF=0.90
```

This keeps the demo honest. You can say exactly which part each board is measuring.

## 8. Recommended Presentation Demo Architecture

### Primary demo

U5:

- live integrated microphone,
- full frontend if possible,
- final or compact model depending on whether frontend/inference timing is acceptable,
- serial output with top prediction and timing breakdown.

N6:

- final b36 model on Neural-ART,
- fed with the same kind of feature vector or with validation vectors,
- serial output with top prediction and inference timing.

Host laptop:

- opens both COM ports,
- displays latest result from each board,
- highlights latency difference.

### Backup demo

If microphone frontend is not reliable:

- feed the same validation vector sequence to both boards,
- display U5 vs N6 outputs and latency,
- then separately show U5 microphone capture statistics.

This still proves both key ideas:

1. live sensor work is underway and measurable,
2. Neural-ART acceleration is real and quantified.

## 9. Host Dashboard Design

The dashboard should show only what matters:

| Field | U5 panel | N6 panel |
|---|---|---|
| Board | STM32U5 | STM32N6 |
| Mode | CPU | Neural-ART |
| Latest word | large text | large text |
| Confidence | percentage/bar | percentage/bar |
| Inference latency | ms | ms |
| End-to-end latency | ms | ms or N/A if host-fed |
| Sequence number | small | small |

For the presentation, avoid showing too many debug lines. Debug text is useful while developing but distracting on slides.

## 10. What Counts As Success

Minimum acceptable live-demo result:

- U5 integrated microphone produces non-stuck audio statistics.
- At least one board performs live or semi-live prediction.
- N6 Neural-ART latency is shown clearly.
- The output screen makes the speed difference visible.

Strong result:

- U5 captures audio and produces predictions.
- N6 runs the same model on accelerated path.
- Host display shows both predictions and timestamps.
- You can explain the difference between model latency and end-to-end latency.

Excellent result:

- Same spoken word is processed by both paths.
- Both show same top-1 class.
- U5 result appears around 600 ms after N6 result for b36, or around 400 ms if using b28.
- The dashboard records latency statistics over multiple trials.

## 11. What To Say If The N6 Does Not Have Live Mic

Say:

"The N6 board I used does not include an onboard microphone. I tested an external MEMS expansion board, but the solder-bridge configuration made the direct microphone route unreliable without hardware modification. For the final comparison I therefore kept the N6 as the accelerated inference engine and measured live microphone capture on the U5, which has integrated microphones."

That is honest and technically reasonable.
