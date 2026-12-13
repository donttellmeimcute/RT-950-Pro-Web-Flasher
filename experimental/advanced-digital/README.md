# RT-950 Pro advanced digital modes — experimental bring-up

This directory is **not** linked into the distributed BTF image or Web CPS.
The existing firmware remains unchanged. It is a staged protocol/baseband port
for the RT-950 Pro's 24 kHz discriminator and DAC interface, not an RF validation.

| Mode | Staged source | Remaining integration |
| --- | --- | --- |
| NXDN48/96 conventional EHR | soft RX, RAN/group/unit filtering; TX call framing and shaped PCM | board RX/DAC, calibrated PA timing, vocoder queue, mode and native CPS fields |
| P25 Phase 1 trunk | passive control decoder and grant follower; IMBE voice callback | board retune, queue and UI |
| P25 Phase 2 trunk | slot-aware passive voice receiver with seed from the follower | board retune, queue, capture and Phase 2 qualification |
| DMR Tier III | passive grant/state controller over decoded control events | CACH/SLC and CSBK/MBC extraction, board retune, payload voice path |
| P25 CQPSK simulcast | not implemented | characterize the discriminator vs. coherent complex-I/Q or equivalent equalized reception |

P25 Phase 1 conventional already exists in the production firmware. Trunked
registration, affiliation and TX, Phase 2 TX, and DMR Tier III access are **not**
implemented by this port. All trunking is strictly receive-only. No hardware
keying functions are reachable. NXDN TX produces only PCM for a calibrated
baseband tap and does not assert PTT. Only clear EHR voice is handled; EFR is
not claimed. Keep all current calibration protections and settings ABI.

## Host qualification

Use the exact RadioFoundry revision
`f1f677586a39272b1f1d163c81666c3eb99ceee0` (MIT, RadioFoundry Authors).
Do not replace the pinned revision used by the production image: this is a
separate test dependency. From this directory:

```sh
git clone https://github.com/RadioFoundry/RadioFoundry.git third_party/radiofoundry
git -C third_party/radiofoundry checkout f1f677586a39272b1f1d163c81666c3eb99ceee0
make test
```

The test exercises NXDN 48/96 synthesized waveform loopback, group rejection,
the initial P25 retune handoff and passive Tier III action guards. It does
not establish on-air interoperability or P25 Phase 2/DMR Tier III reception.
The P25 follower and Tier III controller must be given monotonic time and
actual settled-retune acknowledgements from the radio task. The owner must
not call stop/open recursively from an audio callback.

The board integration must use the measured baseband response, not the test's
nominal 1000 counts/kHz. A stable frequency change must flush old DMA samples,
voice queues and framer state. Phase 2 calls must use the assigned TDMA slot
and actual system WACN/System ID/NAC. A Phase 1 discriminator decoder must not
be advertised as CQPSK simulcast support; a separate measured RF path or
validated equalization is required.

License: GPL-3.0-or-later for the bridge; RadioFoundry portable protocol and
air-interface code remains MIT with its original attribution.
