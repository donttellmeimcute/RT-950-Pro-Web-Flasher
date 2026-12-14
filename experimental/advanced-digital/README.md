# RT-950 Pro advanced digital voice

The [experimental image and build guide](../../firmware/README.md) use this
directory with the pinned RadioFoundry source. The original portable bridge
remains independent of RF control. The radio task owns all retunes, clears
old voice and DMA state and waits for the new carrier to settle before
acknowledging it. A grant outside the supported bands is rejected.

| Monitor | Receive path | Remaining bench tests |
| --- | --- | --- |
| NXDN48 / 96 | Adaptive-level EHR decoding, RAN and group selection | Tap level, polarity, sensitivity and speech |
| P25T | Control, FDMA IMBE and two-slot TDMA AMBE, network seed from control | Site interoperability, acquisition and retune timing |
| DMR T3 | CACH/SLC, BPTC, CSBK/MBC, learned or fixed plans, slot and color checks | Real site channel definitions and voice continuity |

The P25T discriminator equalizer is tested with a synthetic delayed copy.
Coherent CQPSK simulcast performance remains unverified. The default open calls force listening.
Explicit join calls require a pinned site and channel permissions. The board
queues sealed control blocks for the radio task and gates group TX on a live
request and matching grant. The first DAC half carries one Tier III control
burst while the second holds the session. Granted Tier III voice reuses the
full ring and returns to control after the release bursts. NXDN uses the same
[OP25 half-rate encoder](../../firmware/CREDITS.md) as DMR. P25T transmits
clear Phase 1 group voice only. See the firmware guide for CPS inputs.

## Host checks

From this directory, set `FLASHER` to the absolute flasher checkout path.

```sh
git clone https://github.com/RadioFoundry/RadioFoundry.git third_party/radiofoundry
git -C third_party/radiofoundry checkout f1f677586a39272b1f1d163c81666c3eb99ceee0
git -C third_party/radiofoundry apply "$FLASHER/firmware/p25-echo.patch"
make test
```

The host test checks NXDN waveform loopback and group rejection, P25
retune ownership and passive Tier III action guards. It also builds
`test_vectors`, used by the ARM DMA regression test in the firmware guide.
The test generator reuses the pinned RadioFoundry Phase 2 host fixtures.
All tests are synthetic. A physical RT-950 Pro and a known signal are
needed to assess actual reception.

License: GPL-3.0-or-later for the bridge. RadioFoundry protocol, air-interface
and test sources remain MIT, copyright the RadioFoundry Authors.
