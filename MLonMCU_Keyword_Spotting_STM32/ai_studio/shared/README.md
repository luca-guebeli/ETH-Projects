# Shared validation outputs

STM32Cube.AI Studio packages model inputs and target outputs in `network_val_io.npz`. The CPU outputs below were byte-identical across the U5 and N6 runs, so each archive is stored once.

| Archive | Represented runs | Samples | SHA-256 |
|---|---|---:|---|
| `final_b36_cpu_network_val_io.npz` | `u5_run15_cpu`, `n6_run23_cpu` | 1,800 | `2E5F284E7771D1745377980261E3B7B21E694078103D179807FDBD82F8684406` |
| `baseline_cpu_network_val_io.npz` | `baseline_u5_run3_cpu`, `baseline_n6_run1_cpu` | 12 | `B15A49F94BBBFF0E6E4A5C138BA7609F0E5FA92206E9615713BE746200E9E358` |

Neural-ART outputs are not bit-identical to CPU outputs and remain in their corresponding run directories.