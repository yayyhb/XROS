# Architektur und Geräteunterstützung

## Entwurf

Der erste Versuch nutzt einen Windows-PC als Quelle und führt XOROS auf demselben PC aus. Die Brille erhält die XR-Ansicht über die jeweilige Laufzeit. So lässt sich zuerst die Lesbarkeit echter Fenster prüfen. Für eigenständige Brillen werden später Bilder und Eingaben zwischen PC und Brille übertragen.

| Baustein | Aufgabe | Grenze |
|---|---|---|
| Geräteadapter | Kopfpose, Hände, Systemgesten, Sicht auf den Raum, Ebenen und Anker abfragen | Nur hier liegen herstellerspezifische Aufrufe |
| Eingabe | Handdaten oder Systemaktionen in Auswählen, Greifen, Bewegen und Loslassen übersetzen | Liefert abstrakte Aktionen an den Kern |
| Raumverwaltung | Bezugssystem, Wandausrichtung, Einrasten und Wiederfinden des Raums | Unterstützt manuelle Kalibrierung ohne gespeicherte Anker |
| Arbeitsbereiche | Flächen, Gruppen, Fokus, Layoutwechsel und Rückgängig verwalten | Funktioniert mit simulierten Eingaben ohne Brille |
| Quellenadapter | Freigegebene Fenster als Bild liefern, verfügbare Steuerfunktionen melden | Aufnahme, Eingabe, Audio und Pause sind getrennte Fähigkeiten |
| Darstellung | Bilder auf Flächen zeichnen, Rahmen und Status anzeigen | Aktualisiert Kopfbewegungen unabhängig von neuen Fensterbildern |

**Erste technische Kandidaten** sind OpenXR für die XR-Sitzung und [Windows.Graphics.Capture](https://learn.microsoft.com/en-us/windows/apps/develop/media-authoring-processing/screen-capture) für einzeln ausgewählte Fenster. Die Aufnahme-API liefert Bilder. Die Bedienung fremder Anwendungen erfordert einen gesonderten Eingabepfad. Die Engine bleibt bis zum Gerätetest offen.

## Geräte nach Fähigkeiten auswählen

Bei jedem Start und nach einem Gerätewechsel werden vorhandene Schnittstellen, Berechtigungen und tatsächlich verfügbare Trackingdaten geprüft. Die [OpenXR-Spezifikation](https://registry.khronos.org/OpenXR/specs/1.1-khr/html/xrspec.html) beschreibt unter anderem optionales Handtracking. Eine vorhandene Erweiterung allein garantiert keine aktuell verfolgte Hand.

| Testkandidat | Geplanter Weg | Zuerst klären |
|---|---|---|
| HTC VIVE XR Elite, Focus Vision oder Focus 3 am PC | OpenXR, Handtracking, Durchsicht, manuelle Wand | Funktionieren Hände und Durchsicht gleichzeitig in der gewählten Laufzeit? |
| Dieselben Modelle im Standalone-Betrieb | Lokale XR-App mit PC als Fensterquelle | Vorbereitete Wandflächen abrufen und Übertragungsverzögerung messen |
| Meta Quest als zweite Herstellerfamilie | Gemeinsamen OpenXR-Pfad erproben | Welche Teile des ersten Adapters lassen sich unverändert nutzen? |
| Reine PC-VR-Brille | Virtuelle Wände, Hände falls vorhanden | Ohne Hände Kopfzeiger mit Verweilauswahl erproben |
| Optisch durchsichtige AR-Brille | Direkt sichtbare Umgebung, reduzierte Anordnung | Sichtfeld, Kontrast, verfügbare Eingabe und räumliches Tracking |
| Apple Vision Pro | Separaten visionOS-Adapter prüfen | Systeminteraktion und immersive Sitzung getrennt bewerten |
| Displaybrille ohne Positionsverfolgung | Kompakte, blickgebundene Ansicht | Keine ortsfeste Wand versprechen |

**Warum eine manuelle Wand schon im ersten Versuch nötig ist.** HTC dokumentiert [Handtracking](https://developer.vive.com/resources/openxr/unreal/unreal-tutorials/handtracking/) und [Passthrough](https://developer.vive.com/resources/openxr/unreal/unreal-tutorials/passthrough/?site=de) für PC-Streaming in Unreal. Die [Unity-Dokumentation zur Ebenenerkennung](https://developer.vive.com/resources/openxr/unity/tutorials/mixed-reality/plane-detection/) führt die drei genannten Modelle dafür nur im Standalone-Modus auf und verlangt zuvor definierte Wände. Diese Angaben gelten für die jeweiligen Plugins. Die Kombination muss in einer einzigen gewählten Umgebung getestet werden.

Bei visionOS setzt der direkte Zugriff auf ARKit-Daten laut [Apple](https://developer.apple.com/design/human-interface-guidelines/privacy/) einen Full Space voraus. Für Handtracking und Raumdaten sind Berechtigungen nötig. Der Kern soll daher auch mit Systemaktionen ohne rohe Handdaten arbeiten.

## Speicherung und Freigabe

- Lokal je Arbeitsbereich eine versionierte Layoutdatei speichern. Jede Fläche enthält Quellenreferenz, Bezugspunkt, relative Position in Metern, Rotation, Breite, Höhe und Gruppenzugehörigkeit. Keine Fensterbilder, Raumvideos oder Zugangsdaten speichern.
- Fehlt ein Anker nach dem Neustart, zuerst eine Vorschau zeigen und die Referenzwand neu ausrichten lassen. Alle relativen Abstände bleiben erhalten. Bei einem unbekannten Raum keine privaten Fenster automatisch einblenden.
- Ein Fenstertitel allein identifiziert keine freigegebene Anwendung. Nach einem Neustart Quellen erneut zuordnen und bestätigen. Beim Widerruf sofort Bild und Eingabe stoppen.
- Später für Netzwerkbetrieb Geräte explizit koppeln, Übertragung verschlüsseln und eine am PC erreichbare Trennfunktion vorsehen. Keine externe Verbindung für den ersten Versuch erforderlich, abgesehen von der lokalen Brillenanbindung.
