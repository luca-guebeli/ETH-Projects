import argparse
import json
import sys
from pathlib import Path

import numpy as np

PROJECT_ROOT_FALLBACK = Path(__file__).resolve().parents[1]
if str(PROJECT_ROOT_FALLBACK) not in sys.path:
    sys.path.insert(0, str(PROJECT_ROOT_FALLBACK))

from src.config import CLASS_LABELS, PROJECT_ROOT


def load_outputs(path, output_key=None):
    data = np.load(path)
    keys = list(data.files)

    if output_key is None:
        if "c_outputs_1" in keys:
            output_key = "c_outputs_1"
        elif "m_outputs_1" in keys:
            output_key = "m_outputs_1"
        else:
            output_candidates = [key for key in keys if "output" in key.lower()]
            if not output_candidates:
                raise ValueError(f"No output tensor found in {path}. Keys: {keys}")
            output_key = output_candidates[0]

    outputs = data[output_key]
    return outputs.reshape(outputs.shape[0], -1), output_key, keys


def confusion_matrix(y_true, y_pred, num_classes):
    matrix = np.zeros((num_classes, num_classes), dtype=np.int32)
    for true, pred in zip(y_true, y_pred):
        matrix[int(true), int(pred)] += 1
    return matrix


def load_class_labels(labels_path, class_labels_json=None, num_outputs=None):
    if class_labels_json is not None:
        labels = json.loads(class_labels_json.read_text(encoding="utf-8"))
    else:
        sibling = labels_path.parent / "class_labels.json"
        if sibling.exists():
            labels = json.loads(sibling.read_text(encoding="utf-8"))
        else:
            labels = list(CLASS_LABELS)

    required = max(num_outputs or 0, len(labels))
    if required > len(labels):
        labels = labels + [f"class_{i}" for i in range(len(labels), required)]
    return labels


def main():
    parser = argparse.ArgumentParser(
        description="Evaluate STM32Cube AI network_val_io.npz outputs against labels."
    )
    parser.add_argument("--outputs", type=Path, required=True)
    parser.add_argument("--labels", type=Path, required=True)
    parser.add_argument("--class-labels-json", type=Path, default=None)
    parser.add_argument("--output-key", default=None)
    parser.add_argument(
        "--out-json",
        type=Path,
        default=PROJECT_ROOT / "results" / "metrics" / "cube_output_accuracy.json",
    )
    parser.add_argument(
        "--out-confusion-csv",
        type=Path,
        default=PROJECT_ROOT / "results" / "metrics" / "cube_output_confusion.csv",
    )
    args = parser.parse_args()

    logits, used_key, keys = load_outputs(args.outputs, args.output_key)
    labels = np.load(args.labels).astype(np.int32)
    class_labels = load_class_labels(
        args.labels,
        class_labels_json=args.class_labels_json,
        num_outputs=logits.shape[1],
    )

    if len(logits) != len(labels):
        raise ValueError(
            f"Output sample count ({len(logits)}) does not match labels ({len(labels)})."
        )

    pred = np.argmax(logits, axis=1).astype(np.int32)
    correct = int(np.sum(pred == labels))
    accuracy = correct / len(labels)
    num_classes = max(len(class_labels), int(np.max(labels)) + 1, int(np.max(pred)) + 1)
    matrix = confusion_matrix(labels, pred, num_classes)

    per_class = {}
    for class_id, name in enumerate(class_labels):
        total = int(np.sum(labels == class_id))
        class_correct = int(matrix[class_id, class_id])
        per_class[name] = {
            "correct": class_correct,
            "total": total,
            "accuracy": class_correct / total if total else None,
        }

    summary = {
        "outputs": str(args.outputs),
        "labels": str(args.labels),
        "available_keys": keys,
        "used_output_key": used_key,
        "class_labels": class_labels,
        "samples": int(len(labels)),
        "correct": correct,
        "accuracy": accuracy,
        "per_class": per_class,
    }

    args.out_json.parent.mkdir(parents=True, exist_ok=True)
    args.out_json.write_text(json.dumps(summary, indent=2) + "\n", encoding="utf-8")

    header = ",".join(["true\\pred"] + class_labels)
    rows = [header]
    for class_id, name in enumerate(class_labels):
        rows.append(",".join([name] + [str(int(v)) for v in matrix[class_id]]))
    args.out_confusion_csv.write_text("\n".join(rows) + "\n", encoding="utf-8")

    print(f"Used output key: {used_key}")
    print(f"Samples: {len(labels)}")
    print(f"Correct: {correct}")
    print(f"Accuracy: {accuracy:.6f}")
    print(f"Saved {args.out_json}")
    print(f"Saved {args.out_confusion_csv}")


if __name__ == "__main__":
    main()
