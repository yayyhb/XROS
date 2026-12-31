# XOROS

**Extended Reality Operating System · Der Raum wird zur Arbeitsfläche.**

Im Büro hängt die IDE direkt über dem Schreibtisch. Links laufen drei VMs, rechts stehen Dokumentation und Logs. Mit einer Hand holst du ein Konfigurationsfenster zu dir. Abends wechselst du ins Wohnzimmer und ziehst das Spiel auf Wandgröße. Der Build läuft weiter.

XOROS ist eine räumliche Bedienoberfläche über bestehenden Betriebssystemen. Eine **Fläche** zeigt eine Quelle wie ein PC-Fenster. Ein **Arbeitsbereich** gruppiert Flächen, etwa für Entwicklung, Administration oder Gaming. Ein **Raum** gibt diesen Arbeitsbereichen einen physischen oder virtuellen Bezugspunkt.

## Leitlinien in Reihenfolge

1. **Möglichst viele Endgeräte erreichen.** VR, AR und MR teilen dieselben Arbeitsbereiche. Jede Funktion bekommt einen dokumentierten Weg für Geräte mit weniger Sensorik oder eine klare Angabe ihrer Grenzen.
2. **Ohne VR-Controller bedienen.** Hände steuern die Umgebung. Tastatur und Maus bleiben für Code und präzise Arbeit verfügbar. Auf Geräten ohne Handerkennung prüfen wir alternative Eingaben.
3. **Den Raum frei gestalten.** Jede Fläche lässt sich frei positionieren, drehen, skalieren und bei Bedarf an einer Wand ausrichten. Automatische Anordnung bleibt optional.
4. **Laufende Arbeit schützen.** Ein Fenster zu verschieben, zu verbergen oder aus XOROS zu entfernen darf weder ein Spiel beenden noch eine VM anhalten.

## Erster HTML-Prototyp

Das [XOROS-Elementstudio](web/index.html) lokal im Browser öffnen. Es benötigt keinen Server. Text und Typografie lassen sich live ändern. Die JavaScript-Animationen für SVG und Text lassen sich starten, pausieren und im Tempo verändern. Der Elementindex führt zu den Beispielen.

Abnahmekriterium ist mindestens ein Beispiel pro Elementtyp aus dem [HTML-Elementindex](https://html.spec.whatwg.org/multipage/indices.html) und pro HTML-Eingabetyp. Der Katalog umfasst 113 HTML-Elementnamen sowie SVG, MathML und eine eigene Web Component. Die 22 Eingabetypen werden zusätzlich geprüft. Strukturelemente, Metadaten und bedingt sichtbare Elemente werden im jeweiligen Kontext verwendet. Veraltete Tags sind ausgenommen.

Der Zähler prüft die Präsenz im DOM und die Erkennung der Eingabetypen. Er ersetzt keine Funktionsprüfung auf den Zielgeräten. Audio und Video werden lokal erzeugt. Das Video entsteht auf Knopfdruck aus dem Canvas.

HTML, CSS und JavaScript bilden den Rahmen für die einzelnen SVG-Elemente. Die geplante C++-Anbindung soll die Oberfläche mit dem Raum und den Geräten verbinden. Das Elementstudio läuft unabhängig von der Windows-Demo, die noch GDI verwendet.

## Erste Demonstration

Eine Person setzt die Brille auf, sieht den eigenen Schreibtisch und platziert zwei echte PC-Fenster an einer Wand. Sie verschiebt eines davon, während darin eine Uhr weiterläuft. Nach einem Neustart stellt sie die Anordnung wieder her. Auf einer reinen VR-Brille funktioniert derselbe Ablauf an einer virtuellen Wand.

## C++20-Prototyp

Die Windows-Demo simuliert eine Wand mit zwei 16:9-Flächen. Mit der Maus ziehen, per Mausrad die fokussierte Fläche skalieren, mit Esc den Griff abbrechen und mit R die Anordnung zurücksetzen. Die Uhr läuft während des Ziehens weiter. Die zweite Fläche zeigt statischen Beispieltext.

Der [Kern](include/xoros/workspace.hpp) verarbeitet Wandkoordinaten in Metern. Die [Windows-Demo](src/demo.cpp) übersetzt Mauspositionen in diese Koordinaten. Echte Fensteraufnahme, OpenXR und Handtracking stehen noch aus.

Für den Build mit CMake ab 3.20 und C++20-Compiler im Projektordner ausführen.

```powershell
cmake -S . -B build/cmake
cmake --build build/cmake --config Release
ctest --test-dir build/cmake -C Release --output-on-failure
```

Der Visual-Studio-Generator legt die Demo unter `build/cmake/Release/xoros_demo.exe` ab. Auf anderen Betriebssystemen wird nur der Kerntest gebaut.

- [Bedienung und Verhalten laufender Inhalte](docs/bedienung.md)
- [Architektur und Geräteunterstützung](docs/architektur.md)
- [SVG-Engine, Vorlagen und Cache](docs/svg-engine.md)
- [Entwicklungsplan und Abnahmetests](docs/roadmap.md)

