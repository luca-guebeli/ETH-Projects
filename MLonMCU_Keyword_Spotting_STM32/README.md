# Keyword Spotting on STM32U5 and STM32N6

Hardware-aware keyword spotting using Google Speech Commands v0.02, with training and post-training quantization in TensorFlow, deployment through STM32Cube.AI, and measurements on STM32U5 and STM32N6.

The project uses all 35 Speech Commands words plus a silence class. The final model is large enough to stress-test a conventional STM32U5 while also demonstrating the benefit of the STM32N6 Neural-ART accelerator.

## Final result

| Property | Result |
|---|---:|
| Classes | 35 commands + silence |
| Input | `49 x 40 x 1` log-mel tensor |
| Model complexity | 64.16 MMACC/inference |
| Full-int8 TFLite size | 626.2 KiB |
| Float test accuracy | 94.67% |
| Int8 test accuracy | 94.70% |
| U5 CPU validation | 94.33%, 607.4 ms, 1.65 inference/s |
| N6 CPU validation | 94.33%, 194.5 ms, 5.14 inference/s |
| N6 Neural-ART validation | 94.22%, 6.23 ms, 160.54 inference/s |
| U5 live word-list test | 32/35 correct, 91.4% |
| U5 live loop | approximately 985 ms microphone-to-output |

Clock configuration used in the reports:

- STM32U5 CPU: 160 MHz
- STM32N6 CPU: 600 MHz
- STM32N6 NPU: 800 MHz

## Repository layout

```text
src/                 TensorFlow dataset, feature, model, training and export code
notebooks/           Main training and quantization experiment notebooks
models/int8/         Final deployable b36 TFLite model and metadata
data/                Dataset location and cache instructions; contents are excluded
baseline_10plus2/     Initial 10-command + unknown + silence MFCC baseline
ai_studio/            Curated final and baseline STM32Cube.AI run artifacts
scripts/             Evaluation, evidence, validation-vector and board scripts
firmware/u5/         U5 application sources and Cube configuration
firmware/n6/         N6 application/FSBL sources and Cube configuration
results/             Final model, board-validation and live-demo evidence
docs/                Technical project documentation and measured results
environment/docker/  Reproducible TensorFlow/Jupyter environment
submission/          Final presentation and recorded demo package
```

Generated STM32 vendor libraries, IDE build directories, feature caches and the raw dataset are intentionally excluded.

## Project evolution

The initial approach was a compact **10+2** classifier: ten target commands, unknown and silence. It used a `49 x 10 x 1` MFCC input, 1,788 parameters and a 9.36 KB int8 model. It reached 85.58% float test accuracy and established the first U5/N6 deployment path.

The baseline was intentionally replaced because it recognized only ten explicit words, relied on precomputed MFCC input, and was too small to stress the U5 meaningfully. The final system expanded to all 35 Speech Commands words plus silence, used a 40-bin log-mel frontend, reached 94.70% int8 test accuracy, and added a complete U5 microphone-to-LED demonstration.

The complete baseline snapshot and board results are preserved under `baseline_10plus2/`.

## Dataset

Download [Google Speech Commands v0.02](https://www.tensorflow.org/datasets/catalog/speech_commands) and extract the dataset contents into `data/raw/`.

The directory should contain one folder per spoken word, `_background_noise_`, `validation_list.txt`, and `testing_list.txt`. The dataset is not committed because it is approximately 4 GB and is publicly available.

## Environment

### Docker and Jupyter

From `environment/docker`:

```powershell
docker compose up --build
```

Then open JupyterLab at `http://localhost:8888`. The repository is mounted as `/workspace/Project`, matching the notebook paths used during development.

### Local Python

Python 3.10 and TensorFlow 2.13 were used:

```powershell
python -m venv .venv
.\.venv\Scripts\Activate.ps1
pip install -r requirements.txt
```

## Training the final model

Open `notebooks/Training_SC35_Accuracy_Hunt.ipynb` and run the b36 configuration:

```python
metrics = train_candidate_streaming(
    variant="n6_logmel_accuracy",
    exp_name="kws_sc35_n6_logmel_accuracy_b36",
    vocabulary="sc35",
    base_channels=36,
    epochs=120,
    batch_size=64,
)
```

The pipeline performs RMS waveform normalization, computes 40-bin log-mel features, applies per-feature normalization, trains the CNN, and exports a representative-dataset calibrated full-int8 TFLite model.

The final artifact is included at `models/int8/kws_sc35_n6_logmel_accuracy_b36_int8.tflite`.

## Quantization evidence

Run these notebooks for the precision comparison:

- `notebooks/B36_Quantization_Evidence.ipynb`
- `notebooks/B36_Sub_Int8_Evidence.ipynb`

The int6 and int4 results are weight-only simulations with float32 activations. They demonstrate the accuracy/size trade-off but are not standard STM32Cube.AI or Neural-ART deployment formats.

## Generating Cube.AI validation vectors

From the repository root:

```powershell
python scripts/generate_test_vectors.py `
  --samples-per-class 50 `
  --metadata-json models/int8/kws_sc35_n6_logmel_accuracy_b36_int8_metadata.json `
  --out-dir mcu/validation_sets/kws_sc35_n6_logmel_accuracy_b36_balanced_50_per_class
```

Use the generated NumPy inputs as **My data** in STM32Cube.AI Studio validation. The labels and metadata allow exported outputs to be evaluated with `scripts/evaluate_cube_outputs.py`.

The generator creates the requested output directory automatically. Generated validation vectors are not tracked in the repository.

## STM32 firmware

### STM32U5

Target: `B-U585I-IOT02A`

The U5 application implements integrated microphone acquisition, RMS normalization, log-mel preprocessing, full-int8 inference, confidence/margin filtering, serial logging, and MAX7219 LED-matrix output.

The custom application code is in `firmware/u5/AI/App`. The `.ioc` and `.stai` files are included so the full project can be regenerated with STM32CubeMX/STM32Cube.AI. Vendor drivers and generated build products are excluded. To use the PowerShell build/flash helpers, regenerate the Cube projects under `workspace/KWS_MLonMCU_U5` and `workspace/KWS_MLonMCU_N6`; the local `workspace/` directory is ignored by Git.

### STM32N6

Target: `NUCLEO-N657X0-Q`

The N6 sources contain the CPU/Neural-ART application and FSBL code generated for the final model. The microphone smoke-test experiment is also included. The final N6 measurement uses Cube.AI validation data; the complete live microphone demonstration was performed on the U5.

## Reproducing reported results

The key result files are:

```text
results/metrics/kws_sc35_n6_logmel_accuracy_b36_metrics.json
results/metrics/u5_run15_b36_cpu_accuracy.json
results/metrics/n6_run23_b36_cpu_accuracy.json
results/metrics/n6_run24_b36_art_accuracy.json
results/live_demo/u5_wordlist_test_20260601_105559.csv
```

The board-validation files contain tested sample counts, accuracy, confusion matrices and Cube.AI timing information.

## Energy-estimation caveat

Power was not measured with a current probe or power analyzer. Any reported energy-per-inference values are illustrative estimates using:

```text
energy per inference = assumed active power x measured inference time
```

Only inference times are directly measured. Exact board energy requires synchronized voltage/current measurements covering capture, preprocessing, inference and display.


## Tools and hardware

- TensorFlow 2.13 and TensorFlow Lite full-int8 post-training quantization
- STM32Cube.AI Studio and STM32CubeIDE
- STM32U5 `B-U585I-IOT02A`
- STM32N6 `NUCLEO-N657X0-Q`
- X-NUCLEO-CCA02M2 microphone expansion board for N6 acquisition experiments
- MAX7219 8x8x4 LED matrix for U5 demo output
