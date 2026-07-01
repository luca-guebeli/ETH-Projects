from pathlib import Path

PROJECT_ROOT = Path(__file__).resolve().parents[1]
DATASET_PATH = PROJECT_ROOT / "data" / "raw"

EXP_NAME = "kws_u5_baseline"
FLOAT_MODEL_DIR = PROJECT_ROOT / "models" / "float"
INT8_MODEL_DIR = PROJECT_ROOT / "models" / "int8"
PROCESSED_DATA_DIR = PROJECT_ROOT / "data" / "processed"
RESULTS_DIR = PROJECT_ROOT / "results"
MCU_DIR = PROJECT_ROOT / "mcu"
STM32U5_DIR = MCU_DIR / "stm32u5"
STM32N6_DIR = MCU_DIR / "stm32n6"

# Google Speech Commands v2 vocabularies.
COMMAND_WORDS_10 = ["yes", "no", "up", "down", "left", "right", "on", "off", "stop", "go"]
SPEECH_COMMANDS_V2_WORDS = COMMAND_WORDS_10 + [
    "zero",
    "one",
    "two",
    "three",
    "four",
    "five",
    "six",
    "seven",
    "eight",
    "nine",
    "bed",
    "bird",
    "cat",
    "dog",
    "happy",
    "house",
    "marvin",
    "sheila",
    "tree",
    "wow",
    "backward",
    "forward",
    "follow",
    "learn",
    "visual",
]

SILENCE_LABEL = "silence"
UNKNOWN_LABEL = "unknown"

VOCABULARIES = {
    "commands10": {
        "target_words": COMMAND_WORDS_10,
        "unknown_words": [
            "bed",
            "bird",
            "cat",
            "dog",
            "happy",
            "house",
            "marvin",
            "sheila",
            "tree",
            "wow",
        ],
        "include_unknown": True,
        "include_silence": True,
    },
    "sc35": {
        "target_words": SPEECH_COMMANDS_V2_WORDS,
        "unknown_words": [],
        "include_unknown": False,
        "include_silence": True,
    },
}

DEFAULT_VOCABULARY = "commands10"


def get_vocabulary(name=DEFAULT_VOCABULARY):
    if name not in VOCABULARIES:
        raise ValueError(f"Unknown vocabulary '{name}'. Choices: {sorted(VOCABULARIES)}")
    return VOCABULARIES[name]


def get_class_labels(name=DEFAULT_VOCABULARY):
    vocabulary = get_vocabulary(name)
    labels = list(vocabulary["target_words"])
    if vocabulary["include_unknown"]:
        labels.append(UNKNOWN_LABEL)
    if vocabulary["include_silence"]:
        labels.append(SILENCE_LABEL)
    return labels


def get_label_to_index(name=DEFAULT_VOCABULARY):
    return {label: i for i, label in enumerate(get_class_labels(name))}


TARGET_WORDS = get_vocabulary(DEFAULT_VOCABULARY)["target_words"]
UNKNOWN_WORDS = get_vocabulary(DEFAULT_VOCABULARY)["unknown_words"]
CLASS_LABELS = get_class_labels(DEFAULT_VOCABULARY)

SAMPLE_RATE = 16000
CLIP_DURATION_MS = 1000
CLIP_SAMPLES = SAMPLE_RATE * CLIP_DURATION_MS // 1000

FRAME_LENGTH = 640      # 40 ms at 16 kHz
FRAME_STEP = 320        # 20 ms at 16 kHz
FFT_LENGTH = 1024
NUM_MEL_BINS = 40
NUM_MFCC = 10

BATCH_SIZE = 64
EPOCHS = 30
NUM_CLASSES = len(CLASS_LABELS)

SEED = 42

# Quantization parameters parsed from the current int8 TFLite baseline.
TFLITE_INPUT_SCALE = 0.07176598
TFLITE_INPUT_ZERO_POINT = 68
TFLITE_OUTPUT_SCALE = 0.17634888
TFLITE_OUTPUT_ZERO_POINT = 69

# Dataset balancing / augmentation defaults used by the current baseline scripts.
SILENCE_TRAIN_SAMPLES = 3000
SILENCE_EVAL_SAMPLES = 300
SILENCE_GAIN_MAX = 0.2
TIME_SHIFT_SAMPLES = SAMPLE_RATE // 10
GAIN_MIN = 0.8
GAIN_MAX = 1.2
NOISE_STDDEV = 0.003


def ensure_project_dirs():
    for path in [
        FLOAT_MODEL_DIR,
        INT8_MODEL_DIR,
        PROCESSED_DATA_DIR,
        RESULTS_DIR / "metrics",
        RESULTS_DIR / "logs",
        MCU_DIR,
        STM32U5_DIR,
        STM32N6_DIR,
    ]:
        path.mkdir(parents=True, exist_ok=True)
