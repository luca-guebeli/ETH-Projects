import json
import numpy as np
import tensorflow as tf

from .dataset import build_numpy_datasets
from .features import compute_mfccs
from .model import build_model
from .config import BATCH_SIZE, EPOCHS, NUM_CLASSES, PROJECT_ROOT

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

def main():
    for path in [PROJECT_ROOT / "models" / "float", PROJECT_ROOT / "data" / "processed", PROJECT_ROOT / "results" / "metrics"]:
        path.mkdir(parents=True, exist_ok=True)

    (x_train, y_train), (x_val, y_val), (x_test, y_test) = build_numpy_datasets()

    x_train = compute_mfccs_batched(x_train, BATCH_SIZE)
    x_val = compute_mfccs_batched(x_val, BATCH_SIZE)
    x_test = compute_mfccs_batched(x_test, BATCH_SIZE)
    x_train, x_val, x_test, mean, std = normalize_from_train(x_train, x_val, x_test)

    model = build_model(input_shape=x_train.shape[1:], num_classes=NUM_CLASSES)
    model.compile(
        optimizer=tf.keras.optimizers.Adam(1e-3),
        loss=tf.keras.losses.SparseCategoricalCrossentropy(from_logits=True),
        metrics=["accuracy"]
    )

    history = model.fit(
        x_train, y_train,
        validation_data=(x_val, y_val),
        batch_size=BATCH_SIZE,
        epochs=EPOCHS
    )

    test_loss, test_acc = model.evaluate(x_test, y_test, verbose=0)
    print("Float test accuracy:", test_acc)

    model.save(PROJECT_ROOT / "models" / "float" / "kws_u5_baseline.h5")
    np.save(PROJECT_ROOT / "data" / "processed" / "x_test_mfcc.npy", x_test.astype(np.float32))
    np.save(PROJECT_ROOT / "data" / "processed" / "y_test.npy", y_test)
    np.save(PROJECT_ROOT / "data" / "processed" / "train_mean.npy", mean.astype(np.float32))
    np.save(PROJECT_ROOT / "data" / "processed" / "train_std.npy", std.astype(np.float32))
    np.save(PROJECT_ROOT / "data" / "processed" / "representative_mfcc.npy", x_train[:1000].astype(np.float32))

    with open(PROJECT_ROOT / "results" / "metrics" / "train_history.json", "w") as f:
        json.dump(history.history, f)

if __name__ == "__main__":
    main()
