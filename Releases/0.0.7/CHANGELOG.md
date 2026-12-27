# X-Engine Alpha 0.0.7

- Added 14,000 animated soft particles using one GPU-instanced draw call.
- Particle movement is evaluated in the vertex shader; CPU does not rewrite particle buffers every frame.
- Added additive blending and depth-tested transparent particles without depth writes.
- F4 toggles particles for A/B testing.
- F2 report now includes particle count and enabled state.
- Updated the versioned build workflow and package name.
