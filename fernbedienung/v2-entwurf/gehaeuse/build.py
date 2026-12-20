#!/usr/bin/env python3
"""Baut die 3D-Ansicht für den Gehäuse-Entwurf v2 (fernbedienung/build/gehaeuse-v2.html) und die Druckdateien in stl/.

Wie fernbedienung/gehaeuse/build.py (v1), aber mit gehaeuse.scad und gehaeuse.src.html aus diesem Ordner.
Aufruf: python3 build.py [PFAD/zu/three/package]
"""
import base64, json, pathlib, subprocess, sys, tarfile, tempfile

HERE = pathlib.Path(__file__).resolve().parent
FB = HERE.parent.parent                        # fernbedienung/
BUILD = FB / 'build'
OUT = BUILD / 'gehaeuse-v2.html'
PRINT = HERE / 'stl'

PARAMS = dict(W=76, WALL=2, R=3, HF=40, LS=68.35, TT=15,
              DISP_X=-14, sDisp=34.17, WIN_W=27.97, WIN_H=32.63, WIN_R=5, WIN_DY=1, FRONT_T=1,
              DH_DX=26, DH_DY=43, DH_SEAT=2.6, K_X=18, sK=33.17, HOLE_D=8,
              BAT_L=45, BAT_W=25, BAT_T=11, BAT_X0=4.9, BAT_Z0=17.0,
              HP_TOP=28, HP_T=1.6, HP_X0=-35.5, HP_X1=34.5, HP_Z0=2.5, HP_Z1=52.1,
              XIAO_X=-11.92, XIAO_L=22, XIAO_W=18, SW_X=18.5, SW_Y=40, SW_CW=10, SW_CH=15)
# Nur für die 3D-Ansicht (aus ../platine/MASSE.md: vorhandene 5 × 7-Platine)
BOARD = dict(
    posts=[[4.6, 14.39], [4.6, 47.41], [-33.5, 50.1], [32.5, 50.1], [32.5, 4.5], [-33.5, 4.5]],
    notches=[[-35.5, -33.3, 10.0, 21.0], [13.0, 25.0, 2.5, 4.5]],
    j=[  # Name, x0, x1, z0, z1, Höhe Buchse, Farbe
        ['J1 Display (JST-XH 8)', -28.02, -22.27, 10.67, 33.07, 7.0, 'f2f0ea'],
        ['J2 KY-040 (JST-XH 5)', 13.57, 28.47, 5.69, 11.44, 7.0, 'f2f0ea'],
        ['J3 Schalter (JST-XH 2)', -11.79, -4.39, 35.12, 40.87, 7.0, 'f2f0ea'],
        ['J4 Akku (JST 1,25)', -21.74, -14.80, 41.40, 45.80, 4.5, 'f2f0ea'],
        ['J5 XIAO-Akku (JST-XH 2)', -11.73, -5.98, 25.95, 33.35, 7.0, 'f2f0ea'],
    ],
    top=[  # Bauteile oben: x0, x1, z0, z1, Höhe, Farbe
        [-17.90, -13.56, 17.30, 21.64, 1.2, '1e7a46'], [-18.25, -8.13, 6.79, 9.29, 2.5, '3b7dd8'],
        [-3.01, 7.11, 32.19, 34.69, 2.5, '3b7dd8'], [17.31, 27.43, 27.11, 29.61, 2.5, '3b7dd8'],
        [-3.36, 2.38, 24.22, 27.42, 3.5, 'e8b23a'],
    ],
    j1pins=[[-24.62, 13.12 + 2.54*i] for i in range(8)],
    j2pins=[[16.02 + 2.54*i, 8.04] for i in range(5)],
    j3pins=[[-9.38, 38.52], [-6.84, 38.52]],
    j4pins=[[-17.00, 43.60], [-19.54, 43.60]],
    j5pins=[[-9.38, 30.90], [-9.38, 28.36]],
)


def scad(part, out):
    args = ['openscad', '--export-format', 'binstl', '-o', str(out)]
    for k, v in list(PARAMS.items()) + [('part', part)]:
        args += ['-D', f'{k}={json.dumps(v)}']
    subprocess.run(args + [str(HERE / 'gehaeuse.scad')], check=True, capture_output=True)
    return base64.b64encode(out.read_bytes()).decode()


def three_dir():
    if len(sys.argv) > 1:
        return pathlib.Path(sys.argv[1])
    cache = pathlib.Path(tempfile.gettempdir()) / 'three-0.170.0' / 'package'
    if not cache.exists():
        cache.parent.mkdir(parents=True, exist_ok=True)
        subprocess.run(['npm', 'pack', 'three@0.170.0'], cwd=cache.parent, check=True)
        with tarfile.open(cache.parent / 'three-0.170.0.tgz') as t:
            t.extractall(cache.parent, filter='data')
    return cache


def data_url(path):
    return 'data:text/javascript;base64,' + base64.b64encode(path.read_bytes()).decode()


def icons():
    out, key = {}, None
    for line in (FB / 'display' / 'icons.txt').read_text().splitlines():
        if line.startswith('#') or not line.strip():
            continue
        if '|' in line:
            key = line.split('|')[0].strip(); out[key] = []
        elif key:
            out[key].append(line.strip())
    return out


if __name__ == '__main__':
    t = three_dir()
    imap = {'imports': {
        'three': data_url(t / 'build' / 'three.module.min.js'),
        'three/addons/controls/OrbitControls.js': data_url(t / 'examples' / 'jsm' / 'controls' / 'OrbitControls.js'),
        'three/addons/loaders/STLLoader.js': data_url(t / 'examples' / 'jsm' / 'loaders' / 'STLLoader.js'),
        'three/addons/utils/BufferGeometryUtils.js': data_url(t / 'examples' / 'jsm' / 'utils' / 'BufferGeometryUtils.js'),
    }}
    BUILD.mkdir(parents=True, exist_ok=True); PRINT.mkdir(parents=True, exist_ok=True)
    stl = {k: scad(p, BUILD / f'v2b-ansicht-{k}.stl') for k, p in
           [('shell', 'shell'), ('lid', 'lid'), ('strap', 'strap'), ('board', 'board')]}
    for part, name in [('shell_print', 'gehaeuse'), ('lid_print', 'boden'), ('strap_print', 'akkubuegel')]:
        scad(part, PRINT / f'{name}.stl')
    src = (HERE / 'gehaeuse.src.html').read_text()
    src = (src.replace('/*IMPORTMAP*/', json.dumps(imap)).replace('/*ICONS*/{}', json.dumps(icons()))
              .replace('/*PARAMS*/{}', json.dumps(PARAMS)).replace('/*STL*/{}', json.dumps(stl))
              .replace('/*BOARD*/{}', json.dumps(BOARD)))
    OUT.write_text(src)
    print(OUT, f'{OUT.stat().st_size//1024} KB')
    print(PRINT, sorted(f.name for f in PRINT.glob('*.stl')))
