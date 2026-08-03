import argparse
from shutil import copyfile

from .config import EXP_NAME, INT8_MODEL_DIR, STM32N6_DIR, STM32U5_DIR, ensure_project_dirs


def hex_to_c_array(data, var_name):
    guard = f"{var_name.upper()}_H"

    lines = []
    lines.append(f"#ifndef {guard}")
    lines.append(f"#define {guard}")
    lines.append("")
    lines.append("#include <stdint.h>")
    lines.append("")
    lines.append(f"const unsigned int {var_name}_len = {len(data)};")
    lines.append(f"const unsigned char {var_name}[] __attribute__((aligned(16))) = {{")

    hex_vals = []
    for i, val in enumerate(data):
        s = f"0x{val:02x}"
        if i < len(data) - 1:
            s += ","
        hex_vals.append(s)

    for i in range(0, len(hex_vals), 12):
        lines.append("  " + " ".join(hex_vals[i:i+12]))

    lines.append("};")
    lines.append("")
    lines.append(f"#endif // {guard}")
    return "\n".join(lines)


def parse_args():
    parser = argparse.ArgumentParser(description="Export int8 TFLite model files for STM32 targets.")
    parser.add_argument("--exp-name", default=EXP_NAME)
    return parser.parse_args()


def main():
    args = parse_args()
    ensure_project_dirs()

    tflite_path = INT8_MODEL_DIR / f"{args.exp_name}_int8.tflite"
    with open(tflite_path, "rb") as f:
        data = f.read()

    header = hex_to_c_array(data, f"{args.exp_name}_int8")

    for target_dir in [STM32U5_DIR, STM32N6_DIR]:
        header_path = target_dir / f"{args.exp_name}_int8.h"
        model_path = target_dir / f"{args.exp_name}_int8.tflite"
        metadata_src = INT8_MODEL_DIR / f"{args.exp_name}_int8_metadata.json"
        metadata_path = target_dir / f"{args.exp_name}_int8_metadata.json"

        with open(header_path, "w") as f:
            f.write(header)

        copyfile(tflite_path, model_path)
        if metadata_src.exists():
            copyfile(metadata_src, metadata_path)

        print("Saved:", header_path)
        print("Saved:", model_path)
        if metadata_src.exists():
            print("Saved:", metadata_path)


if __name__ == "__main__":
    main()
