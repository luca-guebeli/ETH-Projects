import numpy as np
import tensorflow as tf

from .config import PROJECT_ROOT

def main():
    model = tf.keras.models.load_model(PROJECT_ROOT / "models" / "float" / "kws_u5_baseline.h5")
    rep_path = PROJECT_ROOT / "data" / "processed" / "representative_mfcc.npy"
    x_rep = np.load(rep_path) if rep_path.exists() else np.load(PROJECT_ROOT / "data" / "processed" / "x_test_mfcc.npy")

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

    out_path = PROJECT_ROOT / "models" / "int8" / "kws_u5_baseline_int8.tflite"
    out_path.parent.mkdir(parents=True, exist_ok=True)
    with open(out_path, "wb") as f:
        f.write(tflite_model)
    print("Saved:", out_path, "bytes:", len(tflite_model))

if __name__ == "__main__":
    main()
