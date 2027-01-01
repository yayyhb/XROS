# Lumen

**Extended Reality Operating System · Der Raum wird zur Arbeitsfläche.**

Im Büro hängt die IDE direkt über dem Schreibtisch. Links laufen drei VMs, rechts stehen Dokumentation und Logs. Mit einer Hand holst du ein Konfigurationsfenster zu dir. Abends wechselst du ins Wohnzimmer und ziehst das Spiel auf Wandgröße. Der Build läuft weiter.

Lumen ist eine räumliche Bedienoberfläche über bestehenden Betriebssystemen. Eine **Fläche** zeigt eine Quelle wie ein PC-Fenster. Ein **Arbeitsbereich** gruppiert Flächen, etwa für Entwicklung, Administration oder Gaming. Ein **Raum** gibt diesen Arbeitsbereichen einen physischen oder virtuellen Bezugspunkt.

## Leitlinien in Reihenfolge

1. **Möglichst viele Endgeräte erreichen.** VR, AR und MR teilen dieselben Arbeitsbereiche. Jede Funktion bekommt einen dokumentierten Weg für Geräte mit weniger Sensorik oder eine klare Angabe ihrer Grenzen.
2. **Ohne VR-Controller bedienen.** Hände steuern die Umgebung. Tastatur und Maus bleiben für Code und präzise Arbeit verfügbar. Auf Geräten ohne Handerkennung prüfen wir alternative Eingaben.
3. **Den Raum frei gestalten.** Jede Fläche lässt sich frei positionieren, drehen, skalieren und bei Bedarf an einer Wand ausrichten. Automatische Anordnung bleibt optional.
4. **Laufende Arbeit schützen.** Ein Fenster zu verschieben, zu verbergen oder aus Lumen zu entfernen darf weder ein Spiel beenden noch eine VM anhalten.

## Phase 9 · Freigegebene Fenster bedienen

1. [Lumen starten](build/xoros.exe) und über **Komponenten → Raumansicht → Fenster wählen** ein Fenster freigeben. Die Freigabe zeigt zunächst nur das Bild.
2. Für die gewünschte Seite **Bedienen** wählen. Der gelbe Rahmen zeigt, dass diese Fläche zum Fokussieren bereit ist. Auf der anderen Seite kann weiterhin der Anordnungsmodus aktiv bleiben.
3. Im Fensterinhalt Daumen und Zeigefinger kurz schließen und wieder öffnen. Die erste Geste fokussiert das Fenster. Bei **grünem Rahmen** löst die nächste kurze Geste einen Linksklick aus.
4. Zum Scrollen die Finger geschlossen halten und nach oben oder unten ziehen. Beim Loslassen folgt kein Klick. Am Monitor lassen sich in der Direct3D-Vorschau die linke Maustaste und das Mausrad verwenden.
5. **Anordnen** schaltet die Weiterleitung wieder aus. Erst dann verschieben und skalieren die Handgesten diese Fläche. Auch bei Minimierung der Quelle, einer Größenänderung mit neuem Bildpuffer, dem Beenden der XR-Sitzung oder dem Ende der Freigabe erlischt die Eingabefreigabe.

**Bei rotem Rahmen** den Status in der Raumansicht prüfen. Windows kann den [Wechsel in den Vordergrund](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setforegroundwindow) ablehnen. In diesem Fall die Anwendung am PC aktivieren und im Fensterinhalt erneut fokussieren. Für den Monitortest Quellfenster und Direct3D-Vorschau nebeneinander anordnen.

Lumen sendet gezielte Windows-Mausnachrichten an den Clientbereich des freigegebenen Fensters oder an dessen untergeordnetes Steuerelement im selben Prozess. Der Desktopzeiger wird nicht versetzt. Titelleiste, Windows-Rahmen und schwarze Balken sind keine Eingabeziele. Anwendungen mit eigener Eingabeverarbeitung, separatem Rendererprozess oder höheren Berechtigungen können die Nachrichten ignorieren oder blockieren. Tastatureingaben, Rechtsklick und Drag-and-drop werden bisher nicht weitergeleitet.

**Tests** mit `build\pointer-test.exe` für Zielberechnung, Fokus, Gesten und Abbruch. Der optionale Aufruf `build\capture-test.exe --input` verwendet ausschließlich eigene Testfenster. Falls Windows den Vordergrundwechsel verweigert, prüft der Test die Ablehnung und simuliert den Fokus anschließend für das eigene Steuerelement. Das Protokoll unterscheidet beide Fälle.

## Phase 8 · Windows-Fenster als Livebild

1. [Lumen starten](build/xoros.exe) und **Komponenten → Raumansicht** wählen. Für die Brille am besten zuerst **XR starten** wählen, damit Lumen die passende Grafikkarte verwenden kann.
2. Unter **Links** oder **Rechts** auf **Fenster wählen** klicken. Ein geöffnetes, nicht minimiertes Anwendungsfenster markieren und **Freigeben** wählen. Wenn sich der Titel seit der Auswahl geändert hat, die Liste neu öffnen.
3. Die größere Direct3D-Vorschau zeigt das Fenster auf der gewählten Fläche. Bei aktiver XR-Sitzung erscheint es auch in der Brille. Den Vorgang für die andere Fläche wiederholen. Die Vorschau lässt sich verschieben und minimieren, um die Steuerung im Hauptfenster zu erreichen.
4. Die Flächen mit den Raumreglern oder Handgesten anordnen. **Freigabe beenden** stellt auf dieser Fläche das SVG wieder her. Die andere Quelle läuft weiter. Escape im Direct3D-Fenster, das Schließen der Vorschau und das Verlassen der Raumansicht beenden beide Freigaben. **XR beenden** allein lässt die Monitorvorschau und ihre Freigaben weiterlaufen.

Die Aufnahme verwendet [Windows Graphics Capture für einzelne Fenster](https://learn.microsoft.com/en-us/windows/win32/api/windows.graphics.capture.interop/nf-windows-graphics-capture-interop-igraphicscaptureiteminterop-createforwindow) ab Windows 10 Version 1903. Die Anwendung muss eine Aufnahme zulassen. Geschützte Inhalte können schwarz bleiben. Minimierte Quellfenster werden ausgeblendet. Die Darstellung erhält das Seitenverhältnis. Bei abweichenden Formaten bleiben dunkle Ränder.

Lumen überträgt das Bild lokal an Direct3D. Die HTML-Ansicht zeigt den Freigabestatus und behält die SVG-Regler. Fensterbilder und Freigaben werden nicht im gespeicherten Layout abgelegt. Audio bleibt bei der Anwendung. Die optionale Eingabefreigabe ist in Phase 9 beschrieben.

**Integrationstest unter Windows** mit `build\capture-test.exe` nach dem Build. Der Test erzeugt zwei eigene Farbfenster und prüft die Pixel auf beiden Direct3D-Flächen, Liveänderungen, Größenwechsel, Minimieren, Wiederherstellen, getrenntes Beenden und das Schließen einer Quelle. Der Test erfordert eine interaktive Windows-Sitzung und läuft separat. Der normale WebView2-Selbsttest verwendet eine leere Fensterauswahl.

## Phase 7 · Handgesten

Im [Windows-Host](build/xoros.exe) **Komponenten → Raumansicht → XR starten** wählen. Lumen prüft beim Sitzungsstart, ob die Brille über `XR_EXT_hand_tracking` eine oder beide Hände unterstützt. Ohne diese Funktion bleiben die Monitorsteuerung und die Stereoausgabe nutzbar.

Mit leicht geöffnetem Daumen und Zeigefinger auf eine der zwei SVG-Flächen zielen. Ein weißer Punkt zeigt den Treffer an. Beide Fingerspitzen zusammenführen und halten. Der Rahmen wird gelb.

| Wo greifen? | Bewegung | Wirkung |
|---|---|---|
| In der Mitte oder am Titel | Hand seitlich, nach oben oder in die Tiefe bewegen | Fläche verschieben |
| An einer diagonal markierten Ecke | Vom Zentrum weg oder zum Zentrum hin ziehen | Größe mit festem Seitenverhältnis ändern |
| Am kurzen Strich in der Mitte eines Seitenrands | Hand vor oder zurück bewegen | Fläche um die Hochachse drehen |
| Mit beiden Händen auf derselben Fläche | Abstand ändern oder eine Hand nach vorne bewegen | Größe und Drehung gemeinsam ändern. Der Rahmen wird blau |

Zum Bestätigen die Finger öffnen. Die Brille zeigt die Bewegung sofort, die Monitoransicht übernimmt das Ergebnis beim Loslassen. Mit **Anordnung speichern** lässt sich das bestätigte Layout sichern. Bei Trackingverlust verwirft Lumen die laufende Geste. Für freigegebene Fenster gilt diese Belegung im Modus **Anordnen**.

Die [Gestentests](tests/gestures.cpp) prüfen unter anderem verdeckte Flächen, unterbrochene Gesten und beide Handseiten. Der [OpenXR-Test](tests/xr_runtime.cpp) simuliert null bis zwei Handtracker. Der Grafiktest liest Rahmenfarben und Positionen aus dem Bildpuffer zurück. **Noch an einer echten Brille zu prüfen** sind Zielgenauigkeit, Greifabstände, Zittern und das Verhalten bei verdeckten Fingern. Details stehen in der [Bedienungsanleitung](docs/bedienung.md).

## Phase 6 · OpenXR unter Windows

Im [Windows-Host](build/xoros.exe) **Komponenten → Raumansicht → XR starten** wählen. Lumen fragt beim Start die aktive OpenXR-Laufzeit nach einer Brille und der benötigten Grafikkarte. Die Direct3D-Vorschau öffnet sich mit. Fehlt die Laufzeit oder die Brille, erscheint eine Meldung und die Monitoransicht bleibt bedienbar. Bei einem Grafikkartenkonflikt zuerst die Direct3D-Vorschau schließen und dann direkt „XR starten“ wählen.

Die Brille zeigt die zwei räumlichen Flächen mit ihren aktuellen SVG-Balken oder freigegebenen Fenstern. Die HTML-Bedienung bleibt am PC. Position, Drehung, Größe und Bildänderungen werden für beide Augen übernommen. Für die Brille gelten die gemeldeten Augenpositionen und Sichtfelder im lokalen OpenXR-Bezugsraum. Die Kameraregler wirken nur am Monitor. Ein gültiges Bild erfordert Position und Orientierung für beide Augen. **XR beenden** lässt die Monitorvorschau offen. Das Schließen der Vorschau oder Verlassen der Raumansicht beendet auch die XR-Sitzung.

Voraussetzungen für die Brille sind eine aktive OpenXR-Laufzeit mit Direct3D 11, zwei primäre Stereoansichten und ein kompatibles RGBA8- oder BGRA8-Format. Die Monitoransicht funktioniert auch ohne installierte XR-Laufzeit. Die automatische Erkennung realer Wände steht noch aus.

### Tests und Hardwareabnahme

- `build\xr-test.exe` simuliert eine OpenXR-Laufzeit mit echten D3D11-Bildpuffern auf WARP. Geprüft werden beide Augen, Trackingausfall, übersprungene Bilder, Stopp, Wiederanlauf und ein Verbindungsabbruch beim zweiten Auge.
- `build\xoros.exe --self-test --require-hardware` prüft zusätzlich zur Softwaredarstellung die PC-Grafikkarte. Mit zwei simulierten Augen bei 64 mm Abstand wird der Pixelversatz einer 1,8 m entfernten Fläche geprüft. Der Test startet keine Sitzung auf einer Brille. Der zusätzliche Schalter `--expect-no-xr` prüft auf einem Rechner ohne aktive Laufzeit die entsprechende Fehlermeldung.
- **Hardwareabnahme offen.** An einer Brille prüfen, ob beide Flächen beim Drehen und Verschieben des Kopfes im Raum bleiben. Die Balken am PC ändern, die Brille absetzen und wieder aufsetzen, die Verbindung trennen und erneut starten. Ergebnisse pro Gerät in der [Roadmap](docs/roadmap.md) festhalten.

## Phase 5 · Räumlicher Fenstermanager am Monitor

Im [Elementstudio unter Komponenten](web/index.html#components) **Raumansicht** wählen. Über „Links“ und „Rechts“ lässt sich auch ein verdecktes Fenster auswählen. An der Titelleiste ziehen oder die Pfeiltasten verwenden. Die fünf Regler steuern horizontale Position, Höhe, Abstand vom Blickpunkt, Drehung um die Hochachse und Breite. Die Fenster behalten das Seitenverhältnis 16 zu 9.

**Kamera** aktiviert die Blicksteuerung. Ziehen am freien Hintergrund schwenkt und neigt die Kamera. Mit Fokus auf dem Hintergrund bewegen W/A/S/D die Kamera in der horizontalen Blickrichtung, Q/E senken oder heben sie. Umschalt vergrößert den Schritt von 5 auf 15 cm. Die Pfeiltasten ändern die Blickrichtung. R oder „Kamera zentrieren“ setzt nur den Blickpunkt zurück. Die sechs Kameraregler erlauben zusätzlich eine präzise Einstellung einschließlich Rollen.

„Anordnung speichern“ sichert lokal beide Fensterpositionen, Abstände, Drehungen, Breiten und die Auswahl. „Anordnung laden“ holt diesen Stand zurück. „Fenster anordnen“ setzt nur die aktuelle Anordnung zurück. Die Inhaltswerte wie Balkenfarbe oder Füllstand bleiben davon unabhängig.

In der Windows-App öffnet **Direct3D öffnen** eine zweite Ansicht mit den beiden perspektivisch projizierten SVG-Balken. HTML-Bedienelemente bleiben im Hauptfenster. Der Browser kann dieselbe Anordnung ohne C++-Host simulieren. Die bewegliche Kamera simuliert einen einzelnen Blickpunkt.

## Phase 4 · Lumen-Komponenten

Im [Elementstudio unter Komponenten](web/index.html#components) steuern zwei Fenster jeweils einen SVG-Balken. Über die Titelleiste verschieben oder bei fokussierter Leiste die Pfeiltasten verwenden. Escape bricht einen laufenden Ziehvorgang ab. Auf schmalen Bildschirmen stehen die Fenster untereinander. „Fenster anordnen“ stellt das Layout wieder her, „Zurücksetzen“ nur Farbe und Breite im jeweiligen Fenster.

Die fünf [Web Components](docs/komponenten.md) sind einzeln wiederverwendbar. Die Windows-App verwendet dieselben Buttons für die C++-Arbeitsfläche. Die flache Anordnung gilt nur für die aktuelle Sitzung.

## Phase 3 · Cache und Ressourcenmonitor

Im [Elementstudio](web/index.html#svgLab) unter **SVG** teilen sich anfangs zwei Balken eine Variante. Zusammen mit dem Raumschild ergibt das zwei Vorlagen, zwei Varianten und drei Instanzen. Ändere die Farbe eines Balkens, um eine dritte Variante zu erzeugen. Entferne beide Balken und das Schild, um alle drei Zähler auf null zu bringen. Beim Wiedereinfügen bleiben die Einstellungen erhalten.

„Messung pausieren“ hält die Anzeige an. Die Cache-Verwaltung läuft weiter. Der UI-Takt misst JavaScript-Animationsaufrufe pro Sekunde. Die Windows-App zeigt zusätzlich den privaten Speicher der Host- und WebView2-Prozesse in MiB. Details stehen in der [SVG-Dokumentation](docs/svg-engine.md).

### Native Direct3D-Vorschau unter Windows

`build\xoros.exe` öffnen und **SVG → Native Vorschau öffnen** wählen. Das zweite Fenster zeigt oben das Raumschild und darunter den linken und rechten Balken. Text, Farben und Regler ändern die Vorschau. „Schweben starten“, Pause, Tempo und Zurücksetzen steuern beide Fenster. Die Vorschau bewegt die vorhandene Textur per Shader. Beim Schweben steigt die Bildzahl, während die Zahl der Uploads ohne weitere Änderungen gleich bleibt. Beim Schließen der Vorschau gibt der Host das Grafikgerät und die Texturen frei. Der direkte Browserstart bietet den nativen Modus nicht an.

Der Monitor zeigt aktive Flächen, gemeinsam genutzte Texturen, RGBA-Nutzdaten, Übertragungsweg, Bilder und Uploads seit dem Öffnen. Für geänderte SVGs nutzt Lumen bevorzugt einen gemeinsamen WebView2-Speicherpuffer und ersatzweise Base64. Die beiden DXGI-Werte beziehen sich auf den C++-Prozess. Bei fehlender Hardwarebeschleunigung versucht Lumen die Wiedergabe über den Software-Renderer WARP.

```powershell
Start-Process .\build\xoros.exe -ArgumentList '--self-test','--require-hardware' -Wait -PassThru | Select-Object ExitCode
```

Der normale Selbsttest erlaubt WARP als Ersatz. Die zusätzliche Option verlangt Hardware und die Abfrage beider DXGI-Speicherbereiche. Exitcode 9 bedeutet, dass diese Zusatzprüfung fehlgeschlagen ist.

## Phase 2 · SVG-Vorlagen ausprobieren

Im [Elementstudio](web/index.html#svgLab) oben **SVG** wählen. Das [Raumschild](examples/sign.svg) lässt sich beschriften, verschieben, drehen und skalieren. Schriftart, Stil, Größe, Gewicht und Farben ändern sich direkt in der Vorschau. „Schweben starten“ bewegt das Schild unabhängig von seiner eingestellten Position. „Zurücksetzen“ beendet die Animation und stellt die Vorgaben wieder her.

Beide Balken verwenden [volume.svg](examples/volume.svg). Breite und Farbe lassen sich getrennt ändern. Beide Balken entfernen, um die Anzeige für die Balkenvorlage auf null zu bringen. Einfügen stellt die letzten Werte wieder her. In `build\xoros.exe` setzt die C++-Vorgabe den linken Balken auf 40 Prozent und Orange. Die Regler sind eine Grafikdemo und ändern keine Systemlautstärke.

Der [C++-Generator](tools/svggen.cpp) erzeugt aus jeder SVG und ihrem Schema ([Balken](examples/volume.schema), [Schild](examples/sign.schema)) die C++-Felder und die JavaScript-Vorlagendaten. Der CMD-Build aktualisiert auch die Dateien unter `web/*.generated.js` für den direkten Browserstart. CMake schreibt die generierten Dateien ins Build-Verzeichnis. Nach Änderungen an Vorlage oder Schema neu bauen. Feldwerte ändern sich ohne Neubau.

Der Host-Selbsttest prüft nach den Flächenmaßen auch die SVG-Vorgabe, getrennte Werte, ungültige Eingaben und die Freigabe der letzten Instanz.

## Phase 1 · Elementstudio im Windows-Host

`build\xoros.exe` startet das lokale Elementstudio in WebView2. In der Zeile **Arbeitsfläche 01** ändern „Kleiner“ und „Größer“ die erste Fläche im C++-Arbeitsbereich. Die Miniatur und die Maße in Millimetern folgen der Antwort des Kerns. „Originalgröße“ stellt 1280 × 720 mm wieder her. Die eigenständige GDI-Wandsimulation läuft in einem getrennten Prozess und teilt diesen Zustand nicht.

Der [Host](src/host.cpp) akzeptiert von der lokalen Startseite die Nachrichten `state`, `grow`, `shrink`, `reset`, `volume-preset`, `memory` sowie die `room:`-, `gpu:`- und `motion:`-Befehle der Vorschau. Das [JavaScript-Modul](web/host.js) empfängt die Maße als JSON. Im normalen Browser bleibt die Host-Steuerung ausgeblendet. Die WebView2-Profile liegen in `%LOCALAPPDATA%\XOROS`.

### Build und Test unter Windows x64

Die [WebView2 Runtime](https://developer.microsoft.com/microsoft-edge/webview2/) muss vorhanden sein. Für den direkten Build wird Zig als C++-Compiler benötigt. Getestet mit Zig 0.14.1 im Verzeichnis `build\zig-x86_64-windows-0.14.1`, alternativ wird zig.exe aus dem Suchpfad verwendet. Die CMD-Datei lädt das [WebView2-SDK](https://www.nuget.org/packages/Microsoft.Web.WebView2/1.0.3537.50) und das [OpenXR-Paket](https://www.nuget.org/packages/OpenXR/1.1.47) einmalig, prüft die SHA-256-Werte, baut die EXE und führt die Kern- und Sitzungstests aus.

```powershell
.\build-host.cmd
Start-Process .\build\xoros.exe -ArgumentList '--self-test' -Wait -PassThru | Select-Object ExitCode
```

Der unsichtbare Integrationstest prüft unter anderem die Startmaße, Vergrößern, Verkleinern und Zurücksetzen. Exitcode 0 bedeutet Erfolg. Für den normalen Start die EXE ohne Argument öffnen. Der Ordner `web`, `WebView2Loader.dll` und `openxr_loader.dll` müssen neben der EXE bleiben. Nach Änderungen an den Webdateien erneut bauen.

Der Windows-Host verwendet eine eingebettete WebView2-Ansicht. Das Rendern der vollständigen HTML-Oberfläche für XR und Hosts für weitere Betriebssysteme sind noch offen.

## Erster HTML-Prototyp

Das [Lumen-Elementstudio](web/index.html) lokal im Browser öffnen. Es benötigt keinen Server. Text und Typografie lassen sich live ändern. Die JavaScript-Animationen für SVG und Text lassen sich starten, pausieren und im Tempo verändern. Der Elementindex führt zu den Beispielen.

Abnahmekriterium ist mindestens ein Beispiel pro Elementtyp aus dem [HTML-Elementindex](https://html.spec.whatwg.org/multipage/indices.html) und pro HTML-Eingabetyp. Der Katalog umfasst 113 HTML-Elementnamen sowie SVG, MathML und eine eigene Web Component. Die 22 Eingabetypen werden zusätzlich geprüft. Strukturelemente, Metadaten und bedingt sichtbare Elemente werden im jeweiligen Kontext verwendet. Veraltete Tags sind ausgenommen.

Der Zähler prüft die Präsenz im DOM und die Erkennung der Eingabetypen. Er ersetzt keine Funktionsprüfung auf den Zielgeräten. Audio und Video werden lokal erzeugt. Das Video entsteht auf Knopfdruck aus dem Canvas.

HTML, CSS und JavaScript bilden den Rahmen für die einzelnen SVG-Elemente. Die Verbindung mit dem C++-Arbeitsbereich erfolgt im Windows-Host.

## Erste Demonstration

Eine Person setzt die Brille auf, sieht den eigenen Schreibtisch und platziert zwei echte PC-Fenster an einer Wand. Sie verschiebt eines davon, während darin eine Uhr weiterläuft. Nach einem Neustart stellt sie die Anordnung wieder her. Auf einer reinen VR-Brille funktioniert derselbe Ablauf an einer virtuellen Wand.

## C++20-Prototyp

Die Windows-Demo simuliert eine Wand mit zwei 16:9-Flächen. Mit der Maus ziehen, per Mausrad die fokussierte Fläche skalieren, mit Esc den Griff abbrechen und mit R die Anordnung zurücksetzen. Die Uhr läuft während des Ziehens weiter. Die zweite Fläche zeigt statischen Beispieltext.

Der [Kern](include/xoros/workspace.hpp) verarbeitet Wandkoordinaten in Metern. Die separate [Windows-Demo](src/demo.cpp) übersetzt Mauspositionen in diese Koordinaten. OpenXR ist im WebView2-Host integriert.

Für den Build mit CMake ab 3.20 und C++20-Compiler im Projektordner ausführen.

```powershell
# Nur unter Windows vor der ersten Konfiguration
.\prepare-webview.cmd
.\prepare-openxr.cmd
cmake -S . -B build/cmake
cmake --build build/cmake --config Release
ctest --test-dir build/cmake -C Release --output-on-failure
```

Der Visual-Studio-Generator legt die Demo unter `build/cmake/Release/xoros_demo.exe` ab. Auf anderen Betriebssystemen wird nur der Kerntest gebaut.

- [Bedienung und Verhalten laufender Inhalte](docs/bedienung.md)
- [Architektur und Geräteunterstützung](docs/architektur.md)
- [SVG-Engine, Vorlagen und Cache](docs/svg-engine.md)
- [Entwicklungsplan und Abnahmetests](docs/roadmap.md)
