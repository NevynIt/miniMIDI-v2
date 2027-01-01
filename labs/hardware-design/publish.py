"""Build the English static Labs page. Run with Python 3 and Markdown 3.11.5."""
from pathlib import Path
import csv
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
    ('Bridge', 'Waveshare RP2350-USB-A', 4.99, 'RP2350-USB-A', 'USB-C to USB-A. The vendor calls for R13 removal for host hot-plug.'),
    ('Bridge', 'Waveshare RP2350-USB-C', 5.49, 'RP2350-USB-C 34641', 'Check the PIO pull-up and cable. The two ports share power.'),
    ('Bridge', 'Feather RP2040 USB Host', 17.50, 'Adafruit Feather RP2040 USB Host 5723', 'USB-A and switchable 5 V. A good starting point to avoid rework.'),
    ('Bridge', 'Teensy 4.1', None, 'PJRC Teensy 4.1', 'Independent hardware host and device. Add the host header and cable.'),
    ('Bridge', 'Duo · two XIAO RP2350s', 9.80, 'RP2350', 'Two computers. Modules only. Internal link and power paths still need design.'),
    ('Instrument', 'RP2350-PiZero + LCD HAT', 23.98, 'RP2350-PiZero', 'Local display and joystick. Add storage and a sound destination. Verify USB roles.'),
    ('Instrument', 'Pi Zero 2 W + LCD HAT', 28.99, 'Pi Zero 2 W', 'Linux, before headers. Budget storage, hub and audio. One OTG data port.'),
    ('Instrument', 'Adafruit Fruit Jam', 39.95, 'Adafruit Fruit Jam 6200', 'Two USB-A sockets on one hub, PSRAM, headphones and microSD slot. Listed out of stock.'),
    ('Instrument', 'M5Stack Tab5', 60, 'M5Stack Tab5 K145', 'Touchscreen and audio. Verify simultaneous USB roles and battery option. Listed out of stock.'),
    ('Instrument', 'Waveshare ESP32-P4-NANO', None, 'ESP32-P4-NANO', 'Audio, Ethernet and USB-A. USB-C connects to a serial converter.'),
    ('Controller', 'Seeed XIAO RP2350', 4.90, 'RP2350', 'Small wired controller for a custom panel.'),
    ('Controller', 'Seeed XIAO ESP32-S3', 7.49, 'ESP32-S3, base', 'Wi-Fi and BLE. Wireless MIDI needs its own firmware support.'),
    ('Controller', 'XIAO nRF52840 Sense', 15.90, 'nRF52840 Sense', 'Map tilt to a musical parameter. USB device only.'),
    ('Controller', 'XIAO RP2350 + OLED base', 19.80, 'XIAO Expansion Board', 'Grove, display, button and card slot. Check header assembly.'),
    ('Controller', 'XIAO RP2350 + Round Display', 22.90, 'Round Display', 'Touch and storage. Check pin sharing and graphics support.'),
    ('Controller', 'RP2350 Touch LCD 1.28', 18.99, 'RP2350-Touch-LCD-1.28', 'Touch and motion control. Up to $23.99 depending on case.'),
    ('Controller', 'Waveshare RP2350-GEEK', 9.99, 'RP2350-GEEK', 'Display MIDI messages routed to this device. Built-in screen and card slot.'),
    ('Touch', 'XIAO RP2350 + MPR121', 12.85, 'MPR121 breakout', 'Twelve separate pads. Add electrodes and wiring.'),
    ('Touch', 'XIAO RP2350 + Trill Bar', 23.90, 'Bela Trill Bar', 'Up to five fingers on a 101.6 mm strip. Wire I²C.'),
    ('Touch', 'QT Py RP2040 + Trill Bar', 28.95, 'Adafruit QT Py RP2040', 'Add a Qwiic cable with plugs at both ends. Test contact size as a timbre control.'),
    ('Touch', 'Bela Trill Flex', 19, 'Trill Flex', 'Replaceable flexible electrodes. Sensor and base only. Add a microcontroller.'),
]


def article(source):
    def relink(match):
        label, url = match.groups()
        if url.startswith('https://'):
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


cards = []
with (WEB / 'boards.csv').open('w', newline='') as f:
    writer = csv.writer(f, lineterminator='\n')
    writer.writerow(['Use', 'Candidate', 'USD 2027-01-01', 'Notes', 'Primary listing'])
    for role, name, price, key, note in products:
        url = links[key]
        cost = f'{price:.2f}' if price is not None else ''
        writer.writerow([role, name, cost, note, url])
        cards.append(f'''<li data-use="{role}" data-usd="{cost}">
<div class="row"><small>{role}</small><b>{'$'+cost if cost else 'Unpriced'}</b></div>
<h3><a href="{escape(url)}" rel="noreferrer">{escape(name)}</a></h3>
<p>{escape(note)}</p></li>''')
page = Path(__file__).with_name('research.html').read_text()
for key, data in [('cards', '\n'.join(cards)), ('survey', article(survey)), ('guide', article(principles))]:
    page = page.replace('<!-- '+key+' -->', data)
(WEB / 'index.html').write_text(page)
