# RT-950 Pro Digital Firmware (Experimental)

This image is for the **Radtel RT-950 Pro**. It works with the
[main Web CPS](https://donttellmeimcute.github.io/dm32-web-cps-flasher/en/codeplug/)
and implements normal PTT transmission with persistent digital settings.

## Display theme

Choose **Setting → Theme → Night Shift Green** and press **OK** to save.
The menu, frequency readouts and status indicators use shades of green on black.
Choose **Original** to restore the standard colors. **Back** cancels an edit.

## Included modes

| Mode | RX | TX scope |
| --- | --- | --- |
| M17 | Clear Codec 2 voice | Simplex, callsign, destination and CAN |
| DMR / DMR Inv | Voice, selected slot and color code | Direct and conventional Tier II repeater, group/private |
| P25 | Clear Phase 1 C4FM / IMBE | Conventional simplex, NAC and group/private destination |
| YSF DN | System Fusion V/D Mode 2 | Simplex AMBE+2, callsign and DG-ID |
| YSF VW | System Fusion full-rate voice | Simplex IMBE, callsign and DG-ID |
| D-STAR | DV voice | Simplex CQCQCQ / DIRECT |
| NXDN48 / NXDN96 | Conventional clear EHR group voice, RAN and group filters | RX only |
| P25T | Control channel, Phase 1 IMBE or Phase 2 AMBE voice on the granted slot | RX only |
| DMR T3 | Tier III control channel, group grants and slotted voice | RX only |

Digital RX/TX uses the active VFO on 136–174 or 400–480 MHz. Normal digital
PTT uses the radio's factory **Low** power calibration and retains its
calibrated TX windows, crystal trim, battery checks, register readback and
PA watchdog. Physical deviation, power, encoder timing and interoperability
with other radios still require bench verification. Software tests do not
establish over-the-air performance.

Trunked transmission, registration, affiliation, encryption, WIRES-X and D-STAR
repeater routing are unavailable. Conventional DMR RX is monitor-oriented. It selects color code and
slot but does not filter by talkgroup address. The other modes' TX is
simplex; DMR supports separate RX/TX frequencies in the same band.

## Receive-only modes

Under **VFO & CH → Modulation**, use the encoder or arrows to select
**NXDN48**, **NXDN96**, **P25T** or **DMR T3**, then press **OK**.
For NXDN tune the voice frequency. For trunking tune a control channel.
The display keeps the programmed frequency and shows the monitor state,
including the granted Phase 2 slot. Trunked monitors return to control
after voice loss. These modes do not key the PA.

Use the [updated CPS](https://github.com/donttellmeimcute/dm32-web-cps-flasher/pull/42)
to store a monitor in a channel or VFO. A locally changed modulation starts
with open filters until the underlying record matches the new mode.
Older editors cannot read records with mode IDs 11–14. Back up the codeplug
before switching images. Older firmware may reject a bank containing new modes.

- RX group 0 monitors all groups. NXDN RAN 0 accepts any RAN. EFR is unsupported.
- P25T accepts an optional control NAC. The channel identifier and network
  data come from the site. A short adaptive filter mitigates delayed copies
  on the P25T discriminator path. This does not establish CQPSK simulcast reception.
- Set the Tier III control color code. The monitor learns broadcast frequency
  definitions. For a fixed plan, enter the first logical channel, its receive
  frequency in Hz and the channel spacing. Unknown grants cannot be followed.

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
   switches between VFO and channels. The front **V/M** key also switches
   modes when a channel is programmed. Use the arrows or encoder to tune. The **Zone** menu selects a channel group.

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

The ARM tests feed synthetic 24 kHz samples through the ADC DMA handlers,
exercise both NXDN rates, follow P25 FDMA and TDMA grants and a Tier III slot 2
grant, and check voice queues, return to control and PTT inhibition. They also
exercise accessory UART startup, IRQ framing, a native read and session close.
These checks do not measure on-air timing, speech quality or hardware sensitivity.

SHA-256 for `rt950-pro-digital-experimental.btf`

```text
95da2e33d6ab05260e20b7e3da3842c1c80aefebbf76c6c8fc1b659bec14b25b
```

## Corresponding source

The firmware is distributed under GPL-3.0. Check out
[Hertzz58/Radtel-RT950-Pro-Firmware at 6c4d419](https://github.com/Hertzz58/Radtel-RT950-Pro-Firmware/tree/6c4d419b71eba8e227d9c0de322a51bbb1b755fc)
and apply [rt950-digital-source.patch](rt950-digital-source.patch),
[talkaround-key-vfo-home.patch](talkaround-key-vfo-home.patch),
[battery-poll.patch](battery-poll.patch),
[night-shift-green.patch](night-shift-green.patch) and
[advanced-rx.patch](advanced-rx.patch) in that order.
The resulting `docs/digital-voice.md` gives the exact dependency revisions;
`docs/rt950-web-cps.md` documents the native codeplug and transport ABI.
The supplied image was built with Arm GNU Toolchain 14.3.Rel1.

```sh
# Run in the patched firmware tree with the three codec dependencies installed.
# Set FLASHER to the absolute path of this flasher checkout.
git clone https://github.com/RadioFoundry/RadioFoundry.git third_party/advanced-rf
git -C third_party/advanced-rf checkout f1f677586a39272b1f1d163c81666c3eb99ceee0
git -C third_party/advanced-rf apply "$FLASHER/firmware/p25-echo.patch"
mkdir -p third_party/rt950-advanced
cp "$FLASHER"/experimental/advanced-digital/*.[ch] "$FLASHER"/experimental/advanced-digital/Makefile third_party/rt950-advanced/
make -C third_party/rt950-advanced RF="$PWD/third_party/advanced-rf" test
make digital-firmware
make test-rt950-cps test-dmr-waveform
python tools/test_cps_uart.py build/digital-firmware/rt950-custom.elf
python tools/test_receiver.py build/digital-firmware/rt950-custom.elf
python tools/test_controls.py build/digital-firmware/rt950-custom.elf
python tools/test_display.py build/digital-firmware/rt950-custom.elf
python tools/test_digital_voice.py build/digital-firmware/rt950-custom.elf
python tools/test_wide_voice_tx.py build/digital-firmware/rt950-custom.elf
make btf BUILD_DIR=build/digital-firmware DV_APP=1 DV_SPEAKER=1 DV_DMR_TX=1 DV_M17_RF=1
```

The advanced RF checkout supplies one consistent set of air, FEC and P25
modules for the ARM application. The original subset remains in place for
standalone builds. The echo patch adapts the DM32 integration's sync-trained
filter to this pinned RadioFoundry revision. Host tests use Python with
`unicorn` and `pyelftools` for Cortex-M4 emulation.

Use the build's default BTF key and compare the unpadded BTF to the hash above.

## Display compatibility

The bundled image draws labels and VFO frequencies from an ASCII bitmap in
the MCU firmware. It no longer needs the factory SPI font tables. The active
frequency uses 24-pixel digits, the secondary frequency uses 16-pixel digits,
and both use a decimal point. Installing this update does not require a
factory reset or a NAND restore.

The display regression test checks the RGB565 pixel stream produced by the
compiled ARM firmware for both VFO readouts, small labels and glyphs at the
screen edge.

## Front panel and power switch

The scanner now reads the 20 front keys in their board wiring order, including
the four arrows, plus the two programmable side inputs. **OK** opens the menu,
**Back** goes up one level, **A/B/C** selects the active VFO and **V/M** switches
between VFO and programmed channels. Hold **Back** to open the saved VFO.
In **User Key**, assign **Talk Around** to a short press or hold of PF1/PF2.
On split FM and DMR channels, it selects the receive frequency for voice TX and
shows **TA**. Press the assigned key again to restore the programmed offset.
Consecutive key changes are debounced
individually. Enter six digits to tune, or confirm after the MHz digits with
**OK** to fill the remaining places with zeros.

The display updates each frequency pane when its contents change, updates
individual signal-meter segments and avoids clearing an idle menu. Production
startup skips the backlight blink test. Turning the power knob to the off
detent releases the PA11 and PB9 outputs after switch debounce.

The ARM front-panel tests exercise GPIO scanning through menu and tuning
actions, monitor LCD updates, and check both power outputs during switch bounce
and restart. Physical key response, visible flicker and power-off on this
revision still need confirmation on a radio.

## Receive audio, signal and battery

The active analog VFO selects the receiver for its band and tunes the PLL in
10 Hz steps. A received carrier lights the green LED and enables the signal
meter. The speaker opens when the receive squelch and any configured receive
tone match. A keypad beep temporarily uses the speaker and then returns it to
the receiver. On digital voice channels the indicators follow decoded frames
and clear after a call ends or frames stop arriving.

The voltage, bars and low-battery warning share a reading at the first
power tick and every 60 seconds thereafter. A low battery can take up to a
minute to detect. A failed conversion displays `--.-` and retries on the next
one-second tick. The keypad lock, automatic shutdown and warning beep timers
continue to run once per second.

The receiver regression test runs the compiled ARM firmware against simulated
carrier, tone, RSSI and battery inputs. Actual speaker output and the voltage
reading on a physical RT-950 Pro still need confirmation.
