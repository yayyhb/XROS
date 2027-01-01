# Lumen-Komponenten

Die Datei [components.js](../web/components.js) registriert die fünf Elemente ohne externe Bibliotheken. Sie lässt sich in einer lokalen HTML-Datei laden. Für die Bedienelemente genügt ein Browser mit Custom Elements, Shadow DOM und ResizeObserver. Das Elementstudio verbindet sie in [svg.js](../web/svg.js) mit den vorhandenen SVG-Instanzen.

## Beispiel

In einer HTML-Datei neben `components.js` lässt sich ein eigener Arbeitsbereich so anlegen.

```html
<script defer src="components.js"></script>
<lumen-workspace id="workspace">
  <lumen-window caption="Lesen">
    <lumen-slider id="scale" label="Schriftgröße" min="12" max="40"
                  value="20" unit="px"></lumen-slider>
    <lumen-menu id="ink" label="Textfarbe">
      <option value="#75f4d0">Minze</option>
      <option value="#a691ff">Lavendel</option>
    </lumen-menu>
    <p id="sampleText">Mein Raum</p>
    <lumen-button action="reset" primary>Zurücksetzen</lumen-button>
  </lumen-window>
</lumen-workspace>
<script>
document.addEventListener('DOMContentLoaded', () => {
  const desk = document.getElementById('workspace');
  const scale = document.getElementById('scale');
  const ink = document.getElementById('ink');
  const sample = document.getElementById('sampleText');
  function draw() {
    sample.style.fontSize = scale.value + 'px';
    sample.style.color = ink.value;
  }
  desk.addEventListener('lumen-input', draw);
  desk.addEventListener('lumen-action', event => {
    if (event.detail.action !== 'reset') return;
    scale.value = 20;
    ink.value = '#75f4d0';
    draw();
  });
  draw();
});
</script>
```

## Schnittstellen

| Element | Verwendung |
|---|---|
| `lumen-workspace` | Direkte Fensterkinder in `panels`. `reset()` stellt die Positionen wieder her und klappt alle Fenster auf. |
| `lumen-window` | `caption` setzt den Titel. `collapsed` klappt Inhalte ein. `moveTo(x,y)` bewegt das Fenster relativ zu seinem Platz im Raster in CSS-Pixeln. `position` liefert die begrenzten Koordinaten. |
| `lumen-button` | Beschriftung als Inhalt. `primary` hebt die Aktion hervor. `lumen-action` liefert `detail.action` aus dem Attribut `action`. |
| `lumen-slider` | `label`, `min`, `max`, `step`, `value` und `unit`. Der aktuelle Wert ist eine Zahl. |
| `lumen-menu` | `label`, optional `value` und direkte `option`-Kinder. Der aktuelle Wert ist eine Zeichenkette. |

Buttons, Regler und Menüs unterstützen `disabled`. Regler und Menüs melden Benutzereingaben über `lumen-input` und bestätigte Änderungen über `lumen-change` mit `detail.value`. Programmatische Zuweisungen an die Eigenschaft `value` lösen keine Eingabeereignisse aus. Alle Lumen-Ereignisse steigen im DOM auf und überqueren Shadow-DOM-Grenzen.

## Fensterverhalten

- Die Titelleiste lässt sich mit Maus, Stift oder Touch greifen. Bei Escape oder verlorenem Zeigerkontakt kehrt das Fenster zur Position vor dem Griff zurück. Nach dem Loslassen meldet `lumen-move` die Koordinaten in `detail.x` und `detail.y`.
- Mit Tab die Titelleiste fokussieren. Pfeiltasten bewegen um 8 Pixel, mit Umschalt um 32. Bis einschließlich 820 Pixel Ansichtsbreite ordnet das Raster die Fenster untereinander an und deaktiviert die freie Bewegung.
- Einklappen sendet `lumen-collapse` mit `detail.collapsed`. Dabei bleibt das SVG eingebunden. Erst „Entfernen“ trennt es vom Cache und von der nativen Vorschau.
- Im flachen Modus zeigt die Windows-Vorschau die SVG-Inhalte auf festen Texturplätzen. Im Raummodus projiziert sie die SVG-Balken auf zwei Flächen mit Tiefentest. Eine Verbindung der Fensterpositionen mit OpenXR ist noch offen.

Der Windows-Selbsttest prüft die Komponenten mit SVG-Cache, C++-Arbeitsfläche und Direct3D-Vorschau. Der Startbefehl steht in der [README](../README.md).

## Raumansicht

[spatial.js](../web/spatial.js) verwendet die vorhandenen Fenster und schaltet die Darstellung zwischen Raster und CSS-Perspektive um. In der Windows-App validiert der [C++-Kern](../include/xoros/workspace.hpp) beide Flächen gemeinsam. Der Host gibt den bestätigten Zustand zurück und übergibt ihn dem [Direct3D-Renderer](../src/preview.cpp). Reine Positionsänderungen brauchen keine neuen SVG-Texturen.

| Parameter | Einheit | Zulässiger Bereich |
|---|---|---|
| Horizontal | mm, positiv nach rechts | −1200 bis 1200 |
| Höhe | mm, positiv nach oben | −600 bis 600 |
| Tiefe | mm, positiv vom Raumursprung weg | 1500 bis 4000 |
| Drehung | Grad, positiver Wert dreht die rechte Kante nach hinten | −40 bis 40 |
| Fensterbreite | mm | 300 bis 3000 |

Der horizontale Blickwinkel beträgt 90 Grad bei einem Projektionsbereich von 2 zu 1. Die Kamera startet am Ursprung und blickt entlang der positiven Z-Achse. Der C++-Kern rechnet intern in Metern. Bei Überlappungen entscheidet im Direct3D-Fenster der Tiefenpuffer. Sehr große oder nahe Flächen können über den Rand hinausragen. Die Auswahlknöpfe und Regler bleiben außerhalb der Projektion erreichbar.

Das gespeicherte Layout liegt als versioniertes JSON unter `lumen.room.v1` im lokalen Speicher der jeweiligen Ansicht. Browser und Windows-App verwenden getrennte Speicher. Erneutes Speichern ersetzt den bisherigen Stand. Das Laden prüft die Werte vor der Übernahme. Gespeichert werden keine Bilder, Eingaben oder räumlichen Anker. Bei gesperrtem Speicher bleiben die Bedienelemente für die Sitzung nutzbar.

### Bewegliche Kamera

Die Kamera besitzt eine eigene Position und Orientierung. Ihr Zustand bleibt beim Laden oder Zurücksetzen der Fenster erhalten. Er wird beim Speichern der Fenster ausgelassen. Bei verdeckten Fenstern zuerst „Kamera zentrieren“ und bei Bedarf „Fenster anordnen“ verwenden.

| Kameraregler | Bereich | Positive Richtung |
|---|---|---|
| Seitlich | −1000 bis 1000 mm | rechts |
| Höhe | −600 bis 600 mm | oben |
| Vorwärts | −1000 bis 400 mm | entlang der Raumtiefe |
| Schwenken | −60 bis 60 Grad | rechts |
| Neigen | −40 bis 40 Grad | oben |
| Rollen | −30 bis 30 Grad | im Uhrzeigersinn |

„Kamera“ setzt den Fokus auf den Hintergrund. W/A/S/D bewegen in der horizontalen Blickrichtung, Q/E senken oder heben. Die Schrittweite beträgt 50 mm, mit Umschalt 150 mm. Pfeiltasten drehen um zwei Grad, R zentriert den Blick. Mit Fokus auf einer Titelleiste bewegen die Pfeiltasten weiterhin das Fenster. Escape verwirft eine laufende Ziehbewegung.

Der Host übernimmt eine gültige Kameraposition mit allen Winkeln in einer Nachricht. Der C++-Kern zieht die Position des Betrachters von den Weltkoordinaten der Fensterecken ab und transformiert sie in den Kameraraum. Die Webansicht verwendet die entsprechende CSS-Matrix. Beim Greifen ermittelt der inverse Blickstrahl den Treffpunkt auf der gedrehten Fläche. Danach bleibt die Raumtiefe des Treffpunkts beim Ziehen konstant.

Die Kamera ist eine monokulare Simulation für den Monitor. Die Wertebereiche begrenzen die manuelle Steuerung. Eine spätere OpenXR-Anbindung benötigt eigene Ansichten pro Auge und vom Gerät gelieferte Projektionen.
