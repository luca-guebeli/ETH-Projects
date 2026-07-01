"""Train a small hard-label student and a distilled student for comparison.

This is an optional presentation experiment. It uses the cached log-mel feature
arrays, so it avoids recomputing audio features and is much faster than the
original waveform training pipeline.
"""

from __future__ import annotations

import argparse
import csv
import json
import sys
from pathlib import Path
from time import perf_counter

import numpy as np
import tensorflow as tf

PROJECT_ROOT_FALLBACK = Path(__file__).resolve().parents[1]
if str(PROJECT_ROOT_FALLBACK) not in sys.path:
    sys.path.insert(0, str(PROJECT_ROOT_FALLBACK))

from src.config import FLOAT_MODEL_DIR, INT8_MODEL_DIR, PROCESSED_DATA_DIR, RESULTS_DIR
from src.model import build_model


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description="Run a compact distillation pilot.")
    parser.add_argument("--teacher-exp", default="kws_sc35_n6_logmel_compact")
    parser.add_argument("--student-exp", default="kws_sc35_distill_student_b16")
    parser.add_argument("--variant", default="n6_logmel_compact")
    parser.add_argument("--base-channels", type=int, default=16)
    parser.add_argument("--epochs", type=int, default=20)
    parser.add_argument("--batch-size", type=int, default=128)
    parser.add_argument("--learning-rate", type=float, default=1e-3)
    parser.add_argument("--temperature", type=float, default=3.0)
    parser.add_argument(
        "--alpha",
        type=float,
        default=0.5,
        help="Hard-label loss weight. Distillation loss weight is 1 - alpha.",
    )
    parser.add_argument(
        "--cache-key",
        default="83424e58eafe",
        help="Feature-cache key for SC35 log-mel RMS features.",
    )
    parser.add_argument(
        "--max-train-samples",
        type=int,
        default=0,
        help="Use 0 for full cached training set, or a smaller number for a fast pilot.",
    )
    parser.add_argument("--representative-count", type=int, default=300)
    parser.add_argument(
        "--output-dir",
        type=Path,
        default=RESULTS_DIR / "presentation_evidence",
    )
    return parser.parse_args()


def load_array(path: Path, limit: int = 0, dtype=None) -> np.ndarray:
    arr = np.load(path, mmap_mode="r")
    if limit and limit > 0:
        arr = arr[:limit]
    return np.array(arr, dtype=dtype, copy=True) if dtype is not None else np.array(arr, copy=True)


def balanced_limited_indices(y: np.ndarray, limit: int, seed: int = 42) -> np.ndarray:
    """Select a class-balanced subset for smoke runs."""
    if limit <= 0 or limit >= len(y):
        return np.arange(len(y), dtype=np.int64)

    rng = np.random.default_rng(seed)
    labels = np.array(sorted(np.unique(y).tolist()), dtype=np.int32)
    per_class = max(1, limit // len(labels))
    selected = []
    for label in labels:
        matches = np.flatnonzero(y == label)
        take = min(per_class, len(matches))
        selected.extend(rng.choice(matches, size=take, replace=False).tolist())

    remaining = limit - len(selected)
    if remaining > 0:
        selected_set = set(selected)
        leftover = np.array([i for i in range(len(y)) if i not in selected_set], dtype=np.int64)
        if len(leftover):
            selected.extend(
                rng.choice(leftover, size=min(remaining, len(leftover)), replace=False).tolist()
            )

    selected = np.array(selected, dtype=np.int64)
    rng.shuffle(selected)
    return selected


def load_cached_split(cache_key: str, split: str, limit: int = 0) -> tuple[np.ndarray, np.ndarray]:
    cache_dir = PROCESSED_DATA_DIR / "feature_cache"
    x_path = cache_dir / f"{cache_key}_{split}_x.npy"
    y_path = cache_dir / f"{cache_key}_{split}_y.npy"
    if not x_path.exists() or not y_path.exists():
        raise FileNotFoundError(
            f"Missing cached split '{split}'. Expected {x_path} and {y_path}."
        )

    y_all = np.load(y_path, mmap_mode="r")
    if limit and limit > 0:
        indices = balanced_limited_indices(np.asarray(y_all), limit=limit)
        x_all = np.load(x_path, mmap_mode="r")
        return (
            np.array(x_all[indices], dtype=np.float32, copy=True),
            np.array(y_all[indices], dtype=np.int32, copy=True),
        )

    return load_array(x_path, dtype=np.float32), load_array(y_path, dtype=np.int32)


def normalize_in_place(x: np.ndarray, mean: np.ndarray, std: np.ndarray) -> np.ndarray:
    x -= mean
    x /= std
    return x


def representative_dataset(x_rep: np.ndarray):
    for i in range(len(x_rep)):
        yield [x_rep[i : i + 1].astype(np.float32)]


def convert_int8(model: tf.keras.Model, x_rep: np.ndarray) -> bytes:
    converter = tf.lite.TFLiteConverter.from_keras_model(model)
    converter.optimizations = [tf.lite.Optimize.DEFAULT]
    converter.representative_dataset = lambda: representative_dataset(x_rep)
    converter.target_spec.supported_ops = [tf.lite.OpsSet.TFLITE_BUILTINS_INT8]
    converter.inference_input_type = tf.int8
    converter.inference_output_type = tf.int8
    return converter.convert()


def write_int8_metadata(model_name: str, int8_path: Path, int8_bytes: bytes) -> Path:
    interpreter = tf.lite.Interpreter(model_content=int8_bytes)
    interpreter.allocate_tensors()
    input_details = interpreter.get_input_details()[0]
    output_details = interpreter.get_output_details()[0]
    in_scale, in_zero = input_details["quantization"]
    out_scale, out_zero = output_details["quantization"]

    labels_path = PROCESSED_DATA_DIR / "class_labels.json"
    class_labels = []
    if labels_path.exists():
        class_labels = json.loads(labels_path.read_text(encoding="utf-8"))

    metadata = {
        "exp_name": model_name,
        "tflite_path": str(int8_path),
        "size_bytes": len(int8_bytes),
        "class_labels": class_labels,
        "num_classes": len(class_labels),
        "input": {
            "name": input_details["name"],
            "shape": input_details["shape"].astype(int).tolist(),
            "dtype": str(input_details["dtype"]),
            "scale": float(in_scale),
            "zero_point": int(in_zero),
        },
        "output": {
            "name": output_details["name"],
            "shape": output_details["shape"].astype(int).tolist(),
            "dtype": str(output_details["dtype"]),
            "scale": float(out_scale),
            "zero_point": int(out_zero),
        },
    }
    metadata_path = INT8_MODEL_DIR / f"{model_name}_int8_metadata.json"
    metadata_path.write_text(json.dumps(metadata, indent=2) + "\n", encoding="utf-8")
    return metadata_path


def evaluate_tflite(path: Path, x: np.ndarray, y: np.ndarray) -> float:
    interpreter = tf.lite.Interpreter(model_path=str(path))
    interpreter.allocate_tensors()
    input_details = interpreter.get_input_details()[0]
    output_details = interpreter.get_output_details()[0]
    in_scale, in_zero = input_details["quantization"]

    correct = 0
    for i in range(len(y)):
        sample = x[i : i + 1].astype(np.float32)
        sample = np.round(sample / in_scale + in_zero)
        sample = np.clip(sample, -128, 127).astype(np.int8)
        interpreter.set_tensor(input_details["index"], sample)
        interpreter.invoke()
        output = interpreter.get_tensor(output_details["index"])
        correct += int(np.argmax(output, axis=1)[0] == y[i])
    return float(correct / len(y))


def write_csv(path: Path, rows: list[dict]) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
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


def plot_rows(rows: list[dict], output_dir: Path) -> None:
    try:
        import matplotlib.pyplot as plt
    except Exception as exc:  # pragma: no cover
        print(f"Skipping distillation plot because matplotlib is unavailable: {exc}")
        return

    labels = [row["model"] for row in rows]
    accuracies = [100.0 * row["int8_test_accuracy"] for row in rows]
    sizes = [row["int8_size_bytes"] / 1024.0 for row in rows]
    x = np.arange(len(labels))

    fig, ax_acc = plt.subplots(figsize=(7, 4.5))
    ax_acc.bar(x - 0.18, accuracies, width=0.36, color="#F58518", label="Accuracy")
    ax_acc.set_ylabel("Int8 test accuracy [%]")
    ax_acc.set_xticks(x)
    ax_acc.set_xticklabels(labels, rotation=15, ha="right")

    ax_size = ax_acc.twinx()
    ax_size.bar(x + 0.18, sizes, width=0.36, color="#4C78A8", label="Size")
    ax_size.set_ylabel("Int8 TFLite size [KiB]")

    fig.suptitle("Distillation pilot: student accuracy vs size")
    fig.tight_layout()
    fig.savefig(output_dir / "distillation_pilot.png", dpi=180)
    plt.close(fig)


class Distiller(tf.keras.Model):
    def __init__(
        self,
        student: tf.keras.Model,
        teacher: tf.keras.Model,
        alpha: float,
        temperature: float,
    ) -> None:
        super().__init__()
        self.student = student
        self.teacher = teacher
        self.alpha = alpha
        self.temperature = temperature
        self.student_loss_fn = tf.keras.losses.SparseCategoricalCrossentropy(
            from_logits=True
        )
        self.distill_loss_fn = tf.keras.losses.KLDivergence()
        self.accuracy_metric = tf.keras.metrics.SparseCategoricalAccuracy(
            name="accuracy"
        )

    @property
    def metrics(self):
        return [self.accuracy_metric]

    def train_step(self, data):
        x, y = data
        teacher_logits = self.teacher(x, training=False)
        teacher_probs = tf.nn.softmax(teacher_logits / self.temperature, axis=1)

        with tf.GradientTape() as tape:
            student_logits = self.student(x, training=True)
            hard_loss = self.student_loss_fn(y, student_logits)
            student_probs = tf.nn.softmax(student_logits / self.temperature, axis=1)
            soft_loss = self.distill_loss_fn(teacher_probs, student_probs)
            loss = self.alpha * hard_loss + (
                1.0 - self.alpha
            ) * soft_loss * self.temperature * self.temperature

        gradients = tape.gradient(loss, self.student.trainable_variables)
        self.optimizer.apply_gradients(zip(gradients, self.student.trainable_variables))
        self.accuracy_metric.update_state(y, student_logits)
        return {"loss": loss, "accuracy": self.accuracy_metric.result()}

    def test_step(self, data):
        x, y = data
        logits = self.student(x, training=False)
        loss = self.student_loss_fn(y, logits)
        self.accuracy_metric.update_state(y, logits)
        return {"loss": loss, "accuracy": self.accuracy_metric.result()}


def train_hard_student(
    input_shape,
    num_classes: int,
    args: argparse.Namespace,
    train_ds,
    val_ds,
) -> tuple[tf.keras.Model, dict, float]:
    student = build_model(
        input_shape=input_shape,
        num_classes=num_classes,
        base_channels=args.base_channels,
        variant=args.variant,
    )
    student.compile(
        optimizer=tf.keras.optimizers.Adam(args.learning_rate),
        loss=tf.keras.losses.SparseCategoricalCrossentropy(from_logits=True),
        metrics=["accuracy"],
    )
    start = perf_counter()
    history = student.fit(
        train_ds,
        validation_data=val_ds,
        epochs=args.epochs,
        callbacks=[
            tf.keras.callbacks.EarlyStopping(
                monitor="val_accuracy",
                mode="max",
                patience=5,
                restore_best_weights=True,
            )
        ],
    )
    return student, history.history, perf_counter() - start


def train_distilled_student(
    teacher: tf.keras.Model,
    input_shape,
    num_classes: int,
    args: argparse.Namespace,
    train_ds,
    val_ds,
) -> tuple[tf.keras.Model, dict, float]:
    student = build_model(
        input_shape=input_shape,
        num_classes=num_classes,
        base_channels=args.base_channels,
        variant=args.variant,
    )
    distiller = Distiller(
        student=student,
        teacher=teacher,
        alpha=args.alpha,
        temperature=args.temperature,
    )
    distiller.compile(optimizer=tf.keras.optimizers.Adam(args.learning_rate))
    start = perf_counter()
    history = distiller.fit(
        train_ds,
        validation_data=val_ds,
        epochs=args.epochs,
        callbacks=[
            tf.keras.callbacks.EarlyStopping(
                monitor="val_accuracy",
                mode="max",
                patience=5,
                restore_best_weights=True,
            )
        ],
    )
    return student, history.history, perf_counter() - start


def export_and_measure(
    model: tf.keras.Model,
    model_name: str,
    x_test: np.ndarray,
    y_test: np.ndarray,
    x_rep: np.ndarray,
    output_dir: Path,
    train_seconds: float,
    history: dict,
) -> dict:
    model.compile(
        optimizer=tf.keras.optimizers.Adam(),
        loss=tf.keras.losses.SparseCategoricalCrossentropy(from_logits=True),
        metrics=["accuracy"],
    )
    float_acc = float(model.evaluate(x_test, y_test, verbose=0)[1])
    float_path = FLOAT_MODEL_DIR / f"{model_name}.h5"
    model.save(float_path)

    int8_bytes = convert_int8(model, x_rep)
    int8_path = INT8_MODEL_DIR / f"{model_name}_int8.tflite"
    int8_path.write_bytes(int8_bytes)
    metadata_path = write_int8_metadata(model_name, int8_path, int8_bytes)
    int8_acc = evaluate_tflite(int8_path, x_test, y_test)

    metrics = {
        "model": model_name,
        "float_test_accuracy": float_acc,
        "int8_test_accuracy": int8_acc,
        "int8_size_bytes": int8_path.stat().st_size,
        "train_seconds": train_seconds,
        "epochs_ran": len(history.get("loss", [])),
        "float_model_path": str(float_path),
        "int8_model_path": str(int8_path),
        "metadata_path": str(metadata_path),
    }
    metrics_path = output_dir / f"{model_name}_distillation_metrics.json"
    metrics_path.write_text(json.dumps(metrics, indent=2) + "\n", encoding="utf-8")
    return metrics


def main() -> None:
    args = parse_args()
    args.output_dir.mkdir(parents=True, exist_ok=True)
    FLOAT_MODEL_DIR.mkdir(parents=True, exist_ok=True)
    INT8_MODEL_DIR.mkdir(parents=True, exist_ok=True)

    teacher_path = FLOAT_MODEL_DIR / f"{args.teacher_exp}.h5"
    if not teacher_path.exists():
        raise FileNotFoundError(f"Missing teacher model: {teacher_path}")

    print(f"Loading teacher: {teacher_path}")
    teacher = tf.keras.models.load_model(teacher_path, compile=False)

    train_limit = args.max_train_samples if args.max_train_samples > 0 else 0
    x_train, y_train = load_cached_split(args.cache_key, "training", limit=train_limit)
    x_val, y_val = load_cached_split(args.cache_key, "validation")
    x_test, y_test = load_cached_split(args.cache_key, "testing")

    mean = np.load(PROCESSED_DATA_DIR / "train_mean.npy").astype(np.float32)
    std = np.load(PROCESSED_DATA_DIR / "train_std.npy").astype(np.float32)
    normalize_in_place(x_train, mean, std)
    normalize_in_place(x_val, mean, std)
    normalize_in_place(x_test, mean, std)

    x_rep = np.asarray(x_train[: args.representative_count], dtype=np.float32)
    input_shape = tuple(x_train.shape[1:])
    num_classes = int(teacher.output_shape[-1])
    print(
        "Loaded feature splits:",
        {
            "train": list(x_train.shape),
            "val": list(x_val.shape),
            "test": list(x_test.shape),
            "classes": num_classes,
            "train_label_min_max": [int(np.min(y_train)), int(np.max(y_train))],
        },
    )

    train_ds = (
        tf.data.Dataset.from_tensor_slices((x_train, y_train))
        .shuffle(min(len(y_train), 8192), seed=42, reshuffle_each_iteration=True)
        .batch(args.batch_size)
        .prefetch(tf.data.AUTOTUNE)
    )
    val_ds = (
        tf.data.Dataset.from_tensor_slices((x_val, y_val))
        .batch(args.batch_size)
        .prefetch(tf.data.AUTOTUNE)
    )

    rows = []

    print("Training hard-label student...")
    hard_model, hard_history, hard_seconds = train_hard_student(
        input_shape=input_shape,
        num_classes=num_classes,
        args=args,
        train_ds=train_ds,
        val_ds=val_ds,
    )
    rows.append(
        export_and_measure(
            model=hard_model,
            model_name=f"{args.student_exp}_hard",
            x_test=x_test,
            y_test=y_test,
            x_rep=x_rep,
            output_dir=args.output_dir,
            train_seconds=hard_seconds,
            history=hard_history,
        )
    )

    print("Training distilled student...")
    distilled_model, distilled_history, distilled_seconds = train_distilled_student(
        teacher=teacher,
        input_shape=input_shape,
        num_classes=num_classes,
        args=args,
        train_ds=train_ds,
        val_ds=val_ds,
    )
    rows.append(
        export_and_measure(
            model=distilled_model,
            model_name=f"{args.student_exp}_distilled",
            x_test=x_test,
            y_test=y_test,
            x_rep=x_rep,
            output_dir=args.output_dir,
            train_seconds=distilled_seconds,
            history=distilled_history,
        )
    )

    write_csv(args.output_dir / "distillation_pilot.csv", rows)
    plot_rows(rows, args.output_dir)
    print(f"Saved distillation pilot results to: {args.output_dir}")


if __name__ == "__main__":
    main()
