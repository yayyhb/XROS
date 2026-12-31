# SVG-Engine

## Technologievorschlag

Für den ersten C++20-Prototyp verwenden wir [LunaSVG](https://github.com/sammycage/lunasvg) hinter einer kleinen Renderer-Schnittstelle. LunaSVG kann SVG aus dem Speicher laden, Elemente bearbeiten und Bitmaps erzeugen. XROS lädt das Ergebnis als Textur in die jeweilige Grafik-API. Bei reiner Kopfbewegung, Verschiebung oder Drehung verwendet die Szene dieselbe Textur für beide Augen weiter. Das SVG bestimmt die Grafik. Ein laufendes PC-Fenster liefert seinen Bildinhalt separat.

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

## Lebensdauer des Cache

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

Zusätzlich prüfen, dass ein entfernter Eintrag nach Abschluss eines verspäteten Renderauftrags gelöscht bleibt. Für statische SVGs denselben Test ohne Parameterwechsel durchführen.
