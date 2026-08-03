"""Build presentation evidence for KWS deployment choices.

This script is intentionally aimed at fast, defensible ablations:

* quantization: float32 TFLite vs float16/dynamic range vs full int8
* pruning: unstructured magnitude pruning without changing architecture

Run it from the project root inside the Docker/Jupyter environment that has
TensorFlow installed.
"""

from __future__ import annotations

import argparse
import csv
import json
import sys
from pathlib import Path

import numpy as np
import tensorflow as tf

PROJECT_ROOT_FALLBACK = Path(__file__).resolve().parents[1]
if str(PROJECT_ROOT_FALLBACK) not in sys.path:
    sys.path.insert(0, str(PROJECT_ROOT_FALLBACK))

from src.config import FLOAT_MODEL_DIR, INT8_MODEL_DIR, PROCESSED_DATA_DIR, RESULTS_DIR


DEFAULT_EXP_NAME = "kws_sc35_n6_logmel_compact"


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(
        description="Generate quantization/pruning evidence CSVs and plots."
    )
    parser.add_argument("--exp-name", default=DEFAULT_EXP_NAME)
    parser.add_argument(
        "--output-dir",
        type=Path,
        default=RESULTS_DIR / "presentation_evidence",
    )
    parser.add_argument(
        "--per-class",
        type=int,
        default=50,
        help="Balanced samples per class for quick evaluation. Use 0 for full test set.",
    )
    parser.add_argument("--batch-size", type=int, default=128)
    parser.add_argument("--representative-count", type=int, default=300)
    parser.add_argument(
        "--prune-sparsities",
        default="0.25,0.50,0.75,0.90",
        help="Comma-separated unstructured sparsity levels for pruning ablation.",
    )
    parser.add_argument(
        "--skip-pruning",
        action="store_true",
        help="Only run the quantization comparison.",
    )
    parser.add_argument(
        "--pruned-int8",
        action="store_true",
        help="Also export int8 TFLite for pruned models. Slower, but useful.",
    )
    return parser.parse_args()


def ensure_output_dir(path: Path) -> None:
    path.mkdir(parents=True, exist_ok=True)


def load_json(path: Path) -> dict:
    if not path.exists():
        return {}
    return json.loads(path.read_text(encoding="utf-8"))


def balanced_indices(y: np.ndarray, per_class: int) -> np.ndarray:
    if per_class <= 0:
        return np.arange(len(y), dtype=np.int64)

    rng = np.random.default_rng(42)
    indices = []
    for label in sorted(np.unique(y).tolist()):
        class_indices = np.flatnonzero(y == label)
        if len(class_indices) > per_class:
            class_indices = rng.choice(class_indices, size=per_class, replace=False)
        indices.extend(class_indices.tolist())
    indices = np.array(indices, dtype=np.int64)
    rng.shuffle(indices)
    return indices


def load_eval_data(per_class: int) -> tuple[np.ndarray, np.ndarray]:
    x_path = PROCESSED_DATA_DIR / "x_test_mfcc.npy"
    y_path = PROCESSED_DATA_DIR / "y_test.npy"
    if not x_path.exists() or not y_path.exists():
        raise FileNotFoundError(
            "Missing processed test arrays. Expected data/processed/x_test_mfcc.npy "
            "and data/processed/y_test.npy."
        )

    y_all = np.load(y_path)
    idx = balanced_indices(y_all, per_class=per_class)
    x_all = np.load(x_path, mmap_mode="r")
    x = np.asarray(x_all[idx], dtype=np.float32)
    y = np.asarray(y_all[idx], dtype=np.int32)
    return x, y


def load_representative_data(count: int) -> np.ndarray:
    rep_path = PROCESSED_DATA_DIR / "representative_mfcc.npy"
    if not rep_path.exists():
        raise FileNotFoundError("Missing data/processed/representative_mfcc.npy")
    x_rep = np.load(rep_path, mmap_mode="r")
    count = min(int(count), len(x_rep))
    return np.asarray(x_rep[:count], dtype=np.float32)


def representative_dataset(x_rep: np.ndarray):
    for i in range(len(x_rep)):
        yield [x_rep[i : i + 1].astype(np.float32)]


def convert_float32_tflite(model: tf.keras.Model) -> bytes:
    converter = tf.lite.TFLiteConverter.from_keras_model(model)
    return converter.convert()


def convert_float16_tflite(model: tf.keras.Model) -> bytes:
    converter = tf.lite.TFLiteConverter.from_keras_model(model)
    converter.optimizations = [tf.lite.Optimize.DEFAULT]
    converter.target_spec.supported_types = [tf.float16]
    return converter.convert()


def convert_dynamic_range_tflite(model: tf.keras.Model) -> bytes:
    converter = tf.lite.TFLiteConverter.from_keras_model(model)
    converter.optimizations = [tf.lite.Optimize.DEFAULT]
    return converter.convert()


def convert_full_int8_tflite(model: tf.keras.Model, x_rep: np.ndarray) -> bytes:
    converter = tf.lite.TFLiteConverter.from_keras_model(model)
    converter.optimizations = [tf.lite.Optimize.DEFAULT]
    converter.representative_dataset = lambda: representative_dataset(x_rep)
    converter.target_spec.supported_ops = [tf.lite.OpsSet.TFLITE_BUILTINS_INT8]
    converter.inference_input_type = tf.int8
    converter.inference_output_type = tf.int8
    return converter.convert()


def write_tflite(path: Path, data: bytes) -> Path:
    path.write_bytes(data)
    return path


def evaluate_keras(model: tf.keras.Model, x: np.ndarray, y: np.ndarray, batch_size: int) -> float:
    logits = model.predict(x, batch_size=batch_size, verbose=0)
    pred = np.argmax(logits, axis=1)
    return float(np.mean(pred == y))


def evaluate_tflite(path: Path, x: np.ndarray, y: np.ndarray) -> tuple[float, dict]:
    interpreter = tf.lite.Interpreter(model_path=str(path))
    interpreter.allocate_tensors()
    input_details = interpreter.get_input_details()[0]
    output_details = interpreter.get_output_details()[0]
    input_dtype = input_details["dtype"]
    in_scale, in_zero = input_details["quantization"]

    correct = 0
    for i in range(len(y)):
        sample = x[i : i + 1].astype(np.float32)
        if np.issubdtype(input_dtype, np.integer):
            if not in_scale:
                raise ValueError(f"Quantized input has no scale in {path}")
            sample = np.round(sample / in_scale + in_zero)
            info = np.iinfo(input_dtype)
            sample = np.clip(sample, info.min, info.max).astype(input_dtype)
        else:
            sample = sample.astype(input_dtype)

        interpreter.set_tensor(input_details["index"], sample)
        interpreter.invoke()
        output = interpreter.get_tensor(output_details["index"])
        correct += int(np.argmax(output, axis=1)[0] == y[i])

    metadata = {
        "input_dtype": str(input_dtype),
        "output_dtype": str(output_details["dtype"]),
        "input_quantization": [float(in_scale), int(in_zero)] if in_scale else None,
        "output_quantization": [
            float(output_details["quantization"][0]),
            int(output_details["quantization"][1]),
        ]
        if output_details["quantization"][0]
        else None,
    }
    return float(correct / len(y)), metadata


def write_csv(path: Path, rows: list[dict]) -> None:
    if not rows:
        return
    keys = []
    seen = set()
    for row in rows:
        for key in row:
            if key not in seen:
                keys.append(key)
                seen.add(key)
    with path.open("w", newline="", encoding="utf-8") as f:
        writer = csv.DictWriter(f, fieldnames=keys)
        writer.writeheader()
        writer.writerows(rows)


def try_import_matplotlib():
    try:
        import matplotlib.pyplot as plt

        return plt
    except Exception as exc:  # pragma: no cover - depends on environment
        print(f"Skipping plots because matplotlib is unavailable: {exc}")
        return None


def plot_quantization(rows: list[dict], output_dir: Path) -> None:
    plt = try_import_matplotlib()
    if plt is None:
        return

    labels = [row["variant"] for row in rows]
    sizes = [row["size_kib"] for row in rows]
    accuracies = [100.0 * row["accuracy"] for row in rows]

    fig, ax_size = plt.subplots(figsize=(8, 4.5))
    x = np.arange(len(labels))
    ax_size.bar(x, sizes, color="#4C78A8", label="TFLite size")
    ax_size.set_ylabel("TFLite size [KiB]")
    ax_size.set_xticks(x)
    ax_size.set_xticklabels(labels, rotation=20, ha="right")

    ax_acc = ax_size.twinx()
    ax_acc.plot(x, accuracies, color="#F58518", marker="o", label="Accuracy")
    ax_acc.set_ylabel("Accuracy [%]")
    ax_acc.set_ylim(max(0, min(accuracies) - 5), min(100, max(accuracies) + 5))

    fig.suptitle("Quantization trade-off: size vs accuracy")
    fig.tight_layout()
    fig.savefig(output_dir / "quantization_size_accuracy.png", dpi=180)
    plt.close(fig)

    fig, ax = plt.subplots(figsize=(6.5, 4.5))
    ax.scatter(sizes, accuracies, s=80, color="#54A24B")
    for label, size, acc in zip(labels, sizes, accuracies):
        ax.annotate(label, (size, acc), textcoords="offset points", xytext=(6, 4))
    ax.set_xlabel("TFLite size [KiB]")
    ax.set_ylabel("Accuracy [%]")
    ax.set_title("Quantized model keeps accuracy with less storage")
    ax.grid(True, alpha=0.25)
    fig.tight_layout()
    fig.savefig(output_dir / "quantization_scatter.png", dpi=180)
    plt.close(fig)


def plot_pruning(rows: list[dict], output_dir: Path) -> None:
    plt = try_import_matplotlib()
    if plt is None:
        return

    sparsities = [100.0 * row["target_sparsity"] for row in rows]
    accuracies = [100.0 * row["accuracy"] for row in rows]
    sizes = [row["dense_float32_tflite_size_kib"] for row in rows]

    fig, ax_acc = plt.subplots(figsize=(8, 4.5))
    ax_acc.plot(sparsities, accuracies, marker="o", color="#E45756", label="Accuracy")
    ax_acc.set_xlabel("Unstructured sparsity [% of Conv/Dense weights zeroed]")
    ax_acc.set_ylabel("Accuracy [%]")
    ax_acc.grid(True, alpha=0.25)

    ax_size = ax_acc.twinx()
    ax_size.plot(sparsities, sizes, marker="s", color="#4C78A8", label="Dense TFLite size")
    ax_size.set_ylabel("Dense float32 TFLite size [KiB]")

    fig.suptitle("Unstructured pruning does not create a smaller dense deployment")
    fig.tight_layout()
    fig.savefig(output_dir / "pruning_accuracy_size.png", dpi=180)
    plt.close(fig)


def run_quantization_ablation(
    model: tf.keras.Model,
    exp_name: str,
    output_dir: Path,
    x_eval: np.ndarray,
    y_eval: np.ndarray,
    x_rep: np.ndarray,
) -> list[dict]:
    rows = []
    variants = [
        ("float32", convert_float32_tflite),
        ("float16_weights", convert_float16_tflite),
        ("dynamic_range_int8_weights", convert_dynamic_range_tflite),
    ]

    for name, converter in variants:
        print(f"Converting {name}...")
        path = write_tflite(output_dir / f"{exp_name}_{name}.tflite", converter(model))
        accuracy, metadata = evaluate_tflite(path, x_eval, y_eval)
        rows.append(
            {
                "variant": name,
                "accuracy": accuracy,
                "size_bytes": path.stat().st_size,
                "size_kib": path.stat().st_size / 1024.0,
                "input_dtype": metadata["input_dtype"],
                "output_dtype": metadata["output_dtype"],
                "note": "host/reference comparison",
            }
        )

    int8_existing = INT8_MODEL_DIR / f"{exp_name}_int8.tflite"
    if int8_existing.exists():
        int8_path = int8_existing
    else:
        print("Converting full int8...")
        int8_path = write_tflite(
            output_dir / f"{exp_name}_full_int8.tflite",
            convert_full_int8_tflite(model, x_rep),
        )
    accuracy, metadata = evaluate_tflite(int8_path, x_eval, y_eval)
    rows.append(
        {
            "variant": "full_int8",
            "accuracy": accuracy,
            "size_bytes": int8_path.stat().st_size,
            "size_kib": int8_path.stat().st_size / 1024.0,
            "input_dtype": metadata["input_dtype"],
            "output_dtype": metadata["output_dtype"],
            "note": "STM32 deployment/N6 Neural-ART path",
        }
    )

    float_size = next(row["size_bytes"] for row in rows if row["variant"] == "float32")
    for row in rows:
        row["compression_vs_float32"] = float_size / row["size_bytes"]
        row["accuracy_percent"] = 100.0 * row["accuracy"]

    write_csv(output_dir / "quantization_comparison.csv", rows)
    plot_quantization(rows, output_dir)
    return rows


def clone_with_unstructured_pruning(
    model: tf.keras.Model,
    target_sparsity: float,
) -> tuple[tf.keras.Model, float]:
    pruned = tf.keras.models.clone_model(model)
    pruned.set_weights(model.get_weights())

    prunable_values = []
    for layer in pruned.layers:
        for weights in layer.get_weights():
            if weights.ndim >= 2:
                prunable_values.append(np.abs(weights).reshape(-1))
    if not prunable_values:
        return pruned, 0.0

    all_values = np.concatenate(prunable_values)
    threshold = float(np.quantile(all_values, target_sparsity))

    prunable_count = 0
    zero_count = 0
    for layer in pruned.layers:
        old_weights = layer.get_weights()
        new_weights = []
        for weights in old_weights:
            if weights.ndim >= 2:
                mask = np.abs(weights) > threshold
                weights = weights * mask
                prunable_count += int(weights.size)
                zero_count += int(np.sum(weights == 0))
            new_weights.append(weights)
        if old_weights:
            layer.set_weights(new_weights)

    return pruned, float(zero_count / max(1, prunable_count))


def run_pruning_ablation(
    model: tf.keras.Model,
    exp_name: str,
    output_dir: Path,
    x_eval: np.ndarray,
    y_eval: np.ndarray,
    x_rep: np.ndarray,
    batch_size: int,
    sparsities: list[float],
    convert_int8: bool,
) -> list[dict]:
    rows = []

    baseline_acc = evaluate_keras(model, x_eval, y_eval, batch_size=batch_size)
    baseline_float_path = write_tflite(
        output_dir / f"{exp_name}_prune_baseline_float32.tflite",
        convert_float32_tflite(model),
    )
    rows.append(
        {
            "target_sparsity": 0.0,
            "actual_sparsity": 0.0,
            "accuracy": baseline_acc,
            "accuracy_percent": 100.0 * baseline_acc,
            "dense_float32_tflite_size_bytes": baseline_float_path.stat().st_size,
            "dense_float32_tflite_size_kib": baseline_float_path.stat().st_size / 1024.0,
            "dense_int8_tflite_size_bytes": "",
            "dense_int8_tflite_size_kib": "",
            "note": "baseline dense model",
        }
    )

    for sparsity in sparsities:
        print(f"Pruning to target sparsity {sparsity:.0%}...")
        pruned, actual_sparsity = clone_with_unstructured_pruning(model, sparsity)
        accuracy = evaluate_keras(pruned, x_eval, y_eval, batch_size=batch_size)
        float_path = write_tflite(
            output_dir / f"{exp_name}_pruned_{int(sparsity * 100):02d}_float32.tflite",
            convert_float32_tflite(pruned),
        )

        int8_size = ""
        int8_size_kib = ""
        if convert_int8:
            int8_path = write_tflite(
                output_dir / f"{exp_name}_pruned_{int(sparsity * 100):02d}_int8.tflite",
                convert_full_int8_tflite(pruned, x_rep),
            )
            int8_size = int8_path.stat().st_size
            int8_size_kib = int8_size / 1024.0

        rows.append(
            {
                "target_sparsity": sparsity,
                "actual_sparsity": actual_sparsity,
                "accuracy": accuracy,
                "accuracy_percent": 100.0 * accuracy,
                "dense_float32_tflite_size_bytes": float_path.stat().st_size,
                "dense_float32_tflite_size_kib": float_path.stat().st_size / 1024.0,
                "dense_int8_tflite_size_bytes": int8_size,
                "dense_int8_tflite_size_kib": int8_size_kib,
                "note": "weights zeroed but architecture unchanged",
            }
        )

    write_csv(output_dir / "pruning_comparison.csv", rows)
    plot_pruning(rows, output_dir)
    return rows


def find_row(rows: list[dict], variant: str) -> dict:
    for row in rows:
        if row.get("variant") == variant:
            return row
    return {}


def write_answers(
    output_dir: Path,
    exp_name: str,
    quant_rows: list[dict],
    prune_rows: list[dict],
) -> None:
    metrics = load_json(RESULTS_DIR / "metrics" / f"{exp_name}_metrics.json")
    float_row = find_row(quant_rows, "float32")
    int8_row = find_row(quant_rows, "full_int8")

    lines = [
        "# Presentation Answers",
        "",
        f"Model under test: `{exp_name}`.",
        "",
        "## Why use int8 quantization?",
        "",
        "- The trained network starts as float32, but the STM32 deployment uses full int8 TFLite.",
        "- int8 reduces storage and memory bandwidth while preserving accuracy closely enough for KWS.",
        "- Full int8 is also the deployment path used by STM32Cube.AI and the N6 Neural-ART accelerator.",
    ]
    if float_row and int8_row:
        lines.extend(
            [
                (
                    f"- In this run, float32 TFLite was {float_row['size_kib']:.1f} KiB "
                    f"at {100.0 * float_row['accuracy']:.2f}% accuracy."
                ),
                (
                    f"- Full int8 TFLite was {int8_row['size_kib']:.1f} KiB "
                    f"at {100.0 * int8_row['accuracy']:.2f}% accuracy "
                    f"on the same evaluation subset."
                ),
                (
                    f"- Compression vs float32: {int8_row['compression_vs_float32']:.2f}x."
                ),
            ]
        )

    if metrics:
        lines.extend(
            [
                "",
                "Saved training metrics:",
                (
                    f"- Full test float accuracy: "
                    f"{100.0 * metrics.get('float_test_accuracy', 0.0):.2f}%."
                ),
                (
                    f"- Full test int8 accuracy: "
                    f"{100.0 * metrics.get('int8_test_accuracy', 0.0):.2f}%."
                ),
                f"- Exported int8 size: {metrics.get('tflite_size_bytes', 0) / 1024.0:.1f} KiB.",
            ]
        )

    lines.extend(
        [
            "",
            "## Why not unstructured pruning?",
            "",
            "- Unstructured pruning sets many individual weights to zero, but the exported STM32 model is still a dense Conv2D/Dense graph unless the compiler/runtime exploits sparse storage and sparse kernels.",
            "- That means the dense TFLite file size and dense MACC count remain essentially unchanged.",
            "- Accuracy usually drops unless we add fine-tuning, and even after fine-tuning the board latency benefit is not guaranteed.",
            "- For this project, a smaller dense architecture is a cleaner choice than sparse pruning.",
        ]
    )
    if prune_rows:
        last = prune_rows[-1]
        base = prune_rows[0]
        lines.extend(
            [
                (
                    f"- Example: target {100.0 * last['target_sparsity']:.0f}% pruning "
                    f"gave {100.0 * last['accuracy']:.2f}% accuracy vs "
                    f"{100.0 * base['accuracy']:.2f}% baseline."
                ),
                (
                    f"- Dense float32 TFLite size changed from "
                    f"{base['dense_float32_tflite_size_kib']:.1f} KiB to "
                    f"{last['dense_float32_tflite_size_kib']:.1f} KiB, so the zeros did not make the deployed dense graph smaller."
                ),
            ]
        )

    lines.extend(
        [
            "",
            "## Why not distillation as the final solution?",
            "",
            "- Distillation is useful, but it is a training method rather than a direct deployment optimization.",
            "- A distilled student still needs the same int8 export, Cube.AI validation, and board measurements as any other model.",
            "- It adds a teacher/student training stage, so it only belongs in the final solution if the student beats the clean log-mel compact model on accuracy, size, or latency.",
            "- For this project, keep distillation as an optional comparison/future-work item unless the dedicated pilot shows a clear win.",
            "",
            "## Why log-mel features?",
            "",
            "- The clean 40-bin log-mel model beat the earlier MFCC/wide SC35 candidates while using a compact deployment graph.",
            "- Log-mel keeps more spectral detail than 10 MFCC coefficients, which helps separate similar short words.",
            "- The final model still has a small `[49, 40, 1]` input, so it remains practical for MCU inference.",
            "",
            "## Why N6 Neural-ART?",
            "",
            "- The N6 can run the same int8 model on CPU or Neural-ART.",
            "- Neural-ART gives the main inference-latency result while keeping the same validation pipeline.",
            "- Existing board summary for the clean compact model: U5 CPU `32.800 ms`, N6 CPU `6.127 ms`, N6 Neural-ART `0.651 ms` per sample.",
            "- Existing board accuracy for the clean compact model: U5 CPU `78.22%`, N6 CPU `78.22%`, N6 Neural-ART `78.44%` on the balanced 50-per-class set.",
            "",
            "## Why not use the smaller time-axis model as final?",
            "",
            "- It is faster on Neural-ART, but the accuracy loss is too large.",
            "- Existing board summary: time-axis model N6 Neural-ART `0.494 ms`, but only `74.67%` accuracy.",
            "- The clean compact model is the better final trade-off: `0.651 ms` and `78.44%`.",
            "",
            "## Files generated by this script",
            "",
            "- `quantization_comparison.csv`",
            "- `pruning_comparison.csv`",
            "- `quantization_size_accuracy.png`",
            "- `quantization_scatter.png`",
            "- `pruning_accuracy_size.png`",
            "- optional: run `scripts/distillation_pilot.py` for `distillation_pilot.csv` and `distillation_pilot.png`",
        ]
    )

    (output_dir / "answers.md").write_text("\n".join(lines) + "\n", encoding="utf-8")


def main() -> None:
    args = parse_args()
    ensure_output_dir(args.output_dir)

    model_path = FLOAT_MODEL_DIR / f"{args.exp_name}.h5"
    if not model_path.exists():
        raise FileNotFoundError(f"Missing model: {model_path}")

    print(f"Loading model: {model_path}")
    model = tf.keras.models.load_model(model_path, compile=False)
    x_eval, y_eval = load_eval_data(per_class=args.per_class)
    x_rep = load_representative_data(count=args.representative_count)
    print(f"Evaluation subset: x={x_eval.shape}, y={y_eval.shape}")
    print(f"Representative set: x={x_rep.shape}")

    quant_rows = run_quantization_ablation(
        model=model,
        exp_name=args.exp_name,
        output_dir=args.output_dir,
        x_eval=x_eval,
        y_eval=y_eval,
        x_rep=x_rep,
    )

    prune_rows = []
    if not args.skip_pruning:
        sparsities = [
            float(item.strip())
            for item in args.prune_sparsities.split(",")
            if item.strip()
        ]
        prune_rows = run_pruning_ablation(
            model=model,
            exp_name=args.exp_name,
            output_dir=args.output_dir,
            x_eval=x_eval,
            y_eval=y_eval,
            x_rep=x_rep,
            batch_size=args.batch_size,
            sparsities=sparsities,
            convert_int8=args.pruned_int8,
        )

    write_answers(args.output_dir, args.exp_name, quant_rows, prune_rows)
    print(f"Saved evidence to: {args.output_dir}")


if __name__ == "__main__":
    main()
