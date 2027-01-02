"""Deadly Alliance's Krypt, for deadly_alliance.py: the room with its koffins, the 676 koffins themselves, their pictures large and small, their films
and what is heard. src/deadly_krypt.c is the room, and what was bought is seen in Deception's Kontent."""
import os, struct

KOFFINS, PICTURES = 26 * 26, 557
# the pictures with buttons painted on them, named as src/sprites.c knows them, so that the player's own are drawn there
SIGNS = {11: 'EXIT_BUTTON', 12: 'OK_BUTTON', 13: 'OPEN_BUTTON', 18: 'DA_ASK_NO', 19: 'DA_ASK_YES'}
# the films by their numbers in the list of koffins; they keep the disc's names behind a DA_
FILMS = 'ademae3 baraka birdbat blade1 canvaste cooking dragonfl greencav icepalac promofmv reptile1 scorpclo scorphel soegtest templeru tental time'.split()
# (bank, number): the tune; the lid, the shaking, three of the five things heard at a find, the lid closing, two more; the steps, the questions, the counting; and what is heard from afar
SOUNDS = {'da_krypt': [(83, 0)] + [(83, i) for i in range(5, 14)] + [(83, i) for i in range(20, 28)] + [(7, i) for i in range(28)]}

def convert(tool, file, art):                       # -> the parts of data/da_krypt.ssf, and data/da_krypt.bin
    room, listed = (x for _, x in file('coffintomb.ssf')); items = tool.members(room)[1]
    kinds = [kind for kind, _ in items]
    if kinds != [4] * 3 + [2] * 23 + [3] * 18: tool.stop('the Krypt is not as expected')
    thumbs = tool.members(file('galleryart.ssf')[1][1])[1]; pictures = file('krypt_art.ssf')
    if len(thumbs) != PICTURES or len(pictures) != PICTURES: tool.stop('the pictures of the Krypt are not as expected')
    rows = [struct.unpack_from('<10I', listed, 40 * i) for i in range(KOFFINS)]
    if any(r[2] > 5 or r[3] >= PICTURES or r[4] > 12 or max(r[5], r[9]) >= len(listed) - 40 * KOFFINS for r in rows): tool.stop('the koffins are not as expected')
    parts = [(1, art(0xA00, items, SIGNS)), (1, art(0xA01, thumbs))] + [(1, art(0xA02 + i, tool.members(x)[1])) for i, (_, x) in enumerate(pictures)]
    return parts, struct.pack('<4s3I', b'DAKR', 1, KOFFINS, PICTURES) + listed

def films(disc, folder):
    os.makedirs(folder, exist_ok=True)
    for f in FILMS: disc.copy(f'MOVIEPS2/{f.upper()}.PSS', os.path.join(folder, f'DA_{f.upper()}.PSS'))
