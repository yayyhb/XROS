# Bedienung im Raum

## Eine Anwendung bedienen

Eine Fensterfreigabe beginnt im Modus **Anordnen**. Unter **Komponenten → Raumansicht** lässt sich für jede live angezeigte Quelle separat **Bedienen** wählen. An dieser Fläche sind die Griffe zum Verschieben, Drehen und Skalieren dann ausgeblendet.

| Rahmen im Bedienmodus | Bedeutung | Nächste Aktion |
|---|---|---|
| Gelb | Die Fläche wartet auf Fokus | Im sichtbaren Fensterinhalt kurz greifen und loslassen. Die Anwendung erhält dabei keinen Klick. |
| Grün | Die Anwendung ist fokussiert | Kurz greifen und öffnen für einen Linksklick. Für Bildlauf geschlossen nach oben oder unten ziehen. |
| Rot | Windows hat den Fokuswechsel abgelehnt oder das Ziel ist ungültig | Status am PC lesen. Falls nötig die Anwendung am PC aktivieren und im Fensterinhalt erneut fokussieren. |

Ein kurzer Griff dauert höchstens 450 ms. Lumen merkt sich den Punkt beim Schließen der Finger. Nach einer deutlichen Bewegung, beim Verlassen der Fläche oder bei einem unterbrochenen Handsignal wird kein Klick ausgelöst. Bereits ausgeführte Scrollschritte bleiben wirksam.

Am Monitor gelten dieselben Fokusregeln für einen kurzen Linksklick in der Direct3D-Vorschau. Zum Scrollen das Mausrad benutzen. Bei einem Fokuswechsel kann das Quellfenster die Vorschau verdecken. Dann beide Fenster nebeneinander anordnen.

**Anordnen** beendet die Eingabefreigabe, während das Fensterbild live bleibt. **Freigabe beenden** entfernt auch das Livebild. Nach dem Minimieren oder einer Änderung der Bildgröße ist die Bedienung erneut zu aktivieren.

## Mit den Händen anordnen

Unter **Komponenten → Raumansicht → XR starten** erscheint der Status der OpenXR-Sitzung. Bei verfügbarem Handtracking die Hand vor den Körper halten. Den weißen Punkt mit der Mitte zwischen Daumen und Zeigefingerspitze führen. Die gedachte Linie von der Mitte zwischen den Augen durch die Fingerspitzen bestimmt das Ziel. Bei Überlagerung trifft sie die vorderste sichtbare Fläche an dieser Stelle.

1. **Zielen.** Daumen und Zeigefinger mindestens 35 mm öffnen. Die anvisierte Fläche bekommt einen weißen Rahmen. Kurze diagonale Striche markieren die Ecken. Seitlich zeigen senkrechte Striche die Drehgriffe an.
2. **Greifen.** Die Fingerspitzen auf höchstens 20 mm annähern. Ein gelber Rahmen bestätigt den Griff. Die Position beim Zugreifen bestimmt die Aktion für die gesamte Bewegung.
3. **Mit einer Hand bewegen.** Auf der freien Fläche oder dem Titel greifen, um die Position und Tiefe zu verändern. Eine Ecke nach außen ziehen vergrößert die Fläche um ihre Mitte. Den linken oder rechten Drehgriff in die Tiefe bewegen dreht diese Kante nach hinten. Die Drehung ist auf 40 Grad in beide Richtungen begrenzt.
4. **Mit zwei Händen bewegen.** Dieselbe Fläche an zwei Punkten greifen, die Hände dabei horizontal mindestens 6 cm auseinanderhalten. Bei blauem Rahmen die Hände spreizen, um die Fläche zu vergrößern. Durch Vor- und Zurückbewegen einer Hand ändert sich der Winkel. Beide Hände gemeinsam verschieben die Fläche.
5. **Bestätigen.** Daumen und Zeigefinger einer beteiligten Hand auf mindestens 35 mm öffnen. Die bestätigte Fläche erhält den Fokus und die Monitoransicht wird aktualisiert. Für die nächste Geste die Finger vor dem Greifen öffnen.

Geht eine benötigte Hand, die Kopfposition oder der Sitzungsfokus verloren, verwirft Lumen die Vorschau. Die letzte bestätigte Anordnung bleibt erhalten. Bei einem Konflikt hat eine neue Anordnung am PC Vorrang. Beim Wiederauftauchen einer geschlossenen Hand beginnt keine neue Geste. Die Abstände sind Startwerte für den Hardwaretest.

## Geplanter Ablauf vom leeren Zimmer zur ersten Arbeitsfläche

1. **Raum wählen.** Bei verfügbarer Durchsicht bleibt das Zimmer sichtbar. In VR erscheint ein ruhiger virtueller Raum. Ein jederzeit erreichbarer Befehl holt alle Flächen ins Blickfeld zurück.
2. **Wand festlegen.** Erkannte Wände werden als Vorschau angeboten. Ohne Erkennung erscheint eine senkrechte Rasterfläche vor der Person. Sie lässt sich aus sicherer Entfernung drehen und in der Tiefe verschieben, bis sie zur sichtbaren Wand passt. Die Person bestätigt die Ausrichtung. Es ist kein Berühren der Wand erforderlich.
3. **Quelle wählen.** Am PC wird ein Fenster ausdrücklich freigegeben. In Lumen erscheint es zunächst als Vorschau. Die Person greift den Rahmen und zieht ihn an die gewünschte Stelle. In Wandnähe zeigt eine Kontur, wo die Fläche einrasten würde.
4. **Arbeiten.** Nur die fokussierte Fläche kann Eingaben erhalten. Ein sichtbarer Rahmen zeigt das Ziel. Bei dichter Überlagerung erlaubt eine Übersicht die Auswahl verdeckter Fenster.
5. **Wechseln.** Ein Arbeitsbereich speichert Größe, Position, Orientierung und Gruppierung. Beim Wechsel bleiben Anwendungen aktiv. Nur der sichtbare Arbeitsbereich darf Eingaben erhalten.

## Weiterführender Gestenentwurf

| Absicht | Einhandbedienung | Rückmeldung |
|---|---|---|
| Zielen | Handstrahl auf ein Ziel richten | Ziel und Trefferpunkt leuchten auf |
| Fokussieren | Daumen und Zeigefinger kurz zusammenführen | Fokusrahmen wechselt, erster Kontakt bleibt in Lumen |
| Verschieben | Titelleiste greifen, halten und bewegen | Vorschau folgt der Hand, Loslassen bestätigt |
| Größe ändern | Eckgriff ziehen | Seitenverhältnis bleibt erhalten |
| Drehen oder Tiefe ändern | Griff am Rahmen wählen und ziehen | Vorschau mit Achse oder Abstand |
| Zurückholen | Handfläche nach oben, dann „Alle herholen“ wählen | Kompakte Übersicht vor der Person |

Beide Hände sollen gleichwertig bleiben. Systemgesten des jeweiligen Geräts haben Vorrang. Die Gestenbelegung wird pro Plattform erprobt.

**Fehlbedienung verhindern.** Während einer Rahmenaktion sollen keine Eingaben an eine Anwendung gelangen. Ein verlorenes Handsignal darf nie als Klick zählen. Für spätere Versionen ist eine Rückgängig-Funktion für bestätigte Layoutänderungen vorgesehen.

## Was geschieht mit dem Inhalt beim Umräumen?

Die Position der Fläche und der Zustand der Anwendung sind unabhängig. Beim Ziehen ändert Lumen zunächst nur die Darstellung im Raum. So bleibt auch ein Fenster beweglich, dessen Inhalt sich überhaupt nicht pausieren lässt.

| Quelle | Beim Verschieben | Beim Ausblenden |
|---|---|---|
| IDE, VM-Konsole, Terminal | Livebild beibehalten | Bildübertragung drosseln oder stoppen, Prozess weiterlaufen lassen |
| Pausierbares Video | Optional auf Wunsch über die Mediensteuerung pausieren | Nur eine von Lumen ausgelöste und bestätigte Pause automatisch aufheben, sofern sich der Zustand nicht zwischenzeitlich geändert hat |
| Livestream, Spiel, Überwachung | Livebild priorisieren, bei Bedarf Auflösung reduzieren | Auf fortlaufenden Inhalt hinweisen, bei Rückkehr zum aktuellen Bild springen |
| Unbekannte oder blockierte Quelle | Bei fehlendem Bild eine beschriftete Platzhalterfläche bewegen | Erneute Freigabe anbieten, Schutzmechanismen respektieren |

Ein Standbild trägt immer den Hinweis „Standbild“ mit Zeitpunkt und nimmt keine Eingaben an. Bei Verbindungsabbruch wird der Inhalt verdeckt. Audio wird separat geregelt. Das Ausblenden einer Fläche garantiert keine Stummschaltung der PC-Anwendung.
