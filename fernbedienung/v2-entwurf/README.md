# Entwurf v2 (nicht gebaut)

Die gebaute Fernbedienung (v1) ist frei verdrahtet: Kabel direkt an den XIAO gelötet, dazu die kleine
Kleinteile-Platine. v2 ersetzt das durch eine Hauptplatine auf Lochraster 5 × 7 cm, an die alle Teile
gesteckt werden (JST-Stecker), und ein passendes Gehäuse. Ziel: leichter zusammenbauen und reparieren.

Stand: geplant und als 3D-Modell geprüft, noch nicht gedruckt oder gelötet. Die Firmware braucht
für v2 eine andere Pinbelegung (`platine/pinbelegung.md`).

| Ordner | Inhalt |
|---|---|
| [`platine/`](platine/) | Bestückung und Verdrahtung der Hauptplatine, automatisch platziert und geroutet. Ergebnis: [`platine/bauplan.png`](platine/bauplan.png), Maße für das Gehäuse in `platine/MASSE.md`. |
| [`gehaeuse/`](gehaeuse/) | Gehäuse wie v1, 1 cm größer, Oberseite 15° geneigt, Platine waagrecht auf Säulen, Display per Kabel. `python3 gehaeuse/build.py` → `../build/gehaeuse-v2.html` (3D-Ansicht) und `gehaeuse/stl/`. |

Reihenfolge beim Ändern: erst `platine/` (schreibt `MASSE.md`), dann die Werte daraus in
`gehaeuse/build.py` übernehmen und das Gehäuse neu bauen.
