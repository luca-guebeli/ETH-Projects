import argparse
import json
import numpy as np
import tensorflow as tf

from .dataset import build_numpy_datasets
from .features import compute_mfccs
from .model import build_model
from .config import (
    BATCH_SIZE,
    EPOCHS,
    EXP_NAME,
    FLOAT_MODEL_DIR,
    DEFAULT_VOCABULARY,
    PROCESSED_DATA_DIR,
    RESULTS_DIR,
    ensure_project_dirs,
    get_class_labels,
)

def compute_mfccs_batched(x, batch_size=64):
    parts = []
    for i in range(0, len(x), batch_size):
        xb = tf.convert_to_tensor(x[i:i+batch_size], dtype=tf.float32)
        mfcc = compute_mfccs(xb).numpy().astype(np.float32)
        parts.append(mfcc)
    return np.concatenate(parts, axis=0)

def normalize_from_train(x_train, x_val, x_test):
    mean = np.mean(x_train, axis=(0, 1, 2), keepdims=True)
    std = np.std(x_train, axis=(0, 1, 2), keepdims=True) + 1e-6
    return (x_train - mean) / std, (x_val - mean) / std, (x_test - mean) / std, mean, std


def to_jsonable(value):
    if isinstance(value, dict):
        return {str(k): to_jsonable(v) for k, v in value.items()}
    if isinstance(value, (list, tuple)):
        return [to_jsonable(v) for v in value]
    if isinstance(value, np.ndarray):
        return value.tolist()
    if isinstance(value, np.generic):
        return value.item()
    return value


def parse_args():
    parser = argparse.ArgumentParser(description="Train a compact KWS model.")
    parser.add_argument(
        "--variant",
        choices=[
            "tiny",
            "small",
            "small_plus",
            "n6_compact",
            "n6_logmel_compact",
            "n6_logmel_time",
            "n6_wide",
        ],
        default="tiny",
    )
    parser.add_argument("--exp-name", default=EXP_NAME)
    parser.add_argument("--epochs", type=int, default=EPOCHS)
    parser.add_argument("--batch-size", type=int, default=BATCH_SIZE)
    parser.add_argument("--base-channels", type=int, default=None)
    parser.add_argument("--learning-rate", type=float, default=1e-3)
    parser.add_argument("--patience", type=int, default=8)
    parser.add_argument(
        "--class-weight",
        choices=["none", "balanced", "sqrt_balanced"],
        default="balanced",
    )
    parser.add_argument(
        "--vocabulary",
        choices=["commands10", "sc35"],
        default=DEFAULT_VOCABULARY,
        help="commands10 = 10 keywords + unknown + silence; sc35 = 35 Speech Commands words + silence.",
    )
    return parser.parse_args()


def default_base_channels(variant):
    if variant == "n6_wide":
        return 32
    if variant == "n6_logmel_time":
        return 20
    if variant in {"n6_compact", "n6_logmel_compact"}:
        return 24
    if variant in {"small", "small_plus"}:
        return 24
    return 16


def make_class_weight(y, num_classes, mode="balanced"):
    counts = np.bincount(y.astype(np.int32), minlength=num_classes).astype(np.float32)
    counts = np.maximum(counts, 1.0)
    weights = np.sum(counts) / (num_classes * counts)
    if mode == "sqrt_balanced":
        weights = np.sqrt(weights)
    return {i: float(weights[i]) for i in range(num_classes)}


def main():
    args = parse_args()
    ensure_project_dirs()
    base_channels = args.base_channels
    if base_channels is None:
        base_channels = default_base_channels(args.variant)
    class_labels = get_class_labels(args.vocabulary)
    num_classes = len(class_labels)

    (x_train, y_train), (x_val, y_val), (x_test, y_test) = build_numpy_datasets(
        vocabulary=args.vocabulary
    )

    x_train = compute_mfccs_batched(x_train, args.batch_size)
    x_val = compute_mfccs_batched(x_val, args.batch_size)
    x_test = compute_mfccs_batched(x_test, args.batch_size)
    x_train, x_val, x_test, mean, std = normalize_from_train(x_train, x_val, x_test)

    model = build_model(
        input_shape=x_train.shape[1:],
        num_classes=num_classes,
        base_channels=base_channels,
        variant=args.variant,
    )
    model.compile(
        optimizer=tf.keras.optimizers.Adam(args.learning_rate),
        loss=tf.keras.losses.SparseCategoricalCrossentropy(from_logits=True),
        metrics=["accuracy"]
    )

    callbacks = [
        tf.keras.callbacks.ReduceLROnPlateau(
            monitor="val_accuracy",
            mode="max",
            factor=0.5,
            patience=max(2, args.patience // 2),
            min_lr=1e-5,
            verbose=1,
        ),
        tf.keras.callbacks.EarlyStopping(
            monitor="val_accuracy",
            mode="max",
            patience=args.patience,
            restore_best_weights=True,
            verbose=1,
        ),
    ]
    class_weight = (
        make_class_weight(y_train, num_classes, mode=args.class_weight)
        if args.class_weight in {"balanced", "sqrt_balanced"}
        else None
    )

    history = model.fit(
        x_train, y_train,
        validation_data=(x_val, y_val),
        batch_size=args.batch_size,
        epochs=args.epochs,
        class_weight=class_weight,
        callbacks=callbacks,
    )

    test_loss, test_acc = model.evaluate(x_test, y_test, verbose=0)
    print("Float test accuracy:", test_acc)

    model.save(FLOAT_MODEL_DIR / f"{args.exp_name}.h5")
    np.save(PROCESSED_DATA_DIR / "x_test_mfcc.npy", x_test.astype(np.float32))
    np.save(PROCESSED_DATA_DIR / "y_test.npy", y_test)
    np.save(PROCESSED_DATA_DIR / "train_mean.npy", mean.astype(np.float32))
    np.save(PROCESSED_DATA_DIR / "train_std.npy", std.astype(np.float32))
    np.save(PROCESSED_DATA_DIR / "representative_mfcc.npy", x_train[:1000].astype(np.float32))
    (PROCESSED_DATA_DIR / "class_labels.json").write_text(
        json.dumps(class_labels, indent=2) + "\n", encoding="utf-8"
    )

    metrics = {
        "exp_name": args.exp_name,
        "variant": args.variant,
        "vocabulary": args.vocabulary,
        "class_labels": class_labels,
        "num_classes": num_classes,
        "base_channels": base_channels,
        "class_weight": args.class_weight,
        "float_test_loss": float(test_loss),
        "float_test_accuracy": float(test_acc),
        "history": history.history,
    }
    with open(RESULTS_DIR / "metrics" / f"{args.exp_name}_train_history.json", "w") as f:
        json.dump(to_jsonable(metrics), f, indent=2)

if __name__ == "__main__":
    main()
