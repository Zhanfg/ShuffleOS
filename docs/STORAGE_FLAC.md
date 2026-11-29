# FLAC and storage prototype

Native FLAC uses dr_flac pinned at dfbebc36e7a17a0f9511798c1bd77d96f0e74413 (choose MIT-0 alternative; upstream license retained). No stdio, Ogg or SIMD in codec. The caller supplies a bounded aligned allocation arena; insufficient RAM fails open rather than allocating from the heap. Output PCM16; 24-bit sources are converted to 16-bit, not bit-perfect at original depth. CRC remains enabled; no claim of complete file integrity validation. Actual device RAM and speed are unknown.

FAT32 is read-only: 512-byte sectors, explicit volume start, root 8.3 short filenames only, no LFN or directory recursion yet. Does not access real NAND, modify the FAT, mount a USB volume or implement an index. Malformed chains are bounded. CI builds a real FAT32 image with mkfs/mtools and compares the extracted file byte-for-byte.

ARM Linux user-mode QEMU is used for MP3/FLAC fixture tests, not hardware simulation or an iPod boot. Existing bare-metal WAV QEMU tests remain. No flashable image.
