import numpy as np

def quantize_rf_data(data, num_levels):
    return np.round(data * num_levels) / num_levels
