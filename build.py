#!/usr/bin/env python3
"""Makes index.html from page.html.

python3 build.py          the page as it goes online: only parts set to True
python3 build.py --draft  every part, with a tag on those not decided yet (None)
"""
import json, re, sys

RELEASE = 'https://github.com/joaodforce/mk-deception-definitive-edition/releases'
DISCORD = 'https://discord.gg/gHKmYQFrZ'     # this invite expires 2027-01-28, 21:29 in João's time

PARTS = {                       # True: in, False: out, None: not decided yet. All in: João, 2026-12-28
    'fighters': True,           # Deadly Alliance's fighters, and with them the discs of its GameCube version and Mortal Kombat 4
    'konquest-look': True,      # lamps, windows, grass, weather, detailed people
    'konquest-help': True,      # quest marker, treasure count, way back to the village
    'training': True,           # Deadly Alliance's lessons in Konquest
    'katakombs': True,          # Frozen Katakombs (João, 2026-12-28). Out again: 22 arenas, 37 with Deadly Alliance, in page.html
    'race-online': True,        # Motor Kombat for up to eight online
    'fatality-training': True,
    'controller': True,         # controller light and haptics
}

draft = '--draft' in sys.argv
page = open('page.html', encoding='utf-8').read()

def part(m):
    on = PARTS[m[1]]
    if on or (draft and on is None):
        return m[2].replace('<!--tag-->', '' if on else ' <span class="tag">not decided</span>')
    return ''

page = re.sub(r'<!--part:([\w-]+)-->(.*?)<!--/part-->', part, page, flags=re.S)
page = re.sub(r'<!--draft-->(.*?)<!--/draft-->', lambda m: m[1] if draft else '', page, flags=re.S)
page = page.replace('{{release}}', RELEASE).replace('{{discord}}', DISCORD).replace('{{fighters}}', json.dumps(bool(PARTS['fighters'] or (draft and PARTS['fighters'] is None))))
open('index.html', 'w', encoding='utf-8').write(page)
print('index.html:', 'draft' if draft else 'for release', '- undecided:', ', '.join(k for k, v in PARTS.items() if v is None) or 'nothing')
