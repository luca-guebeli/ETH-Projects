import argparse
import csv
from collections import defaultdict
from pathlib import Path


def as_float(value):
    if value is None or str(value).strip() == "":
        return None
    return float(value)


def as_bool(value):
    text = str(value).strip().lower()
    if text in {"1", "true", "yes", "y", "correct"}:
        return True
    if text in {"0", "false", "no", "n", "wrong", "incorrect"}:
        return False
    return None


def load_csv(path):
    if path is None or not path.exists():
        return []
    with path.open(newline="", encoding="utf-8") as f:
        return list(csv.DictReader(f))


def group_accuracy(rows, keys):
    groups = defaultdict(lambda: {"correct": 0, "total": 0})
    for row in rows:
        correct = as_bool(row.get("correct"))
        if correct is None:
            continue
        key = tuple(row.get(k, "").strip() for k in keys)
        groups[key]["total"] += 1
        groups[key]["correct"] += int(correct)
    return groups


def group_average(rows, keys, value_name):
    groups = defaultdict(list)
    for row in rows:
        value = as_float(row.get(value_name))
        if value is None:
            continue
        key = tuple(row.get(k, "").strip() for k in keys)
        groups[key].append(value)
    return groups


def accuracy_table(title, rows, keys):
    groups = group_accuracy(rows, keys)
    lines = [f"## {title}", ""]
    if not groups:
        lines.extend(["No rows with a parseable `correct` value.", ""])
        return lines

    header = list(keys) + ["correct", "total", "accuracy"]
    lines.append("| " + " | ".join(header) + " |")
    lines.append("|" + "|".join("---" for _ in header) + "|")
    for key, data in sorted(groups.items()):
        total = data["total"]
        acc = data["correct"] / total if total else 0.0
        values = list(key) + [str(data["correct"]), str(total), f"{acc * 100:.2f}%"]
        lines.append("| " + " | ".join(values) + " |")
    lines.append("")
    return lines


def latency_table(rows):
    lines = ["## Latency", ""]
    if not rows:
        lines.extend(["No latency rows found.", ""])
        return lines

    fields = [
        "preprocess_ms",
        "inference_ms",
        "postprocess_ms",
        "end_to_end_ms",
    ]
    keys = ["board", "target_mode", "model"]
    header = keys + [f"avg_{f}" for f in fields if any(as_float(r.get(f)) is not None for r in rows)]
    header.append("samples")

    lines.append("| " + " | ".join(header) + " |")
    lines.append("|" + "|".join("---" for _ in header) + "|")

    groups = defaultdict(list)
    for row in rows:
        key = tuple(row.get(k, "").strip() for k in keys)
        groups[key].append(row)

    for key, group_rows in sorted(groups.items()):
        values = list(key)
        for field in fields:
            nums = [as_float(r.get(field)) for r in group_rows]
            nums = [v for v in nums if v is not None]
            if any(as_float(r.get(field)) is not None for r in rows):
                values.append(f"{sum(nums) / len(nums):.3f}" if nums else "")
        values.append(str(len(group_rows)))
        lines.append("| " + " | ".join(values) + " |")
    lines.append("")
    return lines


def main():
    parser = argparse.ArgumentParser(
        description="Summarize real microphone accuracy and end-to-end latency CSV files."
    )
    parser.add_argument("--trials", type=Path, default=Path("results/real_mic/real_mic_trials.csv"))
    parser.add_argument(
        "--latency",
        type=Path,
        default=Path("results/real_mic/latency_measurements.csv"),
    )
    parser.add_argument("--out-md", type=Path, default=Path("results/real_mic/real_mic_summary.md"))
    args = parser.parse_args()

    trial_rows = load_csv(args.trials)
    latency_rows = load_csv(args.latency)

    lines = [
        "# Real Microphone Summary",
        "",
        f"Trials source: `{args.trials}`",
        f"Latency source: `{args.latency}`",
        "",
    ]
    lines += accuracy_table("Overall Accuracy by Board and Mode", trial_rows, ["board", "target_mode", "model"])
    lines += accuracy_table("Accuracy by Word", trial_rows, ["expected_word"])
    lines += accuracy_table(
        "Accuracy by Word and Distance",
        trial_rows,
        ["expected_word", "distance_cm", "noise_condition"],
    )
    lines += latency_table(latency_rows)

    args.out_md.parent.mkdir(parents=True, exist_ok=True)
    args.out_md.write_text("\n".join(lines), encoding="utf-8")
    print(f"Saved {args.out_md}")


if __name__ == "__main__":
    main()
