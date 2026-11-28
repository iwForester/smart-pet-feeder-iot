# ESP32 Akıllı Mama Kabı

Mama miktarını ağırlık sensörüyle ölçen ve servo motorla otomatik dolum yapan ESP32 projesi. Saat, ağırlık ve sistem durumu LCD ekranda gösterilir; tüketim ve dolum kayıtları Firebase'e gönderilir.

## Donanım ve Kütüphaneler

**Donanım:** ESP32, HX711 ve yük hücresi, sürekli dönen servo, I2C 16×2 LCD.

**Kütüphaneler:** WiFi, time, Wire, LiquidCrystal_I2C, ESP32Servo, HX711, HTTPClient.

## Kurulum
1. Kodu `AkilliMamaKabi/AkilliMamaKabi.ino` olarak kaydedin ve Arduino IDE'de açın.
2. Gerekli kütüphaneleri ve ESP32 kart desteğini yükleyin.
3. `ssid` ve `password` alanlarına Wi-Fi bilgilerinizi girin.
4. `firebaseURL` alanını kendi Realtime Database adresinizle değiştirin.
5. Pin numaralarını ve LCD adresini bağlantılarınıza göre güncelleyin.
6. Tartının kalibrasyon değerini ve servo hareket sürelerini donanımınıza göre ayarlayın.
7. Kartı ve portu seçerek kodu yükleyin.

## Kullanım Notları
- Açılışta dara alındığı için mama kabı boş olmalıdır.
- Servo kontrolü sürekli dönen servo için hazırlanmıştır.
- Bekleme süresi test amacıyla **30 saniye**, dolum hedefi **50 gram** olarak belirlenmiştir.
- Dolum sırasında yeterli ağırlık artışı olmazsa sistem koruma moduna geçer.
- Proje prototiptir geliştirmeye açıktır.
