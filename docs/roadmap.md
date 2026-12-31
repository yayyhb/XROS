# Entwicklungsplan

## M0 · Gerät und Laufzeit prüfen

**Erster Arbeitsschritt** ist ein kleiner Test mit einer gut lesbaren Texttafel, einem Handzeiger und einer verschiebbaren senkrechten Fläche. Ohne Brille beginnt die Entwicklung mit simulierten Handaktionen. Eine Simulation zählt nicht als Hardwaretest.

1. Verfügbare Brille, PC-Grafikkarte, Betriebssystem, Verbindung, Laufzeit und Plugin-Version erfassen. HTC ist ein Kandidat aus dem Anwendungsszenario. Verfügbare Hardware ist noch offen.
2. In einer Testszene Handtracking und Durchsicht gleichzeitig starten. Bei fehlender Durchsicht denselben Ablauf in VR testen. Fehlende Berechtigungen und Trackingverlust protokollieren.
3. Ein echtes freigegebenes Fenster einbinden. Code in mehreren Schriftgrößen aus Sitzposition lesen, scrollen und die Fläche dabei verschieben. Bildqualität und Verzögerung dokumentieren.
4. Engine anhand dieses Versuchs auswählen. Ausschlaggebend sind verfügbare Gerätepfade, Zugriff auf Fensterbilder, Lesbarkeit, Bildzeiten und Aufwand für eine zweite Plattform.

**Ergebnis** ist ein reproduzierbares Geräteprofil mit belegten Fähigkeiten, Einschränkungen und einer begründeten Entscheidung für die erste Implementierung.

## M1 · Zwei echte Fenster an einer Wand

| Abnahmetest | Erfolgskriterium |
|---|---|
| Aufbau im Sitzen | Zwei einzeln freigegebene Fenster lassen sich ohne VR-Controller platzieren, vergrößern, drehen und zurückholen |
| Laufender Inhalt | Eine sichtbare Stoppuhr läuft während des Verschiebens weiter. Beim Loslassen ist der aktuelle Stand sichtbar |
| Fokus | Zehn abwechselnde Rahmenaktionen erzeugen keinen Klick im darunterliegenden Fenster |
| Trackingverlust | Hand beim Ziehen verdecken. Die letzte bestätigte Position bleibt erhalten, kein unbeabsichtigter Klick |
| Neustart | Nach erneuter Freigabe und gegebenenfalls manueller Wandausrichtung stimmen Reihenfolge, Größen und relative Abstände |
| Funktionsausfall | Bei deaktivierter Ebenenerkennung funktioniert die manuelle Wand, ohne Durchsicht die virtuelle Wand |
| Widerruf | Freigabe eines Fensters beenden. Sein Bild verschwindet, das zweite Fenster bleibt bedienbar |

M1 umfasst die Bedienung der räumlichen Oberfläche. Für Texteingabe und Arbeit in den Anwendungen bleiben zunächst die vorhandenen PC-Eingabegeräte zuständig.

## M2 · Arbeiten und Geräte wechseln

- Mausklicks und Scrollen per Hand nur an eine freigegebene, fokussierte Testanwendung weitergeben. Koordinaten bei Fensterskalierung, mehreren Monitoren und unterschiedlicher Pixeldichte testen.
- Arbeitsbereiche „Büro“ und „Wohnzimmer“ wechseln. Eine laufende VM und ein Build müssen den Wechsel überstehen. Keine Eingaben an verborgene Fenster.
- M1 auf einem Gerät eines zweiten Herstellers wiederholen. Layout ohne herstellerspezifische Daten übertragen, Quellen neu freigeben. Unterschiede je Betriebsart veröffentlichen.

## M3 · Mehr Flächen und eigenständige Brillen

- Mit 1, 2, 4 und 8 Fenstern testen. Pro Stufe GPU-Speicher, Bildzeiten der XR-Ansicht, Alter der Fensterbilder und Lesbarkeit erfassen. Fokusfenster bevorzugen, verdeckte Flächen drosseln. Die erste unbrauchbare Stufe dokumentieren.
- PC-Quelle und Brille trennen. Lokale Übertragung mit Verbindungsabbruch und Wiederanmeldung testen. Gaming zusätzlich auf Eingabeverzögerung und Audio-Bild-Versatz prüfen.
- Weitere Quellenadapter für Linux und macOS sowie Clients für optische AR und visionOS nach verfügbarer Testhardware priorisieren.

## Testprotokoll je Kombination

| Gerät und Betriebsart | OS, Runtime, Engine, Plugin | Hände / Durchsicht / Wände / Anker | M1-Ergebnisse | Messwerte und Einschränkungen |
|---|---|---|---|---|
| Noch kein Hardwaretest | offen | ungeprüft | offen | offen |

Je Fähigkeit zwischen „dokumentiert“, „im Test bestätigt“, „eingeschränkt“, „nicht verfügbar“ und „ungeprüft“ unterscheiden. Ein bestandener PC-Test gilt nicht automatisch für den Standalone-Betrieb.
