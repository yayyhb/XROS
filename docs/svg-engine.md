# SVG-Engine

## Phase 3 · Web-Cache und Messwerte

Der [zentrale Cache](../web/cache.js) verwaltet die geparsten Vorlagen der Web Components. Pro Vorlage gibt es eine Tabelle aktiver Varianten. Der Schlüssel besteht aus den Parameterwerten in Schemareihenfolge. Hexfarben werden dafür kleingeschrieben. Identische Varianten teilen sich die aufgelösten Texte und Attributwerte. Der konkrete SVG-Baum und die Animation bleiben pro Instanz unabhängig.

Beim Ändern erwirbt die Instanz zuerst die neue Variante. Nach der Aktualisierung gibt sie die vorherige frei. Beim Entfernen verschwindet jede ungenutzte Variante sofort aus der Tabelle, beim letzten Nutzer auch die geparste Vorlage. Die gebündelten Quelldaten, die Werte zum Wiedereinfügen und der Speicher der Web-Engine haben eine eigene Lebensdauer. Die Zähler beziehen sich nur auf verwaltete SVG-Komponenten. Ein leerer Cache bedeutet daher keinen sofortigen Rückgang des Prozessspeichers.

Der [Monitor](../web/monitor.js) aktualisiert die Zähler bei Änderungen. Der UI-Takt misst die Aufruffrequenz von `requestAnimationFrame` über mindestens eine Sekunde. Er erlaubt keine Aussage zur tatsächlichen Bildausgabe eines Headsets. Pausieren und Ausblenden des Dokuments stoppen die regelmäßigen Messungen.

Der Windows-Host liest alle zwei Sekunden auf Anfrage [PrivateUsage](https://learn.microsoft.com/en-us/windows/win32/api/psapi/ns-psapi-process_memory_counters_ex) für sich und die über [GetProcessInfos](https://learn.microsoft.com/en-us/microsoft-edge/webview2/reference/win32/icorewebview2environment8) ermittelten Prozesse. Der Monitor zeigt die Anzahl erfolgreich gemessener Prozesse neben der Gesamtzahl. Ein Strich bedeutet, dass kein Wert verfügbar ist. Diese Daten erfassen weder die genaue Größe des SVG-Caches noch den GPU-Speicher.

Der WebView2-Selbsttest wechselt die Balkenwerte tausendmal, prüft die Zusammenführung identischer Varianten und entfernt am Ende alle Komponenten. Alle drei Zähler müssen null sein.

### Native Vorschau und Texturcache

Die [Web-Anbindung](../web/preview.js) rasterisiert geänderte SVG-Zustände in WebView2 mit Canvas. Pro Durchlauf entsteht höchstens ein Bild je Fläche. WebView2 und C++ teilen bevorzugt einen [Speicherpuffer](https://learn.microsoft.com/en-us/microsoft-edge/webview2/reference/win32/icorewebview2sharedbuffer) mit drei festen RGBA-Bereichen. Der Host bestätigt die Übernahme pro Platz, bevor JavaScript den Bereich erneut beschreiben darf. Bei fehlender Unterstützung oder ausbleibender Bereitstellung wechselt die Vorschau auf Base64. Beide Wege verwenden für neue Bildinhalte CPU-Speicher. Die Vorschau zeigt feste Rastergrößen von 320 × 205 Pixeln für das Schild und 324 × 48 Pixeln je Balken. Eine direkte GPU-Übergabe geänderter Bildinhalte für kontinuierliches XR-Streaming steht noch aus.

Der [C++-Renderer](../src/preview.cpp) akzeptiert drei feste Plätze mit geprüften Pufferlängen. Bei gleicher Größe und identischen Pixeln teilen sich mehrere Plätze eine unveränderliche Direct3D-11-Textur. Der letzte freigegebene Platz entfernt auch die zugehörige CPU-Kopie. Das Fenster nutzt eine eigene DXGI-Swapchain. Bei fehlender Hardware kann WARP die Grafiksoftware auf der CPU ausführen.

Der RGBA-Zähler summiert Breite × Höhe × 4 pro eindeutiger Textur. Speicher für Zeilenausrichtung, Treiber und Fensterpuffer ist darin nicht enthalten. [DXGI QueryVideoMemoryInfo](https://learn.microsoft.com/en-us/windows/win32/api/dxgi1_4/nf-dxgi1_4-idxgiadapter3-queryvideomemoryinfo) liefert separat die lokale und nicht lokale Nutzung des Hostprozesses auf dem verwendeten Adapter. Diese Werte umfassen keine separaten WebView2-Prozesse.

Die native Schwebeanimation nutzt einen eigenen Direct3D-11-Shader. JavaScript sendet nur bei Zustandswechseln Abspielposition und Tempo. Die Vorschau berechnet die vertikale Bewegung mit einer monotonen Uhr und tastet die Textur linear ab. Der Hub beträgt fünf Pixel in einem Zyklus von 3,2 Sekunden bei einfachem Tempo. Die gepunktete Ausrichtungshilfe bleibt im Web-Editor. Weitere beliebige Web-Animationen werden nicht automatisch in Shader übersetzt.

Der Integrationstest bedient die Regler, prüft das Teilen, Trennen und erneute Teilen sowie die Freigabe aller Texturen. Er kopiert den zusammengesetzten Bildpuffer in eine auslesbare Textur und vergleicht alle drei Bereiche zeilenweise mit den übertragenen Pixeln. Er prüft die Pixel auch am höchsten Punkt der Animation und zählt Bilder und Uploads während des Abspielens. Ein zweiter Durchgang erzwingt WARP und Base64.

## Implementiert in Phase 2

Der [Generator](../tools/svggen.cpp) liest vertrauenswürdige Projektdateien. Pro Variable steht im Schema eine Zeile mit Namen und Typ. Unterstützt sind `number` mit Unter- und Obergrenze, `color` als #RRGGBB, `text` für Textknoten und `choice` für eine Liste zulässiger Werte. Namen beginnen mit einem ASCII-Großbuchstaben, danach sind Großbuchstaben, Ziffern und einzelne Unterstriche zwischen Wortteilen zulässig. Eine statische Vorlage benötigt ein leeres Schema. Der Generator prüft die Platzhalter und das Schema. Die XML-Prüfung erfolgt beim ersten Einfügen im Browser.

Die [Web-Komponente](../web/svg.js) teilt den geparsten SVG-Baum und die Zuordnung der Platzhalter. Jede Instanz erhält einen eigenen Klon im Shadow DOM. Das folgende Beispiel ändert nur den linken Balken, solange beide eingebunden sind.

```js
const left = document.querySelector('#svgLab xoros-volume');
left.setParams({volume_width_t: 40, fill_color_t: '#ffb454'});
left.setParams({volume_width_t: 65});
```

Unbekannte Felder und ungültige Werte lösen vor der Änderung einen TypeError aus. Beim Entfernen der letzten Instanz werden der geparste Baum und die Bindungen freigegeben. Die gebündelten Quelldaten bleiben wie das JavaScript im Dokument geladen. Die Regler behalten die letzten Parameter zum Wiedereinfügen. Die weiter unten beschriebene Szenen-API bleibt ein Entwurf.

### Raumschild

Die [zweite Vorlage](../examples/sign.svg) bindet denselben Namen an den sichtbaren Text und den SVG-Titel. Die Regel `FONT_FAMILY choice system-ui Georgia Consolas Arial` im [Schema](../examples/sign.schema) erzeugt die Auswahl für das Formular und begrenzt die zulässigen Werte. Ob die Schrift installiert ist, hängt vom Endgerät ab. Der Browser verwendet gegebenenfalls eine Ersatzschrift.

```js
const sign = document.querySelector('xoros-sign');
sign.setParams({
  room_name_t: 'Bibliothek',
  font_family_t: 'Georgia',
  font_style_t: 'italic',
  rotation_t: -8,
  scale_t: 0.9
});
```

Position, Drehung und Skalierung gelten innerhalb des SVG-Koordinatensystems. Die Animation bewegt eine übergeordnete Gruppe. Dadurch bleiben manuelle Änderungen beim Pausieren und Fortsetzen erhalten. Das Entfernen der Instanz beendet die Animation.

## HTML und JavaScript als Rahmen

Jede Lumen-Oberfläche besteht aus einem HTML-Dokument mit eingebetteten SVG-Elementen. Grundlage sind der [HTML Living Standard](https://html.spec.whatwg.org/multipage/custom-elements.html), modernes CSS und JavaScript als ES-Module. Neue Funktionen werden je Zielgerät auf Verfügbarkeit geprüft.

- HTML strukturiert Fenster, Gruppen, Beschriftungen und Bedienelemente. CSS regelt Layout, Größen und Themes innerhalb der Fläche.
- JavaScript verbindet die SVG-Vorlagen mit Daten und Ereignissen. Web Components kapseln wiederverwendbare Elemente. Jede Instanz erhält ihren eigenen SVG-Baum im Shadow DOM.
- C++ verwaltet die räumliche Szene, Geräte und Eingaben. Der Host übersetzt Handtreffer auf der Fläche in lokale Zeigerkoordinaten. JavaScript meldet fachliche Aktionen an C++ zurück.

Beispiel für die geplante Nutzung nach Registrierung der Komponente

```html
<xoros-volume id="speaker"></xoros-volume>
<script type="module">
  await customElements.whenDefined("xoros-volume");
  const speaker = document.getElementById("speaker");
  speaker.setParams({ volume_width_t: 72, fill_color_t: "#58EAC9" });
</script>
```

Die Feldnamen bleiben in JavaScript und C++ identisch. Für einen von C++ verwalteten Wert sendet die Oberfläche einen Änderungswunsch. C++ meldet den bestätigten Zustand mit Instanz-ID und Änderungsnummer zurück. Rein visuelle Effekte wie das Hervorheben eines Griffs bleiben lokal.

## Renderpfade

**Standardpfad im Web.** Beim Einfügen einer Komponente lädt Lumen die Vorlage in einen gemeinsamen Cache und erstellt eine Instanz als Inline-SVG. JavaScript aktualisiert die gebundenen Attribute und Textknoten über die [SVG-DOM-APIs](https://developer.mozilla.org/en-US/docs/Web/SVG/Guides/Scripting). Der Browser zeichnet die gesamte HTML-Fläche. Eine zusätzliche Rasterisierung jedes Elements mit LunaSVG entfällt. Für Windows ist [WebView2 mit Visual Hosting](https://learn.microsoft.com/microsoft-edge/webview2/concepts/windowed-vs-visual-hosting) ein Testkandidat. Die Übergabe der gerenderten Fläche an den XR-Renderer und ihre Latenz müssen separat erprobt werden.

**Cache im Web.** Beim Verbinden erhöht die Komponente die Nutzerzahl ihrer Vorlage. Beim Entfernen löst sie ihre Ereignisbindungen, beendet ausstehende Aktualisierungen und gibt ihre Referenz frei. Beim letzten Nutzer löscht Lumen den Vorlageneintrag. Browserinterne Ressourcen und GPU-Speicher verwaltet die Web-Engine selbst. Der unten beschriebene Texturcache gilt nur für den nativen Renderpfad.

**Optionaler nativer Renderpfad**

Für einzelne native Grafiken außerhalb der HTML-Oberfläche kommt [LunaSVG](https://github.com/sammycage/lunasvg) infrage. LunaSVG kann SVG aus dem Speicher laden, Elemente bearbeiten und Bitmaps erzeugen. Lumen lädt das Ergebnis als Textur in die jeweilige Grafik-API. Bei reiner Kopfbewegung, Verschiebung oder Drehung verwendet die Szene dieselbe Textur für beide Augen weiter. Ein laufendes PC-Fenster liefert seinen Bildinhalt separat.

Vor der Festlegung echte Assets auf korrekte Darstellung von Schriften, Verläufen, Masken und verwendeten Filtern prüfen. [resvg](https://github.com/linebender/resvg) mit C-API ist ein Vergleichskandidat für statische SVGs. Für die Auswahl zählen Bildtreue, Rasterzeit und Speicherverbrauch auf PC und Standalone-Gerät.

## Vorlagenvertrag

Statische Dateien bleiben unverändert. Variable Dateien beschreiben alle veränderlichen Werte durch Platzhalter der Form `[[ VAR ]]`. Die KI wählt den Namen nach der Funktion. Für neue Vorlagen verwenden wir Großbuchstaben mit Unterstrichen. Der Generator wandelt ASCII-Buchstaben in Kleinbuchstaben um und hängt immer `_t` an. Das Ergebnis ist ein C++-Datenfeld je Vorlage. Wiederholte Platzhalter greifen auf dasselbe Feld zu.

Beispiel für einen Lautstärkebalken in [volume.svg](../examples/volume.svg). Der feste Rahmen bleibt unverändert.

| Platzhalter | C++-Feld | Gültige Werte im Beispiel |
|---|---|---|
| `[[ VOLUME_WIDTH ]]` | `volume_width_t` | Endliche Zahl von 0 bis 100 in SVG-Einheiten |
| `[[ FILL_COLOR ]]` | `fill_color_t` | Farbe im Format #RRGGBB |

```cpp
struct VolumeParams {
    float volume_width_t;
    std::string fill_color_t;
};
VolumeParams speaker{72.0f, "#58EAC9"};
```

Beim Import die Vorlage einmal in feste Abschnitte und Variablen zerlegen. Namen, Typen und Wertebereiche vor dem Rendern prüfen. Fehlende Werte, Namenskollisionen nach der Umwandlung und unvollständige Platzhalter mit Datei und Fundstelle melden. Zahlen unabhängig von der Systemsprache mit Dezimalpunkt ausgeben. Texte und Attributwerte XML-gerecht maskieren. Keine ungeprüften XML-Fragmente einsetzen. Erst das aufgelöste SVG an LunaSVG übergeben.

## Variablen zur Laufzeit

Jede Instanz besitzt eigene, zur Laufzeit veränderbare Parameter. Ein Wertwechsel erfordert weder eine Änderung der SVG-Datei noch einen Neustart oder eine Neukompilierung. Der Generator legt Feldnamen und Typen fest. Die Anwendung liefert die aktuellen Werte, etwa aus Gesten, Sensoren oder dem Anwendungszustand.

Beispiel für die geplante C++-Schnittstelle

```cpp
auto left = scene.addVolume({72.0f, "#58EAC9"});
auto right = scene.addVolume({72.0f, "#58EAC9"});
auto next = left.params();
next.volume_width_t = 40.0f;
next.fill_color_t = "#FFB454";
left.setParams(next);
```

Die Engine prüft alle übergebenen Werte gemeinsam. Bei einem Fehler meldet sie das betroffene Feld und behält den letzten gültigen Zustand. Bei Erfolg aktualisiert sie alle Vorkommen der geänderten Platzhalter gemeinsam. Rechts bleiben Breite und Farbe unverändert.

Mehrere Änderungen vor dem nächsten Renderdurchlauf werden zusammengefasst. Bis die neue Textur bereitsteht, bleibt die bisherige sichtbar. Beim Wechsel wird die alte Referenz freigegeben. Eine fortlaufende Änderungsnummer je Instanz verhindert, dass ein verspätetes Ergebnis einen neueren Wert überschreibt. Das Entfernen der Instanz verwirft auch ausstehende Änderungen.

## Entwurf für einen erweiterten nativen Cache

Ein Element ist eine in die Szene eingefügte SVG-Instanz. Eine Quelldatei kann in vielen Instanzen vorkommen. Für die erste Version gilt eine ausgeblendete, weiterhin eingebundene Instanz als aktiv.

| Ebene | Schlüssel | Inhalt |
|---|---|---|
| Vorlage | Asset-ID und Inhaltsversion | Statisches SVG oder zerlegte Vorlage mit Parameterdefinitionen |
| Variante | Vorlagenschlüssel, normalisierte Werte in fester Reihenfolge, Rastergröße und Renderoptionen | Gerendertes Bild als Textur pro Grafikgerät |

Ein zentraler C++-Cache verwaltet beide Tabellen mit `std::unordered_map`. Jede eingebundene Instanz hält einen verschiebbaren RAII-Handle. Er erhöht beim Erwerb die Nutzungszähler und senkt sie bei Freigabe. Die Tabellen selbst zählen nicht als Nutzer.

1. **Einfügen.** Vorlage und Variante nachschlagen. Nur bei einem Fehltreffer laden oder rasterisieren. Gleiche laufende Renderaufträge zusammenfassen.
2. **Ändern.** Nur die betroffene Instanz wechselt die Variante. Unveränderte Parameter lösen keine Arbeit aus. Schnelle Änderungen je Bild bündeln. Für Skalierung feste Auflösungsstufen mit Schwellwerten verwenden.
3. **Entfernen.** Bei null Nutzern den jeweiligen Eintrag sofort aus der Tabelle löschen. Keine Wartefrist und kein Archiv alter Parameterwerte. Späte Renderresultate ohne gültige Anfrage verwerfen. Bereits eingereichte GPU-Arbeit darf die Textur bis zum Abschluss ihres letzten Frames behalten.

## Abnahmetest für die Implementierung

| Aktion bei gleicher Rastergröße und Farbe | Vorlagen | Varianten |
|---|---:|---:|
| Zwei Lautstärkebalken mit Wert 72 einfügen | 1 | 1 |
| Zweiten auf 40 ändern | 1 | 2 |
| Zweiten auf 41 ändern | 1 | 2 |
| Ersten entfernen | 1 | 1 |
| Zweiten entfernen | 0 | 0 |

Die Tabelle beschreibt den Zustand nach dem jeweiligen Texturwechsel. Zusätzlich prüfen, dass bei schnellen Änderungen von 40 auf 41 ein verspätetes Ergebnis für 40 den Wert 41 nicht ersetzt. Ein ungültiger Wert von 101 zusammen mit einer gültigen neuen Farbe muss beide bisherigen Werte unverändert lassen. Ein entfernter Eintrag muss nach Abschluss eines verspäteten Renderauftrags gelöscht bleiben. Für statische SVGs denselben Test ohne Parameterwechsel durchführen.
