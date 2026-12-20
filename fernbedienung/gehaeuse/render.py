#!/usr/bin/env python3
"""Rendert die Bilder fürs README aus der 3D-Ansicht: ansicht-aussen.jpg und ansicht-innen.jpg.

Vorher build.py ausführen (erzeugt ../build/gehaeuse.html).
Braucht Playwright: pip install playwright pillow && playwright install chromium
"""
import io, pathlib
from PIL import Image
from playwright.sync_api import sync_playwright

HERE = pathlib.Path(__file__).resolve().parent
SRC = HERE.parent / 'build' / 'gehaeuse.html'
VIEW = 'persp: [160, 150, 210]'                    # Standardansicht: von rechts, dort verdeckt der Knopf das Display
VIEW_README = 'persp: [-122, 190, 226]'            # fürs README von links
CLIP = dict(x=350, y=195, width=700, height=640)

html = SRC.read_text()
assert VIEW in html, 'Standardansicht in gehaeuse.src.html geändert: VIEW hier anpassen'
html = html.replace(VIEW, VIEW_README)

with sync_playwright() as pw:
    browser = pw.chromium.launch(args=['--use-angle=swiftshader', '--enable-unsafe-swiftshader'])
    for name, case in (('ansicht-aussen', 'closed'), ('ansicht-innen', 'glass')):
        page = browser.new_page(viewport=dict(width=1400, height=1000), device_scale_factor=2)
        page.route('http://render.local/*', lambda r: r.fulfill(body=html, content_type='text/html; charset=utf-8'))
        page.goto(f'http://render.local/#case={case}')
        page.wait_for_function('window.__ready === true')
        page.add_style_tag(content='#ui, #info, #tip { display: none !important }')
        page.wait_for_timeout(1000)                # Kamera ausrollen lassen
        png = page.screenshot(clip=CLIP)
        img = Image.open(io.BytesIO(png)).convert('RGB').resize((1050, 960), Image.LANCZOS)
        img.save(HERE / f'{name}.jpg', quality=88, optimize=True)
        print(f'{name}.jpg', img.size, (HERE / f'{name}.jpg').stat().st_size // 1024, 'KB')
        page.close()
    browser.close()
