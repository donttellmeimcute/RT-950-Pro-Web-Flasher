# RT-950 Pro Digital Firmware (Experimental)

This image is for the Radtel RT-950 Pro. It adds M17, DMR Tier II, YSF DN,
D-STAR DV and P25 Phase 1 reception to the firmware's VFO menu. Digital
audio was exercised on a Cortex-M4 emulator. RF and flashing on this
hardware are still unverified.

SHA-256 for `rt950-pro-digital-experimental.btf`

```text
c18e53f5ab7d49b37842785edff247cc1edaeb0fa15d012bd7b40bd4ac80428a
```

## Corresponding source

The firmware is distributed under GPL-3.0. Check out
[Hertzz58/Radtel-RT950-Pro-Firmware at 6c4d419](https://github.com/Hertzz58/Radtel-RT950-Pro-Firmware/tree/6c4d419b71eba8e227d9c0de322a51bbb1b755fc)
and apply [rt950-digital-source.patch](rt950-digital-source.patch).
The resulting `docs/digital-voice.md` gives the exact dependency revisions
and build steps for `make digital-firmware`. The supplied image was built
with Arm GNU Toolchain 14.2.1.

```sh
make btf BUILD_DIR=build/digital-firmware DV_APP=1 DV_SPEAKER=1 DV_DMR_TX=1 DV_M17_RF=1
```

Use the build's default BTF key. Pad the resulting BTF to a multiple of
1024 bytes with byte `0xff` before comparing the hash above.
