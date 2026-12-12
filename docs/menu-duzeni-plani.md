# Menü düzeni planı (MD-UV390 Plus 10W, TA8BMO yazılımı)

Durum: yalnızca plan. Kod değişmedi.
Sıra: önce **1. aşama** (6 madde), sonra **2. aşama** (bu menü düzeni).

---

## 1. aşama: önce yapılacak 6 madde

1. A/B kutusunda "Bekliyor" yazısı ve geri sayım çubuğu kalkacak. Bekleme süresi çalışmaya devam edecek, yalnızca görünmeyecek. O satırda bölge/kanal ya da mesafe yazacak.
2. Üst satıra GPS simgesi eklenecek:
   - Gri: konum aranıyor.
   - Sarı: uydu görüyor, fix yok.
   - Yeşil: fix var.
   - GPS kapalıysa simge görünmeyecek.
   Simge A/B, kanal ve VFO ekranlarında olacak.
3. Ana menüye "Canlı tuş takımı" görünümü eklenecek. Kadran ve Skala'nın yanında üçüncü seçenek olacak:
   - 3×4 karo, tuş takımıyla aynı düzende. Numaraya basınca o sayfa açılır.
   - Her karoda canlı bilgi, en altta seçili karonun ayrıntısı.
   - Karoların içeriği tek bir tablodan okunacak. Böylece 2. aşamada yalnızca bu tablo değişir.
4. Açılışta VFO A 145.500, VFO B 433.500 frekansında başlayacak. Diğer VFO ayarları korunur.
5. Taşan yazılar düzeltilecek:
   - Yazılım Bilgisi 1/4 sayfasında "Derleme" satırında yalnızca tarih kalacak, saat çıkacak.
   - "Revizyon/…" satırı kısalacak, değer etikete binmeyecek.
   - Kural: değer sığmıyorsa küçük yazıya geçer, yine sığmıyorsa alt satıra iner.
   - Kullanıcının göndereceği diğer fotoğraflardaki hatalar da bu maddeye eklenecek.
6. Gereksiz sayfalar kaldırılacak:
   - RAM sayfası kalkacak. Pil grafiğinden sonra sayfalar başa döner.
   - Çalışma süresi (uptime) sayfasının boşta kalan kodu temizlenecek.
   - "P25 Test" sayfasına dokunulmayacak. Menüde zaten görünmüyor ve All Mode aynı kodu kullanıyor.

---

## 2. aşama: menü düzeni

### 2.1 Bugünkü durum (koddan çıkarıldı)

**Ana menü** (13 giriş):
Bölge, Kişiler, Kanal Ayrıntısı, RSSI, Yazılım Bilgisi, Seçenekler, Son Duyulanlar, Radyo Bilgileri, Uydu, GPS, Kayıtlar, Kılavuz, Telsiz Kurulumu.

**Kişiler:** Kişi listesi, FM DTMF Kişileri, Yeni Kişi, 5T Kişileri.
FM DTMF Kişileri ile 5T Kişileri aynı listedir.

**Seçenekler** (10 alt sayfa):
- **Genel Seçenekler:** tuş uzun basma süresi, tuş tekrar süresi, tuş otomatik kilidi, hotspot tipi, sıcaklık kalibrasyonu, pil kalibrasyonu, ekonomi seviyesi, güvenli açılış, otomatik kapanma (APO), RF ile APO, uydu elle/otomatik, GPS, 5-Ton standardı.
- **Radyo Seç.:** TX frekans sınırları, DMR monitör süresi, tarama gecikmesi, tarama adım süresi, tarama modu, açılışta tarama, VHF/220/UHF varsayılan squelch, PTT kilitleme, özel çağrılar, kullanıcı gücü, DMR CRC.
- **Dijital Modlar:** P25 TG ve NAC, NXDN TG, ID, RAN, frekans düzeltme ve tarama, YSF DG-ID, M17 hedef ve CAN, D-STAR modül, reflektör, numara ve reflektör modülü, P25 trunk.
- **Ekran Seç.:** parlaklık, gece parlaklığı, kapalı parlaklık, arka ışık modu, zaman aşımı, ters ekran, otomatik gece, kişi gösterim sırası, kişi bölme, başlıkta pil birimi, genişletilmiş bilgi, görsel ses seviyesi, tüm LED'ler, zaman dilimi, UTC/yerel saat, mesafe göster, klasik ekran, menü görünümü, parola görünümü.
- **Ses Seç.:** zaman aşımı bip sesi, bip ses seviyesi, DMR bip, RX bip, konuşmacı başlangıç bip sesi, DMR ve FM mikrofon kazancı, VOX eşiği ve kuyruğu, sesli yönlendirme, DMR RX AGC.
- **Dil**
- **Radyo Ayarı:** kalibrasyon.
- **Tema Seç.**
- **APRS options:** başlık İngilizce kalmış.
- **A/B Dinleme**

**Kanal Ayrıntısı** (30 satır):
ad, RX, TX, mod, DMR ID, CC, TS, RX grup, kişi, RX CSS, TX CSS, 5T, 5T cevap, bant, adım, TOT, sadece RX, zon atla, tümünde atla, VOX, güç, squelch, bip yok, eco yok, TA TX TS1/TS2, APRS, DMO zorla, giriş tonu testi, kanalı sil.

**Kayıtlar:** APRS Kaydı, Çağrı Kaydı (5T/DTMF), Dinleme Kaydı, Mors Kaydı.

**Telsiz Kurulumu:** Yeni Zon, Yeni Kanal, Zonları Düzenle, Çağrı İşareti, APRS Ayarları (profiller), Açılış Parolası.

**Radyo Bilgileri sayfaları:** pil, saat, tarih, konum, sıcaklık, pil grafiği, (RAM), (uptime), alarm.

**Hızlı menü, kanal ekranı:** VFO'ya kopyala, VFO'dan kopyala, FM filtresi, DMR filtresi, CC taraması, TS filtresi, talkaround, mesafeye göre sırala.

**Hızlı menü, VFO ekranı:** TX↔RX değiştir, ikisini RX yap, ikisini TX yap, FM filtresi, DMR filtresi, CC taraması, TS filtresi, VFO'dan yeni kanal, ton taraması, ikili tarama, frekans bağlama, yakın sinyal bulucu.

**Yalnızca tuşla açılan özellikler** (menüde yok):

| Tuş | Özellik |
|---|---|
| 0 kısa | Ton bulucu |
| 0 uzun | 5-Ton çağrı (DMR kanalında DMR bulucu) |
| * kısa | Mors gönderme. Oradan * ile Mors kaydı, bir kez daha * ile antrenman. |
| * uzun | Tilki avı |
| # uzun (VFO) | Spektrum taraması |
| SK1 basılı + ses düğmesi | Parlaklık |
| APRS Kaydı içinde * | APRS mesajı, WhatsApp, e-posta |

### 2.2 Tespit edilen sorunlar

1. **Aynı konu birkaç yere dağılmış.**
   - APRS dört yerde: Seçenekler > APRS options, Telsiz Kurulumu > APRS Ayarları, Kayıtlar > APRS Kaydı, ayrıca mesaj ekranı yalnızca APRS Kaydı içinden açılıyor.
   - GPS üç yerde: ana menüde GPS, Genel Seçenekler'de GPS aç/kapa, Ekran'da zaman dilimi.
   - Uydu iki yerde: ana menüde Uydu, Genel Seçenekler'de uydu elle/otomatik.
   - Kanal işleri üç yerde: Kanal Ayrıntısı ana menüde, yeni kanal Telsiz Kurulumu'nda, kanal silme Kanal Ayrıntısı'nın en altında.
   - Saat iki yerde: saati Radyo Bilgileri'nden kuruyorsun, zaman dilimini Ekran'dan.
   - Kalibrasyon iki yerde: pil ve sıcaklık kalibrasyonu Genel'de, radyo kalibrasyonu Seçenekler'de.
2. **"Genel Seçenekler" karışık bir torba.** Tuş zamanlayıcısı, hotspot tipi, kalibrasyon, GPS, uydu ve 5-Ton standardı birbiriyle ilgisiz.
3. **Önemli araçlar gizli.** Ton bulucu, 5-Ton çağrı, DMR bulucu, Mors, tilki avı, spektrum, yakın sinyal bulucu ve parlaklık kısayolu menüde yok, yalnızca kılavuzu okuyan bilir. Giriş tonu testi de Kanal Ayrıntısı'nın 29. satırında saklı.
4. **Tehlikeli ayarlar günlük ayarların yanında duruyor.** Radyo Ayarı (kalibrasyon), TX frekans sınırları, DMR CRC ve kullanıcı gücü yanlışlıkla değiştirilebilir.
5. **İsimler tutarsız.** Bölge ile Zon, Radyo ile Telsiz karışık kullanılıyor; "APRS options" İngilizce. "Ekran Seç." gibi kısaltmalar ve "RSSI" gibi teknik adlar var. "Radyo Ayarı" aslında kalibrasyon demek.
6. **Aynı liste iki adla iki kez görünüyor:** 5T Kişileri ve FM DTMF Kişileri.
7. **Bilgi sayfaları dağınık.** Son Duyulanlar ana menüde, Kayıtlar ayrı bir girişte. Radyo Bilgileri ve Yazılım Bilgisi iki ayrı giriş.
8. **A/B Dinleme Seçenekler'in en altında.** Oysa bir ayar değil, kullanım modu; sık açılıp kapanır.
9. **Uzun listeler.** Ekran Seç. 19, Kanal Ayrıntısı 30 satır. İstenen satıra gitmek çok kaydırma istiyor.

### 2.3 Yeni düzen önerisi

İlkeler:
- Bir ayar tek bir yerde olur.
- En fazla iki adımda bulunur.
- Sık kullanılan üstte, tehlikeli olan en sonda ve uyarılı.
- Yeni düzen, ana menüdeki 12 karoya (tuş takımı) birebir oturur.

| Tuş | Karo | İçinde |
|---|---|---|
| 1 | **Kanal ve Zon** | Zon listesi · Kanal Ayrıntısı · Yeni Kanal · Yeni Zon · Zonları Düzenle · Kanalı Sil |
| 2 | **Kişiler** | DMR Kişileri · Yeni Kişi · 5T/DTMF Kişileri (tek liste) |
| 3 | **Kayıtlar** | Son Duyulanlar · Çağrı Kaydı (5T/DTMF) · Dinleme Kaydı · Mors Kaydı |
| 4 | **Araçlar** | Ton Bulucu · Giriş Tonu Testi · 5-Ton Çağrı · DMR Bulucu · Mors Gönder/Antrenman · Tilki Avı · Spektrum · Yakın Sinyal · Sinyal Ölçer (RSSI) |
| 5 | **APRS** | İstasyonlar (APRS Kaydı) · Mesaj · WhatsApp · E-posta · Beacon Ayarları · APRS Profilleri |
| 6 | **GPS ve Saat** | GPS Durumu · GPS Aç/Kapa · Saat ve Tarih · Zaman Dilimi · UTC/Yerel |
| 7 | **Uydu** | Uydu Takibi · Elle/Otomatik |
| 8 | **Ses** | Ses Seç. olduğu gibi · Sesli Yönlendirme |
| 9 | **Ekran** | Parlaklık grubu · Görünüm (Klasik, Menü görünümü, Parola görünümü, Tema) · Dil · Bilgi (kişi sırası, mesafe, pil birimi, LED) |
| * | **Telsiz** | A/B Dinleme · Tarama · Squelch · PTT · Güç · Ekonomi · Otomatik Kapanma · Tuş Kilidi · Dijital Modlar · DMR (monitör, özel çağrı, CRC) · 5-Ton Standardı · Hotspot |
| 0 | **Sistem** | Çağrı İşareti · Açılış Parolası · Telsiz Bilgisi (pil, sıcaklık, alarm + yazılım sürümü) · **Gelişmiş ⚠** (TX sınırları, pil ve sıcaklık kalibrasyonu, Radyo Kalibrasyonu) |
| # | **Kılavuz** | Konu listesi |

Ek kolaylıklar:
- **Hızlı Ayarlar paneli:** kanal ekranında tek tuşla açılır, tuşu sonra seçeriz. Tek ekranda güç, squelch, A/B, GPS, Dinleme Kaydı, parlaklık, ekonomi ve VOX bulunur. Her biri yön tuşlarıyla anında değişir.
- **Uzun sayfalar gruplara bölünür.** Kanal Ayrıntısı'nda Temel (ad, frekans, mod, bant, güç, squelch), Ton ve 5-Ton, DMR, Tarama/Atlama ve Gelişmiş başlıkları olur. Ekran sayfası da aynı şekilde bölünür.
- **İsimler tek dile oturur.** "Zon", "Telsiz", "Kalibrasyon" kullanılır; "APRS options" çevrilir; kısaltmalar kalkar.
- **Gizli kısayollar çalışmaya devam eder** (0, *, #, SK1). Araçlar menüsünde her satırın sağında kısayolu yazar, örneğin "Ton Bulucu   0".

### 2.4 Dikkat edilecekler ve senaryolar

- **Kayıtlı QuickKey'ler:** Telsizdeki kısayol tuşları menü satırlarının sırasını saklıyor. Kodda "sona eklendi, QuickKey kaymasın" notları var. Bu yüzden ayarların içteki numaraları değişmeyecek, yalnızca gösterilen gruplama değişecek. Eski kısayollar aynı ayara gitmeye devam eder. Plan yeni QuickKey'lerin de doğru çalıştığını denetlemeyi içeriyor.
- **CPS uyumu:** Ayarların saklandığı yer ve biçim değişmez. CPS ile yazılan codeplug ve ayarlar aynen geçerli kalır.
- **Diller:** Yeni başlıklar beş dilde de eklenecek (TR, EN, ES, RU, DE). Ana menü etiketleri dil tablosundaki sıra numarasıyla bulunuyor ve bunlar `_Static_assert` ile korunuyor. Yeni metinler tablonun sonuna eklenecek.
- **Sesli yönlendirme:** Yeni başlıkların hazır ses kaydı yok. Ya mevcut kayıtlardan birleştirilecek ya da harf harf okunacak. Bu ayrıca denetlenecek.
- **Klasik görünüm:** "Klasik" seçen kullanıcı da yeni gruplamayı eski liste görünümünde görür. Kadran, Skala ve Canlı tuş takımı aynı tablodan beslenir.
- **Kalibrasyon ve PA tabloları:** Kurala göre bunlara dokunulmaz. Yalnızca menüdeki yerleri değişir: "Sistem > Gelişmiş" altına taşınır ve girişte uyarı ekranı çıkar ("Yanlış ayar yayını bozar. Devam?" Hayır seçili başlar).
- **Bellek:** Yeni kod yine `.hiconst` bölümüne yazılacak. Yaklaşık 3–6 KB beklenir. Her adımda boyut kontrol edilecek.
- **Geri dönüş:** Kullanıcı eski düzeni isterse Ekran > Görünüm'e "Menü düzeni: Yeni/Eski" seçeneği konur. Eski liste kodda kalır.
- **A/B ve dijital modlar:** A/B açıkken menüye girilince yalnızca seçili taraf dinleniyor (kılavuzda yazıyor). Bu davranış değişmez. All Mode açıkken Telsiz > Dijital Modlar ayarları, kanal ekranına dönmeden geçerli olmalı. Bu ayrıca test edilecek.
- **Kılavuz:** Menü yolları değişeceği için kılavuzdaki bütün "Menü > …" yolları güncellenecek (5 dil). Bu adım unutulursa kılavuz yanlış yeri gösterir.
- **Yükseltme:** Eski sürümden gelen telsizde ayarlar silinmez, yalnızca menü yeni görünür. İlk açılışta "Menü yenilendi, Kılavuz > Menü" bilgisi bir kez gösterilebilir.

### 2.5 "Nerede bu?" senaryoları (yeni düzende)

| İstek | Yol |
|---|---|
| Squelch'i değiştirmek | Telsiz > Squelch (ya da Hızlı Ayarlar) |
| Gücü düşürmek | Hızlı Ayarlar > Güç |
| Rölenin tonunu bulmak | Araçlar > Ton Bulucu (ya da 0) |
| Röleyi açan tonu bulmak | Araçlar > Giriş Tonu Testi |
| Yeni kanal eklemek | Kanal ve Zon > Yeni Kanal |
| Kanalı silmek | Kanal ve Zon > Kanalı Sil |
| Kanalın tonunu değiştirmek | Kanal ve Zon > Kanal Ayrıntısı > Ton |
| Saati düzeltmek | GPS ve Saat > Saat ve Tarih |
| Zaman dilimini değiştirmek | GPS ve Saat > Zaman Dilimi |
| APRS beacon'ı açmak | APRS > Beacon Ayarları |
| WhatsApp göndermek | APRS > WhatsApp |
| Kimin konuştuğuna bakmak | Kayıtlar > Son Duyulanlar |
| Kaçırılan yayını dinlemek | Kayıtlar > Dinleme Kaydı |
| Ekranı kısmak | Hızlı Ayarlar > Parlaklık (ya da SK1 + ses düğmesi) |
| A/B'yi açmak | Telsiz > A/B Dinleme (ya da Hızlı Ayarlar) |
| Mors çalışmak | Araçlar > Mors |
| Uydu geçişine bakmak | Uydu |
| Dili değiştirmek | Ekran > Dil |
| Parolayı değiştirmek | Sistem > Açılış Parolası |
| Pil durumu | Sistem > Telsiz Bilgisi (canlı tuş takımında karonun üstünde de yazar) |

### 2.6 Uygulama sırası (2. aşama)

1. Menü tablosunu yeni gruplamaya göre kur. İç numaralar aynı kalır.
2. Araçlar, APRS ve GPS/Saat gibi "toplayıcı" alt menüleri ekle. Bunlar var olan ekranları açar, yeni ekran yazılmaz.
3. Genel, Radyo ve Ekran sayfalarını bölüp satırları yeni yerlerine dağıt.
4. Kanal Ayrıntısı'na grup başlıkları ekle.
5. Gelişmiş bölümünü ve uyarı ekranını ekle.
6. Hızlı Ayarlar panelini ekle.
7. İsimleri ve beş dildeki metinleri düzenle.
8. Kılavuzu güncelle (5 dil).
9. Denetim: derleme, bellek boyutu, QuickKey'ler, Klasik görünüm, A/B, All Mode, sesli yönlendirme.

Bu aşama telsizde adım adım denenmeli. Her adım ayrı bir .bin olarak teslim edilir, sorun çıkarsa bir öncekine dönülür.
