# X-Engine Alpha 0.0.7

GPU-instanced particle field experiment for the native Win32 + Direct3D 11 renderer.

## What's new
- 14,000 animated soft particles, drawn in one instanced draw call.
- Particle positions and motion are evaluated in the vertex shader; no per-frame CPU particle-buffer upload.
- Additive blending with depth testing and depth writes disabled.
- F4 toggles the particle field for A/B performance comparisons.
- Existing 12,000 animated sphere instances, Bloom, cinematic FX and F2 benchmark clipboard export remain.

## Controls
- F1: Bloom ON/OFF
- F2: copy benchmark report
- F3: cinematic screen FX ON/OFF
- F4: particles ON/OFF

## Test method
1. Run the benchmark and wait 20 seconds.
2. Keep the same window size.
3. Press F2 with particles ON and paste the report.
4. Press F4, wait another 20 seconds, press F2 and paste the second report.

Compare GPU time, average frame time, p95 and 1% low. The two measurements should use the same scene size and conditions.

## Compatibility
The particle shaders target Shader Model 4.0 and use standard Direct3D 11 instancing/blending. This is intended to keep the experiment compatible with older D3D11-class GPUs; actual performance and driver compatibility still need testing on physical machines.

This is a benchmark experiment, not yet a production desktop wallpaper renderer.
