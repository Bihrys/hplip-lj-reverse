# hplip-lj-reverse

A source-level reconstruction of HP's closed-source print plugin `lj-x86_64.so` (from `hplip-plugin` 3.26.10), used to drive HP LaserJet M1136 MFP and other printers that speak the JetReady protocol on Linux.

- `lj_reverse.c`: the five exported functions reconstructed from a function-by-function disassembly of the official binary:
  - `hp_init_lib`
  - `hpOutputBie`
  - `hp_encode_bits_to_jbig`
  - `write_comp_byte`
  - `HPJetReadyCompress`
- `hpjbig_wrapper.h`: data structure definitions from HP's public `hpjbig` header.
- `jbigkit-2.0/`: JBIG-KIT 2.0 sources (Markus Kuhn, GPL), the same version embedded in the original plugin.
- `verify.py`: byte-for-byte differential test suite against the original official plugin.

## Build

```bash
make
```

Produces `lj-x86_64.so` with no dependency on the system `libjbig`; its exported symbol table matches the original.

## Verification

Extract the official plugin to `/tmp/hp-plugin-extract/lj-x86_64.so` (or pass its path as an argument):

```bash
make check
# or
python3 verify.py /path/to/official/lj-x86_64.so ./lj-x86_64.so
```

Tests cover `HPJetReadyCompress` (widths 1–1024, long runs, random/solid images, NULL input), `hp_encode_bits_to_jbig`, `hp_init_lib`, `write_comp_byte` and `hpOutputBie`. All outputs match the original byte for byte.

## Install

Back up the original plugin, then replace it (requires root):

```bash
sudo cp /usr/share/hplip/prnt/plugins/lj-x86_64.so /usr/share/hplip/prnt/plugins/lj-x86_64.so.bak
sudo cp lj-x86_64.so /usr/share/hplip/prnt/plugins/lj-x86_64.so
sudo chmod 755 /usr/share/hplip/prnt/plugins/lj-x86_64.so
sudo systemctl restart cups
```

Tested with a real test page on an HP LaserJet M1136 MFP (CUPS queue `HP-M1136`, hpcups driver).

## Notes

- The original plugin statically embeds JBIG-KIT 2.0. This repository compiles the same source version in, so behavior and the exported symbol table match the original.
- Known difference: the license string in `jbg_version` (HP's commercial license code in the original vs. `GPL` here).
- This repository contains no HP binaries; `reference/` is in `.gitignore`.
- For interoperability research and personal use only. Follow the laws of your jurisdiction and HP's license terms.
