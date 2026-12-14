# RT-950 Pro digital firmware credits

The RT-950 Pro build integrates existing free software. Thank you to the
authors, maintainers and contributors below. The [build instructions](README.md#corresponding-source)
identify the firmware patches and how to reproduce the image.

## Voice encoding and decoding

- [OP25, boatbod and contributors](https://github.com/boatbod/op25/tree/a43e6cd8d78be991553a5db263f9280688679fb2).
  The [AMBE half-rate encoder](https://github.com/boatbod/op25/blob/a43e6cd8d78be991553a5db263f9280688679fb2/op25/gr-op25_repeater/lib/ambe_encoder.cc)
  is copyright 2016 **Max H. Parke, KA1RBI**, [GPL-3.0-or-later](GPL-3.0.txt).
  DMR Tier III and NXDN48/96 use this encoder through the existing RT-950
  microphone and EHR packing code. The [Project 25 fixed-point IMBE implementation](https://github.com/boatbod/op25/tree/a43e6cd8d78be991553a5db263f9280688679fb2/op25/gr-op25_repeater/lib/imbe_vocoder)
  is copyright 2009 **Pavel Yazev**, version 1.0. It supplies Phase 1 voice.
- [mbelib](https://github.com/szechyjs/mbelib/tree/9a04ed5c78176a9965f3d43f7aa1b1f5330e771f)
  supplies the half-rate receive decoder. Its notice is included below.
- [Codec 2](https://github.com/drowe67/codec2/tree/310777b1c6f1af0bc7c72f5b32f80f6fd9136962)
  by David Rowe and contributors supplies M17 speech, [LGPL 2.1](LGPL-2.1.txt).
- [libm17](https://github.com/Hertzz58/Radtel-RT950-Pro-Firmware/tree/6c4d419b71eba8e227d9c0de322a51bbb1b755fc/third_party/libm17)
  by Wojciech Kaczmarski (SP5WWP), M17 Foundation and contributors,
  [GPL-2.0-or-later](GPL-2.0.txt).

## Protocols, firmware and flasher

- [RadioFoundry Authors](https://github.com/RadioFoundry/RadioFoundry/tree/f1f677586a39272b1f1d163c81666c3eb99ceee0)
  supplied the air interface, framing, FEC, NXDN, P25 and Tier III controllers
  and test fixtures. The local modifications are in [p25-echo.patch](p25-echo.patch).
- [Hertzz58 and contributors](https://github.com/Hertzz58/Radtel-RT950-Pro-Firmware/tree/6c4d419b71eba8e227d9c0de322a51bbb1b755fc)
  supplied the base firmware and digital voice integration, [GPL 3.0](GPL-3.0.txt).
- [nicsure](https://github.com/nicsure/RT-950-Pro-Web-Flasher) wrote the original web flasher.
  Lyra (XE1POC) maintains this experimental integration.

## mbelib notice

```text
Copyright (C) 2010 mbelib Author
GPG Key ID: 0xEA5EFE2C (9E7A 5527 9CDC EBF7 BF1B  D772 4F98 E863 EA5E FE2C)

Permission to use, copy, modify, and/or distribute this software for any
purpose with or without fee is hereby granted, provided that the above
copyright notice and this permission notice appear in all copies.

THE SOFTWARE IS PROVIDED "AS IS" AND ISC DISCLAIMS ALL WARRANTIES WITH
REGARD TO THIS SOFTWARE INCLUDING ALL IMPLIED WARRANTIES OF MERCHANTABILITY
AND FITNESS.  IN NO EVENT SHALL ISC BE LIABLE FOR ANY SPECIAL, DIRECT,
INDIRECT, OR CONSEQUENTIAL DAMAGES OR ANY DAMAGES WHATSOEVER RESULTING FROM
LOSS OF USE, DATA OR PROFITS, WHETHER IN AN ACTION OF CONTRACT, NEGLIGENCE
OR OTHER TORTIOUS ACTION, ARISING OUT OF OR IN CONNECTION WITH THE USE OR
PERFORMANCE OF THIS SOFTWARE.
```

## RadioFoundry notice

```text
MIT License

Copyright (c) 2026 The RadioFoundry Authors (see AUTHORS)

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```
