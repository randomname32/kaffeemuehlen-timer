#!/usr/bin/env python3
"""Baut gehaeuse.html und die Druckdateien.

- Maße stehen in PARAMS (einzige Quelle für 3D-Ansicht und OpenSCAD).
- Druckdateien landen in stl/ (Gehäuse, Boden, Akkubügel, XIAO-Halter, Drehknopf, in Drucklage),
  Passproben in stl/testdrucke/ (nicht im Repo).
- gehaeuse.html bettet three.js (als data:-URL im Importmap), die STLs und die Symbole ein.

three.js wird per `npm pack three@0.170.0` geholt, falls kein Pfad angegeben ist.
Aufruf: python3 build.py [PFAD/zu/three/package]
"""
import base64, json, pathlib, subprocess, sys, tarfile, tempfile

HERE = pathlib.Path(__file__).resolve().parent
BUILD = HERE.parent / 'build'
OUT = BUILD / 'gehaeuse.html'
FINAL = HERE / 'stl'
TEST = HERE / 'stl' / 'testdrucke'

PARAMS = dict(W=76, WALL=2, R=3, HF=40, LS=68.35, TT=15,             # in allen 3 Richtungen 1 cm größer (vorher 66 / 30 / 58)
              DISP_X=-14, sDisp=34.17, WIN_W=27.97, WIN_H=32.63, WIN_R=5, WIN_DY=1, FRONT_T=1,
              DH_DX=26, DH_DY=43, DH_SEAT=2.6, K_X=18, sK=21.17, HOLE_D=8,
              BAT_L=45, BAT_W=25, BAT_T=11, BAT_X0=-25, BAT_Z0=7,
              XIAO_X=15, XIAO_L=22, XIAO_W=18, XIAO_T=1.2, XIAO_YB=6, SW_X=18, sSW=52.17, SW_HOLE=6)


def scad(part, out, over={}):
    args = ['openscad', '--export-format', 'binstl', '-o', str(out)]
    for k, v in list({**PARAMS, **over}.items()) + [('part', part)]:
        args += ['-D', f'{k}={json.dumps(v)}']
    subprocess.run(args + [str(HERE / 'gehaeuse.scad')], check=True, capture_output=True)
    return base64.b64encode(out.read_bytes()).decode()

def plain(scadfile, out, *defs):
    args = ['openscad', '--export-format', 'binstl', '-o', str(out)]
    for d in defs:
        args += ['-D', d]
    subprocess.run(args + [str(HERE / scadfile)], check=True, capture_output=True)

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
    for line in (HERE.parent / 'display' / 'icons.txt').read_text().splitlines():
        if line.startswith('#') or not line.strip():
            continue
        if '|' in line:
            key = line.split('|')[0].strip(); out[key] = []
        elif key:
            out[key].append(line.strip())
    return out

t = three_dir()
imap = {'imports': {
    'three': data_url(t / 'build' / 'three.module.min.js'),
    'three/addons/controls/OrbitControls.js': data_url(t / 'examples' / 'jsm' / 'controls' / 'OrbitControls.js'),
    'three/addons/loaders/STLLoader.js': data_url(t / 'examples' / 'jsm' / 'loaders' / 'STLLoader.js'),
    'three/addons/utils/BufferGeometryUtils.js': data_url(t / 'examples' / 'jsm' / 'utils' / 'BufferGeometryUtils.js'),
}}
for d in (BUILD, FINAL, TEST):
    if d is None: continue
    d.mkdir(parents=True, exist_ok=True)
stl = {'shell': scad('shell', BUILD / 'ansicht-gehaeuse.stl'), 'lid': scad('lid', BUILD / 'ansicht-boden.stl'),
       'strap': scad('strap', BUILD / 'ansicht-buegel.stl'), 'xclamp': scad('xclamp', BUILD / 'ansicht-xiao-halter.stl'),
       'perf': scad('perfboard', BUILD / 'ansicht-lochraster.stl')}
for part, name in [('shell_print', 'gehaeuse'), ('lid_print', 'boden'), ('strap_print', 'akkubuegel'), ('xclamp_print', 'xiao-halter')]:
    scad(part, FINAL / f'{name}.stl')                    # Drucklage: liegt mit der richtigen Seite auf dem Bett
plain('knopf.scad', FINAL / 'drehknopf.stl', 'SHAFT="D"')
# Passproben: Oberseite mit Drehgeber und Schalter, XIAO-Sitz, dazu die Einzeltests aus testdrucke/.
if TEST:
    scad('top_test', TEST / '6-oberseite.stl')
    scad('xiao_test', TEST / '7-xiao-sitz-6-varianten.stl')
    for f in sorted((HERE / 'testdrucke').glob('*.scad')):
        plain(f'testdrucke/{f.name}', TEST / f'{f.stem}.stl')
src = (HERE / 'gehaeuse.src.html').read_text()
src = (src.replace('/*IMPORTMAP*/', json.dumps(imap)).replace('/*ICONS*/{}', json.dumps(icons()))
          .replace('/*PARAMS*/{}', json.dumps(PARAMS)).replace('/*STL*/{}', json.dumps(stl)))
OUT.write_text(src)
print(OUT, f'{OUT.stat().st_size//1024} KB')
for d in (FINAL, TEST):
    if d is None: continue
    print(d, sorted(f.name for f in d.glob('*.stl')))
