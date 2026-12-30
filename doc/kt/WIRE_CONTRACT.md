# KT-bridge wirecontract, versie 1

Dit bestand staat gelijkluidend in `vescexpress-kt/doc/kt/` en `eBikeDash/docs/kt/`. Wijzig beide tegelijk.
Status: vastgesteld in fase 1 (30-12-2026), nog niet geïmplementeerd. Wat nog niet op hardware is bevestigd staat in §6.

## 1. Transport

Bestaande VESC BLE GATT (Nordic UART) en bestaande VESC-framing en CRC16. Geen nieuwe service of characteristic.
Alle getallen op deze verbinding zijn big-endian, zoals in upstream `buffer.c`.
Alleen een build met de KT-bridge aan (Kconfig, standaard uit) onderschept de opdrachten hieronder.

| Opdracht | KT-build | Build zonder KT |
|---|---|---|
| `COMM_FW_VERSION` (0) | ongewijzigd: echte Express-identiteit | idem |
| `COMM_GET_VALUES` (4), `COMM_GET_VALUES_SETUP` (47) | geen antwoord, zoals upstream Express | idem |
| `COMM_GET_VALUES_SELECTIVE` (50), `…SETUP_SELECTIVE` (51) | §3 | geen antwoord |
| `COMM_CUSTOM_APP_DATA` (36) met prefix `EKTB` | §2 | gaat naar appdata/LispBM |
| `COMM_CUSTOM_APP_DATA` zonder die prefix | ongewijzigd naar appdata/LispBM | idem |
| Alle overige opdrachten, ook `COMM_PING_CAN` en `COMM_FORWARD_CAN` | ongewijzigd | idem |

Antwoorden gaan altijd via de `reply_func` van het ontvangen pakket. Er zijn geen ongevraagde berichten.
Geen enkele opdracht leidt tot een schrijfactie naar een KT-lijn.

## 2. KT-metadata in COMM_CUSTOM_APP_DATA

Offsets tellen vanaf de eerste byte ná de command-byte 36.

### Kop (8 bytes, vraag en antwoord)

| Offset | Type | Veld |
|---:|---|---|
| 0 | 4 B | magic `45 4B 54 42` (`EKTB`) |
| 4 | u8 | contractversie, `1` |
| 5 | u8 | opcode |
| 6 | u16 | correlatie-ID, gekozen door de vrager en ongewijzigd teruggegeven |

| Opcode | Vraag | Antwoord |
|---|---|---|
| INFO | `0x01`, 8 B | `0x81`, 25 B |
| STATUS | `0x02`, 8 B | `0x82`, 62 B |

Een antwoord heeft bit 7 van de opcode gezet. Een LispBM-echo van de vraag telt daardoor niet als KT-bridge.

Byte 8 van elk antwoord is het resultaat: `0` ok, `1` onbekende opcode, `2` verkeerde lengte, `3` versie niet ondersteund.
Bij een resultaat ≠ 0 eindigt het antwoord na byte 8 (9 B); byte 4 is dan de hoogste versie die de bridge kent.
Een pakket met de juiste magic maar korter dan 8 B wordt zonder antwoord weggegooid.
Opcodes met bit 7 in een vraag worden eveneens weggegooid.
Latere uitbreidingen komen achteraan: een lezer accepteert langere antwoorden en negeert de extra bytes.

### INFO-antwoord (`0x81`)

| Offset | Type | Veld |
|---:|---|---|
| 8 | u8 | resultaat |
| 9 | u8 | bron: `0` onbekend, `1` VESC_CAN (gereserveerd), `2` KUNTENG_UART |
| 10 | u8 | vlaggen: bit 0 alleen-lezen (altijd 1), bit 1 controller-RX geopend, bit 2 display-RX geopend |
| 11 | u32 | ondersteunde bits van opdracht 50 |
| 15 | u32 | ondersteunde bits van opdracht 51 |
| 19 | u16 | ondersteunde KT-velden (masker hieronder) |
| 21 | u16 | versheidsgrens in ms |
| 23 | u16 | wielomtrek in mm; `0` niet ingesteld |

"Ondersteund" betekent dat deze configuratie het veld kan leveren, niet dat er nu een waarde is.
De bron blijft `2`, ook als een RX niet opent of de data verloopt.

### STATUS-antwoord (`0x82`)

| Offset | Type | Veld |
|---:|---|---|
| 8 | u8 | resultaat |
| 9 | u8 | bron, als INFO |
| 10 | u8 | toestand controllerlijn: `0` niet beschikbaar, `1` nog niets ontvangen, `2` vers, `3` verlopen |
| 11 | u8 | toestand displaylijn, idem |
| 12 | u16 | leeftijd laatste geldige controllerframe in ms; `0xFFFF` geen of ≥ 65,535 s |
| 14 | u16 | leeftijd laatste geldige displayframe, idem |
| 16 | u32 | nu geldige bits van opdracht 50 |
| 20 | u32 | nu geldige bits van opdracht 51 |
| 24 | u16 | nu geldige KT-velden (masker hieronder) |
| 26 | u8 | assistniveau: `0`–`5`, `6` walk (displayframe B1 & `0x07`) |
| 27 | u8 | accu-indicatie, ruwe controllerbyte B1; geen percentage |
| 28 | u8 | ruwe KT-foutbyte B5; geen VESC `FAULT_CODE` |
| 29 | u8 | ruwe bewegingsbyte B7: bit 0 gashendel, bit 3 cruise, bit 4 assist/PAS, bit 5 rem |
| 30 | u16 | ruwe wielperiode B3:B4 |
| 32 | u8 | ruwe wielmaatcode uit het displayframe |
| 33 | u8 | licht: `0` uit, `1` aan |
| 34 | i16 | vermogen in W; alleen na kalibratie |
| 36 | u8 | controllerframe: `0` onbekend, `1` kort (7 B), `2` lang (12 B) |
| 37 | u8 | displayframe: `0` onbekend, `1` kort (7 B), `2` lang (13 B) |
| 38 | u32 | geldige controllerframes |
| 42 | u32 | geldige displayframes |
| 46 | u32 | checksumfouten controller |
| 50 | u32 | checksumfouten display |
| 54 | u32 | weggegooide bytes controller |
| 58 | u32 | weggegooide bytes display |

KT-veldmasker (INFO offset 19, STATUS offset 24):

| Bit | Veld | Lijn |
|---:|---|---|
| 0 | assistniveau | display |
| 1 | accu-indicatie | controller |
| 2 | foutbyte | controller |
| 3 | bewegingsbyte | controller, alleen lang frame |
| 4 | wielperiode | controller |
| 5 | wielmaatcode | display |
| 6 | licht | display |
| 7 | vermogen | controller, alleen lang frame en na kalibratie |

Een veld zonder geldigheidsbit wordt als `0` verzonden en mag niet worden gelezen. Overige bits zijn `0`.
Tellers beginnen bij de start van de Express op 0 en lopen rond.

## 3. Standaardtelemetrie (50 en 51)

Vraag: `[id u8][masker u32]`. Antwoord: `[id u8][masker u32][velden in bitvolgorde]`, met de upstream-schalen.

**Het masker in het antwoord is `gevraagd ∧ ondersteund ∧ nu geldig`.** Upstream herhaalt het gevraagde masker; de KT-bridge
laat ontbrekende velden weg, zodat ze nooit als 0 verschijnen. Is er niets geldig, dan is het antwoord 5 bytes met masker 0.
De bestaande app-parser (`VescParsers.values` en `valuesSetup`) leest het masker uit het antwoord en geeft `null` voor de rest.
Een vraag met minder dan 4 maskerbytes krijgt geen antwoord.

| Opdracht | Bit | Veld | Codering | Vrijgegeven wanneer |
|---|---:|---|---|---|
| 51 | 6 | snelheid | i32, m/s × 1000 | wielomtrek ingesteld en periode/stilstand bevestigd (§6) |
| 50, 51 | 3 | accustroom | i32, A × 100 | lang frame en B8-schaal gemeten |
| 50, 51 | 1 | motortemperatuur | i16, °C × 10 | lang frame en sensor bevestigd |
| 51 | 8 | accuniveau | i16, fractie × 1000 | niet in versie 1; alleen de indicatie in STATUS |
| 50 / 51 | 8 / 7 | accuspanning | i16, V × 10 | niet in versie 1: geen bron |

Alle andere bits zijn nooit ondersteund. eRPM, duty, fasestroom, MOSFET-temperatuur, tellers, VESC-fout en controller-ID
worden dus niet gesimuleerd.

## 4. Regels voor de app

1. Lees eerst `COMM_FW_VERSION`. Is het lokale apparaat geen VESC-motorcontroller, stuur dan INFO naar `Local`, vóór de keuze
   van het doel. Bij een direct verbonden VESC vervalt de vraag.
2. Wacht 400 ms, probeer het één keer opnieuw met een nieuw correlatie-ID. Accepteer alleen: magic, versie, opcode `0x81`,
   zelfde correlatie-ID, resultaat 0, bron 2 en lengte ≥ 25. Anders volgt de bestaande CAN-detectie ongewijzigd.
3. Bij KT is het doel `Local`, zonder CAN-scan als voorwaarde. Een onthouden CAN-doel wint niet stilzwijgend van KT.
   Staat er ook een echte VESC op de CAN-bus, dan is wisselen een expliciete keuze.
4. Vraag via 50/51 alleen bits uit INFO. Gebruik 4 en 47 niet voor KT.
5. Herhaal INFO bij elke nieuwe BLE-verbinding en gooi bij bronwissel alle waarden en wachtende opdrachten weg.
6. Stuur bij bron KT geen assist-, walk-, cruise-, drive-mode-, config- of heartbeatopdracht.
7. Onbekend is `—`, nooit 0. Toon ruwe KT-fouten nooit met VESC-foutteksten.

Prefixconflict gecontroleerd: de eBikeDash-scripts gebruiken als eerste appdata-byte `0xA0`–`0xB6` (assist) en `0xC0`–`0xCA`
(I/O-diagnose, met `EBIO` op offset 1). `0x45` is vrij en beide scripts negeren een onbekende eerste byte zonder fout.

## 5. Companion displays

Het display krijgt zijn waarden van de app via het eigen protocol; er komt geen VESC-BLE-client bij.
Getallen in dit protocol zijn little-endian.

- **INFO byte 27** (INFO wordt 28 B): versie van de controllerbron, `1`. `0` of ontbrekend: oude firmware.
- **DASH**: alleen naar een display met INFO byte 27 ≥ 1 komt er één byte achter de bestaande payload:

| Vorm | Payload oud → nieuw | Frame oud → nieuw | Offset bronbyte in payload |
|---|---|---|---:|
| lang | 34 → 35 | 47 → 48 | 34 |
| grafiek | 44 → 45 | 57 → 58 | 44 |

  Bronbyte: `0` geen/onbekend, `1` VESC, `2` Kunteng. Onbekende waarden tellen als `0`.
  De MAC dekt `teller ‖ payload` in de ontvangen lengte. Een display met byte 27 ≥ 1 accepteert ook alle oude lengtes
  (oudere app); de bron is dan VESC. Een ouder display krijgt precies de bestaande vormen.
- De bronbyte staat in elke DASH, dus ook na opnieuw verbinden en bij een bronwissel.
- Bij Kunteng zijn DASH-vlaggen bit 0 (bediening mogelijk) en bit 3 altijd `0`, ook naar oude displays. De app weigert
  STEP, LONG en HOLD dan ook zelf.
- Bij Kunteng zijn velden zonder bron de bestaande onbekend-waarden. Assist is alleen-lezen.
- DASH-vlag bit 1 (storing) en de VESC-foutteksten worden niet voor een KT-fout gebruikt.

`docs/ble-display-protocol.md` wordt pas in fase 5 aangepast, samen met de code.

## 6. KT-seriële protocol: bevindingen en open punten

9600 baud, 8N1. De opgenomen captures (05-10-2025) zijn doorgerekend. Het display daarbij is niet vastgelegd.

| | Kort | Lang |
|---|---|---|
| Controller → display | 7 B: `41 B1 B2 B3 B4 B5 chk` | 12 B: `41 B1 … B5 chk B7 … B11` |
| Checksum (index 6) | XOR van B1–B5 | XOR van B1–B5 en B7–B11 |
| Bewijs | 292 en 273 geldige frames in de twee captures | twee voorbeelden uit de documentatie |
| Display → controller | 7 B: `P5 B1 B2 B3 B4 chk 0E` | 13 B, eindigt op `32 0E` |
| Checksum (index 5) | XOR van de rest, daarna XOR `02` | idem, constante `02` of `1F` |
| Bewijs | 109 geldige frames | voorbeelden uit de documentatie |

- Header `41` telt **niet** mee in de controllerchecksum. De oude C-code rekent hem wel mee en is dus fout; de TS-versie klopt.
- **Het korte frame heeft geen B7–B11**: geen rem, PAS, stroom, vermogen of motortemperatuur. Spreekt de TF04 kort, dan blijven
  over: accu-indicatie, wielperiode, foutbyte, assist, licht en wielmaatcode.
- Een lang frame met B7–B11 = 0 heeft ook een geldige korte checksum. De parser moet daarom de stilte na het frame of het
  volgende begin gebruiken, en de variant pas vastleggen na meerdere opeenvolgende frames.
- Gelijke frames zijn normaal (228 keer hetzelfde) en verversen de tijd.

Open, alleen op te lossen met een echte TF04-capture of meting:

| Punt | Waarom | Tot dan |
|---|---|---|
| Kort of lang op deze fiets, en C11 | bepaalt welke velden bestaan | parser kent beide |
| Wielperiode bij stilstand | `1B 0A` (6922) overheerst en `10 59` (4185) komt ook voor; waarschijnlijk stilstand, niet bewezen | snelheid niet vrijgegeven |
| Eenheid van de periode en invloed van P2 | alleen gedocumenteerd | idem |
| Foutbyte `24` | staat in beide captures; volgens de documentatie "3info" (motor-hall) | alleen ruw tonen |
| B8-schaal | 0,25 A en 13 W per stap spreken elkaar afhankelijk van de spanning tegen | stroom en vermogen uit |
| B2 | `00`, `24` en `30` gezien; geen accuspanning | niet geëxporteerd |
| Cadans | de logs hebben geen tijdstempels | versheid 1000 ms, instelbaar |

## 7. Voorbeelden (compleet VESC-frame)

| Bericht | Bytes |
|---|---|
| INFO-vraag, correlatie 0x1234 | `02 09 24 45 4B 54 42 01 01 12 34 62 22 03` |
| STATUS-vraag, correlatie 0x1235 | `02 09 24 45 4B 54 42 01 02 12 35 2B 53 03` |
| Vraag 51, bits 3 en 6 | `02 05 33 00 00 00 48 2B F0 03` |
| Antwoord 51, alleen snelheid geldig: 6,944 m/s (25,0 km/h) | `02 09 33 00 00 00 40 00 00 1B 20 33 C5 03` |
| Antwoord 51, niets geldig | `02 05 33 00 00 00 00 E2 3C 03` |
