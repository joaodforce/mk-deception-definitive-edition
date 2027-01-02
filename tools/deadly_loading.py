"""Deadly Alliance's pictures for while it loads, for deadly_alliance.py: data/da_loading.ssf. src/deadly_loading.c shows them on that game's arcade ladder."""
PICTURES, FLAT = 41, 6                    # the first six are one picture, 512 wide, the others two side by side
SIGN = 0x87                                         # in gameart.ssf: the sign, the bar in it, and the line above and below
NUMBER = 0xD00
# The original's order, by their places in the file. One comes round twice, and the sixth in the file never does.
ORDER = [3, 0, 4, 1, 4, 2, *range(6, 41)]

def convert(tool, file, art):
    shared = tool.members(file('gameart.ssf')[0][1])[1][SIGN:SIGN + 3]; parts = [tool.members(x) for _, x in file('loading_images.ssf')]
    if len(parts) != PICTURES or any(number != 2 + i or [k for k, _ in items] != [2] * (1 if i < FLAT else 2) for i, (number, items) in enumerate(parts)) or [k for k, _ in shared] != [2] * 3:
        tool.stop('the loading pictures are not as expected')
    names = dict(enumerate(('LOADING_IMAGE', 'LOADING_METER', 'LOADING_LINE')))
    return [(1, art(NUMBER, shared, names))] + [(1, art(NUMBER + 1 + n, parts[i][1])) for n, i in enumerate(ORDER)]
