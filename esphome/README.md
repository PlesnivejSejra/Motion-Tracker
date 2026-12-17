# Nerf Motion Tracker – ESPHome

Sestava: ESP32-C3 Super Mini, Seeed MR24HPC1, TFT MD144_SPI_V04 / ST7735 128×128. Konfigurace byla přeložena pomocí ESPHome **2026.10.1**. Zapojení zůstává stejné jako u Arduino prototypu.

## Instalace

1. Nainstalujte ESPHome nebo otevřete ESPHome Device Builder v Home Assistantu.
2. Zkopírujte nerf-tracker.yaml a tracker_ui.h do stejné složky.
3. Doplňte vlastní hodnoty podle secrets.example.yaml do souboru secrets.yaml.
4. Spusťte esphome run nerf-tracker.yaml a pro první nahrání vyberte USB.
5. Přidejte zařízení v Home Assistantu přes integraci ESPHome. Další aktualizace
   lze instalovat přes OTA s nastaveným heslem.

### Wi-Fi na tomto Super Mini

Ponech `wifi.output_power: 8.5dB`. Při vyšším výchozím výkonu tato sestava opakovaně hlásila `No networks found` a `Probe Request Unsuccessful`. Po snížení výkonu a nahrání přes USB se znovu připojila do HA se signálem přibližně −58 dBm. Heslo ani SSID se neměnily. Jde o výsledek ověření konkrétní sestavy; samotný vliv PLA krytu se odděleně neměřil. Kovové součástky a piezo nech stranou antény.

## Obsluha

Radar se zpracovává průběžně, obraz se obnovuje po 100 ms a polohy bodů po nastavené periodě skenu, výchozí hodnota 500 ms. Žlutý bod znamená filtrovaný pohyb; azurový kroužek mikropohyb/přítomnost. Senzor nedává úhel: body jsou na středové ose a ukazují pouze vzdálenost po přibližně 0,5 m. Nejde o polohu člověka vlevo/vpravo.

V HA lze měnit práh zapnutí (40), práh udržení (25), podržení kontaktu (600 ms), periodu skenu a zapnout/vypnout grafiku, animaci a značku mikropohybu. Hodnoty se uchovávají po restartu. Práh udržení se interně omezuje pod práh zapnutí. Pohyb se potvrzuje po 100 ms, vzdálenost je omezena na 0–4 m; po 2 sekundách bez dat se kontakt zruší.

**Přítomnost hlášená radarem** může zůstávat zapnutá déle než **Pohybový kontakt**. Jde o dva různé výstupy. Když není radar připojený nebo nepřicházejí rozšířené zprávy, dostupnost dat je vypnutá a vzdálenosti/intenzity nemají platnou hodnotu.

Detekce i displej fungují lokálně bez HA. Wi-Fi ani API při výpadku nevyvolávají periodické restarty (`reboot_timeout: 0s`). Tlačítko **Test bez WiFi na 30 sekund** krátce vypne rádio a samo jej zase zapne; USB diagnostika pokračuje po celou dobu. Vypnutí displeje softwarově vymaže obraz, neodpojuje podsvícení.

## Volitelný zvuk

Firmware má krátký jednohlasý syntetický ping kolem 880 Hz přes LEDC + RTTTL se dvěma slábnoucími ozvěnami. Není to nahrávka filmového zvuku. Výstup je na volném **GPIO5**; pro pasivní dvouvývodové piezo zapoj **GPIO5 → rezistor 1 kΩ → piezo → GND**. Uživatelův 50mm Daeyoung CBE50 již při zkoušce slyšitelně pípal. Nezaměňovat s aktivním bzučákem s vlastním generátorem.

Ozvěna je lokální neblokující skript `ping_echo`: hlavní tón asi 100 ms, pauza 55 ms, slabší tón asi 42 ms, pauza 60 ms, nejslabší tón asi 31 ms. Všechny mají 880 Hz. PWM úrovně jsou 0,50 / 0,12 / 0,03; skutečné zeslabení závisí na piezu. Celá sekvence se nepřekrývá s další a vypnutí zvuku ji zastaví. V logu se objeví `PING echo sequence complete`.

**Zvuk detekce** je při prvním spuštění vypnutý; přepínač v HA se ukládá. **Test zvuku** zahraje jeden ping i při vypnuté automatické detekci a bez radaru. Při kontaktu se ping opakuje přibližně po 325 ms na 0,5 m až po 1200 ms na 4 m. Po ztrátě kontaktu utichne. Zvuk běží lokálně a nepotřebuje HA ani síť. Parametry tónu jsou v YAML v řetězci `Ping:d=16,o=5,b=150:a`. ESPHome nepřijímá výchozí délku `d=64`; původní chybný zápis byl opraven. Dokončení přehrávání se zapisuje do INFO logu jako `PING playback finished`.

Reproduktor **8 Ω / 1 W nelze připojit přímo na GPIO**. Pro jeho použití je potřeba audio zesilovač a odpovídající úprava zvukové části. Nabídne plnější zvuk a případně reprodukci skutečného zvukového vzorku; současná konfigurace je určená pro pasivní piezo.

## Zapojení

| Součástka | ESP32-C3 GPIO / napájení |
|---|---|
| TFT SCK / SDA / CS / DC / RES | 4 / 6 / 7 / 3 / 10 |
| TFT VCC, osazený R4, prázdný R2 | 3,3 V |
| Radar TX → ESP RX | 20 |
| Radar RX ← ESP TX | 21 |
| Radar napájení | 5 V, společná GND |

TFT používá ověřený posun RAM sloupec 0 / řádek 32. UART má 115200 baud. USB diagnostika je na nativním USB ESP32-C3, při instalaci COM8.
