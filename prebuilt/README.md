# flute (Redmi Pad 2 Pro / SM7635) — bring-up test images

`fastboot boot` ile çalıştırın (kalıcı değildir, RAM'de çalışır, hiçbir şey flash'lanmaz):

```
fastboot boot Mu-flute-F-buttons.img
```

Menü için `OKAY` görünce **Ses Yukarı**'ya basılı tutun.

| İmaj | İçerik |
|------|--------|
| **Mu-flute-F-buttons.img** | Ekran + UFS + PMIC + tuşlar/menü (sağlam baz) |
| **Mu-flute-H-acpi.img** | F + ACPI tabloları (Windows için temel; minimal DSDT) |

Çalışanlar: ekran, dahili depolama (UFS), PMIC, tuşlar/menü, USB yığını yüklü.
Henüz yok: OTG'den USB bellek doğrulaması, şarj, OS boot. Ayrıntı: repo'da `FLUTE_PORT.md`.
