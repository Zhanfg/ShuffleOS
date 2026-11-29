# Audio hardware evidence

S5L8702 iPod Classic has a demonstrated programmable SM1 DSP: https://chikuma.ringum.net/architecture/sm1/. This does not establish the same IP or register map for S5L8443. Do not reuse Classic MMIO addresses on Shuffle. No DSP driver enabled.

Compare verified original firmware families 134/135/136, using bounded MSE record ranges for mp3d/aacl/acel/alac/audi. Report SHA-256, Shannon entropy, window extremes, padding counts and known marker counts only; no firmware bytes. Identical hashes indicate shared bytes, not a particular instruction set. High entropy can be compression/encryption; low entropy can be padding/data/code. Section names alone do not establish DSP execution. Next evidence gates: recover legitimate executable format, identify ISA with corroborating evidence, establish actual register map from target research, and validate a reversible on-device test. No device writes in this workflow.
