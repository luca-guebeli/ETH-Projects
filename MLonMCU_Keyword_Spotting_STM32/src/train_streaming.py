import json
import hashlib
from pathlib import Path

import numpy as np
import tensorflow as tf

from .config import (
    BATCH_SIZE,
    DEFAULT_VOCABULARY,
    FLOAT_MODEL_DIR,
    INT8_MODEL_DIR,
    NUM_CLASSES,
    PROCESSED_DATA_DIR,
    RESULTS_DIR,
    SEED,
    ensure_project_dirs,
    get_class_labels,
)
from .dataset import augment_waveform_batch, build_split_manifests, make_waveform_dataset
from .evaluate import evaluate_tflite_model
from .features import compute_audio_features
from .model import build_model


FEATURE_CACHE_VERSION = 2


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


def default_base_channels(variant):
    if variant == "n6_wide":
        return 32
    if variant == "n6_logmel_accuracy":
        return 28
    if variant == "n6_logmel_time":
        return 20
    if variant in {"n6_compact", "n6_logmel_compact"}:
        return 24
    if variant in {"small", "small_plus"}:
        return 24
    return 16


def make_class_weight_from_manifest(records, num_classes, mode="balanced"):
    labels = np.array([r[4] for r in records], dtype=np.int32)
    counts = np.bincount(labels, minlength=num_classes).astype(np.float32)
    counts = np.maximum(counts, 1.0)
    weights = np.sum(counts) / (num_classes * counts)
    if mode == "sqrt_balanced":
        weights = np.sqrt(weights)
    return {i: float(weights[i]) for i in range(num_classes)}


def augment_mfcc_batch(features, time_mask_max=6, freq_mask_max=2):
    """Light SpecAugment-style masking on normalized MFCC batches."""
    frames = tf.shape(features)[1]
    coeffs = tf.shape(features)[2]

    time_width = tf.random.uniform([], 0, time_mask_max + 1, dtype=tf.int32)
    time_start = tf.random.uniform(
        [], 0, tf.maximum(1, frames - time_width + 1), dtype=tf.int32
    )
    time_idx = tf.range(frames)
    time_keep = tf.logical_or(time_idx < time_start, time_idx >= time_start + time_width)
    features = features * tf.cast(time_keep[tf.newaxis, :, tf.newaxis, tf.newaxis], features.dtype)

    freq_width = tf.random.uniform([], 0, freq_mask_max + 1, dtype=tf.int32)
    freq_start = tf.random.uniform(
        [], 0, tf.maximum(1, coeffs - freq_width + 1), dtype=tf.int32
    )
    freq_idx = tf.range(coeffs)
    freq_keep = tf.logical_or(freq_idx < freq_start, freq_idx >= freq_start + freq_width)
    return features * tf.cast(freq_keep[tf.newaxis, tf.newaxis, :, tf.newaxis], features.dtype)


def raw_feature_batch_dataset(
    split,
    batch_size,
    vocabulary,
    seed=SEED,
    feature_type="mfcc",
    num_mfcc=10,
    num_mel_bins=40,
    audio_preprocess="none",
):
    ds = make_waveform_dataset(
        split,
        batch_size=batch_size,
        shuffle=False,
        seed=seed,
        vocabulary=vocabulary,
    )

    def to_features(waveforms, labels):
        features = compute_audio_features(
            waveforms,
            feature_type=feature_type,
            num_mfcc=num_mfcc,
            num_mel_bins=num_mel_bins,
            preprocess=audio_preprocess,
        )
        return features, labels

    return ds.map(to_features, num_parallel_calls=tf.data.AUTOTUNE).prefetch(tf.data.AUTOTUNE)


def feature_cache_config(
    vocabulary,
    seed,
    feature_type,
    num_mfcc,
    num_mel_bins,
    audio_preprocess,
):
    return {
        "version": FEATURE_CACHE_VERSION,
        "vocabulary": vocabulary,
        "seed": int(seed),
        "feature_type": feature_type,
        "num_mfcc": int(num_mfcc),
        "num_mel_bins": int(num_mel_bins),
        "audio_preprocess": audio_preprocess,
    }


def feature_cache_key(config):
    payload = json.dumps(config, sort_keys=True).encode("utf-8")
    return hashlib.sha1(payload).hexdigest()[:12]


def collect_raw_features_numpy(
    split,
    batch_size,
    vocabulary,
    seed=SEED,
    feature_type="mfcc",
    num_mfcc=10,
    num_mel_bins=40,
    audio_preprocess="none",
):
    ds = raw_feature_batch_dataset(
        split,
        batch_size=batch_size,
        vocabulary=vocabulary,
        seed=seed,
        feature_type=feature_type,
        num_mfcc=num_mfcc,
        num_mel_bins=num_mel_bins,
        audio_preprocess=audio_preprocess,
    )
    xs = []
    ys = []
    for features, labels in ds:
        xs.append(features.numpy().astype(np.float32))
        ys.append(labels.numpy().astype(np.int32))
    return np.concatenate(xs, axis=0), np.concatenate(ys, axis=0)


def load_or_build_feature_cache(
    split,
    batch_size,
    vocabulary,
    seed=SEED,
    feature_type="mfcc",
    num_mfcc=10,
    num_mel_bins=40,
    audio_preprocess="none",
    force_rebuild=False,
):
    config = feature_cache_config(
        vocabulary=vocabulary,
        seed=seed,
        feature_type=feature_type,
        num_mfcc=num_mfcc,
        num_mel_bins=num_mel_bins,
        audio_preprocess=audio_preprocess,
    )
    key = feature_cache_key(config)
    cache_dir = PROCESSED_DATA_DIR / "feature_cache"
    cache_dir.mkdir(parents=True, exist_ok=True)
    prefix = cache_dir / f"{key}_{split}"
    x_path = prefix.with_name(prefix.name + "_x.npy")
    y_path = prefix.with_name(prefix.name + "_y.npy")
    meta_path = prefix.with_name(prefix.name + "_meta.json")

    if not force_rebuild and x_path.exists() and y_path.exists() and meta_path.exists():
        meta = json.loads(meta_path.read_text(encoding="utf-8"))
        if meta.get("config") == config and meta.get("split") == split:
            print(f"Loading cached {split} features: {x_path}")
            return np.load(x_path), np.load(y_path), meta

    print(f"Building cached {split} features...")
    x, y = collect_raw_features_numpy(
        split=split,
        batch_size=batch_size,
        vocabulary=vocabulary,
        seed=seed,
        feature_type=feature_type,
        num_mfcc=num_mfcc,
        num_mel_bins=num_mel_bins,
        audio_preprocess=audio_preprocess,
    )
    np.save(x_path, x.astype(np.float32))
    np.save(y_path, y.astype(np.int32))
    meta = {
        "config": config,
        "split": split,
        "samples": int(len(y)),
        "shape": list(x.shape),
        "x_path": str(x_path),
        "y_path": str(y_path),
    }
    meta_path.write_text(json.dumps(meta, indent=2) + "\n", encoding="utf-8")
    return x, y, meta


def compute_normalization_from_features(x_train, normalization="scalar"):
    if normalization == "per_feature":
        mean = np.mean(x_train, axis=0, keepdims=True).astype(np.float32)
        std = (np.std(x_train, axis=0, keepdims=True) + 1e-6).astype(np.float32)
    elif normalization == "scalar":
        mean = np.array(np.mean(x_train), dtype=np.float32).reshape((1, 1, 1, 1))
        std = np.array(np.std(x_train) + 1e-6, dtype=np.float32).reshape((1, 1, 1, 1))
    else:
        raise ValueError(f"Unknown normalization mode: {normalization}")
    return mean, std


def normalize_feature_array(x, mean, std):
    x = x.astype(np.float32, copy=False)
    x -= mean
    x /= std
    return x


def numpy_feature_dataset(
    x,
    y,
    batch_size,
    shuffle=False,
    seed=SEED,
    feature_augment=False,
    time_mask_max=6,
    freq_mask_max=2,
):
    ds = tf.data.Dataset.from_tensor_slices((x, y))
    if shuffle:
        ds = ds.shuffle(
            buffer_size=min(len(y), 8192),
            seed=seed,
            reshuffle_each_iteration=True,
        )
    ds = ds.batch(batch_size)
    if feature_augment:
        ds = ds.map(
            lambda features, labels: (
                augment_mfcc_batch(
                    features,
                    time_mask_max=time_mask_max,
                    freq_mask_max=freq_mask_max,
                ),
                labels,
            ),
            num_parallel_calls=tf.data.AUTOTUNE,
        )
    return ds.prefetch(tf.data.AUTOTUNE)


def make_optimizer(learning_rate, weight_decay=0.0):
    if weight_decay and weight_decay > 0:
        adamw = getattr(tf.keras.optimizers, "AdamW", None)
        if adamw is not None:
            return adamw(learning_rate=learning_rate, weight_decay=weight_decay)
        print("AdamW is not available in this TensorFlow build; falling back to Adam.")
    return tf.keras.optimizers.Adam(learning_rate)


def make_loss(num_classes, label_smoothing=0.0):
    if not label_smoothing or label_smoothing <= 0:
        return tf.keras.losses.SparseCategoricalCrossentropy(from_logits=True)

    def sparse_categorical_crossentropy_with_smoothing(y_true, y_pred):
        y_true = tf.cast(tf.reshape(y_true, [-1]), tf.int32)
        y_true = tf.one_hot(y_true, depth=num_classes)
        return tf.keras.losses.categorical_crossentropy(
            y_true,
            y_pred,
            from_logits=True,
            label_smoothing=label_smoothing,
        )

    sparse_categorical_crossentropy_with_smoothing.__name__ = (
        "sparse_categorical_crossentropy_with_smoothing"
    )
    return sparse_categorical_crossentropy_with_smoothing


def mfcc_batch_dataset(
    split,
    mean,
    std,
    batch_size,
    vocabulary,
    shuffle=False,
    seed=SEED,
    waveform_augment=False,
    feature_augment=False,
    feature_type="mfcc",
    num_mfcc=10,
    num_mel_bins=40,
    audio_preprocess="none",
    time_mask_max=6,
    freq_mask_max=2,
):
    ds = make_waveform_dataset(
        split,
        batch_size=batch_size,
        shuffle=shuffle,
        seed=seed,
        vocabulary=vocabulary,
    )
    mean_t = tf.convert_to_tensor(mean, dtype=tf.float32)
    std_t = tf.convert_to_tensor(std, dtype=tf.float32)

    def to_mfcc(waveforms, labels):
        if waveform_augment:
            waveforms = augment_waveform_batch(waveforms)
        features = compute_audio_features(
            waveforms,
            feature_type=feature_type,
            num_mfcc=num_mfcc,
            num_mel_bins=num_mel_bins,
            preprocess=audio_preprocess,
        )
        features = (features - mean_t) / std_t
        if feature_augment:
            features = augment_mfcc_batch(
                features,
                time_mask_max=time_mask_max,
                freq_mask_max=freq_mask_max,
            )
        return features, labels

    return ds.map(to_mfcc, num_parallel_calls=tf.data.AUTOTUNE).prefetch(tf.data.AUTOTUNE)


def compute_mfcc_normalization(
    batch_size,
    vocabulary,
    seed=SEED,
    feature_type="mfcc",
    num_mfcc=10,
    num_mel_bins=40,
    audio_preprocess="none",
    normalization="scalar",
):
    ds = make_waveform_dataset(
        "training",
        batch_size=batch_size,
        shuffle=False,
        seed=seed,
        vocabulary=vocabulary,
    )
    total = None
    total_sq = None
    count = 0
    for waveforms, _ in ds:
        features = compute_audio_features(
            waveforms,
            feature_type=feature_type,
            num_mfcc=num_mfcc,
            num_mel_bins=num_mel_bins,
            preprocess=audio_preprocess,
        )
        if normalization == "per_feature":
            batch_sum = tf.reduce_sum(features, axis=0, keepdims=True).numpy()
            batch_sq = tf.reduce_sum(tf.square(features), axis=0, keepdims=True).numpy()
            batch_count = int(features.shape[0])
        else:
            batch_sum = float(tf.reduce_sum(features).numpy())
            batch_sq = float(tf.reduce_sum(tf.square(features)).numpy())
            batch_count = int(tf.size(features).numpy())

        total = batch_sum if total is None else total + batch_sum
        total_sq = batch_sq if total_sq is None else total_sq + batch_sq
        count += batch_count

    mean = np.asarray(total / count, dtype=np.float32)
    variance = np.maximum(np.asarray(total_sq / count, dtype=np.float32) - np.square(mean), 1e-12)
    std = np.sqrt(variance).astype(np.float32) + np.float32(1e-6)
    return mean, std


def collect_mfcc_numpy(
    split,
    mean,
    std,
    batch_size,
    vocabulary,
    seed=SEED,
    limit=None,
    shuffle=False,
    feature_type="mfcc",
    num_mfcc=10,
    num_mel_bins=40,
    audio_preprocess="none",
):
    ds = mfcc_batch_dataset(
        split,
        mean,
        std,
        batch_size=batch_size,
        vocabulary=vocabulary,
        shuffle=shuffle,
        seed=seed,
        feature_type=feature_type,
        num_mfcc=num_mfcc,
        num_mel_bins=num_mel_bins,
        audio_preprocess=audio_preprocess,
    )
    xs = []
    ys = []
    collected = 0
    for features, labels in ds:
        x_np = features.numpy().astype(np.float32)
        y_np = labels.numpy().astype(np.int32)
        if limit is not None and collected + len(y_np) > limit:
            keep = limit - collected
            x_np = x_np[:keep]
            y_np = y_np[:keep]
        xs.append(x_np)
        ys.append(y_np)
        collected += len(y_np)
        if limit is not None and collected >= limit:
            break
    return np.concatenate(xs, axis=0), np.concatenate(ys, axis=0)


def quantize_model(exp_name, class_labels):
    model = tf.keras.models.load_model(FLOAT_MODEL_DIR / f"{exp_name}.h5", compile=False)
    x_rep = np.load(PROCESSED_DATA_DIR / "representative_mfcc.npy")

    def representative_dataset():
        for i in range(min(300, len(x_rep))):
            yield [x_rep[i : i + 1].astype(np.float32)]

    converter = tf.lite.TFLiteConverter.from_keras_model(model)
    converter.optimizations = [tf.lite.Optimize.DEFAULT]
    converter.representative_dataset = representative_dataset
    converter.target_spec.supported_ops = [tf.lite.OpsSet.TFLITE_BUILTINS_INT8]
    converter.inference_input_type = tf.int8
    converter.inference_output_type = tf.int8
    tflite_model = converter.convert()

    out_path = INT8_MODEL_DIR / f"{exp_name}_int8.tflite"
    out_path.write_bytes(tflite_model)

    interpreter = tf.lite.Interpreter(model_content=tflite_model)
    interpreter.allocate_tensors()
    input_details = interpreter.get_input_details()[0]
    output_details = interpreter.get_output_details()[0]
    in_scale, in_zero = input_details["quantization"]
    out_scale, out_zero = output_details["quantization"]

    metadata = {
        "exp_name": exp_name,
        "tflite_path": str(out_path),
        "size_bytes": len(tflite_model),
        "class_labels": list(class_labels),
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
    metadata_path = INT8_MODEL_DIR / f"{exp_name}_int8_metadata.json"
    metadata_path.write_text(json.dumps(metadata, indent=2) + "\n", encoding="utf-8")
    return out_path, metadata_path, metadata


def train_candidate_streaming(
    variant,
    exp_name,
    epochs,
    batch_size=BATCH_SIZE,
    base_channels=None,
    learning_rate=1e-3,
    patience=8,
    class_weight="balanced",
    vocabulary=DEFAULT_VOCABULARY,
    representative_samples=1000,
    waveform_augment=False,
    feature_augment=False,
    feature_type="mfcc",
    num_mfcc=10,
    num_mel_bins=40,
    audio_preprocess="none",
    normalization="scalar",
    cache_features=False,
    force_feature_cache=False,
    weight_decay=0.0,
    label_smoothing=0.0,
    time_mask_max=6,
    freq_mask_max=2,
    warm_start_exp_name=None,
    seed=SEED,
):
    ensure_project_dirs()
    tf.keras.backend.clear_session()
    tf.keras.utils.set_random_seed(seed)

    base_channels = base_channels or default_base_channels(variant)
    class_labels = get_class_labels(vocabulary)
    num_classes = len(class_labels)
    manifests = build_split_manifests(seed=seed, vocabulary=vocabulary)

    print(
        f"Training {exp_name}: variant={variant}, vocabulary={vocabulary}, "
        f"classes={num_classes}, base_channels={base_channels}"
    )
    print(
        f"Recipe: class_weight={class_weight}, "
        f"waveform_augment={waveform_augment}, feature_augment={feature_augment}, "
        f"weight_decay={weight_decay}, label_smoothing={label_smoothing}, "
        f"warm_start={warm_start_exp_name}"
    )
    print(
        f"Features: type={feature_type}, num_mfcc={num_mfcc}, "
        f"num_mel_bins={num_mel_bins}, audio_preprocess={audio_preprocess}, "
        f"normalization={normalization}"
    )
    if feature_augment:
        print(
            f"Feature augmentation: time_mask_max={time_mask_max}, "
            f"freq_mask_max={freq_mask_max}"
        )
    print(f"Feature cache: cache_features={cache_features}, force={force_feature_cache}")
    print("Split sizes:", {k: len(v) for k, v in manifests.items()})

    use_feature_cache = bool(cache_features and not waveform_augment)
    cache_metadata = {}
    if cache_features and waveform_augment:
        print("Feature cache disabled because waveform_augment=True changes features every epoch.")

    if use_feature_cache:
        x_train, y_train, train_cache_meta = load_or_build_feature_cache(
            split="training",
            batch_size=batch_size,
            vocabulary=vocabulary,
            seed=seed,
            feature_type=feature_type,
            num_mfcc=num_mfcc,
            num_mel_bins=num_mel_bins,
            audio_preprocess=audio_preprocess,
            force_rebuild=force_feature_cache,
        )
        x_val, y_val, val_cache_meta = load_or_build_feature_cache(
            split="validation",
            batch_size=batch_size,
            vocabulary=vocabulary,
            seed=seed,
            feature_type=feature_type,
            num_mfcc=num_mfcc,
            num_mel_bins=num_mel_bins,
            audio_preprocess=audio_preprocess,
            force_rebuild=force_feature_cache,
        )
        mean, std = compute_normalization_from_features(x_train, normalization=normalization)
        input_shape = tuple(x_train.shape[1:])
        x_train = normalize_feature_array(x_train, mean, std)
        x_val = normalize_feature_array(x_val, mean, std)
        train_ds = numpy_feature_dataset(
            x_train,
            y_train,
            batch_size=batch_size,
            shuffle=True,
            seed=seed,
            feature_augment=feature_augment,
            time_mask_max=time_mask_max,
            freq_mask_max=freq_mask_max,
        )
        val_ds = numpy_feature_dataset(
            x_val,
            y_val,
            batch_size=batch_size,
            shuffle=False,
            seed=seed,
        )
        cache_metadata = {
            "training": train_cache_meta,
            "validation": val_cache_meta,
        }
    else:
        print("Computing feature normalization from training stream...")
        mean, std = compute_mfcc_normalization(
            batch_size=batch_size,
            vocabulary=vocabulary,
            seed=seed,
            feature_type=feature_type,
            num_mfcc=num_mfcc,
            num_mel_bins=num_mel_bins,
            audio_preprocess=audio_preprocess,
            normalization=normalization,
        )
        input_shape = tuple(mean.shape[1:]) if normalization == "per_feature" else (
            49,
            num_mel_bins if feature_type == "log_mel" else num_mfcc,
            1,
        )

        train_ds = mfcc_batch_dataset(
            "training",
            mean,
            std,
            batch_size=batch_size,
            vocabulary=vocabulary,
            shuffle=True,
            seed=seed,
            waveform_augment=waveform_augment,
            feature_augment=feature_augment,
            feature_type=feature_type,
            num_mfcc=num_mfcc,
            num_mel_bins=num_mel_bins,
            audio_preprocess=audio_preprocess,
            time_mask_max=time_mask_max,
            freq_mask_max=freq_mask_max,
        )
        val_ds = mfcc_batch_dataset(
            "validation",
            mean,
            std,
            batch_size=batch_size,
            vocabulary=vocabulary,
            shuffle=False,
            seed=seed,
            feature_type=feature_type,
            num_mfcc=num_mfcc,
            num_mel_bins=num_mel_bins,
            audio_preprocess=audio_preprocess,
        )

    model = build_model(
        input_shape=input_shape,
        num_classes=num_classes,
        base_channels=base_channels,
        variant=variant,
    )
    if warm_start_exp_name:
        warm_start_path = FLOAT_MODEL_DIR / f"{warm_start_exp_name}.h5"
        if not warm_start_path.exists():
            raise FileNotFoundError(f"Warm-start model not found: {warm_start_path}")
        warm_model = tf.keras.models.load_model(warm_start_path, compile=False)
        if tuple(warm_model.input_shape[1:]) != tuple(model.input_shape[1:]):
            raise ValueError(
                "Warm-start input shape mismatch: "
                f"{warm_model.input_shape[1:]} vs {model.input_shape[1:]}"
            )
        if tuple(warm_model.output_shape[1:]) != tuple(model.output_shape[1:]):
            raise ValueError(
                "Warm-start output shape mismatch: "
                f"{warm_model.output_shape[1:]} vs {model.output_shape[1:]}"
            )
        model.set_weights(warm_model.get_weights())
        print(f"Loaded warm-start weights from: {warm_start_path}")

    model.compile(
        optimizer=make_optimizer(learning_rate, weight_decay=weight_decay),
        loss=make_loss(num_classes, label_smoothing=label_smoothing),
        metrics=[tf.keras.metrics.SparseCategoricalAccuracy(name="accuracy")],
    )
    model.summary()

    callbacks = [
        tf.keras.callbacks.ReduceLROnPlateau(
            monitor="val_accuracy",
            mode="max",
            factor=0.5,
            patience=max(2, patience // 2),
            min_lr=1e-5,
            verbose=1,
        ),
        tf.keras.callbacks.EarlyStopping(
            monitor="val_accuracy",
            mode="max",
            patience=patience,
            restore_best_weights=True,
            verbose=1,
        ),
    ]
    if class_weight in {"balanced", "sqrt_balanced"}:
        weights = make_class_weight_from_manifest(
            manifests["training"], num_classes, mode=class_weight
        )
    else:
        weights = None

    history = model.fit(
        train_ds,
        validation_data=val_ds,
        epochs=epochs,
        class_weight=weights,
        callbacks=callbacks,
    )

    print("Collecting test features for evaluation and board vectors...")
    if use_feature_cache:
        x_test, y_test, test_cache_meta = load_or_build_feature_cache(
            split="testing",
            batch_size=batch_size,
            vocabulary=vocabulary,
            seed=seed,
            feature_type=feature_type,
            num_mfcc=num_mfcc,
            num_mel_bins=num_mel_bins,
            audio_preprocess=audio_preprocess,
            force_rebuild=force_feature_cache,
        )
        x_test = normalize_feature_array(x_test, mean, std)
        cache_metadata["testing"] = test_cache_meta
    else:
        x_test, y_test = collect_mfcc_numpy(
            "testing",
            mean,
            std,
            batch_size=batch_size,
            vocabulary=vocabulary,
            seed=seed,
            feature_type=feature_type,
            num_mfcc=num_mfcc,
            num_mel_bins=num_mel_bins,
            audio_preprocess=audio_preprocess,
        )
    test_loss, test_acc = model.evaluate(x_test, y_test, verbose=0)
    print("Float test accuracy:", test_acc)

    print("Collecting representative features for int8 quantization...")
    if use_feature_cache:
        rng = np.random.default_rng(seed)
        rep_count = min(int(representative_samples), len(x_train))
        rep_indices = rng.permutation(len(x_train))[:rep_count]
        x_rep = x_train[rep_indices].astype(np.float32)
    else:
        x_rep, _ = collect_mfcc_numpy(
            "training",
            mean,
            std,
            batch_size=batch_size,
            vocabulary=vocabulary,
            seed=seed,
            limit=representative_samples,
            shuffle=True,
            feature_type=feature_type,
            num_mfcc=num_mfcc,
            num_mel_bins=num_mel_bins,
            audio_preprocess=audio_preprocess,
        )

    model.save(FLOAT_MODEL_DIR / f"{exp_name}.h5", include_optimizer=False)
    np.save(PROCESSED_DATA_DIR / "x_test_mfcc.npy", x_test.astype(np.float32))
    np.save(PROCESSED_DATA_DIR / "y_test.npy", y_test.astype(np.int32))
    np.save(PROCESSED_DATA_DIR / "train_mean.npy", mean.astype(np.float32))
    np.save(PROCESSED_DATA_DIR / "train_std.npy", std.astype(np.float32))
    np.save(PROCESSED_DATA_DIR / "representative_mfcc.npy", x_rep.astype(np.float32))
    (PROCESSED_DATA_DIR / "class_labels.json").write_text(
        json.dumps(class_labels, indent=2) + "\n", encoding="utf-8"
    )

    tflite_path, metadata_path, metadata = quantize_model(exp_name, class_labels)
    int8_acc = evaluate_tflite_model(tflite_path, x_test, y_test)
    print("Int8 test accuracy:", int8_acc)
    print("TFLite size:", metadata["size_bytes"])
    print("Input quantization:", metadata["input"])

    metrics = {
        "exp_name": exp_name,
        "variant": variant,
        "vocabulary": vocabulary,
        "class_labels": class_labels,
        "num_classes": num_classes,
        "base_channels": base_channels,
        "class_weight": class_weight,
        "learning_rate": float(learning_rate),
        "weight_decay": float(weight_decay),
        "label_smoothing": float(label_smoothing),
        "waveform_augment": bool(waveform_augment),
        "feature_augment": bool(feature_augment),
        "time_mask_max": int(time_mask_max),
        "freq_mask_max": int(freq_mask_max),
        "warm_start_exp_name": warm_start_exp_name,
        "feature_type": feature_type,
        "num_mfcc": int(num_mfcc),
        "num_mel_bins": int(num_mel_bins),
        "audio_preprocess": audio_preprocess,
        "normalization": normalization,
        "cache_features": bool(use_feature_cache),
        "feature_cache": cache_metadata,
        "input_shape": list(input_shape),
        "float_test_loss": float(test_loss),
        "float_test_accuracy": float(test_acc),
        "int8_test_accuracy": float(int8_acc),
        "tflite_size_bytes": int(metadata["size_bytes"]),
        "quantization_metadata": metadata,
        "history": history.history,
    }
    metrics_path = RESULTS_DIR / "metrics" / f"{exp_name}_metrics.json"
    metrics_path.write_text(json.dumps(to_jsonable(metrics), indent=2) + "\n", encoding="utf-8")
    print("Saved:", metrics_path)
    print("Saved:", tflite_path)
    print("Saved:", metadata_path)
    return metrics
