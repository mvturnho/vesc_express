# VESC Express – Kunteng (KT) telemetry bridge

## Doel en uitgangspunten

Breid de officiële VESC Express-firmware uit met een optionele, strikt passieve Kunteng-telemetriebron. De KT-controller en het bestaande KT-TF04-display blijven rechtstreeks met elkaar verbonden en blijven de fiets bedienen; de Express luistert alleen mee en maakt de telemetrie beschikbaar over de bestaande VESC BLE-verbinding. eBikeDash (Android) en de gezamenlijke firmware van de companion displays herkennen expliciet Kunteng en verwerken uitsluitend beschikbare metingen. De bestaande VESC/CAN-functionaliteit moet ongewijzigd blijven werken.

Dit is het implementatieplan, geen bestaande implementatie. Begindatum: 30-12-2026. Maak geen wijzigingen in de oorspronkelijke KT- of Express-repositories.

## Werkruimtes

- Express-featurecheckout: `~/git/vescexpress-kt`, branch `feat/kt-telemetry`.
- `origin`: `https://github.com/mvturnho/vesc_express.git` (bestaande persoonlijke fork).
- `upstream`: `https://github.com/vedderb/vesc_express.git` (officiële repository). Houd een schone `main` voor upstream-sync; featurewerk alleen op de featurebranch. De lokaal geïnspecteerde Express-checkout `~/git/vesc_express` had HEAD/origin/main `7744dcde8aad119cd877ff11cbe79791aedd8fad`; dit is een referentie, niet verplicht de actuele remote HEAD.
- Android én companion firmware: `~/AndroidStudioProjects/eBikeDash`, respectievelijk `app/`, `core/vesc/` en `eBikeDashDisplay/`. Dit is de echte Android-repository, niet `~/git/eBikeDash` (ouder webproject). Maak hier eveneens een aparte featurebranch vanaf de actuele schone main, na controle van de status. Geen merge of push zonder akkoord.
- Referenties, uitsluitend lezen: `~/git/KT-LCD-CAN`, `~/git/KT-CAN-Monitor`, `~/git/vue-kt-sim`, `~/git/bldc-vesc-firmware` en `~/git/vesc_tool`/`vesc_tool-release_7_00`.

## 1. Architectuur

```text
KT-controller TX ──────┬────────> TF04 RX
                       └────────> Express RX1 (input-only)
KT-controller RX <─────┬───────── TF04 TX
                       └────────> Express RX2 (input-only)
                       KT bridge in VESC Express
                              │
                  bestaande VESC packet codec + BLE GATT
                              │
                       eBikeDash Android
                              │
                  bestaand companion BLE-protocol
                              │
                 eBikeDashDisplay (alle ondersteunde boards)
```

De aftakkingen zijn onafhankelijk, delen nooit RX1/RX2 en maken geen UART-TX-verbinding naar controller/display. De twee originele signaaldraden blijven fysiek doorverbonden; de bridge staat er niet in serie. Verifieer spanningsniveaus, pinout, massa/aardingsconcept en hoogohmige buffering met een veilige toestand als de Express niet gevoed is. Accu-/contactdraad nooit op GPIO aanbrengen. Bepaal de voeding van de bridge afzonderlijk; gebruik geen ongeverifieerde voeding uit de displaykabel. Test werking van TF04 met Express uit, reset en losgekoppeld.

Twee expliciete modi, standaard VESC CAN:
- VESC CAN: bestaande BLE, CAN, GNSS, BMS, LispBM, VESC Tool en overige functies blijven intact; KT-module niet actief.
- KUNTENG UART: lokale logische telemetriebron in Express, geen gefingeerde CAN-node; identiteit blijft KT, ook wanneer een UART niet beschikbaar is of data verloopt. Geen automatische overschakeling naar een VESC op basis van willekeurige frames. Kies een expliciete configuratie (bij voorkeur compile-time/boardoptie plus later een gevalideerde persistent runtime-modus, alleen als dat veilig past); documenteer selectie en eventueel benodigde herstart. CAN/BMS-functionaliteit die niet met KT-motorbediening interfereert kan onafhankelijk blijven werken.

Positioneer KT als een nieuwe **controllerbron**, niet als een nieuw BLE-transport en niet als een VESC-motorcontroller. Geen nieuwe BLE-service/characteristic nodig tussen Express en telefoon. Geen motorcommando's, assistwijzigingen, WALK, CRUISE, configuratiewrites of parameter-injectie naar KT in deze uitbreiding, ook niet via een VESC-opdracht. Het TF04 blijft de enige bediening. Lees assistniveau wel terug uit zijn frames.

## 2. Minimale upstream-integratie

Inspecteer actuele upstream eerst. Geef de voorkeur aan een geïsoleerd ESP-IDF component, bijvoorbeeld `components/kt_bridge/`, met eigen CMake/Kconfig en eigen code (namen hieronder conceptueel):

```text
components/kt_bridge/
  CMakeLists.txt
  Kconfig
  include/kt_bridge.h        publieke init/snapshot/dispatch-interface
  kt_monitor.c              twee RX-kanalen, buffers, frame parsing, tijdstempels
  kt_decoder.c/.h           pure protocoldecoder en schaal/validiteit
  kt_telemetry.c/.h         snapshot, capabilities en freshness
  kt_vesc_adapter.c/.h      VESC-packetantwoorden en KT-metadata
  kt_config.c/.h            indien nodig eigen KT-instellingen
  README.md                 pinnen en protocol/diagnose
```

Als ESP-IDF-dependencystructuur het hergebruik van upstream `buffer.c` bemoeilijkt, kies bewust een geïsoleerde `main/kt_bridge/` submodule of een dunne serializer-adapter in `main` i.p.v. circulaire component-dependencies of gedupliceerde upstream-bronnen. Houd alle KT-gedrag in eigen bestanden. Wijzig upstream alleen voor noodzakelijke integratiepunten in bijvoorbeeld:
- `main/CMakeLists.txt`: buildregistratie indien nodig.
- `main/main.c`: optionele init, vóór gebruik van KT telemetrie; geen bezette UART reconfigureren.
- `main/commands.c`: één kleine dispatch-hook vóór reguliere switch, bijvoorbeeld `kt_bridge_try_handle(packet_id, data, len, reply_func)`; retourneert true uitsluitend bij expliciet aan KT toegewezen opdrachten. Onbekende custom data, reguliere VESC-modus en niet-onderschepte commando's gaan ongewijzigd door de bestaande code. Zorg dat het reply-pad dezelfde VESC-packetframing gebruikt en geen responses naar een verkeerde client zendt.
- Board-/Kconfig-integratie uitsluitend waar noodzakelijk met opt-in defaults.

Geen wijzigingen aan de bestaande BLE GATT-implementatie, packet framing/CRC, globale VESC command-enums, CAN forwarding of bestaande upstream-configstructuren tenzij aantoonbaar noodzakelijk. Geen globale herformattering, geen upstream protocolfork en geen vendor-code dupliceren. Houd hook-commit klein en beschrijf de patch bij upstream merge/rebase. Audit daarom ook de huidige `COMM_CUSTOM_APP_DATA` callback/LispBM-afhandeling; onderschep uitsluitend het eigen prefix. Bestaande `COMM_FW_VERSION` van de Express blijft de echte Express-hardware, module-type en firmwareversie melden.

### Hardware en resourcecheck (blokkerend voor definitieve pinnen)

Stel vast welke fysieke Express-variant wordt gebruikt, welke pinnen op de connector zitten en welke UART door GNSS/console/andere functies wordt gebruikt. Raadpleeg `main/hwconf/`, `main/main.c` en de boardconfig. ESP32-C3 heeft beperkt aantal hardware-UART's; beide KT-lijnen vragen een onafhankelijke RX. Reserveer twee vrije hardware UART-RX-kanalen als dat op het echte board kan, zonder de bestaande verbindingen/GNSS/console te verstoren. Zo niet, onderzoek een tweede receive-only implementatie (RMT/GPIO software RX of externe adapter) en valideer verlies/buffering vóór pin-/boardkeuze. Gebruik nooit TX in de monitor en koppel nooit een uitgang aan de twee KT-lijnen. Pinout en uiteindelijke hardwarekeuze niet gokken.

## 3. Hergebruik KT-onderzoek

Belangrijkste bestanden:
- `KT-LCD-CAN/main/kunteng/kt_protocol.c` en `.h`: controllerframe, CRC, statusvelden, wielmaat.
- `KT-LCD-CAN/doc/kunteng/protocol/protocol.md`: parameters en framebeschrijvingen.
- `KT-LCD-CAN/doc/kunteng/sample_data/{kt_contr.log,kt_contr_2.log,kt_displ.log}`: opgenomen frames; ook de protocollogs/CSV in `doc/kunteng/protocol/` raadplegen.
- `KT-CAN-Monitor/main/kunteng/kt_protocol.c`: identiek aan de geïnspecteerde decoder; ondanks naam zendt `kt_task()` iedere 200 ms een displayframe. Neem zendcode, parameterencode, periodieke UART writes, remote CAN-control en oude WiFi-configuratie niet over.
- `vue-kt-sim/src/comms/{controllerPacket,displayPacket,controllerReaderCallback,displayReaderCallback}.ts`: bidirectionele decode/seriële data. Verifieer verschillen tussen C- en TS-implementaties aan de hand van captures.

Bekend referentieprotocol: 9600 baud, 8N1; controller→display 12 bytes, marker 0x41; display→controller 13 bytes; controlebyte bij index 6 resp. 5. Definitieve framevariant en XOR-checksum vergelijken met echte KT-TF04-captures én C11-instelling, zonder die instelling te wijzigen. Het bestaande onderzoek bevat geen bevestigde TF04-specifieke capture. Laat `~`-paden naar oude projecten lokaal en neem geen wachtwoorden of ongerelateerde gegevens op in git.

Bekende fouten/risico's in oude C-code:
- `uart_read_bytes()` levert niet per se een compleet frame; oude code decodeert ook bij alleen `len > 0`. Per richting eigen streambuffer, fragmenten/samengevoegde frames, resync, begrensd geheugen, checksum en plausibiliteit.
- CRC mismatch wordt gelogd maar frame niet weggegooid. Er zijn varianten en C/TS XOR-verschillen: bepaal per variant de echte checksum/rejectregels en accepteer geen toevallige corrupte frames.
- Gelijke checksum betekent niet dat frames gelijk zijn; niet dedupliceren op CRC. Ook identieke geldige frames moeten de freshness actualiseren.
- B8 wordt in oude code met signed cast voor vermogen verwerkt, en stroomtype/commentaar zijn inconsistent (A/mA). Gebruik expliciete eenheden en valideer B8-schaal gemeten onder belasting.
- B2 accuspanning is onduidelijk: een byte met vermeende 0,1 V-resolutie kan geen 36/48 V rechtstreeks representeren. TF04 kan spanning zelf meten op zijn voedingsdraad. Maak deze meting niet beschikbaar zonder empirisch bewijs/een aparte passende meetbron. De oude ADC-brug is niet zonder hardwarevalidatie over te nemen.
- Wielperiode, wielmaat, P2 en stilstandgedrag verifiëren. Gebruik echte omtrek en correcte tijd-/eenhedenschaling.

Maak één thread-safe snapshot met monotone update-tijd per richting, validiteitsmaskers, capability-maskers en tellers voor ontvangst/CRC/resync/timeout. Stel freshness op basis van gemeten cadans (initieel voorstel 1 s, configureerbaar na meting). Bij veroudering de betrokken velden als onbekend markeren. Geen stilstand (=0) afleiden uit ontbrekende communicatie. Houd CPU/RAM-gebruik klein, geen actieve polling naar KT.

## 4. BLE en VESC-packetcompatibiliteit

Gebruik `comm_ble.c` → `commands_process_packet()` en de bestaande packet framing van Express. Houd dezelfde VESC/Nordic UART BLE GATT UUIDs, packet IDs, veldvolgorde, endianness en fixed-point schalen zoals upstream. Raadpleeg de actuele `bldc-vesc-firmware/comm/commands.c`, `vesc_tool` en `core/vesc/.../protocol/VescCommands.kt`, niet documentatie alleen.

### Detectie: identiteit, capabilities en live validiteit

`COMM_FW_VERSION` (0) blijft de echte Express-respons (hardwaretype custom module, geen vervalste VESC firmwareversie). Voeg een read-only, versioned KT-bronidentificatie toe binnen het bestaande `COMM_CUSTOM_APP_DATA` (36). Gebruik een vooraf afgesproken, unieke magic/header, voorlopig ASCII `EKTB` + protocolversie + opcode; controleer conflicten met bestaande assist/LispBM-appdata vóór definitieve keuze. Standaard VESC Express kent dit niet; `COMM_FW_VERSION` blijft valide. Gebruik een query/response met correlatie-ID, korte timeout en duidelijke prefixfilter; antwoord via dezelfde `reply_func` (geen globale ongecorreleerde send). Documenteer exact wireformaat met alle offsets, bytevolgorde, lengte, enumwaarden, maskers en versies voordat de implementatie begint. Leg dezelfde specificatie vast in beide repo's.

De response onderscheidt:
- bron: `NONE/UNKNOWN`, `VESC_CAN` (optioneel voor eigen bridge), `KUNTENG_UART`;
- versie van KT bridge-protocol, read-only status, bereikbaarheid per RX-richting;
- ondersteunde standaard `GET_VALUES`- en `GET_VALUES_SETUP`-bits en dynamische geldigheid/freshness;
- KT-specifieke status waarvoor VESC geen gelijkwaardig veld heeft: bevestigd assistniveau, indicatieve battery bars, brake/PAS-status, raw KT-foutcode (géén VESC `FAULT_CODE`), eventueel afzonderlijk werkelijk vermogen na validatie.

Vraag identiteit/capabilities bij iedere BLE-verbinding vóór motorcontrollerkeuze. Een timeout van de eigen query betekent alleen dat het geen herkende KT-bridge is: bestaande FW/CAN-detectie gaat daarna ongewijzigd verder. Bij KT-modus target `Local` kiezen, geen CAN-node spoofing en geen scan als voorwaarde om de fietsdata beschikbaar te krijgen. `COMM_PING_CAN` en `COMM_FORWARD_CAN` blijven bestaande CAN-functies; antwoorden niet vervalsen. Zorg bij aanwezigheid van zowel KT als echte CAN/BMS-nodes voor gescheiden bronnen en expliciete keuze. Compatibiliteitsvereiste: bestaande VESC-CAN-appworkflow volledig behouden.

### Standaardtelemetrie

Primaire commando's:

| VESC-opdracht | Nummer | KT-gedrag |
|---|---:|---|
| `COMM_GET_VALUES_SETUP_SELECTIVE` | 51 | gebruik ondersteunde geldige velden voor snelheid/batterij/ingangsstroom/spanning/temperatuur; antwoord in standaardformat |
| `COMM_GET_VALUES_SELECTIVE` | 50 | gebruik ondersteunde geldige per-controller velden; geen nep-RPM, duty of motorfasestroom |
| `COMM_GET_VALUES_SETUP` | 47 | vast formaat zonder onbekend-masker: aanvankelijk in KT-modus niet vereist/geen onbetrouwbare feedback; alleen ondersteuning toevoegen als de compatibiliteitsstrategie expliciet vast ligt |
| `COMM_GET_VALUES` | 4 | idem; geen niet-ondersteunde fysieke waarden als 0 laten doorgaan |
| `COMM_CUSTOM_APP_DATA` | 36 | uitsluitend eigen, versioned KT-metadata + KT-specifieke status |

KT-aware app gebruikt 50/51 en vraagt enkel de onderhandelde bits. Valideer contract voor door de response geretourneerde maskers met de bestaande app-parser; als een gevraagd veld ondertussen ongeldig wordt, zorg dat het expliciet ontbreekt/invalid is en niet als 0 wordt gepresenteerd. Bij stale data geen oude telemetrie als actueel terugsturen. Gebruik de standaard VESC-serializers/schalen; geen nieuwe vendor-ID voor ieder getal. Er is geen reden om raw KT-pakketten als de normale app-telemetrie te gebruiken. Optionele diagnostiek mag raw data begrensd beschikbaar maken.

| Bronveld | Export | Voorwaarde |
|---|---|---|
| Wielperiode + omtrek | SETUP speed, bit 6 (m/s) | geverifieerd; geen nep-eRPM |
| KT battery bars | KT-metadata; eventueel SETUP batterylevel bit 8 | discrete indicatie expliciet onderscheiden van exact percentage; conversie alleen na gevalideerde mapping |
| Accustroom | VALUES/SETUP input current, bit 3 | B8 interpretatie/eenheid bevestigen vóór gebruik |
| Accuspanning | VALUES bit 8 / SETUP bit 7 | alleen na bevestigde bron |
| Motortemperatuur | VALUES/SETUP bit 1 | geldige sensor en decode bevestigd |
| Vermogen | app uit geldige V×A, of afzonderlijk gekalibreerd KT-veld | geen giswerk; geen dubbele telling |
| Afstand/energie | app/recorder integratie van geldige waarden | niet voorstellen als hardwaretellers; resets en hiaten expliciet |
| Assist, rem, PAS, fout | eigen metadata | raw KT-foutcodes in KT-domein, geen mapping naar onjuiste VESC-fouten |
| Motorfasestroom, MOSFET-temp, eRPM, duty, Id/Iq, teruggewonnen energie | onbekend | niet simuleren |

VESC motorcontrol-, assist-, config- en drive-mode-commando's mogen nooit naar KT UART worden vertaald. In KT-modus laat de UI dergelijke functies weg of zet ze read-only/disabled. Bescherm ook tegen achtergebleven commandowachtrijen bij bronwisseling. Ongewijzigde echte CAN forwarding mag alleen naar echte, expliciet geselecteerde CAN-doelen; géén virtueel motor-ID gebruiken.

## 5. Android en companion displays

### Android-app

Inspecteer vooral:
- `core/vesc/src/main/kotlin/nl/qris/ebikedash/vesc/session/VescConnectionManager.kt`: detectie via FW_VERSION; selecteert nu local voor HwType.VESC en doet CAN-discovery voor externe modules. Voeg voorafgaande KT-bronselectie toe, behoud bestaande discovery/fallback.
- `.../client/VescClient.kt`, `.../protocol/VescCommands.kt`, `VescModels.kt`, `.../telemetry/VescTelemetry.kt`: hergebruik de bestaande packet-codec, request-and-response en nullable/selective modellen. Maak een broninterface/snapshot voor KT, VESC en GPS zonder code voor BLE opnieuw te schrijven.
- `.../appdata/VescCustomAppData.kt`: bestaande generieke custom appdata-flow, zonder source address; prefix/correlatie afschermen en metadata bij reconnect opnieuw bepalen. Bestaande assist/LispBM-verkeer blijft gescheiden.
- `app/src/main/java/nl/qris/ebikedash/`: BLE-sessies, recorder, cockpit, grafieken, diagnose, instellingen, displays feed, assist- en drive-modefuncties. Gebruik actuele bronnen (bestandsnamen en flows kunnen veranderen).
- `app/src/main/java/nl/qris/ebikedash/display/MasterProtocol.kt`, `DisplayProtocol.kt` en `docs/ble-display-protocol.md`: feed en bestaande versieonderhandeling.

Eén bronmodel: bron-type, verbinding per laag (BLE vs controllerdata), capabilities/validiteit (per waarde), actuele telemetrie, raw KT-foutstatus, read-only assist, tijdstempel. Compatibele namen in cockpit, settings en diagnostiek; toon `Kunteng (KT)` versus `VESC`, geen fake VESC-naam. GPS speed/fallback, recorder, activiteit, navigatie, kaart/radar/media blijven beschikbaar. KT-snelheid en geldige stroom/voltage/power als recorder- en grafiekbron toevoegen waar toepasselijk. Onbekende waarden als `—` of expliciete onbekend-status, niet als 0. Nooit VESC-foutverklaringen toepassen op KT. VESC-config/remote assist/walk/cruise/drive mode en bijbehorende master-commando's alleen waar ondersteund. Bewaar bestaande per-device voorkeuren; maak VESC-CAN de default voor bestaande gebruikers.

### eBikeDashDisplay firmware (alle boards)

De huidige companionarchitectuur ontvangt dashboardwaarden via de Android-app (eigen protocol), niet rechtstreeks via de Express Nordic UART. Behoud dit; voeg bronidentiteit toe aan het bestaande companion dashboard-/statusprotocol, niet een parallel VESC BLE-client. Indien alsnog een directe VESC BLE-verbinding blijkt te bestaan, gebruik daarvoor hetzelfde capabilitycontract en pas die bestaande client aan.

De huidige `DASH`-payload in `docs/ble-display-protocol.md` heeft bestaande lengtes 20/34/44 en `INFO` byte 17 voor DASH-formaat. Gebruik een nieuw backward-compatible formaat/capability (bijvoorbeeld één nieuwe trailing controller-source byte, eventuele capability flags indien noodzakelijk) na inspectie van de actuele protocolversie. Kies geen ongecontroleerde prefix/UUID/INFO-byte; documenteer expliciete offsets. De bron-ID moet op elke volledige staat en bij bronwisseling/reconnect meekomen; oude app en oudere displays moeten het bestaande formaat intact blijven gebruiken. MAC over de werkelijke payloadlengte behouden. Geef KT geen masterbedieningsrechten; toon assistniveau read-only, VESC-only widgets als onbekend/niet beschikbaar. Bij source disconnect/timeout juiste status/fallback, geen oude gegevens laten staan. Vertaal `Kunteng`/`VESC` in NL/EN waar nodig.

Gebruik gedeelde code in `eBikeDashDisplay/core/master`, `protocol/ble`, `ui` en `layouts`. Controleer alle actuele boards: Waveshare C6 LCD 1.47, LilyGO T-Watch 2020 V1, Waveshare S3 AMOLED 2.06, Waveshare S3 LCD 2.8 (als het board aanwezig is). Geen board-specifieke protocolduplicatie. Bij oudere app/displays zo veel mogelijk passieve compatibiliteit, zonder onjuiste bediening mogelijk te maken.

## 6. Gefaseerde uitvoering door Claude in VS Code

Voer het plan gefaseerd uit; werk één fase per keer af, los compileerfouten op, update dit plan met concrete status en commit die fase in de betreffende repository. Geen commits naar main, niet pushen/mergen zonder uitdrukkelijk akkoord; niet flashen/installeren. De gebruiker doet de fysieke hardwaretests. Geen nieuwe unit-tests tenzij gevraagd; gebruik bestaande builds, captures, offline inspectie en bestaande regressiechecks. Gebruik zo weinig mogelijk tokens en geen agents tenzij absoluut noodzakelijk en uitdrukkelijk gevraagd. Geen ongevraagde grote refactors. Leg protocolbesluiten en ongeteste punten vast.

1. **Inventarisatie en contract (beide repo's)** – check branches, actuele upstream, firmwarevariant/UART-resources, protocolversies, bestaande packet-handlers/flows. Leg het gezamenlijke wirecontract vast. Vraag om echte Express-board-/connectorinformatie wanneer nodig; exacte pinnen en spanningen zijn een hardwarebeslissing, geen gok. Commit de specificatie na inventarisatie. Geen flash.
2. **KT monitor en decoder (Express)** – RX-only component, parser, captures, snapshot, freshness, diagnose, compile/default uit. Geen BLE-integratie of bediening in deze fase. Build KT opt-in en standaard Express als de toolchain aanwezig is. Fasecommit.
3. **VESC BLE-adapter (Express)** – minimale upstream-dispatchhook, lokale mode/capability-identiteit, selective responses en read-only metadata, VESC-CAN legacy pad. Controleer frameformat met de echte upstream serializers en Android-parsers. Build beide modi en commit.
4. **Android-bronintegratie (eBikeDash)** – detectie, lokale KT targetselectie, polling met validity, model/fallback/diagnostiek, read-only UI en recorder/grafieken. Build de Android-app, herstel compilefouten, commit.
5. **Companion display-protocol + firmware (eBikeDash)** – onderhandelbaar bronveld, capability-/bedieningslogica, gedeelde firmware, UI NL/EN, protocol-doc. Build Android en alle actieve firmwareboards, herstel compilefouten, commit.
6. **Regressie en handmatige acceptatie (beide repo's)** – geen flash/installation zonder opdracht; documenteer wat wel/niet is gecompileerd en hoe gebruiker veilig op echte hardware test. Controleer echte VESC via CAN, KT-modus zonder actief display/zonder data, TF04 met Express uit/reset/aan, alle geldige en onbekende velden, reconnect, BT/GPS, bronwissel, recorder, read-only bediening, companion compatibiliteit en upstream diff. Fasecommit alleen als bron/documentatie daadwerkelijk wijzigt.

Blokkeer of pauzeer voor hardwarebeslissingen die niet uit broncode zijn af te leiden. Eindrapport: commits per repo, builds per target, ongeteste zaken en noodzakelijke hardwaretests, geen onbewezen claims. Pas het wirecontract alleen gecoördineerd aan in Express, app en displayfirmware.

## Resultaat fase 1 (30-12-2026)

Het gezamenlijke contract staat in [WIRE_CONTRACT.md](WIRE_CONTRACT.md), met een identieke kopie in `eBikeDash/docs/kt/`. Bij tegenspraak met de paragrafen hierboven geldt het contract.

### Branches en basis
- Express: `feat/kt-telemetry` op `7744dcd`. `upstream/main` staat op `c3b6096`, met zeven inhoudelijke commits die hier nog ontbreken (o.a. CAN-interruptstorm, lengtecontroles in `commands.c`, startvolgorde in `main.c`). Ze raken de geplande hook niet direct. Bijwerken is een aparte beslissing van de gebruiker.
- eBikeDash: `feat/kt-telemetry` vanaf schone `main` `08d4b00`.
- Toolchain: ESP-IDF 6.1.1 staat in `~/.espressif/v6.1.1`; `main/idf_component.yml` eist 6.1.1 of hoger, onder 6.2. In fase 1 is niets gebouwd.

### Integratiepunten Express
- `commands_process_packet()` in `main/commands.c`: hook direct vóór `switch (packet_id)`, na de controle op een lege `reply_func`. Opdrachten 50 en 51 hebben nu geen case; 36 gaat naar `appdata_func` en LispBM.
- `main/main.c`: start de bridge op de plek van `ublox_init()`/`comm_uart_init()`. In KT-modus mogen die twee geen UART of pin openen die KT gebruikt.
- `(uart-start …)` in LispBM kan een draaiende UART-driver verwijderen en een TX-pin instellen. Fase 2 moet KT-UART's en KT-pinnen daartegen afschermen of dit risico expliciet vastleggen.

### UART-resources

| Chip | Hardware-UART's | Gevolg voor twee KT-RX-lijnen |
|---|---:|---|
| ESP32-C3 | 2 | beide nodig: geen GNSS of UART-comm tegelijk |
| ESP32-C6 | 2 + 1 LP | past; de LP-UART heeft vaste pinnen |
| ESP32-S3, ESP32 | 3 | past naast GNSS/UART-comm |

Standaardboard is `VESC Express T` (C3): CAN 0/1, leds 2/3, SD 4–7, GNSS/UART RX 20 en TX 21. De firmware start daar altijd `ublox_init()`, en die stuurt op GPIO21. Ook de ROM-bootloader kan bij een reset op GPIO21 (U0TXD) zenden. **GPIO21 mag daarom op een C3 niet rechtstreeks aan een KT-lijn hangen** (herzien in fase 2, zie hieronder). GPIO2, 8 en 9 zijn strapping-pinnen en 18/19 zijn USB. 

### Correcties op de aannames hierboven
- De echte captures bevatten frames van 7 bytes in beide richtingen, niet 12 en 13. Het korte controllerframe heeft geen rem, PAS, stroom, vermogen of motortemperatuur.
- De controllerchecksum telt header `0x41` niet mee. De oude C-decoder is daarin fout.
- De spaakmaattabel in de oude C-header hoort niet bij de codes uit de documentatie en geeft velgdiameters. De omtrek wordt een eigen instelling in mm.

### Beslissingen die fase 2 of later nodig heeft
1. Welk Express-board, en welke pinnen zijn fysiek bereikbaar en vrij? Is er GNSS op aangesloten? Blokkeert de definitieve pinnen, niet de decoder.
2. Signaalniveau van beide KT-lijnen (gemeten), de buffer/levelshifter en de voeding van de Express. Blokkeert aansluiten.
3. C11 op de TF04 en een capture van deze fiets: stilstand, wiel draaiend op bekende snelheid, remmen, assist 0–5. Blokkeert het vrijgeven van snelheid en stroom.
4. Werkelijke wielomtrek in mm.

## Resultaat fase 2 (30-12-2026)

- `upstream/main` (`c3b6096`) is lokaal gemerged in `feat/kt-telemetry`, zonder conflicten.
- Module in de privé-repo `mvturnho/vesc_kt_bridge`, submodule `external/kt_bridge`; Kconfig `KT_BRIDGE_ENABLED`, standaard uit. Bedrading, build en diagnose: zie de README daar. `kt_bridge.h` en de Kconfig staan in `main/kt_bridge/`, zodat de standaardbuild zonder submodule werkt. De bronnen worden als deel van `main` gecompileerd, omdat terminal en printfuncties daar zitten.
- Pinnen volgens de gebruiker, voor een Makerbase-board: controllerdata op GPIO20 (UART0 RX), displaydata op GPIO21 (UART1 RX). Aangenomen dat het een ESP32-C3 met de pinindeling van `VESC Express T` is; chip en board zijn nog niet bevestigd.
- GPIO21 is een uitgang totdat de bridge start, in downloadmodus en met firmware zonder KT. Advies is daarom een eenrichtingsbuffer per lijn; de gebruiker heeft die keuze nog niet bevestigd. De ROM- en bootloaderuitvoer staan in `sdkconfig.defaults.esp32c3` al uit (ROM via een eFuse die bij de eerste start wordt gebrand).
- RX-only: geen TX-pin of schrijfactie, beide pinnen worden als eerste stap in `app_main()` met `gpio_hold_en()` als ingang vergrendeld.
- Upstream-hooks: `main.c` (init), `ublox.c`, `comm_uart.c`, `lispif_vesc_extensions.c` (KT-UART weigeren), `utils.c` (KT-pinnen ongeldig voor LispBM), `CMakeLists.txt` en `Kconfig.projbuild`.
- Gebouwd met ESP-IDF 6.1.1 voor `VESC Express T`: standaard 0x179c00 en KT 0x17ab00 bytes, in een partitie van 0x190000. De standaardbuild bevat geen KT-code. Andere boards zijn niet gebouwd.
- Decoder op de pc met de drie captures: 288, 274 en 110 geldige frames (fase 1 telde 292, 273 en 109). Lange displayframes uit de documentatie worden herkend. Lange controllerframes en de lijntiming zijn niet beproefd.
- Niet op hardware getest. Snelheid, stroom, vermogen en motortemperatuur blijven dicht tot de capture er is; `kt_capture` in de VESC Tool-terminal kan die maken.

## Resultaat fase 3 (30-12-2026)

- `external/kt_bridge/kt_vesc_adapter.c` beantwoordt INFO en STATUS (prefix `EKTB`) en de opdrachten 50 en 51 volgens het contract. Eén hook in `commands_process_packet()`, vóór de switch; al het overige verkeer gaat ongewijzigd door.
- 50 en 51 geven nu altijd een leeg masker: er is nog geen standaardveld vrijgegeven. De serializers voor snelheid, stroom en motortemperatuur komen pas bij het vrijgeven.
- Nieuwe Kconfig-optie voor de wielomtrek, standaard 0 (niet ingesteld). Die wordt alleen in INFO gemeld.
- Op de pc gecontroleerd met de echte `buffer.c` en `crc.c`: de drie voorbeeldvragen uit het contract, alle offsets van INFO en STATUS, foutantwoorden, echo, te korte pakketten en doorlaten van assist-appdata. De app-parsers zijn gelezen, niet uitgevoerd.
- Gebouwd voor `VESC Express T`: standaard 0x179c00 en KT 0x17acc0 bytes. Niet op hardware of via BLE getest.
- Het wirecontract is niet gewijzigd.

## Uitbreiding: Veria BMS (30-12-2026)

- Op verzoek van de gebruiker, via de interne CAN-bus van de Express en dus zonder MCP2515. Kconfig `VERIA_BMS_ENABLED`, standaard uit en onafhankelijk van KT.
- De component `mvturnho/vesc_veria_bms` staat ongewijzigd als submodule in `external/veria_bms` (`883a917`). `main/veria_bms/veria_bms_can.c` koppelt hem aan `comm_can`. Upstream-wijzigingen: één aanroep in `main.c`, plus `CMakeLists.txt` en `Kconfig.projbuild`.
- De waarden gaan als gewone VESC-BMS naar `COMM_BMS_GET_VALUES` (CAN-ID 10). Dit is een aparte bron naast KT; het KT-wirecontract is niet gewijzigd. Fase 4 kan hier echte accuspanning, stroom en laadniveau uit halen.
- Na 10 s zonder antwoord van de BMS worden de waarden gewist. Laad-, balanceer- en resetopdrachten worden niet doorgestuurd.
- Gebouwd voor `VESC Express T`: standaard 0x179c00 (geen BMS-code), KT met BMS 0x17b760 bytes. ID's, snelheid en eenheden vergeleken met de protocoldocumenten. Niet op hardware getest.
- Nog te controleren op de fiets: accuspanning tegen de som van de cellen, en stroom tegen een meting (VSCALE/IPSCALE worden niet gelezen). SOH is niet betrouwbaar: de component gebruikt daarvoor de absolute laadtoestand.

## Resultaat fase 4 (30-12-2026)

- In eBikeDash, branch `feat/kt-telemetry`. `core/vesc/.../kt/KtBridge.kt` stelt alleen de vragen INFO en STATUS; er is geen KT-opdracht in de app.
- Herkenning na `COMM_FW_VERSION`, vóór de doelkeuze, zoals contract §4. Bij KT start geen automatische CAN-scan en wint een onthouden CAN-doel niet. Een VESC op CAN kiezen kan na een handmatige scan. De KT-keuze wordt niet opgeslagen, maar elke verbinding opnieuw bepaald.
- Bij bron KT worden 4 en 47 niet verstuurd, en ook geen heartbeat, assist-, walk-, cruise-, PAS- of motor-/appconfigvragen. 51 wordt pas gebruikt als INFO een bit vrijgeeft.
- Accuspanning, stroom en laadniveau komen uit `COMM_BMS_GET_VALUES`; zonder BMS (CAN-ID 255) blijven ze leeg. Het teken van de stroom is omgekeerd naar de VESC-conventie (ontladen positief). SOH wordt niet gebruikt.
- Zonder vrijgegeven snelheid gebruikt de rit GPS, ook als "BLE-VESC" als bron is ingesteld. Recorder en vermogensgrafiek gebruiken de BMS-waarden.
- Cockpit: assistniveau zonder knoppen, "BLE · KT" en eigen meldingen; KT-fouten als ruwe hexbyte. Diagnose › BLE › Telemetrie toont alle KT-velden en lijntellers.
- Het wirecontract is niet gewijzigd. De companion displays krijgen nog geen KT-bron; dat is fase 5.
- Debug-APK gebouwd, niet geïnstalleerd en niet via BLE getest. Een tijdelijke controle met een nagebootste Express bevestigde herkenning, herhaalde vraag, veldgeldigheid, BMS-koppeling en dat er geen andere opdrachten worden verstuurd.
- De bestaande tests falen op dezelfde plaatsen als vóór deze fase: 1 in `core/vesc` en 118 in de app. De app-tests falen vooral doordat de cloudsynchronisatie zonder WorkManager start; met die start tijdelijk uitgeschakeld blijven er 7 over, ook op de oude code.

## Resultaat fase 5 (30-12-2026)

- Vooraf bevestigd: de KT-build met BMS is op de Express geflasht (ESP32-C3, `VESC Express T`) en via USB gecontroleerd; de gebruiker bevestigde de herkenning in de app via BLE. KT-draden en BMS waren niet aangesloten.
- INFO byte 27 en de bronbyte achter de lange en de grafiek-DASH, zoals contract §5. Oude app en oud display houden de bestaande vormen.
- App: bij Kunteng geen bedienings-, storings- of wachtvlag; STEP, LONG en HOLD worden niet uitgevoerd. Assistniveau en lijnstatus komen uit STATUS en vervallen na 3 s.
- Display: "KT ASSIST" met niveau of WALK, "Geen Kunteng-data" zonder verse lijn, en geen aanraakzones voor de motor. Ook het assistvenster op andere schermen is alleen-lezen.
- Walk gaat als modus WALK alleen naar een display met byte 27; een ouder display zou er "loslaten = stoppen" bij zetten.
- `docs/ble-display-protocol.md` in eBikeDash is bijgewerkt. Het wirecontract is niet gewijzigd.
- Gebouwd: app en de drie Waveshare-borden (C6 1.47, S3 AMOLED 2.06, S3 LCD 2.8). LilyGO T-Watch 2020 linkt niet: 848 bytes te weinig DRAM, exact gelijk aan de code van vóór fase 4. Niets op een display geflasht of getest.
- Bestaande tests: dezelfde fouten als vóór fase 4, geen nieuwe.

## Resultaat fase 6, deel zonder KT-draden (30-12-2026)

- De gebruiker meldt dat app, Express en het Waveshare C6 1.47-display samenwerken zonder KT-draden. Er is geen testverslag per punt.
- `ACCEPTANCE_TEST.md` bevat de testlijst voor aansluiten, KT-gegevens, capture, BMS, rit, VESC via CAN en terugzetten.
- Upstream nagelopen: geen nieuwe commits en een schone merge. Acht bestaande upstreambestanden in `main/` zijn gewijzigd, steeds met een korte aanroep of buildregels; samen met `.gitmodules` 65 regels toegevoegd en 1 vervangen.
- Beide builds slagen opnieuw: standaard 0x179c00 zonder KT en BMS, KT met BMS 0x17b760 bytes.
- Het wirecontract is byte voor byte gelijk in beide repo's.
- Nog niet getest: alles met KT-draden, de BMS op de fiets, VESC via CAN met deze app en een display met oude firmware.

## Status van opzet

- [x] Bestaande lokale repositories en relevante broncode geïnventariseerd.
- [x] Architectuur, protocolstrategie, risico's en gefaseerde implementatie beschreven.
- [x] Verse fork-checkout en featurebranch in ~/git/vescexpress-kt (bootstrap-script lokaal uitvoeren indien nog niet gedaan).
- [x] Fase 1: inventarisatie en wirecontract, zonder codewijziging of build.
- [x] Fase 2: RX-only monitor en decoder, standaard- en KT-build geslaagd, niet op hardware getest.
- [x] Veria BMS via interne CAN, builds geslaagd, niet op hardware getest.
- [x] BMS-widget in de app (celspanningen) en op de displays (laadbalk en staaf per cel), eBikeDash `171dde7`; de Express-firmware is niet gewijzigd. Drie displays gebouwd, niet op hardware getest; LilyGO T-Watch past niet in het RAM.
- [x] Chip en firmwareboard bevestigd: ESP32-C3, `VESC Express T`.
- [ ] Signaalniveau meten, buffer en voeding kiezen.
- [x] Fase 3: VESC BLE-adapter, beide builds geslaagd, niet via BLE getest.
- [x] Fase 4: Android-app, herkenning via BLE bevestigd door de gebruiker.
- [x] Fase 5: companionfirmware en displayprotocol, drie van vier borden gebouwd, werking op het C6-display gemeld door de gebruiker.
- [x] Fase 6, deel zonder KT-draden: testlijst, upstreamcontrole en builds.
- [ ] Fase 6, delen B tot en met H van `ACCEPTANCE_TEST.md`.
