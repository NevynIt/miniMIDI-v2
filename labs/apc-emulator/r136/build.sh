#!/usr/bin/env bash
# Build only. No USB access.
set -euo pipefail
cd "$(dirname "$0")/.."
stop=/tmp/minimidi-watch-20261219/STOP
[[ ! -e $stop && ! -L $stop ]]
export PICO_SDK_PATH=${PICO_SDK_PATH:-/opt/pico-sdk} SOURCE_DATE_EPOCH=1797897600
b=$(realpath -m "$PWD/build/r136"${R136_REBUILD:+-clean})
u=$b/labs/usb-descriptors
mkdir -p "$b"
if [[ ! -e $b/PIN ]]; then
  git -C ../.. archive e8289ff0df80 labs/usb-descriptors/{r102,r112,r96} | tar xm -C "$b"
  git -C ../.. archive e0f16135c36b labs/mmedia/r134 labs/dsp-vm/sampler | tar xm -C "$b"
  mkdir -p "$u/build/r102"
  git show fc39c392808d:labs/probe-hub/r131/handoff.json >"$u/build/r102/rig.json"
  git show fc39c392808d:labs/probe-hub/bringup/r9_weact.h >"$b/r9_weact.h"
  git show fc39c392808d:labs/probe-hub/r95/usb.hpp | sed '/^\/\/ No downstream/,$d;s/miniMIDI R95/miniMIDI R136/' > "$b/cdc.hpp"
  mkdir -p "$b/pio" "$b/tiny"
  git -C "${R136_TINY_REPO:-/workspace/labs/probe-hub/labs/probe-hub/build/tinyusb-next}" archive dae3f9a366bfcddbf9dcf1b48d7500286a849539 | tar xf - -C "$b/tiny"
  f=${R136_PIO_ARCHIVE:-/workspace/labs/usb-descriptors/labs/usb-descriptors/build/r112/vendor/399479837efcc835a807a9d25c0e86a5b93ef5b8.tgz}
  echo "69564cf94b9b6e4705e9f996a1a9603fa4dbdd36f69ed94a896d0b127eeda14e  $f" | sha256sum -c
  tar xzf "$f" --strip-components=1 -C "$b/pio"
  python3 "$u/r112/adapt.py" "$b/pio"
  cp "$PICO_SDK_PATH"/lib/tinyusb/lib/fatfs/source/{ff.h,ff.c,diskio.h,ffunicode.c,ffconf.h} "$b"
  sed -i -E 's/^(#define FF_(FS_READONLY|VOLUMES|FS_TINY))\s+[0-9]+/\1 1/;s/^(#define FF_FS_RPATH)\s+[0-9]+/\1 0/;s/^(#define FF_LFN_UNICODE)\s+[0-9]+/\1 2/;s/^(#define FF_LFN_BUF)\s+[0-9]+/\1 765/' "$b/ffconf.h"
  python3 - "$b" <<'PY'
from pathlib import Path
import json,sys
b=Path(sys.argv[1])
u=b/'labs/usb-descriptors'
m=json.loads((u/'build/r102/rig.json').read_text())['installed']
(b/'ids.hpp').write_text(''.join(f'constexpr char {name}ID[]="{m[k]["uid"]}";\n' for k,name in zip('AB',['alpha','bravo'])))
s=(u/'r102/alpha.cpp').read_text()
s=s[:s.index('void tuh_midi_tx_cb')]+s[s.index('void tuh_midi_tx_cb'):].split('\n}',1)[0]+'\n}\n'
s=s.replace('120000000','144000000').replace('../r96/','r96/')
cdc=b/'cdc.hpp'
cfg=cdc.read_text().replace('1, 2, 0, TUD_CONFIG_DESC_LEN + TUD_CDC_DESC_LEN','1, 4, 0, TUD_CONFIG_DESC_LEN + TUD_CDC_DESC_LEN + TUD_MIDI_DESC_HEAD_LEN + 2*TUD_MIDI_DESC_JACK_LEN + 2*TUD_MIDI_DESC_EP_LEN(2)')
cdc.write_text(cfg.replace('0x82, 64)};',"""0x82, 64),
 TUD_MIDI_DESC_HEAD(2, 0, 2), TUD_MIDI_DESC_JACK(1), TUD_MIDI_DESC_JACK(2),
 TUD_MIDI_DESC_EP(3, 64, 2), TUD_MIDI_JACKID_IN_EMB(1), TUD_MIDI_JACKID_IN_EMB(2),
 TUD_MIDI_DESC_EP(0x83, 64, 2), TUD_MIDI_JACKID_OUT_EMB(1), TUD_MIDI_JACKID_OUT_EMB(2)};"""))
s=s.replace('    return a < std::size(topology) && d->wTotalLength','    if (a < std::size(topology)) fingerprint(a,d);\n    return a < std::size(topology) && d->wTotalLength')
s=s.replace('extern "C" bool tuh_enum_descriptor_configuration_cb','static void fingerprint(unsigned,const tusb_desc_configuration_t*);\nextern "C" bool tuh_enum_descriptor_configuration_cb')
(b/'host.inc').write_text(s)
PY
  touch "$b/PIN"
fi
python3 r136/integrate.py "$b"
[[ $# -le 1 && ( ${1:-alpha} == alpha || ${1:-alpha} == flash ) ]] || exit 2
dir=$b/${1:-alpha}
flash=OFF
if [[ $dir == "$b/flash" ]]; then flash=ON; fi
(cmake -S r136 -B "$dir" -G Ninja -DFLASH136=$flash -DCMAKE_BUILD_TYPE=Release -DCACHE112="$b" -DFETCHCONTENT_FULLY_DISCONNECTED=ON -DPICO_TINYUSB_PATH="$b/tiny" -DPICO_PIO_USB_PATH="$b/pio" && cmake --build "$dir" -j6) > "$dir.log" 2>&1 || { grep -E 'error:|failed|overflowed|undefined reference|Error' "$dir.log" | cut -c1-210 | head -25; exit 1; }
arm-none-eabi-size "$dir/alpha.elf"
arm-none-eabi-nm "$dir/alpha.elf" > "$dir/syms"
! grep -Eq ' (spi_init|i2s_|tuh_msc_write10|disk_write)' "$dir/syms" || exit 1
sha256sum "$dir/alpha.uf2"
