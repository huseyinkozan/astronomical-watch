#include "Language.h"

#include <cstdio>
#include <cstring>

static int s_language = Language::English;

static const char *s_dayNames[2][7] = {
    { "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday", "Sunday" },
    { "Pazartesi", "Salı", "Çarşamba", "Perşembe", "Cuma", "Cumartesi", "Pazar" } };
// The Turkish short days as in the always-on glyphs (tools/make_aod_glyphs.py).
static const char *s_shortDays[2][7] = { { "Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun" },
                                         { "Pzt", "Sal", "Çar", "Per", "Cum", "Cmt", "Paz" } };
static const char *s_dayInitials[2][7] = { { "Mo", "Tu", "We", "Th", "Fr", "Sa", "Su" },
                                           { "Pt", "Sa", "Ça", "Pe", "Cu", "Ct", "Pa" } };
static const char *s_monthNames[2][12] = {
    { "January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November",
      "December" },
    { "Ocak", "Şubat", "Mart", "Nisan", "Mayıs", "Haziran", "Temmuz", "Ağustos", "Eylül", "Ekim", "Kasım", "Aralık" } };
static const char *s_shortMonths[2][12] = {
    { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" },
    { "Oca", "Şub", "Mar", "Nis", "May", "Haz", "Tem", "Ağu", "Eyl", "Eki", "Kas", "Ara" } };
static const char *s_hijriMonths[2][12] = {
    { "Muharram", "Safar", "Rabi I", "Rabi II", "Jumada I", "Jumada II", "Rajab", "Shaban", "Ramadan", "Shawwal",
      "Dhu al-Qadah", "Dhu al-Hijjah" },
    { "Muharrem", "Safer", "Rebiülevvel", "Rebiülahir", "Cemaziyelevvel", "Cemaziyelahir", "Recep", "Şaban",
      "Ramazan", "Şevval", "Zilkade", "Zilhicce" } };

// In the order of Language::Text; English, then Turkish.
static const char *s_texts[][2] = {
    // Watch face.
    { "Sunset", "Gün batımı" },
    { "Sunrise", "Gün doğumu" },
    // Settings page.
    { "Screen off", "Ekran" },
    { "Always-on", "Bekleme" },
    { "Dev mode", "Geliştirme" },
    { "Auto off", "Oto kapanma" },
    { "On USB", "USB'de" },
    { "Language", "Dil" },
    { "Night mode", "Gece modu" },
    { "On", "Açık" },
    { "Off", "Kapalı" },
    { "Stay on", "Açık kalır" },
    { "Timeout", "Süreli" },
    { "Auto", "Oto" },
    { "Never", "Asla" },
    { "%d s", "%d sn" },
    { "%d min", "%d dk" },
    // Setup page.
    { "Wi-Fi setup", "Kurulum" },
    { "Network", "Ağ" },
    { "Password", "Şifre" },
    { "New password", "Yeni şifre" },
    { "%s  %d:%02d left", "%s  %d:%02d kaldı" },
    { "Not started", "Başlatılmadı" },
    { "Internet", "İnternet" },
    { "Update now", "Şimdi güncelle" },
    { "Updating  %d/%d\n%s", "Güncelleniyor  %d/%d\n%s" },
    { "Finding a network", "Ağ aranıyor" },
    { "Time", "Saat" },
    { "Comet", "Kuyruklu yıldız" },
    { "Updated %d %s %02d:%02d", "Son: %d %s %02d:%02d" },
    { "Not updated yet", "Henüz güncellenmedi" },
    { "No known network", "Bilinen ağ yok" },
    { "Wrong password", "Şifre yanlış" },
    { "Could not join", "Ağa girilemedi" },
    { "No answer", "Yanıt gelmedi" },
    { "Wi-Fi did not start", "Wi-Fi açılmadı" },
    // What the portal set.
    { "Setup portal set", "Kurulumda girilen" },
    { "Place", "Yer" },
    { "Lat/lon", "Konum" },
    { "Zone", "Bölge" },
    { "Offset", "Fark" },
    { "Change", "Değişim" },
    { "Hijri", "Hicri" },
    { "Clock set", "Saat ayarı" },
    { "fixed", "sabit" },
    { "none", "yok" },
    { "never", "hiç" },
    { "Crescent", "Hilal" },
    // Battery and about.
    { "Battery", "Pil" },
    { "on battery", "pilde" },
    { "trickle", "damla şarj" },
    { "pre-charge", "ön şarj" },
    { "constant current", "sabit akım" },
    { "constant voltage", "sabit gerilim" },
    { "done", "doldu" },
    { "not charging", "şarj yok" },
    { "unknown", "bilinmiyor" },
    { "MIT License", "MIT Lisansı" },
    // Brightness box.
    { "Always-on\nat night", "Bekleme\ngece" },
    { "Always-on\nby day", "Bekleme\ngündüz" },
    { "Brightness\n(night)", "Parlaklık\n(gece)" },
    { "Brightness\n(day)", "Parlaklık\n(gündüz)" },
    // Clock page.
    { "World clock", "Dünya saati" },
    { "Here", "Burası" },
    { "Cities: choose them\nin the setup portal", "Şehirleri kurulum\nsayfasında seçin" },
    { "same time", "aynı saat" },
    { "%c%d h", "%c%d sa" },
    { "Stopwatch", "Kronometre" },
    { "running since %s", "başlangıç %s" },
    { "stopped", "durdu" },
    { "Lap %d", "Tur %d" },
    { "Lap", "Tur" },
    { "Reset", "Sıfırla" },
    { "Start", "Başlat" },
    { "Stop", "Durdur" },
    { "Pause", "Duraklat" },
    { "Timer", "Geri sayım" },
    { "Add minutes", "Dakika ekleyin" },
    { "of %d:%02d, ends %s", "%d:%02d, bitiş %s" },
    { "done at %s", "bitti: %s" },
    { "of %d:%02d, paused", "%d:%02d, durdu" },
    { "Week %d, day %d", "%d. hafta, %d. gün" },
    { "Diyanet", "Diyanet" },
    { "Local crescent", "Yerel hilal" },
    { "Day counters", "Gün sayaçları" },
    { "Dates: set them\nin the setup portal", "Tarihleri kurulum\nsayfasında girin" },
    { "today", "bugün" },
    { "in %d d", "%d gün sonra" },
    { "%d d ago", "%d gün önce" },
    // Information pages.
    { "Sun", "Güneş" },
    { "Rise", "Doğuş" },
    { "Set", "Batış" },
    { "Noon", "Öğle" },
    { "Day", "Gün" },
    { "Now", "Şimdi" },
    { "Sunset in", "Batışa" },
    { "Sunrise in", "Doğuşa" },
    { "Twilight", "Alacakaranlık" },
    { "Dawn", "Sabah" },
    { "Dusk", "Akşam" },
    { "Astro", "Astronomik" },
    { "Nautical", "Denizci" },
    { "Civil", "Sivil" },
    { "Blue hour", "Mavi saat" },
    { "  until", "  bitiş" },
    { "Golden", "Altın saat" },
    { "Equinox", "Ekinoks" },
    { "Solstice", "Gündönümü" },
    { "Prayer times", "Namaz vakitleri" },
    { "Imsak", "İmsak" },
    { "Sunrise", "Güneş" },
    { "Dhuhr", "Öğle" },
    { "Asr", "İkindi" },
    { "Maghrib", "Akşam" },
    { "Isha", "Yatsı" },
    { "%s in %s", "%s %s sonra" },
    { "Diyanet, %s", "Diyanet, %s" },
    { "Diyanet (approx.), %s", "Diyanet (yaklaşık), %s" },
    { "Moon", "Ay" },
    { "Lit", "Aydınlık" },
    { "Tides", "Gelgit" },
    { "Dark sky", "Karanlık" },
    { "Crescent", "Hilal" },
    { "spring", "güçlü" },
    { "neap", "zayıf" },
    { "middle", "orta" },
    { "New Moon", "Yeni Ay" },
    { "Waxing crescent", "Büyüyen hilal" },
    { "First quarter", "İlk dördün" },
    { "Waxing gibbous", "Büyüyen Ay" },
    { "Full Moon", "Dolunay" },
    { "Waning gibbous", "Küçülen Ay" },
    { "Last quarter", "Son dördün" },
    { "Waning crescent", "Küçülen hilal" },
    { "--", "--" },
    { "naked eye", "çıplak göz" },
    { "binoculars", "dürbün" },
    { "telescope", "teleskop" },
    { "not visible", "görünmez" },
    { "Sun compass", "Güneş pusulası" },
    { "N", "K" },
    { "Top towards the Sun\nSun %.0f\xC2\xB0 high, %.0f\xC2\xB0", "Üstü Güneş'e dönük\nGüneş %.0f\xC2\xB0, yön %.0f\xC2\xB0" },
    { "Sun below the horizon", "Güneş ufkun altında" },
    { "Sun too high", "Güneş çok yüksekte" },
    { "Time", "Zaman" },
    { "Local", "Yerel" },
    { "Solar", "Güneş" },
    { "Eq. time", "Denklem" },
    { "Ezani", "Ezani" },
    { "Qibla", "Kıble" },
    { "Sidereal", "Yıldız" },
    { "Week/day", "Hafta/gün" },
    { "%.1f d", "%.1f g" },
    // Page names.
    { "Clock", "Saat" },
    { "Info", "Bilgi" },
    { "Settings", "Ayar" },
    // Battery part.
    { "Unplugged %s", "Şarjsız %s" },
    { "%d d %d h", "%d g %d sa" },
    { "%d h %d min", "%d sa %d dk" },
    { "Start Wi-Fi setup\nabove; its QR code\nshows here", "Kurulumu yukarıda\nbaşlatın; QR kodu\nburada görünür" },
    // Planets page.
    { "Planets", "Gezegen" },
    { "Mercury", "Merkür" },
    { "Venus", "Venüs" },
    { "Mars", "Mars" },
    { "Jupiter", "Jüpiter" },
    { "Saturn", "Satürn" },
    { "Uranus", "Uranüs" },
    { "Neptune", "Neptün" },
    { "Rise and set", "Doğuş ve batış" },
    { "Distance", "Uzaklık" },
    { "AU", "AB" },
    { "Light", "Işık" },
    { "E", "D" },
    { "W", "B" },
    // The light time from 100 minutes on (Uranus, Neptune): "169 min" did not fit the column.
    { "%.1f h", "%.1f sa" },
    { "Alarm", "Alarm" },
    { "Tap to stop", "Durdurmak için dokun" },
    { "Alarms", "Alarmlar" },
    { "Alarms are set\nin the setup portal", "Alarmlar kurulum\nportalında kurulur" },
    { "On", "Açık" },
    { "Off", "Kapalı" },
    { "once", "bir kez" },
    { "daily", "her gün" },
    { "An alarm that is on\nuses the battery faster", "Açık alarm pili\ndaha çabuk bitirir" },
    // Launcher: at most 16 characters, the width of a row.
    { "Pages", "Sayfalar" },
    { "Calendar", "Miladi takvim" },
    { "Hijri calendar", "Hicri takvim" },
    { "About", "Hakkında" },
    { "Solar system", "Güneş sistemi" },
    { "Sky", "Gökyüzü" },
    { "Settings", "Ayarlar" },
    { "Raise test", "Bakınca deneme" },
    { "Portal values", "Kurulum bilgisi" },
    { "Wi-Fi setup", "Wi-Fi kurulum" },
    { "Wi-Fi QR code", "Wi-Fi QR kodu" },
    // Tools page; page names at most 16 characters, colours short enough for "SOS + ses  %100  2:00".
    { "Tools", "Araçlar" },
    { "Observing", "Gözlem" },
    { "Torch", "Fener" },
    { "Counter", "Sayaç" },
    { "Random", "Rastgele" },
    { "Red", "Kırmızı" },
    { "Amber", "Amber" },
    { "White", "Beyaz" },
    { "SOS", "SOS" },
    { "SOS + beep", "SOS + ses" },
    { "title: colour\nhold, then drag\nup, down: light", "başlık: renk\nbasılı tut, sürükle\nyukarı, aşağı: ışık" },
    { "%d%%", "%%%d" },
    { "%d/h", "%d/sa" },
    { "step %d / %d", "adım %d / %d" },
    { "No target", "Hedef yok" },
    { "Target %d", "Hedef %d" },
    { "Target 3x33", "Hedef 3x33" },
    { "hold number: reset", "sayıyı tut: sıfırla" },
    { "Dice", "Zar" },
    { "Coin", "Para" },
    { "Heads", "Tura" },
    { "Tails", "Yazı" },
    { "tap: roll", "dokun: at" },
    { "Dice again: 1-3", "Zar'a dokun: 1-3" },
    { "BOOT counter", "BOOT sayaç" },
    { "Back", "Geri" },
    // Calculator and unit converter; the units under the values at most 17 characters, the
    // hint's lines at most 19.
    { "Calculator", "Hesap makinesi" },
    { "Unit converter", "Birim çevirici" },
    { "Error", "Hata" },
    { "Angle ↔ time", "Açı ↔ zaman" },
    { "Distance", "Uzaklık" },
    { "Temperature", "Sıcaklık" },
    { "hour angle", "saat açısı" },
    { "degrees", "derece" },
    { "radians", "radyan" },
    { "kilometres", "kilometre" },
    { "astronomical unit", "astronomik birim" },
    { "light years", "ışık yılı" },
    { "parsecs", "parsek" },
    { "°C Celsius", "°C santigrat" },
    { "°F Fahrenheit", "°F fahrenhayt" },
    { "K Kelvin", "K kelvin" },
    { "%s%dh %dm %ds", "%s%ds %dd %dsn" },
    { "tap a value: enter\ntap the title: kind", "değere dokun: gir\nbaşlığa dokun: tür" },
    // Spirit level: the angles' row at most 21 characters ("Pitch -89°  Roll -89°"), the
    // labels under the values at most 17, the hints' lines at most 19 (20 for the last line).
    { "Spirit level", "Su terazisi" },
    { "Level", "Terazi" },
    { "Height", "Yükseklik" },
    { "Pitch %s  Roll %s", "Eğim %s  Yan %s" },
    { "Slope %.1f°", "Yamaç %.1f°" },
    { "tap the title: mode", "başlığa dokun: mod" },
    { "edge altitude", "kenar yüksekliği" },
    { "held: tap again", "tutuldu: dokun" },
    { "distance", "uzaklık" },
    { "height above eye", "gözden yükseklik" },
    { "sight along the top\ntap the angle: hold", "üst kenarla nişan al\naçıya dokun: tut" },
    // Astrolabe: titles at most 19 characters, the rows at most 21, the hints' lines 19.
    { "Astrolabe", "Usturlap" },
    { "Dial", "Kadran" },
    { "Sun altitude", "Güneş yüksekliği" },
    { "Polaris", "Kutup Yıldızı" },
    { "Sundial", "Güneş saati" },
    { "Analemma", "Analemma" },
    { "drag: time", "sürükle: zaman" },
    { "tap: now", "dokun: şimdi" },
    { "Time %02d:%02d", "Saat %02d:%02d" },
    { "Latitude %.1f°", "Enlem %.1f°" },
    { "aim by the shadow\ntap: hold", "gölgesiyle nişan al\ndokun: tut" },
    { "sight along the top\ntap: hold", "üst kenarla nişan al\ndokun: tut" },
    { "Solar time %02d:%02d", "Güneş saati %02d:%02d" },
    { "Clock %02d:%02d", "Saat %02d:%02d" },
    { "Eq. time %s%dm %02ds", "Denklem %s%dd %02dsn" },
    { "Declination %.1f°", "Dik açıklık %.1f°" },
    { "Noon altitude %.1f°", "Öğle yüksekliği %.1f°" },
    // Observing page: polar alignment, Milky Way window, deep-sky finder (SkyParts).
    { "Polar alignment", "Kutup hizalama" },
    { "Milky Way", "Samanyolu" },
    { "Deep-sky finder", "Derin gökyüzü" },
    { "Polaris at %d:%02d", "Kutup Yıldızı %d:%02d" },
    { "Sigma Oct at %d:%02d", "Sigma Oct %d:%02d" },
    { "Hour angle %dh %02dm", "Saat açısı %ds %02dd" },
    { "Inverted (tap flips)", "Ters (dokun: düz)" },
    { "Upright (tap flips)", "Düz (dokun: ters)" },
    { "No location set", "Konum girilmedi" },
    { "Milky Way window", "Samanyolu penceresi" },
    { "Tonight %02d:%02d-%02d:%02d", "Bu gece %02d:%02d-%02d:%02d" },
    { "Highest %02d:%02d %d°", "En yüksek %02d:%02d %d°" },
    { "No window tonight", "Bu gece pencere yok" },
    { "No dark night", "Gece kararmıyor" },
    { "Centre stays low", "Merkez hep alçakta" },
    { "Moon %d%%", "Ay %%%d" },
    { "Moon %d%%, faint", "Ay %%%d, sönük" },
    { "Moon %d%%, down", "Ay %%%d, batık" },
    { "Moon %d%%, up", "Ay %%%d, gökte" },
    { "Moon %d%% sets %02d:%02d", "Ay %%%d batar %02d:%02d" },
    { "Moon %d%% rises %02d:%02d", "Ay %%%d doğar %02d:%02d" },
    { "Next: %d %s", "Sonraki: %d %s" },
    { "None in 120 nights", "120 gecede yok" },
    { "Up now: %d", "Şimdi gökte: %d" },
    { "%d°  best %02d:%02d", "%d°  en iyi %02d:%02d" },
    { "None above 10°", "10° üstünde yok" },
    // Observing page: eyepieces and night photo (OpticsParts).
    { "Eyepieces", "Mercekler" },
    { "Night photo", "Gece fotoğrafı" },
    { "Scope %d mm f/%s", "Teleskop %dmm f/%s" },
    { "Eyepiece %s mm %d°", "Mercek %s mm %d°" },
    { "No eyepiece set", "Mercek girilmedi" },
    { "Magnification", "Büyütme" },
    { "Exit pupil", "Çıkış bebeği" },
    { "True field", "Gerçek alan" },
    { "Limit mag.", "Sınır kadir" },
    { "Resolution", "Ayırma" },
    { "Tap: the eyepieces", "Dokun: mercekler" },
    { "No star trails", "Yıldız izi olmadan" },
    { "ND filter", "ND filtre" },
    { "Star trails", "Yıldız izi" },
    { "500 rule", "500 kuralı" },
    { "NPF rule", "NPF kuralı" },
    { "35 mm equiv.", "Eşdeğer odak" },
    { "Factor", "Çarpan" },
    { "Exposure", "Pozlama" },
    { "%d min every %d s", "%d dk, %d sn arayla" },
    { "Frames", "Kare" },
    { "Trail arc", "İz yayı" },
    { "Tap the title: list", "Başlığa dokun: liste" },
    { "%dm %02ds", "%ddk %02dsn" },
    { "%dh %02dm", "%dsa %02ddk" },
    // Observing page: nautical almanac and aiming (NavParts).
    { "Nautical almanac", "Seyir almanağı" },
    { "Aiming", "Çanak ve panel" },
    { "GHA", "GHA" },
    { "Dec", "Dek." },
    { "SD", "SD" },
    { "HP", "HP" },
    { "SHA", "SHA" },
    { "Noon", "Öğle" },
    { "Noon alt.", "Öğle yük." },
    { "Mer. pass", "Meridyen" },
    { "Tap: the bodies", "Dokun: gök cisimleri" },
    { "S", "G" },
    { "Satellite dish", "Uydu çanağı" },
    { "Solar panel", "Güneş paneli" },
    { "Satellite", "Uydu" },
    { "Elevation", "Yükseklik" },
    { "True azimuth", "Gerçek azimut" },
    { "Variation", "Sapma" },
    { "On compass", "Pusulada" },
    { "Sun in line", "Güneş bu yönde" },
    { "Facing south", "Güneye bakar" },
    { "Facing north", "Kuzeye bakar" },
    { "Tilt all year", "Yıllık eğim" },
    { "Tilt today", "Bugünkü eğim" },
    { "Title: dish, panel", "Başlık: çanak, panel" },
    // Additions to the information and clock pages (stage 5).
    { "Turnaround", "Geri dönüş" },
    { "Makruh", "Kerahat" },
    { "Raghaib Night", "Regaip Kandili" },
    { "Miraj Night", "Miraç Kandili" },
    { "Baraat Night", "Berat Kandili" },
    { "Ramadan", "Ramazan" },
    { "Laylat al-Qadr", "Kadir Gecesi" },
    { "Eid al-Fitr", "Ramazan Bayramı" },
    { "Eid al-Adha", "Kurban Bayramı" },
    { "Hijri New Year", "Hicri yılbaşı" },
    { "Ashura", "Aşure" },
    { "Mawlid", "Mevlid Kandili" },
    { "%s in %d d", "%s %d gün" },
    { "%s today", "%s bugün" },
    { "Ramadan in %d days", "Ramazana %d gün" },
    { "Ramadan day %d", "Ramazan %d. gün" },
    { "Regatta", "Regata" },
    { "Sync", "Eşitle" },
    { "Start at %s", "Start saati %s" },
    { "5-4-1-0 start", "5-4-1-0 start" },
    { "Metronome", "Metronom" },
    { "Emergency card", "Acil durum kartı" },
    { "beats / min", "vuruş / dakika" },
    { "CPR", "KPR" },
    { "tap the dots: bar", "noktalara dokun: ölçü" },
    { "sound: lowest", "ses: en düşük" },
    { "stops in %d:%02d", "%d:%02d sonra durur" },
    { "Emergency", "Acil durum" },
    { "Name", "Ad" },
    { "Blood", "Kan" },
    { "Allergy", "Alerji" },
    { "Meds", "İlaç" },
    { "Contact", "Yakını" },
    // Factory reset; the information at most 19 characters a line.
    { "Factory reset", "Fabrika ayarları" },
    { "Reset", "Sıfırla" },
    { "Again?", "Tekrar?" },
    { "Clears settings,\nfaces, alarms,\ncities, counters\nand the emergency\ncard. Time stays.",
      "Ayarlar, yüzler,\nalarmlar, şehirler,\nsayaçlar ve acil\nkart silinir.\nSaat korunur." },    // The cycle page; the long notes are wrapped by their labels.
    { "Cycle", "Döngü" },
    { "Cycle", "Döngü" },
    { "Calendar", "Takvim" },
    { "History", "Geçmiş" },
    { "With the Moon", "Ay ile" },
    { "Pregnancy", "Gebelik" },
    { "Hayz", "Hayız" },
    { "Cycle settings", "Döngü ayarları" },
    { "PIN", "PIN" },
    { "Set a PIN", "PIN belirle" },
    { "Once more", "Bir daha" },
    { "Old PIN", "Eski PIN" },
    { "Wrong PIN", "Yanlış PIN" },
    { "Wait %d s", "%d sn bekle" },
    { "No PIN", "PIN'siz" },
    { "C: clear, back  =: OK", "C: sil, geri  =: tamam" },
    { "Set the time first", "Önce saati ayarla" },
    { "day", "gün" },
    { "no period logged", "adet kaydı yok" },
    { "tap the middle to log", "kayıt için ortaya dokun" },
    { "carry a pad", "çantana ped koy" },
    { "Estimate; not for contraception or pregnancy", "Tahmindir, korunma ve gebelik için değil" },
    { "Normal: 24-38 days", "Normal: 24-38 gün" },
    { "Normal: 21-45 days", "Normal: 21-45 gün" },
    { "Bleeding up to 8 days", "Kanama en çok 8 gün" },
    { "Bleeding up to 7 days", "Kanama en çok 7 gün" },
    { "Irregular in the first years", "İlk yıllarda düzensiz" },
    { "Today, %s", "Bugün, %s" },
    { "Bleeding", "Kanama" },
    { "none", "yok" },
    { "light", "az" },
    { "medium", "orta" },
    { "heavy", "çok" },
    { "Intercourse", "Birliktelik" },
    { "Make-up fast", "Kaza orucu" },
    { "yes", "var" },
    { "no", "yok" },
    { "OK", "Tamam" },
    { "Cancel", "İptal" },
    { "day passed", "geçen gün" },
    { "day to come", "gelecek gün" },
    { "bleeding", "kanama" },
    { "bleeding (est.)", "kanama tahmini" },
    { "fertile", "doğurgan" },
    { "fertile (est.)", "doğurgan tahmini" },
    { "ovulation (est.)", "yumurtlama (tahmini)" },
    { "intercourse", "birliktelik" },
    { "Mean", "Ortalama" },
    { "Spread", "Değişim" },
    { "regular", "düzenli" },
    { "irregular", "düzensiz" },
    { "%d days", "%d gün" },
    { "short cycle", "kısa döngü" },
    { "long cycle", "uzun döngü" },
    { "long bleeding", "uzun kanama" },
    { "90+ days without", "90+ gündür yok" },
    { "No period for 90+ days", "90+ gündür adet yok" },
    { "heavy bleeding", "yoğun kanama" },
    { "bleeding between", "ara kanama" },
    { "talk to a doctor", "bir hekime danış" },
    { "talk to a doctor or a trusted adult", "hekime ya da güvendiğin bir büyüğe danış" },
    { "row: a Moon month (new moon left)", "satır: bir Ay ayı (yeni ay solda)" },
    { "dot: the day a period started", "nokta: adetin başladığı gün" },
    { "For information; the Moon does not set the cycle", "Bilgi içindir; Ay döngüyü belirlemez" },
    { "Fertile", "Doğurgan" },
    { "Ovulation", "Yumurtlama" },
    { "Next period", "Sonraki adet" },
    { "Estimate: not for contraception or for getting pregnant. With calendar methods 12-24 of 100 women a year become pregnant (typical use).", "Tahmindir: korunma ve gebelik için kullanılmamalı. Takvim yöntemleriyle yılda 100 kadından 12-24'ü gebe kalır (tipik kullanım)." },
    { "Cycles are often irregular in these years; pregnancy is possible on any day.", "Bu yıllarda döngüler çoğu zaman düzensizdir; gebelik her gün mümkündür." },
    { "Hayz", "Hayız" },
    { "Istihaze", "İstihaze" },
    { "Purity", "Temizlik" },
    { "day %d", "%d. gün" },
    { "Prayer", "Namaz" },
    { "Fasting", "Oruç" },
    { "not prayed", "kılınmaz" },
    { "prayed", "kılınır" },
    { "not kept", "tutulmaz" },
    { "kept", "tutulur" },
    { "%d-%d days", "%d-%d gün" },
    { "Purity min.", "En az temizlik" },
    { "Make-up fasts", "Kaza orucu" },
    { "In doubt, ask a scholar or a doctor (Diyanet)", "Şüphede bir din görevlisine ya da hekime danış (Diyanet)" },
    { "PIN", "PIN" },
    { "Adolescent", "Genç" },
    { "auto", "oto" },
    { "1st period", "İlk adet" },
    { "Prior fasts", "Önceki kaza" },
    { "Delete data", "Verileri sil" },
    { "change", "değiştir" },
    { "not set", "girilmedi" },
    { "The clock is before the last entry (%s)", "Saat son kaydın gerisinde (%s)" },
    { "Tide", "Gelgit" },
    { "High", "Yüksek" },
    { "Low", "Alçak" },
    { "Now", "Şimdi" },
    { "rising %d %%", "yükselir %%%d" },
    { "falling %d %%", "alçalır %%%d" },
    { "Interval", "Gecikme" },
    { "%d h %02d min", "%d sa %02d dk" },
    { "approximate: Moon only", "yaklaşık: yalnız Ay" },
    { "Interval not set:", "Gecikme girilmedi:" },
    { "set it in the portal", "portalda girin" },
    { "rising", "yükselir" },
    { "falling", "alçalır" },
    { "%c%d.%d m", "%c%d,%d m" },
    { "No tide data\nfor this place", "Bu yer için\ngelgit verisi yok" },
    { "%d d", "%d gün" },
    { "Cancel", "İptal" },
    { "Raise", "Bakınca" },
    { "Low", "Düşük" },
    { "Medium", "Orta" },
    { "High", "Yüksek" },
    { "Timer", "Sayım" },
    { "Dish", "Çanak" },
    { "Panel", "Panel" },
    { "Body", "Gök cismi" },
    { "Calculator", "Hesap" },
    { "Sensitivity: %s", "Hassasiyet: %s" },
    { "Raise wrist and look", "Bileğini kaldır, bak" },
    { "Found (%d)", "Algılandı (%d)" },
    { "white dot: the watch's attitude", "beyaz nokta: saatin duruşu" },
    { "Raise is off", "Bakınca kapalı" },
    // The window while PWR is held.
    { "Powering off", "Kapanıyor" },
    { "Release: cancel", "Bırak: vazgeç" },
    { "Alarm won't ring", "Alarm çalmaz" },
    { "Powered off", "Kapandı" },
    { "Release the key", "Tuşu bırak" },
    // Short: the bottom edge has room for five letters and a time.
    { "Ital.", "İtal." },
    { "Star", "Yıld." },
    { "Set the location\nin the setup portal", "Konumu kurulum\nsayfasında girin" },
    { "H: %s", "S: %s" },
    { "D: %s", "G: %s" },
    // The calendar page: a row has 23 letters for its name and value.
    { "Calendar", "Takvim" },
    { "Today", "Bugün" },
    { "Animal calendar", "Hayvanlı takvim" },
    { "Planetary hours", "Gezegen saatleri" },
    { "Old hours", "Eski saatler" },
    { "Folk calendar", "Halk takvimi" },
    { "Hijri", "Hicri" },
    { "Rumi", "Rumi" },
    { "Iran", "İran" },
    { "Hebrew", "İbrani" },
    { "China", "Çin" },
    { "India", "Hint" },
    { "Ethiopia", "Etiyopya" },
    { "Julian day", "Jülyen gün" },
    { "month %d day %d", "%d. ay %d. gün" },
    { "leap %d day %d", "artık %d.ay %d.gün" },
    { "Turkic old", "Türk (eski)" },
    { "Turkic new", "Türk (yeni)" },
    { "Hour", "Saat" },
    { "Italian", "İtalyan" },
    { "Babylonian", "Babil" },
    { "Seasonal", "Mevsimlik" },
    { "Japanese", "Japon" },
    { "Chinese, Turkic", "Çin, Türk" },
    { "Decimal", "Onluk" },
    { "Day %d", "Gündüz %d" },
    { "Night %d", "Gece %d" },
    { "day %d", "%d. gün" },
    { "Old month", "Eski ay" },
    { "today", "bugün" },
    { "Weather", "Hava" },
    { "Now", "Şimdi" },
    { "Hours", "Saatler" },
    { "Days", "Günler" },
    { "No current data", "Güncel veri yok" },
    { "Feels like", "Hissedilen" },
    { "Wind", "Rüzgar" },
    { "%s %d km/h", "%s %d km/sa" },
    { "Humidity", "Nem" },
    { "Cloud", "Bulut" },
    { "Pressure", "Basınç" },
    { "Rain", "Yağış" },
    { "up to %s", "en çok %s" },
    { "No rain expected", "Yağış beklenmiyor" },
    { "Tdy", "Bgn" },
    { "%d%%", "%%%d" },
    { "Sea", "Deniz" },
    { "Sea days", "Deniz günleri" },
    { "Radar", "Radar" },
    { "Connecting", "Bağlanıyor" },
    { "Loading", "Alınıyor" },
    { "Rain here", "Yağış burada" },
    { "Rain %d km %s", "%d km %s: yağış" },
    { "No rain", "Yağış yok" },
    { "No radar here", "Burada radar yok" },
    { "Lightning %d km %s", "%d km %s: yıldırım" },
    { "Lightning", "Yıldırım" },
    { "Waves from", "Dalga yönü" },
    { "Period", "Periyot" },
    { "Water", "Su" },
    { "Current", "Akıntı" },
    { "%d.%d s", "%d.%d sn" },
    { "%d.%d km/h", "%d.%d km/sa" },
    { "highest wave", "en yüksek dalga" },
    { "Calm", "Sakin" },
    { "Smooth", "Çırpıntılı" },
    { "Slight", "Az dalgalı" },
    { "Moderate", "Dalgalı" },
    { "Rough", "Çok dalgalı" },
    { "Very rough", "Yüksek dalgalı" },
    { "Air quality", "Hava kalitesi" },
    { "Highest UV", "En yüksek UV" },
    { "PM2.5", "PM2,5" },
    { "Desert dust", "Çöl tozu" },
    { "Pollen", "Polen" },
    { "None", "Yok" },
    { "Good", "İyi" },
    { "Fair", "Makul" },
    { "Moderate", "Orta" },
    { "Poor", "Kötü" },
    { "Very poor", "Çok kötü" },
    { "Extreme", "Aşırı kötü" },
    { "Alder", "Kızılağaç" },
    { "Birch", "Huş" },
    { "Grass", "Çimen" },
    { "Mugwort", "Pelin" },
    { "Olive", "Zeytin" },
    { "Ragweed", "Ambrosia" },
    { "Clear", "Açık" },
    { "Mostly clear", "Az bulutlu" },
    { "Partly cloudy", "Parçalı bulutlu" },
    { "Overcast", "Kapalı" },
    { "Fog", "Sis" },
    { "Drizzle", "Çisenti" },
    { "Rain", "Yağmur" },
    { "Snow", "Kar" },
    { "Showers", "Sağanak" },
    { "Snow showers", "Kar sağanağı" },
    { "Thunderstorm", "Gök gürültülü" },
    { "N", "K" },
    { "NE", "KD" },
    { "E", "D" },
    { "SE", "GD" },
    { "S", "G" },
    { "SW", "GB" },
    { "W", "B" },
    { "NW", "KB" },
    { "Digital", "Dijital" },
    { "Analog", "Analog" },
    { "No clock", "Saatsiz" },
    { "Division of time", "Zamanın bölünmesi" },
    { "From the year to the second", "Yıldan saniyeye" },
    { "Hourglass", "Kum saati" },
    { "Sand star", "Kum yıldızı" },
    { "Spiral", "Sarmal" },
    { "Tower stairs", "Kule merdiveni" },
    { "24-hour dial", "24 saat kadranı" },
    { "Sundial and star clock", "Güneş ve yıldız saati" },
    { "The Sun's day", "Güneş'in günü" },
    { "Flower of life", "Yaşam çiçeği" },
    { "Rings of time", "Zaman halkaları" },
    { "Sunflower", "Ayçiçeği" },
    { "Binary", "İkili (binary)" },
    { "Words", "Yazıyla" },
    { "Base 16", "16'lık" },
    { "Large", "Büyük" },
    { "Full arcs", "Tam yay" },
    { "Half arcs", "Yarım yay" },
    { "Two lines", "İki satır" },
    { "Thick, short", "Kalın kısa" },
    { "Thick, long", "Kalın uzun" },
    { "Thin, short", "İnce kısa" },
    { "Thin, long", "İnce uzun" },
    { "Dot", "Nokta" },
    { "Round", "Yuvarlak" },
    { "Diamond", "Baklava" },
    { "Triangle", "Üçgen" },
    { "Zodiac signs", "Burç simgeleri" },
    { "Constellations", "Takımyıldızlar" },
    { "Numerals 1 2 3", "Rakamlar 1 2 3" },
    { "Arabic numerals", "Arap rakamları" },
    { "Numerals I II III", "Rakamlar I II III" },
    { "Hexadecimal 0 to B", "Onaltılık 0-B" },
    { "Base twelve", "On ikilik" },
    { "one hand", "tek ibre" },
    { "digits", "rakamlar" },
    { "whole numbers", "tam sayılar" },
    { "table of letters", "harf tablosu" },
    { "Hijri", "hicri" },
    { "Sky", "Gök" },
    { "Tonight", "Bu gece" },
    { "Good for observing", "Gözleme uygun" },
    { "Partly suitable", "Kısmen uygun" },
    { "Not suitable", "Uygun değil" },
    { "Clearest", "En açık" },
    { "Dark", "Karanlık" },
    { "Seeing", "Görüş" },
    { "Transparency", "Saydamlık" },
    { "none", "yok" },
    { "%s, below", "%s  ufuk altında" },
    { "%s, up all night", "%s  gece boyu" },
    { "%s, rises %s", "%s  %s doğar" },
    { "%s, sets %s", "%s  %s batar" },
    { "excellent", "çok iyi" },
    { "good", "iyi" },
    { "fair", "orta" },
    { "poor", "kötü" },
    { "Space station", "Uzay istasyonu" },
    { "Station passes", "İstasyon geçişleri" },
    { "Appears", "Belirir" },
    { "Highest", "En yüksek" },
    { "Vanishes", "Kaybolur" },
    { "Overhead", "Tepeden" },
    { "High", "Yüksek" },
    { "Low", "Alçak" },
    { "%d min %d s", "%d dk %d sn" },
    { "%dmin", "%ddk" },
    { "In the next 7 days", "Önümüzdeki 7 günde" },
    { "no visible pass", "görünür geçiş yok" },
    { "Tomorrow", "Yarın" },
    { "Tod", "Bgn" },
    { "Tom", "Yrn" },
    { "day", "gün" },
    { "time", "saat" },
    { "length", "süre" },
    { "height", "yükseklik" },
    { "Magnetic field", "Manyetik alan" },
    { "Flare", "Patlama" },
    { "today", "bugün" },
    { "yesterday", "dün" },
    { "weak", "zayıf" },
    { "medium", "orta" },
    { "strong", "güçlü" },
    { "Spot groups", "Leke grubu" },
    { "Spot number", "Leke sayısı" },
    { "Solar wind", "Güneş rüzgarı" },
    { "Strong flare", "Güçlü patlama" },
    { "calm", "sakin" },
    { "active", "hareketli" },
    { "storm", "fırtına" },
    { "severe", "şiddetli" },
    { "now", "şimdi" },
    { "Storm", "Fırtına" },
    { "Radio", "Radyo" },
    { "Particles", "Parçacık" },
    { "Aurora", "Kutup ışığı" },
    { "none", "yok" },
    { "minor", "hafif" },
    { "moderate", "orta" },
    { "strong", "güçlü" },
    { "severe", "şiddetli" },
    { "extreme", "aşırı" },
    { "normal", "olağan" },
    { "not visible", "görünmez" },
    { "on the horizon", "ufukta" },
    { "overhead", "tepede" },
    { "Earthquakes", "Depremler" },
    { "%d days", "%d gün" },
    { "No earthquake", "Deprem yok" },
    { "Asteroids", "Asteroitler" },
    { "near passes, in Moon distances", "yakın geçişler, Ay uzaklığına göre" },
    { "No near pass", "Yakın geçiş yok" },
    { "comet", "kuyruklu yıldız" },
    { "Launches", "Fırlatmalar" },
    { "Meteor showers", "Meteor yağmurları" },
    { "Night of %s / %d %s", "%s / %d %s gecesi" },
    { "At most an hour", "Saatte en çok" },
    { "Best", "En iyi" },
    { "Data: IMO", "Veri: IMO" },
    { "Quadrantids", "Quadrantid" },
    { "Lyrids", "Lirid" },
    { "Eta Aqr", "Eta Kova" },
    { "Delta Aqr", "Delta Kova" },
    { "Perseids", "Perseid" },
    { "Orionids", "Orionid" },
    { "Leonids", "Leonid" },
    { "Geminids", "Geminid" },
    { "Ursids", "Ursid" },
    { "Radio", "Radyo" },
    { "Long wave", "Uzun dalga" },
    { "Short wave", "Kısa dalga" },
    { "Night: far ones too", "Gece: uzaklar açık" },
    { "Day: only near ones", "Gündüz: yalnız yakınlar" },
    { "Night bands open", "Gece bantları açık" },
    { "Day bands open", "Gündüz bantları açık" },
    { "until %s", "bitiş %s" },
    { "band", "bant" },
    { "None in reach", "Yakında yok" },
    { "With the next update", "Sonraki güncellemede" },
    { "No station known", "Bilinen istasyon yok" },
    { "stations of 2026", "2026 istasyonları" },
    { "computed here", "saatte hesaplanır" },
    { "Romania", "Romanya" },
    { "Poland", "Polonya" },
    { "Algeria", "Cezayir" },
    { "Morocco", "Fas" },
    { "Mongolia", "Moğolistan" },
    { "Turkey", "Türkiye" },
    { "Moldova", "Moldova" },
    { "Cyprus", "Kıbrıs" },
    { "Iran", "İran" },
    { "Lithuania", "Litvanya" },
    { "Kuwait", "Kuveyt" },
    { "China", "Çin" },
    { "Armenia", "Ermenistan" },
    { "Oman", "Umman" },
    { "Hungary", "Macaristan" },
    { "Qatar", "Katar" },
    { "Tajikistan", "Tacikistan" },
    { "Kyrgyzstan", "Kırgızistan" },
    { "Sri Lanka", "Sri Lanka" },
    { "India", "Hindistan" },
    { "Benin", "Benin" },
    { "Bonaire", "Bonaire" },
    { "Korea", "Kore" },
    { "Japan", "Japonya" },
    { "Australia", "Avustralya" },
    { "USA", "ABD" },
    { "England", "İngiltere" },
    { "Egypt", "Mısır" },
    { "Tunisia", "Tunus" },
    { "Eswatini", "Esvatini" },
    { "Vietnam", "Vietnam" },
    { "Medium wave", "Orta dalga" },
    { "On the air now", "Şu an yayında" },
    { "None in reach now", "Şu an yayın yok" },
    { "language", "dil" },
};
// One pair per text: a missing one would shift every text after it.
static_assert( sizeof( s_texts ) / sizeof( s_texts[0] ) == Language::TextCount, "a text pair per Language::Text" );

void Language::set( int language )
{
    s_language = language == Turkish ? Turkish : English;
}

int Language::current()
{
    return s_language;
}

static int clampIndex( int value, int count )
{
    return value < 0 ? 0 : ( value >= count ? count - 1 : value );
}

const char *Language::dayName( int weekday )
{
    return s_dayNames[s_language][clampIndex( weekday, 7 )];
}

const char *Language::shortDay( int weekday )
{
    return s_shortDays[s_language][clampIndex( weekday, 7 )];
}

const char *Language::dayInitials( int weekday )
{
    return s_dayInitials[s_language][clampIndex( weekday, 7 )];
}

const char *Language::monthName( int month )
{
    return s_monthNames[s_language][clampIndex( month - 1, 12 )];
}

const char *Language::shortMonth( int month )
{
    return s_shortMonths[s_language][clampIndex( month - 1, 12 )];
}

// The Japanese hours, from sunrise on.
static const char *s_animals[2][12] = {
    { "Rabbit", "Dragon", "Snake", "Horse", "Goat", "Monkey", "Rooster", "Dog", "Boar", "Rat", "Ox", "Tiger" },
    { "Tavşan", "Ejderha", "Yılan", "At", "Keçi", "Maymun", "Horoz", "Köpek", "Domuz", "Sıçan", "Öküz", "Kaplan" } };

const char *Language::animal( int hour )
{
    return s_animals[s_language][clampIndex( hour, 12 )];
}

// The first letters of the weekdays (Monday first), for a row's chosen days ("P.Ç.C..").
static const char *s_dayLetters[2][7] = { { "M", "T", "W", "T", "F", "S", "S" }, { "P", "S", "Ç", "P", "C", "C", "P" } };

const char *Language::dayLetter( int weekday )
{
    return s_dayLetters[s_language][clampIndex( weekday, 7 )];
}

// In the order of Corners::Planet.
const char *Language::planet( int planet )
{
    static const Text names[7] = { PlanetSaturn, PlanetJupiter, PlanetMars, Sun, PlanetVenus, PlanetMercury, Moon };
    return planet >= 1 && planet <= 7 ? text( names[planet - 1] ) : "";
}

// By Language::MonthNames.
static const char *s_calendarMonths[2][Language::MonthNamesCount][13] = {
    { { "Muharram", "Safar", "Rabi I", "Rabi II", "Jumada I", "Jumada II", "Rajab", "Shaban", "Ramadan", "Shawwal", "Dhu Qadah",
        "Dhu Hijjah", "" },
      { "Farvardin", "Ordibehesht", "Khordad", "Tir", "Mordad", "Shahrivar", "Mehr", "Aban", "Azar", "Dey", "Bahman", "Esfand", "" },
      { "Tishrei", "Cheshvan", "Kislev", "Tevet", "Shevat", "Adar", "Adar II", "Nisan", "Iyar", "Sivan", "Tammuz", "Av", "Elul" },
      { "Chaitra", "Vaishakha", "Jyaistha", "Ashadha", "Shravana", "Bhadra", "Ashwin", "Kartika", "Agrahayana", "Pausha", "Magha",
        "Phalguna", "" },
      { "Meskerem", "Tikimt", "Hidar", "Tahsas", "Tir", "Yekatit", "Megabit", "Miyazya", "Ginbot", "Sene", "Hamle", "Nehase",
        "Pagume" },
      // Folk names, the same in both languages.
      { "Zemheri", "Gücük", "Mart", "Abrul", "Mayıs", "Kiraz", "Orak", "Harman", "İlkgüz", "Ortagüz", "Koç", "Karakış", "" } },
    { { "Muharrem", "Safer", "R.evvel", "R.ahir", "C.evvel", "C.ahir", "Recep", "Şaban", "Ramazan", "Şevval", "Zilkade", "Zilhicce",
        "" },
      { "Ferverdin", "Ordibeheşt", "Hordad", "Tir", "Mordad", "Şehriver", "Mihr", "Aban", "Azer", "Dey", "Behmen", "Esfend", "" },
      { "Tişri", "Heşvan", "Kislev", "Tevet", "Şevat", "Adar", "Adar II", "Nisan", "İyar", "Sivan", "Tammuz", "Av", "Elul" },
      { "Chaitra", "Vaishakha", "Jyaistha", "Ashadha", "Shravana", "Bhadra", "Ashwin", "Kartika", "Agrahayana", "Pausha", "Magha",
        "Phalguna", "" },
      { "Meskerem", "Tikimt", "Hidar", "Tahsas", "Tir", "Yekatit", "Megabit", "Miyazya", "Ginbot", "Sene", "Hamle", "Nehase",
        "Pagume" },
      { "Zemheri", "Gücük", "Mart", "Abrul", "Mayıs", "Kiraz", "Orak", "Harman", "İlkgüz", "Ortagüz", "Koç", "Karakış", "" } } };

const char *Language::calendarMonth( MonthNames names, int month )
{
    return s_calendarMonths[s_language][names][clampIndex( month - 1, 13 )];
}

// The letters of a UTF-8 text.
static int letters( const char *text )
{
    int count = 0;
    for ( ; *text != '\0'; ++text ) {
        count += ( *text & 0xC0 ) != 0x80 ? 1 : 0;
    }
    return count;
}

void Language::calendarDate( char *text, size_t size, const char *name, MonthNames names, int day, int month, int year )
{
    const char *monthName = calendarMonth( names, month );
    snprintf( text, size, "%d %s %d", day, monthName, year );
    const int over = letters( name ) + letters( text ) - CalendarRowLetters;
    if ( over <= 0 ) {
        return;
    }
    // The month's first letters and a dot.
    const int kept = letters( monthName ) - over - 1;
    int bytes = 0;
    for ( int count = 0; monthName[bytes] != '\0'; ++bytes ) {
        count += ( monthName[bytes] & 0xC0 ) != 0x80 ? 1 : 0;
        if ( count > kept ) {
            break;
        }
    }
    snprintf( text, size, "%d %.*s. %d", day, bytes, monthName, year );
}

static const char *s_yearAnimals[2][12] = {
    { "Rat", "Ox", "Tiger", "Rabbit", "Dragon", "Snake", "Horse", "Sheep", "Monkey", "Rooster", "Dog", "Pig" },
    { "Sıçan", "Sığır", "Pars", "Tavşan", "Ejder", "Yılan", "At", "Koyun", "Maymun", "Tavuk", "Köpek", "Domuz" } };

const char *Language::yearAnimal( int animal )
{
    return s_yearAnimals[s_language][clampIndex( animal, 12 )];
}

void Language::elementAnimal( char *text, size_t size, int element, int animal )
{
    static const char *elements[2][5] = { { "Wood", "Fire", "Earth", "Metal", "Water" }, { "Ağaç", "Ateş", "Toprak", "Metal", "Su" } };
    // Turkish joins the two with a possessive ending.
    static const char *turkish[12] = { "Sıçanı", "Sığırı", "Parsı", "Tavşanı", "Ejderi", "Yılanı",
                                       "Atı",    "Koyunu", "Maymunu", "Tavuğu",  "Köpeği", "Domuzu" };
    snprintf( text, size, "%s %s", elements[s_language][clampIndex( element, 5 )],
              s_language == Turkish ? turkish[clampIndex( animal, 12 )] : yearAnimal( animal ) );
}

// By Calendars::FolkItem, at most 13 letters.
static const char *s_folkItems[2][17] = {
    { "Hizir days", "Kasim days", "Solstice", "Dog days", "Vintage", "Indian summer", "Zemheri", "Hamsin", "Cemre: air", "Cemre: water",
      "Storks return", "Cemre: earth", "Vine pruning", "Crones' cold", "Nowruz", "Sitte-i sevir", "Hidirellez" },
    { "Hızır günleri", "Kasım günleri", "Gün dönümü", "Eyyamıbahur", "Bağ bozumu", "Pastırma yazı", "Zemheri", "Hamsin", "Cemre: hava",
      "Cemre: su", "Leylekler", "Cemre: toprak", "Bağ budama", "Kocakarı", "Nevruz", "Sitte-i sevir", "Hıdırellez" } };

const char *Language::folkItem( int item )
{
    return s_folkItems[s_language][clampIndex( item, 17 )];
}

// Alarms::Event, short enough for a row with an offset ("Gün batımı -120").
static const char *s_alarmEvents[2][17] = {
    { "Sunrise", "Sunset", "Civil dawn", "Civil dusk", "Naut. dawn", "Naut. dusk", "Astro dawn", "Astro dusk",
      "Solar noon", "Moonrise", "Moonset", "Imsak", "Shuruq", "Dhuhr", "Asr", "Maghrib", "Isha" },
    { "Gün doğumu", "Gün batımı", "Sivil sabah", "Sivil akşam", "Denizci sabah", "Denizci akşam", "Astro sabah",
      "Astro akşam", "Güneş öğlesi", "Ay doğuşu", "Ay batışı", "İmsak", "Güneş vakti", "Öğle", "İkindi", "Akşam",
      "Yatsı" } };

const char *Language::alarmEvent( int event )
{
    return s_alarmEvents[s_language][clampIndex( event, 17 )];
}

// The Messier objects' common names, short enough for a row with the number and the magnitude.
struct MessierName
{
    int number;
    const char *names[2];
};
static const MessierName s_messierNames[] = {
    { 1, { "Crab", "Yengeç" } },          { 6, { "Butterfly", "Kelebek" } },    { 7, { "Ptolemy", "Batlamyus" } },
    { 8, { "Lagoon", "Lagün" } },         { 11, { "Wild Duck", "Yaban Ördek" } }, { 13, { "Hercules", "Herkül" } },
    { 16, { "Eagle", "Kartal" } },        { 17, { "Omega", "Omega" } },         { 20, { "Trifid", "Trifid" } },
    { 27, { "Dumbbell", "Halter" } },     { 31, { "Andromeda", "Andromeda" } }, { 33, { "Triangulum", "Üçgen" } },
    { 42, { "Orion", "Orion" } },         { 44, { "Beehive", "Arı Kovanı" } }, { 45, { "Pleiades", "Ülker" } },
    { 51, { "Whirlpool", "Girdap" } },    { 57, { "Ring", "Halka" } },          { 63, { "Sunflower", "Ayçiçeği" } },
    { 64, { "Black Eye", "Kara Göz" } },  { 76, { "Cork", "Mantar" } }, { 81, { "Bode's", "Bode" } },
    { 82, { "Cigar", "Puro" } },          { 83, { "S. Pinwheel", "G. Fırıldak" } }, { 87, { "Virgo A", "Virgo A" } },
    { 97, { "Owl", "Baykuş" } },          { 101, { "Pinwheel", "Fırıldak" } },  { 104, { "Sombrero", "Sombrero" } },
};

const char *Language::messierName( int number )
{
    for ( size_t i = 0; i < sizeof( s_messierNames ) / sizeof( s_messierNames[0] ); ++i ) {
        if ( s_messierNames[i].number == number ) {
            return s_messierNames[i].names[s_language];
        }
    }
    return "";
}

const char *Language::hijriMonth( int month )
{
    return s_hijriMonths[s_language][clampIndex( month - 1, 12 )];
}

void Language::longDate( char *text, size_t size, int weekday, int day, int month )
{
    if ( weekday < 0 ) {
        snprintf( text, size, "%d %s", day, monthName( month ) );
    } else if ( s_language == Turkish ) {
        snprintf( text, size, "%d %s %s", day, monthName( month ), dayName( weekday ) );
    } else {
        snprintf( text, size, "%s %d %s", dayName( weekday ), day, monthName( month ) );
    }
}

const char *Language::text( Text id )
{
    return s_texts[clampIndex( id, TextCount )][s_language];
}

// ---- The time in words. ----

// By the hour on a 12-hour clock, 0 the twelfth.
static const char *const s_englishHours[2][12] = {
    { "Twelve", "One", "Two", "Three", "Four", "Five", "Six", "Seven", "Eight", "Nine", "Ten", "Eleven" },
    { "twelve", "one", "two", "three", "four", "five", "six", "seven", "eight", "nine", "ten", "eleven" } };
// "On iki buçuk", past it "On ikiyi ... geçiyor", before it "On ikiye ... var"; "Saat on iki".
static const char *const s_turkishHours[4][12] = {
    { "On iki", "Bir", "İki", "Üç", "Dört", "Beş", "Altı", "Yedi", "Sekiz", "Dokuz", "On", "On bir" },
    { "On ikiyi", "Biri", "İkiyi", "Üçü", "Dördü", "Beşi", "Altıyı", "Yediyi", "Sekizi", "Dokuzu", "Onu", "On biri" },
    { "On ikiye", "Bire", "İkiye", "Üçe", "Dörde", "Beşe", "Altıya", "Yediye", "Sekize", "Dokuza", "Ona", "On bire" },
    { "on iki", "bir", "iki", "üç", "dört", "beş", "altı", "yedi", "sekiz", "dokuz", "on", "on bir" } };
// Fives of minutes past or before the hour, 1 to 5.
static const char *const s_fives[2][6] = { { "", "Five", "Ten", "Quarter", "Twenty", "Twenty-five" },
                                           { "", "beş", "on", "çeyrek", "yirmi", "yirmi beş" } };

int Language::timeInWords( int hour, int minute, TimeWord words[3] )
{
    const int five = ( minute + 2 ) / 5;  // 0 to 12
    const bool before = five > 6;
    const int h = ( hour + ( before ? 1 : 0 ) ) % 12;
    const int amount = before ? 12 - five : five;
    const bool turkish = s_language == Turkish;
    if ( amount == 0 ) {
        words[0] = { turkish ? "Saat" : s_englishHours[0][h], !turkish };
        words[1] = { turkish ? s_turkishHours[3][h] : "o'clock", turkish };
        return 2;
    }
    if ( amount == 6 && turkish ) {
        // Half past twelve is the half alone.
        words[0] = { h == 0 ? "Yarım" : s_turkishHours[0][h], true };
        words[1] = { "buçuk", false };
        return h == 0 ? 1 : 2;
    }
    if ( turkish ) {
        words[0] = { s_turkishHours[before ? 2 : 1][h], true };
        words[1] = { s_fives[Turkish][amount], false };
        words[2] = { before ? "var" : "geçiyor", false };
        return 3;
    }
    words[0] = { amount == 6 ? "Half" : s_fives[English][amount], false };
    words[1] = { before ? "to" : "past", false };
    words[2] = { s_englishHours[1][h], true };
    return 3;
}

// TableColumns letters each; the ones of no word fill the rows. Words lit together never touch.
static const char *const s_letterTable[Language::LanguageCount][Language::TableRows] = {
    { "ITMISKTENOLD", "TWENTYSFIVER", "HALFQUARTERS", "PASTOXSEVENB", "TWELVENTHREE", "ELEVENOEIGHT", "FIVENINESIXR", "TWONETENFOUR",
      "LEFOCLOCKDAY" },
    { "SIFIRONYİRMİ", "BİRİKİÜÇDÖRT", "BEŞALTIYEDİK", "SEKİZADOKUZE", "ONYİRMİSIFIR", "OTUZKIRKELLİ", "BİRİKİÜÇDÖRT", "BEŞALTIYEDİN",
      "SEKİZIDOKUZL" } };

const char *Language::tableRow( int row )
{
    return s_letterTable[s_language][clampIndex( row, TableRows )];
}

// The units' row from the first of their three.
static Language::LitWord unitWord( int unit, int firstRow, bool hour )
{
    static const char *const s_units[10] = { "", "BİR", "İKİ", "ÜÇ", "DÖRT", "BEŞ", "ALTI", "YEDİ", "SEKİZ", "DOKUZ" };
    return { firstRow + ( unit <= 4 ? 0 : ( unit <= 7 ? 1 : 2 ) ), s_units[unit], hour };
}

int Language::litWords( int hour, int minute, LitWord words[MaxLitWords], int &dots )
{
    int count = 0;
    if ( s_language == Turkish ) {
        dots = -1;
        if ( hour == 0 ) {
            words[count++] = { 0, "SIFIR", true };
        }
        if ( hour >= 10 ) {
            words[count++] = { 0, hour >= 20 ? "YİRMİ" : "ON", true };
        }
        if ( hour % 10 > 0 ) {
            words[count++] = unitWord( hour % 10, 1, true );
        }
        if ( minute >= 10 ) {
            static const LitWord s_tens[6] = { {}, { 4, "ON", false }, { 4, "YİRMİ", false }, { 5, "OTUZ", false }, { 5, "KIRK", false }, { 5, "ELLİ", false } };
            words[count++] = s_tens[minute / 10];
        } else if ( minute > 0 ) {
            // "on sıfır bir": "on bir" is 11:00.
            words[count++] = { 4, "SIFIR", false };
        }
        if ( minute % 10 > 0 ) {
            words[count++] = unitWord( minute % 10, 6, false );
        }
        return count;
    }
    static const LitWord s_hours[12] = { { 4, "TWELVE", true }, { 7, "ONE", true }, { 7, "TWO", true }, { 4, "THREE", true }, { 7, "FOUR", true }, { 6, "FIVE", true },
                                         { 6, "SIX", true }, { 3, "SEVEN", true }, { 5, "EIGHT", true }, { 6, "NINE", true }, { 7, "TEN", true }, { 5, "ELEVEN", true } };
    const int five = minute / 5;  // 0 to 11
    const bool before = five > 6;
    const int amount = before ? 12 - five : five;
    dots = minute % 5;
    words[count++] = { 0, "IT", false };
    words[count++] = { 0, "IS", false };
    if ( amount == 6 ) {
        words[count++] = { 2, "HALF", false };
    } else if ( amount == 3 ) {
        words[count++] = { 2, "QUARTER", false };
    } else if ( amount == 2 ) {
        words[count++] = { 0, "TEN", false };
    } else if ( amount > 0 ) {
        if ( amount >= 4 ) {
            words[count++] = { 1, "TWENTY", false };
        }
        if ( amount != 4 ) {
            words[count++] = { 1, "FIVE", false };
        }
    }
    if ( amount > 0 ) {
        words[count++] = before ? LitWord{ 3, "TO", false } : LitWord{ 3, "PAST", false };
    }
    words[count++] = s_hours[( hour + ( before ? 1 : 0 ) ) % 12];
    if ( amount == 0 ) {
        words[count++] = { 8, "OCLOCK", false };
    }
    return count;
}

const char *Language::radioLanguage( const char *code )
{
    static const char *const s_names[][3] = {
        { "E", "Eng", "İng" },
        { "TU", "Tur", "Tür" },
        { "D", "Ger", "Alm" },
        { "F", "Fre", "Fra" },
        { "S", "Spa", "İsp" },
        { "I", "Ita", "İta" },
        { "P", "Por", "Por" },
        { "NL", "Dut", "Fel" },
        { "R", "Rus", "Rus" },
        { "UK", "Ukr", "Ukr" },
        { "BY", "Bel", "Bel" },
        { "PO", "Pol", "Leh" },
        { "CZ", "Cze", "Çek" },
        { "SK", "Slk", "Slo" },
        { "HU", "Hun", "Mac" },
        { "RO", "Rom", "Rum" },
        { "BU", "Bul", "Bul" },
        { "GR", "Gre", "Yun" },
        { "SR", "Srb", "Sır" },
        { "HR", "Cro", "Hır" },
        { "AL", "Alb", "Arn" },
        { "FI", "Fin", "Fin" },
        { "NO", "Nor", "Nor" },
        { "DA", "Dan", "Dan" },
        { "A", "Ara", "Ara" },
        { "FS", "Per", "Far" },
        { "KU", "Kur", "Kür" },
        { "AZ", "Aze", "Aze" },
        { "AR", "Arm", "Erm" },
        { "HB", "Heb", "İbr" },
        { "TK", "Tkm", "Tkm" },
        { "KZ", "Kaz", "Kaz" },
        { "UZ", "Uzb", "Özb" },
        { "TJ", "Taj", "Tac" },
        { "KG", "Kyr", "Kır" },
        { "PS", "Pas", "Peş" },
        { "DR", "Dar", "Der" },
        { "UR", "Urd", "Urd" },
        { "HI", "Hin", "Hin" },
        { "BE", "Ben", "Ben" },
        { "NE", "Nep", "Nep" },
        { "TB", "Tib", "Tib" },
        { "M", "Chi", "Çin" },
        { "CA", "Can", "Kan" },
        { "J", "Jap", "Jap" },
        { "K", "Kor", "Kor" },
        { "MO", "Mon", "Moğ" },
        { "VN", "Vie", "Vie" },
        { "T", "Tha", "Tay" },
        { "IN", "Ind", "End" },
        { "BR", "Bur", "Bur" },
        { "SWA", "Swa", "Sva" },
        { "HA", "Hau", "Hau" },
        { "AH", "Amh", "Amh" },
        { "SO", "Som", "Som" },
    };
    for ( size_t i = 0; i < sizeof( s_names ) / sizeof( s_names[0] ); ++i ) {
        if ( strcmp( s_names[i][0], code ) == 0 ) {
            return s_names[i][1 + current()];
        }
    }
    return code;
}
