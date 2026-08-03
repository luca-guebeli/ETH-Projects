# Technical Documentation

This directory contains the technical record for the STM32 keyword-spotting project.

- [`01_project_overview.md`](01_project_overview.md): task definition, preprocessing, architecture, and deployment pipeline.
- [`03_deployment_results.md`](03_deployment_results.md): model selection, accuracy, memory, latency, and U5/N6 deployment comparisons.
- [`04_quantization_pruning_distillation.md`](04_quantization_pruning_distillation.md): compression experiments and the final full-int8 decision.
- [`11_end_to_end_demo_deep_dive.md`](11_end_to_end_demo_deep_dive.md): live U5 microphone pipeline, timing, word-list test, and hardware limitations.

Dataset accuracy, model-only target validation, and live end-to-end behavior are reported separately because they measure different parts of the system.