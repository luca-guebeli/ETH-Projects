# Dataset and generated features

The dataset and generated feature caches are intentionally excluded from the repository.

Download Google Speech Commands v0.02 and extract it under `data/raw/` so that the local layout starts as follows:

```text
data/
|-- raw/
|   |-- _background_noise_/
|   |-- backward/
|   |-- bed/
|   |-- ...
|   |-- yes/
|   |-- validation_list.txt
|   `-- testing_list.txt
`-- processed/
```

The training pipeline creates `data/processed/` and its feature cache automatically. Both directories remain ignored because the raw dataset is several gigabytes and the processed arrays can be regenerated from the public dataset.

Dataset reference: [Google Speech Commands](https://www.tensorflow.org/datasets/catalog/speech_commands)