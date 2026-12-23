# DieselHeaterRemote

Fjärrkontroll med feedback till en dieselvärmare från Jula.

**Status:** planering, ingen kod än.

## Mål

- Starta, stoppa och ställa in värmaren på avstånd.
- Se vad värmaren faktiskt gör: status, temperatur, spänning och felkoder.

## Preliminär plan

1. Ta reda på värmarens modell och hur panelen är kopplad.
2. Mät spänningen på datakabeln och bara lyssna på trafiken.
3. Tolka status och felkoder.
4. Skicka kommandon: start, stopp och effekt.
5. Bygg fjärrkontrollen.

Tänkt hårdvara: en ESP32 vid värmaren, med 12 V-matning och nivåanpassning till 3,3 V.

## Att ta reda på

- [ ] Modell och artikelnummer
- [ ] Antal ledningar till panelen och deras färger
- [ ] Medföljande fjärrkontroll eller Bluetooth?
- [ ] Mobil eller egen dosa?
- [ ] Räckvidd

## Säkerhet

- Stäng av med värmarens eget stoppkommando, aldrig genom att bryta strömmen. Den måste få kyla ner sig.
- Låt värmarens egna skydd vara kvar.
- Ha en kolmonoxidvarnare där folk vistas.
- Fjärrstart får bara användas när avgaserna leds ut och inget brännbart står nära.

## Referenser

- Afterburner av Ray Jones, ett ESP32-projekt för liknande värmare. Om det passar den här modellen är inte kontrollerat.
