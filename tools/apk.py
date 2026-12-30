"""Android apps without Google's tools: puts files into an app where Android wants them, and signs it with a key of the player's own.
Android takes an update only with the same key, so the key has to stay on the computer that made the app."""
import hashlib, os, secrets, struct, zipfile

# ---- the files ----

def put(z, name, read, size, edge):
    """Adds a file as it is, not packed: the game reads it where it lies. edge: it begins at a multiple of that."""
    info = zipfile.ZipInfo(name, (1981, 1, 1, 1, 1, 2)); info.external_attr = 0o644 << 16; info.file_size = size
    head = z.fp.tell() + 30 + len(name.encode())
    gap = -head % edge
    if 0 < gap < 4: gap += edge         # an extra field has a head of its own
    if gap: info.extra = b'\x35\xd9' + (gap - 4).to_bytes(2, 'little') + bytes(gap - 4)
    with z.open(info, 'w') as to:
        while part := read(1 << 22): to.write(part)

def files(folder, into):
    """What lies in a folder, as pack() wants it."""
    for here, below, names in os.walk(folder):
        below.sort()
        for n in sorted(names):
            if not n.startswith('.'): p = os.path.join(here, n); yield p, into + os.path.relpath(p, folder).replace(os.sep, '/'), 4

def pack(begun, finished, more, instead={}):
    """begun: an app with only its settings and pictures, as Google's aapt2 makes it. more: (file, name in the app, edge). instead: other contents for some of what is there."""
    with zipfile.ZipFile(begun) as old, zipfile.ZipFile(finished, 'w', zipfile.ZIP_STORED, allowZip64=False) as z:
        import io
        for i in old.infolist(): data = instead.get(i.filename) or old.read(i); put(z, i.filename, io.BytesIO(data).read, len(data), 4)
        for path, name, edge in more:
            with open(path, 'rb') as f: put(z, name, f.read, os.path.getsize(path), edge)
zipfile.ZIP64_LIMIT = (1 << 32) - 2      # Python would stop at half of what the format allows and Android reads

# ---- the key: RSA with 3072 bits and a certificate that it signs itself ----

def prime(bits):
    small = [n for n in range(3, 2000, 2) if all(n % k for k in range(3, int(n ** .5) + 1, 2))]
    while True:
        n = secrets.randbits(bits) | 3 << bits - 2 | 1
        if any(n % s == 0 for s in small): continue
        d, r = n - 1, 0
        while d % 2 == 0: d //= 2; r += 1
        for _ in range(24):         # Miller and Rabin's test
            x = pow(secrets.randbelow(n - 3) + 2, d, n)
            if x in (1, n - 1): continue
            for _ in range(r - 1):
                x = x * x % n
                if x == n - 1: break
            else: break
        else: return n

def der(tag, *parts):
    b = b''.join(parts); n = len(b); size = bytes([n]) if n < 128 else (lambda s: bytes([128 | len(s)]) + s)(n.to_bytes((n.bit_length() + 7) // 8, 'big')); return bytes([tag]) + size + b
def number(n): return der(2, n.to_bytes(n.bit_length() // 8 + 1, 'big'))
SHA256_RSA = der(0x30, bytes.fromhex('06092a864886f70d01010b'), der(5)); RSA = der(0x30, bytes.fromhex('06092a864886f70d010101'), der(5))

def rsa(key, data):
    """PKCS #1 v1.5 with SHA-256."""
    n, d = key['n'], key['d']; size = (n.bit_length() + 7) // 8; end = bytes.fromhex('3031300d060960864801650304020105000420') + hashlib.sha256(data).digest()
    return pow(int.from_bytes(b'\0\1' + b'\xff' * (size - 3 - len(end)) + b'\0' + end, 'big'), d, n).to_bytes(size, 'big')

def new_key():
    e = 65537
    while True:
        p, q = prime(1536), prime(1536); round_ = (p - 1) * (q - 1)
        if p != q and round_ % e and (p * q).bit_length() == 3072: break
    key = {'n': p * q, 'd': pow(e, -1, round_)}; name = der(0x30, der(0x31, der(0x30, bytes.fromhex('0603550403'), der(0x0c, b'MK Deception own build'))))
    key['public'] = der(0x30, RSA, der(3, b'\0', der(0x30, number(key['n']), number(e))))
    body = der(0x30, der(0xa0, number(2)), number(secrets.randbits(63) | 1), SHA256_RSA, name, der(0x30, der(0x17, b'260101000000Z'), der(0x18, b'20760101000000Z')), name, key['public'])
    key['certificate'] = der(0x30, body, SHA256_RSA, der(3, b'\0', rsa(key, body))); return key

def key_in(file):
    """The key in that file, made the first time. It is never made anew over one that cannot be read: installed apps need the old one."""
    import json
    if os.path.exists(file):
        with open(file) as f: k = json.load(f)
        return {n: int(v, 16) if n in ('n', 'd') else bytes.fromhex(v) for n, v in k.items()}
    k = new_key(); part = file + '.part'
    with open(os.open(part, os.O_WRONLY | os.O_CREAT | os.O_TRUNC, 0o600), 'w') as f: json.dump({n: f'{v:x}' if isinstance(v, int) else v.hex() for n, v in k.items()}, f); f.flush(); os.fsync(f.fileno())
    os.replace(part, file); return k

# ---- the signature: Android's scheme 2, which every Android from 7 on knows ----

def long_(b): return struct.pack('<I', len(b)) + b
def sign(file, key):
    """The signature goes between the files and the list of them. It covers everything, in pieces of 1 MB."""
    with open(file, 'r+b') as f:
        f.seek(-22, 2); end_at = f.tell(); end = f.read(22)
        if end[:4] != b'PK\5\6': raise ValueError('not an app that can be signed')
        size, at = struct.unpack('<2I', end[12:20]); f.seek(at); listed = f.read(size); pieces = []
        if at + size != end_at: raise ValueError('not an app that can be signed')
        def piece(b): pieces.append(hashlib.sha256(b'\xa5' + struct.pack('<I', len(b)) + b).digest())
        f.seek(0); left = at
        while left: b = f.read(min(left, 1 << 20)); left -= len(b); piece(b)
        for b in (listed, end): [piece(b[i:i + (1 << 20)]) for i in range(0, len(b), 1 << 20)]
        kind = struct.pack('<I', 0x0103); digest = hashlib.sha256(b'\x5a' + struct.pack('<I', len(pieces)) + b''.join(pieces)).digest()
        signed = long_(long_(kind + long_(digest))) + long_(long_(key['certificate'])) + long_(b'')
        signer = long_(signed) + long_(long_(kind + long_(rsa(key, signed)))) + long_(key['public'])
        value = struct.pack('<I', 0x7109871a) + long_(long_(signer)); block = struct.pack('<Q', len(value)) + value
        whole = struct.pack('<Q', len(block) + 24); block = whole + block + whole + b'APK Sig Block 42'
        if at + len(block) + size >= 1 << 32: raise ValueError('larger than an app may be')
        f.seek(at); f.write(block + listed + end[:16] + struct.pack('<I', at + len(block)) + end[20:]); f.truncate()
