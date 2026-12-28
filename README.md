# DieselHeaterRemote

Fjärrkontroll med feedback till en dieselvärmare från Jula.

**Status:** originalkontrollens signal är inspelad och tolkad. Fjärrkontrollens menyer fungerar i en simulator. Loggprogrammet har startats på en ESP32-C3. Skärmen, sensorerna, datakabeln och radiosändningen är inte provade på riktig hårdvara än.

## Mål

- Starta och stänga av värmaren på avstånd.
- Se vad värmaren faktiskt gör: status, temperaturer, ström, spänning och om möjligt felkoder.
- Få veta om en start misslyckas.

## Upplägg

Två enheter som pratar med varandra på 433 MHz:

- **Värmarenheten** sitter vid värmaren. Den lyssnar på datakabeln och mäter vad värmaren gör, skickar det till fjärrkontrollen och startar och stänger av värmaren genom att imitera originalkontrollen.
- **Fjärrkontrollen** visar status på en OLED-skärm och skickar kommandon.

### Status

**Huvudkälla:** datakabeln mellan värmaren och dess panel. Värmarenheten lyssnar bara och sänder inte på den (se [alternativet](#alternativ-sända-på-datakabeln)). Där finns förhoppningsvis värmarens egen status och felkoder. Protokollet är inte undersökt än.

**Kontroll och reserv:** ström och avgastemperatur. De används om datakabeln inte går att tolka eller slutar svara. Säger källorna emot varandra räknas statusen som okänd.

| Tecken | Trolig status |
| --- | --- |
| Hög ström | Glödstiftet är på, startförsök |
| Avgastemperaturen stiger | Värmaren har tänt |
| Ingen stigning inom några minuter | Misslyckad start |
| Avgastemperaturen sjunker, fläkten går | Nedkylning |
| Låg ström, kallt avgasrör | Avstängd |

Gränsvärdena bestäms genom att logga några riktiga starter och stopp.

### Start och avstängning

```
Fjärrkontroll  --egen radiolänk-->  Värmarenhet  --imiterad originalkontroll-->  Värmare
Fjärrkontroll  <--status----------  Värmarenhet  <--datakabel och mätningar----  Värmare
```

1. Fjärrkontrollen skickar start eller stopp till värmarenheten.
2. Värmarenheten kontrollerar värmarens status, så att den inte skickar start till en värmare som redan är igång.
3. Den ställer om sin CC1101 och sänder samma signal som originalkontrollen.
4. Den går tillbaka till den egna länken och följer ström och avgastemperatur för att se om värmaren reagerade.
5. Fjärrkontrollen visar resultatet.

- Samma CC1101 används till båda uppgifterna, men bara till en i taget.
- Originalkontrollen och värmarens panel fungerar som vanligt. Därför utgår statusen alltid från datakabeln och mätningarna och inte från det senast skickade kommandot.
- Metoden förutsätter att originalkontrollens kod inte är rullande. Är den det behövs en annan lösning.

Originalkontrollen har **samma knapp för start och stopp**. Värmarenheten måste därför veta värmarens status innan den sänder:

| Status | Vid start | Vid stopp |
| --- | --- | --- |
| Avstängd | Sänd | Gör inget |
| Startar eller igång | Gör inget | Sänd |
| Nedkylning | Vänta tills den är avstängd | Gör inget |
| Okänd, till exempel vid sensorfel | Sänd inte, visa fel | Sänd inte, visa fel |

Ett kort tryck väcker skärmen på värmarens panel och ett kort tryck till startar eller stänger av värmaren. Troligen sänder originalkontrollen samma signal båda gångerna. Är skärmen redan vaken räcker det med ett tryck, så två tryck på rad kan ge fel resultat. Förslag:

1. Sänd ett tryck.
2. Kontrollera om värmaren reagerar. Gör den det var skärmen redan vaken, och då är det klart.
3. Om inget händer är skärmen nu vaken. Sänd ett tryck till innan den släcks.
4. Kontrollera att värmaren reagerar. Annars visas ett fel.

Det fungerar bara om en reaktion syns på datakabeln eller i mätningarna innan skärmen släcks. Annars måste värmarenheten vänta tills skärmen säkert är släckt och sedan sända två tryck. Kanske syns det på strömmen när skärmen tänds, och då går det att mäta direkt om den är vaken.

Efter en sändning väntar värmarenheten på att datakabeln eller mätningarna ska visa en reaktion. Den sänder inte igen förrän statusen är säker. Hur lång tid det tar bestäms från loggarna.

Originalkontrollens kod och inspelningar av den ska inte läggas upp i projektet, eftersom de kan användas för att starta värmaren.

### Alternativ: sända på datakabeln

Start och stopp kan kanske skickas på datakabeln i stället för att imitera originalkontrollen. Det bestäms när datakabeln är loggad och tolkad.

Fördelar: liknande värmare har ofta skilda kommandon för start och stopp, så samma knapp, vaken skärm och rullande kod spelar ingen roll. Effekt eller temperatur kan kanske också ställas in.

| Sätt | För | Emot |
| --- | --- | --- |
| Sända i pauserna mellan panelens meddelanden | Enkel koppling, panelen kvar | Panelen kan skicka motstridiga kommandon |
| Sitta mellan panelen och värmaren och bara ändra start och stopp | Inga krockar, panelen kvar | Går enheten sönder tappar panelen kontakten |
| Ersätta panelen | Full kontroll | Enheten ansvarar för allt, även säker avstängning |

Krav innan något sänds på datakabeln:

- Hela meddelandet är tolkat, inte bara start och stopp. På liknande värmare innehåller det även gränser för bränslepump, fläkt och glödstift, och fel värden kan ge för mycket bränsle eller överhettning.
- Kontrollsumman är känd och stämmer för alla loggade meddelanden.
- Sändningen krockar inte med panelen.
- Kopplingen är anpassad till datakabelns spänning och stör inte kabeln när ESP32 startar om eller är strömlös.

Annars används den imiterade originalkontrollen.

## Delar

| Del | Värmarenhet | Fjärrkontroll | Kommentar |
| --- | --- | --- | --- |
| ESP32-C3 SuperMini | 1 | 1 | |
| CC1101 433 MHz med antenn | 1 | 1 | Endast 3,3 V |
| MAX6675 | 1 | | Avgastemperatur, 0 till 1024 °C |
| Termoelement typ K, isolerad spets | 1 | | Kontrollera om det finns |
| DS18B20 | 1 | | Rums- eller utblåsluft |
| INA226 | 1 | | Ström och spänning |
| Shunt FL-2C 50 A | 1 | | Kontrollera att den är märkt 75 mV |
| DC/DC-omvandlare | 1 | | Finns. 12 V till 5 V |
| Säkring | 1 | | Nära batteriet, för elektronikens matning |
| OLED SSD1306 0,96" | | 1 | |
| Tryckknapp 12x12 | | 3 | |
| 18650 med laddmodul | | 1 | Finns |

### Motstånd

En sortimentslåda med metallfilmsmotstånd, 1/4 W och 1 %, räcker till allt.

| Värde | Värmarenhet | Fjärrkontroll | Används till |
| --- | --- | --- | --- |
| 4,7 kΩ | 1 | | DS18B20, mellan data och 3,3 V |
| 47 kΩ | 1 | | Datakabeln, i serie till GPIO 20 |
| 82 kΩ | 1 | | Datakabeln, från GPIO 20 till jord |
| 100 kΩ | | 2 | Spänningsdelare för batterimätning |

Värdena till datakabeln gäller om signalen är på 5 V. Mät först:

| Uppmätt spänning | Koppling |
| --- | --- |
| 3,3 V | 10 kΩ i serie, inget motstånd till jord |
| 5 V | 47 kΩ i serie och 82 kΩ till jord, eller 56 kΩ och 100 kΩ |
| 12 V | Koppla inte in. En annan lösning behövs, eftersom batterispänningen varierar |

### Bra att ha

- Kopplingsdäck och kopplingssladdar
- Keramiska kondensatorer, 100 nF
- Säkringshållare och säkring, till exempel 1 A, för elektronikens 12 V-matning
- Krympslang

## Förslag på pinnkoppling

Inte provat på riktig hårdvara. Jämför med märkningen på kortet.

| GPIO | Värmarenhet | Fjärrkontroll |
| --- | --- | --- |
| 0 | I2C SDA (INA226) | Knapp Upp |
| 1 | I2C SCL (INA226) | Knapp OK, kan väcka ur djupsömn |
| 3 | MAX6675 CS | Batterispänning via spänningsdelare |
| 4 | SPI SCK (CC1101 och MAX6675) | SPI SCK (CC1101) |
| 5 | SPI MISO (CC1101 och MAX6675) | SPI MISO (CC1101) |
| 6 | SPI MOSI (CC1101) | SPI MOSI (CC1101) |
| 7 | CC1101 CSN | CC1101 CSN |
| 9 | | Knapp Ner, samma som BOOT-knappen |
| 10 | CC1101 GDO0 | CC1101 GDO0 |
| 20 | Datakabel, bara mottagning, via spänningsdelare | I2C SDA (OLED) |
| 21 | DS18B20 data | I2C SCL (OLED) |

- GPIO 2, 8 och 9 påverkar uppstarten. Håll inte in Ner när fjärrkontrollen startar.
- ESP32-C3 sänder text på GPIO 21 vid uppstart. Koppla därför inte datakabeln dit.
- Knapparna kopplas mellan GPIO och jord, med intern pull-up.
- Alla moduler matas med 3,3 V, så att signalerna inte blir högre än ESP32 tål.

## Strömförsörjning och mätning

- Ställ in DC/DC-omvandlaren på 5 V och mät den **innan** ESP32 kopplas in på 5V-pinnen.
- Om shunten är 50 A / 75 mV är resistansen 1,5 mΩ. INA226 mäter då i steg om ungefär 1,7 mA.
- Ta bort INA226-kortets egen shunt (ofta märkt `R100`) när den externa används.
- Shunten sitter i värmarens plusledning. Mät över shuntens små skruvar.
- Shunten skyddar inte mot överström. Behåll värmarens egen säkring.
- Mata inte fjärrkontrollen från USB och batteri samtidigt utan att ha kontrollerat att det är säkert.

## Originalkontrollens signal

Uppmätt med RTL-SDR och avkodad med `rtl_433` och `tools/frames.py`:

| Egenskap | Värde |
| --- | --- |
| Frekvens och modulering | 433,92 MHz, OOK |
| Kodning | Pulslängd, 33 bitar per ram |
| 1 och 0 | Kort puls cirka 256 µs, lång puls cirka 747 µs |
| Bitperiod | Cirka 1000 µs |
| Paus mellan ramar | Cirka 7186 µs, cirka 39,4 ms från start till start |
| Knappar | ON/OFF, M, UP och DOWN med var sin kod |

Koden är **fast** i alla inspelningar, inte rullande: ON/OFF och M har samma kod vid olika tillfällen, och ingen hel ram avviker för någon av knapparna. Ett kort tryck ger 3-4 ramar, ett längre ger fler. Sista ramen kan vara avbruten.

Koderna finns bara i `include/heater_codes.hpp` och inspelningarna i `private/`. Båda ignoreras av Git och ska inte delas. I en ny kopia av projektet kopierar du `include/heater_codes.example.hpp` till `include/heater_codes.hpp` och fyller i koderna.

Spela in fler tryck, på avstånd från värmaren:

```sh
mkdir -p private/recordings/onoff && cd private/recordings/onoff
rtl_433 -f 433.92M -s 1000k -S all      # avsluta med Ctrl+C
cd ../../..
python3 tools/frames.py private/recordings/onoff/*.cu8
```

## Prova radiosändaren

Programmet i `src/radiotest` imiterar originalkontrollen med CC1101. Sändningen är avstängd från start, slås på med `t` och stängs av igen efter en minut. Effekten är låg, -10 dBm. Inte provat på riktig hårdvara.

```sh
pio run -e radiotest -t upload
pio device monitor -e radiotest
```

1. Koppla CC1101 enligt pinntabellen, med 3,3 V, och skruva på antennen.
2. Kontrollera att programmet hittar CC1101.
3. Spela in den egna sändningen med RTL-SDR på avstånd från värmaren och jämför med originalet med `tools/frames.py`.
4. Prova därefter på plats vid värmaren.

## Fjärrkontrollens menyer

![Fjärrkontrollens skärmbilder](docs/skarmar.png)

- **Upp/Ner** växlar mellan status och mätvärden, och mellan Ja och Nej i frågor.
- **OK** frågar om värmaren ska startas eller stängas av. Bara det som passar värmarens status går att välja. Nej är förvalt vid start och Ja vid stopp.
- Skärmen släcks efter 30 sekunder. Första trycket tänder den bara. Ett nytt fel tänder den också.
- Rapporter äldre än 15 sekunder räknas inte. Då visas *Okänd* och inget kan sändas.
- Reagerar inte värmaren inom 45 sekunder visas *Ingen reaktion*. Kommandot upprepas aldrig automatiskt. Tiden är preliminär.

Prova i terminalen, med en simulerad värmare:

```sh
make -C sim run
```

Piltangenterna och Enter är knapparna. Simulatorn använder den riktiga länken med en låtsasradio, och `k` lägger till störningar. Tangenterna för att störa värmaren visas i simulatorn. Fönstret bör vara minst 128 tecken brett, annars ritas skärmen mindre.

Samma menyer på ESP32-C3 med OLED och knappar, också med simulerad värmare. Ingenting sänds:

```sh
pio run -e remote -t upload
pio device monitor -e remote            # u, n och o fungerar som knapparna
```

## Länken mellan enheterna

Koden finns i `lib/link` och är testad på datorn, men inte kopplad till CC1101 än.

Fjärrkontrollen frågar varannan sekund och värmarenheten svarar med sin status. Kommandon skickas på samma sätt och svaret talar om ifall de togs emot.

- **Signerat:** varje meddelande har en signatur (SipHash-2-4) med en nyckel som bara de två enheterna har. Andra sändare kan inte ge kommandon. Innehållet är signerat men inte hemligt.
- **Går inte att spela upp igen:** ett kommando måste innehålla en engångsbiljett från värmarenhetens senaste svar. Den byts efter varje utfört kommando och gäller högst 20 sekunder.
- **Utförs högst en gång:** tappas svaret sänds samma kommando igen, upp till fem gånger, men värmarenheten utför det bara en gång.
- **Rätt läge:** värmarenheten kontrollerar själv att start eller stopp passar värmarens status.

Skyddet gäller bara den egna länken. Originalkontrollens fasta kod kan fortfarande spelas in och användas av andra, precis som förut, även när värmarenheten sänder den.

Nyckeln ska ligga i `include/link_key.hpp`, som Git ignorerar. Den egna länken ska använda en annan frekvens än originalkontrollen, inom 433-bandet.

## Värmarenhetens logik

Koden finns i `lib/unit` och är testad mot en låtsasvärmare på datorn. Den är inte kopplad till sensorerna och radion än, och läser inte datakabeln.

- **Status:** räknas ut från ström och avgastemperatur. Saknas ett mätvärde i fem sekunder blir statusen okänd.
- **Misslyckad start** visas som fel. Då måste värmaren startas på plats innan fjärrstart fungerar igen. Det gäller även om någon avbryter en start från panelen.
- **Tryck:** ett tryck sänds. Reagerar inte strömmen inom tre sekunder var skärmen släckt, och ett tryck till sänds. Aldrig fler än två per kommando.
- **Efter ett kommando** är enheten upptagen i 20 sekunder, så att panelens skärm hinner släckas.

Alla gränser finns i `Limits` i `lib/unit/unit.hpp` och är **preliminära**. De måste bestämmas från loggar av den riktiga värmaren. Störst osäkerhet:

- Syns ett stopp på strömmen inom tre sekunder? Annars sänds ett andra tryck i onödan när skärmen redan var tänd.
- Hur länge är panelens skärm tänd?
- Hur mycket varierar strömmen vid normal drift?

## Testa sensorerna

Programmet i `src/sensortest` läser alla sensorer en gång per sekund och skriver ut CSV. Det styr ingenting.

```sh
pio test -e native            # testar omräkningarna på datorn
pio run -t upload             # bygger och laddar upp till ESP32-C3
pio device monitor            # visar värdena
```

Spara en logg:

```sh
mkdir -p logs
pio device monitor --quiet | tee logs/start-1.csv
```

- Prova först med bara USB och sensorerna, utan värmaren. Tomt fält betyder att sensorn inte svarar.
- Mata ESP32 från **antingen** USB eller DC/DC-omvandlaren, inte båda.
- När INA226 mäter på värmaren måste ESP32 och 12 V-batteriet ha gemensam jord.
- Visar strömmen minus är shuntens mätledningar omkastade.
- MAX6675 visar 0 även när det är kallare än 0 °C.
- Hittas inte serieporten vid uppladdning: håll in BOOT, tryck på RESET och släpp BOOT.

## Mäta på datakabeln

Görs med oscilloskop innan något kopplas till ESP32:

1. Ta reda på vilken ledning som är minus, plus och data. Lita inte på färgerna.
2. Koppla mätjorden till minus och mätspetsen till data.
3. Mät den högsta spänningen. Den avgör [motstånden](#motstånd).
4. Mät den kortaste pulsen. 40 µs motsvarar 25 000 baud, som många liknande värmare använder.

Koppla aldrig datakabeln direkt till ESP32. ESP32 och värmaren måste ha gemensam jord.

## Koppla in datakabeln

ESP32 kopplas parallellt på datakabeln och lyssnar bara. Panelen sitter kvar som vanligt. Schemat gäller när signalen är på 5 V, se [motstånden](#motstånd) för andra spänningar. Inte provat på riktig hårdvara.

```
Värmare ---- plus -------------------- Panel    (kopplas inte till ESP32)
Värmare ---- minus ----*-------------- Panel
Värmare ---- data -----|----*--------- Panel
                       |    |
                       |  [47 kΩ]
                       |    |
                       |    *--------- GPIO 20
                       |    |
                       |  [82 kΩ]
                       |    |
                       *----*--------- GND
```

`*` är en förbindelse. Dataledningen korsar inte minus. Sätt motstånden nära ESP32 och håll sladdarna korta.

Strömförsörjning, använd aldrig båda samtidigt:

| När | Matning |
| --- | --- |
| Loggning | USB från datorn, helst en bärbar på batteri |
| Färdigt bygge | 12 V-batteri, säkring, DC/DC på 5 V, sedan ESP32:s 5V och GND |

Ta inte ström från panelens kabel.

Första inkopplingen:

1. Låt värmaren vara avstängd och helt nedkyld. Bryt sedan dess 12 V.
2. Koppla minus först och sedan data via motstånden, men vänta med GPIO 20. Kontrollera att inget är kortslutet.
3. Slå på värmarens 12 V och mät i punkten där GPIO 20 ska sitta. Den ska vara högst 3,3 V.
4. Bryt värmarens 12 V igen, koppla in GPIO 20 och anslut USB.
5. Slå på värmarens 12 V och starta loggen.

Koppla bort dataledningen om panelen beter sig konstigt.

## Logga datakabeln

Programmet i `src/datalog` skriver ut varje meddelande på datakabeln med tid, tid sedan förra, längd och innehåll. Det sänder aldrig på kabeln. Mät kabeln och koppla in spänningsdelaren först.

```sh
pio run -e datalog -t upload
mkdir -p logs
pio device monitor -e datalog --quiet | tee logs/data-1.csv
```

- Hastigheten är 25 000 baud. Ändra `DATALOG_BAUD` i `platformio.ini` om mätningen visar något annat.
- Signalen ska vara hög i vila. Är den låg sätter du `DATALOG_INVERT` till 1.
- Rapporteras mottagningsfel är hastigheten, polariteten eller kopplingen fel. Det är normalt när datakabeln inte är inkopplad men spänningsdelaren är det.
- Anteckna klockslag för start, stopp och när skärmen tänds och släcks, så att loggen går att tolka.

## Plan

1. Få igång varje sensor för sig på värmarenheten.
2. Mät spänning och hastighet på datakabeln med oscilloskop.
3. Logga datakabeln, ström och temperaturer under några starter och stopp med värmarens vanliga styrning.
4. Tolka datakabeln och jämför med mätningarna. Välj sedan om start och stopp ska gå via datakabeln eller radion.
5. Få radiolänken att fungera åt båda hållen och visa status på fjärrkontrollen.
6. Spela in originalkontrollen med RTL-SDR och ta reda på frekvens, modulering och kod.
7. Prova start och stopp med den valda metoden, på plats vid värmaren.
8. Koppla ihop start och stopp med fjärrkontrollen och statusen.

## Att ta reda på

- [ ] Värmarens modell och artikelnummer
- [x] Värmaren har en egen fjärrkontroll på 433 MHz
- [x] Originalkontrollens frekvens, modulering och kod
- [x] Koden är fast
- [x] Koden för ON/OFF är bekräftad
- [x] Ett kort tryck ger 3-4 ramar
- [ ] Ska start och stopp gå via datakabeln eller genom att imitera originalkontrollen?
- [x] Originalkontrollen har samma knapp för start och stopp
- [x] Ett kort tryck väcker skärmen, ett till startar eller stänger av
- [x] Skärmen sitter på värmarens panel
- [ ] Sänds samma signal vid båda trycken? (undersöks med RTL-SDR)
- [ ] Hur länge är skärmen vaken efter ett tryck?
- [ ] Hur snabbt syns start och stopp på strömmen?
- [ ] Syns det på strömmen när skärmen tänds?
- [ ] Hur ser strömmen ut vid avstängning? Glödstiftet kan gå igång även då och likna en start.
- [ ] Vad ska värmarenheten göra om kontakten med fjärrkontrollen bryts när värmaren är igång?
- [ ] Vilka ledningar går till panelen, och vilken är data?
- [ ] Datakabelns spänning och hastighet
- [ ] Syns status, felkoder och om skärmen är vaken på datakabeln?
- [ ] Är shunten märkt 75 mV?
- [x] Temperaturkortet är MAX6675
- [ ] Önskad räckvidd

## Säkerhet

- Stäng av med värmarens eget stoppkommando, aldrig genom att bryta strömmen. Den måste få kyla ner sig.
- Låt värmarens egna skydd vara kvar.
- Ha en kolmonoxidvarnare där folk vistas.
- Fjärrstart får bara användas när avgaserna leds ut och inget brännbart står nära.

## Referenser

- Afterburner av Ray Jones, ett ESP32-projekt för liknande värmare. Om det passar den här modellen är inte kontrollerat.

## Licens

Copyright (C) 2026 lemssmel

Projektet får användas, ändras och spridas enligt [GNU General Public License version 3](LICENSE) (GPL-3.0-only). Det lämnas utan garantier.

Biblioteken som hämtas vid bygget har egna licenser: OneWire (MIT-liknande), DallasTemperature (LGPL) och Arduino-stödet för ESP32 (LGPL-2.1-or-later).
