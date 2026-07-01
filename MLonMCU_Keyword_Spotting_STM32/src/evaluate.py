import argparse
import numpy as np
import tensorflow as tf

from .config import EXP_NAME, INT8_MODEL_DIR, PROCESSED_DATA_DIR

def evaluate_tflite_model(tflite_path, x_test, y_test):
    interpreter = tf.lite.Interpreter(model_path=str(tflite_path))
    interpreter.allocate_tensors()

    input_details = interpreter.get_input_details()[0]
    output_details = interpreter.get_output_details()[0]
    in_scale, in_zero = input_details["quantization"]
    if not in_scale:
        raise ValueError("Expected a quantized int8 input tensor, but input scale is zero/empty.")

    correct = 0
    for i in range(len(x_test)):
        x = x_test[i:i+1].astype(np.float32)
        x_q = np.round(x / in_scale + in_zero)
        x_q = np.clip(x_q, -128, 127).astype(np.int8)

        interpreter.set_tensor(input_details["index"], x_q)
        interpreter.invoke()

        y_pred = interpreter.get_tensor(output_details["index"])
        pred = np.argmax(y_pred, axis=1)[0]
        correct += int(pred == y_test[i])

    return correct / len(y_test)

def parse_args():
    parser = argparse.ArgumentParser(description="Evaluate an int8 TFLite KWS model.")
    parser.add_argument("--exp-name", default=EXP_NAME)
    return parser.parse_args()


def main():
    args = parse_args()
    x_test = np.load(PROCESSED_DATA_DIR / "x_test_mfcc.npy")
    y_test = np.load(PROCESSED_DATA_DIR / "y_test.npy")

    acc = evaluate_tflite_model(
        INT8_MODEL_DIR / f"{args.exp_name}_int8.tflite",
        x_test, y_test
    )
    print("TFLite int8 accuracy:", acc)

if __name__ == "__main__":
    main()
