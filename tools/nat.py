"""Two made-up homes behind made-up routers, and two STUN servers, for tests: nat.py kind kind [seconds]. The game's side of it is MKD_NAT=port.
   kind: open (lets in whoever knows the port), cone (only who was sent something from there, as most home routers), changes (another port for everyone that is sent to, as mobile networks).
   Home i is reached at 127.0.0.1:(27000 + i) by the game with MKD_NAT=27000 + i; outside it has the address 9.9.9.(i + 1). MKD_STUN=8.8.8.1:3478,8.8.8.2:3478."""
import select, socket, struct, sys, time
kinds = sys.argv[1:3]; end = time.time() + float(sys.argv[3] if len(sys.argv) > 3 else 60); KEEPS = 30
servers = {('8.8.8.1', 3478), ('8.8.8.2', 3478)}
doors = [socket.socket(socket.AF_INET, socket.SOCK_DGRAM) for _ in kinds]
for i, d in enumerate(doors): d.bind(('127.0.0.1', 27000 + i))
maps = [{}, {}]; count = {'let in': 0, 'kept out': 0}; following = [41000, 52000]      # (inside port, whom it is for or None) -> [outside port, {who was sent to: when}, when]
def six(a): return socket.inet_aton(a[0]) + struct.pack('>H', a[1])
def arrives(home, port, source, data):
    for (inside, _), m in maps[home].items():
        if m[0] == port and time.time() - m[2] < KEEPS:
            if kinds[home] == 'open' or time.time() - m[1].get(source, 0) < KEEPS: count['let in'] += 1; doors[home].sendto(six(source) + data, ('127.0.0.1', inside)); return
    count['kept out'] += 1
while time.time() < end:
    for d in select.select(doors, [], [], .2)[0]:
        i = doors.index(d); data, (_, inside) = d.recvfrom(2000); to = (socket.inet_ntoa(data[:4]), struct.unpack('>H', data[4:6])[0]); data = data[6:]
        k = (inside, to if kinds[i] == 'changes' else None); m = maps[i].get(k)
        if m is None or time.time() - m[2] > KEEPS: following[i] += 7; m = maps[i][k] = [following[i], {}, 0]
        m[1][to] = m[2] = time.time(); us = (f'9.9.9.{i + 1}', m[0])
        if to in servers:
            if data[:2] == b'\0\1': arrives(i, m[0], to, b'\1\1\0\14' + data[4:20] + b'\0\40\0\10\0\1' + struct.pack('>H', us[1] ^ 0x2112) + bytes(a ^ b for a, b in zip(socket.inet_aton(us[0]), b'\x21\x12\xa4\x42')))
        elif to[0].startswith('9.9.9.') and to[0][-1] in '12': arrives(int(to[0][-1]) - 1, to[1], us, data)
print(count)
