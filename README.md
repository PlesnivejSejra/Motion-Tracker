# Motion Tracker

Aktuální firmware převeden na **ESPHome 2026.10.1** s šifrovaným připojením do HA a OTA aktualizacemi. Konfigurace, obsluha a zapojení volitelného zvuku jsou v [esphome/README.md](esphome/README.md). Následující text dokumentuje také původní Arduino prototyp.

Výchozí program pro Arduino IDE byl přeložen a nahrán do ESP32-C3 na COM8. Běh potvrzen přes USB diagnostikou. Po připojení MR24HPC1 ověřeny platné rámce i rozšířená data: běžné intervaly příjmu přibližně 100–200 ms, pohybová vzdálenost se při zkoušce měnila mezi 0,5 / 1 / 1,5 m. Kamera potvrdila zobrazení živých vzdáleností i čistou grafiku trackeru. Jde o interval příchozích zpráv, nikoliv změřenou latenci prvního zachycení ani ověřenou přesnost vzdálenosti. Test při známých vzdálenostech a v prázdné místnosti zbývá provést.

Skutečné fotografie potvrzují MD144_SPI_V04, R4 osazený a R2 prázdné: napájení VCC 3,3 V. Statický test přes telefon potvrdil správný obraz po nastavení počátku RAM na sloupec 0 / řádek 32 při rotaci 0. Standardní profil knihovny 2 / 3 schovával barevné obdélníky a ponechával nevyplněný pás. Při změně rotace je třeba znovu určit odpovídající posun.

`DisplayTest/DisplayTest.ino` je samostatný statický test stejného zapojení s pomalým softwarovým SPI. Má zobrazit bílý rámeček, červený/zelený/modrý obdélník a čitelný text. Neobsahuje radar ani animaci. Nejdříve vyřešit tento obraz a poté vrátit MotionTracker.

Pro lokální překlad je použit již instalovaný balíček m5stack:esp32 3.2.2 s profilem m5stack_stamp_c3, CDCOnBoot=cdc, build.flash_mode=dio, build.boot=dio. Čip ověřen nástrojem esptool jako ESP32-C3 s 4MB flash. Program explicitně určuje všechny použité GPIO.

## Zapojení

Čísla jsou GPIO podle potisku ESP, nikoli pořadí kontaktů. Zapojovat bez napájení.

| MD144 | ESP32-C3 |
|---|---|
| GND | GND |
| SCL / SCK | GPIO4 |
| SDA / MOSI | GPIO6 |
| CS | GPIO7 |
| DC | GPIO3 |
| RES | GPIO10 |
| VCC | Podle propojek konkrétního displeje – viz níže |
| BL | Nezapojovat, dokud není ověřené řízení podsvícení konkrétní verze |

SDA/SCL zde znamenají SPI, nejde o I²C. Datové signály z ESP mají 3,3 V.

Na zaslaném obrázku V02 je tabulka: R2 osazen 0 Ω, R4 neosazen (NC) = VCC 5 V; R2 neosazen, R4 osazen 0 Ω = VCC 3,3 V. Tabulka jiného provedení nemusí platit pro skutečný V04. Nejprve ověřit potisk a osazení skutečného kusu. U BL je potřeba ověřit schéma; bez podsvícení může běžící TFT vypadat prázdný. Nepřipojovat neověřený LED napájecí vstup přímo na GPIO.

| MR24HPC1 | ESP32-C3 |
|---|---|
| 5V | 5V napájecí větev z USB |
| GND | GND společná s displejem |
| TX | GPIO20 (RX programu) |
| RX | GPIO21 (TX programu) |

Radar vyžaduje 5 V; nenapájet z 3V3. UART je 3,3V logika. Nepřivádět 5 V na GPIO. Piny radaru určovat podle jeho dokumentace/potisku, nikoli podle pořadí z fotografie jiného modulu.

První zkouška z USB počítače. Potom powerbanka do USB-C ESP; ověřit, že konkrétní Super Mini vyvádí USB 5 V na pin označený 5V. Nepřipojovat současně další nezávislý 5V zdroj na stejnou větev.

## Arduino IDE

1. Nainstalovat podporu desek **esp32 by Espressif Systems**. Vybrat **ESP32C3 Dev Module**, USB CDC On Boot = Enabled, správný port.
2. Přes správce knihoven nainstalovat **Adafruit GFX Library** a **Adafruit ST7735 and ST7789 Library** včetně závislostí.
3. Otevřít `MotionTracker/MotionTracker.ino`, zkompilovat a nahrát.
4. Po zapnutí se na 1,2 s zobrazí barevné pruhy a text. Jejich absence nejprve znamená řešit displej, napájení, BL a profil řadiče.
5. V sériovém monitoru na 115200 sledovat zprávy se vzdálenostmi a časem přijetí. Radar má čas na start; program poté zapne rozšířený výstup s nejvýše třemi pokusy. Firmware, prahy ani detekční prodlevy nemění.

Pokud nahrávání nevstoupí do bootloaderu: držet BOOT, stisknout a pustit RESET, pustit BOOT, zkusit nahrát znovu.

## Kalibrace prototypu

Po srovnání antény pohybová vzdálenost při chůzi kolísala mezi 2–4 m. Medián pohybové energie byl 157 při chůzi, 13 při stání a 13 bez člověka. Maximum bez člověka bylo 23, při stání 21. Statická energie stání a prázdné scény se překrývala, proto z ní samotné neodvozujeme přítomnost.

Lokální filtr používá MOTION_ON=40, MOTION_OFF=25, potvrzení 100 ms a podržení 600 ms. Tato čísla jsou výchozí pro naměřenou scénu, nejsou zárukou pro přenášení senzoru nebo jinou místnost. Kontakt vyžaduje také nenulovou platnou pohybovou vzdálenost. Rozšířená data starší než 2 s kontakt vypnou.

Stav přítomnosti a pohybu se dotazuje podle protokolu radaru přes 0x80/0x81 a 0x80/0x82, každý jednou za 2 s. Příjem odpovědí ověřen po nahrání filtru. Radarové hodnoty presence=1/state=2 nejsou totéž jako lokální filtrovaný kontakt. Prodlevu vyprázdnění ani ostatní parametry firmware program nemění. Po nahrání ještě zbývá opakovat kontrolovaný příchod/odchod s filtrem.

## Co obraz znamená

Aktuální firmware místo celých zvýrazněných oblouků kreslí žlutou tečku pohybu a tyrkysový obrys tečky mikropohybu. Poloha po vzdálenostní ose je naměřená, boční směr se neměří; obě značky proto zůstávají na středové ose. Nejde o nezávislé osoby. Tečka se aktualizuje při skenu po 500 ms. Tato verze byla úspěšně přeložena a nahrána na COM8.

Zelený oblouk je animace. Žlutý oblouk označuje filtrovaný pohybový kontakt. Tyrkysový označuje vzdálenost mikropohybu a zobrazí se pouze s čerstvým potvrzením přítomnosti od radaru. Jde o dvě kategorie odrazů, ne dva spočítané lidi. Úhel se neměří. Nulová vzdálenost nemá zobrazený kontakt. Rozšířená data starší než 2 s se přestanou zobrazovat; platný rámec sám o sobě není důkaz dostupnosti vzdálenosti. PRESENCE je hlášený stav radaru, NO MOTION označuje jen absenci dostatečně silného pohybu, nikoliv prázdnou místnost.

Manuál V2.0 uvádí vzdálenosti po 0,5 m, statickou vzdálenost do 3 m a pohybovou do 4 m; detekční dosah přítomnosti uváděný u výrobku je jiný údaj. Nejde o přesnost ±0,5 m. Vzdálenosti zůstávají orientační a závisí na firmwaru a scéně.

`SCAN_MS = 500` aktualizuje zobrazené vzdálenosti dvakrát za sekundu. Pro test rychlé odezvy lze nastavit 100, pro pomalý filmový sken 1500. To nemění rychlost měření samotného radaru. Sériový výpis ukazuje příchozí podrobná data bez čekání na sken.

## Zkouška na stole

Pevně položit senzor anténou do místnosti. Vyzkoušet příchod, chůzi blíž/dál, stání a odchod. Poté stejný test s držením senzoru a otáčením. Zapisovat falešné kontakty a zpoždění. Krabičku a montáž na Nerf navrhovat až po tomto testu.

## Zdroje

- https://wiki.seeedstudio.com/Radar_MR24HPC1/
- https://files.seeedstudio.com/wiki/mmWave-radar/MR24HPC1_User_Manual-V2.0.pdf
- https://lcmwiki.com/md144/
- https://www.espressif.com/sites/default/files/documentation/esp32-c3_datasheet_en.pdf
