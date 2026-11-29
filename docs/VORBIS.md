# Fixed-point Vorbis

The Xiph Tremor decoder is pinned to 820fb3237ea81af44c9cc468c8b4e20128e3e5ad, libogg to e1774cd77f471443541596e09078e78fdc342e4f (upstream BSD licenses). Sources are fetched and built on GitHub Actions. The wrapper uses the shared random-access byte reader and PCM pull interface, no FFmpeg dependency for decoding. One logical stream, mono/stereo, PCM16, little-endian target, 32-bit file size up to INT32_MAX. Chained streams and I/O failures are rejected.

Tremor internally allocates working memory: this candidate is not bounded-heap or freestanding qualified yet. ARM Linux user-mode verification only. No hardware output claims. No automatic FAT32 session integration yet.
