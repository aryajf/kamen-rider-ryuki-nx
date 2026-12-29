#!/usr/bin/env python3
"""Drives the PC build for tests: scripted pads for two players, screenshots,
RAM reads, over the runtime's TCP debug server."""
import json, os, signal, socket, struct, subprocess, sys, time
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
signal.signal(signal.SIGTERM, lambda *a: sys.exit(143))   # so close() runs under timeout
BTN = dict(select=0, start=3, up=4, right=5, down=6, left=7, l2=8, r2=9, l1=10, r1=11,
           tri=12, circle=13, cross=14, square=15)

class Game:
    def __init__(self, build='build-pc', port=4370, seats=1, display=None, env=None, log=None, args=(), fast=True):
        self.port, self.pads = port, [0] * 2
        self.present = [1 if i < seats else 0 for i in range(2)]
        self.padfile = f'/dev/shm/krr_pad_{port}'
        self._write()
        e = dict(os.environ, KRR_PAD_FILE=self.padfile, PSX_VSYNC='0', SDL_AUDIODRIVER='dummy')
        self.x = None
        if display is None:
            n = 50 + port % 40
            self.x = subprocess.Popen(['Xvfb', f':{n}', '-screen', '0', '1920x1080x24'],
                                      stderr=subprocess.DEVNULL, start_new_session=True)
            e['DISPLAY'] = f':{n}'; e.pop('WAYLAND_DISPLAY', None); time.sleep(3)
            e['LIBGL_ALWAYS_SOFTWARE'] = '1'
        else:
            e['DISPLAY'] = display
        e.update(env or {})
        if fast:      # resolusi internal 1x: logika game sama, llvmpipe jauh lebih cepat
            t = open(f'{ROOT}/{build}/game.toml').read()
            t = t.replace('internal_resolution = "1080p"', 'internal_resolution = "native"')
            open(f'{ROOT}/{build}/game_fast_{port}.toml', 'w').write(t)
            args = ('--game', f'game_fast_{port}.toml', *args)
        exe = [f for f in os.listdir(f'{ROOT}/{build}') if f in ('Kamen_Rider_Ryuki', 'Kamen_Rider_Ryuki_NX')]
        self.log = log or f'/dev/shm/krr_{port}.log'
        self.p = subprocess.Popen([f'{ROOT}/{build}/{exe[0]}', '--no-launcher', '--debug-port', str(port), *args],
                                  cwd=f'{ROOT}/{build}', env=e, stdout=open(self.log, 'w'),
                                  stderr=subprocess.STDOUT, start_new_session=True)
        for _ in range(100):
            time.sleep(.2)
            if self.p.poll() is not None: raise SystemExit(f'exited {self.p.returncode}; see {self.log}')
            try:
                if 'frame' in self.cmd('frame'): return
            except (OSError, ValueError): pass
        raise SystemExit('no debug server')
    def cmd(self, name, **kw):
        s = socket.create_connection(('127.0.0.1', self.port), 5); s.settimeout(20)
        s.sendall((json.dumps(dict(cmd=name, id=1, **kw)) + '\n').encode())
        b = b''
        while not b.endswith(b'\n'):
            c = s.recv(1 << 20)
            if not c: break
            b += c
        s.close(); return json.loads(b)
    def _write(self):
        d = struct.pack('<2H', *[~h & 0xffff for h in self.pads]) + bytes(self.present)
        open(self.padfile + '.t', 'wb').write(d); os.replace(self.padfile + '.t', self.padfile)
    def frame(self):
        r = self.cmd('frame')
        if 'frame' not in r: raise SystemExit(f'ping: {r}')
        return r['frame']
    def wait(self, n):
        t = self.frame() + n
        while self.frame() < t: time.sleep(.004)
    def hold(self, seat, *b):
        self.pads[seat] = sum(1 << BTN[x] for x in b); self._write()
    def press(self, *b, seat=0, n=6, gap=20):
        self.hold(seat, *b); self.wait(n); self.hold(seat); self.wait(gap)
    def shot(self, path): return self.cmd('screenshot', path=os.path.abspath(path))
    def hires(self, path): return self.cmd('screenshot_hires', path=os.path.abspath(path))
    def ram(self, a, n): return bytes.fromhex(self.cmd('read_ram', addr=hex(a), len=n)['hex'])
    def state(self, op, slot):
        r = self.cmd('savestate', op=op, slot=slot)
        if not r.get('ok'): raise SystemExit(f'savestate: {r}')
        self.wait(4)
    def turbo(self, on): return self.cmd('turbo', enabled=int(on))
    def close(self):
        try: os.killpg(self.p.pid, signal.SIGTERM); self.p.wait(5)
        except Exception: os.killpg(self.p.pid, signal.SIGKILL)
        if self.x: self.x.terminate()
