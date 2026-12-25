// Codeplug editor: channels, zones, contacts, TG lists, callsign/DMR ID; .g77 save and CSV.
// Works on a Codeplug (model.js). Loaded after app.js: app.js calls editorLoad(image) after a
// read or an opened file, and editorRefresh() when the language changes.
'use strict';

Object.assign(CPS_TEXT.tr, {
  new_channels: 'Kanal ekle', new_contacts: 'Kişi ekle', new_zones: 'Bölge ekle', new_tgLists: 'TG listesi ekle',
  editItem: 'Düzenle', edReset: 'Filtreleri temizle',
  channelSearch: 'Kanal adı, numara veya frekans ara', allModes: 'Tüm modlar', allZones: 'Tüm bölgeler',
  records: 'kayıt', noMatches: 'Aramanıza uygun kayıt bulunamadı.', noRecords: 'Henüz kayıt yok.',
  modeSettings: 'Mod ayarları', options: 'Kanal seçenekleri',
  edDirty: 'Kaydedilmedi',
  edClean: 'Güncel', edApply: 'Ayarları kaydet',
  edSave: '.g77 indir',
  edExportCsv: 'CSV olarak dışa aktar',
  edImportCsv: 'CSV içe aktar',
  edCsvHint: 'CSV dosyaları resmi CPS\'teki gibidir: Channels.csv, Contacts.csv, TG_Lists.csv, Zones.csv. İçe aktarırken yalnızca seçtiğiniz tablolar değişir. All Mode ayarlarını taşımak için .g77 kullanın.',
  edModel: 'Güç etiketleri',
  edCallsign: 'Çağrı adı', edDmrId: 'DMR ID',
  tabChannels: 'Kanallar', tabZones: 'Bölgeler', tabContacts: 'Kişiler', tabTgLists: 'TG listeleri',
  edFilter: 'Ara…', edAdd: '+ Yeni', edFull: 'Yer kalmadı.',
  colNo: 'No', colName: 'Ad', colMode: 'Mod', colRx: 'RX MHz', colTx: 'TX MHz', colInfo: 'Ayrıntı',
  colId: 'ID', colType: 'Tür', colCount: 'Sayı', colMembers: 'İçindekiler',
  analog: 'Analog', none: 'Yok', master: 'Ana ayar',
  fTg: 'Konuşma grubu (TG)', fNac: 'NAC (onaltılık)', fRan: 'RAN', fDgid: 'DG-ID',
  fNxdnId: 'NXDN ID (0 = otomatik)', fCorrection: 'TX frekans düzeltmesi (62,5 Hz adım)',
  fCan: 'CAN', fTarget: 'Hedef', fReflector: 'Yansıtıcı numarası', fReflectorType: 'Yansıtıcı türü',
  fModule: 'Hotspot modülü', fReflectorModule: 'Yansıtıcı modülü', fTrunk: 'P25 trunk',
  targetEcho: 'Yankı', targetInfo: 'Bilgi', targetLink: 'Bağlan', targetUnlink: 'Ayrıl', targetChannel: 'Kanal adı',
  trunkTg: 'Seçili TG', trunkAll: 'Tüm TG’ler', numberAuto: 'Boş = otomatik',
  eModeNumber: '{field} için {min}–{max} arasında bir değer girin.',
  autoModeHint: 'Telsiz frekanstaki modu kendisi bulur ve çözer: FM, DMR, P25, YSF, NXDN, M17, D-STAR. PTT son duyulan modda cevap verir. Buradaki DMR ayarları DMR çağrıları içindir. v2.1 gerekir; daha eski bir firmware bunu normal bir DMR kanalı olarak kullanır.',
  allModeFirmware: 'Bu kanal için kanal başına modları destekleyen TA8BMO firmware’i gerekir. All Mode’a geçiş, varsa kanala özel DMR kimliğini ve 5-Ton ANI kaydını sıfırlar.',
  group: 'Grup', private: 'Özel', allCall: 'Herkese',
  fName: 'Ad', fRx: 'RX frekansı (MHz)', fTx: 'TX frekansı (MHz)', fMode: 'Mod', fPower: 'Güç', fTot: 'TOT (saniye)',
  fBw: 'Kanal genişliği', fRxTone: 'RX ton', fTxTone: 'TX ton', fToneHint: 'Örn. 88.5 veya D023N; boş = yok', fSql: 'Susturma',
  fCc: 'Renk kodu', fTs: 'Zaman dilimi', fContact: 'Kişi (isteğe bağlı)', fTgList: 'TG listesi', fChannelTg: 'Kanal TG / ID', fChannelCall: 'Çağrı türü', eChannelTg: 'Geçerli TG/ID girin (1–16777215).', eChannelContactFull: 'Kişi belleği dolu.',
  fRxOnly: 'Yalnız dinle', fVox: 'VOX', fZoneSkip: 'Bölge taramasında atla', fAllSkip: 'Tüm taramada atla',
  fNoBeep: 'Bip yok', fNoEco: 'Eko yok', fId: 'ID', fType: 'Çağrı türü', fTsOverride: 'Zaman dilimi seçimi', fTsNone: 'Kanaldaki gibi',
  fZoneChannels: 'Bölgedeki kanallar (en çok 80)', fListContacts: 'Listedeki kişiler (en çok 32)', fAddItem: 'Ekle',
  off: 'Kapalı', ok: 'Uygula', cancel: 'Vazgeç', del: 'Sil', up: '↑', down: '↓', remove: '✕',
  confirmDelete: '"{name}" silinsin mi?',
  eName: 'Ad boş olamaz.', eFreq: 'Frekans 100–600 MHz arasında olmalı.', eTone: 'Ton anlaşılmadı: {v}', eId: 'ID 1 ile 16777215 arasında olmalı.',
  wBand: 'Uyarı: bu frekans telsizin bantları (136–174 / 400–480 MHz) dışında.',
  csvDone: '✓ İçe aktarıldı: {files}.', csvProblems: '{n} satırda sorun var (atlandı ya da eksik kaldı):', csvNone: 'Tanınan CSV dosyası yok (Channels.csv, Contacts.csv, TG_Lists.csv, Zones.csv).',
  csvRefused: 'İçe aktarılmadı, kodplug değişmedi:', csvBadHeader: 'başlık satırı "{h}" ile başlamıyor (resmî CPS biçimi değil)', csvEmpty: 'dosyada satır yok', csvNoValid: 'geçerli satır yok',
  csvConfirmHead: 'CSV dosyaları tabloların yerine geçecek:', csvGpsKept: '{n} kanalın yerine adı ve frekansı farklı bir kanal geliyor; CSV\'de konum sütunu olmadığı için eski kanalın GPS konumu bu kanallarda kalacak: {list}', csvGpsDisable: 'Bu {n} kanalda eski GPS konumu kullanılmasın mı?\n\nTamam: "Konumu kullan" kapatılır (koordinatlar silinmez, sonra yeniden açılabilir).\nİptal: konum olduğu gibi kalır.', csvModeLoss: '{n} All Mode kanalı DMR/FM\'e dönecek (CSV bu ayarları taşımaz, kanal adı ya da frekansı değişti): {list}', csvCancelled: 'İptal edildi, kodplug değişmedi.',
  fAprsDmrHint: 'DMR kanalında beacon, profilin kendi frekansından FM olarak gider.', fAprsDmrNone: 'DMR kanalında APRS için profilde ayrı bir gönderme frekansı olmalı (APRS sekmesi).',
  pAmbiguous: 'bu adda birden çok kayıt var, hangisi olduğu belli değil', pFreq: 'frekans MHz olarak 100–600 arasında olmalı (örnek 145.50000)',
  csvMissing: 'gerekli sütunlar yok: {h}', csvDupColumn: '"{h}" sütunu iki kez var',
  csvBlocked: 'İçe aktarılmadı, kodplug değişmedi. Önce bu satırları düzeltin:',
  csvIgnored: 'Bu sütunlar okunmayacak: {list}', csvChanged: '• Değişen ya da yeni kanal: {n}',
  csvLostZone: '• Silinecek zon üyeliği: {n}', csvLostTgl: '• Silinecek TG listesi üyeliği: {n}', csvLostContact: '• Kişi bağlantısı kopacak kanal: {n}', csvLostTglLink: '• TG listesi bağlantısı kopacak kanal: {n}',
  csvUndo: 'İçe aktarmayı geri al', csvUndone: 'İçe aktarma geri alındı, kodplug eski hâline döndü.',
  pColumns: 'sütun eksik', pValue: 'geçersiz değer', pFull: 'tablo dolu', pContact: 'kişi bulunamadı', pTgList: 'TG listesi bulunamadı',
  pChannel: 'kanal bulunamadı', pTone: 'bant genişliği, ton ya da susturma anlaşılmadı', line: 'satır',
  tabRadio: 'Telsiz ayarları', bootSection: 'Açılış ekranı', vfoSection: 'VFO başlangıç frekansları',
  tabAprs: 'APRS', aprsProfile: 'APRS profili', aprsPosition: 'Beacon ve konum', aprsNew: 'Yeni profil', aprsDelete: 'Profili sil', aprsName: 'Profil adı', aprsSsid: 'Gönderici SSID', aprsPath1: 'Yol 1', aprsPath2: 'Yol 2', aprsSymbol: 'Sembol', aprsComment: 'Yorum', aprsTx: 'Beacon TX frekansı (MHz, boş = kanal)', aprsLatitude: 'Enlem', aprsLongitude: 'Boylam', aprsFixed: 'Bu sabit konumu kullan', aprsAmbiguity: 'Konum hassasiyeti', aprsNoProfiles: 'Henüz APRS profili yok.', aprsSaved: 'APRS profili codeplug’a kaydedildi.', aprsInvalid: 'Ad, SSID, yol, sembol, frekans veya koordinat değerlerini kontrol edin.', fAprsProfile: 'APRS profili',
  bootPicture: 'Görsel', bootText: 'Yazı', bootLine1: '1. satır', bootLine2: '2. satır',
  passwordEnabled: 'Açılış parolası', password: 'Parola (1–6 rakam)', radioSettingsHint: 'Görsel için 128×64 resim seçin. Melodi .bin dosyası 512 bayt olmalı.',
  vfoA: 'VFO A', vfoB: 'VFO B', rxStart: 'RX frekansı (MHz)', txStart: 'TX frekansı (MHz)',
  radioSettingsSaved: 'Değişiklikler uygulandı. Kalıcı olması için dosyayı kaydedin ya da telsize yazın.',
  vfoBootMode: 'Açılışta', vfoBootLast: 'Son frekanstan devam et', vfoBootFixed: 'Her açılışta bu frekans',
  vfoBootHint: 'Son frekans: telsiz kapandığı frekansta açılır. Sabit: telsiz her açılışta buradaki frekansta açılır; kullanırken istediğiniz gibi değiştirebilirsiniz.',
  mediaNoSpace: 'Codeplug’ın özel veri alanında yer kalmadı; dosya eklenmedi.',
  imageUpload: 'Açılış görseli yükle (128 × 64)', melodyUpload: 'Açılış melodisi yükle (.bin, 512 bayt)', mediaSaved: 'Dosya codeplug’a eklendi.', mediaInvalid: 'Görsel okunamadı. Melodi dosyası 512 bayt olmalı.', radioSettingsInvalid: 'Parola 1–6 rakam olmalı. Frekansı 100–600 MHz arasında girin.',
  leaveWarning: 'Kaydedilmemiş değişiklikler var.',
});
Object.assign(CPS_TEXT.en, {
  new_channels: 'Add channel', new_contacts: 'Add contact', new_zones: 'Add zone', new_tgLists: 'Add TG list',
  editItem: 'Edit', edReset: 'Clear filters',
  channelSearch: 'Search name, number or frequency', allModes: 'All modes', allZones: 'All zones',
  records: 'records', noMatches: 'No matching records.', noRecords: 'No records yet.',
  modeSettings: 'Mode settings', options: 'Channel options',
  
  edDirty: 'Unsaved changes',
  edClean: 'No changes', edApply: 'Save settings',
  edSave: 'Save .g77',
  edExportCsv: 'Export CSV',
  edImportCsv: 'Import CSV',
  edCsvHint: 'The CSV files are those of the official CPS: Channels.csv, Contacts.csv, TG_Lists.csv, Zones.csv. On import, only the tables you select change. Use .g77 to transfer All Mode settings.',
  edModel: 'Power labels',
  edCallsign: 'Callsign', edDmrId: 'DMR ID',
  tabChannels: 'Channels', tabZones: 'Zones', tabContacts: 'Contacts', tabTgLists: 'TG lists',
  tabAprs: 'APRS', aprsProfile: 'APRS profile', aprsPosition: 'Beacon and position', aprsNew: 'New profile', aprsDelete: 'Delete profile', aprsName: 'Profile name', aprsSsid: 'Sender SSID', aprsPath1: 'Path 1', aprsPath2: 'Path 2', aprsSymbol: 'Symbol', aprsComment: 'Comment', aprsTx: 'Beacon TX frequency (MHz, blank = channel)', aprsLatitude: 'Latitude', aprsLongitude: 'Longitude', aprsFixed: 'Use this fixed position', aprsAmbiguity: 'Position ambiguity', aprsNoProfiles: 'No APRS profiles yet.', aprsSaved: 'APRS profile saved to codeplug.', aprsInvalid: 'Check the name, SSID, paths, symbol, frequency, and coordinates.', fAprsProfile: 'APRS profile',
  edFilter: 'Search…', edAdd: '+ New', edFull: 'No room left.',
  colNo: 'No', colName: 'Name', colMode: 'Mode', colRx: 'RX MHz', colTx: 'TX MHz', colInfo: 'Details',
  colId: 'ID', colType: 'Type', colCount: 'Count', colMembers: 'Members',
  analog: 'Analogue', none: 'None', master: 'Master',
  fTg: 'Talkgroup (TG)', fNac: 'NAC (hexadecimal)', fRan: 'RAN', fDgid: 'DG-ID',
  fNxdnId: 'NXDN ID (0 = automatic)', fCorrection: 'TX frequency correction (62.5 Hz steps)',
  fCan: 'CAN', fTarget: 'Destination', fReflector: 'Reflector number', fReflectorType: 'Reflector type',
  fModule: 'Hotspot module', fReflectorModule: 'Reflector module', fTrunk: 'P25 trunk',
  targetEcho: 'Echo', targetInfo: 'Info', targetLink: 'Link', targetUnlink: 'Unlink', targetChannel: 'Channel name',
  trunkTg: 'Selected TG', trunkAll: 'All TGs', numberAuto: 'Blank = automatic',
  eModeNumber: 'Enter a value from {min} to {max} for {field}.',
  autoModeHint: 'The radio finds out the mode on the frequency by itself and plays it: FM, DMR, P25, YSF, NXDN, M17, D-STAR. PTT answers in the mode heard last. The DMR settings here are for DMR calls. Needs v2.1; older firmware uses it as an ordinary DMR channel.',
  allModeFirmware: 'This channel needs TA8BMO firmware with per-channel mode support. Switching to All Mode clears any optional DMR ID and 5-tone ANI stored on this channel.',
  group: 'Group', private: 'Private', allCall: 'All call',
  fName: 'Name', fRx: 'RX frequency (MHz)', fTx: 'TX frequency (MHz)', fMode: 'Mode', fPower: 'Power', fTot: 'TOT (seconds)',
  fBw: 'Bandwidth', fRxTone: 'RX tone', fTxTone: 'TX tone', fToneHint: 'e.g. 88.5 or D023N; empty = none', fSql: 'Squelch',
  fCc: 'Colour code', fTs: 'Timeslot', fContact: 'Contact (optional)', fTgList: 'TG list', fChannelTg: 'Channel TG / ID', fChannelCall: 'Call type', eChannelTg: 'Enter a valid TG/ID (1–16777215).', eChannelContactFull: 'Contact memory is full.',
  fRxOnly: 'RX only', fVox: 'VOX', fZoneSkip: 'Skip in zone scan', fAllSkip: 'Skip in all-channel scan',
  fNoBeep: 'No beep', fNoEco: 'No eco', fId: 'ID', fType: 'Call type', fTsOverride: 'Timeslot override', fTsNone: 'As the channel',
  fZoneChannels: 'Channels in the zone (80 max)', fListContacts: 'Contacts in the list (32 max)', fAddItem: 'Add',
  off: 'Off', ok: 'OK', cancel: 'Cancel', del: 'Delete', up: '↑', down: '↓', remove: '✕',
  confirmDelete: 'Delete "{name}"?',
  eName: 'The name cannot be empty.', eFreq: 'The frequency must be 100–600 MHz.', eTone: 'Tone not understood: {v}', eId: 'The ID must be 1 to 16777215.',
  wBand: 'Warning: this frequency is outside the radio\'s bands (136–174 / 400–480 MHz).',
  csvDone: '✓ Imported: {files}.', csvProblems: '{n} lines had problems (skipped or left incomplete):', csvNone: 'No known CSV file (Channels.csv, Contacts.csv, TG_Lists.csv, Zones.csv).',
  csvRefused: 'Not imported, the codeplug is unchanged:', csvBadHeader: 'the header row does not start with "{h}" (not the official CPS layout)', csvEmpty: 'the file has no rows', csvNoValid: 'no valid row',
  csvConfirmHead: 'The CSV files will replace these tables:', csvGpsKept: '{n} channels are replaced by a channel with another name and other frequencies; the CSV has no location columns, so they keep the old channel\'s GPS position: {list}', csvGpsDisable: 'Stop using the old GPS position on these {n} channels?\n\nOK: "Use location" is switched off (the coordinates stay and can be switched on again).\nCancel: the position is kept as it is.', csvModeLoss: '{n} All Mode channels will become DMR/FM (the CSV does not carry these settings, and the name or frequency changed): {list}', csvCancelled: 'Cancelled, the codeplug is unchanged.',
  fAprsDmrHint: 'On a DMR channel the beacon goes out in FM on the profile’s own frequency.', fAprsDmrNone: 'For APRS on a DMR channel, a profile needs its own transmit frequency (APRS tab).',
  pAmbiguous: 'more than one entry has this name, so it is unclear which one is meant', pFreq: 'the frequency must be in MHz between 100 and 600 (for example 145.50000)',
  csvMissing: 'required columns are missing: {h}', csvDupColumn: 'the column "{h}" appears twice',
  csvBlocked: 'Not imported, the codeplug is unchanged. Fix these lines first:',
  csvIgnored: 'These columns will not be read: {list}', csvChanged: '• Changed or new channels: {n}',
  csvLostZone: '• Zone memberships removed: {n}', csvLostTgl: '• TG list memberships removed: {n}', csvLostContact: '• Channels losing their contact: {n}', csvLostTglLink: '• Channels losing their TG list: {n}',
  csvUndo: 'Undo the import', csvUndone: 'Import undone, the codeplug is back as it was.',
  pColumns: 'missing columns', pValue: 'invalid value', pFull: 'table full', pContact: 'contact not found', pTgList: 'TG list not found',
  pChannel: 'channel not found', pTone: 'bandwidth, tone or squelch not understood', line: 'line',
  tabRadio: 'Radio settings', bootSection: 'Boot screen', vfoSection: 'VFO start frequencies',
  bootPicture: 'Picture', bootText: 'Text', bootLine1: 'Line 1', bootLine2: 'Line 2',
  passwordEnabled: 'Power-on password', password: 'Password (1–6 digits)', radioSettingsHint: 'Pick a 128×64 picture for the boot image. A melody .bin file must be 512 bytes.',
  vfoA: 'VFO A', vfoB: 'VFO B', rxStart: 'RX frequency (MHz)', txStart: 'TX frequency (MHz)',
  radioSettingsSaved: 'Changes applied. Save the file or write to the radio to keep them.',
  vfoBootMode: 'At power-on', vfoBootLast: 'Continue from the last frequency', vfoBootFixed: 'Always start on this frequency',
  vfoBootHint: 'Last frequency: the radio starts where it was switched off. Fixed: the radio starts on the frequency set here every time; you can still change it while using the radio.',
  mediaNoSpace: 'The codeplug’s custom data area is full; the file was not added.',
  imageUpload: 'Upload boot picture (128 × 64)', melodyUpload: 'Upload boot melody (.bin, 512 bytes)', mediaSaved: 'File added to the codeplug.', mediaInvalid: 'The picture could not be read. A melody file must be 512 bytes.', radioSettingsInvalid: 'The password must be 1–6 digits. Enter frequencies between 100 and 600 MHz.',
  leaveWarning: 'There are unsaved changes.',
});

Object.assign(CPS_TEXT.tr, {
  rptHintRadio: 'Röle alanına yazılacak çağrı adını telsizdeki "DST Röle" ayarı belirler (Telsiz ayarları sekmesi).', rptHintName: 'Röle çağrı adı: {call} (kanalın adından).', rptHintOwn: 'Alma ve gönderme frekansı aynı: röle alanına kendi çağrı adın yazılır (hotspot).',
  rptHintCall: 'Röle çağrı adı: {call} (Telsiz ayarları sekmesinden, bütün röle kanalları için aynı).', rptHintNoName: 'Kanalın adında röle çağrı adı yok. Telsizde röle listesi varsa bu frekanstaki rölenin adı kullanılır, yoksa göndermez. Örnek ad: TA1XYZ ANKARA.',
  rptHintOwnShift: 'Telsizde röle listesi varsa bu frekanstaki rölenin çağrı adı kullanılır; yoksa kendi çağrı adın yazılır ve röle açılmayabilir.', rptHintUseName: 'Kanalın adındaki {call} için Telsiz ayarları sekmesinde "Kanalın adından" seç.',
  edLetters: 'Adlardaki harfler', lettersEnglish: 'İngilizce (a–z)', lettersLatin: 'Ulusal: ç ğ ş ł é ñ…', lettersCyrillic: 'Kiril (telsiz Rusçayken)',
  new_aprs: 'Profil ekle', aprsPrimary: 'Birincil', aprsAlternate: 'İkincil',
  aprsBaud: 'Paket hızı', aprsChannelTx: 'Kanal frekansı',
  aprsCommonSymbols: 'Yaygın semboller', aprsOtherSymbols: 'Diğer sembol kodları',
  aprsTx: 'Beacon TX frekansı (MHz)',
  aprsTxHint: 'Boşsa beacon kanalın TX frekansından gider. Ayrı bir frekans girersen telsiz beacon için o frekansa geçer, ardından kanala döner.',
  aprsCallsignHint: 'APRS, telsizin çağrı adının ilk 6 karakterini ve bu profilin SSID’sini kullanır.',
  aprsInvalidPath: 'Her yol en fazla 6 harf veya rakam ve isteğe bağlı 0–15 arası SSID içerebilir. İkinci yoldan önce birinci yolu girin.',
  aprsInvalidPosition: 'Enlem −90 ile 90, boylam −180 ile 180 arasında olmalı.',
  aprsDuplicate: 'Bu profil adı zaten kullanılıyor.',
  pAprs: 'APRS profili bulunamadı',
});
Object.assign(CPS_TEXT.en, {
  rptHintRadio: 'The radio’s "DST Rptr" setting chooses the callsign for the repeater field (Radio settings tab).', rptHintName: 'Repeater callsign: {call} (from the channel’s name).', rptHintOwn: 'Same frequency both ways: your own callsign goes into the repeater field (hotspot).',
  rptHintCall: 'Repeater callsign: {call} (from the Radio settings tab, the same for every repeater channel).', rptHintNoName: 'There is no repeater callsign in the channel’s name. With a repeater list in the radio the callsign of the one on this frequency is used, otherwise it will not transmit. An example of a name: DB0XYZ BERLIN.',
  rptHintOwnShift: 'With a repeater list in the radio the callsign of the one on this frequency is used; otherwise your own goes out and the repeater may stay closed.', rptHintUseName: 'To use {call} from the channel’s name, choose "From the channel name" on the Radio settings tab.',
  edLetters: 'Letters in names', lettersEnglish: 'English (a–z)', lettersLatin: 'National: ç ğ ş ł é ñ…', lettersCyrillic: 'Cyrillic (radio in Russian)',
  new_aprs: 'Add profile', aprsPrimary: 'Primary', aprsAlternate: 'Alternate',
  aprsBaud: 'Packet rate', aprsChannelTx: 'Channel frequency',
  aprsCommonSymbols: 'Common symbols', aprsOtherSymbols: 'Other symbol codes',
  aprsTx: 'Beacon TX frequency (MHz)',
  aprsTxHint: 'Leave blank to send the beacon on the channel’s TX frequency. Set a separate frequency to send the beacon there before returning to the channel.',
  aprsCallsignHint: 'APRS uses the first 6 characters of the radio callsign and this profile’s SSID.',
  aprsInvalidPath: 'Each path accepts up to 6 letters or digits and an optional SSID from 0 to 15. Enter the first path before the second.',
  aprsInvalidPosition: 'Latitude must be −90 to 90 and longitude −180 to 180.',
  aprsDuplicate: 'This profile name is already in use.',
  pAprs: 'APRS profile not found',
});

Object.assign(CPS_TEXT.tr, {
  bulkAll: 'Görünenlerin tümünü seç', bulkOne: 'Seç', bulkCount: '{n} seçili', bulkDelete: 'Seçilenleri sil', bulkClear: 'Seçimi kaldır',
  bulkHint: 'Kopyalamak, taşımak ya da silmek için soldaki kutuları işaretleyin. Aralık seçmek için Shift ile tıklayın.',
  bulkConfirm: 'Seçili {n} kayıt silinsin mi?\n\n{list}', bulkDone: '{n} kayıt silindi. Telsize yazana kadar telsiz değişmez.', bulkUndo: 'Silmeyi geri al', bulkUndone: 'Silme geri alındı.',
  bulkLinksChannels: 'Bu kanallar bölgelerden de çıkarılır.', bulkLinksContacts: 'Bu kişiler TG listelerinden ve kanallardan da çıkarılır.', bulkLinksTgLists: 'Bu listeleri kullanan kanallar listesiz kalır.',
  findBadchannels: 'Geçersiz frekans', findBadcontacts: 'Geçersiz DMR ID', findBand: 'Telsizin bantları dışında', findEmpty: 'Boş olanlar',
  badShow: 'Bunları göster', badMore: '… ve {n} tane daha',
  rptSection: 'D-STAR rölesi', rptMode: 'Röle çağrı adı', rptKeep: 'Telsizdeki ayar kalsın', rptOwn: 'Kendi çağrı adım (hotspot)', rptName: 'Kanal adından', rptCall: 'Çağrı adı yaz',
  rptCallLabel: 'Rölenin çağrı adı', rptHint: 'Telsiz menüsündeki "DST Röle" ayarıdır ve bütün D-STAR kanalları için geçerlidir. "Kanal adından": kanalın adı rölenin çağrı adı olmalı (örnek BI4SVJ). Rölenin modülü, D-STAR kanalındaki "Hotspot modülü" alanıdır. v2.0.2 ve sonrası gerekir.',
  rptInvalid: 'Rölenin çağrı adı 3–7 harf ve rakamdan oluşmalı (modül harfi yazılmaz).',
});
Object.assign(CPS_TEXT.en, {
  bulkAll: 'Select all shown', bulkOne: 'Select', bulkCount: '{n} selected', bulkDelete: 'Delete selected', bulkClear: 'Clear selection',
  bulkHint: 'Tick the boxes on the left to copy, move or delete records. Shift-click selects a range.',
  bulkConfirm: 'Delete the {n} selected records?\n\n{list}', bulkDone: '{n} records deleted. The radio does not change until you write to it.', bulkUndo: 'Undo the deletion', bulkUndone: 'Deletion undone.',
  bulkLinksChannels: 'These channels are also taken out of the zones.', bulkLinksContacts: 'These contacts are also taken out of the TG lists and channels.', bulkLinksTgLists: 'Channels using these lists are left without one.',
  findBadchannels: 'Invalid frequency', findBadcontacts: 'Invalid DMR ID', findBand: 'Outside the radio’s bands', findEmpty: 'Empty ones',
  badShow: 'Show them', badMore: '… and {n} more',
  rptSection: 'D-STAR repeater', rptMode: 'Repeater callsign', rptKeep: 'Leave the radio’s setting', rptOwn: 'My own callsign (hotspot)', rptName: 'From the channel name', rptCall: 'Type a callsign',
  rptCallLabel: 'The repeater’s callsign', rptHint: 'This is "DST Rptr" in the radio’s menu; it applies to every D-STAR channel. "From the channel name": the channel’s name must be the repeater’s callsign (for example BI4SVJ). The repeater’s module is the "Hotspot module" field of the D-STAR channel. Needs v2.0.2 or later.',
  rptInvalid: 'The repeater’s callsign must be 3–7 letters and digits (without the module letter).',
});

const ed = { cp: null, tab: 'channels', filter: '', powerModel: '10W', sort: 0, direction: 1, insert: null,
  selected: new Set(), shown: [], lastPick: 0, find: '' };

function el(tag, attrs, ...kids) {
  const e = document.createElement(tag);
  for (const [k, v] of Object.entries(attrs || {})) {
    if (k === 'class') e.className = v;
    else if (k === 'text') e.textContent = v;
    else if (k.startsWith('on')) e.addEventListener(k.slice(2), v);
    else if (v === true) e.setAttribute(k, '');
    else if (v !== false && v !== null && v !== undefined) e.setAttribute(k, v);
  }
  for (const k of kids) if (k !== null && k !== undefined) e.append(k);
  return e;
}

function mhz(hz) { return (hz === null) ? '?' : (hz / 1e6).toFixed(5); }

// ---- loading and the toolbar ----

function editorLoad(image) {
  ed.cp = new Codeplug(image);
  resetView();
  banner($('bulkStatus'), '', '');
  $('editor').hidden = false;
  $('edCallsign').value = ed.cp.callsign;
  $('edDmrId').value = ed.cp.dmrId || '';
  banner($('csvStatus'), ed.cp.legacyZones ? 'warn' : '', ed.cp.legacyZones ? t('legacyZonesOpen') : ed.cp.zonesConverted ? t('zonesConverted') : '');
  editorRender();
  shellLoaded();
}

function editorRefresh() {
  if (ed.cp) editorRender();
}

// Every other change ends the undo of a deletion: going back would drop that change too.
function endBulkUndo() { banner($('bulkStatus'), '', ''); }

function markDirty() {
  const d = ed.cp && ed.cp.dirty;
  $('edDirty').textContent = d ? t('edDirty') : t('edClean');
  $('edDirty').className = 'badge' + (d ? ' warn' : '');
  shellState();
}

const icons = {
  channels: 'M3 12h2m3-5v10m4-14v18m4-14v10m3-5h2',
  zones: 'M3 6l6-3 6 3 6-3v15l-6 3-6-3-6 3zM9 3v15M15 6v15',
  contacts: 'M15 8a4 4 0 1 1-8 0 4 4 0 0 1 8 0M3 21v-2a5 5 0 0 1 5-5h6a5 5 0 0 1 5 5v2M18 5q5 3 0 6',
  tgLists: 'M4 5h1m4 0h11M4 12h1m4 0h11M4 19h1m4 0h11',
  aprs: 'M12 21s-7-6-7-11a7 7 0 0 1 14 0c0 5-7 11-7 11zM14.5 10a2.5 2.5 0 1 1-5 0 2.5 2.5 0 0 1 5 0',
  radio: 'M4 7h4m4 0h8M4 17h8m4 0h4M8 5h4v4H8zM12 15h4v4h-4z',
  colours: 'M12 3a9 9 0 0 0 0 18c1.500 0 2-1 1.500-2.200-.6-1.500.4-2.800 2-2.800H18a3 3 0 0 0 3-3.500C20.500 7 16.800 3 12 3zM7.500 11.500h.01M10 7.500h.01M15 7.500h.01',
  features: 'M12 3l2.6 5.6 6 .7-4.4 4.1 1.2 6L12 16.4 6.600 19.4l1.200-6L3.400 9.300l6-.7z',
  general: 'M4 5h16v14H4zM8 14h4M8 10a1.500 1.500 0 1 0 3 0 1.500 1.500 0 0 0-3 0M15 10h2M15 14h2',
  dmrdb: 'M5 6c0-4 14-4 14 0v12c0 4-14 4-14 0zM5 6c0 4 14 4 14 0M5 12c0 4 14 4 14 0',
  repeaters: 'M12 9v12M8 21h8M12 7.500h.01M8.500 11a5 5 0 0 1 0-7m7 0a5 5 0 0 1 0 7M5.500 14a9 9 0 0 1 0-13m13 0a9 9 0 0 1 0 13',
  sstv: 'M3 5h18v14H3zM3 16l5-5 4 4 3-3 6 5M15.500 9h.01',
  calls: 'M6 3h12v18H6zM9 8h6M9 12h6M9 16h3',
  aes: 'M6 11h12v10H6zM8.5 11V7a3.5 3.5 0 0 1 7 0v4M12 15v2',
  clock: 'M12 7v5l3 2M21 12a9 9 0 1 1-18 0 9 9 0 0 1 18 0',
  search: 'M17 10a7 7 0 1 1-14 0 7 7 0 0 1 14 0m-2 5 6 6',
  edit: 'M15 5l4 4M4 20l5-1L21 7l-4-4L5 15z',
  add: 'M5 12h14M12 5v14',
  download: 'M12 3v12m-5-5 5 5 5-5M4 16v4h16v-4',
  close: 'M6 6l12 12M6 18L18 6',
};

function icon(name) {
  const svg = document.createElementNS('http://www.w3.org/2000/svg', 'svg');
  svg.setAttribute('viewBox', '0 0 24 24');
  svg.setAttribute('aria-hidden', 'true');
  if (icons[name]) {
    const path = document.createElementNS(svg.namespaceURI, 'path');
    path.setAttribute('d', icons[name]);
    svg.append(path);
  }
  return svg;
}

function resetView() {
  ed.selected.clear();
  ed.find = '';
  ed.filter = $('edFilter').value = $('edMode').value = $('edZone').value = '';
  ed.sort = 0;
  ed.direction = 1;
  document.querySelector('.ed-table').scrollTop = 0;
}

function updateOptions(id, label, choices) {
  const select = $(id);
  const previous = select.value;
  select.hidden = ed.tab !== 'channels';
  select.setAttribute('aria-label', label);
  select.replaceChildren(new Option(label, ''), ...choices.map(([key, text]) => new Option(text, key)));
  select.value = previous;
  if (select.selectedIndex < 0) select.selectedIndex = 0;
}

function renderRadioSettings() {
  const radio=ed.cp.radio;
  const field=(label,input)=>el('label',{class:'field'},el('span',{text:t(label)}),input);
  const pin=el('input',{type:'password',inputmode:'numeric',maxlength:'6',autocomplete:'new-password',value:radio.password});
  const enabled=el('input',{type:'checkbox'}); enabled.checked=radio.passwordEnabled;
  const boot=select([[0,t('bootPicture')],[1,t('bootText')]],radio.bootType);
  const line1=el('input',{maxlength:'16',value:radio.bootLine1});
  const line2=el('input',{maxlength:'16',value:radio.bootLine2});
  const freqs=ed.cp.vfoBoot.map((v,i)=>el('section',{class:'radio-vfo'},el('h4',{text:t(i?'vfoB':'vfoA')}),
    field('vfoBootMode',(s=>{s.dataset.vfoBoot=String(i);return s;})(select([[0,t('vfoBootLast')],[1,t('vfoBootFixed')]],v.fixed?1:0))),
    field('rxStart',el('input',{type:'number',min:'100',max:'600',step:'0.00001',value:(v.rxHz/1e6).toFixed(5),'data-vfo-rx':String(i)})),
    field('txStart',el('input',{type:'number',min:'100',max:'600',step:'0.00001',value:(v.txHz/1e6).toFixed(5),'data-vfo-tx':String(i)}))));
  const status=el('p',{class:'banner',hidden:true});
  const imageInput=el('input',{type:'file',accept:'image/*'});
  const melodyInput=el('input',{type:'file',accept:'.bin,application/octet-stream'});
  const noSpace=(type,len)=>{if(ed.cp.customDataFits(type,len))return false;status.className='banner error';status.textContent=t('mediaNoSpace');status.hidden=false;return true;};
  imageInput.addEventListener('change',async()=>{if(noSpace(1,1024)){imageInput.value='';return;}try{const bitmap=await createImageBitmap(imageInput.files[0]);const canvas=document.createElement('canvas');canvas.width=128;canvas.height=64;const ctx=canvas.getContext('2d',{willReadFrequently:true});ctx.drawImage(bitmap,0,0,128,64);const pixels=ctx.getImageData(0,0,128,64).data;const data=new Uint8Array(1024);for(let y=0;y<64;y++)for(let x=0;x<128;x++)if((pixels[(y*128+x)*4]*.299+pixels[(y*128+x)*4+1]*.587+pixels[(y*128+x)*4+2]*.114)<128)data[(y>>3)*128+x]|=1<<(y&7);ed.cp.setCustomData(1,data);ed.cp.settingsDirty=true;endBulkUndo();status.className='banner ok';status.textContent=t('mediaSaved');status.hidden=false;markDirty();}catch(e){status.className='banner error';status.textContent=t('mediaInvalid');status.hidden=false;}});
  melodyInput.addEventListener('change',async()=>{const data=new Uint8Array(await melodyInput.files[0].arrayBuffer());if(data.length!==512){status.className='banner error';status.textContent=t('mediaInvalid');status.hidden=false;return;}if(noSpace(2,512)){melodyInput.value='';return;}ed.cp.setCustomData(2,data);ed.cp.settingsDirty=true;endBulkUndo();status.className='banner ok';status.textContent=t('mediaSaved');status.hidden=false;markDirty();});
  const rpt=ed.cp.dstarRpt;
  const rptMode=select([...(rpt?[]:[['',t('rptKeep')]]),[0,t('rptOwn')],[1,t('rptName')],[2,t('rptCall')]],rpt?rpt.mode:'');
  const rptCall=el('input',{maxlength:'7',autocomplete:'off',value:rpt?rpt.call:'',placeholder:'BI4SVJ'});
  const rptCallField=field('rptCallLabel',rptCall);
  const showRpt=()=>{rptCallField.hidden=rptMode.value!=='2';};
  rptMode.addEventListener('change',showRpt); showRpt();
  const save=el('button',{type:'button',class:'primary',text:t('edApply')});
  save.addEventListener('click',()=>{
    const password=pin.value.trim();
    const values=[...document.querySelectorAll('[data-vfo-rx],[data-vfo-tx]')].map(input=>Number(input.value));
    if ((password&&!/^[0-9]{1,6}$/.test(password))||values.some(v=>!(v>=100&&v<=600))) {
      status.className='banner error'; status.textContent=t('radioSettingsInvalid'); status.hidden=false; return;
    }
    const call=rptCall.value.trim().toUpperCase();
    if (rptMode.value==='2'&&!/^[A-Z0-9]{3,7}$/.test(call)) {
      status.className='banner error'; status.textContent=t('rptInvalid'); status.hidden=false; return;
    }
    if (rptMode.value!=='') ed.cp.dstarRpt={mode:Number(rptMode.value),call:/^[A-Z0-9]{0,7}$/.test(call)?call:''};
    radio.password=password; radio.passwordEnabled=enabled.checked&&password.length>0;
    radio.bootType=Number(boot.value); radio.bootLine1=line1.value; radio.bootLine2=line2.value;
    document.querySelectorAll('[data-vfo-rx]').forEach((input,i)=>radio.vfo[i].rxHz=Math.round(Number(input.value)*1e6));
    document.querySelectorAll('[data-vfo-tx]').forEach((input,i)=>radio.vfo[i].txHz=Math.round(Number(input.value)*1e6));
    const vfoStart=[...document.querySelectorAll('[data-vfo-boot]')].map((input,i)=>({fixed:input.value==='1',rxHz:radio.vfo[i].rxHz,txHz:radio.vfo[i].txHz}));
    if(vfoStart.some(v=>v.fixed)&&!ed.cp.customDataFits(0x54410001,20)){status.className='banner error';status.textContent=t('mediaNoSpace');status.hidden=false;return;}
    endBulkUndo();
    ed.cp.setVfoBoot(vfoStart);
    ed.cp.settingsDirty=true; status.className='banner ok'; status.textContent=t('radioSettingsSaved'); status.hidden=false; markDirty();
  });
  return el('div',{class:'radio-grid'},
    el('section',{class:'radio-card'},el('h3',{text:t('bootSection')}),field('bootText',boot),field('bootLine1',line1),field('bootLine2',line2),
      el('label',{class:'check'},enabled,el('span',{text:t('passwordEnabled')})),field('password',pin),el('p',{class:'hint',text:t('radioSettingsHint')}),field('imageUpload',imageInput),field('melodyUpload',melodyInput)),
    el('section',{class:'radio-card'},el('h3',{text:t('vfoSection')}),el('p',{class:'hint',text:t('vfoBootHint')}),...freqs,
      el('h3',{class:'radio-rpt',text:t('rptSection')}),field('rptMode',rptMode),rptCallField,el('p',{class:'hint',text:t('rptHint')})),
    el('footer',{class:'radio-actions'},status,save));
}

// Common symbols from the firmware's APRS profile editor.
const APRS_COMMON_SYMBOLS = [
  ['/[', 'Yaya', 'Person'], ['/>', 'Araba', 'Car'], ['/-', 'Ev', 'House'],
  ['/y', 'Yagi antenli ev', 'House with Yagi'], ['/<', 'Motosiklet', 'Motorcycle'],
  ['/b', 'Bisiklet', 'Bicycle'], ['/k', 'Kamyon', 'Truck'], ['/j', 'Arazi aracı', 'Jeep'],
  ['/U', 'Otobüs', 'Bus'], ['/R', 'Karavan', 'RV'], ['/s', 'Gemi', 'Ship'],
  ['/Y', 'Yat', 'Yacht'], ["/'", 'Uçak', 'Aircraft'], ['/O', 'Balon', 'Balloon'],
  ['/r', 'Röle', 'Repeater'], ['/#', 'Digipeater', 'Digipeater'], ['\\&', 'I-Gate', 'I-Gate'],
  ['/_', 'Hava istasyonu', 'Weather station'], ['/$', 'Telefon', 'Phone'],
];

function aprsSymbolSelect(profile) {
  const input = el('select');
  const common = el('optgroup', { label: t('aprsCommonSymbols') });
  const other = el('optgroup', { label: t('aprsOtherSymbols') });
  const names = new Map(APRS_COMMON_SYMBOLS.map(([code, tr, en]) => [code, cps.lang === 'tr' ? tr : en]));
  for (const [code, name] of names) {
    common.append(el('option', { value: code, text: name + ' (' + code + ')' }));
  }
  for (const table of ['/', '\\']) {
    for (let char = 33; char <= 126; char++) {
      const code = table + String.fromCharCode(char);
      if (!names.has(code)) other.append(el('option', { value: code, text: code }));
    }
  }
  input.append(common, other);
  input.value = (profile.iconTable === 0 ? '/' : '\\') + String.fromCharCode(profile.iconIndex + 33);
  return input;
}

function aprsDialog(profile, isNew = false) {
  const name = el('input', { maxlength: 8, value: profile.name });
  const ssid = select(Array.from({ length: 16 }, (_, i) => [i, String(i)]), profile.ssid);
  const path1 = el('input', { maxlength: 9, value: profile.path1, placeholder: 'WIDE1-1' });
  const path2 = el('input', { maxlength: 9, value: profile.path2, placeholder: 'WIDE2-1' });
  const symbol = aprsSymbolSelect(profile);
  const comment = el('input', { maxlength: 24, value: profile.comment });
  const tx = el('input', { inputmode: 'decimal', value: profile.txHz ? mhz(profile.txHz) : '' });
  const lat = el('input', { inputmode: 'decimal', value: profile.latitude.toFixed(4) });
  const lon = el('input', { inputmode: 'decimal', value: profile.longitude.toFixed(4) });
  const fixed = check('aprsFixed', profile.fixedPosition);
  const coordinates = el('div', { class: 'grid2' }, field('aprsLatitude', lat), field('aprsLongitude', lon));
  const syncPosition = () => { coordinates.hidden = !fixed.box.checked; };
  fixed.box.addEventListener('change', syncPosition);
  syncPosition();
  const ambiguity = select(Array.from({ length: 5 }, (_, i) => [i, String(i)]), profile.ambiguity);
  const baud = select([[0, '1200 baud'], [1, '300 baud']], Number(profile.baud300));
  const body = el('div', { class: 'ed-channel' },
    el('p', { class: 'hint', text: t('aprsCallsignHint') }),
    el('div', { class: 'grid2' }, field('aprsName', name), field('aprsSsid', ssid),
      field('aprsPath1', path1), field('aprsPath2', path2),
      field('aprsSymbol', symbol), field('aprsComment', comment), field('aprsBaud', baud)),
    el('h3', { text: t('aprsPosition') }),
    el('div', { class: 'grid2' }, field('aprsTx', tx, t('aprsTxHint')), field('aprsAmbiguity', ambiguity), fixed.node),
    coordinates);

  const decimal = value => /^[+-]?\d+(?:[.,]\d+)?$/.test(value.trim())
    ? Number(value.trim().replace(',', '.')) : NaN;
  const validPath = value => {
    if (!value) return true;
    const match = /^[A-Z0-9]{1,6}(?:-(\d{1,2}))?$/.exec(value);
    return match && Number(match[1] || 0) <= 15;
  };
  openDialog(isNew ? t('new_aprs') : profile.name, body, () => {
    const cleanedName = cleanName(name.value.trim(), 8);
    const paths = [path1, path2].map(input => input.value.trim().toUpperCase());
    if (!cleanedName) return t('eName');
    if ([...ed.cp.aprsProfiles.values()].some(p => p.number !== profile.number && p.name.toUpperCase() === cleanedName.toUpperCase())) {
      return t('aprsDuplicate');
    }
    if (!paths.every(validPath) || (!paths[0] && paths[1])) return t('aprsInvalidPath');
    const frequency = tx.value.trim() ? decimal(tx.value) : 0;
    if (!(frequency === 0 || (frequency >= 100 && frequency <= 600))) return t('eFreq');
    const latitude = fixed.box.checked ? decimal(lat.value) : profile.latitude;
    const longitude = fixed.box.checked ? decimal(lon.value) : profile.longitude;
    if (fixed.box.checked && !(Math.abs(latitude) <= 90 && Math.abs(longitude) <= 180)) return t('aprsInvalidPosition');
    if ([ssid, symbol, ambiguity].some(input => input.value === '')) return t('aprsInvalid');
    ed.cp.saveAprsProfile(Object.assign(profile, {
      name: cleanedName, ssid: Number(ssid.value), path1: paths[0], path2: paths[1],
      iconTable: symbol.value[0] === '/' ? 0 : 1, iconIndex: symbol.value.charCodeAt(1) - 33,
      comment: cleanName(comment.value, 24),
      txHz: Math.round(frequency * 1e5) * 10, latitude, longitude,
      fixedPosition: fixed.box.checked, ambiguity: Number(ambiguity.value), baud300: baud.value === '1',
    }));
    return null;
  }, isNew ? null : confirmDelete(profile, number => ed.cp.deleteAprsProfile(number)));
}

// Tabs that show settings instead of a table
const SETTINGS_TABS = { radio: renderRadioSettings, features: () => renderNewSettings(), colours: () => renderColours() };

function editorRender() {
  const settingsTab = ed.tab in SETTINGS_TABS;
  document.querySelectorAll('button[data-tab]').forEach((b)=>{
    const count=b.querySelector('.ed-total'); if(count) count.textContent=ed.cp[b.dataset.tab].size;
  });
  $('edRadioSettings').hidden=!settingsTab;
  $('edRadioSettings').replaceChildren(...(settingsTab ? [SETTINGS_TABS[ed.tab]()] : []));
  document.querySelector('.ed-tools').hidden=settingsTab;
  if(settingsTab) $('edBulk').hidden=true;
  document.querySelector('.ed-table').hidden=settingsTab;
  $('edHeading').textContent = document.querySelector('button[data-tab="' + ed.tab + '"] [data-i18n]').textContent;
  for (const id of ['edCount', 'edReset', 'edAddBtn']) $(id).hidden = settingsTab;
  $('edFilter').placeholder = t(ed.tab === 'channels' ? 'channelSearch' : 'edFilter');
  $('edFilter').setAttribute('aria-label', $('edFilter').placeholder);
  $('edFilename').textContent = cps.imageName;
  $('edSaveBtn').replaceChildren(icon('download'), t('edSave'));
  $('edAddBtn').replaceChildren(icon('add'), t('new_' + ed.tab));
  $('edAddBtn').disabled = ed.cp.legacyZones || (ed.tab === 'aprs' && ed.cp.aprsProfiles.size >= M.APRS_MAX);
  // Old 16-channel zone layout: the Web CPS cannot write it, so the whole codeplug is shown read-only.
  for (const id of ['edImportBtn', 'edCallsign', 'edDmrId']) { const x = $(id); if (x) x.disabled = ed.cp.legacyZones; }
  $('edRadioSettings').inert = ed.cp.legacyZones;
  updateOptions('edMode', t('allModes'), CHANNEL_MODES.map((name, i) => [i, i ? name : t('analog')]));
  updateOptions('edZone', t('allZones'), [...ed.cp.zones.values()].map(z => [z.number, z.name]));
  if (!settingsTab) renderTable();
  markDirty();
}

function downloadBytes(bytes, name, type) {
  const url = URL.createObjectURL(new Blob([bytes], { type: type || 'application/octet-stream' }));
  const a = el('a', { href: url, download: name });
  document.body.appendChild(a);
  a.click();
  a.remove();
  setTimeout(() => URL.revokeObjectURL(url), 10000);
}

function saveG77() {
  const img = ed.cp.toImage();
  const name = (cps.imageName || 'codeplug.g77').replace(/(_edited)?\.g77$/i, '') + '_edited.g77';
  downloadBytes(img, name);
  // The saved file is the new starting point.
  cps.image = img; cps.imageName = name;
  editorLoad(img);
  showSummary();
}

async function exportCsv() {
  const files = [['Channels.csv', channelsCsv(ed.cp)], ['Contacts.csv', contactsCsv(ed.cp)], ['TG_Lists.csv', tgListsCsv(ed.cp)], ['Zones.csv', zonesCsv(ed.cp)]];
  for (const [name, text] of files) {
    downloadBytes(new TextEncoder().encode(text), name, 'text/csv');
    await new Promise((r) => setTimeout(r, 400)); // browsers drop downloads started at the same instant
  }
}

async function importCsv(fileList) {
  const files = [];
  for (const f of fileList) files.push({ name: f.name, text: await f.text() });
  const problems = [], fatal = [], ignored = [], notes = {};
  // Imported into a copy: the codeplug on screen changes only after every file checked out and the user agreed.
  const trial = new Codeplug(ed.cp.toImage());
  const done = importCsvFiles(trial, files, problems, fatal, ignored, notes);
  const box = $('csvStatus');
  if (fatal.length) {
    const kinds = { header: 'csvBadHeader', empty: 'csvEmpty', noValid: 'csvNoValid', missing: 'csvMissing', dupColumn: 'csvDupColumn' };
    banner(box, 'error', t('csvRefused') + '\n' + fatal.map(([f, kind, v]) => '• ' + f + ': ' + t(kinds[kind], { h: v })).join('\n'));
    return;
  }
  if (!done.length) { banner(box, 'error', t('csvNone')); return; }
  // Any invalid or ambiguous line stops the import: nothing is half-imported.
  if (problems.length) {
    const what = { columns: 'pColumns', value: 'pValue', full: 'pFull', contact: 'pContact', tgList: 'pTgList', channel: 'pChannel',
      tone: 'pTone', aprs: 'pAprs', ambiguous: 'pAmbiguous', freq: 'pFreq' };
    banner(box, 'error', t('csvBlocked') + '\n' + problems.slice(0, 25)
      .map(([f, line, kind, v]) => '• ' + f + ' ' + t('line') + ' ' + line + ': ' + t(what[kind]) + (v ? ' (' + v + ')' : '')).join('\n')
      + (problems.length > 25 ? '\n… (' + problems.length + ')' : ''));
    return;
  }
  const lines = [t('csvConfirmHead')];
  for (const [k, label] of [['channels', 'tabChannels'], ['zones', 'tabZones'], ['contacts', 'tabContacts'], ['tgLists', 'tabTgLists']]) {
    if (ed.cp[k].size !== trial[k].size || done.some((f) => ({ channels: /channels/i, zones: /zones/i, contacts: /contacts/i, tgLists: /tg.?lists?/i })[k].test(f))) {
      lines.push('• ' + t(label) + ': ' + ed.cp[k].size + ' → ' + trial[k].size);
    }
  }
  // What the totals do not show: changed channels and links that would be lost.
  const key = (c) => [c.name, c.rxHz, c.txHz, c.mode, c.digital, c.contact, c.tgList, c.colorCode, c.ts2, c.rxTone, c.txTone, c.power].join('|');
  const changed = [...trial.channels.values()].filter((c) => !ed.cp.channels.has(c.number) || key(ed.cp.channels.get(c.number)) !== key(c)).length;
  if (changed) lines.push(t('csvChanged', { n: changed }));
  const sum = (cp, k, f) => [...cp[k].values()].reduce((n, v) => n + f(v), 0);
  const zoneLost = sum(ed.cp, 'zones', (z) => z.channels.length) - sum(trial, 'zones', (z) => z.channels.length);
  const tglLost = sum(ed.cp, 'tgLists', (x) => x.contacts.length) - sum(trial, 'tgLists', (x) => x.contacts.length);
  const linkLost = (f) => [...ed.cp.channels.values()].filter((c) => f(c) && trial.channels.has(c.number) && !f(trial.channels.get(c.number))).length;
  const contactLost = linkLost((c) => c.contact), tglLinkLost = linkLost((c) => c.tgList);
  if (zoneLost > 0) lines.push(t('csvLostZone', { n: zoneLost }));
  if (tglLost > 0) lines.push(t('csvLostTgl', { n: tglLost }));
  if (contactLost > 0) lines.push(t('csvLostContact', { n: contactLost }));
  if (tglLinkLost > 0) lines.push(t('csvLostTglLink', { n: tglLinkLost }));
  // All Mode settings (P25, YSF, NXDN, M17, D-STAR) are not in the CSV layout: name the channels that lose theirs.
  const lost = [...ed.cp.channels.values()].filter((c) => c.mode >= 2 && !((trial.channels.get(c.number) || {}).mode >= 2));
  if (lost.length) lines.push(t('csvModeLoss', { n: lost.length, list: lost.slice(0, 8).map((c) => c.number + ' ' + c.name).join(', ') + (lost.length > 8 ? ', …' : '') }));
  // A replaced channel (another name and other frequencies) keeps the old one's position when the CSV has no location
  // columns (GitHub issue #27): named here, and the user chooses whether it stays in use.
  const gpsKept = (notes.gpsKept || []).filter((n) => trial.channels.has(n)).map((n) => trial.channels.get(n));
  const listOf = (chs) => chs.slice(0, 8).map((c) => c.number + ' ' + c.name).join(', ') + (chs.length > 8 ? ', …' : '');
  if (gpsKept.length) lines.push(t('csvGpsKept', { n: gpsKept.length, list: listOf(gpsKept) }));
  for (const [f, names] of ignored) lines.push(f + ': ' + t('csvIgnored', { list: names.join(', ') }));
  if (!window.confirm(lines.join('\n'))) { banner(box, '', t('csvCancelled')); return; }
  // OK: "Use Location" off, the coordinates stay (they can be switched on again). Cancel: kept as they are.
  if (gpsKept.length && window.confirm(t('csvGpsDisable', { n: gpsKept.length }))) {
    for (const c of gpsKept) { c.raw[38] &= ~0x08; c.dirty = true; }
  }
  const before = ed.cp;
  ed.cp = trial;
  banner($('bulkStatus'), '', '');
  banner(box, 'ok', t('csvDone', { files: done.join(', ') }));
  const undo = el('button', { type: 'button', class: 'secondary', text: t('csvUndo') });
  undo.addEventListener('click', () => { ed.cp = before; banner(box, '', t('csvUndone')); editorRender(); });
  box.append(document.createElement('br'), undo);
  editorRender();
}

// ---- tables ----

function channelDetailsText(channel) {
  const s = channel.modeSettings;
  switch (channel.mode) {
    case 1: case CH_MODE_ALL:
      return 'CC' + channel.colorCode + ' TS' + (channel.ts2 ? 2 : 1) + (channel.aes ? ' · AES ' + channel.aes : '') +
        (ed.cp.contacts.has(channel.contact) ? ' · ' + ed.cp.contacts.get(channel.contact).name : '');
    case 2: return 'TG ' + s.tg + (s.nac === 0xFFFF ? '' : ' · NAC ' + s.nac.toString(16).toUpperCase().padStart(3, '0'));
    case 3: return 'DG-ID ' + s.dgid;
    case 4: return 'TG ' + s.tg + (s.ran === 0xFF ? '' : ' · RAN ' + s.ran);
    case 5: return 'CAN ' + s.can;
    case 6: return ['DCS', 'XRF', 'REF', 'XLX'][s.reflectorType] + String(s.reflector).padStart(3, '0') +
      ' ' + 'ABCDEFGHIJKLMNOPQRSTUVWXYZ'[s.reflectorModule];
    default: {
      const tones = [toneToText(channel.rxTone), toneToText(channel.txTone)].filter(Boolean).join(' / ');
      const profile = ed.cp.aprsProfiles.get(channel.aprsConfigIndex);
      return [tones, profile && 'APRS · ' + profile.name].filter(Boolean).join(' · ');
    }
  }
}

const TABLES = {
  channels: {
    map: () => ed.cp.channels,
    cols: ['colNo', 'colName', 'colMode', 'colRx', 'colTx', 'colInfo'],
    row: (c) => [c.number, c.name, c.mode ? CHANNEL_MODES[c.mode] : t('analog'), mhz(c.rxHz), mhz(c.txHz),
      channelDetailsText(c)],
    add: () => ed.cp.addChannel(),
    edit: (c) => channelDialog(c),
  },
  zones: {
    map: () => ed.cp.zones,
    cols: ['colNo', 'colName', 'colCount', 'colMembers'],
    row: (z) => [z.number, z.name, z.channels.length, z.channels.slice(0, 6).map((n) => (ed.cp.channels.get(n) || {}).name || ('#' + n)).join(', ') + (z.channels.length > 6 ? ' …' : '')],
    add: () => ed.cp.addZone(),
    edit: (z) => listDialog(z, 'zone'),
  },
  contacts: {
    map: () => ed.cp.contacts,
    cols: ['colNo', 'colName', 'colId', 'colType'],
    row: (c) => [c.number, c.name, c.id, [t('group'), t('private'), t('allCall')][c.callType] || '?'],
    add: () => ed.cp.addContact(),
    edit: (c) => contactDialog(c),
  },
  tgLists: {
    map: () => ed.cp.tgLists,
    cols: ['colNo', 'colName', 'colCount', 'colMembers'],
    row: (l) => [l.number, l.name, l.contacts.length, l.contacts.slice(0, 6).map((n) => (ed.cp.contacts.get(n) || {}).name || ('#' + n)).join(', ') + (l.contacts.length > 6 ? ' …' : '')],
    add: () => ed.cp.addTgList(),
    edit: (l) => listDialog(l, 'tgList'),
  },
  aprs: {
    map: () => ed.cp.aprsProfiles,
    cols: ['colNo', 'aprsName', 'aprsSsid', 'colTx', 'aprsBaud'],
    row: profile => [profile.number, profile.name, profile.ssid,
      profile.txHz ? mhz(profile.txHz) : t('aprsChannelTx'), profile.baud300 ? '300 baud' : '1200 baud'],
    edit: profile => aprsDialog(profile),
  },
};

function renderTable() {
  const def = TABLES[ed.tab];
  if (!def) return;
  const head = $('edHead'), body = $('edBody');
  const channels = ed.tab === 'channels';
  const zone = channels && ed.cp.zones.get(Number($('edZone').value));
  const members = zone && new Set(zone.channels);
  const mode = channels ? $('edMode').value : '';
  const normalize = text => text.toLowerCase().replace(/[ıİ]/g, 'i').normalize('NFD').replace(/[\u0300-\u036f]/g, '').replace(/,/g, '.');
  const query = normalize(ed.filter.trim());
  const finder = (FINDERS[ed.tab] || []).find(([key]) => key === ed.find);
  const active = Boolean(query || members || mode || finder);
  const collator = new Intl.Collator(cps.lang, { numeric: true, sensitivity: 'base' });
  const rows = [];
  for (const item of def.map().values()) {
    if (members && !members.has(item.number)) continue;
    if (mode && item.mode !== Number(mode)) continue;
    if (finder && !finder[1](item)) continue;
    const cells = def.row(item);
    if (!query || normalize(cells.join(' ')).includes(query)) rows.push({item, cells});
  }
  rows.sort((a, b) => {
    const left = a.cells[ed.sort], right = b.cells[ed.sort];
    const diff = channels && (ed.sort === 3 || ed.sort === 4)
      ? parseFloat(left) - parseFloat(right) : collator.compare(left, right);
    return diff * ed.direction || a.item.number - b.item.number;
  });

  // Only records on the screen can be selected: a deletion never takes one that is not seen.
  ed.shown = rows.map(({item}) => item.number);
  const visible = new Set(ed.shown);
  for (const n of ed.selected) if (!visible.has(n)) ed.selected.delete(n);
  const canSelect = Boolean(BULK[ed.tab]) && !ed.cp.legacyZones;

  const headers = def.cols.map((key, i) => {
    const selected = ed.sort === i;
    const button = el('button', { type: 'button', text: t(key), onclick: () => {
      ed.direction = selected ? -ed.direction : 1;
      ed.sort = i;
      renderTable();
      head.querySelectorAll('button')[i].focus({preventScroll:true});
      body.closest('.ed-table').scrollTop = 0;
    }});
    return el('th', { scope: 'col', 'aria-sort': selected ? (ed.direction > 0 ? 'ascending' : 'descending') : null }, button);
  });
  head.replaceChildren(el('tr', null, ...headers, el('th', {'aria-label': t('editItem')})));
  body.dataset.tab = ed.tab;
  const fragment = document.createDocumentFragment();
  for (const {item, cells} of rows) {
    const row = el('tr', {class: item.dirty ? 'clickable changed' : 'clickable', onclick: () => def.edit(item)});
    if (canSelect && ed.selected.has(item.number)) row.classList.add('selected');
    cells.forEach((value, i) => {
      const cell = el('td', {'data-label': t(def.cols[i])});
      if (canSelect && i === 0) {
        const box = el('input', {type: 'checkbox', 'data-pick': String(item.number), 'aria-label': t('bulkOne') + ' · ' + item.name});
        box.checked = ed.selected.has(item.number);
        cell.className = 'ed-pick';
        cell.append(el('label', {onclick: e => { e.stopPropagation(); if (e.target === box) pickRow(item.number, box.checked, e.shiftKey); }}, box, el('span', {text: value})));
        cell.addEventListener('click', e => e.stopPropagation());
        row.append(cell);
        return;
      }
      if (channels && i === 4 && value === cells[3]) cell.className = 'same'; // no shift: said quietly
      if (channels && i === 2) cell.append(el('span', {class: 'mode mode-' + item.mode, text: value}));
      else cell.textContent = value || (value === 0 ? '0' : '—');
      row.append(cell);
    });
    const label = t('editItem') + ' · ' + item.name;
    row.append(el('td', null, el('button', {type: 'button', class: 'ed-edit', title: label, 'aria-label': label}, icon('edit'))));
    fragment.append(row);
  }
  if (!rows.length) fragment.append(el('tr', {class:'ed-empty'}, el('td', {colspan: def.cols.length + 1, text: t(active ? 'noMatches' : 'noRecords')})));
  body.replaceChildren(fragment);
  $('edCount').textContent = rows.length + ' / ' + def.map().size + ' ' + t('records');
  $('edReset').hidden = !active;
  renderBulk(canSelect);
}

// ---- selecting and deleting several records ----

const BULK = {
  channels: { remove: (cp, n) => cp.deleteChannel(n), links: 'bulkLinksChannels' },
  zones: { remove: (cp, n) => cp.deleteZone(n) },
  contacts: { remove: (cp, n) => cp.deleteContact(n), links: 'bulkLinksContacts' },
  tgLists: { remove: (cp, n) => cp.deleteTgList(n), links: 'bulkLinksTgLists' },
};

const inRadioBands = hz => (hz >= 136e6 && hz <= 174e6) || (hz >= 400e6 && hz <= 480e6);

// Quick filters for what usually has to go: [key, test, text]
const FINDERS = {
  channels: [['bad', channelIsBad, 'findBadchannels'], ['band', c => !channelIsBad(c) && !(inRadioBands(c.rxHz) && inRadioBands(c.txHz)), 'findBand']],
  zones: [['empty', z => !z.channels.length, 'findEmpty']],
  contacts: [['bad', contactIsBad, 'findBadcontacts']],
  tgLists: [['empty', l => !l.contacts.length, 'findEmpty']],
};

function pickRow(number, on, range) {
  const from = range ? ed.shown.indexOf(ed.lastPick) : -1, to = ed.shown.indexOf(number);
  const numbers = from < 0 ? [number] : ed.shown.slice(Math.min(from, to), Math.max(from, to) + 1);
  for (const n of numbers) { if (on) ed.selected.add(n); else ed.selected.delete(n); }
  ed.lastPick = number;
  syncPicks();
}

// The boxes and the bar follow ed.selected; the table itself stays (focus and scroll position too).
function syncPicks() {
  document.querySelectorAll('#edBody [data-pick]').forEach(box => {
    box.checked = ed.selected.has(Number(box.dataset.pick));
    box.closest('tr').classList.toggle('selected', box.checked);
  });
  updateBulk();
}

function updateBulk() {
  const n = ed.selected.size, all = $('bulkAll');
  if (!all) return;
  all.checked = n > 0 && n === ed.shown.length;
  all.indeterminate = n > 0 && n < ed.shown.length;
  $('bulkCount').textContent = n ? t('bulkCount', { n }) : t('bulkHint');
  $('bulkDelete').hidden = $('bulkClear').hidden = $('arPicked').hidden = !n;
}

function renderBulk(canSelect) {
  const bar = $('edBulk');
  bar.hidden = !canSelect || !(TABLES[ed.tab].map().size || (arClip && arClip.kind === ed.tab));
  if (bar.hidden) { bar.replaceChildren(); return; }
  const all = el('input', {type: 'checkbox', id: 'bulkAll'});
  all.addEventListener('change', () => { ed.selected = new Set(all.checked ? ed.shown : []); syncPicks(); });
  const finders = (FINDERS[ed.tab] || []).map(([key, test, label]) => {
    const n = [...TABLES[ed.tab].map().values()].filter(test).length;
    if (!n && ed.find !== key) return null;
    return el('button', {type: 'button', class: 'ed-find' + (key === 'bad' ? ' bad' : ''), 'aria-pressed': String(ed.find === key), text: t(label) + ' (' + n + ')',
      onclick: () => { ed.find = ed.find === key ? '' : key; ed.selected.clear(); renderTable(); }});
  });
  bar.replaceChildren(...[
    el('label', {class: 'check'}, all, el('span', {text: t('bulkAll')})),
    el('span', {id: 'bulkCount', class: 'hint', 'aria-live': 'polite'}),
    el('button', {type: 'button', id: 'bulkDelete', class: 'secondary danger', text: t('bulkDelete'), onclick: deleteSelected}),
    ...arrangeButtons(),
    el('button', {type: 'button', id: 'bulkClear', class: 'secondary', text: t('bulkClear'), onclick: () => { ed.selected.clear(); syncPicks(); }}),
    ...finders].filter(Boolean));
  updateBulk();
}

function listSome(items, max = 8) {
  const lines = items.slice(0, max).map(v => '• ' + v.number + ' ' + v.name);
  if (items.length > max) lines.push(t('badMore', { n: items.length - max }));
  return lines.join('\n');
}

function deleteSelected() {
  const kind = BULK[ed.tab], tab = ed.tab, map = TABLES[tab].map();
  const numbers = [...ed.selected].filter(n => map.has(n)).sort((a, b) => a - b);
  if (!kind || !numbers.length || ed.cp.legacyZones) return;
  const ask = t('bulkConfirm', { n: numbers.length, list: listSome(numbers.map(n => map.get(n))) }) + (kind.links ? '\n\n' + t(kind.links) : '');
  if (!window.confirm(ask)) return;
  // Deleted in a copy, as a CSV import is made in one: the codeplug before it stays whole for the undo.
  const before = ed.cp, after = new Codeplug(before.toImage());
  for (const n of numbers) kind.remove(after, n);
  ed.cp = after;
  ed.selected.clear();
  if (ed.find && !FINDERS[tab].some(([key, test]) => key === ed.find && [...TABLES[tab].map().values()].some(test))) ed.find = '';
  banner($('csvStatus'), '', ''); // an undo of an earlier import would drop this deletion
  const box = $('bulkStatus');
  banner(box, 'ok', t('bulkDone', { n: numbers.length }));
  const undo = el('button', {type: 'button', class: 'secondary', text: t('bulkUndo')});
  undo.addEventListener('click', () => { ed.cp = before; ed.selected.clear(); banner(box, '', t('bulkUndone')); editorRender(); });
  box.append(document.createElement('br'), undo);
  editorRender();
}

// Under a write that was refused: which records are the reason, and a button that shows them.
function explainBad(box, problem) {
  const tab = { fileBadChannel: 'channels', fileBadContact: 'contacts' }[problem];
  if (!tab || !ed.cp) return;
  const bad = [...ed.cp[tab].values()].filter(FINDERS[tab][0][1]);
  if (!bad.length) return;
  const list = el('span', {text: '\n' + listSome(bad, 10)});
  list.style.whiteSpace = 'pre-wrap';
  box.append(list, document.createElement('br'), el('button', {type: 'button', class: 'secondary', text: t('badShow') + ' (' + bad.length + ')', onclick: () => {
    ed.tab = tab;
    resetView();
    ed.find = 'bad';
    editorRender();
    showView(tab);
  }}));
}

// ---- dialogs ----

function field(labelKey, input, hint) {
  return el('label', { class: 'field' }, el('span', { text: t(labelKey) }), input, hint ? el('small', { text: hint }) : null);
}
function check(labelKey, on) {
  const box = el('input', { type: 'checkbox' });
  box.checked = !!on;
  return { box, node: el('label', { class: 'check' }, box, el('span', { text: t(labelKey) })) };
}
function select(options, value) {
  const s = el('select');
  for (const [v, label] of options) s.append(el('option', { value: String(v), text: label }));
  s.value = String(value);
  return s;
}

function openDialog(title, body, onOk, onDelete) {
  const dlg = $('editDialog');
  const insert = ed.insert;
  ed.insert = null;
  if (ed.cp.legacyZones) { onDelete = null; } // view only, see editorRender
  dlg.innerHTML = '';
  dlg.setAttribute('aria-labelledby', 'edDialogTitle');
  const err = el('p', { class: 'banner error', hidden: true });
  const form = el('form', { method: 'dialog', class: 'dialog-form' },
    el('header', {class: 'dialog-head'},
      el('h2', {id: 'edDialogTitle', text: insert ? t('new_' + ed.tab) : title}),
      el('button', {type:'button', class:'ed-close', 'aria-label':t('cancel'), onclick: () => dlg.close()}, icon('close'))),
    body, err,
    el('div', { class: 'actions dialog-actions' },
      !insert && onDelete ? el('button', { type: 'button', class: 'secondary danger', text: t('del'),
        onclick: () => { if (onDelete()) { endBulkUndo(); dlg.close(); editorRender(); } } }) : null,
      el('span', { class: 'grow' }),
      el('button', { type: 'button', class: 'secondary', text: t('cancel'), onclick: () => dlg.close() }),
      ed.cp.legacyZones ? null : el('button', { type: 'submit', class: 'primary', text: t('ok') })));
  form.addEventListener('submit', (e) => {
    e.preventDefault();
    if (ed.cp.legacyZones) { dlg.close(); return; }
    const problem = onOk();
    if (problem) { err.hidden = false; err.textContent = problem; err.scrollIntoView({block:'center'}); return; }
    if (insert) insert();
    endBulkUndo();
    dlg.close();
    editorRender();
  });
  dlg.append(form);
  dlg.showModal();
  dlg.scrollTop = 0;
  dlg.querySelector('input')?.focus();
}

function confirmDelete(item, fn) {
  return () => {
    if (!window.confirm(t('confirmDelete', { name: item.name }))) return false;
    fn(item.number);
    return true;
  };
}

function allModeFields(ch) {
  const fields = new Map();
  const sections = new Map();
  const groups = [
    [2, [['tg', 'fTg', 0, 65535, 0], ['nac', 'fNac', 0, 0xFFF, 0xFFFF, 0xFFFF, 16],
      ['trunk', 'fTrunk', [t('off'), t('trunkTg'), t('trunkAll')], 0]]],
    [3, [['dgid', 'fDgid', 0, 99, 0]]],
    [4, [['tg', 'fTg', 0, 65535, 0], ['ran', 'fRan', 0, 63, 0xFF, 0xFF],
      ['id', 'fNxdnId', 0, 65535, 0], ['correction', 'fCorrection', -31, 31, 0]]],
    [5, [['can', 'fCan', 0, 15, 7],
      ['target', 'fTarget', ['@ALL', t('targetEcho'), t('targetUnlink'), t('targetInfo'), t('targetChannel')], 0]]],
    [6, [['module', 'fModule', [...'ABCDE'], 1], ['reflectorType', 'fReflectorType', ['DCS', 'XRF', 'REF', 'XLX'], 0],
      ['reflector', 'fReflector', 0, 999, 1], ['reflectorModule', 'fReflectorModule', [...'ABCDEFGHIJKLMNOPQRSTUVWXYZ'], 2],
      ['target', 'fTarget', ['CQCQCQ', t('targetEcho'), t('targetInfo'), t('targetLink'), t('targetUnlink')], 0]]],
  ];
  for (const [mode, definitions] of groups) {
    const settings = (mode === ch.mode) ? ch.modeSettings : {};
    const controls = definitions.map(([key, label, min, max, initial, auto, base = 10]) => {
      if (Array.isArray(min)) {
        const input = select(min.map((name, index) => [index, name]), settings[key] ?? max);
        return { key, node: field(label, input), read: () => Number(input.value) };
      }
      const stored = settings[key] ?? initial;
      const input = el('input', { value: stored === auto ? '' : stored.toString(base).toUpperCase(),
        inputmode: base === 16 || min < 0 ? 'text' : 'numeric' });
      return {
        key, node: field(label, input, auto === undefined ? undefined : t('numberAuto')),
        read: () => {
          const text = input.value.trim();
          if (text === '' && auto !== undefined) return auto;
          const valid = base === 16 ? /^(?:0x)?[0-9a-f]+$/i.test(text) : /^-?\d+$/.test(text);
          const value = base === 16 ? parseInt(text, 16) : Number(text);
          if (valid && Number.isInteger(value) && value >= min && value <= max) return value;
          throw toldError(t('eModeNumber', { field: t(label), min: min.toString(base).toUpperCase(), max: max.toString(base).toUpperCase() }));
        },
      };
    });
    fields.set(mode, controls);
    sections.set(mode, el('div', { class: 'grid2' }, ...controls.map((control) => control.node)));
  }
  return { fields, sections };
}

function channelDialog(ch) {
  const name = el('input', { value: ch.name, maxlength: '16', required: true });
  const rx = el('input', { value: mhz(ch.rxHz), inputmode: 'decimal' });
  const tx = el('input', { value: mhz(ch.txHz), inputmode: 'decimal' });
  const mode = select(CHANNEL_MODES.map((name, index) => [index, index ? name : t('analog')]), ch.mode);
  const allMode = allModeFields(ch);
  const modeHint = el('p', { class: 'hint', text: t('allModeFirmware') }), rptHint = el('p', { class: 'hint' });
  const power = select([[0, t('master')], ...POWER_LABELS[ed.powerModel].map((l, i) => [i + 1, l])], ch.power);
  const totOpts = [[0, t('off')]];
  for (let i = 1; i <= 32; i++) totOpts.push([i, String(i * 15)]);
  if (ch.tot > 32) totOpts.push([ch.tot, String(ch.tot * 15)]);
  const tot = select(totOpts, ch.tot);
  // analogue
  const bw = select([[0, '12.5 kHz'], [1, '25 kHz']], ch.wide ? 1 : 0);
  const toneList = el('datalist', { id: 'toneList' }, ...CTCSS_TONES.map((v) => el('option', { value: (v / 10).toFixed(1) })),
    ...DCS_CODES.map((v) => el('option', { value: 'D' + v.toString(16).padStart(3, '0') + 'N' })));
  const rxTone = el('input', { value: toneToText(ch.rxTone), list: 'toneList' });
  const txTone = el('input', { value: toneToText(ch.txTone), list: 'toneList' });
  const sqlOpts = [[0, t('master')]];
  for (let i = 1; i <= 21; i++) sqlOpts.push([i, '%' + ((i - 1) * 5)]);
  const sql = select(sqlOpts, Math.min(ch.sql, 21));
  // digital
  const cc = select(Array.from({ length: 16 }, (_, i) => [i, String(i)]), ch.colorCode & 15);
  const ts = select([[1, '1'], [2, '2']], ch.ts2 ? 2 : 1);
  const contact = select([[0, t('none')], ...[...ed.cp.contacts.values()].sort((a, b) => a.number - b.number).map((c) => [c.number, c.name + ' (' + c.id + ')'])], ch.contact);
  const initialContact = ed.cp.contacts.get(ch.contact);
  const channelTg = el('input', { type: 'number', min: '1', max: '16777215', step: '1', value: String(initialContact?.id || 9) });
  const callType = select([[0, t('group')], [1, t('private')], [2, t('allCall')]], initialContact?.callType || 0);
  contact.addEventListener('change', () => {
    const chosen = ed.cp.contacts.get(Number(contact.value));
    if (chosen) { channelTg.value = String(chosen.id); callType.value = String(chosen.callType); }
  });
  channelTg.addEventListener('input', () => { contact.value = '0'; });
  callType.addEventListener('change', () => {
    contact.value = '0';
    if (callType.value === '2') channelTg.value = '16777215';
  });
  const aprs = select([[0, t('none')], ...[...ed.cp.aprsProfiles.values()].map(p => [p.number, p.name])],
    ed.cp.aprsProfiles.has(ch.aprsConfigIndex) ? ch.aprsConfigIndex : 0);
  // On a DMR channel the beacon goes out in FM on the profile's own frequency (firmware aprs.c),
  // so only profiles that have one are offered there.
  const qsyProfiles = [...ed.cp.aprsProfiles.values()].filter(p => p.txHz > 0);
  const aprsDmr = select([[0, t('none')], ...qsyProfiles.map(p => [p.number, p.name + ' (' + (p.txHz / 1e6).toFixed(4) + ' MHz)'])],
    qsyProfiles.some(p => p.number === ch.aprsConfigIndex) ? ch.aprsConfigIndex : 0);
  const tgl = select([[0, t('none')], ...[...ed.cp.tgLists.values()].sort((a, b) => a.number - b.number).map((l) => [l.number, l.name])], ch.tgList);
  const rxOnly = check('fRxOnly', ch.rxOnly), vox = check('fVox', ch.vox), zoneSkip = check('fZoneSkip', ch.zoneSkip),
    allSkip = check('fAllSkip', ch.allSkip), noBeep = check('fNoBeep', ch.noBeep), noEco = check('fNoEco', ch.noEco);
  const aes = select([[0, t('aesNone')], ...[1, 2, 3, 4].map((n) => [n, t('aesSlot', { n })])], ch.aes), aesAll = el('p', { class: 'hint', text: t('fAesAll') });
  const warn = el('p', { class: 'hint warn-text' });

  const analogPart = el('div', { class: 'grid2' }, field('fBw', bw), field('fSql', sql),
    field('fRxTone', rxTone, t('fToneHint')), field('fTxTone', txTone), field('fAprsProfile', aprs));
  const digitalPart = el('div', { class: 'grid2' }, field('fCc', cc), field('fTs', ts), field('fChannelTg', channelTg), field('fChannelCall', callType), field('fContact', contact), field('fTgList', tgl),
    field('fAprsProfile', aprsDmr, t(qsyProfiles.length ? 'fAprsDmrHint' : 'fAprsDmrNone')),
    field('fAes', aes, t('fAesHint')),
    noBeep.node, noEco.node);
  const showMode = () => {
    const selected = Number(mode.value);
    analogPart.hidden = selected !== 0;
    digitalPart.hidden = selected !== 1 && selected !== CH_MODE_ALL;
    modeHint.hidden = selected < 2;
    modeHint.textContent = t(selected === CH_MODE_ALL ? 'autoModeHint' : 'allModeFirmware');
    aesAll.hidden = selected !== CH_MODE_ALL || aes.value === '0';
    for (const [key, section] of allMode.sections) section.hidden = selected !== key;
    showRpt();
  };
  // D-STAR: which callsign the radio puts in the repeater fields (firmware p25RxTest.c dtxRepeater())
  const showRpt = () => {
    const rpt = ed.cp.dstarRpt, call = dstarCallInName(name.value), shift = parseFloat(rx.value.replace(',', '.')) !== parseFloat(tx.value.replace(',', '.'));
    rptHint.hidden = Number(mode.value) !== 6;
    rptHint.textContent = !rpt ? t('rptHintRadio') : rpt.mode === 1 && call ? t('rptHintName', { call }) : !shift ? t('rptHintOwn') : rpt.mode === 2 ? t('rptHintCall', { call: rpt.call })
      : rpt.mode === 1 ? t('rptHintNoName') : t('rptHintOwnShift') + (call ? ' ' + t('rptHintUseName', { call }) : '');
  };
  for (const input of [name, rx, tx]) input.addEventListener('input', showRpt);
  mode.addEventListener('change', showMode); aes.addEventListener('change', showMode);
  const checkBand = () => {
    const out = [rx.value, tx.value].map((v) => parseFloat(String(v).replace(',', '.'))).some((f) => f && !((f >= 136 && f <= 174) || (f >= 400 && f <= 480)));
    warn.textContent = out ? t('wBand') : '';
  };
  rx.addEventListener('input', checkBand); tx.addEventListener('input', checkBand);
  showMode(); checkBand();

  const body = el('div', {class:'ed-channel'}, toneList,
    el('div', { class: 'grid2' }, field('fName', name), field('fMode', mode), field('fRx', rx), field('fTx', tx), field('fPower', power), field('fTot', tot)),
    warn, el('h3', {text:t('modeSettings')}), analogPart, digitalPart, ...allMode.sections.values(), aesAll, rptHint, modeHint,
    el('h3', {text:t('options')}),
    el('div', { class: 'grid2' }, rxOnly.node, vox.node, zoneSkip.node, allSkip.node));

  openDialog('#' + ch.number + ' ' + ch.name, body, () => {
    const n = cleanLabel(name.value, 16);
    if (!n) return t('eName');
    const r = parseFloat(rx.value.replace(',', '.')), x = parseFloat(tx.value.replace(',', '.'));
    if (!(r >= 100 && r <= 600) || !(x >= 100 && x <= 600)) return t('eFreq');
    const rt = textToTone(rxTone.value), tt = textToTone(txTone.value);
    if (mode.value === '0' && rt === null) return t('eTone', { v: rxTone.value });
    if (mode.value === '0' && tt === null) return t('eTone', { v: txTone.value });
    const selected = Number(mode.value);
    let modeSettings = {};
    try {
      if (hasModeSettings(selected)) modeSettings = Object.fromEntries(allMode.fields.get(selected).map((field) => [field.key, field.read()]));
    } catch (error) {
      return error.message;
    }
    let channelContact = null;
    const isDmr = selected === 1 || selected === CH_MODE_ALL;
    if (isDmr) {
      const id = Number(channelTg.value), kind = Number(callType.value);
      if (!Number.isInteger(id) || id < 1 || id > 16777215 || (kind === 2 && id !== 16777215)) return t('eChannelTg');
      channelContact = ed.cp.ensureChannelContact(id, kind, Number(contact.value));
      if (!channelContact) return t('eChannelContactFull');
    }
    Object.assign(ch, {
      name: n, rxHz: Math.round(r * 1e5) * 10, txHz: Math.round(x * 1e5) * 10,
      digital: selected !== 0, mode: selected, modeSettings,
      power: +power.value, tot: +tot.value, rxOnly: rxOnly.box.checked, vox: vox.box.checked,
      zoneSkip: zoneSkip.box.checked, allSkip: allSkip.box.checked, dirty: true,
    });
    if (isDmr) {
      Object.assign(ch, { colorCode: +cc.value, ts2: ts.value === '2', contact: channelContact.number, tgList: +tgl.value,
        noBeep: noBeep.box.checked, noEco: noEco.box.checked, aprsConfigIndex: Number(aprsDmr.value), aes: +aes.value });
    } else if (selected === 0) {
      Object.assign(ch, { wide: bw.value === '1', rxTone: rt, txTone: tt, sql: +sql.value, aprsConfigIndex: Number(aprs.value) });
    }
    return null;
  }, confirmDelete(ch, (n) => ed.cp.deleteChannel(n)));
}

function contactDialog(c) {
  const name = el('input', { value: c.name, maxlength: '16', required: true });
  const id = el('input', { value: c.id === null ? '' : c.id, inputmode: 'numeric' });
  const type = select([[0, t('group')], [1, t('private')], [2, t('allCall')]], c.callType);
  const tso = select([[0, t('fTsNone')], [1, 'TS1'], [2, 'TS2']], c.tsOverride);
  openDialog('#' + c.number + ' ' + c.name,
    el('div', { class: 'grid2' }, field('fName', name), field('fId', id), field('fType', type), field('fTsOverride', tso)),
    () => {
      const n = cleanLabel(name.value, 16);
      if (!n) return t('eName');
      const v = parseInt(id.value, 10);
      if (!(v >= 1 && v <= 16777215) || String(v) !== id.value.trim()) return t('eId');
      Object.assign(c, { name: n, id: v, callType: +type.value, tsOverride: +tso.value, dirty: true });
      return null;
    }, confirmDelete(c, (n) => ed.cp.deleteContact(n)));
}

// Zones hold channels (80 max); TG lists hold contacts (32 max).
function listDialog(item, kind) {
  const isZone = (kind === 'zone');
  const source = isZone ? ed.cp.channels : ed.cp.contacts;
  const max = isZone ? M.ZONE_CH_MAX : M.TGL_CONTACT_MAX;
  const name = el('input', { value: item.name, maxlength: '16', required: true });
  const panes = membersPanes(source, isZone ? item.channels : item.contacts, max, isZone);

  openDialog('#' + item.number + ' ' + item.name,
    el('div', null, field('fName', name), panes.node),
    () => {
      const n = cleanLabel(name.value, 16);
      if (!n) return t('eName');
      item.name = n;
      if (isZone) item.channels = panes.read(); else item.contacts = panes.read();
      item.dirty = true;
      return null;
    }, confirmDelete(item, (n) => (isZone ? ed.cp.deleteZone(n) : ed.cp.deleteTgList(n))));
}

// ---- wiring ----

function editorInit() {
  document.querySelectorAll('button[data-tab]').forEach(b => {
    b.prepend(icon(b.dataset.tab));
    b.addEventListener('click', () => {
      ed.tab = b.dataset.tab;
      if (!(ed.tab in SETTINGS_TABS)) resetView();
      editorRender();
    });
  });
  document.querySelector('.ed-search').prepend(icon('search'));
  document.addEventListener('keydown', e => {
    if (e.key === 'Escape' && !$('editDialog').open) $('edCsv').open = false;
  });
  document.addEventListener('click', e => {
    if (!e.target.closest('#edCsv summary')) $('edCsv').open = false;
  });
  $('edReset').addEventListener('click', () => { resetView(); renderTable(); });
  for (const id of ['edMode','edZone','edFilter']) {
    $(id).addEventListener('input', () => {
      ed.filter = $('edFilter').value;
      renderTable();
      document.querySelector('.ed-table').scrollTop = 0;
    });
  }
  $('edAddBtn').addEventListener('click', () => {
    if (ed.tab in SETTINGS_TABS) return;
    if (ed.tab === 'aprs') {
      const profile = ed.cp.newAprsProfile();
      if (profile) aprsDialog(profile, true);
      return;
    }
    const def = TABLES[ed.tab];
    const removed = ed.cp.removed[ed.tab];
    const previous = new Set(removed);
    const it = def.add();
    if (!it) { window.alert(t('edFull')); return; }
    // Keep the new record out of the model until the form is confirmed.
    const map = def.map();
    map.delete(it.number);
    if (previous.has(it.number)) removed.add(it.number);
    ed.insert = () => {
      map.set(it.number, it);
      removed.delete(it.number);
      resetView();
    };
    def.edit(it);
  });
  $('edSaveBtn').addEventListener('click', saveG77);
  $('edExportBtn').addEventListener('click', exportCsv);
  $('edImportBtn').addEventListener('click', () => $('csvInput').click());
  $('csvInput').addEventListener('change', (e) => { if (e.target.files.length) importCsv(e.target.files); e.target.value = ''; });
  $('edPowerModel').addEventListener('change', (e) => { ed.powerModel = e.target.value; if (ed.cp) renderTable(); });
  const letters = $('edLetters');
  try { const kept = localStorage.getItem('cpsLetters'); if (kept in letterCodes) nameLetters = kept; } catch (e) { /* not stored */ }
  letters.value = nameLetters;
  letters.addEventListener('change', () => {
    const from = nameLetters;
    nameLetters = letters.value;
    try { localStorage.setItem('cpsLetters', nameLetters); } catch (e) { /* not stored */ }
    arClip = null;
    if (!ed.cp) return;
    ed.cp.changeLetters(from, nameLetters);
    endBulkUndo(); banner($('csvStatus'), '', ''); editorRender();
  });
  $('edCallsign').addEventListener('change', (e) => {
    ed.cp.callsign = cleanName(e.target.value, 8).toUpperCase(); e.target.value = ed.cp.callsign; ed.cp.generalDirty = true; endBulkUndo(); markDirty();
  });
  $('edDmrId').addEventListener('change', (e) => {
    const v = parseInt(e.target.value, 10);
    if (v >= 1 && v <= 16777215) { ed.cp.dmrId = v; ed.cp.generalDirty = true; endBulkUndo(); } else e.target.value = ed.cp.dmrId || '';
    markDirty();
  });
  window.addEventListener('beforeunload', (e) => { if (ed.cp && ed.cp.dirty) { e.preventDefault(); e.returnValue = t('leaveWarning'); } });
}

editorInit();
setLang(cps.lang); // app.js applied the language before these texts existed
