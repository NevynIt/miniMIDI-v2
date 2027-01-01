"""Build the English static Labs page. Run with Python 3 and Markdown 3.11.5."""
from pathlib import Path
import csv
import json
import re
from html import escape

from markdown import markdown

ROOT = Path(__file__).resolve().parents[2]
WEB = ROOT / 'configurator/web/hardware-design'
WEB.mkdir(exist_ok=True)
survey = (ROOT / 'docs/board-survey.md').read_text()
principles = (ROOT / 'docs/design-principles.md').read_text()
links = dict(re.findall(r'\[([^\]]+)\]\(([^)]+)\)', survey))

# Prices are the survey snapshot in USD. Keys identify the primary listing.
products = [
    ('usbA bridge host pc', 'Bridge', 'Waveshare RP2350-USB-A', 4.99, 'RP2350-USB-A', 'USB-C to USB-A. The vendor calls for R13 removal for host hot-plug.'),
    ('usbC bridge host pc', 'Bridge', 'Waveshare RP2350-USB-C', 5.49, 'RP2350-USB-C 34641', 'Check the PIO pull-up and cable. The two ports share power.'),
    ('feather bridge host pc', 'Bridge', 'Feather RP2040 USB Host', 17.50, 'Adafruit Feather RP2040 USB Host 5723', 'USB-A and switchable 5 V. A good starting point to avoid rework.'),
    ('teensy bridge host pc sd', 'Bridge', 'Teensy 4.1', None, 'PJRC Teensy 4.1', 'Independent hardware host and device. Add the host header and cable.'),
    ('duo pc', 'Bridge', 'Duo · two XIAO RP2350s', 9.80, 'RP2350', 'Two computers. Modules only. Internal link and power paths still need design.'),
    ('hat bridge host pc screen stick sd', 'Instrument', 'RP2350-PiZero + LCD HAT', 23.98, 'RP2350-PiZero', 'Local display and joystick. Add storage and a sound destination. Verify USB roles.'),
    ('linux2 host screen stick sd wifi', 'Instrument', 'Pi Zero 2 W + LCD HAT', 28.99, 'Pi Zero 2 W', 'Linux, before headers. Budget storage, hub and audio. One OTG data port.'),
    ('fruit bridge host pc hub audio sd', 'Instrument', 'Adafruit Fruit Jam', 39.95, 'Adafruit Fruit Jam 6200', 'Two USB-A sockets on one hub, PSRAM, headphones and microSD slot. Listed out of stock.'),
    ('tab host pc screen touch audio mic sd motion', 'Instrument', 'M5Stack Tab5', 60, 'M5Stack Tab5 K145', 'GT911 display variant only. Confirm touch revision, USB roles and battery option. Listed out of stock.'),
    ('nano host sd audio mic lan', 'Instrument', 'Waveshare ESP32-P4-NANO', None, 'ESP32-P4-NANO', 'Audio, Ethernet and USB-A. USB-C connects to a serial converter.'),
    ('xiao pc', 'Controller', 'Seeed XIAO RP2350', 4.90, 'RP2350', 'Small wired controller for a custom panel.'),
    ('esp pc wifi ble', 'Controller', 'Seeed XIAO ESP32-S3', 7.49, 'ESP32-S3, base', 'Wi-Fi and BLE. Wireless MIDI needs its own firmware support.'),
    ('sense pc motion mic ble', 'Controller', 'XIAO nRF52840 Sense', 15.90, 'nRF52840 Sense', 'Map tilt to a musical parameter. USB device only.'),
    ('oled pc screen sd', 'Controller', 'XIAO RP2350 + OLED base', 19.80, 'XIAO Expansion Board', 'Grove, display, button and card slot. Check header assembly.'),
    ('display pc screen touch sd', 'Controller', 'XIAO RP2350 + Round Display', 22.90, 'Round Display', 'Touch and storage. Check pin sharing and graphics support.'),
    ('round pc screen motion touch', 'Controller', 'RP2350 Touch LCD 1.28', 18.99, 'RP2350-Touch-LCD-1.28', 'Touch and motion control. Up to $23.99 depending on case.'),
    ('geek pc screen sd', 'Controller', 'Waveshare RP2350-GEEK', 9.99, 'RP2350-GEEK', 'Display MIDI messages routed to this device. Built-in screen and card slot.'),
    ('pads pc pads', 'Touch', 'XIAO RP2350 + MPR121', 12.85, 'MPR121 breakout', 'Twelve separate pads. Add electrodes and wiring.'),
    ('strip pc strip', 'Touch', 'XIAO RP2350 + Trill Bar', 23.90, 'Bela Trill Bar', 'Up to five fingers on a 101.6 mm strip. Wire I²C.'),
    ('qt pc strip', 'Touch', 'QT Py RP2040 + Trill Bar', 28.95, 'Adafruit QT Py RP2040', 'Add a Qwiic cable with plugs at both ends. Test contact size as a timbre control.'),
    ('zero pc', 'Module', 'Waveshare RP2040-Zero', 3.99, 'RP2040-Zero', 'Delta and Probe Hub used this board. Bare module. Keep USB and BOOT accessible.'),
    ('zeroM pc', 'Module', 'Waveshare RP2040-Zero-M', 4.99, 'RP2040-Zero', 'Header variant for sockets or perfboard. Upper-end estimate.'),
    ('z2350 pc', 'Module', 'Waveshare RP2350-Zero', 4.79, 'RP2350-Zero', 'Bare RP2350A module. Verify the carrier footprint and underside.'),
    ('z2350M pc', 'Module', 'Waveshare RP2350-Zero-M', 5.79, 'RP2350-Zero', 'Header variant for sockets or perfboard. Upper-end estimate.'),
    ('pi2040 bridge host pc sd', 'Bridge', 'Waveshare RP2040-PiZero', 9.99, 'RP2040-PiZero', 'Headless. Stock LCD HAT keys conflict with USB and SD.'),
    ('pi2350 bridge host pc sd', 'Bridge', 'Waveshare RP2350-PiZero', 9.99, 'RP2350-PiZero', 'Bare board with microSD slot. Verify J2 before host use.'),
    ('linux host sd', 'Instrument', 'Raspberry Pi Zero', None, 'Raspberry Pi Zero', 'Linux reuse option. One OTG data port. Allow for a hub and USB audio.'),
    ('pico pc', 'Module', 'Raspberry Pi Pico', 4.00, 'Pico and Pico 2', 'Stock RP2040 target. Add peripherals in Hardware Designer.'),
    ('pico2 pc', 'Module', 'Raspberry Pi Pico 2', 5.00, 'Pico and Pico 2', 'Stock RP2350A target. Add peripherals in Hardware Designer.'),
    ('picoUsb pc host bridge', 'Bridge', 'Pico 2 + USB host socket', None, 'Pico and Pico 2', 'PIO host on GP4 and GP5. Supply the external socket.'),
    ('picoAudio pc host bridge screen sd dac', 'Instrument', 'Pico 2 + OLED, SDIO, I²S DAC and USB', None, 'Pico and Pico 2', 'Editable reference with external DAC and PIO host socket on GP14 and GP15.'),
    ('playback screen sd dac', 'Instrument', 'Pico + OLED, SPI card and I²S DAC', None, 'Pico and Pico 2', 'Editable playback wiring. Budget all three peripherals.'),
    ('alpha pc', 'Module', 'WeAct RP2350B', None, 'WeAct RP2350B and YD-RP2040', 'Alpha has run native rack tests. The R9 profile covers bench signals.'),
    ('charlie pc', 'Module', 'YD-RP2040', None, 'WeAct RP2350B and YD-RP2040', 'Charlie has run native rack tests. Bravo uses another YD. The profile follows Charlie.'),
    ('wired screen tdm', 'Instrument', 'Wired R9 · WeAct + YD + OLED', None, 'WeAct RP2350B and YD-RP2040', 'Alpha and Charlie with two TDM lanes. Check the physical jumpers.'),
    ('x2040 pc', 'Module', 'Seeed XIAO RP2040', None, 'XIAO RP2040 family', 'Eleven header GPIOs. D3 is GP29. Check the board definition.'),
    ('xplus pc', 'Module', 'Seeed XIAO RP2040 Plus', None, 'XIAO RP2040 family', 'Side headers mapped. Check the underside pads before extending.'),
    ('plus2040 pc', 'Module', 'Waveshare RP2040-Plus', None, 'Waveshare RP2040-Plus', 'Common breadboard pin subset. Confirm the fitted flash.'),
    ('plus2350 pc', 'Module', 'Waveshare RP2350-Plus', None, 'RP2350-Plus', 'Common breadboard pin subset. Confirm the fitted flash.'),
    ('picoH pc', 'Module', 'Raspberry Pi Pico H', 5.00, 'Pico and Pico 2', 'Header version of the RP2040 Pico. Common breadboard map.'),
    ('picoW pc wifi', 'Module', 'Raspberry Pi Pico W / WH', None, 'Pico and Pico 2', 'WH has fitted headers. Common pin subset only. Allow for wireless firmware.'),
    ('pico2W pc wifi', 'Module', 'Raspberry Pi Pico 2 W', None, 'Pico and Pico 2', 'Header GPIO subset. Budget wireless services separately.'),
    ('xHost pc bridge host', 'Bridge', 'XIAO RP2350 + PIO host socket', 4.90, 'RP2350', 'Module price only. Add a powered socket on D6 and D7.'),
    ('zeroHost pc bridge host', 'Bridge', 'RP2040-Zero + PIO host socket', 3.99, 'RP2040-Zero', 'Module price only. Add a powered socket on GP14 and GP15.'),
    ('flex flex', 'Touch', 'Bela Trill Flex', 19, 'Trill Flex', 'Replaceable flexible electrodes. Sensor and base only. Add a microcontroller.'),
]


def article(source):
    def relink(match):
        label, url = match.groups()
        if url.startswith(('https://', '/minimidi/')):
            return match.group()
        page, _, section = url.partition('#')
        target = {'design-principles.md': 'principles', 'board-survey.md': 'research'}.get(page)
        if target:
            return f'[{label}](#{section or target})'
        # Internal checkout references are unavailable through the Labs proxy.
        return label

    body = re.sub(r'\[([^\]]+)\]\(([^)]+)\)', relink, source)
    body = re.sub(r'^#', '##', body, flags=re.M)
    result = markdown(body, extensions=['tables', 'toc'])
    return result.replace('<table>', '<div class="scroll" tabindex="0" role="region" aria-label="Comparison table"><table>').replace('</table>', '</table></div>')


# Itemize priced kits for the wizard. Each line uses the survey's own listing.
xiao = ('Seeed XIAO RP2350', 'RP2350', 490)
hat = ('Waveshare 1.3-inch LCD HAT', 'LCD HAT', 1399)
bar = ('Bela Trill Bar', 'Bela Trill Bar', 1900)
kits = {
    'duo': [('2 × Seeed XIAO RP2350', 'RP2350', 980)],
    'hat': [('Waveshare RP2350-PiZero', 'RP2350-PiZero', 999), hat],
    'linux2': [('Raspberry Pi Zero 2 W', 'Pi Zero 2 W', 1500), hat],
    'oled': [xiao, ('XIAO Expansion Board', 'XIAO Expansion Board', 1490)],
    'display': [xiao, ('Seeed Round Display', 'Round Display', 1800)],
    'pads': [xiao, ('MPR121 breakout', 'MPR121 breakout', 795)],
    'strip': [xiao, bar],
    'qt': [('Adafruit QT Py RP2040', 'Adafruit QT Py RP2040', 995), bar],
}

catalogue = []
cards = []
with (WEB / 'boards.csv').open('w', newline='') as f:
    writer = csv.writer(f, lineterminator='\n')
    writer.writerow(['Use', 'Candidate', 'USD 2027-01-01', 'Notes', 'Primary listing'])
    for spec, role, name, price, key, note in products:
        code, *features = spec.split()
        url = links[key]
        catalogue.append(dict(code=code, role=role, name=name, price=price, url=url, note=note, features=features))
        if code in kits:
            parts = [dict(name=label, url=links[ref], cents=cents) for label, ref, cents in kits[code]]
            if sum(part['cents'] for part in parts) != round(price * 100):
                raise ValueError(f'Check the parts subtotal for {code}')
            catalogue[-1]['parts'] = parts
        cost = f'{price:.2f}' if price is not None else ''
        writer.writerow([role, name, cost, note, url])
        cards.append(f'''<li data-code="{code}" data-use="{role}" data-usd="{cost}">
<div class="row"><small>{role}</small><b>{'$'+cost if cost else 'Unpriced'}</b></div>
<h3><a href="{escape(url)}" rel="noreferrer">{escape(name)}</a></h3>
<p>{escape(note)}</p></li>''')
(WEB / 'catalogue.mjs').write_text('// Generated by labs/hardware-design/publish.py\nexport default [\n' +
    ''.join('  ' + json.dumps(item, ensure_ascii=False) + ',\n' for item in catalogue) + ']\n')
page = Path(__file__).with_name('research.html').read_text()
for key, data in [('count', str(len(products))), ('cards', '\n'.join(cards)), ('survey', article(survey)), ('guide', article(principles))]:
    page = page.replace('<!-- '+key+' -->', data)
(WEB / 'index.html').write_text(page)
