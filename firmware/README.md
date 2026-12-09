# RT-950 Pro Digital Firmware (Experimental)

This image is for the **Radtel RT-950 Pro**. It works with the
[main Web CPS](https://donttellmeimcute.github.io/dm32-web-cps-flasher/en/codeplug/)
and implements normal PTT transmission with persistent digital settings.

## Included modes

| Mode | RX | TX scope |
| --- | --- | --- |
| M17 | Clear Codec 2 voice | Simplex, callsign, destination and CAN |
| DMR / DMR Inv | Voice, selected slot and color code | Direct and conventional Tier II repeater, group/private |
| P25 | Clear Phase 1 C4FM / IMBE | Conventional simplex, NAC and group/private destination |
| YSF DN | System Fusion V/D Mode 2 | Simplex AMBE+2, callsign and DG-ID |
| YSF VW | System Fusion full-rate voice | Simplex IMBE, callsign and DG-ID |
| D-STAR | DV voice | Simplex CQCQCQ / DIRECT |

Digital RX/TX uses the active VFO on 136–174 or 400–480 MHz. Normal digital
PTT uses the radio's factory **Low** power calibration and retains its
calibrated TX windows, crystal trim, battery checks, register readback and
PA watchdog. Physical deviation, power, encoder timing and interoperability
with other radios still require bench verification. Software tests do not
establish over-the-air performance.

P25 Phase 2, trunking, encryption, WIRES-X and D-STAR repeater routing are
not implemented here. DMR RX is monitor-oriented: it selects color code and
slot but does not filter by talkgroup address. The other modes' TX is
simplex; DMR supports separate RX/TX frequencies in the same band.

## Configure with the main CPS

1. Install this image with **Select Digital Firmware (Experimental)**,
   then restart the radio normally.
2. Leave **VFO & CH → Digital UART** off. Connect the programming cable
   and choose the cable connection in the main Web CPS.
3. Read the radio first. The editor recognizes the native RT-950 protocol
   and exposes its supported channel, contact, zone and VFO settings.
4. Set your callsign and/or numeric source ID, then configure channels and
   TX destinations. Select **YSF DN** or **YSF VW** as needed. Check the
   transmit permission and use calibrated Low power for digital channels.
5. Set the initial channel for VFO A/B/C if desired, write the codeplug and
   wait for readback verification. On the radio, **VFO & CH → Memory mode**
   switches between VFO and channels; the encoder and `#` / `*` select
   channels. The **Zone** menu selects a channel group.

The native codeplug holds 990 channels, 990 contacts, three VFOs and ten
zones with up to 80 channel entries each. Configuration is stored in two
reserved MCU flash banks. A CRC-checked, fully validated upload becomes
active only at commit; a failed or interrupted upload keeps the previous
valid bank. Factory SPI calibration and fonts are outside this protocol.
The first native read starts with empty memory channels and default VFO
records; it does not import stock CPS channel data. Save a `.bin` backup in
the editor before replacing a configuration or changing firmware.

The factory Radtel desktop CPS and DM-32 raw binary codeplugs use different
formats. This compatibility is with the updated main Web CPS and this
RT-950 firmware. Digital UART remains an optional diagnostic interface;
normal use does not require typing UART configuration commands.

## Verification

The corresponding source includes host tests for the native codeplug,
framed transfers, CRC/range validation, contacts, local edits and rollback
after simulated power loss. Cortex-M4 emulation executes the actual codecs,
PTT, microphone capture, DMA output and receive decoding. It also exercises
native codeplug startup, every digital PTT mode, RX-only permissions,
calibration refusal, DG-ID/NAC filtering and the CPS/TX interlock. Separate
VW/P25 tests cover very short PTT releases, terminators and DMA faults.
Physical flashing and RF operation on this hardware remain unverified.

SHA-256 for `rt950-pro-digital-experimental.btf`

```text
cb833d875e9cdcd4a3c5746e1739f8eb549f7a65db1c475298f515dad82a11a9
```

## Corresponding source

The firmware is distributed under GPL-3.0. Check out
[Hertzz58/Radtel-RT950-Pro-Firmware at 6c4d419](https://github.com/Hertzz58/Radtel-RT950-Pro-Firmware/tree/6c4d419b71eba8e227d9c0de322a51bbb1b755fc)
and apply [rt950-digital-source.patch](rt950-digital-source.patch).
The resulting `docs/digital-voice.md` gives the exact dependency revisions;
`docs/rt950-web-cps.md` documents the native codeplug and transport ABI.
The supplied image was built with xPack Arm GNU Toolchain 14.2.1-1.1.

```sh
make digital-firmware
make test-rt950-cps test-dmr-waveform
python tools/test_digital_voice.py build/digital-firmware/rt950-custom.elf
python tools/test_wide_voice_tx.py build/digital-firmware/rt950-custom.elf
make btf BUILD_DIR=build/digital-firmware DV_APP=1 DV_SPEAKER=1 DV_DMR_TX=1 DV_M17_RF=1
```

Use the build's default BTF key. Pad the resulting BTF to a multiple of
1024 bytes with byte `0xff` before comparing the hash above.

## Display compatibility fix — source update pending rebuild

The digital source patch now includes an embedded 8x8 ASCII-font fallback for
all UI text. This bypasses the factory SPI font tables, which are the suspected
source of the corrupted labels seen in the submitted RT-950 Pro video. The
LCD controller and splash path remain unchanged. This is a conservative
readability workaround; it trades the OEM large frequency typography for a
uniform 8x8 font.

**Important:** the downloadable BTF above has not yet been rebuilt with this
source change. Do not treat the existing BTF hash as containing the display
fix. A matching ARM firmware build and a physical-radio screen check are still
required before publishing a replacement image.
