from pathlib import Path

PROJECT_ROOT = Path(__file__).resolve().parents[1]
DATASET_PATH = PROJECT_ROOT / "data" / "raw"

# Google Speech Commands v2: 10 target keywords + unknown + silence.
TARGET_WORDS = ["yes", "no", "up", "down", "left", "right", "on", "off", "stop", "go"]
UNKNOWN_WORDS = ["bed", "bird", "cat", "dog", "happy", "house", "marvin", "sheila", "tree", "wow"]

SILENCE_LABEL = "silence"
UNKNOWN_LABEL = "unknown"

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
NUM_CLASSES = 12  # 10 keywords + unknown + silence
