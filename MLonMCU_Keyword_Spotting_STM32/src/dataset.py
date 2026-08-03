from pathlib import Path
import random
import numpy as np
import tensorflow as tf
from scipy.io import wavfile

from .config import (
    DATASET_PATH,
    DEFAULT_VOCABULARY,
    SAMPLE_RATE,
    CLIP_SAMPLES,
    SILENCE_LABEL,
    UNKNOWN_LABEL,
    BATCH_SIZE,
    SEED,
    SILENCE_TRAIN_SAMPLES,
    SILENCE_EVAL_SAMPLES,
    SILENCE_GAIN_MAX,
    TIME_SHIFT_SAMPLES,
    GAIN_MIN,
    GAIN_MAX,
    NOISE_STDDEV,
    get_label_to_index,
    get_vocabulary,
)

LABEL_TO_INDEX = get_label_to_index(DEFAULT_VOCABULARY)

INDEX_TO_LABEL = {v: k for k, v in LABEL_TO_INDEX.items()}

REAL_SAMPLE = 0
SILENCE_SAMPLE = 1


def read_list_file(path: Path):
    with open(path, "r") as f:
        return set(line.strip() for line in f if line.strip())


def get_split(relative_path, val_list, test_list):
    rel = relative_path.replace("\\", "/")
    if rel in val_list:
        return "validation"
    if rel in test_list:
        return "testing"
    return "training"


def to_mono(audio: np.ndarray) -> np.ndarray:
    if audio.ndim > 1:
        audio = np.mean(audio, axis=1)
    return audio


def pcm_to_float32(audio: np.ndarray) -> np.ndarray:
    if np.issubdtype(audio.dtype, np.floating):
        return audio.astype(np.float32)

    if audio.dtype == np.int16:
        return audio.astype(np.float32) / 32768.0
    if audio.dtype == np.int32:
        return audio.astype(np.float32) / 2147483648.0
    if audio.dtype == np.uint8:
        return (audio.astype(np.float32) - 128.0) / 128.0

    return audio.astype(np.float32)


def pad_or_trim(audio: np.ndarray) -> np.ndarray:
    if len(audio) < CLIP_SAMPLES:
        audio = np.pad(audio, (0, CLIP_SAMPLES - len(audio)))
    else:
        audio = audio[:CLIP_SAMPLES]
    return audio.astype(np.float32)


def load_wav(path) -> np.ndarray:
    sr, audio = wavfile.read(path)
    if sr != SAMPLE_RATE:
        raise ValueError(f"Unexpected sample rate in {path}: {sr}")

    audio = to_mono(audio)
    audio = pcm_to_float32(audio)
    audio = pad_or_trim(audio)
    return audio


def load_silence_clip(path, start, gain) -> np.ndarray:
    sr, audio = wavfile.read(path)
    if sr != SAMPLE_RATE:
        raise ValueError(f"Unexpected sample rate in {path}: {sr}")

    audio = to_mono(audio)
    audio = pcm_to_float32(audio)

    start = int(start)
    clip = audio[start:start + CLIP_SAMPLES]
    clip = pad_or_trim(clip)

    clip = clip * np.float32(gain)
    clip = np.clip(clip, -1.0, 1.0).astype(np.float32)
    return clip


def collect_real_samples(vocabulary=DEFAULT_VOCABULARY):
    vocab = get_vocabulary(vocabulary)
    label_to_index = get_label_to_index(vocabulary)
    val_list = read_list_file(DATASET_PATH / "validation_list.txt")
    test_list = read_list_file(DATASET_PATH / "testing_list.txt")

    samples = {"training": [], "validation": [], "testing": []}

    for word in vocab["target_words"]:
        word_dir = DATASET_PATH / word
        for wav_path in word_dir.glob("*.wav"):
            rel = str(wav_path.relative_to(DATASET_PATH))
            split = get_split(rel, val_list, test_list)
            samples[split].append(
                (REAL_SAMPLE, str(wav_path), 0, 1.0, label_to_index[word])
            )

    for word in vocab["unknown_words"]:
        word_dir = DATASET_PATH / word
        for wav_path in word_dir.glob("*.wav"):
            rel = str(wav_path.relative_to(DATASET_PATH))
            split = get_split(rel, val_list, test_list)
            samples[split].append(
                (REAL_SAMPLE, str(wav_path), 0, 1.0, label_to_index[UNKNOWN_LABEL])
            )

    return samples


def generate_silence_manifest(seed=SEED, vocabulary=DEFAULT_VOCABULARY):
    label_to_index = get_label_to_index(vocabulary)
    rng = random.Random(seed)
    noise_dir = DATASET_PATH / "_background_noise_"
    noise_files = list(noise_dir.glob("*.wav"))

    if not noise_files:
        raise FileNotFoundError(f"No background noise wav files found in {noise_dir}")

    noise_meta = []
    for wav_path in noise_files:
        sr, audio = wavfile.read(wav_path)
        if sr != SAMPLE_RATE:
            raise ValueError(f"Unexpected sample rate in {wav_path}: {sr}")
        audio = to_mono(audio)
        noise_meta.append((str(wav_path), len(audio)))

    split_counts = {
        "training": SILENCE_TRAIN_SAMPLES,
        "validation": SILENCE_EVAL_SAMPLES,
        "testing": SILENCE_EVAL_SAMPLES,
    }

    samples = {"training": [], "validation": [], "testing": []}

    for split, count in split_counts.items():
        split_items = []
        for _ in range(count):
            wav_path, num_samples = rng.choice(noise_meta)
            max_start = max(0, num_samples - CLIP_SAMPLES)
            start = rng.randint(0, max_start) if max_start > 0 else 0
            gain = rng.uniform(0.0, SILENCE_GAIN_MAX)

            split_items.append(
                (SILENCE_SAMPLE, wav_path, start, gain, label_to_index[SILENCE_LABEL])
            )
        samples[split] = split_items

    return samples


def build_split_manifests(seed=SEED, vocabulary=DEFAULT_VOCABULARY):
    real_samples = collect_real_samples(vocabulary=vocabulary)
    silence_samples = generate_silence_manifest(seed=seed, vocabulary=vocabulary)

    manifests = {}
    for split in ["training", "validation", "testing"]:
        manifests[split] = real_samples[split] + silence_samples[split]
    return manifests


def describe_split_sizes(seed=SEED, vocabulary=DEFAULT_VOCABULARY):
    manifests = build_split_manifests(seed=seed, vocabulary=vocabulary)
    return {split: len(items) for split, items in manifests.items()}


def _load_sample_np(kind, path, start, gain, label):
    if isinstance(path, bytes):
        path = path.decode("utf-8")

    kind = int(kind)
    label = np.int32(label)

    if kind == REAL_SAMPLE:
        audio = load_wav(path)
    else:
        audio = load_silence_clip(path, start, gain)

    return audio.astype(np.float32), label


def _tf_load_sample(kind, path, start, gain, label):
    audio, out_label = tf.numpy_function(
        _load_sample_np,
        [kind, path, start, gain, label],
        [tf.float32, tf.int32],
    )
    audio.set_shape([CLIP_SAMPLES])
    out_label.set_shape([])
    return audio, out_label


def make_waveform_dataset(
    split,
    batch_size=BATCH_SIZE,
    shuffle=False,
    seed=SEED,
    shuffle_buffer=4096,
    vocabulary=DEFAULT_VOCABULARY,
):
    manifests = build_split_manifests(seed=seed, vocabulary=vocabulary)
    records = manifests[split]

    kinds = np.array([r[0] for r in records], dtype=np.int32)
    paths = np.array([r[1] for r in records], dtype=np.string_)
    starts = np.array([r[2] for r in records], dtype=np.int32)
    gains = np.array([r[3] for r in records], dtype=np.float32)
    labels = np.array([r[4] for r in records], dtype=np.int32)

    ds = tf.data.Dataset.from_tensor_slices((kinds, paths, starts, gains, labels))

    if shuffle:
        ds = ds.shuffle(
            buffer_size=min(len(records), shuffle_buffer),
            seed=seed,
            reshuffle_each_iteration=True,
        )

    ds = ds.map(_tf_load_sample, num_parallel_calls=tf.data.AUTOTUNE)
    ds = ds.batch(batch_size)
    ds = ds.prefetch(tf.data.AUTOTUNE)
    return ds


def load_split_to_numpy(split, limit=None, seed=SEED, vocabulary=DEFAULT_VOCABULARY):
    manifests = build_split_manifests(seed=seed, vocabulary=vocabulary)[split]
    if limit is not None:
        manifests = manifests[:limit]

    x_list = []
    y_list = []

    for kind, path, start, gain, label in manifests:
        if kind == REAL_SAMPLE:
            clip = load_wav(path)
        else:
            clip = load_silence_clip(path, start, gain)

        x_list.append(clip)
        y_list.append(label)

    x = np.stack(x_list).astype(np.float32)
    y = np.array(y_list, dtype=np.int32)
    return x, y


def _shift_one_waveform(waveform, shift):
    shift = tf.cast(shift, tf.int32)

    def shift_right():
        pad = tf.zeros([shift], dtype=waveform.dtype)
        return tf.concat([pad, waveform[:-shift]], axis=0)

    def shift_left():
        s = -shift
        pad = tf.zeros([s], dtype=waveform.dtype)
        return tf.concat([waveform[s:], pad], axis=0)

    return tf.case(
        [
            (tf.greater(shift, 0), shift_right),
            (tf.less(shift, 0), shift_left),
        ],
        default=lambda: waveform,
        exclusive=True,
    )


def augment_waveform_batch(waveforms):
    batch_size = tf.shape(waveforms)[0]

    shifts = tf.random.uniform(
        [batch_size],
        minval=-TIME_SHIFT_SAMPLES,
        maxval=TIME_SHIFT_SAMPLES + 1,
        dtype=tf.int32,
    )

    waveforms = tf.map_fn(
        lambda x: _shift_one_waveform(x[0], x[1]),
        (waveforms, shifts),
        fn_output_signature=tf.float32,
    )

    gains = tf.random.uniform(
        [batch_size, 1],
        minval=GAIN_MIN,
        maxval=GAIN_MAX,
        dtype=tf.float32,
    )
    waveforms = waveforms * gains

    noise = tf.random.normal(
        tf.shape(waveforms),
        mean=0.0,
        stddev=NOISE_STDDEV,
        dtype=tf.float32,
    )
    waveforms = waveforms + noise

    waveforms = tf.clip_by_value(waveforms, -1.0, 1.0)
    return waveforms



def build_numpy_datasets(seed=SEED, vocabulary=DEFAULT_VOCABULARY):
    """Compatibility helper for notebook-style full in-memory workflows."""
    train = load_split_to_numpy("training", seed=seed, vocabulary=vocabulary)
    val = load_split_to_numpy("validation", seed=seed, vocabulary=vocabulary)
    test = load_split_to_numpy("testing", seed=seed, vocabulary=vocabulary)
    return train, val, test
