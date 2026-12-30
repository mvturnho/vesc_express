# Acceptatietest op de fiets

Testlijst voor VESC Express met KT-bridge en Veria BMS, de eBikeDash-app en een companion display.
Werk de delen op volgorde af. Noteer per punt: goed, fout of niet getest, met wat je zag.

**Stop direct** en haal de KT-aftakking los als het originele display hapert of een fout toont, als het assistniveau vanzelf
verandert, of als de motor anders reageert dan zonder Express.

## A. Zonder KT-draden

Op 30-12-2026 meldde de gebruiker dat app, Express en C6-display samenwerken zonder KT-draden. De punten hieronder zijn
niet afzonderlijk gemeld.

| # | Doe | Verwacht |
|---|---|---|
| A1 | Verbind de app met de Express | Cockpit toont "BLE · KT", "Geen actuele Kunteng-gegevens" en "KT-ASSIST —" zonder knoppen |
| A2 | Open Diagnose › BLE › Telemetrie | "KUNTENG (KT) · ALLEEN-LEZEN", beide lijnen "niets ontvangen" |
| A3 | Open het dashboard op het display | "Geen Kunteng-data"; aanraken doet niets met de motor |
| A4 | Haal de voeding van de Express en zet hem weer aan | De app verbindt opnieuw en herkent Kunteng weer |
| A5 | Zet bluetooth op de telefoon uit en weer aan | Als A4 |

## B. Meten en aansluiten

Fiets op een standaard, aangedreven wiel vrij.

| # | Doe | Verwacht |
|---|---|---|
| B1 | Meet beide KT-signaaldraden ten opzichte van massa, in rust en met het display aan | Noteer de waarden. Boven 5,5 V: niet aansluiten |
| B2 | Zoek de accu- of contactdraad van het display op en isoleer die | Hij raakt de Express of de buffer nergens |
| B3 | Bouw de aftakking: per lijn een kanaal van de SN74LVC2G17 (voeding 3,3 V), dan 1 kΩ, dan de pin | Controller → display op GPIO20 (RX), display → controller op GPIO21 (TX), massa gemeenschappelijk |
| B4 | Controleer de originele draden | Controller en display zijn nog rechtstreeks verbonden; de Express zit er niet tussen |

## C. Het originele display blijft de baas

| # | Doe | Verwacht |
|---|---|---|
| C1 | Express zonder voeding: bedien assist 0–5, licht en walk op het originele display | Alles werkt zoals zonder aftakking |
| C2 | Zet de Express aan terwijl het display aan staat | Geen hapering, geen fout |
| C3 | Herstart de Express drie keer (voeding eraf en erop) | Als C2 |
| C4 | Zet het originele display uit en aan met de Express aan | Als C2 |

## D. KT-gegevens

| # | Doe | Verwacht |
|---|---|---|
| D1 | Typ `kt_info` in de VESC Tool-terminal | Beide lijnen "fresh", `ok` loopt op, weinig of geen checksumfouten |
| D2 | Zet assist op 0 tot en met 5 | Cockpit, diagnose en companion display volgen het originele display |
| D3 | Houd walk ingedrukt | Overal "WALK"; op het companion display zonder "loslaten = stoppen" |
| D4 | Zet het licht aan en uit | Diagnose volgt |
| D5 | Rem | Alleen bij het lange frame: "REM" in de Cockpit. Bij het korte frame blijft rem "—" |
| D6 | Zet het originele display uit | Binnen enkele seconden "Geen actuele Kunteng-gegevens"; geen oude waarden en geen nullen |
| D7 | Bekijk snelheid, KT-vermogen en temperatuur | KT-snelheid en KT-vermogen zijn "—" in de diagnose; de Cockpit gebruikt GPS voor snelheid |

## E. Capture

Nodig om snelheid, stroom en motortemperatuur vrij te geven. Start in de VESC Tool-terminal `kt_capture 60` en bewaar de
hele uitvoer als tekst. Maak een aparte capture per situatie en noteer wat het originele display toont.

1. Stilstand, assist 0, daarna 1 tot en met 5.
2. Wiel op een constante snelheid, met de snelheid op het originele display. Herhaal bij een tweede snelheid.
3. Wiel laten uitlopen tot stilstand.
4. Remmen, ook met draaiend wiel.
5. Licht aan en uit, walk aan en uit.

Noteer ook de wielomtrek in mm, de wielmaat in het display en de waarde van C11. Alleen aflezen, niet wijzigen.

## F. Veria BMS

| # | Doe | Verwacht |
|---|---|---|
| F1 | Sluit de BMS aan op de CAN-bus van de Express (500 kbit/s) | Spanning, stroom en laadniveau verschijnen in app en display |
| F2 | Vergelijk de spanning met een multimeter en met de som van de cellen in VESC Tool | Gelijk binnen de meetfout |
| F3 | Belast de motor met een stroomtang om de accudraad | Stroom klopt; ontladen is positief vermogen |
| F4 | Laad de accu | Stroom en vermogen zijn negatief |
| F5 | Haal de BMS los | Binnen ongeveer 15 s "—" |
| F6 | Zet de widget Accucellen (BMS) in de Cockpit en op een eigen pagina van het display | Cockpit: spanning per cel, vergelijk er een met een meting. Display: laadbalk en een staaf per cel, laagste amber |

De SOH-waarde is niet betrouwbaar en hoort niet bij deze test.

## G. Rit en opname

| # | Doe | Verwacht |
|---|---|---|
| G1 | Rijd een korte rit met opname | Snelheid en afstand van GPS; vermogen en accu van de BMS |
| G2 | Herhaal kort met bron "BLE-VESC" in de instellingen | Ook dan GPS, omdat Kunteng nog geen snelheid geeft |
| G3 | Onderbreek de BLE-verbinding tijdens de rit | De opname loopt door, zonder sprong in afstand |

## H. VESC blijft werken

| # | Doe | Verwacht |
|---|---|---|
| H1 | Verbind met een Express met standaardfirmware en een VESC op CAN | Cockpit, assist, WALK en CRUISE werken zoals voorheen |
| H2 | Verbind met een KT-Express met een VESC op CAN. Kies Instellingen › Fiets › Verbinding, scan en kies de VESC | De app wisselt pas na die keuze; er blijven geen KT-waarden staan |
| H3 | Kies daarna weer Kunteng | Bediening verdwijnt, geen VESC-waarden meer |
| H4 | Verbind opnieuw na H2 | De app kiest weer Kunteng |
| H5 | Gebruik een display met oude firmware bij Kunteng | Werkt, zonder assistniveau en zonder bediening |

Voer WALK en CRUISE alleen uit met een vrij wiel.

## Terug naar de vorige firmware

De Express-back-up van vóór de KT-build is een volledige kopie van 4 MB; zet die terug op adres 0. Haal eerst de KT-draden
los: die firmware kan GPIO21 als uitgang gebruiken. Haal daarna de voeding van het board, anders blijven GPIO20 en GPIO21
vergrendeld.
