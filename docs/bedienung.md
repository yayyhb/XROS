# Bedienung im Raum

## Vom leeren Zimmer zur ersten Arbeitsfläche

1. **Raum wählen.** Bei verfügbarer Durchsicht bleibt das Zimmer sichtbar. In VR erscheint ein ruhiger virtueller Raum. Ein jederzeit erreichbarer Befehl holt alle Flächen ins Blickfeld zurück.
2. **Wand festlegen.** Erkannte Wände werden als Vorschau angeboten. Ohne Erkennung erscheint eine senkrechte Rasterfläche vor der Person. Sie lässt sich aus sicherer Entfernung drehen und in der Tiefe verschieben, bis sie zur sichtbaren Wand passt. Die Person bestätigt die Ausrichtung. Es ist kein Berühren der Wand erforderlich.
3. **Quelle wählen.** Am PC wird ein Fenster ausdrücklich freigegeben. In XOROS erscheint es zunächst als Vorschau. Die Person greift den Rahmen und zieht ihn an die gewünschte Stelle. In Wandnähe zeigt eine Kontur, wo die Fläche einrasten würde.
4. **Arbeiten.** Nur die fokussierte Fläche kann Eingaben erhalten. Ein sichtbarer Rahmen zeigt das Ziel. Bei dichter Überlagerung erlaubt eine Übersicht die Auswahl verdeckter Fenster.
5. **Wechseln.** Ein Arbeitsbereich speichert Größe, Position, Orientierung und Gruppierung. Beim Wechsel bleiben Anwendungen aktiv. Nur der sichtbare Arbeitsbereich darf Eingaben erhalten.

## Gestenentwurf für den ersten Test

| Absicht | Einhandbedienung | Rückmeldung |
|---|---|---|
| Zielen | Handstrahl auf ein Ziel richten | Ziel und Trefferpunkt leuchten auf |
| Fokussieren | Daumen und Zeigefinger kurz zusammenführen | Fokusrahmen wechselt, erster Kontakt bleibt in XOROS |
| Verschieben | Titelleiste greifen, halten und bewegen | Vorschau folgt der Hand, Loslassen bestätigt |
| Größe ändern | Eckgriff ziehen | Seitenverhältnis bleibt erhalten |
| Drehen oder Tiefe ändern | Griff am Rahmen wählen und ziehen | Vorschau mit Achse oder Abstand |
| Zurückholen | Handfläche nach oben, dann „Alle herholen“ wählen | Kompakte Übersicht vor der Person |

Alle Griffe spiegeln sich für die linke Hand. Eine Zweihandgeste zum Skalieren ist eine spätere Abkürzung. Systemgesten des jeweiligen Geräts haben Vorrang. Die Gestenbelegung wird pro Plattform erprobt.

**Fehlbedienung verhindern.** Während einer Rahmenaktion blockiert XOROS die Weitergabe an die Anwendung. Bei Trackingverlust bleibt die Vorschau kurz stehen. Ohne sichere Wiederaufnahme wird die Aktion verworfen und die letzte bestätigte Position wiederhergestellt. Ein verlorenes Handsignal zählt nie als Klick. Jede Layoutänderung lässt sich rückgängig machen.

## Was geschieht mit dem Inhalt beim Umräumen?

Die Position der Fläche und der Zustand der Anwendung sind unabhängig. Beim Ziehen ändert XOROS zunächst nur die Darstellung im Raum. So bleibt auch ein Fenster beweglich, dessen Inhalt sich überhaupt nicht pausieren lässt.

| Quelle | Beim Verschieben | Beim Ausblenden |
|---|---|---|
| IDE, VM-Konsole, Terminal | Livebild beibehalten | Bildübertragung drosseln oder stoppen, Prozess weiterlaufen lassen |
| Pausierbares Video | Optional auf Wunsch über die Mediensteuerung pausieren | Nur eine von XOROS ausgelöste und bestätigte Pause automatisch aufheben, sofern sich der Zustand nicht zwischenzeitlich geändert hat |
| Livestream, Spiel, Überwachung | Livebild priorisieren, bei Bedarf Auflösung reduzieren | Auf fortlaufenden Inhalt hinweisen, bei Rückkehr zum aktuellen Bild springen |
| Unbekannte oder blockierte Quelle | Bei fehlendem Bild eine beschriftete Platzhalterfläche bewegen | Erneute Freigabe anbieten, Schutzmechanismen respektieren |

Ein Standbild trägt immer den Hinweis „Standbild“ mit Zeitpunkt und nimmt keine Eingaben an. Bei Verbindungsabbruch wird der Inhalt verdeckt. Audio wird separat geregelt. Das Ausblenden einer Fläche garantiert keine Stummschaltung der PC-Anwendung.
