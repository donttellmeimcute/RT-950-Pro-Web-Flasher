# RT-950 Pro Web Flasher

A browser-only firmware flasher for the Radtel RT-950 Pro handheld transceiver. It reproduces the framed bootloader protocol observed in `serial-communication-log.txt` to write `.btf` firmware images through Web Serial.

The original flasher is by [nicsure](https://github.com/nicsure/RT-950-Pro-Web-Flasher).
This fork adds a selectable [experimental digital firmware](firmware/README.md)
based on [Hertzz58's RT-950 Pro firmware](https://github.com/Hertzz58/Radtel-RT950-Pro-Firmware).

The experimental image supports the [main Web CPS editor](https://donttellmeimcute.github.io/dm32-web-cps-flasher/en/codeplug/)
through its native RT-950 configuration protocol. It implements digital PTT
transmission for M17, DMR, P25 Phase 1, YSF DN, YSF VW and D-STAR, using
calibrated Low power. It adds clear NXDN48/96 group RX/TX and opt-in registration
and group TX on authorized P25 Phase 1 and aligned DMR Tier III systems. P25
Phase 2 reception follows the granted slot. New channels default to RX only.
The speech encoders come from [OP25](firmware/CREDITS.md), including the work
of Max H. Parke (KA1RBI) and Pavel Yazev. See the [firmware guide](firmware/README.md) for the
mode limits, setup and software test evidence. Physical radio operation is
still experimental and has not been verified on an RT-950 Pro.

## Host Locally
1. Serve this directory from **localhost or HTTPS** (Web Serial requires a secure context), for example: `python3 -m http.server 8000`.
2. Open the local site in a current Chromium-based browser (Chrome or Edge). for example: `https://localhost:8000/`

## Or Run via the Web Directly
Open [this fork's flasher](https://donttellmeimcute.github.io/RT-950-Pro-Web-Flasher/)
and choose **Select Digital Firmware (Experimental)**. The
[original flasher](https://nicsure.github.io/RT-950-Pro-Web-Flasher/) is also available.
   
---

# NAND Backup and Restore

### Making a backup.

1. Use the above instructions to flash the backup and restore firmware [rt950pro_flash_backup_restore.btf](https://www.patreon.com/nicsure/posts/radtel-rt-950-160721095?collection=1816951) file.  
2. Once flashed click here https://nicsure.github.io/RT-950-Pro-Web-Flasher/nand-backup.html to open the Storage Backup web application (or you can host it yourself using the same method as described above).
3. Turn on the radio if not already on. The display should show "Backup & Restore"
4. Select your BAUD rate, you may need to experiment to find the most stable speed, faster is better.
5. Click "Download 4 MiB backup" and wait for the process to complete.
6. Save the file and keep it safe.

### Restoring a backup

1. Use the above instructions to flash the backup and restore firmware [rt950pro_flash_backup_restore.btf](https://www.patreon.com/nicsure/posts/radtel-rt-950-160721095?collection=1816951) file.
3. Once flashed click here https://nicsure.github.io/RT-950-Pro-Web-Flasher/nand-backup.html to open the Storage Backup web application
4. Turn on the radio if not already on. The display should show "Backup & Restore"
5. Select your BAUD rate
6. Click "Choose file" and browse to your backup image file.
7. Click "Restore selected backup" and wait for the process to complete.
8. Turn off the radio.
9. Follow the above instruction to flash the original factory firmware back onto the radio.


---

> **Warning:** Flashing firmware can render a radio unusable if the wrong image is selected or power is interrupted. Confirm that the firmware is intended for your exact device before proceeding.
