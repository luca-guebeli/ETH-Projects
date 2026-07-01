# Technical Documentation

This directory contains the technical record for the STM32 keyword-spotting project.

- [`01_project_overview.md`](01_project_overview.md): task definition, preprocessing, architecture, and deployment pipeline.
- [`03_deployment_results.md`](03_deployment_results.md): measured U5 CPU, N6 CPU, and N6 Neural-ART results.
- [`04_quantization_pruning_distillation.md`](04_quantization_pruning_distillation.md): compression experiments and final full-int8 decision.
- [`10_results_deep_dive.md`](10_results_deep_dive.md): model evolution and detailed comparison of accuracy, memory, and latency.
- [`11_end_to_end_demo_deep_dive.md`](11_end_to_end_demo_deep_dive.md): live U5 microphone pipeline, timing, word-list test, and hardware limitations.
- [`13_b36_accuracy_candidate.md`](13_b36_accuracy_candidate.md): final b36 model selection and trade-off analysis.

The measured quantities are intentionally separated into dataset accuracy, model-only board validation, and live end-to-end behavior. These measurements answer different questions and should not be combined into a single accuracy or latency value.
