import argparse
import json
import numpy as np
import tensorflow as tf

from .config import EXP_NAME, FLOAT_MODEL_DIR, INT8_MODEL_DIR, PROCESSED_DATA_DIR


def parse_args():
    parser = argparse.ArgumentParser(description="Quantize a trained KWS model to full int8 TFLite.")
    parser.add_argument("--exp-name", default=EXP_NAME)
    return parser.parse_args()


def main():
    args = parse_args()
    model = tf.keras.models.load_model(FLOAT_MODEL_DIR / f"{args.exp_name}.h5")
    rep_path = PROCESSED_DATA_DIR / "representative_mfcc.npy"
    x_rep = np.load(rep_path) if rep_path.exists() else np.load(PROCESSED_DATA_DIR / "x_test_mfcc.npy")

    def representative_dataset():
        for i in range(min(300, len(x_rep))):
            yield [x_rep[i:i+1].astype(np.float32)]

    converter = tf.lite.TFLiteConverter.from_keras_model(model)
    converter.optimizations = [tf.lite.Optimize.DEFAULT]
    converter.representative_dataset = representative_dataset
    converter.target_spec.supported_ops = [tf.lite.OpsSet.TFLITE_BUILTINS_INT8]
    converter.inference_input_type = tf.int8
    converter.inference_output_type = tf.int8

    tflite_model = converter.convert()

    out_path = INT8_MODEL_DIR / f"{args.exp_name}_int8.tflite"
    out_path.parent.mkdir(parents=True, exist_ok=True)
    with open(out_path, "wb") as f:
        f.write(tflite_model)
    print("Saved:", out_path, "bytes:", len(tflite_model))

    interpreter = tf.lite.Interpreter(model_content=tflite_model)
    interpreter.allocate_tensors()
    input_details = interpreter.get_input_details()[0]
    output_details = interpreter.get_output_details()[0]
    in_scale, in_zero = input_details["quantization"]
    out_scale, out_zero = output_details["quantization"]

    metadata = {
        "exp_name": args.exp_name,
        "tflite_path": str(out_path),
        "size_bytes": len(tflite_model),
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
    labels_path = PROCESSED_DATA_DIR / "class_labels.json"
    if labels_path.exists():
        metadata["class_labels"] = json.loads(labels_path.read_text(encoding="utf-8"))
        metadata["num_classes"] = len(metadata["class_labels"])
    metadata_path = INT8_MODEL_DIR / f"{args.exp_name}_int8_metadata.json"
    metadata_path.write_text(json.dumps(metadata, indent=2) + "\n", encoding="utf-8")
    print("Saved:", metadata_path)

if __name__ == "__main__":
    main()
