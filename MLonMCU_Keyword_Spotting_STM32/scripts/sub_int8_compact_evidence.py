"""Evaluate sub-int8 weight-only quantization on the compact KWS model.

This is intentionally a presentation evidence script, not a deployment export.
STM32Cube.AI / Neural-ART uses standard full-int8 TFLite for this project. The
goal here is to answer the question: "why not go smaller than int8?"

The script simulates symmetric n-bit quantized weights in the Keras model while
leaving activations as float32. That gives a fast, honest lower-precision
accuracy check without pretending that 4-bit is a ready STM32 deployment path.
"""

from __future__ import annotations

import argparse
import csv
import json
import sys
from pathlib import Path

import numpy as np
import tensorflow as tf

PROJECT_ROOT = Path(__file__).resolve().parents[1]
if str(PROJECT_ROOT) not in sys.path:
    sys.path.insert(0, str(PROJECT_ROOT))

from src.config import FLOAT_MODEL_DIR, PROCESSED_DATA_DIR, RESULTS_DIR


DEFAULT_EXP_NAME = "kws_sc35_n6_logmel_compact"


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(
        description="Run weight-only sub-int8 simulation for presentation evidence."
    )
    parser.add_argument("--exp-name", default=DEFAULT_EXP_NAME)
    parser.add_argument(
        "--bits",
        default="6,4,3,2",
        help="Comma-separated signed weight bit-widths to simulate.",
    )
    parser.add_argument(
        "--per-class",
        type=int,
        default=0,
        help="Balanced samples per class. Use 0 for the full test set.",
    )
    parser.add_argument("--batch-size", type=int, default=128)
    parser.add_argument(
        "--output-csv",
        type=Path,
        default=RESULTS_DIR / "presentation_tables" / "sub_int8_compact_summary.csv",
    )
    parser.add_argument(
        "--merged-csv",
        type=Path,
        default=RESULTS_DIR
        / "presentation_tables"
        / "quantization_summary_with_subint.csv",
    )
    return parser.parse_args()


def balanced_indices(y: np.ndarray, per_class: int) -> np.ndarray:
    if per_class <= 0:
        return np.arange(len(y), dtype=np.int64)

    rng = np.random.default_rng(42)
    indices: list[int] = []
    for label in sorted(np.unique(y).tolist()):
        class_indices = np.flatnonzero(y == label)
        if len(class_indices) > per_class:
            class_indices = rng.choice(class_indices, size=per_class, replace=False)
        indices.extend(class_indices.tolist())
    indices = np.asarray(indices, dtype=np.int64)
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
    idx = balanced_indices(y_all, per_class)
    x_all = np.load(x_path, mmap_mode="r")
    return np.asarray(x_all[idx], dtype=np.float32), np.asarray(y_all[idx], dtype=np.int32)


def evaluate(model: tf.keras.Model, x: np.ndarray, y: np.ndarray, batch_size: int) -> float:
    logits = model.predict(x, batch_size=batch_size, verbose=0)
    pred = np.argmax(logits, axis=1)
    return float(np.mean(pred == y))


def quantize_weight_array(weights: np.ndarray, bits: int) -> np.ndarray:
    if bits < 2:
        raise ValueError("Signed weight quantization needs at least 2 bits.")
    if weights.size == 0:
        return weights

    max_abs = float(np.max(np.abs(weights)))
    if max_abs == 0.0:
        return weights.astype(np.float32)

    qmax = (2 ** (bits - 1)) - 1
    scale = max_abs / qmax
    q = np.round(weights / scale)
    q = np.clip(q, -qmax, qmax)
    return (q * scale).astype(np.float32)


def clone_with_weight_bits(model: tf.keras.Model, bits: int) -> tuple[tf.keras.Model, int, int]:
    quantized = tf.keras.models.clone_model(model)
    quantized.set_weights(model.get_weights())

    quantized_weight_values = 0
    float_bias_values = 0
    for layer in quantized.layers:
        old_weights = layer.get_weights()
        if not old_weights:
            continue

        new_weights = []
        for array in old_weights:
            if array.ndim >= 2:
                new_weights.append(quantize_weight_array(array, bits))
                quantized_weight_values += int(array.size)
            else:
                new_weights.append(array.astype(np.float32))
                float_bias_values += int(array.size)
        layer.set_weights(new_weights)

    return quantized, quantized_weight_values, float_bias_values


def read_existing_quant_rows(path: Path) -> list[dict[str, str]]:
    if not path.exists():
        return []
    with path.open(newline="", encoding="utf-8") as f:
        return list(csv.DictReader(f))


def write_csv(path: Path, rows: list[dict]) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    if not rows:
        return
    keys: list[str] = []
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


def main() -> None:
    args = parse_args()
    bits_list = [int(item.strip()) for item in args.bits.split(",") if item.strip()]

    model_path = FLOAT_MODEL_DIR / f"{args.exp_name}.h5"
    if not model_path.exists():
        raise FileNotFoundError(f"Missing model: {model_path}")

    print(f"Loading model: {model_path}")
    model = tf.keras.models.load_model(model_path, compile=False)
    x_eval, y_eval = load_eval_data(args.per_class)
    print(f"Evaluation data: x={x_eval.shape}, y={y_eval.shape}")

    baseline_accuracy = evaluate(model, x_eval, y_eval, args.batch_size)
    rows: list[dict] = [
        {
            "experiment": args.exp_name,
            "export": "float32_keras_reference",
            "weight_bits": 32,
            "activation_dtype": "float32",
            "accuracy_pct": 100.0 * baseline_accuracy,
            "estimated_packed_weights_kib": "",
            "note": "Keras reference, not a TFLite export row",
        }
    ]

    for bits in bits_list:
        print(f"Simulating {bits}-bit weight-only quantization...")
        q_model, q_values, bias_values = clone_with_weight_bits(model, bits)
        accuracy = evaluate(q_model, x_eval, y_eval, args.batch_size)
        packed_weights_kib = (q_values * bits + bias_values * 32) / 8.0 / 1024.0
        rows.append(
            {
                "experiment": args.exp_name,
                "export": f"simulated_int{bits}_weights",
                "weight_bits": bits,
                "activation_dtype": "float32",
                "accuracy_pct": 100.0 * accuracy,
                "estimated_packed_weights_kib": packed_weights_kib,
                "note": "weight-only simulation; not a STM32Cube.AI/Neural-ART deployment format",
            }
        )

    write_csv(args.output_csv, rows)
    print(f"Saved: {args.output_csv}")

    quant_summary_path = RESULTS_DIR / "presentation_tables" / "quantization_summary.csv"
    existing = read_existing_quant_rows(quant_summary_path)
    merged: list[dict] = []
    for row in existing:
        merged.append(
            {
                "export": row.get("export", ""),
                "input_output_dtype": row.get("input_output_dtype", ""),
                "size_kib": row.get("size_kib", ""),
                "accuracy_pct": row.get("accuracy_pct", ""),
                "size_reduction_vs_float32": row.get("size_reduction_vs_float32", ""),
                "note": "TFLite export",
            }
        )

    float_size = None
    for row in existing:
        if row.get("export") == "float32_tflite":
            float_size = float(row["size_kib"])

    for row in rows[1:]:
        size_kib = float(row["estimated_packed_weights_kib"])
        merged.append(
            {
                "export": row["export"],
                "input_output_dtype": f"int{row['weight_bits']} weights / float32 activations",
                "size_kib": f"{size_kib:.1f}*",
                "accuracy_pct": f"{float(row['accuracy_pct']):.2f}",
                "size_reduction_vs_float32": f"{(float_size / size_kib):.2f}x*"
                if float_size
                else "",
                "note": "simulation only; not Cube.AI deployable",
            }
        )
    write_csv(args.merged_csv, merged)
    print(f"Saved: {args.merged_csv}")

    print(json.dumps(rows, indent=2))


if __name__ == "__main__":
    main()
